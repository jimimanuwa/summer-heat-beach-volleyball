// pltutspike.c -- players of the tutorial on the super spike
//
// Names are invented unless noted.

#include "common.h"
#include "fsm.h"
#include "game.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutSpike_Init(sPlayer *player);
static void PlTutSpike_Reset(sPlayer *player, u32 state);
static void PlTutSpike_Update(sPlayer *player, int runAi);
static eMovement PlTutSpike_GetMovement(sPlayer *player);
static ePlayerLimits PlTutSpike_GetLimits(sPlayer *player);
static int  PlTutSpike_IsDependentState(sPlayer *player);
static void PlTutSpike_Start(void);
static eActionSet PlTutSpike_GetActionSet(sPlayer *player);
static int  PlTutSpike_IsServing(sPlayer *player);
static int  PlTutSpike_IsAttacking(sPlayer *player);
static void PlTutSpike_ResetPlayer(void);
static void PlTutSpike_UpdateState(void);

char g_plTutSpikeName[40] = "NULL";

sPlayerMode g_plTutSpikeMode = {
    PlTutSpike_Init,
    PlTutSpike_Reset,
    PlTutSpike_Update,
    PlTutSpike_GetMovement,
    PlTutSpike_GetLimits,
    PlTutSpike_IsDependentState,
    PlTutSpike_Start,
    PlTutSpike_GetActionSet,
    PlTutSpike_IsServing,
    PlTutSpike_IsAttacking
};

sFsmTransition g_plTutSpikeTransitions[] = {
    /*  0 */ { PlCond_HasChosenHit, PSTATE_TUT_SPIKE_FIRST_GO },
    /*  1 */ { PlCond_IsSwingTime, PSTATE_TUT_SPIKE_FIRST_SWING },
    /*  2 */ { PlCond_HasHit, PSTATE_TUT_SPIKE_FIRST_HIT },
    /*  3 */ { PlCond_IsFirstNext, PSTATE_TUT_SPIKE_NONE },
    /*  4 */ { PlCond_IsFree, PSTATE_TUT_SPIKE_SECOND_PARTNERS },
    /*  5 */ { PlCond_HasJustTouched, PSTATE_TUT_SPIKE_FIRST_AFTER },
    /*  6 */ { PlCond_HasChangedAction, PSTATE_TUT_SPIKE_FIRST_MINE },
    /*  7 */ { PlCond_HasTouched, PSTATE_TUT_SPIKE_NONE },
    /*  8 */ { PlCond_IsFree, PSTATE_TUT_SPIKE_SECOND_PARTNERS },
    /*  9 */ { PlCond_PartnerTouchedLast, PSTATE_TUT_SPIKE_SECOND_MINE },
    /* 10 */ { PlCond_HasChosenHit, PSTATE_TUT_SPIKE_SECOND_GO },
    /* 11 */ { PlCond_IsSwingTime, PSTATE_TUT_SPIKE_SECOND_SWING },
    /* 12 */ { PlCond_HasHitSecond, PSTATE_TUT_SPIKE_SECOND_HIT },
    /* 13 */ { PlCond_HasJustTouched, PSTATE_TUT_SPIKE_SECOND_AFTER },
    /* 14 */ { PlCond_IsNearNet, PSTATE_TUT_SPIKE_NET },
    /* 15 */ { PlCond_IsAwayFromNet, PSTATE_TUT_SPIKE_BACK },    // no state uses it
    /* 16 */ { PlCond_HasChosenBlock, PSTATE_TUT_SPIKE_BLOCK },
    /* 17 */ { PlCond_IsBlockOver, PSTATE_TUT_SPIKE_NET }
};

u32 g_plTutSpikeGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutSpikeStates[] = {
    // PSTATE_TUT_SPIKE_NET
    { NULL, NULL, Ai_WaitAtNet, Block_ClearInput, NULL, NULL,
      { 16, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_BACK
    { Ai_StartWaiting, NULL, Ai_WaitForBall, Player_UpdateTeams, NULL, NULL,
      { 14, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_BLOCK
    { NULL, NULL, Ai_FollowUp, Block_PlayAnim, Block_ClearAction, NULL,
      { 17, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_MINE
    { NULL, NULL, Ai_TakeFirstTouch, NULL, NULL, NULL,
      { 0, 7, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_PARTNERS
    { Ai_ChooseAskedPlace, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 9, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForFirstTouch, NULL, Hit_Wait,
      { 1, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 2, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 5, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 4, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_FIRST_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_MINE
    { NULL, NULL, Ai_TakeSecondTouch, NULL, NULL, NULL,
      { 10, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForSecondTouch, NULL, Hit_Wait,
      { 11, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 12, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 13, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 8, FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_SECOND_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_SPIKE_NONE
    { NULL, NULL, NULL, PlTutSpike_ResetPlayer, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutSpikeFsm = {
    g_plTutSpikeStates - PSTATE_TUT_SPIKE_NET,
    g_plTutSpikeTransitions,
    PlTutSpike_UpdateState,
    g_plTutSpikeGlobalTransitions,
    PSTATE_TUT_SPIKE_NET,
    PSTATE_TUT_SPIKE_NONE
};

/* How the player moves in his state, for sPlayer.movement: MOVEMENT_NORMAL in all of them but
   PSTATE_TUT_SPIKE_NONE, where he stays where he is. */
static eMovement PlTutSpike_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_SPIKE_NET:
        case PSTATE_TUT_SPIKE_BACK:
        case PSTATE_TUT_SPIKE_BLOCK:
        case PSTATE_TUT_SPIKE_FIRST_MINE:
        case PSTATE_TUT_SPIKE_FIRST_PARTNERS:
        case PSTATE_TUT_SPIKE_FIRST_GO:
        case PSTATE_TUT_SPIKE_FIRST_SWING:
        case PSTATE_TUT_SPIKE_FIRST_HIT:
        case PSTATE_TUT_SPIKE_FIRST_AFTER:
        case PSTATE_TUT_SPIKE_FIRST_MISSED:
        case PSTATE_TUT_SPIKE_SECOND_MINE:
        case PSTATE_TUT_SPIKE_SECOND_PARTNERS:
        case PSTATE_TUT_SPIKE_SECOND_GO:
        case PSTATE_TUT_SPIKE_SECOND_SWING:
        case PSTATE_TUT_SPIKE_SECOND_HIT:
        case PSTATE_TUT_SPIKE_SECOND_AFTER:
        case PSTATE_TUT_SPIKE_SECOND_MISSED:
            return MOVEMENT_NORMAL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

static eActionSet PlTutSpike_GetActionSet(sPlayer *player) {
    return player->state == PSTATE_TUT_SPIKE_NET ? ACTIONS_BLOCK : ACTIONS_NONE;
}

static ePlayerLimits PlTutSpike_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

static int PlTutSpike_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlTutSpike_IsServing(sPlayer *player) {
    return FALSE;
}

static int PlTutSpike_IsAttacking(sPlayer *player) {
    return FALSE;
}

/* Gives the player the machine of this game. */
static void PlTutSpike_Init(sPlayer *player) {
    player->fsm = &g_plTutSpikeFsm;
    player->state = PSTATE_TUT_SPIKE_NONE;
    player->speechSoundSource = -1;
    PlTutSpike_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutSpike_SetState(sPlayer *player, u32 state) {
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
static void PlTutSpike_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_SPIKE_NONE;
    PlTutSpike_SetState(player, state);
}

static void PlTutSpike_Start(void) {
    PlTutSpike_Reset(&g_players[0], PSTATE_TUT_SPIKE_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutSpikeName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutSpike_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutSpike_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutSpike_UpdateState(void) {
}

/* Enter handler of PSTATE_TUT_SPIKE_NONE: clears the action, the input and the script of the current player
   (g_player), and gives his ball BALL_FLAGS_RESET, and takes BALL_ATTACKABLE from it. gVBPlyrHit and the
   controls are cleared for player 0, whoever the current one is. */
static void PlTutSpike_ResetPlayer(void) {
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
int VB_SMPT7TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}
