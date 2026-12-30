// plbowls.c -- players of Beach Bowls
//
// Names are invented unless noted.

#include "ai.h"
#include "common.h"
#include "fsm.h"
#include "game.h"
#include "gstate.h"
#include "player.h"
#include "plstate.h"
#include "random.h"
#include "team.h"
#include "vec.h"

static void PlBowls_Init(sPlayer *player);
static void PlBowls_Reset(sPlayer *player, u32 state);
static void PlBowls_Update(sPlayer *player, int runAi);
static eMovement PlBowls_GetMovement(sPlayer *player);
static ePlayerLimits PlBowls_GetLimits(sPlayer *player);
static int  PlBowls_IsDependentState(sPlayer *player);
static void PlBowls_Start(void);
static eActionSet PlBowls_GetActionSet(sPlayer *player);
static int  PlBowls_IsServing(sPlayer *player);
static int  PlBowls_IsAttacking(sPlayer *player);
static int  VB_SMPM1TransTest_PrimDown(void);
static int  VB_SMPM1TransTest_PrimUp(void);
static int  VB_SMPM1TransTest_ServeDone(void);
static void VB_SMPM1Entry_AIServeBowlSetup(void);
static void VB_SMPM1Entry_PlayPos(void);
static void VB_SMPM1Exit_PlayPos(void);
static void VB_SMPM1Entry_PlayAim(void);
static void VB_SMPM1Exit_PlayAim(void);
static void VB_SMPM1Entry_PlayPower(void);
static void VB_SMPM1Exit_PlayPower(void);
static void VB_SMPM1_ServeBowlFinished(void);
static void PlBowls_UpdateState(void);

char g_plBowlsName[40] = "NULL";

sPlayerMode g_plBowlsMode = {
    PlBowls_Init,
    PlBowls_Reset,
    PlBowls_Update,
    PlBowls_GetMovement,
    PlBowls_GetLimits,
    PlBowls_IsDependentState,
    PlBowls_Start,
    PlBowls_GetActionSet,
    PlBowls_IsServing,
    PlBowls_IsAttacking
};

sFsmTransition g_plBowlsTransitions[] = {
    /* 0 */ { VB_SMPM1TransTest_PrimDown, PSTATE_BOWLS_POS_PRIM_DOWN },
    /* 1 */ { VB_SMPM1TransTest_PrimUp, PSTATE_BOWLS_AIM },
    /* 2 */ { VB_SMPM1TransTest_PrimDown, PSTATE_BOWLS_AIM_PRIM_DOWN },
    /* 3 */ { VB_SMPM1TransTest_PrimUp, PSTATE_BOWLS_POWER },
    /* 4 */ { VB_SMPM1TransTest_PrimDown, PSTATE_BOWLS_POWER_PRIM_DOWN },
    /* 5 */ { VB_SMPM1TransTest_PrimUp, PSTATE_BOWLS_RELEASE },
    /* 6 */ { VB_SMPM1TransTest_ServeDone, PSTATE_BOWLS_IDLE },
    /* 7 */ { PlCond_IsBallDead, PSTATE_BOWLS_COMPLETE }
};

u32 g_plBowlsGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plBowlsStates[] = {
    // PSTATE_BOWLS_POS
    { VB_SMPM1Entry_AIServeBowlSetup, Ai_ReleaseControls, Ai_GoToThrow, VB_SMPM1Entry_PlayPos, NULL, NULL,
      { 0, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_POS_PRIM_DOWN
    { NULL, NULL, NULL, NULL, VB_SMPM1Exit_PlayPos, NULL,
      { 1, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_AIM
    { NULL, NULL, Ai_ChooseThrowYaw, VB_SMPM1Entry_PlayAim, NULL, Throw_UpdateAim,
      { 2, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_AIM_PRIM_DOWN
    { NULL, NULL, NULL, NULL, VB_SMPM1Exit_PlayAim, Throw_UpdateAim,
      { 3, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_POWER
    { NULL, NULL, Ai_ChooseThrowPitch, VB_SMPM1Entry_PlayPower, NULL, Throw_UpdateAim,
      { 4, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_POWER_PRIM_DOWN
    { NULL, NULL, NULL, NULL, VB_SMPM1Exit_PlayPower, Throw_UpdateAim,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_RELEASE
    { NULL, Ai_SteerBowl, NULL, Throw_EnterRelease, Throw_ExitRelease, NULL,
      { 6, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_IDLE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 7, FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_COMPLETE
    { NULL, NULL, NULL, VB_SMPM1_ServeBowlFinished, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_IDLE_WITH_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_BOWLS_NONE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plBowlsFsm = {
    g_plBowlsStates - PSTATE_BOWLS_POS,
    g_plBowlsTransitions,
    PlBowls_UpdateState,
    g_plBowlsGlobalTransitions,
    PSTATE_BOWLS_POS,
    PSTATE_BOWLS_NONE
};

/* How the player moves in his state, for sPlayer.movement: to the sides while he chooses his place, and not
   at all from there until the ball is dead. In the other states his buttons do nothing either. */
static eMovement PlBowls_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_BOWLS_POS:
            return MOVEMENT_SERVE;
        case PSTATE_BOWLS_POS_PRIM_DOWN:
        case PSTATE_BOWLS_AIM:
        case PSTATE_BOWLS_AIM_PRIM_DOWN:
        case PSTATE_BOWLS_POWER:
        case PSTATE_BOWLS_POWER_PRIM_DOWN:
        case PSTATE_BOWLS_RELEASE:
        case PSTATE_BOWLS_IDLE:
            return MOVEMENT_BOWL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do in his state: ACTIONS_BOWL from the press that ends the power until the ball leaves his
   hand, and nothing in the others. The transitions of the machine read the button by themselves. */
static eActionSet PlBowls_GetActionSet(sPlayer *player) {
    switch (player->state) {
        case PSTATE_BOWLS_POS:
        case PSTATE_BOWLS_POS_PRIM_DOWN:
        case PSTATE_BOWLS_AIM:
        case PSTATE_BOWLS_AIM_PRIM_DOWN:
        case PSTATE_BOWLS_POWER:
            return ACTIONS_NONE;
        case PSTATE_BOWLS_POWER_PRIM_DOWN:
        case PSTATE_BOWLS_RELEASE:
            return ACTIONS_BOWL;
        default:
            return ACTIONS_NONE;
    }
}

static ePlayerLimits PlBowls_GetLimits(sPlayer *player) {
    return LIMITS_NONE;
}

static int PlBowls_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlBowls_IsServing(sPlayer *player) {
    return TRUE;
}

static int PlBowls_IsAttacking(sPlayer *player) {
    return FALSE;
}

/* Gives the player the machine of this game. */
static void PlBowls_Init(sPlayer *player) {
    player->fsm = &g_plBowlsFsm;
    player->state = PSTATE_BOWLS_NONE;
    player->speechSoundSource = -1;
    PlBowls_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlBowls_SetState(sPlayer *player, u32 state) {
    sFsm *fsm = player->fsm;
    int isComputer = Player_IsComputer(player);
    u32 *currentState = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_SetState(state, fsm, currentState, isComputer);
}

/* Puts the player in `state` as if it came from the empty last one: the present state is not left. */
static void PlBowls_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_BOWLS_NONE;
    PlBowls_SetState(player, state);
}

static void PlBowls_Start(void) {
    PlBowls_Reset(&g_players[0], PSTATE_BOWLS_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plBowlsName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlBowls_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlBowls_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlBowls_UpdateState(void) {
}

/* Stops what g_player was doing: his action, his buttons and his script. Two of the indices are odd. The
   controls are those of player 0, and the hit that it clears is the one with the number of his ball: there
   are only four, and from ball 4 on it writes past the end of gVBPlyrHit. */
static void PlBowls_ResetPlayer(void) {
    sPlayer *player = g_player;

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    gVBPlyrHit[player->ball].flags = 0;
    Controls_ClearPlayer(0);
}

/* Enter handler of PSTATE_BOWLS_COMPLETE: g_player keeps his stance a full while. (prototype name) */
static void VB_SMPM1_ServeBowlFinished(void) {
    g_player->stanceTime = 0;
}

/* Enter handler of PSTATE_BOWLS_POS: stops what g_player was doing and gives him his ball, and notes the time
   in sBowls.startTime. The limits hold for all the players again. (prototype name) */
static void VB_SMPM1Entry_PlayPos(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    g_bowls.startTime = g_game.time;
    PlBowls_ResetPlayer();
    VB_Plyr_SetAllPlyrCol(TRUE);
    Throw_TakeBall();
    g_game.flags &= ~GAME_RAW_STICK;
}

/* Enters the aim of the throw: shows its mark. (prototype name) */
static void VB_SMPM1Entry_PlayAim(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    g_bowls.Status = 0;
    Marks_Show(MARKS_THROW);
    Controls_ClearPlayer(g_player->index);
    Throw_StartAim();
}

/* Enters the choice of the power: clears the controls and the input of all four players, and sets
   GAME_RAW_STICK. The direction that it works out is not used. (prototype name) */
static void VB_SMPM1Entry_PlayPower(void) {
    sVec2 direction;
    u8 i;

    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    for (i = 0; i < MAX_PLAYERS; i++) {
        Controls_ClearPlayer(i);
        Player_ClearInput(&g_players[i]);
    }
    g_bowls.Status = 0;

    direction.x = g_bowlThrow.direction.x;
    direction.y = g_bowlThrow.direction.z;
    if (direction.x != 0.0f || direction.y != 0.0f) {
        Vec2_NormalizeFast(&direction);
    } else {
        Vec2_Copy(&direction, &g_player->facing);
    }
    Angle_FromCosine(Vec2_Dot(&direction, &g_player->facing));      // sic: nothing uses it
    g_game.flags |= GAME_RAW_STICK;
}

/* The computer chooses where to throw. The jack goes to the middle of the court. A bowl goes near the jack:
   at most 1 metre from it with sGame.aiSkill at 100, and 4.5 with it at 0. (prototype name) */
static void VB_SMPM1Entry_AIServeBowlSetup(void) {
    sVec2 target;

    if (g_bowls.state == GSTATE_BOWLS_JACK) {
        Vec2_Set(&target, 0.0f, 0.0f);
    } else {
        f32 random = Random_GetFloat();         // sic: one number for how far and which way

        Vec2_SetPolar(&target, random * ((1.0f - g_game.aiSkill * 0.01f) * 3.5f + 1.0f), random * 65536.0f);
        if (g_bowls.state != GSTATE_BOWLS_JACK) {       // always so here
            target.x += g_balls[0].position.x;
            target.y += g_balls[0].position.z;
        }
    }
    Ai_PlanThrow(&target);
}

/* Clears the controls and the input of the player. (prototype name) */
static void VB_SMPM1Exit_PlayPos(void) {
    Controls_ClearPlayer(g_player->index);
    Player_ClearInput(g_player);
}

/* Does nothing. (prototype name) */
static void VB_SMPM1Exit_PlayAim(void) {
}

/* Hides the mark of the throw (MARKS_THROW). (prototype name) */
static void VB_SMPM1Exit_PlayPower(void) {
    Marks_Hide(MARKS_THROW);
}

/* Is the first button held? (prototype name) */
static int VB_SMPM1TransTest_PrimDown(void) {
    return g_player->buttons & PAD_BUTTON_1;
}

/* Is the first button up? (prototype name) */
static int VB_SMPM1TransTest_PrimUp(void) {
    if (g_player->buttons & PAD_BUTTON_1) {
        return FALSE;
    }
    return TRUE;
}

/* Has the bowl been thrown? (prototype name) */
static int VB_SMPM1TransTest_ServeDone(void) {
    if (g_serve.flags & SERVE_BOWL_THROWN) {
        return TRUE;
    }
    return FALSE;
}
