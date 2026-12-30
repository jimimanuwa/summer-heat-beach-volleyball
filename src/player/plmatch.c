// plmatch.c -- players of a match
//
// Names are invented unless noted.

#include "common.h"
#include "fsm.h"
#include "game.h"
#include "player.h"
#include "plstate.h"
#include "random.h"
#include "sound.h"

static void PlMatch_Init(sPlayer *player);
static void PlMatch_Reset(sPlayer *player, u32 state);
static void PlMatch_Update(sPlayer *player, int runAi);
static eMovement PlMatch_GetMovement(sPlayer *player);
static ePlayerLimits PlMatch_GetLimits(sPlayer *player);
static int  PlMatch_IsDependentState(sPlayer *player);
static void PlMatch_Start(void);
static eActionSet PlMatch_GetActionSet(sPlayer *player);
static int  PlMatch_IsServing(sPlayer *player);
static int  PlMatch_IsAttacking(sPlayer *player);
static int  VB_SMPGTransTest_BallsHitGround(void);
static int  VB_SMPGTransTest_NetCrossError(void);
static int  VB_SMPGTransTest_2TouchError(void);
static int  VB_SMPGTransTest_4TouchError(void);
static void VB_SMP_EntryHimHitWait1(void);
static void VB_SMP_SetRallyFinished(void);
static void VB_SMP_RallyOver(void);
static void PlMatch_UpdateState(void);

char g_plMatchName[40] = "NULL";

sPlayerMode g_plMatchMode = {
    PlMatch_Init,
    PlMatch_Reset,
    PlMatch_Update,
    PlMatch_GetMovement,
    PlMatch_GetLimits,
    PlMatch_IsDependentState,
    PlMatch_Start,
    PlMatch_GetActionSet,
    PlMatch_IsServing,
    PlMatch_IsAttacking
};

sFsmTransition g_plMatchTransitions[] = {
    /*  0 */ { PlCond_IsServeChosen, PSTATE_SERVE_TOSS },
    /*  1 */ { PlCond_IsTossed, PSTATE_SERVE_HIT },
    /*  2 */ { PlCond_TouchedLast, PSTATE_BACK_THEIR_FIRST },
    /*  3 */ { PlCond_IsServeComing, PSTATE_FIRST_OPEN },
    /*  4 */ { PlCond_IsServeOver, PSTATE_BACK_THEIR_FIRST },
    /*  5 */ { VB_SMPTransTest_StartPowerBar, PSTATE_SERVE_SECOND_GAUGE },
    /*  6 */ { VB_SMPTransTest_EndPowerBar, PSTATE_SERVE_TOSS },
    /*  7 */ { PlCond_HasChosenHit, PSTATE_FIRST_GO },
    /*  8 */ { PlCond_IsSwingTime, PSTATE_FIRST_SWING },
    /*  9 */ { PlCond_HasHit, PSTATE_FIRST_HIT },
    /* 10 */ { PlCond_IsChosen, PSTATE_FIRST_MINE },
    /* 11 */ { PlCond_IsPartnerChosen, PSTATE_FIRST_PARTNERS },
    /* 12 */ { PlCond_IsFree, PSTATE_SECOND_PARTNERS },
    /* 13 */ { PlCond_IsSecondMine, PSTATE_SECOND_MINE },
    /* 14 */ { PlCond_HasChosenHit, PSTATE_SECOND_GO },
    /* 15 */ { PlCond_IsSwingTime, PSTATE_SECOND_SWING },
    /* 16 */ { PlCond_HasHitSecond, PSTATE_SECOND_HIT },
    /* 17 */ { PlCond_IsFree, PSTATE_THIRD_PARTNERS },
    /* 18 */ { PlCond_IsThirdMine, PSTATE_THIRD_MINE },
    /* 19 */ { PlCond_HasChosenHit, PSTATE_THIRD_GO },
    /* 20 */ { PlCond_IsSwingTime, PSTATE_THIRD_SWING },
    /* 21 */ { PlCond_HasHitThird, PSTATE_THIRD_HIT },
    /* 22 */ { PlCond_IsFree, PSTATE_BACK_THEIR_FIRST },
    /* 23 */ { PlCond_IsBallComing, PSTATE_FIRST_OPEN },
    /* 24 */ { PlCond_IsBallOver, PSTATE_BACK_THEIR_FIRST },
    /* 25 */ { VB_SMPGTransTest_BallsHitGround, PSTATE_POINT_OVER },
    /* 26 */ { PlCond_IsTheirSecond, PSTATE_BACK_THEIR_SECOND },
    /* 27 */ { PlCond_IsTheirThird, PSTATE_BACK_THEIR_THIRD },
    /* 28 */ { PlCond_IsNearNet, PSTATE_NET_THEIR_FIRST },
    /* 29 */ { PlCond_IsAwayFromNet, PSTATE_BACK_THEIR_FIRST },
    /* 30 */ { PlCond_IsNearNet, PSTATE_NET_THEIR_SECOND },
    /* 31 */ { PlCond_IsAwayFromNet, PSTATE_BACK_THEIR_SECOND },
    /* 32 */ { PlCond_IsNearNet, PSTATE_NET_THEIR_THIRD },
    /* 33 */ { PlCond_IsAwayFromNet, PSTATE_BACK_THEIR_THIRD },
    /* 34 */ { PlCond_IsFirstNext, PSTATE_FIRST_OPEN },
    /* 35 */ { PlCond_IsSecondNext, PSTATE_SECOND_MINE },
    /* 36 */ { PlCond_IsThirdNext, PSTATE_THIRD_MINE },
    /* 37 */ { PlCond_IsTheirSecond, PSTATE_NET_THEIR_SECOND },
    /* 38 */ { PlCond_IsTheirThird, PSTATE_NET_THEIR_THIRD },
    /* 39 */ { PlCond_HasTouched, PSTATE_SECOND_PARTNERS },
    /* 40 */ { PlCond_HasTouched, PSTATE_THIRD_PARTNERS },
    /* 41 */ { PlCond_HasTouched, PSTATE_BACK_THEIR_FIRST },
    /* 42 */ { PlCond_HasChosenAttack, PSTATE_ATTACK_GO },
    /* 43 */ { PlCond_HasChosenHit, PSTATE_ATTACK_GO },    // no state uses it
    /* 44 */ { PlCond_IsSwingTime, PSTATE_ATTACK_SWING },
    /* 45 */ { PlCond_HasHitThird, PSTATE_ATTACK_HIT },
    /* 46 */ { PlCond_HasChosenBlock, PSTATE_BLOCK_THEIR_FIRST },
    /* 47 */ { PlCond_HasChosenBlock, PSTATE_BLOCK_THEIR_SECOND },
    /* 48 */ { PlCond_HasChosenBlock, PSTATE_BLOCK_THEIR_THIRD },
    /* 49 */ { PlCond_IsBlockOver, PSTATE_NET_THEIR_FIRST },
    /* 50 */ { PlCond_IsBlockOver, PSTATE_NET_THEIR_SECOND },
    /* 51 */ { PlCond_IsBlockOver, PSTATE_NET_THEIR_THIRD },
    /* 52 */ { PlCond_MustCover, PSTATE_COVER },
    /* 53 */ { VB_SMPTransTest_HesPlayingOverThird, PSTATE_COVER },
    /* 54 */ { VB_SMPGTransTest_NetCrossError, PSTATE_POINT_OVER },
    /* 55 */ { PlCond_IsFreeAndBallComing, PSTATE_FIRST_OPEN },
    /* 56 */ { PlCond_HasJustTouched, PSTATE_FIRST_AFTER },
    /* 57 */ { PlCond_HasJustTouched, PSTATE_SECOND_AFTER },
    /* 58 */ { PlCond_HasJustTouched, PSTATE_THIRD_AFTER },
    /* 59 */ { PlCond_HasJustTouched, PSTATE_ATTACK_AFTER },
    /* 60 */ { PlCond_IsSecondOpenAfterBlock, PSTATE_SECOND_OPEN },
    /* 61 */ { PlCond_IsChosen, PSTATE_SECOND_MINE },
    /* 62 */ { PlCond_IsPartnerChosen, PSTATE_SECOND_PARTNERS },
    /* 63 */ { PlCond_IsSecondMineAfterBlock, PSTATE_SECOND_MINE },
    /* 64 */ { PlCond_IsThirdMineAfterBlock, PSTATE_THIRD_MINE },
    /* 65 */ { PlCond_MustGiveUp, PSTATE_GIVE_UP },
    /* 66 */ { PlCond_IsBallAway, PSTATE_BACK_THEIR_FIRST },
    /* 67 */ { PlCond_IsFreeAndBallOver, PSTATE_BACK_THEIR_FIRST },
    /* 68 */ { PlCond_IsSecondOnSide, PSTATE_SECOND_OPEN },
    /* 69 */ { VB_SMPTransTest_BallLandingOnWrongSide, PSTATE_BACK_THEIR_FIRST },    // no state uses it
    /* 70 */ { VB_SMPTransTest_InstantReactionPlayed, PSTATE_STAND },
    /* 71 */ { PlCond_HasChangedAction, PSTATE_FIRST_MINE },
    /* 72 */ { PlCond_HasChangedAction, PSTATE_SECOND_MINE },
    /* 73 */ { PlCond_HasChangedAction, PSTATE_THIRD_MINE },
    /* 74 */ { PlCond_IsAfterHim, PSTATE_SECOND_PARTNERS },
    /* 75 */ { PlCond_IsAfterPartner, PSTATE_SECOND_MINE },
    /* 76 */ { VB_SMPGTransTest_2TouchError, PSTATE_POINT_OVER },
    /* 77 */ { VB_SMPGTransTest_4TouchError, PSTATE_POINT_OVER },
    /* 78 */ { PlCond_IsFreeForSecond, PSTATE_SECOND_MINE },
    /* 79 */ { PlCond_IsFreeForThird, PSTATE_THIRD_MINE },
    /* 80 */ { PlCond_IsFreeForFourth, PSTATE_FOURTH_MINE },
    /* 81 */ { PlCond_LeftSecondToPartner, PSTATE_SECOND_PARTNERS },
    /* 82 */ { PlCond_LeftThirdToPartner, PSTATE_THIRD_PARTNERS },
    /* 83 */ { PlCond_HasChosenHit, PSTATE_FOURTH_GO },
    /* 84 */ { PlCond_IsSwingTime, PSTATE_FOURTH_SWING },
    /* 85 */ { PlCond_HasHitThird, PSTATE_FOURTH_HIT },
    /* 86 */ { PlCond_IsFree, PSTATE_FOURTH_AFTER },
    /* 87 */ { PlCond_IsSecondMine, PSTATE_SECOND_MINE },
    /* 88 */ { PlCond_IsThirdMine, PSTATE_THIRD_MINE },
    /* 89 */ { PlCond_IsFourthMine, PSTATE_FOURTH_MINE },
    /* 90 */ { PlCond_IsFirstOnSide, PSTATE_FIRST_OPEN },
    /* 91 */ { PlCond_IsNobodyChosen, PSTATE_SECOND_OPEN },
    /* 92 */ { PlCond_IsFreeForSecondMine, PSTATE_SECOND_MINE },
    /* 93 */ { PlCond_IsFreeToCover, PSTATE_COVER },
    /* 94 */ { PlCond_IsThirdOnSide, PSTATE_THIRD_MINE },
    /* 95 */ { PlCond_IsUmpireUsed, PSTATE_FACE_UMPIRE }
};

u32 g_plMatchGlobalTransitions[] = { 25, 54, 76, 77, FSM_NO_TRANSITION };

sFsmState g_plMatchStates[] = {
    // PSTATE_SERVE_CHOOSE
    { Ai_ChooseServe, NULL, Ai_GoToServe, Serve_EnterChoose, Serve_ExitChoose, Serve_UpdateChoose,
      { 0, FSM_NO_TRANSITION } },
    // PSTATE_SERVE_GAUGE
    { NULL, NULL, NULL, Serve_EnterGauge, NULL, Serve_UpdateGauge,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_SERVE_SECOND_GAUGE
    { NULL, NULL, Ai_HoldServe, NULL, NULL, Serve_UpdateSecondGauge,
      { 6, FSM_NO_TRANSITION } },
    // PSTATE_SERVE_TOSS
    { NULL, NULL, Ai_HoldServe, Serve_EnterToss, Serve_ExitToss, Serve_UpdateSwing,
      { 1, FSM_NO_TRANSITION } },
    // PSTATE_SERVE_HIT
    { NULL, Ai_ClearShot, Ai_HoldServe, NULL, Serve_ExitHit, Serve_UpdateSwing,
      { 2, FSM_NO_TRANSITION } },
    // PSTATE_PARTNER_SERVES
    { Ai_StartPartnerServe, NULL, Ai_WaitPartnerServe, Player_ChangeStance, Player_ChangeStance, NULL,
      { 4, FSM_NO_TRANSITION } },
    // PSTATE_NET_THEIR_FIRST
    { NULL, NULL, Ai_WaitAtNet, Block_ClearInput, NULL, Block_NoteNetTime,
      { 23, 37, 29, 46, FSM_NO_TRANSITION } },
    // PSTATE_BACK_THEIR_FIRST
    { Ai_StartWaiting, NULL, Ai_WaitForBall, Player_UpdateTeams, NULL, NULL,
      { 23, 26, 28, FSM_NO_TRANSITION } },
    // PSTATE_BLOCK_THEIR_FIRST
    { NULL, NULL, Ai_FollowUp, Block_PlayAnim, Block_ClearAction, NULL,
      { 67, 63, 64, 60, 55, 49, FSM_NO_TRANSITION } },
    // PSTATE_NET_THEIR_SECOND
    { NULL, NULL, Ai_WaitToBlockSecondTouch, Block_ClearInput, NULL, Block_NoteNetTime,
      { 23, 38, 31, 47, FSM_NO_TRANSITION } },
    // PSTATE_BACK_THEIR_SECOND
    { NULL, NULL, Ai_WaitForSecondTouch, NULL, NULL, NULL,
      { 23, 27, 30, FSM_NO_TRANSITION } },
    // PSTATE_BLOCK_THEIR_SECOND
    { NULL, NULL, Ai_FollowUp, Block_PlayAnim, Block_ClearAction, NULL,
      { 67, 63, 64, 60, 55, 50, FSM_NO_TRANSITION } },
    // PSTATE_NET_THEIR_THIRD
    { NULL, NULL, Ai_WaitToBlockThirdTouch, Block_ClearInput, NULL, Block_NoteNetTime,
      { 23, 33, 48, FSM_NO_TRANSITION } },
    // PSTATE_BACK_THEIR_THIRD
    { NULL, NULL, Ai_WaitForThirdTouch, NULL, NULL, NULL,
      { 23, 32, FSM_NO_TRANSITION } },
    // PSTATE_BLOCK_THEIR_THIRD
    { NULL, NULL, Ai_FollowUp, Block_PlayAnim, Block_ClearAction, NULL,
      { 67, 63, 64, 60, 55, 51, FSM_NO_TRANSITION } },
    // PSTATE_RECEIVE_SERVE
    { Ai_StartWaiting, NULL, Ai_CoverFreeSide, Player_RestartStance, Player_ChangeStance, NULL,
      { 3, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_MINE
    { NULL, NULL, Ai_TakeFirstTouch, NULL, NULL, NULL,
      { 24, 39, 42, 7, 13, 11, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_PARTNERS
    { Ai_ChooseAskedPlace, NULL, Ai_RunToAskedPlace, VB_SMP_EntryHimHitWait1, NULL,
      VB_PlyrHit_ShowSafePosition,
      { 24, 13, 39, 10, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_OPEN
    { Ai_ClearShot, NULL, Ai_UpdateFirstTouch, Hit_Stop, NULL, NULL,
      { 42, 74, 75, 7, 10, 11, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForFirstTouch, NULL, Hit_Wait,
      { 65, 71, 8, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 65, 9, 71, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, Hit_UpdateButton,
      { 24, 34, 92, 93, 12, 56, 65, 71, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 24, 34, 93, 12, FSM_NO_TRANSITION } },
    // PSTATE_FIRST_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_SECOND_MINE
    { Ai_ClearShot, NULL, Ai_TakeSecondTouch, NULL, NULL, NULL,
      { 24, 40, 42, 14, 91, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 24, 18, 52, 91, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_OPEN
    { Ai_ClearShot, NULL, Ai_UpdateSecondTouch, NULL, NULL, NULL,
      { 42, 14, 61, 62, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForSecondTouch, NULL, Hit_Wait,
      { 65, 15, 72, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 65, 16, 72, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, Hit_UpdateButton,
      { 24, 35, 93, 17, 57, 65, 72, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 24, 35, 93, 17, FSM_NO_TRANSITION } },
    // PSTATE_SECOND_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_THIRD_MINE
    { Ai_ClearShot, NULL, Ai_TakeThirdTouch, NULL, NULL, NULL,
      { 24, 41, 42, 19, FSM_NO_TRANSITION } },
    // PSTATE_THIRD_PARTNERS
    { NULL, NULL, Ai_Cover, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 24, 53, FSM_NO_TRANSITION } },
    // PSTATE_THIRD_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForReturn, NULL, Hit_Wait,
      { 65, 20, 73, FSM_NO_TRANSITION } },
    // PSTATE_THIRD_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 65, 21, 73, FSM_NO_TRANSITION } },
    // PSTATE_THIRD_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, Hit_UpdateButton,
      { 36, 22, 58, 65, 73, FSM_NO_TRANSITION } },
    // PSTATE_THIRD_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 80, 36, 22, FSM_NO_TRANSITION } },
    // PSTATE_THIRD_MISSED
    { Ai_ClearShot, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_ATTACK_GO
    { Ai_ChooseAim, NULL, Ai_AimAttack, Attack_EnterGo, NULL, Attack_UpdateGo,
      { 65, 44, 73, FSM_NO_TRANSITION } },
    // PSTATE_ATTACK_SWING
    { NULL, NULL, Ai_AimAttack, Attack_EnterSwing, NULL, Attack_UpdateAim,
      { 65, 45, 73, FSM_NO_TRANSITION } },
    // PSTATE_ATTACK_HIT
    { NULL, Ai_ClearShot, Ai_AimAttack, NULL, Attack_ExitHit, Attack_UpdateAim,
      { 22, 59, 65, 73, FSM_NO_TRANSITION } },
    // PSTATE_ATTACK_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 81, 82, 78, 79, 80, 22, FSM_NO_TRANSITION } },
    // PSTATE_FOURTH_MINE
    { Ai_ClearShot, NULL, Ai_StandStill, NULL, NULL, NULL,
      { 83, 42, FSM_NO_TRANSITION } },
    // PSTATE_FOURTH_PARTNERS
    { NULL, NULL, Ai_StandStill, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { FSM_NO_TRANSITION } },
    // PSTATE_FOURTH_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForReturn, NULL, Hit_Wait,
      { 84, FSM_NO_TRANSITION } },
    // PSTATE_FOURTH_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 85, FSM_NO_TRANSITION } },
    // PSTATE_FOURTH_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 86, FSM_NO_TRANSITION } },
    // PSTATE_FOURTH_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_COVER
    { NULL, NULL, Ai_Cover, NULL, NULL, NULL,
      { 24, 87, 88, 89, FSM_NO_TRANSITION } },
    // PSTATE_GIVE_UP
    { Ai_ClearShot, NULL, NULL, Hit_GiveUp, NULL, NULL,
      { 66, 90, 68, 94, FSM_NO_TRANSITION } },
    // PSTATE_POINT_OVER
    { NULL, NULL, Ai_StandStill, VB_SMP_SetRallyFinished, NULL, VB_SMP_RallyOver,
      { 95, 70, FSM_NO_TRANSITION } },
    // PSTATE_STAND
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_FACE_UMPIRE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_MATCH_NONE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plMatchFsm = {
    g_plMatchStates - PSTATE_SERVE_CHOOSE,
    g_plMatchTransitions,
    PlMatch_UpdateState,
    g_plMatchGlobalTransitions,
    PSTATE_SERVE_CHOOSE,
    PSTATE_MATCH_NONE
};

/* How the player moves in his state, for sPlayer.movement. MOVEMENT_BLOCK is only for the wait at the net: a
   block itself is MOVEMENT_NORMAL. */
static eMovement PlMatch_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_SERVE_CHOOSE:
            return MOVEMENT_SERVE;
        case PSTATE_SERVE_GAUGE:
        case PSTATE_SERVE_SECOND_GAUGE:
        case PSTATE_SERVE_TOSS:
        case PSTATE_SERVE_HIT:
            return MOVEMENT_CPU_CTRL_SERVE;
        case PSTATE_PARTNER_SERVES:
        case PSTATE_RECEIVE_SERVE:
            return MOVEMENT_RECEIVE;
        case PSTATE_FIRST_GO:
        case PSTATE_FIRST_SWING:
        case PSTATE_FIRST_HIT:
        case PSTATE_FIRST_AFTER:
        case PSTATE_SECOND_GO:
        case PSTATE_SECOND_SWING:
        case PSTATE_SECOND_HIT:
        case PSTATE_SECOND_AFTER:
        case PSTATE_THIRD_GO:
        case PSTATE_THIRD_SWING:
        case PSTATE_THIRD_HIT:
        case PSTATE_THIRD_AFTER:
        case PSTATE_ATTACK_GO:
        case PSTATE_ATTACK_SWING:
        case PSTATE_ATTACK_HIT:
        case PSTATE_ATTACK_AFTER:
        case PSTATE_FOURTH_GO:
        case PSTATE_FOURTH_SWING:
        case PSTATE_FOURTH_HIT:
        case PSTATE_FOURTH_AFTER:
            return MOVEMENT_CPU_CTRL;
        case PSTATE_NET_THEIR_FIRST:
        case PSTATE_NET_THEIR_SECOND:
        case PSTATE_NET_THEIR_THIRD:
            return MOVEMENT_BLOCK;
        case PSTATE_POINT_OVER:
        case PSTATE_STAND:
        case PSTATE_FACE_UMPIRE:
            return MOVEMENT_NO_CTRL;
    }
    return MOVEMENT_NORMAL;
}

/* What the buttons do in his state, and with BALL_ATTACKABLE on the ball: a touch may then be an attack. When
   both players of a pair may still take a ball, only one of them can act in each step, by turns: the other
   one gets ACTIONS_NONE. In PSTATE_FOURTH_MINE he gets it too, unless the ball may be attacked with. */
static eActionSet PlMatch_GetActionSet(sPlayer *player) {
    if ((g_game.stepCount & 1) == (player->index & PLAYER_PARTNER)
        && (player->state == PSTATE_FIRST_OPEN || player->state == PSTATE_SECOND_OPEN)) {
        if (g_players[player->index ^ PLAYER_PARTNER].state == PSTATE_FIRST_OPEN
            || g_players[player->index ^ PLAYER_PARTNER].state == PSTATE_SECOND_OPEN) {
            return ACTIONS_NONE;
        }
    }

    if (g_balls[player->ball].flags & BALL_ATTACKABLE) {
        if (player->state == PSTATE_FIRST_MINE || player->state == PSTATE_FIRST_OPEN
            || player->state == PSTATE_SECOND_OPEN || player->state == PSTATE_SECOND_MINE
            || player->state == PSTATE_THIRD_MINE || player->state == PSTATE_FOURTH_MINE) {
            return ACTIONS_ATTACK;
        }
        if (player->state == PSTATE_FIRST_GO || player->state == PSTATE_FIRST_SWING
            || player->state == PSTATE_FIRST_HIT
            || player->state == PSTATE_SECOND_GO || player->state == PSTATE_SECOND_SWING
            || player->state == PSTATE_SECOND_HIT || player->state == PSTATE_THIRD_GO
            || player->state == PSTATE_THIRD_SWING || player->state == PSTATE_THIRD_HIT
            || player->state == PSTATE_ATTACK_GO || player->state == PSTATE_ATTACK_HIT
            || player->state == PSTATE_ATTACK_SWING) {
            return ACTIONS_ATTACK;
        }
    } else {
        if (player->state == PSTATE_FIRST_MINE || player->state == PSTATE_FIRST_OPEN
            || player->state == PSTATE_SECOND_OPEN || player->state == PSTATE_FIRST_GO
            || player->state == PSTATE_FIRST_SWING || player->state == PSTATE_FIRST_HIT
            || player->state == PSTATE_SECOND_GO || player->state == PSTATE_SECOND_SWING
            || player->state == PSTATE_SECOND_HIT || player->state == PSTATE_SECOND_MINE) {
            return ACTIONS_PASS_OR_SET;
        }
        if (player->state == PSTATE_THIRD_MINE || player->state == PSTATE_THIRD_GO
            || player->state == PSTATE_THIRD_SWING || player->state == PSTATE_THIRD_HIT
            || player->state == PSTATE_FOURTH_GO || player->state == PSTATE_FOURTH_SWING
            || player->state == PSTATE_FOURTH_HIT || player->state == PSTATE_ATTACK_GO
            || player->state == PSTATE_ATTACK_SWING || player->state == PSTATE_ATTACK_HIT) {
            return ACTIONS_OVER;
        }
    }
    if (player->state == PSTATE_NET_THEIR_FIRST || player->state == PSTATE_NET_THEIR_SECOND
            || player->state == PSTATE_NET_THEIR_THIRD) {
        return ACTIONS_BLOCK;
    }
    if (player->state == PSTATE_SERVE_CHOOSE || player->state == PSTATE_SERVE_GAUGE
            || player->state == PSTATE_SERVE_TOSS || player->state == PSTATE_SERVE_HIT
            || player->state == PSTATE_SERVE_SECOND_GAUGE) {
        return ACTIONS_SERVE;
    }
    return ACTIONS_NONE;
}

/* What he may not cross: LIMITS_SERVE while he chooses a serve, LIMITS_COURT while he waits for one, and
   LIMITS_AREA in every other state. */
static ePlayerLimits PlMatch_GetLimits(sPlayer *player) {
    switch (player->state) {
        case PSTATE_SERVE_CHOOSE:
            return LIMITS_SERVE;
        case PSTATE_PARTNER_SERVES:
        case PSTATE_RECEIVE_SERVE:
            return LIMITS_COURT;
        case PSTATE_SERVE_GAUGE:
        case PSTATE_SERVE_SECOND_GAUGE:
        case PSTATE_SERVE_TOSS:
        case PSTATE_SERVE_HIT:
            return LIMITS_AREA;
    }
    return LIMITS_AREA;
}

/* Does his machine run before those of the players that answer FALSE, in the same step? It does in
   PSTATE_FIRST_HIT and PSTATE_SECOND_HIT, and in the ..._PARTNERS states, where his partner takes the
   touch. */
static int PlMatch_IsDependentState(sPlayer *player) {
    switch (player->state) {
        case PSTATE_FIRST_PARTNERS:
        case PSTATE_FIRST_HIT:
        case PSTATE_SECOND_PARTNERS:
        case PSTATE_SECOND_HIT:
        case PSTATE_THIRD_PARTNERS:
        case PSTATE_FOURTH_PARTNERS:
            return TRUE;
    }
    return FALSE;
}

/* Is he in one of the five states of the server? His partner does not count. */
static int PlMatch_IsServing(sPlayer *player) {
    return player->state < PSTATE_PARTNER_SERVES;
}

/* Is he in an attack, from when he goes for it until the hit? After the hit (PSTATE_ATTACK_AFTER) he is
   not. */
static int PlMatch_IsAttacking(sPlayer *player) {
    switch (player->state) {
        case PSTATE_ATTACK_GO:
        case PSTATE_ATTACK_SWING:
        case PSTATE_ATTACK_HIT:
            return TRUE;
        default:
            return FALSE;
    }
}

/* Gives the player the machine of this game. */
static void PlMatch_Init(sPlayer *player) {
    player->fsm = &g_plMatchFsm;
    player->state = PSTATE_MATCH_NONE;
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlMatch_SetState(sPlayer *player, u32 state) {
    sFsm *fsm = player->fsm;
    int isComputer = Player_IsComputer(player);
    u32 *currentState = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_SetState(state, fsm, currentState, isComputer);
}

/* Puts the player in `state` as if it came from the empty last one: the present state is not left. */
static void PlMatch_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_MATCH_NONE;
    PlMatch_SetState(player, state);
}

/* Puts the four players in their states for a serve, by g_match.server. It moves nobody. */
static void PlMatch_Start(void) {
    u32 server = g_match.server;

    PlMatch_Reset(&g_players[server], PSTATE_SERVE_CHOOSE);
    PlMatch_Reset(&g_players[server ^ PLAYER_PARTNER], PSTATE_PARTNER_SERVES);
    PlMatch_Reset(&g_players[server ^ PLAYER_TEAM], PSTATE_RECEIVE_SERVE);
    PlMatch_Reset(&g_players[server ^ (PLAYER_TEAM | PLAYER_PARTNER)], PSTATE_RECEIVE_SERVE);
    PlCond_SetName(g_plMatchName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlMatch_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlMatch_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlMatch_UpdateState(void) {
}

/* Enter handler of PSTATE_FIRST_PARTNERS: his partner takes the ball that comes over. One time in five he
   says VOICE_YOURS, and one in five his partner says VOICE_MINE. (prototype name) */
static void VB_SMP_EntryHimHitWait1(void) {
    int random = Random_GetMatchRange(0, 4);

    if (g_game.subGame != SUB_GAME_NERD_SMASH) {
        switch (random) {
            case 0:
                Sound_PlayVoice(g_player->index, VOICE_YOURS, TRUE, 0);
                break;
            case 1:
                Sound_PlayVoice(g_player->index ^ PLAYER_PARTNER, VOICE_MINE, TRUE, 0);
                break;
        }
    }
}

/* Enter handler of PSTATE_POINT_OVER, for each player: clears bPlayingRally, or bPlayingReplayRally if that
   one is clear already, so the first of the four ends the rally. In a replay, player 0 also makes the umpire
   show the result: in the match itself the states of the match do it. (prototype name) */
static void VB_SMP_SetRallyFinished(void) {
    if (g_player->index == 0) {
        if (g_game.flags & GAME_REPLAY) {
            Match_PlayUmpire();
        }
    }
    if (g_match.bPlayingRally) {
        g_match.bPlayingRally = FALSE;
    } else {
        g_match.bPlayingReplayRally = FALSE;
    }
    PlayerAnim_FreeClock(&g_player->anim);
    g_player->stanceTime = 0;
    VB_Anim_SubAnimStop(&g_player->anim, g_game.time, 3);
}

/* Does nothing. (prototype name) */
static void VB_SMP_RallyOver(void) {
}

/* Is the ball dead, before the point is over? (prototype name) */
static int VB_SMPGTransTest_BallsHitGround(void) {
    if (PlCond_IsBallDead() && g_player->state < PSTATE_POINT_OVER) {
        return TRUE;
    }
    return FALSE;
}

/* Did the ball go under the net, before the point is over? (prototype name) */
static int VB_SMPGTransTest_NetCrossError(void) {
    if (VB_SMPTransTest_NetCrossError() && g_player->state < PSTATE_POINT_OVER) {
        return TRUE;
    }
    return FALSE;
}

/* Did a player touch twice, before the point is over? (prototype name) */
static int VB_SMPGTransTest_2TouchError(void) {
    if (g_player->state < PSTATE_POINT_OVER) {
        if (PlCond_HasTwoTouches()) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Did a team touch four times, before the point is over? (prototype name) */
static int VB_SMPGTransTest_4TouchError(void) {
    if (g_player->state < PSTATE_POINT_OVER) {
        if (PlCond_HasFourTouches()) {
            return TRUE;
        }
    }
    return FALSE;
}
