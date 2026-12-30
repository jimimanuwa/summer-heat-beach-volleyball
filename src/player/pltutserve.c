// pltutserve.c -- players of the tutorial on serving
//
// Names are invented unless noted.

#include "common.h"
#include "fsm.h"
#include "game.h"
#include "gstate.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutServe_Init(sPlayer *player);
static void PlTutServe_Reset(sPlayer *player, u32 state);
static void PlTutServe_Update(sPlayer *player, int runAi);
static eMovement PlTutServe_GetMovement(sPlayer *player);
static ePlayerLimits PlTutServe_GetLimits(sPlayer *player);
static int  PlTutServe_IsDependentState(sPlayer *player);
static void PlTutServe_Start(void);
static eActionSet PlTutServe_GetActionSet(sPlayer *player);
static int  PlTutServe_IsServing(sPlayer *player);
static int  PlTutServe_IsAttacking(sPlayer *player);
static void VB_SMPT1_PreServe(void);
static void VB_SMPT1_ServeFinished(void);
static void PlTutServe_UpdateState(void);

char g_plTutServeName[40] = "NULL";

sPlayerMode g_plTutServeMode = {
    PlTutServe_Init,
    PlTutServe_Reset,
    PlTutServe_Update,
    PlTutServe_GetMovement,
    PlTutServe_GetLimits,
    PlTutServe_IsDependentState,
    PlTutServe_Start,
    PlTutServe_GetActionSet,
    PlTutServe_IsServing,
    PlTutServe_IsAttacking
};

sFsmTransition g_plTutServeTransitions[] = {
    /* 0 */ { PlCond_IsServeChosen, PSTATE_TUT_SERVE_TOSS },
    /* 1 */ { PlCond_IsTossed, PSTATE_TUT_SERVE_HIT },
    /* 2 */ { PlCond_TouchedLast, PSTATE_TUT_SERVE_IDLE },
    /* 3 */ { PlCond_IsBallDead, PSTATE_TUT_SERVE_COMPLETE }
};

u32 g_plTutServeGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutServeStates[] = {
    // PSTATE_TUT_SERVE_CHOOSE
    { Ai_ChooseServe, NULL, Ai_GoToServe, VB_SMPT1_PreServe, Serve_ExitChoose, Serve_UpdateChoose,
      { 0, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SERVE_TOSS
    { NULL, NULL, Ai_HoldServe, Serve_EnterToss, Serve_ExitToss, Serve_UpdateSwing,
      { 1, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SERVE_HIT
    { NULL, Ai_ClearShot, Ai_HoldServe, NULL, Serve_ExitHit, Serve_UpdateSwing,
      { 2, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SERVE_IDLE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 3, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SERVE_COMPLETE
    { NULL, NULL, NULL, VB_SMPT1_ServeFinished, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SERVE_IDLE_WITH_BALL
    { NULL, NULL, NULL, VB_SMPT1_PreServe, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SERVE_NONE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutServeFsm = {
    g_plTutServeStates - PSTATE_TUT_SERVE_CHOOSE,
    g_plTutServeTransitions,
    PlTutServe_UpdateState,
    g_plTutServeGlobalTransitions,
    PSTATE_TUT_SERVE_CHOOSE,
    PSTATE_TUT_SERVE_NONE
};

/* How the player moves in his state, for sPlayer.movement: to the sides until he has hit the serve, and then
   he stays where he is. */
static eMovement PlTutServe_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_SERVE_CHOOSE:
        case PSTATE_TUT_SERVE_TOSS:
        case PSTATE_TUT_SERVE_HIT:
        case PSTATE_TUT_SERVE_IDLE_WITH_BALL:
            return MOVEMENT_SERVE;
        case PSTATE_TUT_SERVE_IDLE:
        case PSTATE_TUT_SERVE_COMPLETE:
        case PSTATE_TUT_SERVE_NONE:
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do, by the state of the tutorial and not of the player: only the underarm serve in the
   first lesson, only the overarm one in the second and only the jump serve in the third. ACTIONS_SERVE, which
   has all three, in every other state. */
static eActionSet PlTutServe_GetActionSet(sPlayer *player) {
    switch (g_tutServe.state) {
        case GSTATE_TUT_SERVE_EASY_DEMO_1_START:
        case GSTATE_TUT_SERVE_EASY_DEMO_1_MOVE:
        case GSTATE_TUT_SERVE_EASY_DEMO_1_TARGET:
        case GSTATE_TUT_SERVE_EASY_DEMO_1_AFTER_TOUCH:
        case GSTATE_TUT_SERVE_EASY_DEMO_1_CONTACT:
            return ACTIONS_SERVE;
        case GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_POST_UNDERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_NORMAL_PRE_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_POST_UNDERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_HARD_PRE_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_HARD_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_HARD_POST_UNDERARM_SERVE_WAIT:
            return ACTIONS_SERVE_UNDERARM;
        case GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_POST_OVERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_NORMAL_PRE_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_POST_OVERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_HARD_PRE_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_HARD_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_HARD_POST_OVERARM_SERVE_WAIT:
            return ACTIONS_SERVE_OVERARM;
        case GSTATE_TUT_SERVE_EASY_PRE_JUMP_SERVE:
        case GSTATE_TUT_SERVE_EASY_JUMP_SERVE:
        case GSTATE_TUT_SERVE_EASY_POST_JUMP_SERVE_WAIT:
        case GSTATE_TUT_SERVE_NORMAL_PRE_JUMP_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_JUMP_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_POST_JUMP_SERVE_WAIT:
        case GSTATE_TUT_SERVE_HARD_PRE_JUMP_SERVE:
        case GSTATE_TUT_SERVE_HARD_JUMP_SERVE:
        case GSTATE_TUT_SERVE_HARD_POST_JUMP_SERVE_WAIT:
            return ACTIONS_SERVE_JUMP;
        default:
            return ACTIONS_SERVE;
    }
}

static ePlayerLimits PlTutServe_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

static int PlTutServe_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlTutServe_IsServing(sPlayer *player) {
    return player->state == PSTATE_TUT_SERVE_TOSS || player->state == PSTATE_TUT_SERVE_HIT;
}

static int PlTutServe_IsAttacking(sPlayer *player) {
    return FALSE;
}

/* Gives the player the machine of this game. */
static void PlTutServe_Init(sPlayer *player) {
    player->fsm = &g_plTutServeFsm;
    player->state = PSTATE_TUT_SERVE_NONE;
    player->speechSoundSource = -1;
    PlTutServe_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutServe_SetState(sPlayer *player, u32 state) {
    sFsm *fsm = player->fsm;
    int isComputer = Player_IsComputer(player);
    u32 *currentState = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_SetState(state, fsm, currentState, isComputer);
}

/* Puts the player in `state` as if it came from the empty last one: the present state is not left. */
static void PlTutServe_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_SERVE_NONE;
    PlTutServe_SetState(player, state);
}

static void PlTutServe_Start(void) {
    PlTutServe_Reset(&g_players[0], PSTATE_TUT_SERVE_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutServeName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutServe_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutServe_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutServe_UpdateState(void) {
}

/* Clears the action, the input and the script of player 0, whoever the current player (g_player) is, and
   gives his ball BALL_FLAGS_RESET. VB_Script_PlyrDoScript() leaves him as g_player. What the players hold
   down now does not count as pressed. */
static void PlTutServe_ResetPlayer(void) {
    sPlayer *player = &g_players[0];

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    gVBPlyrHit[0].flags = 0;
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    Controls_WaitPlayerRelease();
}

/* Enter handler of PSTATE_TUT_SERVE_COMPLETE: g_player keeps his stance a full while. (prototype name) */
static void VB_SMPT1_ServeFinished(void) {
    g_player->stanceTime = 0;
}

/* Enter handler of PSTATE_TUT_SERVE_CHOOSE and PSTATE_TUT_SERVE_IDLE_WITH_BALL: stops what player 0 was
   doing, and g_player takes the ball (Serve_EnterChoose()). It does not move him. (prototype name) */
static void VB_SMPT1_PreServe(void) {
    g_tutServe.startTime = g_game.time;
    PlTutServe_ResetPlayer();
    VB_Plyr_SetAllPlyrCol(TRUE);
    Serve_EnterChoose();
}
