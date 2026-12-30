// pltutpass.c -- players of the tutorial on passing
//
// Names are invented unless noted.

#include "ai.h"
#include "common.h"
#include "fsm.h"
#include "game.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutPass_Init(sPlayer *player);
static void PlTutPass_Reset(sPlayer *player, u32 state);
static void PlTutPass_Update(sPlayer *player, int runAi);
static eMovement PlTutPass_GetMovement(sPlayer *player);
static ePlayerLimits PlTutPass_GetLimits(sPlayer *player);
static int  PlTutPass_IsDependentState(sPlayer *player);
static void PlTutPass_Start(void);
static eActionSet PlTutPass_GetActionSet(sPlayer *player);
static int  PlTutPass_IsServing(sPlayer *player);
static int  PlTutPass_IsAttacking(sPlayer *player);
static int  VB_SMPT3TransTest_IFinishedHit1(void);
static int  VB_SMPT3TransTest_PartnersHitBall1(void);
static int  VB_SMPT3TransTest_PartnersAttackHitBall1(void);
static int  VB_SMPT3TransTest_IFinishedAttackHit1(void);
static int  VB_SMPT3TransTest_IFinishedFinalPass1(void);
static int  VB_SMPT3TransTest_PartnersFinalPassBall1(void);
static void VB_SMPT3_MeHit1_Waiting(void);
static void VB_SMT3_AIHit_HimHit_ChooseIdealIndex(void);
static void VB_SMPT3_Entry_PostContact1(void);
static void VB_SMPT3_MeHit2_Waiting(void);
static void VB_SMPT3_Entry_PostContact2(void);
static void VB_SMPT3_MeHit3_Waiting(void);
static void VB_SMPT3_Entry_MeHit3(void);
static void VB_SMPT3_Entry_HimHit3(void);
static void PlTutPass_ResetPlayer(void);
static void PlTutPass_UpdateState(void);

char g_plTutPassName[40] = "NULL";

sPlayerMode g_plTutPassMode = {
    PlTutPass_Init,
    PlTutPass_Reset,
    PlTutPass_Update,
    PlTutPass_GetMovement,
    PlTutPass_GetLimits,
    PlTutPass_IsDependentState,
    PlTutPass_Start,
    PlTutPass_GetActionSet,
    PlTutPass_IsServing,
    PlTutPass_IsAttacking
};

sFsmTransition g_plTutPassTransitions[] = {
    /*  0 */ { PlCond_HasChosenHit, PSTATE_TUT_PASS_FIRST_GO },
    /*  1 */ { PlCond_IsSwingTime, PSTATE_TUT_PASS_FIRST_SWING },
    /*  2 */ { PlCond_HasHit, PSTATE_TUT_PASS_FIRST_HIT },
    /*  3 */ { PlCond_IsFirstNext, PSTATE_TUT_PASS_NONE },
    /*  4 */ { VB_SMPT3TransTest_IFinishedHit1, PSTATE_TUT_PASS_SECOND_PARTNERS },
    /*  5 */ { PlCond_HasJustTouched, PSTATE_TUT_PASS_FIRST_AFTER },
    /*  6 */ { PlCond_HasChangedAction, PSTATE_TUT_PASS_FIRST_MINE },
    /*  7 */ { PlCond_HasTouched, PSTATE_TUT_PASS_NONE },
    /*  8 */ { VB_SMPT3TransTest_IFinishedHit1, PSTATE_TUT_PASS_SECOND_PARTNERS },
    /*  9 */ { VB_SMPT3TransTest_PartnersHitBall1, PSTATE_TUT_PASS_SECOND_MINE },
    /* 10 */ { PlCond_HasChosenHit, PSTATE_TUT_PASS_SECOND_GO },
    /* 11 */ { PlCond_IsSwingTime, PSTATE_TUT_PASS_SECOND_SWING },
    /* 12 */ { PlCond_HasHitSecond, PSTATE_TUT_PASS_SECOND_HIT },
    /* 13 */ { PlCond_HasJustTouched, PSTATE_TUT_PASS_SECOND_AFTER },
    /* 14 */ { VB_SMPT3TransTest_PartnersHitBall1, PSTATE_TUT_PASS_FIRST_MINE },
    /* 15 */ { PlCond_HasTouched, PSTATE_TUT_PASS_SECOND_PARTNERS },
    /* 16 */ { PlCond_HasChosenHit, PSTATE_TUT_PASS_ATTACK_GO },
    /* 17 */ { PlCond_IsSwingTime, PSTATE_TUT_PASS_ATTACK_SWING },
    /* 18 */ { PlCond_HasHitSecond, PSTATE_TUT_PASS_ATTACK_HIT },
    /* 19 */ { PlCond_HasJustTouched, PSTATE_TUT_PASS_ATTACK_AFTER },
    /* 20 */ { VB_SMPT3TransTest_PartnersAttackHitBall1, PSTATE_TUT_PASS_NONE },
    /* 21 */ { PlCond_HasTouched, PSTATE_TUT_PASS_NONE },    // no state uses it
    /* 22 */ { VB_SMPT3TransTest_IFinishedAttackHit1, PSTATE_TUT_PASS_NONE },
    /* 23 */ { VB_SMPT3TransTest_IFinishedFinalPass1, PSTATE_TUT_PASS_ATTACK_PARTNERS },
    /* 24 */ { VB_SMPT3TransTest_PartnersFinalPassBall1, PSTATE_TUT_PASS_ATTACK_MINE }
};

u32 g_plTutPassGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutPassStates[] = {
    // PSTATE_TUT_PASS_FIRST_MINE
    { NULL, NULL, VB_SMPT3_MeHit1_Waiting, NULL, NULL, NULL,
      { 0, 7, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_FIRST_PARTNERS
    { VB_SMT3_AIHit_HimHit_ChooseIdealIndex, NULL, Ai_RunToAskedPlace, NULL, NULL,
      VB_PlyrHit_ShowSafePosition,
      { 9, 24, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_FIRST_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForFirstTouch, NULL, Hit_Wait,
      { 1, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_FIRST_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 2, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_FIRST_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 5, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_FIRST_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, VB_SMPT3_Entry_PostContact1, Hit_Stop, NULL,
      { 3, 4, 23, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_FIRST_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_MINE
    { NULL, NULL, VB_SMPT3_MeHit2_Waiting, NULL, NULL, NULL,
      { 10, 15, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 14, 24, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForSecondTouch, NULL, Hit_Wait,
      { 11, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 12, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 13, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, VB_SMPT3_Entry_PostContact2, Hit_Stop, NULL,
      { 8, 23, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_SECOND_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_MINE
    { NULL, NULL, VB_SMPT3_MeHit3_Waiting, VB_SMPT3_Entry_MeHit3, NULL, NULL,
      { 16, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, VB_SMPT3_Entry_HimHit3, NULL, VB_PlyrHit_ShowSafePosition,
      { 20, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_GO
    { Ai_ChooseAim, NULL, Ai_AimAttack, Attack_EnterGo, NULL, Attack_UpdateGo,
      { 17, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_SWING
    { NULL, NULL, Ai_AimAttack, Attack_EnterSwing, NULL, Attack_UpdateAim,
      { 18, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_HIT
    { NULL, Ai_ClearShot, Ai_AimAttack, NULL, Attack_ExitHit, Attack_UpdateAim,
      { 19, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 22, FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_ATTACK_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_PASS_NONE
    { NULL, NULL, NULL, PlTutPass_ResetPlayer, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutPassFsm = {
    g_plTutPassStates - PSTATE_TUT_PASS_FIRST_MINE,
    g_plTutPassTransitions,
    PlTutPass_UpdateState,
    g_plTutPassGlobalTransitions,
    PSTATE_TUT_PASS_FIRST_MINE,
    PSTATE_TUT_PASS_NONE
};

/* How the player moves in his state, for sPlayer.movement: MOVEMENT_NORMAL in all of them but
   PSTATE_TUT_PASS_NONE, where he stays where he is. */
static eMovement PlTutPass_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_PASS_FIRST_MINE:
        case PSTATE_TUT_PASS_FIRST_PARTNERS:
        case PSTATE_TUT_PASS_FIRST_GO:
        case PSTATE_TUT_PASS_FIRST_SWING:
        case PSTATE_TUT_PASS_FIRST_HIT:
        case PSTATE_TUT_PASS_FIRST_AFTER:
        case PSTATE_TUT_PASS_FIRST_MISSED:
        case PSTATE_TUT_PASS_SECOND_MINE:
        case PSTATE_TUT_PASS_SECOND_PARTNERS:
        case PSTATE_TUT_PASS_SECOND_GO:
        case PSTATE_TUT_PASS_SECOND_SWING:
        case PSTATE_TUT_PASS_SECOND_HIT:
        case PSTATE_TUT_PASS_SECOND_AFTER:
        case PSTATE_TUT_PASS_SECOND_MISSED:
        case PSTATE_TUT_PASS_ATTACK_MINE:
        case PSTATE_TUT_PASS_ATTACK_PARTNERS:
        case PSTATE_TUT_PASS_ATTACK_GO:
        case PSTATE_TUT_PASS_ATTACK_SWING:
        case PSTATE_TUT_PASS_ATTACK_HIT:
        case PSTATE_TUT_PASS_ATTACK_AFTER:
        case PSTATE_TUT_PASS_ATTACK_MISSED:
            return MOVEMENT_NORMAL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do in his state: pass until touch number sTutPass.touchesAsked, and attack in that one.
   ACTIONS_NONE after his touch, and while the ball is his partner's. */
static eActionSet PlTutPass_GetActionSet(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_PASS_FIRST_MINE:
        case PSTATE_TUT_PASS_FIRST_GO:
        case PSTATE_TUT_PASS_FIRST_SWING:
        case PSTATE_TUT_PASS_FIRST_HIT:
        case PSTATE_TUT_PASS_SECOND_MINE:
        case PSTATE_TUT_PASS_SECOND_GO:
        case PSTATE_TUT_PASS_SECOND_SWING:
        case PSTATE_TUT_PASS_SECOND_HIT:
            return ACTIONS_PASS;
        case PSTATE_TUT_PASS_ATTACK_MINE:
        case PSTATE_TUT_PASS_ATTACK_GO:
        case PSTATE_TUT_PASS_ATTACK_SWING:
        case PSTATE_TUT_PASS_ATTACK_HIT:
            return ACTIONS_ATTACK;
        default:
            return ACTIONS_NONE;
    }
}

static ePlayerLimits PlTutPass_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

/* Does his machine run before those of the players that answer FALSE, in the same step? It does in the swing
   of a pass, and while the ball is his partner's. */
static int PlTutPass_IsDependentState(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_PASS_FIRST_PARTNERS:
        case PSTATE_TUT_PASS_FIRST_SWING:
        case PSTATE_TUT_PASS_SECOND_PARTNERS:
        case PSTATE_TUT_PASS_SECOND_SWING:
        case PSTATE_TUT_PASS_ATTACK_PARTNERS:
            return TRUE;
    }
    return FALSE;
}

static int PlTutPass_IsServing(sPlayer *player) {
    return FALSE;
}

/* Is he in an attack, from when he goes for it until the hit? After it he is not. */
static int PlTutPass_IsAttacking(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_PASS_ATTACK_GO:
        case PSTATE_TUT_PASS_ATTACK_SWING:
        case PSTATE_TUT_PASS_ATTACK_HIT:
            return TRUE;
        default:
            return FALSE;
    }
}

/* Gives the player the machine of this game. */
static void PlTutPass_Init(sPlayer *player) {
    player->fsm = &g_plTutPassFsm;
    player->state = PSTATE_TUT_PASS_NONE;
    player->speechSoundSource = -1;
    PlTutPass_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutPass_SetState(sPlayer *player, u32 state) {
    sFsm *fsm = player->fsm;
    int isComputer = Player_IsComputer(player);
    u32 *currentState = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_SetState(state, fsm, currentState, isComputer);
}

/* Puts the player in `state` as if it came from the last one, which has no exit handler: the present state is
   not left. */
static void PlTutPass_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_PASS_NONE;
    PlTutPass_SetState(player, state);
}

static void PlTutPass_Start(void) {
    PlTutPass_Reset(&g_players[0], PSTATE_TUT_PASS_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutPassName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutPass_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutPass_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutPass_UpdateState(void) {
}

/* Enter handler of PSTATE_TUT_PASS_NONE: clears the action, the input and the script of the current player
   (g_player), and gives his ball BALL_FLAGS_RESET, and takes BALL_ATTACKABLE from it. gVBPlyrHit and the
   controls are cleared for player 0, whoever the current one is. */
static void PlTutPass_ResetPlayer(void) {
    sPlayer *player = g_player;

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    g_balls[player->ball].flags &= ~BALL_ATTACKABLE;
    gVBPlyrHit[0].flags = 0;
    Controls_ClearPlayer(0);
}

/* Enter handler of the A.I. in PSTATE_TUT_PASS_FIRST_PARTNERS: he asks for the ball at place 0, the first of
   three. Ai_RunToAskedPlace() takes him there. (prototype name) */
static void VB_SMT3_AIHit_HimHit_ChooseIdealIndex(void) {
    g_player->chosenIdealPosition = 0;
}

/* Does nothing. (prototype name) */
static void VB_SMPT3_Entry_PostContact1(void) {
}

/* Does nothing. (prototype name) */
static void VB_SMPT3_Entry_PostContact2(void) {
}

/* Enter handler of PSTATE_TUT_PASS_ATTACK_MINE; nothing is left of it. (prototype name) */
static void VB_SMPT3_Entry_MeHit3(void) {
    u32 i;

    for (i = 0; i < g_player->index; i++) {
        // retail runs this loop: its body was compiled out
    }
}

/* Enter handler of PSTATE_TUT_PASS_ATTACK_PARTNERS; nothing is left of it. (prototype name) */
static void VB_SMPT3_Entry_HimHit3(void) {
    u32 i;

    for (i = 0; i < g_player->index; i++) {
        // retail runs this loop: its body was compiled out
    }
}

/* What the A.I. does in PSTATE_TUT_PASS_FIRST_MINE: goes for the ball and presses CROSS, for a pass.
   (prototype name) */
static void VB_SMPT3_MeHit1_Waiting(void) {
    Ai_MoveToBall();
    Ai_ChooseShot(AI_SHOT_CROSS);
    Ai_PressShot();
}

/* What the A.I. does in PSTATE_TUT_PASS_SECOND_MINE: goes for the ball and presses CROSS, for a pass.
   (prototype name) */
static void VB_SMPT3_MeHit2_Waiting(void) {
    Ai_MoveToBall();
    Ai_ChooseShot(AI_SHOT_CROSS);
    Ai_PressShot();
}

/* What the A.I. does in PSTATE_TUT_PASS_ATTACK_MINE: goes for the ball and presses CROSS, which asks for a
   power attack here (PlTutPass_GetActionSet()). (prototype name) */
static void VB_SMPT3_MeHit3_Waiting(void) {
    Ai_MoveToBall();
    Ai_ChooseShot(AI_SHOT_CROSS);
    Ai_PressShot();
}

/* Was CROSS pressed? Nothing uses it. (prototype name) */
int VB_SMPT3TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS);
}

/* Is the player free after his touch, with the next one still before the attack, which is number
   sTutPass.touchesAsked? (prototype name) */
static int VB_SMPT3TransTest_IFinishedHit1(void) {
    if (g_teams[0].touches < g_tutPass.touchesAsked) {
        if (PlCond_IsFree()) {
            u32 i;

            for (i = 0; i < g_player->index; i++) {
                // retail runs this loop: its body was compiled out
            }
            return TRUE;
        }
    }
    return FALSE;
}

/* Did the partner touch the ball last, with the next touch still before the attack, which is number
   sTutPass.touchesAsked? (prototype name) */
static int VB_SMPT3TransTest_PartnersHitBall1(void) {
    if (g_teams[0].touches < g_tutPass.touchesAsked) {
        if (PlCond_PartnerTouchedLast()) {
            u32 i;

            for (i = 0; i < g_player->index; i++) {
                // retail runs this loop: its body was compiled out
            }
            return TRUE;
        }
    }
    return FALSE;
}

/* Is the player free after the last pass? It does not ask which pass it was: the states try
   VB_SMPT3TransTest_IFinishedHit1() first. (prototype name) */
static int VB_SMPT3TransTest_IFinishedFinalPass1(void) {
    if (PlCond_IsFree()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Did the partner touch the ball last, on the last pass? It does not ask which pass it was: the states try
   VB_SMPT3TransTest_PartnersHitBall1() first. (prototype name) */
static int VB_SMPT3TransTest_PartnersFinalPassBall1(void) {
    if (PlCond_PartnerTouchedLast()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Is the player free after the attack? (prototype name) */
static int VB_SMPT3TransTest_IFinishedAttackHit1(void) {
    if (PlCond_IsFree()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Did the partner touch the ball last, on the attack? (prototype name) */
static int VB_SMPT3TransTest_PartnersAttackHitBall1(void) {
    if (PlCond_PartnerTouchedLast()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}
