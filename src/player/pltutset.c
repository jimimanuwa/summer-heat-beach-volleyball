// pltutset.c -- players of the tutorial on setting
//
// Names are invented unless noted.

#include "ai.h"
#include "common.h"
#include "fsm.h"
#include "game.h"
#include "gstate.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutSet_Init(sPlayer *player);
static void PlTutSet_Reset(sPlayer *player, u32 state);
static void PlTutSet_Update(sPlayer *player, int runAi);
static eMovement PlTutSet_GetMovement(sPlayer *player);
static ePlayerLimits PlTutSet_GetLimits(sPlayer *player);
static int  PlTutSet_IsDependentState(sPlayer *player);
static void PlTutSet_Start(void);
static eActionSet PlTutSet_GetActionSet(sPlayer *player);
static int  PlTutSet_IsServing(sPlayer *player);
static int  PlTutSet_IsAttacking(sPlayer *player);
static int  VB_SMPT4TransTest_IFinishedHit1(void);
static int  VB_SMPT4TransTest_PartnersHitBall1(void);
static int  VB_SMPT4TransTest_PartnersAttackHitBall1(void);
static int  VB_SMPT4TransTest_IFinishedAttackHit1(void);
static int  VB_SMPT4TransTest_IFinishedFinalSet1(void);
static int  VB_SMPT4TransTest_PartnersFinalSetBall1(void);
static void VB_SMPT4_MeHit1_Waiting(void);
static void VB_SMPT4_MeHit2_Waiting(void);
static void VB_SMPT4_MeHit3_Waiting(void);
static void PlTutSet_ResetPlayer(void);
static void PlTutSet_UpdateState(void);

char g_plTutSetName[40] = "NULL";

sPlayerMode g_plTutSetMode = {
    PlTutSet_Init,
    PlTutSet_Reset,
    PlTutSet_Update,
    PlTutSet_GetMovement,
    PlTutSet_GetLimits,
    PlTutSet_IsDependentState,
    PlTutSet_Start,
    PlTutSet_GetActionSet,
    PlTutSet_IsServing,
    PlTutSet_IsAttacking
};

sFsmTransition g_plTutSetTransitions[] = {
    /*  0 */ { PlCond_HasChosenHit, PSTATE_TUT_SET_FIRST_GO },
    /*  1 */ { PlCond_IsSwingTime, PSTATE_TUT_SET_FIRST_SWING },
    /*  2 */ { PlCond_HasHit, PSTATE_TUT_SET_FIRST_HIT },
    /*  3 */ { PlCond_IsFirstNext, PSTATE_TUT_SET_NONE },
    /*  4 */ { VB_SMPT4TransTest_IFinishedHit1, PSTATE_TUT_SET_SECOND_PARTNERS },
    /*  5 */ { PlCond_HasJustTouched, PSTATE_TUT_SET_FIRST_AFTER },
    /*  6 */ { PlCond_HasChangedAction, PSTATE_TUT_SET_FIRST_MINE },
    /*  7 */ { PlCond_HasTouched, PSTATE_TUT_SET_SECOND_PARTNERS },
    /*  8 */ { PlCond_IsFree, PSTATE_TUT_SET_SECOND_PARTNERS },
    /*  9 */ { VB_SMPT4TransTest_PartnersHitBall1, PSTATE_TUT_SET_SECOND_MINE },
    /* 10 */ { PlCond_HasChosenHit, PSTATE_TUT_SET_SECOND_GO },
    /* 11 */ { PlCond_IsSwingTime, PSTATE_TUT_SET_SECOND_SWING },
    /* 12 */ { PlCond_HasHitSecond, PSTATE_TUT_SET_SECOND_HIT },
    /* 13 */ { PlCond_HasJustTouched, PSTATE_TUT_SET_SECOND_AFTER },
    /* 14 */ { VB_SMPT4TransTest_PartnersHitBall1, PSTATE_TUT_SET_FIRST_MINE },
    /* 15 */ { PlCond_HasTouched, PSTATE_TUT_SET_SECOND_PARTNERS },
    /* 16 */ { PlCond_HasChosenHit, PSTATE_TUT_SET_ATTACK_GO },
    /* 17 */ { PlCond_IsSwingTime, PSTATE_TUT_SET_ATTACK_SWING },
    /* 18 */ { PlCond_HasHitSecond, PSTATE_TUT_SET_ATTACK_HIT },
    /* 19 */ { PlCond_HasJustTouched, PSTATE_TUT_SET_ATTACK_AFTER },
    /* 20 */ { VB_SMPT4TransTest_PartnersAttackHitBall1, PSTATE_TUT_SET_NONE },
    /* 21 */ { PlCond_HasTouched, PSTATE_TUT_SET_NONE },    // no state uses it
    /* 22 */ { VB_SMPT4TransTest_IFinishedAttackHit1, PSTATE_TUT_SET_NONE },
    /* 23 */ { VB_SMPT4TransTest_IFinishedFinalSet1, PSTATE_TUT_SET_ATTACK_PARTNERS },
    /* 24 */ { VB_SMPT4TransTest_PartnersFinalSetBall1, PSTATE_TUT_SET_ATTACK_MINE }
};

u32 g_plTutSetGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutSetStates[] = {
    // PSTATE_TUT_SET_FIRST_MINE
    { NULL, NULL, VB_SMPT4_MeHit1_Waiting, NULL, NULL, NULL,
      { 0, 7, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_FIRST_PARTNERS
    { Ai_ChooseAskedPlace, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 24, 9, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_FIRST_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForFirstTouch, NULL, Hit_Wait,
      { 1, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_FIRST_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 2, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_FIRST_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 5, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_FIRST_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 23, 3, 4, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_FIRST_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_MINE
    { NULL, NULL, VB_SMPT4_MeHit2_Waiting, NULL, NULL, NULL,
      { 10, 15, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 24, 14, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForSecondTouch, NULL, Hit_Wait,
      { 11, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 12, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 13, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 23, 8, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_SECOND_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_MINE
    { NULL, NULL, VB_SMPT4_MeHit3_Waiting, NULL, NULL, NULL,
      { 16, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 20, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_GO
    { Ai_ChooseAim, NULL, Ai_AimAttack, Attack_EnterGo, NULL, Attack_UpdateGo,
      { 17, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_SWING
    { NULL, NULL, Ai_AimAttack, Attack_EnterSwing, NULL, Attack_UpdateAim,
      { 18, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_HIT
    { NULL, Ai_ClearShot, Ai_AimAttack, NULL, Attack_ExitHit, Attack_UpdateAim,
      { 19, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 22, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_ATTACK_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SET_NONE
    { NULL, NULL, NULL, PlTutSet_ResetPlayer, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutSetFsm = {
    g_plTutSetStates - PSTATE_TUT_SET_FIRST_MINE,
    g_plTutSetTransitions,
    PlTutSet_UpdateState,
    g_plTutSetGlobalTransitions,
    PSTATE_TUT_SET_FIRST_MINE,
    PSTATE_TUT_SET_NONE
};

/* How the player moves in his state, for sPlayer.movement: MOVEMENT_NORMAL in all of them but
   PSTATE_TUT_SET_NONE, where he stays where he is. */
static eMovement PlTutSet_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_SET_FIRST_MINE:
        case PSTATE_TUT_SET_FIRST_PARTNERS:
        case PSTATE_TUT_SET_FIRST_GO:
        case PSTATE_TUT_SET_FIRST_SWING:
        case PSTATE_TUT_SET_FIRST_HIT:
        case PSTATE_TUT_SET_FIRST_AFTER:
        case PSTATE_TUT_SET_FIRST_MISSED:
        case PSTATE_TUT_SET_SECOND_MINE:
        case PSTATE_TUT_SET_SECOND_PARTNERS:
        case PSTATE_TUT_SET_SECOND_GO:
        case PSTATE_TUT_SET_SECOND_SWING:
        case PSTATE_TUT_SET_SECOND_HIT:
        case PSTATE_TUT_SET_SECOND_AFTER:
        case PSTATE_TUT_SET_SECOND_MISSED:
        case PSTATE_TUT_SET_ATTACK_MINE:
        case PSTATE_TUT_SET_ATTACK_PARTNERS:
        case PSTATE_TUT_SET_ATTACK_GO:
        case PSTATE_TUT_SET_ATTACK_SWING:
        case PSTATE_TUT_SET_ATTACK_HIT:
        case PSTATE_TUT_SET_ATTACK_AFTER:
        case PSTATE_TUT_SET_ATTACK_MISSED:
            return MOVEMENT_NORMAL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do in his state: set, or attack once the sets that were asked for are made, and the same
   just after his touch. ACTIONS_NONE while the ball is his partner's, and in PSTATE_TUT_SET_NONE. */
static eActionSet PlTutSet_GetActionSet(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_SET_FIRST_MINE:
        case PSTATE_TUT_SET_FIRST_GO:
        case PSTATE_TUT_SET_FIRST_SWING:
        case PSTATE_TUT_SET_FIRST_HIT:
        case PSTATE_TUT_SET_FIRST_AFTER:
        case PSTATE_TUT_SET_FIRST_MISSED:
        case PSTATE_TUT_SET_SECOND_MINE:
        case PSTATE_TUT_SET_SECOND_GO:
        case PSTATE_TUT_SET_SECOND_SWING:
        case PSTATE_TUT_SET_SECOND_HIT:
        case PSTATE_TUT_SET_SECOND_AFTER:
        case PSTATE_TUT_SET_SECOND_MISSED:
            return ACTIONS_SET;
        case PSTATE_TUT_SET_ATTACK_MINE:
        case PSTATE_TUT_SET_ATTACK_GO:
        case PSTATE_TUT_SET_ATTACK_SWING:
        case PSTATE_TUT_SET_ATTACK_HIT:
        case PSTATE_TUT_SET_ATTACK_AFTER:
        case PSTATE_TUT_SET_ATTACK_MISSED:
            return ACTIONS_ATTACK;
        default:
            return ACTIONS_NONE;
    }
}

static ePlayerLimits PlTutSet_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

/* Does his machine run before those of the players that answer FALSE, in the same step? It does in the hit of
   a set, and while the ball is his partner's. */
static int PlTutSet_IsDependentState(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_SET_FIRST_PARTNERS:
        case PSTATE_TUT_SET_FIRST_HIT:
        case PSTATE_TUT_SET_SECOND_PARTNERS:
        case PSTATE_TUT_SET_SECOND_HIT:
        case PSTATE_TUT_SET_ATTACK_PARTNERS:
            return TRUE;
    }
    return FALSE;
}

static int PlTutSet_IsServing(sPlayer *player) {
    return FALSE;
}

/* Is he in an attack, from when he goes for it until the hit? After it he is not. */
static int PlTutSet_IsAttacking(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_SET_ATTACK_GO:
        case PSTATE_TUT_SET_ATTACK_SWING:
        case PSTATE_TUT_SET_ATTACK_HIT:
            return TRUE;
        default:
            return FALSE;
    }
}

/* Gives the player the machine of this game. */
static void PlTutSet_Init(sPlayer *player) {
    player->fsm = &g_plTutSetFsm;
    player->state = PSTATE_TUT_SET_NONE;
    player->speechSoundSource = -1;
    PlTutSet_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutSet_SetState(sPlayer *player, u32 state) {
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
static void PlTutSet_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_SET_NONE;
    PlTutSet_SetState(player, state);
}

static void PlTutSet_Start(void) {
    PlTutSet_Reset(&g_players[0], PSTATE_TUT_SET_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutSetName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutSet_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutSet_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutSet_UpdateState(void) {
}

/* Enter handler of PSTATE_TUT_SET_NONE: clears the action, the input and the script of the current player
   (g_player), and gives his ball BALL_FLAGS_RESET, and takes BALL_ATTACKABLE from it. gVBPlyrHit and the
   controls are cleared for player 0, whoever the current one is. */
static void PlTutSet_ResetPlayer(void) {
    sPlayer *player = g_player;

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    g_balls[player->ball].flags &= ~BALL_ATTACKABLE;
    gVBPlyrHit[0].flags = 0;
    Controls_ClearPlayer(0);
}

/* What the A.I. does in PSTATE_TUT_SET_FIRST_MINE: goes for the ball and presses SQUARE, for a set.
   (prototype name) */
static void VB_SMPT4_MeHit1_Waiting(void) {
    Ai_MoveToBall();
    Ai_ChooseShot(AI_SHOT_SQUARE);
    Ai_PressShot();
}

/* What the A.I. does in PSTATE_TUT_SET_SECOND_MINE: goes for the ball and presses SQUARE, for a set.
   (prototype name) */
static void VB_SMPT4_MeHit2_Waiting(void) {
    Ai_MoveToBall();
    Ai_ChooseShot(AI_SHOT_SQUARE);
    Ai_PressShot();
}

/* What the A.I. does in PSTATE_TUT_SET_ATTACK_MINE: goes for the ball and presses SQUARE, which asks for an
   aimed attack here (PlTutSet_GetActionSet()). (prototype name) */
static void VB_SMPT4_MeHit3_Waiting(void) {
    Ai_MoveToBall();
    Ai_ChooseShot(AI_SHOT_SQUARE);
    Ai_PressShot();
}

/* Was CROSS or START pressed? Nothing uses it. (prototype name) */
int VB_SMPT4TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}

/* Are there more sets to make? FALSE in the basic tutorial, from the start: sTeam.touches counts the next
   touch too, so it is not below the 1 of touchesAsked. In the advanced one, TRUE in the states before
   GSTATE_TUT_SET_NORMAL_SET_1_FAIL, and then while fewer than touchesAsked marked places are reached.
   (invented name) */
static int PlTutSet_AreSetsLeft(void) {
    if (Tutorial_IsBasic()) {
        if (g_teams[0].touches < g_tutSet.touchesAsked) {
            return TRUE;
        }
    } else if (Tutorial_IsAdvanced()) {
        if (g_tutSet.state < GSTATE_TUT_SET_NORMAL_SET_1_FAIL) {
            return TRUE;
        }
        if (g_tutSet.numReached < g_tutSet.touchesAsked) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Are the sets that were asked for made? In the basic tutorial, after the first touch. In the advanced one,
   when touchesAsked marked places are reached, but also in the states before
   GSTATE_TUT_SET_NORMAL_SET_1_FAIL, where PlTutSet_AreSetsLeft() is TRUE too. (invented name) */
static int PlTutSet_AreSetsDone(void) {
    if (Tutorial_IsBasic()) {
        if (g_teams[0].touches > g_tutSet.touchesAsked) {
            return TRUE;
        }
    } else if (Tutorial_IsAdvanced()) {
        if (g_tutSet.state < GSTATE_TUT_SET_NORMAL_SET_1_FAIL) {
            return TRUE;
        }
        if (g_tutSet.numReached >= g_tutSet.touchesAsked) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Is the player free, with more sets asked for? (prototype name) */
static int VB_SMPT4TransTest_IFinishedHit1(void) {
    if (PlTutSet_AreSetsLeft() && PlCond_IsFree()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Did the partner touch the ball last, with more sets asked for? (prototype name) */
static int VB_SMPT4TransTest_PartnersHitBall1(void) {
    if (PlTutSet_AreSetsLeft() && PlCond_PartnerTouchedLast()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Is the player free, with the sets asked for done? (prototype name) */
static int VB_SMPT4TransTest_IFinishedFinalSet1(void) {
    if (PlTutSet_AreSetsDone() && PlCond_IsFree()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Did the partner touch the ball last, with the sets asked for done? (prototype name) */
static int VB_SMPT4TransTest_PartnersFinalSetBall1(void) {
    if (PlTutSet_AreSetsDone() && PlCond_PartnerTouchedLast()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out
        }
        return TRUE;
    }
    return FALSE;
}

/* Is the player free after the attack? (prototype name) */
static int VB_SMPT4TransTest_IFinishedAttackHit1(void) {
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
static int VB_SMPT4TransTest_PartnersAttackHitBall1(void) {
    if (PlCond_PartnerTouchedLast()) {
        u32 i;

        for (i = 0; i < g_player->index; i++) {
            // retail runs this loop: its body was compiled out. In the prototype it moves a line of a log to
            // the column of the player
        }
        return TRUE;
    }
    return FALSE;
}
