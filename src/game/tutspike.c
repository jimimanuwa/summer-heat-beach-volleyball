// tutspike.c -- flow of the tutorial on the super spike; nothing in the menus starts it
//
// Names are invented unless noted. In those of the states, EASY, NORMAL and HARD are the skill of the
// computer.

#include "cameras.h"
#include "common.h"
#include "fsm.h"
#include "fx.h"
#include "game.h"
#include "gstate.h"
#include "hud.h"
#include "libc.h"
#include "player.h"
#include "plstate.h"
#include "random.h"
#include "snapshot.h"

#define WAIT_TIME           2500            // after the block, in milliseconds

static void TutSpike_Init(void);
static void TutSpike_Update(void);
static void TutSpike_Reset(void);
static void TutSpike_Restart(void);
static int  TutSpike_GetPauseMenu(void);
static void TutSpike_PlacePlayer(u8 index);
static int  VB_SMGT7TransTest_IntroDone(void);
static int  VB_SMGT7TransTest_DemoDone(void);
static int  VB_SMGT7TransTest_BlockDone(void);
static int  VB_SMGT7TransTest_PostBlockFinished(void);
static int  VB_SMGT7TransTest_Restart(void);
static int  VB_SMGT7TransTest_Quit(void);
static void VB_SMGT7Entry_Intro(void);
static void VB_SMGT7Exit_Intro(void);
static void VB_SMGT7Entry_Demo(void);
static void VB_SMGT7Exit_Demo(void);
static void VB_SMGT7Entry_PostBlockWait(void);
static void VB_SMGT7Entry_Quit(void);
static void TutSpike_UpdateState(void);

u32 gVB_SMGT7_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutSpikeMode = {
    TutSpike_Init,
    TutSpike_Update,
    TutSpike_Reset,
    TutSpike_Restart,
    TutSpike_GetPauseMenu,
    0
};

sVec3 g_tutSpikeBallPosition = { -10.0f, 2.0f, 0.0f };

char g_tutSpikeName[40] = "NULL";

sFsmTransition g_tutSpikeTransitions[] = {
    /* 0 */ { VB_SMGT7TransTest_IntroDone, GSTATE_TUT_SPIKE_EASY_DEMO },
    /* 1 */ { VB_SMGT7TransTest_DemoDone, GSTATE_TUT_SPIKE_EASY_BLOCK },
    /* 2 */ { VB_SMGT7TransTest_BlockDone, GSTATE_TUT_SPIKE_EASY_POST_BLOCK_WAIT },
    /* 3 */ { VB_SMGT7TransTest_PostBlockFinished, GSTATE_TUT_SPIKE_EASY_BLOCK_FINISHED },
    /* 4 */ { VB_SMGT7TransTest_Restart, GSTATE_TUT_SPIKE_EASY_INTRO },
    /* 5 */ { VB_SMGT7TransTest_Quit, GSTATE_TUT_SPIKE_QUIT }
};

u32 g_tutSpikeGlobalTransitions[] = { 5, FSM_NO_TRANSITION };

sFsmState g_tutSpikeStates[] = {
    // GSTATE_TUT_SPIKE_EASY_INTRO
    { NULL, NULL, NULL, VB_SMGT7Entry_Intro, VB_SMGT7Exit_Intro, NULL,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_EASY_DEMO
    { NULL, NULL, NULL, VB_SMGT7Entry_Demo, VB_SMGT7Exit_Demo, NULL,
      { 1, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_EASY_BLOCK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 2, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_EASY_POST_BLOCK_WAIT
    { NULL, NULL, NULL, VB_SMGT7Entry_PostBlockWait, NULL, NULL,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_EASY_BLOCK_FINISHED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 4, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_NORMAL_INTRO
    { NULL, NULL, NULL, VB_SMGT7Entry_Intro, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_NORMAL_DEMO
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_NORMAL_BLOCK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_NORMAL_POST_BLOCK_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_NORMAL_BLOCK_FINISHED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_HARD_INTRO
    { NULL, NULL, NULL, VB_SMGT7Entry_Intro, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_HARD_DEMO
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_HARD_BLOCK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_HARD_POST_BLOCK_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_HARD_BLOCK_FINISHED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_QUIT
    { NULL, NULL, NULL, VB_SMGT7Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SPIKE_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutSpikeFsm = {
    g_tutSpikeStates - GSTATE_TUT_SPIKE_EASY_INTRO,
    g_tutSpikeTransitions,
    TutSpike_UpdateState,
    g_tutSpikeGlobalTransitions,
    GSTATE_TUT_SPIKE_EASY_INTRO,
    GSTATE_TUT_SPIKE_NULL
};

sTutSpike g_tutSpike;

/* Sets up the tutorial: the machine of the players (g_plTutSpikeMode) and the ball. Unlike the other
   tutorials, it does not say who is on the court. The machine of the tutorial waits in GSTATE_TUT_SPIKE_NULL
   for TutSpike_Restart(). */
static void TutSpike_Init(void) {
    u32 i;

    memset(&g_tutSpike, 0, sizeof(g_tutSpike));
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutSpikeMode;
        g_plTutSpikeMode.init(&g_players[i]);
        TutSpike_PlacePlayer(i);
    }
    TutSpike_Reset();
    VB_Ball_RegisterNonPlayerHit(&g_balls[0], TRUE);
    g_ballInPlay = 0;
    g_match.servingTeam = 0;
    VB_BallDisableAll();
    g_balls[g_ballInPlay].flags |= BALL_ENABLED;
    Wipe_Reset();
}

static void TutSpike_SetState(u32 state) {
    Fsm_SetState(state, g_tutSpike.fsm, &g_tutSpike.state, FALSE);
}

static void TutSpike_Reset(void) {
    g_tutSpike.fsm = &g_tutSpikeFsm;
    g_tutSpike.state = GSTATE_TUT_SPIKE_NULL;
    TutSpike_SetState(GSTATE_TUT_SPIKE_NULL);
}

/* Starts the level for the difficulty of the game: easy, normal, or else hard. The other tutorials go by
   g_tutorialLevel instead. */
static void TutSpike_Restart(void) {
    if (VB_Game_IsDiffEasy()) {
        TutSpike_SetState(GSTATE_TUT_SPIKE_EASY_INTRO);
    } else if (VB_Game_IsDiffNormal()) {
        TutSpike_SetState(GSTATE_TUT_SPIKE_NORMAL_INTRO);
    } else {
        TutSpike_SetState(GSTATE_TUT_SPIKE_HARD_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutSpike_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutSpike.fsm;
        state = &g_tutSpike.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

static void TutSpike_UpdateState(void) {
}

static int TutSpike_GetPauseMenu(void) {
    return PAUSE_MENU_NONE;
}

/* Puts a player who is present in PSTATE_TUT_SPIKE_NONE, which clears his action, his input and his script,
   without moving him. Nothing calls it. */
void TutSpike_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_SPIKE_NONE);
}

/* Puts a player where the game starts. */
static void TutSpike_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetStartPosition(player, &position);
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_IDLE_SMOOTHSANDRIGHT, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_SPIKE_NONE);
}

/* Puts the ball at `position`, still. (prototype name) */
static void VB_SMGT7_ResetBall(sBall *ball, sVec3 *position) {
    ball->flags &= ~BALL_NET_CROSS_ERROR;
    ball->flags &= ~BALL_UNDER_NET;
    ball->flags &= ~BALL_HELD;
    ball->thisFramesCollisions = 0;
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, position);
}

/* Enter handler of the introduction of the three levels (GSTATE_TUT_SPIKE_EASY_INTRO and its like): sets
   FX_FLYBY, places the players and the ball and shows HUD_VENUE. (prototype name) */
static void VB_SMGT7Entry_Intro(void) {
    Wipe_Reset();
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Fx_Set(FX_FLYBY);
    TutSpike_PlacePlayer(0);
    TutSpike_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    Hud_SetVenueText(TEXT_SUPER_SPIKE);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_CONTINUE);
    g_tutSpike.startTime = g_game.time;
    VB_SMGT7_ResetBall(&g_balls[g_players[0].ball], &g_tutSpikeBallPosition);
    if (!VB_Game_IsDiffEasy()) {
        VB_Game_IsDiffNormal();     // sic: what was done for each level is compiled out
    }
}

/* Enter handler of GSTATE_TUT_SPIKE_EASY_DEMO: hides HUD_VENUE, selects CAMERA_DYNAMIC_3 after a wipe and
   sets both random seeds to 0. No demonstration follows: the state only waits for CROSS. (prototype name) */
static void VB_SMGT7Entry_Demo(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    Hud_Hide(HUD_VENUE);
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
}

/* Notes the time, for VB_SMGT7TransTest_PostBlockFinished(). (prototype name) */
static void VB_SMGT7Entry_PostBlockWait(void) {
    g_tutSpike.passEndTime = g_game.time;
}

/* Hides what the tutorials show and ends the sub game. START brings here from any state. (prototype name) */
static void VB_SMGT7Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

/* Waits for the buttons to be released and sets the normal effects. (prototype name) */
static void VB_SMGT7Exit_Intro(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Fx_Set(FX_NORMAL);
}

/* After the demonstration: puts the player back and sends a ball to him. (prototype name) */
static void VB_SMGT7Exit_Demo(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Controls_ClearPlayer(0);
    TutSpike_PlacePlayer(0);
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_SPIKE_BACK);
    Player_SetComputer(&g_players[1]);
    VB_Ball_FireToGround(&g_balls[g_players[0].ball], &g_balls[g_players[0].ball].prevVel,
                         4.0f, 0.0f, 6.0f, 0.0f, 0.0f, 1.0f);
    Ball_SetMotion(&g_balls[g_players[0].ball], g_game.time, &g_balls[g_players[0].ball].prevVel,
                   &g_balls[g_players[0].ball].position);
    VB_Game_StoreState(&g_snapshot);
}

/* Was CROSS or START pressed? START never gets here: VB_SMGT7TransTest_Quit() is tried before. (prototype
   name) */
static int VB_SMGT7TransTest_IntroDone(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}

/* Was CROSS or START pressed? START never gets here: VB_SMGT7TransTest_Quit() is tried before. (prototype
   name) */
static int VB_SMGT7TransTest_DemoDone(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}

/* Is g_player in PSTATE_TUT_SPIKE_NONE, with the ball dead? He is whoever was updated last. Player 0 is not
   in it here, as VB_SMGT7Exit_Demo() puts him in PSTATE_TUT_SPIKE_BACK and nothing leads from there to it,
   but any other player on the court is. (prototype name) */
static int VB_SMGT7TransTest_BlockDone(void) {
    if (g_player->state == PSTATE_TUT_SPIKE_NONE) {
        return PlCond_IsBallDead();
    }
    return FALSE;
}

/* Has WAIT_TIME passed since VB_SMGT7Entry_PostBlockWait()? (prototype name) */
static int VB_SMGT7TransTest_PostBlockFinished(void) {
    u32 elapsed = g_game.time - g_tutSpike.passEndTime;

    if (elapsed > WAIT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Was CROSS or START pressed? START never gets here: VB_SMGT7TransTest_Quit() is tried before. (prototype
   name) */
static int VB_SMGT7TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}

/* Was START pressed? A global transition: every state tries it before its own. (prototype name) */
static int VB_SMGT7TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
