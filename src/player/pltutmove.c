// pltutmove.c -- players of the tutorial on movement
//
// Names are invented unless noted.

#include "common.h"
#include "fsm.h"
#include "game.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutMove_Init(sPlayer *player);
static void PlTutMove_Reset(sPlayer *player, u32 state);
static void PlTutMove_Update(sPlayer *player, int runAi);
static eMovement PlTutMove_GetMovement(sPlayer *player);
static ePlayerLimits PlTutMove_GetLimits(sPlayer *player);
static int  PlTutMove_IsDependentState(sPlayer *player);
static void PlTutMove_Start(void);
static eActionSet PlTutMove_GetActionSet(sPlayer *player);
static int  PlTutMove_IsServing(sPlayer *player);
static int  PlTutMove_IsAttacking(sPlayer *player);
static int  VB_SMPT2TransTest_Restart(void);
static void VB_SMPT2_PreServe(void);
static void VB_SMPT2_ServeFinished(void);
static void PlTutMove_UpdateState(void);

char g_plTutMoveName[40] = "NULL";

sPlayerMode g_plTutMoveMode = {
    PlTutMove_Init,
    PlTutMove_Reset,
    PlTutMove_Update,
    PlTutMove_GetMovement,
    PlTutMove_GetLimits,
    PlTutMove_IsDependentState,
    PlTutMove_Start,
    PlTutMove_GetActionSet,
    PlTutMove_IsServing,
    PlTutMove_IsAttacking
};

sFsmTransition g_plTutMoveTransitions[] = {
    /* 0 */ { VB_SMPT2TransTest_Restart, PSTATE_TUT_MOVE_NET },    // no state uses it
    /* 1 */ { PlCond_IsNearNet, PSTATE_TUT_MOVE_NET },
    /* 2 */ { PlCond_IsAwayFromNet, PSTATE_TUT_MOVE_BACK },
    /* 3 */ { PlCond_IsServeChosen, PSTATE_TUT_MOVE_SERVE_TOSS },
    /* 4 */ { PlCond_IsTossed, PSTATE_TUT_MOVE_SERVE_HIT },
    /* 5 */ { PlCond_TouchedLast, PSTATE_TUT_MOVE_SERVE_IDLE },
    /* 6 */ { PlCond_IsBallDead, PSTATE_TUT_MOVE_SERVE_COMPLETE },
    /* 7 */ { PlCond_IsServeOver, PSTATE_TUT_MOVE_BACK }
};

u32 g_plTutMoveGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutMoveStates[] = {
    // PSTATE_TUT_MOVE_NET
    { Ai_StartWaiting, NULL, Ai_WaitAtNet, Player_ChangeStance, Player_ChangeStance, Serve_UpdateChoose,
      { 2, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_BACK
    { Ai_StartWaiting, NULL, Ai_WaitForBall, Player_ChangeStance, Player_ChangeStance, Serve_UpdateChoose,
      { 1, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_SERVE_CHOOSE
    { Ai_ChooseServe, NULL, Ai_GoToServe, VB_SMPT2_PreServe, Serve_ExitChoose, Serve_UpdateChoose,
      { 3, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_SERVE_TOSS
    { NULL, NULL, Ai_HoldServe, Serve_EnterToss, Serve_ExitToss, Serve_UpdateSwing,
      { 4, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_SERVE_HIT
    { NULL, Ai_ClearShot, Ai_HoldServe, NULL, Serve_ExitHit, Serve_UpdateSwing,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_SERVE_IDLE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_SERVE_COMPLETE
    { NULL, NULL, NULL, VB_SMPT2_ServeFinished, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_PARTNER_SERVES
    { Ai_StartPartnerServe, NULL, Ai_WaitPartnerServe, Player_ChangeStance, Player_ChangeStance, NULL,
      { 7, FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_IDLE_WITH_BALL
    { NULL, NULL, NULL, VB_SMPT2_PreServe, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_MOVE_NONE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutMoveFsm = {
    g_plTutMoveStates - PSTATE_TUT_MOVE_NET,
    g_plTutMoveTransitions,
    PlTutMove_UpdateState,
    g_plTutMoveGlobalTransitions,
    PSTATE_TUT_MOVE_NET,
    PSTATE_TUT_MOVE_NONE
};

/* How the player moves in his state, for sPlayer.movement. Where he has no control, he stays where he is; in
   the advanced tutorial he may move to the sides even in PSTATE_TUT_MOVE_NONE. */
static eMovement PlTutMove_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_MOVE_NET:
        case PSTATE_TUT_MOVE_BACK:
            return MOVEMENT_RECEIVE;
        case PSTATE_TUT_MOVE_SERVE_CHOOSE:
        case PSTATE_TUT_MOVE_SERVE_TOSS:
        case PSTATE_TUT_MOVE_SERVE_HIT:
        case PSTATE_TUT_MOVE_IDLE_WITH_BALL:
            return MOVEMENT_SERVE;
        case PSTATE_TUT_MOVE_PARTNER_SERVES:
            return MOVEMENT_RECEIVE;
        case PSTATE_TUT_MOVE_NONE:
            if (Tutorial_IsAdvanced()) {
                return MOVEMENT_SERVE;
            } else {
                return MOVEMENT_NO_CTRL;
            }
        default:
            return MOVEMENT_NO_CTRL;
    }
}

static eActionSet PlTutMove_GetActionSet(sPlayer *player) {
    return ACTIONS_NONE;
}

static ePlayerLimits PlTutMove_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

static int PlTutMove_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlTutMove_IsServing(sPlayer *player) {
    return FALSE;
}

static int PlTutMove_IsAttacking(sPlayer *player) {
    return FALSE;
}

/* Gives the player the machine of this game. */
static void PlTutMove_Init(sPlayer *player) {
    player->fsm = &g_plTutMoveFsm;
    player->state = PSTATE_TUT_MOVE_NONE;
    player->speechSoundSource = -1;
    PlTutMove_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutMove_SetState(sPlayer *player, u32 state) {
    sFsm *fsm = player->fsm;
    int isComputer = Player_IsComputer(player);
    u32 *currentState = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_SetState(state, fsm, currentState, isComputer);
}

/* Puts the player in `state` as if it came from the empty last one: the present state is not left. */
static void PlTutMove_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_MOVE_NONE;
    PlTutMove_SetState(player, state);
}

static void PlTutMove_Start(void) {
    PlTutMove_Reset(&g_players[0], PSTATE_TUT_MOVE_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutMoveName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutMove_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutMove_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutMove_UpdateState(void) {
}

/* Clears the action, the input and the script of player 0, whoever the current player (g_player) is, and
   gives his ball BALL_FLAGS_RESET. VB_Script_PlyrDoScript() leaves him as g_player. */
static void PlTutMove_ResetPlayer(void) {
    sPlayer *player = &g_players[0];

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    gVBPlyrHit[0].flags = 0;
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    Controls_ClearPlayer(0);
}

/* Enter handler of PSTATE_TUT_MOVE_SERVE_CHOOSE and PSTATE_TUT_MOVE_IDLE_WITH_BALL: stops what player 0 was
   doing, and g_player takes the ball (Serve_EnterChoose()). It does not move him. (prototype name) */
static void VB_SMPT2_PreServe(void) {
    g_tutMove.startTime = g_game.time;
    PlTutMove_ResetPlayer();
    VB_Plyr_SetAllPlyrCol(TRUE);
    Serve_EnterChoose();
}

/* Enter handler of PSTATE_TUT_MOVE_SERVE_COMPLETE: g_player keeps his stance a full while. (prototype
   name) */
static void VB_SMPT2_ServeFinished(void) {
    g_player->stanceTime = 0;
}

/* Was CROSS pressed? (prototype name) */
static int VB_SMPT2TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS);
}
