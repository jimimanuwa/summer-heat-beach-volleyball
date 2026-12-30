// pltutattack.c -- players of the tutorial on attacking
//
// Names are invented unless noted.

#include "common.h"
#include "fsm.h"
#include "game.h"
#include "gstate.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutAttack_Init(sPlayer *player);
static void PlTutAttack_Reset(sPlayer *player, u32 state);
static void PlTutAttack_Update(sPlayer *player, int runAi);
static eMovement PlTutAttack_GetMovement(sPlayer *player);
static ePlayerLimits PlTutAttack_GetLimits(sPlayer *player);
static int  PlTutAttack_IsDependentState(sPlayer *player);
static void PlTutAttack_Start(void);
static eActionSet PlTutAttack_GetActionSet(sPlayer *player);
static int  PlTutAttack_IsServing(sPlayer *player);
static int  PlTutAttack_IsAttacking(sPlayer *player);
static void PlTutAttack_ResetPlayer(void);
static void PlTutAttack_UpdateState(void);

char g_plTutAttackName[40] = "NULL";

sPlayerMode g_plTutAttackMode = {
    PlTutAttack_Init,
    PlTutAttack_Reset,
    PlTutAttack_Update,
    PlTutAttack_GetMovement,
    PlTutAttack_GetLimits,
    PlTutAttack_IsDependentState,
    PlTutAttack_Start,
    PlTutAttack_GetActionSet,
    PlTutAttack_IsServing,
    PlTutAttack_IsAttacking
};

sFsmTransition g_plTutAttackTransitions[] = {
    /*  0 */ { PlCond_HasChosenAttack, PSTATE_TUT_ATTACK_ATTACK_GO },
    /*  1 */ { PlCond_HasChosenHit, PSTATE_TUT_ATTACK_THIRD_GO },
    /*  2 */ { PlCond_IsSwingTime, PSTATE_TUT_ATTACK_THIRD_SWING },
    /*  3 */ { PlCond_HasHitThird, PSTATE_TUT_ATTACK_THIRD_HIT },
    /*  4 */ { PlCond_IsFree, PSTATE_TUT_ATTACK_NONE },    // no state uses it
    /*  5 */ { PlCond_IsThirdNext, PSTATE_TUT_ATTACK_THIRD_MINE },
    /*  6 */ { PlCond_HasJustTouched, PSTATE_TUT_ATTACK_THIRD_AFTER },
    /*  7 */ { PlCond_HasChosenAttack, PSTATE_TUT_ATTACK_ATTACK_GO },    // no state uses it
    /*  8 */ { PlCond_IsSwingTime, PSTATE_TUT_ATTACK_ATTACK_SWING },
    /*  9 */ { PlCond_HasHitThird, PSTATE_TUT_ATTACK_ATTACK_HIT },
    /* 10 */ { PlCond_HasJustTouched, PSTATE_TUT_ATTACK_ATTACK_AFTER }
};

u32 g_plTutAttackGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutAttackStates[] = {
    // PSTATE_TUT_ATTACK_THIRD_MINE
    { Ai_ClearShot, NULL, Ai_TakeThirdTouch, NULL, NULL, NULL,
      { 0, 1, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_THIRD_PARTNERS
    { NULL, NULL, Ai_WaitForBall, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_THIRD_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForReturn, NULL, Hit_Wait,
      { 2, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_THIRD_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 3, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_THIRD_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 5, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_THIRD_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_THIRD_MISSED
    { Ai_ClearShot, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_ATTACK_GO
    { Ai_ChooseAim, NULL, Ai_AimAttack, Attack_EnterGo, NULL, Attack_UpdateGo,
      { 8, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_ATTACK_SWING
    { NULL, NULL, Ai_AimAttack, Attack_EnterSwing, NULL, Attack_UpdateAim,
      { 9, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_ATTACK_HIT
    { NULL, Ai_ClearShot, Ai_AimAttack, NULL, Attack_ExitHit, Attack_UpdateAim,
      { 5, 10, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_ATTACK_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_TUT_ATTACK_NONE
    { NULL, NULL, NULL, PlTutAttack_ResetPlayer, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutAttackFsm = {
    g_plTutAttackStates - PSTATE_TUT_ATTACK_THIRD_MINE,
    g_plTutAttackTransitions,
    PlTutAttack_UpdateState,
    g_plTutAttackGlobalTransitions,
    PSTATE_TUT_ATTACK_THIRD_MINE,
    PSTATE_TUT_ATTACK_NONE
};

/* How the player moves in his state, for sPlayer.movement: MOVEMENT_NORMAL in all of them but
   PSTATE_TUT_ATTACK_NONE, where he stays where he is. */
static eMovement PlTutAttack_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_ATTACK_THIRD_MINE:
        case PSTATE_TUT_ATTACK_THIRD_PARTNERS:
        case PSTATE_TUT_ATTACK_THIRD_GO:
        case PSTATE_TUT_ATTACK_THIRD_SWING:
        case PSTATE_TUT_ATTACK_THIRD_HIT:
        case PSTATE_TUT_ATTACK_THIRD_AFTER:
        case PSTATE_TUT_ATTACK_THIRD_MISSED:
        case PSTATE_TUT_ATTACK_ATTACK_GO:
        case PSTATE_TUT_ATTACK_ATTACK_SWING:
        case PSTATE_TUT_ATTACK_ATTACK_HIT:
        case PSTATE_TUT_ATTACK_ATTACK_AFTER:
            return MOVEMENT_NORMAL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do, by the state of the tutorial and not of the player: only the power attack in the
   demonstration and the first lesson, only the aimed one in the second, and only the feint in the third.
   ACTIONS_NONE outside them, and at the end of the demonstration (GSTATE_TUT_ATTACK_EASY_DEMO_FINISH). */
static eActionSet PlTutAttack_GetActionSet(sPlayer *player) {
    switch (g_tutAttack.state) {
        case GSTATE_TUT_ATTACK_EASY_DEMO_1_INTRO:
        case GSTATE_TUT_ATTACK_EASY_DEMO_1_TARGET:
        case GSTATE_TUT_ATTACK_EASY_DEMO_1_POWER:
        case GSTATE_TUT_ATTACK_EASY_DEMO_1_AIM:
        case GSTATE_TUT_ATTACK_EASY_DEMO_1_RELEASE:
            return ACTIONS_ATTACK_POWER;
        case GSTATE_TUT_ATTACK_EASY_PRE_POWER:
        case GSTATE_TUT_ATTACK_EASY_POWER:
        case GSTATE_TUT_ATTACK_EASY_POST_POWER_WAIT:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_POWER:
        case GSTATE_TUT_ATTACK_NORMAL_POWER:
        case GSTATE_TUT_ATTACK_NORMAL_POST_POWER_WAIT:
            return ACTIONS_ATTACK_POWER;
        case GSTATE_TUT_ATTACK_EASY_PRE_POSN:
        case GSTATE_TUT_ATTACK_EASY_POSN:
        case GSTATE_TUT_ATTACK_EASY_POST_POSN_WAIT:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_POSN:
        case GSTATE_TUT_ATTACK_NORMAL_POSN:
        case GSTATE_TUT_ATTACK_NORMAL_POST_POSN_WAIT:
            return ACTIONS_ATTACK_POSITIONAL;
        case GSTATE_TUT_ATTACK_EASY_PRE_FEINT:
        case GSTATE_TUT_ATTACK_EASY_FEINT:
        case GSTATE_TUT_ATTACK_EASY_POST_FEINT_WAIT:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT:
        case GSTATE_TUT_ATTACK_NORMAL_FEINT:
        case GSTATE_TUT_ATTACK_NORMAL_POST_FEINT_WAIT:
            return ACTIONS_ATTACK_FEINT;
        default:
            return ACTIONS_NONE;
    }
}

static ePlayerLimits PlTutAttack_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

static int PlTutAttack_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlTutAttack_IsServing(sPlayer *player) {
    return FALSE;
}

/* Is he in an attack, from when he goes for it until the hit? After it he is not. */
static int PlTutAttack_IsAttacking(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_ATTACK_ATTACK_GO:
        case PSTATE_TUT_ATTACK_ATTACK_SWING:
        case PSTATE_TUT_ATTACK_ATTACK_HIT:
            return TRUE;
        default:
            return FALSE;
    }
}

/* Gives the player the machine of this game. */
static void PlTutAttack_Init(sPlayer *player) {
    player->fsm = &g_plTutAttackFsm;
    player->state = PSTATE_TUT_ATTACK_NONE;
    player->speechSoundSource = -1;
    PlTutAttack_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutAttack_SetState(sPlayer *player, u32 state) {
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
static void PlTutAttack_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_ATTACK_NONE;
    PlTutAttack_SetState(player, state);
}

static void PlTutAttack_Start(void) {
    PlTutAttack_Reset(&g_players[0], PSTATE_TUT_ATTACK_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutAttackName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutAttack_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutAttack_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutAttack_UpdateState(void) {
}

/* Enter handler of PSTATE_TUT_ATTACK_NONE: clears the action, the input and the script of the current player
   (g_player), and gives his ball BALL_FLAGS_RESET, and takes BALL_ATTACKABLE from it. gVBPlyrHit and the
   controls are cleared for player 0, whoever the current one is. */
static void PlTutAttack_ResetPlayer(void) {
    sPlayer *player = g_player;

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    g_balls[player->ball].flags &= ~BALL_ATTACKABLE;
    gVBPlyrHit[0].flags = 0;
    Controls_ClearPlayer(0);
}

/* Was CROSS or START pressed? Nothing uses it. (prototype name) */
int VB_SMPT5TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}
