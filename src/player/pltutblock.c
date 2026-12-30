// pltutblock.c -- players of the tutorial on blocking
//
// Names are invented unless noted.

#include "common.h"
#include "fsm.h"
#include "game.h"
#include "gstate.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

static void PlTutBlock_Init(sPlayer *player);
static void PlTutBlock_Reset(sPlayer *player, u32 state);
static void PlTutBlock_Update(sPlayer *player, int runAi);
static eMovement PlTutBlock_GetMovement(sPlayer *player);
static ePlayerLimits PlTutBlock_GetLimits(sPlayer *player);
static int  PlTutBlock_IsDependentState(sPlayer *player);
static void PlTutBlock_Start(void);
static eActionSet PlTutBlock_GetActionSet(sPlayer *player);
static int  PlTutBlock_IsServing(sPlayer *player);
static int  PlTutBlock_IsAttacking(sPlayer *player);
static void PlTutBlock_ResetPlayer(void);
static void PlTutBlock_UpdateState(void);

char g_plTutBlockName[40] = "NULL";

sPlayerMode g_plTutBlockMode = {
    PlTutBlock_Init,
    PlTutBlock_Reset,
    PlTutBlock_Update,
    PlTutBlock_GetMovement,
    PlTutBlock_GetLimits,
    PlTutBlock_IsDependentState,
    PlTutBlock_Start,
    PlTutBlock_GetActionSet,
    PlTutBlock_IsServing,
    PlTutBlock_IsAttacking
};

sFsmTransition g_plTutBlockTransitions[] = {
    /*  0 */ { PlCond_HasChosenHit, PSTATE_TUT_BLOCK_FIRST_GO },
    /*  1 */ { PlCond_IsSwingTime, PSTATE_TUT_BLOCK_FIRST_SWING },
    /*  2 */ { PlCond_HasHit, PSTATE_TUT_BLOCK_FIRST_HIT },
    /*  3 */ { PlCond_IsFirstNext, PSTATE_TUT_BLOCK_NONE },
    /*  4 */ { PlCond_IsFree, PSTATE_TUT_BLOCK_SECOND_PARTNERS },
    /*  5 */ { PlCond_HasJustTouched, PSTATE_TUT_BLOCK_FIRST_AFTER },
    /*  6 */ { PlCond_HasChangedAction, PSTATE_TUT_BLOCK_FIRST_MINE },
    /*  7 */ { PlCond_HasTouched, PSTATE_TUT_BLOCK_NONE },
    /*  8 */ { PlCond_IsFree, PSTATE_TUT_BLOCK_SECOND_PARTNERS },
    /*  9 */ { PlCond_PartnerTouchedLast, PSTATE_TUT_BLOCK_SECOND_MINE },
    /* 10 */ { PlCond_HasChosenHit, PSTATE_TUT_BLOCK_SECOND_GO },
    /* 11 */ { PlCond_IsSwingTime, PSTATE_TUT_BLOCK_SECOND_SWING },
    /* 12 */ { PlCond_HasHitSecond, PSTATE_TUT_BLOCK_SECOND_HIT },
    /* 13 */ { PlCond_HasJustTouched, PSTATE_TUT_BLOCK_SECOND_AFTER },
    /* 14 */ { PlCond_IsNearNet, PSTATE_TUT_BLOCK_NET },
    /* 15 */ { PlCond_IsAwayFromNet, PSTATE_TUT_BLOCK_BACK },
    /* 16 */ { PlCond_HasChosenBlock, PSTATE_TUT_BLOCK_BLOCK },
    /* 17 */ { PlCond_IsBlockOver, PSTATE_TUT_BLOCK_NET }
};

u32 g_plTutBlockGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plTutBlockStates[] = {
    // PSTATE_TUT_BLOCK_NET
    { NULL, NULL, Ai_WaitAtNet, Block_ClearInput, NULL, NULL,
      { 16, 15, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_BACK
    { Ai_StartWaiting, NULL, Ai_WaitForBall, Player_UpdateTeams, NULL, NULL,
      { 14, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_BLOCK
    { NULL, NULL, Ai_FollowUp, Block_PlayAnim, Block_ClearAction, NULL,
      { 17, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_MINE
    { NULL, NULL, Ai_TakeFirstTouch, NULL, NULL, NULL,
      { 0, 7, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_PARTNERS
    { Ai_ChooseAskedPlace, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { 9, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForFirstTouch, NULL, Hit_Wait,
      { 1, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 2, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 5, 6, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 3, 4, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_FIRST_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_MINE
    { NULL, NULL, Ai_TakeSecondTouch, NULL, NULL, NULL,
      { 10, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_PARTNERS
    { NULL, NULL, Ai_RunToAskedPlace, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForSecondTouch, NULL, Hit_Wait,
      { 11, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 12, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 13, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_AFTER
    { Ai_AskAgain, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 8, FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_SECOND_MISSED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_TUT_BLOCK_NONE
    { NULL, NULL, NULL, PlTutBlock_ResetPlayer, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plTutBlockFsm = {
    g_plTutBlockStates - PSTATE_TUT_BLOCK_NET,
    g_plTutBlockTransitions,
    PlTutBlock_UpdateState,
    g_plTutBlockGlobalTransitions,
    PSTATE_TUT_BLOCK_NET,
    PSTATE_TUT_BLOCK_NONE
};

/* How the player moves in his state, for sPlayer.movement: MOVEMENT_BLOCK at the net, and MOVEMENT_NORMAL in
   the others but PSTATE_TUT_BLOCK_NONE, where he stays where he is. */
static eMovement PlTutBlock_GetMovement(sPlayer *player) {
    switch (player->state) {
        case PSTATE_TUT_BLOCK_NET:
            return MOVEMENT_BLOCK;
        case PSTATE_TUT_BLOCK_BACK:
        case PSTATE_TUT_BLOCK_BLOCK:
        case PSTATE_TUT_BLOCK_FIRST_MINE:
        case PSTATE_TUT_BLOCK_FIRST_PARTNERS:
        case PSTATE_TUT_BLOCK_FIRST_GO:
        case PSTATE_TUT_BLOCK_FIRST_SWING:
        case PSTATE_TUT_BLOCK_FIRST_HIT:
        case PSTATE_TUT_BLOCK_FIRST_AFTER:
        case PSTATE_TUT_BLOCK_FIRST_MISSED:
        case PSTATE_TUT_BLOCK_SECOND_MINE:
        case PSTATE_TUT_BLOCK_SECOND_PARTNERS:
        case PSTATE_TUT_BLOCK_SECOND_GO:
        case PSTATE_TUT_BLOCK_SECOND_SWING:
        case PSTATE_TUT_BLOCK_SECOND_HIT:
        case PSTATE_TUT_BLOCK_SECOND_AFTER:
        case PSTATE_TUT_BLOCK_SECOND_MISSED:
            return MOVEMENT_NORMAL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do. Only at the net can he block, and only as the state of the tutorial says: shallow or
   deep in the lessons of the basic one, and either way in the demonstration and in the advanced one.
   ACTIONS_NONE otherwise. */
static eActionSet PlTutBlock_GetActionSet(sPlayer *player) {
    eActionSet result;

    switch (g_tutBlock.state) {
        case GSTATE_TUT_BLOCK_EASY_SHAL_WAIT_BALL:
        case GSTATE_TUT_BLOCK_EASY_SHAL:
            result = player->state == PSTATE_TUT_BLOCK_NET ? ACTIONS_BLOCK_SHALLOW : ACTIONS_NONE;
            break;
        case GSTATE_TUT_BLOCK_EASY_DEEP_WAIT_BALL:
        case GSTATE_TUT_BLOCK_EASY_DEEP:
            result = player->state == PSTATE_TUT_BLOCK_NET ? ACTIONS_BLOCK_DEEP : ACTIONS_NONE;
            break;
        case GSTATE_TUT_BLOCK_EASY_DEMO_START:
        case GSTATE_TUT_BLOCK_EASY_UNUSED_DEMO_TEXT:
        case GSTATE_TUT_BLOCK_EASY_DEMO_WAIT_BALL:
        case GSTATE_TUT_BLOCK_EASY_DEMO_ATTACK:
        case GSTATE_TUT_BLOCK_EASY_DEMO_TEXT_2:
        case GSTATE_TUT_BLOCK_EASY_DEMO_FINISH:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_WAIT_BALL:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2:
            result = player->state == PSTATE_TUT_BLOCK_NET ? ACTIONS_BLOCK : ACTIONS_NONE;
            break;
        default:
            result = ACTIONS_NONE;
            break;
    }
    return result;
}

static ePlayerLimits PlTutBlock_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

static int PlTutBlock_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlTutBlock_IsServing(sPlayer *player) {
    return FALSE;
}

static int PlTutBlock_IsAttacking(sPlayer *player) {
    return FALSE;
}

/* Gives the player the machine of this game. */
static void PlTutBlock_Init(sPlayer *player) {
    player->fsm = &g_plTutBlockFsm;
    player->state = PSTATE_TUT_BLOCK_NONE;
    player->speechSoundSource = -1;
    PlTutBlock_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlTutBlock_SetState(sPlayer *player, u32 state) {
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
static void PlTutBlock_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_TUT_BLOCK_NONE;
    PlTutBlock_SetState(player, state);
}

static void PlTutBlock_Start(void) {
    PlTutBlock_Reset(&g_players[0], PSTATE_TUT_BLOCK_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plTutBlockName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlTutBlock_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlTutBlock_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlTutBlock_UpdateState(void) {
}

/* Enter handler of PSTATE_TUT_BLOCK_NONE: clears the action, the input and the script of the current player
   (g_player), and gives his ball BALL_FLAGS_RESET, and takes BALL_ATTACKABLE from it. gVBPlyrHit and the
   controls are cleared for player 0, whoever the current one is. */
static void PlTutBlock_ResetPlayer(void) {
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
int VB_SMPT6TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}
