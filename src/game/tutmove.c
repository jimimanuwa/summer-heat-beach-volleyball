// tutmove.c -- flow of the tutorial on movement
//
// Names are invented unless noted. In those of the states, EASY is the basic tutorial, NORMAL the advanced
// one, and HARD a third level that is never started.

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
#include "replay.h"
#include "snd.h"
#include "sound.h"
#include "vec.h"

#define MENU_BANK           0               // of sounds
#define NUM_POSITIONS       10
#define RUN_TIME            15000           // milliseconds to go through all the positions
#define RESULT_TIME         2500            // how long a result is shown, in milliseconds

static void TutMove_Init(void);
static void TutMove_Update(void);
static void TutMove_Reset(void);
static void TutMove_Restart(void);
static int  TutMove_GetPauseMenu(void);
static void TutMove_UpdateArrow(void);
static void VB_SMGT2_PauseInGame(void);
static void TutMove_PlacePlayer(u8 index);
static int  VB_SMGT2TransTest_IntroDone(void);
static int  VB_SMGT2TransTest_DemoDone(void);
static int  VB_SMGT2TransTest_Rest(void);
static int  VB_SMGT2TransTest_Demo1StartDone(void);
static int  VB_SMGT2TransTest_Demo1MoveLeftDone(void);
static int  VB_SMGT2TransTest_Demo1MoveForwardDone(void);
static int  VB_SMGT2TransTest_Demo1MoveBackDone(void);
static int  VB_SMGT2TransTest_Demo1FinishDone(void);
static int  VB_SMGT2TransTest_PreMoveRightDone(void);
static int  VB_SMGT2TransTest_MoveRightDone(void);
static int  VB_SMGT2TransTest_PreMoveForwardDone(void);
static int  VB_SMGT2TransTest_MoveForwardDone(void);
static int  VB_SMGT2TransTest_PreMoveBackDone(void);
static int  VB_SMGT2TransTest_MoveBackDone(void);
static int  VB_SMGT2TransTest_PreMoveServeDone(void);
static int  TutMove_IsAdvanced1Done(void);
static int  VB_SMGT2TransTest_Quit(void);
static int  TutMove_IsBadResultDone(void);
static int  TutMove_IsGoodResultDone(void);
static int  TutMove_IsVenueGone(void);
static void TutMove_EnterBasicIntro(void);
static void VB_SMGT2Exit_Intro(void);
static void TutMove_HideVenue(void);
static void TutMove_LeaveVenue(void);
static void VB_SMGT2Entry_Demo1Start(void);
static void VB_SMGT2Exit_Demo(void);
static void VB_SMGT2UpdateTimeRate(void);
static void VB_SMGT2Entry_Demo1MoveLeft(void);
static void VB_SMGT2Entry_Demo1MoveForward(void);
static void VB_SMGT2Entry_Demo1MoveBack(void);
static void VB_SMGT2Entry_Demo1Finish(void);
static void VB_SMGT2Exit_Demo1Finish(void);
static void VB_SMGT2Entry_PreMoveRight(void);
static void VB_SMGT2Exit_PreMoveRight(void);
static void VB_SMGT2Exit_MoveRight(void);
static void VB_SMGT2Entry_PreMoveForward(void);
static void VB_SMGT2Exit_PreMoveForward(void);
static void VB_SMGT2Exit_MoveForward(void);
static void VB_SMGT2Entry_PreMoveBack(void);
static void VB_SMGT2Exit_PreMoveBack(void);
static void VB_SMGT2Exit_MoveBack(void);
static void VB_SMGT2Entry_MoveFinished(void);
static void VB_SMGT2Exit_MoveFinished(void);
static void VB_SMGT2UpdateMoveFinished(void);
static void VB_SMGT2Entry_Intro(void);
static void TutMove_EnterPreAdvanced1(void);
static void TutMove_LeavePreAdvanced1(void);
static void TutMove_UpdateAdvanced1(void);
static void TutMove_Judge(void);
static void TutMove_LeaveResult(void);
static void TutMove_ClearControls(void);
static void TutMove_EnterPassed(void);
static void VB_SMGT2Entry_Quit(void);
static void TutMove_EnterEnd(void);
static void TutMove_UpdateState(void);

u32 gVB_SMGT2_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutMoveMode = {
    TutMove_Init,
    TutMove_Update,
    TutMove_Reset,
    TutMove_Restart,
    TutMove_GetPauseMenu,
    0
};

char g_tutMoveName[40] = "NULL";

sVec3 g_tutMovePositions[NUM_POSITIONS] = {
    { 1.0f, 0.2f, -3.0f },
    { 1.0f, 0.2f, 3.0f },
    { 7.0f, 0.2f, -3.0f },
    { 7.0f, 0.2f, 3.0f },
    { 1.0f, 0.2f, -3.0f },
    { 1.0f, 0.2f, 3.0f },
    { 7.0f, 0.2f, -3.0f },
    { 7.0f, 0.2f, 3.0f },
    { 1.0f, 0.2f, -3.0f },
    { 1.0f, 0.2f, 3.0f }
};

sFsmTransition g_tutMoveTransitions[] = {
    /*  0 */ { VB_SMGT2TransTest_IntroDone, GSTATE_TUT_MOVE_EASY_HIDE_VENUE },
    /*  1 */ { VB_SMGT2TransTest_DemoDone, GSTATE_TUT_MOVE_EASY_REST },    // no state uses it
    /*  2 */ { VB_SMGT2TransTest_Rest, GSTATE_TUT_MOVE_EASY_INTRO },
    /*  3 */ { VB_SMGT2TransTest_Demo1StartDone, GSTATE_TUT_MOVE_EASY_DEMO_1_MOVE_LEFT },
    /*  4 */ { VB_SMGT2TransTest_Demo1MoveLeftDone, GSTATE_TUT_MOVE_EASY_DEMO_1_MOVE_FORWARD },
    /*  5 */ { VB_SMGT2TransTest_Demo1MoveForwardDone, GSTATE_TUT_MOVE_EASY_DEMO_1_MOVE_BACK },
    /*  6 */ { VB_SMGT2TransTest_Demo1MoveBackDone, GSTATE_TUT_MOVE_EASY_DEMO_1_FINISH },
    /*  7 */ { VB_SMGT2TransTest_Demo1FinishDone, GSTATE_TUT_MOVE_EASY_PRE_MOVE_RIGHT },
    /*  8 */ { VB_SMGT2TransTest_PreMoveRightDone, GSTATE_TUT_MOVE_EASY_MOVE_RIGHT },
    /*  9 */ { VB_SMGT2TransTest_MoveRightDone, GSTATE_TUT_MOVE_EASY_PRE_MOVE_FORWARD },
    /* 10 */ { VB_SMGT2TransTest_PreMoveForwardDone, GSTATE_TUT_MOVE_EASY_MOVE_FORWARD },
    /* 11 */ { VB_SMGT2TransTest_MoveForwardDone, GSTATE_TUT_MOVE_EASY_PRE_MOVE_BACK },
    /* 12 */ { VB_SMGT2TransTest_PreMoveBackDone, GSTATE_TUT_MOVE_EASY_MOVE_BACK },
    /* 13 */ { VB_SMGT2TransTest_MoveBackDone, GSTATE_TUT_MOVE_EASY_MOVE_FINISHED },
    /* 14 */ { VB_SMGT2TransTest_IntroDone, GSTATE_TUT_MOVE_NORMAL_HIDE_VENUE },
    /* 15 */ { VB_SMGT2TransTest_PreMoveServeDone, GSTATE_TUT_MOVE_NORMAL_ADVANCED_1 },
    /* 16 */ { TutMove_IsAdvanced1Done, GSTATE_TUT_MOVE_NORMAL_RESULT },
    /* 17 */ { VB_SMGT2TransTest_Quit, GSTATE_TUT_MOVE_QUIT },    // no state uses it
    /* 18 */ { TutMove_IsBadResultDone, GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1 },
    /* 19 */ { TutMove_IsGoodResultDone, GSTATE_TUT_MOVE_NORMAL_MOVE_FINISHED },
    /* 20 */ { Tutorial_IsTimeToSave, GSTATE_TUT_MOVE_SAVE },
    /* 21 */ { Tutorial_IsSaveDone, GSTATE_TUT_MOVE_AFTER_SAVE },
    /* 22 */ { TutMove_IsVenueGone, GSTATE_TUT_MOVE_EASY_DEMO_1_START },
    /* 23 */ { TutMove_IsVenueGone, GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1 },
    /* 24 */ { PlCond_Always, GSTATE_TUT_MOVE_END },
    /* 25 */ { Tutorial_IsTimeToEnd, GSTATE_TUT_MOVE_END }
};

u32 g_tutMoveGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_tutMoveStates[] = {
    // GSTATE_TUT_MOVE_EASY_INTRO
    { NULL, NULL, NULL, TutMove_EnterBasicIntro, VB_SMGT2Exit_Intro, NULL,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_HIDE_VENUE
    { NULL, NULL, NULL, TutMove_HideVenue, TutMove_LeaveVenue, NULL,
      { 22, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_DEMO_1_START
    { NULL, NULL, NULL, VB_SMGT2Entry_Demo1Start, VB_SMGT2Exit_Demo, VB_SMGT2UpdateTimeRate,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_DEMO_1_MOVE_LEFT
    { NULL, NULL, NULL, VB_SMGT2Entry_Demo1MoveLeft, VB_SMGT2Exit_Demo, VB_SMGT2UpdateTimeRate,
      { 4, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_DEMO_1_MOVE_FORWARD
    { NULL, NULL, NULL, VB_SMGT2Entry_Demo1MoveForward, VB_SMGT2Exit_Demo, VB_SMGT2UpdateTimeRate,
      { 5, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_DEMO_1_MOVE_BACK
    { NULL, NULL, NULL, VB_SMGT2Entry_Demo1MoveBack, VB_SMGT2Exit_Demo, VB_SMGT2UpdateTimeRate,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_DEMO_1_FINISH
    { NULL, NULL, NULL, VB_SMGT2Entry_Demo1Finish, VB_SMGT2Exit_Demo1Finish, VB_SMGT2UpdateTimeRate,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_PRE_MOVE_RIGHT
    { NULL, NULL, NULL, VB_SMGT2Entry_PreMoveRight, VB_SMGT2Exit_PreMoveRight, NULL,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_MOVE_RIGHT
    { NULL, NULL, NULL, NULL, VB_SMGT2Exit_MoveRight, NULL,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_PRE_MOVE_FORWARD
    { NULL, NULL, NULL, VB_SMGT2Entry_PreMoveForward, VB_SMGT2Exit_PreMoveForward, NULL,
      { 10, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_MOVE_FORWARD
    { NULL, NULL, NULL, NULL, VB_SMGT2Exit_MoveForward, NULL,
      { 11, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_PRE_MOVE_BACK
    { NULL, NULL, NULL, VB_SMGT2Entry_PreMoveBack, VB_SMGT2Exit_PreMoveBack, NULL,
      { 12, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_MOVE_BACK
    { NULL, NULL, NULL, NULL, VB_SMGT2Exit_MoveBack, NULL,
      { 13, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_MOVE_FINISHED
    { NULL, NULL, NULL, VB_SMGT2Entry_MoveFinished, VB_SMGT2Exit_MoveFinished, VB_SMGT2UpdateMoveFinished,
      { 20, 25, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_EASY_REST
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 2, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_INTRO
    { NULL, NULL, NULL, VB_SMGT2Entry_Intro, VB_SMGT2Exit_Intro, NULL,
      { 14, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_HIDE_VENUE
    { NULL, NULL, NULL, TutMove_HideVenue, TutMove_LeaveVenue, NULL,
      { 23, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_DEMO_1_START
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_DEMO_1_MOVE_LEFT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_DEMO_1_MOVE_FORWARD
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_DEMO_1_MOVE_BACK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_DEMO_1_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1
    { NULL, NULL, NULL, TutMove_EnterPreAdvanced1, TutMove_LeavePreAdvanced1, NULL,
      { 15, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_ADVANCED_1
    { NULL, NULL, NULL, NULL, NULL, TutMove_UpdateAdvanced1,
      { 16, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_RESULT
    { NULL, NULL, NULL, TutMove_Judge, TutMove_LeaveResult, TutMove_ClearControls,
      { 18, 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_MOVE_BACK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_MOVE_FINISHED
    { NULL, NULL, NULL, TutMove_EnterPassed, VB_SMGT2Exit_MoveFinished, VB_SMGT2UpdateMoveFinished,
      { 20, 25, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NORMAL_REST
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_INTRO
    { NULL, NULL, NULL, TutMove_EnterBasicIntro, VB_SMGT2Exit_Intro, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_DEMO_1_START
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_DEMO_1_MOVE_LEFT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_DEMO_1_MOVE_FORWARD
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_DEMO_1_MOVE_BACK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_DEMO_1_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_MOVE_RIGHT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_MOVE_FORWARD
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_MOVE_BACK
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_MOVE_FINISHED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_HARD_REST
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_QUIT
    { NULL, NULL, NULL, VB_SMGT2Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_SAVE
    { NULL, NULL, NULL, Tutorial_EnterSave, NULL, VB_SMGT2UpdateMoveFinished,
      { 21, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_AFTER_SAVE
    { NULL, NULL, NULL, NULL, NULL, VB_SMGT2UpdateMoveFinished,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_END
    { NULL, NULL, NULL, TutMove_EnterEnd, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_MOVE_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutMoveFsm = {
    g_tutMoveStates - GSTATE_TUT_MOVE_EASY_INTRO,
    g_tutMoveTransitions,
    TutMove_UpdateState,
    g_tutMoveGlobalTransitions,
    GSTATE_TUT_MOVE_EASY_INTRO,
    GSTATE_TUT_MOVE_NULL
};

sTutMove g_tutMove;

/* Sets up the tutorial: players 0 and 1 on the court, the machine of the players (g_plTutMoveMode) and the
   zones. The machine of the tutorial waits in GSTATE_TUT_MOVE_EASY_REST for TutMove_Restart(). */
static void TutMove_Init(void) {
    u32 i;

    memset(&g_tutMove, 0, sizeof(g_tutMove));
    g_tutMove.arrow = NO_ARROW;
    Zone_Init(&g_tutMove.zone);
    Zone_Init(&g_tutMove.unk5C);
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutMoveMode;
        g_plTutMoveMode.init(&g_players[i]);
        TutMove_PlacePlayer(i);
    }
    TutMove_Reset();
    VB_Ball_RegisterNonPlayerHit(&g_balls[0], TRUE);
    g_match.servingTeam = 0;
    g_tutMove.failed = FALSE;
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Wipe_Reset();
}

static void TutMove_SetState(u32 state) {
    Fsm_SetState(state, g_tutMove.fsm, &g_tutMove.state, FALSE);
}

static void TutMove_Reset(void) {
    g_tutMove.fsm = &g_tutMoveFsm;
    g_tutMove.state = GSTATE_TUT_MOVE_NULL;
    TutMove_SetState(GSTATE_TUT_MOVE_EASY_REST);
}

/* Starts the level that was chosen (g_tutorialLevel, in subgame.c): the basic tutorial, or else the advanced
   one. */
static void TutMove_Restart(void) {
    if (Tutorial_IsBasic()) {
        TutMove_SetState(GSTATE_TUT_MOVE_EASY_INTRO);
    } else {
        TutMove_SetState(GSTATE_TUT_MOVE_NORMAL_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutMove_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutMove.fsm;
        state = &g_tutMove.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

static void TutMove_UpdateState(void) {
}

/* The menu of the pause: PAUSE_MENU_TRAINING in the lessons, from GSTATE_TUT_MOVE_EASY_PRE_MOVE_RIGHT to
   ..._EASY_MOVE_BACK and from ..._NORMAL_PRE_ADVANCED_1 to ..._NORMAL_MOVE_BACK, and in
   ..._EASY_REST and ..._NORMAL_REST, where START opens it, and PAUSE_MENU_TRAINING_OVER, which opens by
   itself, in GSTATE_TUT_MOVE_END. PAUSE_MENU_NONE otherwise. */
static int TutMove_GetPauseMenu(void) {
    switch (g_tutMove.state) {
        case GSTATE_TUT_MOVE_EASY_PRE_MOVE_RIGHT:
        case GSTATE_TUT_MOVE_EASY_MOVE_RIGHT:
        case GSTATE_TUT_MOVE_EASY_PRE_MOVE_FORWARD:
        case GSTATE_TUT_MOVE_EASY_MOVE_FORWARD:
        case GSTATE_TUT_MOVE_EASY_PRE_MOVE_BACK:
        case GSTATE_TUT_MOVE_EASY_MOVE_BACK:
        case GSTATE_TUT_MOVE_EASY_REST:
        case GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1:
        case GSTATE_TUT_MOVE_NORMAL_ADVANCED_1:
        case GSTATE_TUT_MOVE_NORMAL_RESULT:
        case GSTATE_TUT_MOVE_NORMAL_MOVE_BACK:
        case GSTATE_TUT_MOVE_NORMAL_REST:
            return PAUSE_MENU_TRAINING;
        case GSTATE_TUT_MOVE_END:
            return PAUSE_MENU_TRAINING_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_TUT_MOVE_NONE, without moving him. Nothing calls it. */
void TutMove_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_MOVE_NONE);
}

/* Puts a player where the game starts. */
static void TutMove_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetStartPosition(player, &position);
    Player_GetStartFacing(player, &facing);
    if (index == 0) {
        position.x -= 0.15f;
    }
    Player_Place(player, ANIM_IDLE_SMOOTHSANDRIGHT, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_MOVE_NONE);
}

/* Has the result of the run of the advanced tutorial been shown long enough? (invented name) */
static int TutMove_IsResultDone(void) {
    u32 elapsed = g_game.time - g_tutMove.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

static void TutMove_ShowTimer(void) {
    Hud_SetTimeLeft((g_tutMove.timeLeft + 500) / 1000, 0);
}

/* Is player 0 in `zone`? The same test as Zone_Contains(), with his position. (invented name) */
static int TutMove_IsPlayerInZone(sZone *zone) {
    if (g_players[0].position.z < zone->position.z - zone->width * 0.5f
        || g_players[0].position.z > zone->position.z + zone->width * 0.5f) {
        return FALSE;
    }
    if (g_players[0].position.x > zone->position.x + zone->length * 0.5f
        || g_players[0].position.x < zone->position.x - zone->length * 0.5f) {
        return FALSE;
    }
    return TRUE;
}

/* The introduction of the basic tutorial (GSTATE_TUT_MOVE_EASY_INTRO and ..._HARD_INTRO): starts the flyby
   and MUSIC_LOADING, puts both players in place, and shows the text. (invented name) */
static void TutMove_EnterBasicIntro(void) {
    Wipe_Reset();
    VB_Hud_Clear(FALSE);
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    Controls_ClearAll();
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Fx_Set(FX_FLYBY);
    TutMove_PlacePlayer(0);
    TutMove_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    Hud_SetVenueText(TEXT_MOVEMENT);
    Hud_Show(HUD_VENUE);
    g_tutMove.startTime = g_game.time;
    Hud_ShowDemoText(TEXT_TUT_MOVE_EASY_INTRO);
    Hud_Show(HUD_CONTINUE);
}

static void TutMove_HideVenue(void) {
    Hud_Hide(HUD_VENUE);
}

/* The introduction of the advanced tutorial (GSTATE_TUT_MOVE_NORMAL_INTRO): starts the fly-by, puts both
   players in place, and shows the text, which is that of the third level: the one of NORMAL is empty.
   (prototype name) */
static void VB_SMGT2Entry_Intro(void) {
    VB_Hud_Clear(FALSE);
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Controls_ClearAll();
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Fx_Set(FX_FLYBY);
    TutMove_PlacePlayer(0);
    TutMove_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    Hud_SetVenueText(TEXT_MOVEMENT);
    Hud_Show(HUD_VENUE);
    g_tutMove.startTime = g_game.time;
    Hud_ShowDemoText(TEXT_TUT_MOVE_HARD_INTRO);
    Hud_Show(HUD_CONTINUE);
}

/* Starts the demonstration of the basic tutorial: puts both players in place, player 1 played by the
   computer, asks for the recorded demonstration (REPLAY_SHOW_TUTORIAL) and sets both random seeds to 0.
   (prototype name) */
static void VB_SMGT2Entry_Demo1Start(void) {
    Hud_Show(HUD_DEMO);
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Controls_ClearPlayer(0);
    TutMove_PlacePlayer(0);
    TutMove_PlacePlayer(1);
    Hud_Hide(HUD_VENUE);
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_MOVE_NET);
    g_game.playerMode->reset(&g_players[1], PSTATE_TUT_MOVE_NET);
    Player_SetComputer(&g_players[1]);
    g_tutMove.startPauseTime = g_game.systemTime;
    g_game.timeScale = 1.0f;
    g_replays.flags |= REPLAY_SHOW_TUTORIAL;
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
}

/* Stops the time of the demonstration. (prototype name) */
static void VB_SMGT2_PauseDemo(void) {
    g_tutMove.startPauseTime = g_game.systemTime;
    g_game.timeScale = 0.0f;
}

/* Pauses the demonstration as the demonstrator starts to his right, with a text on the partner. (prototype
   name) */
static void VB_SMGT2Entry_Demo1MoveLeft(void) {
    VB_SMGT2_PauseDemo();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_DEMO_1_MOVE_LEFT);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Pauses the demonstration before the move forward, with a text on the partner. (prototype name) */
static void VB_SMGT2Entry_Demo1MoveForward(void) {
    VB_SMGT2_PauseDemo();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_DEMO_1_MOVE_FORWARD);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Pauses the demonstration before the move back, with a text on the partner. (prototype name) */
static void VB_SMGT2Entry_Demo1MoveBack(void) {
    VB_SMGT2_PauseDemo();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_DEMO_1_MOVE_BACK);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Pauses the demonstration at its end. (prototype name) */
static void VB_SMGT2Entry_Demo1Finish(void) {
    VB_SMGT2_PauseDemo();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_YOU_TRY);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Places the players and asks for the partner to be moved to the side, for which the player goes to the
   right. (prototype name) */
static void VB_SMGT2Entry_PreMoveRight(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Controls_ClearPlayer(0);
    TutMove_PlacePlayer(0);
    TutMove_PlacePlayer(1);
    g_teams[0].nearNet = 0;
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_MOVE_BACK);
    g_game.playerMode->reset(&g_players[1], PSTATE_TUT_MOVE_BACK);
    Player_SetComputer(&g_players[1]);
    VB_SMGT2_PauseInGame();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_MOVE_RIGHT);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Places the players for a lesson on moving to serve, which only the prototype has. No state uses it, and its
   text is empty. (prototype name) */
void VB_SMGT2Entry_PreMoveServe(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Controls_ClearPlayer(0);
    TutMove_PlacePlayer(0);
    TutMove_PlacePlayer(1);
    g_teams[0].nearNet = 0;
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_MOVE_SERVE_CHOOSE);
    g_game.playerMode->reset(&g_players[1], PSTATE_TUT_MOVE_PARTNER_SERVES);
    Player_SetComputer(&g_players[1]);
    VB_SMGT2_PauseInGame();
    Hud_ShowText(TEXT_TUT_MOVE_NORMAL_MOVE_SERVE);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Sets up the run of the advanced tutorial (GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1), and again after a
   failure: the camera, both players in place, the first zone, RUN_TIME left, and the text, with the time
   stopped. (invented name) */
static void TutMove_EnterPreAdvanced1(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Controls_ClearPlayer(0);
    g_tutMove.timeLeft = RUN_TIME;
    g_tutMove.numReached = 0;
    Zone_Place(&g_tutMove.zone, ZONE_2_BY_2, ZONE_PLAIN, &g_tutMovePositions[0]);
    TutMove_PlacePlayer(0);
    TutMove_PlacePlayer(1);
    g_teams[0].nearNet = 0;
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_MOVE_NET);
    g_game.playerMode->reset(&g_players[1], PSTATE_TUT_MOVE_NET);
    Player_SetComputer(&g_players[1]);
    VB_SMGT2_PauseInGame();
    if (g_tutMove.failed) {                    // both say the same
        Hud_ShowText(TEXT_TUT_MOVE_HARD_MOVE_MARKERS);
    } else {
        Hud_ShowText(TEXT_TUT_MOVE_HARD_MOVE_MARKERS);
    }
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Ends the run of the advanced tutorial (GSTATE_TUT_MOVE_NORMAL_RESULT): shows whether all NUM_POSITIONS
   places were reached, and keeps that in `failed` and the time in `judgeTime`. (invented name) */
static void TutMove_Judge(void) {
    g_tutMove.judgeTime = g_game.time;
    Hud_HideTutorial();
    if (g_tutMove.numReached >= NUM_POSITIONS) {
        g_tutMove.failed = FALSE;
        Hud_Show(HUD_TUT_OK);
    } else {
        g_tutMove.failed = TRUE;
        Hud_Show(HUD_TUT_FAILED);
    }
}

/* Pauses the game and asks for the partner to be sent to the back of the court, for which the player goes
   forward. (prototype name) */
static void VB_SMGT2Entry_PreMoveForward(void) {
    VB_SMGT2_PauseInGame();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_MOVE_FORWARD);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Pauses the game and asks for the partner to be sent to the net, for which the player goes back. (prototype
   name) */
static void VB_SMGT2Entry_PreMoveBack(void) {
    VB_SMGT2_PauseInGame();
    Hud_ShowText(TEXT_TUT_MOVE_EASY_MOVE_BACK);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* The end of the basic tutorial (GSTATE_TUT_MOVE_EASY_MOVE_FINISHED): notes in the profile that it is passed,
   and shows what that unlocks or, if nothing, the congratulations. (prototype name) */
static void VB_SMGT2Entry_MoveFinished(void) {
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_MOVE);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
}

/* Stops the time of the game. (prototype name) */
static void VB_SMGT2_PauseInGame(void) {
    g_tutMove.startPauseTime = g_game.systemTime;
    g_game.timeScale = 0.0f;
}

/* Leaves the tutorial. No transition that a state tests leads here. (prototype name) */
static void VB_SMGT2Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

/* The end of the advanced tutorial (GSTATE_TUT_MOVE_NORMAL_MOVE_FINISHED): the tutorial is passed. Notes that
   in the profile, and shows what was unlocked, or the congratulations when there is nothing new. (invented
   name) */
static void TutMove_EnterPassed(void) {
    Hud_HideTutorial();
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_MOVE);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
}

static void TutMove_EnterEnd(void) {
    gUnlockQueueLength = 0;
}

/* Leaves the introduction: hides its text and starts the music of the court. (prototype name) */
static void VB_SMGT2Exit_Intro(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Fx_Set(FX_NORMAL);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
}

static void TutMove_LeaveVenue(void) {
    VB_Game_EnableReplays();
    Hud_HideTutorial();
}

/* Hides the text of a tutorial, with CROSS ignored until it is let go and the effects back to normal. Nothing
   uses it. (invented name) */
void TutMove_LeaveText(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Fx_Set(FX_NORMAL);
}

/* Leaves a step of the demonstration: waits for CROSS to be released, clears the input and hides the text.
   (prototype name) */
static void VB_SMGT2Exit_Demo(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_ClearPlayer(0);
    Hud_HideTutorial();
}

/* Leaves the end of the demonstration: hides the text and HUD_DEMO, and ends the replay. (prototype name) */
static void VB_SMGT2Exit_Demo1Finish(void) {
    VB_SMGT2Exit_Demo();
    Hud_HideTutorial();
    Replay_Stop();
    Hud_Hide(HUD_DEMO);
}

/* Leaves the explanation at normal speed and shows the right arrow. (prototype name) */
static void VB_SMGT2Exit_PreMoveRight(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    g_tutMove.arrow = HUD_TUT_RIGHT;
    Hud_Show(HUD_TUT_RIGHT);
}

/* A copy of VB_SMGT2Exit_PreMoveRight that no state uses. (prototype name) */
void VB_SMGT2Exit_PreMoveServe(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    g_tutMove.arrow = HUD_TUT_RIGHT;
    Hud_Show(HUD_TUT_RIGHT);
}

/* The partner has moved to the side: hides the arrow. (prototype name) */
static void VB_SMGT2Exit_MoveRight(void) {
    Hud_HideTutorial();
    Hud_Hide(HUD_TUT_RIGHT);
}

/* Leaves the explanation at normal speed and shows the forward arrow. (prototype name) */
static void VB_SMGT2Exit_PreMoveForward(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    g_tutMove.arrow = HUD_TUT_UP;
    Hud_Show(HUD_TUT_UP);
}

/* The partner has gone back: hides the arrow. (prototype name) */
static void VB_SMGT2Exit_MoveForward(void) {
    Hud_HideTutorial();
}

/* Leaves the explanation at normal speed and shows the back arrow. (prototype name) */
static void VB_SMGT2Exit_PreMoveBack(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    g_tutMove.arrow = HUD_TUT_DOWN;
    Hud_Show(HUD_TUT_DOWN);
}

/* The partner has come to the net: hides the arrow. (prototype name) */
static void VB_SMGT2Exit_MoveBack(void) {
    Hud_HideTutorial();
}

/* Leaves GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1: starts the run, with the time at normal speed, an arrow and
   the counter. TutMove_UpdateTimer() counts from the startTime that this sets. (invented name) */
static void TutMove_LeavePreAdvanced1(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    g_tutMove.arrow = HUD_TUT_RIGHT;
    Hud_Show(HUD_TUT_RIGHT);
    Hud_Show(HUD_COUNTER);
    g_tutMove.startTime = g_game.time;
}

static void TutMove_LeaveResult(void) {
    Hud_HideTutorial();
    Hud_Hide(HUD_COUNTER);
}

/* Waits for CROSS to be released and hides the text and the unlocked sign. (prototype name) */
static void VB_SMGT2Exit_MoveFinished(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Hud_Hide(HUD_UNLOCKED);
}

/* On CROSS, puts the time back to normal speed and hides the text. (prototype name) */
static void VB_SMGT2UpdateTimeRate(void) {
    sGame *game = &g_game;

    if (Controls_AnyPressed(BUTTON_CROSS)) {
        if (game->timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            game->timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
}

/* The end of the training: the player does not move. (prototype name) */
static void VB_SMGT2UpdateMoveFinished(void) {
    Controls_ClearPlayer(0);
}

/* Works out timeLeft: the milliseconds that are left of RUN_TIME, or 0 when there are none.
   (invented name) */
static void TutMove_UpdateTimer(void) {
    g_tutMove.timeLeft = RUN_TIME - (g_game.time - g_tutMove.startTime);
    if (g_tutMove.timeLeft < 0) {
        g_tutMove.timeLeft = 0;
    }
}

/* The run of the advanced tutorial (GSTATE_TUT_MOVE_NORMAL_ADVANCED_1): the arrow, the time left, and the
   next zone when player 0 reaches the present one. (invented name) */
static void TutMove_UpdateAdvanced1(void) {
    sZone *zone = &g_tutMove.zone;

    TutMove_UpdateArrow();
    TutMove_UpdateTimer();
    TutMove_ShowTimer();
    if (TutMove_IsPlayerInZone(zone)) {
        g_tutMove.numReached++;
        // BUG: after the last zone this place is past the end of g_tutMovePositions. The zone is hidden below
        Zone_Place(zone, ZONE_2_BY_2, ZONE_PLAIN, &g_tutMovePositions[g_tutMove.numReached]);
    }
    if (g_tutMove.numReached >= NUM_POSITIONS) {
        Zone_Hide(zone);
    }
}

/* Tells the player which way the next position is. (invented name) */
static void TutMove_UpdateArrow(void) {
    sVec2 forward = { 1.0f, 0.0f };
    sVec2 direction;
    sVec3 way;
    u16 angle;
    u32 arrow;

    Vec3_Subtract(&way, &g_tutMovePositions[g_tutMove.numReached], &g_players[0].position);
    direction.x = way.x;
    direction.y = way.z;
    if (Float_Abs(direction.x) <= 0.0f && Float_Abs(direction.y) <= 0.0f) {
        return;
    }
    Vec2_NormalizeFast(&direction);
    angle = Angle_FromCosine(Vec2_Dot(&direction, &forward));
    if (angle < Angle_FromDegrees(45)) {
        arrow = HUD_TUT_DOWN;
    } else if (angle > Angle_FromDegrees(135)) {
        arrow = HUD_TUT_UP;
    } else if (Vec2_Cross(&direction, &forward) > 0.0f) {
        arrow = HUD_TUT_RIGHT;
    } else {
        arrow = HUD_TUT_LEFT;
    }
    if (arrow != g_tutMove.arrow) {
        if (g_tutMove.arrow != NO_ARROW) {
            Hud_Hide(g_tutMove.arrow);
        }
        Hud_Show(arrow);
        g_tutMove.arrow = arrow;
    }
}

static void TutMove_ClearControls(void) {
    Controls_ClearPlayer(0);
}

/* Has CROSS been pressed on the introduction? (prototype name) */
static int VB_SMGT2TransTest_IntroDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed after the demonstration? No state tests it. (prototype name) */
static int VB_SMGT2TransTest_DemoDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed to start again? (prototype name) */
static int VB_SMGT2TransTest_Rest(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has the demonstrator started to his right? He begins at z = -1.5, and this waits for -1.3. (prototype
   name) */
static int VB_SMGT2TransTest_Demo1StartDone(void) {
    if (g_players[0].position.z > -1.3f) {
        return TRUE;
    }
    return FALSE;
}

/* Has the demonstrator gone far enough to his right? guess: the left of the name is the partner's, who takes
   the side that he leaves. (prototype name) */
static int VB_SMGT2TransTest_Demo1MoveLeftDone(void) {
    if (g_players[0].position.z > 1.3f) {
        return TRUE;
    }
    return FALSE;
}

/* Has the demonstrator moved forward far enough? (prototype name) */
static int VB_SMGT2TransTest_Demo1MoveForwardDone(void) {
    if (g_players[0].position.x < 1.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Has the demonstrator moved back far enough? (prototype name) */
static int VB_SMGT2TransTest_Demo1MoveBackDone(void) {
    if (g_players[0].position.x > 5.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Waits for CROSS, with the menu sound. (prototype name) */
static int VB_SMGT2TransTest_Demo1FinishDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Waits for CROSS, with the menu sound. (prototype name) */
static int VB_SMGT2TransTest_PreMoveRightDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has player 1, whom the computer moves, gone far enough to his left? He does when player 0 goes to the right
   (Ai_CoverFreeSide()). (prototype name) */
static int VB_SMGT2TransTest_MoveRightDone(void) {
    if (g_players[1].position.z < -1.3f) {
        return TRUE;
    }
    return FALSE;
}

/* Waits for CROSS, with the menu sound. (prototype name) */
static int VB_SMGT2TransTest_PreMoveForwardDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has player 1, whom the computer moves, passed x = 5, away from the net? (prototype name) */
static int VB_SMGT2TransTest_MoveForwardDone(void) {
    if (g_players[1].position.x > 5.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Waits for CROSS, with the menu sound. (prototype name) */
static int VB_SMGT2TransTest_PreMoveBackDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has player 1, whom the computer moves, come within 1 metre of the net? (prototype name) */
static int VB_SMGT2TransTest_MoveBackDone(void) {
    if (g_players[1].position.x < 1.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed? Plays the sound of the menu if so. Nothing uses it. (invented name) */
int TutMove_IsCrossPressed(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed on the text before the run (GSTATE_TUT_MOVE_NORMAL_PRE_ADVANCED_1)? (prototype name;
   there it comes before a lesson on moving to serve) */
static int VB_SMGT2TransTest_PreMoveServeDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

static int TutMove_IsTimeUp(void) {
    return g_tutMove.timeLeft <= 0;
}

/* Is the run of the advanced tutorial over: all the places reached, or no time left? (invented name) */
static int TutMove_IsAdvanced1Done(void) {
    if (g_tutMove.numReached >= NUM_POSITIONS || TutMove_IsTimeUp()) {
        return TRUE;
    }
    return FALSE;
}

/* Has the result of a good run been shown long enough? (invented name) */
static int TutMove_IsGoodResultDone(void) {
    if (!g_tutMove.failed) {
        return TutMove_IsResultDone();
    }
    return FALSE;
}

/* Has the result of a failed run been shown long enough? (invented name) */
static int TutMove_IsBadResultDone(void) {
    if (g_tutMove.failed) {
        return TutMove_IsResultDone();
    }
    return FALSE;
}

static int TutMove_IsVenueGone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Has START been pressed? No state tests it. (prototype name) */
static int VB_SMGT2TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
