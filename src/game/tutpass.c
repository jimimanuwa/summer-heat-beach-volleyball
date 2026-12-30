// tutpass.c -- flow of the tutorial on passing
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
#include "team.h"
#include "vec.h"

#define MENU_BANK           0               // of sounds
#define RESULT_TIME         2500            // how long a result is shown, in milliseconds

static void TutPass_Init(void);
static void TutPass_Update(void);
static void TutPass_Reset(void);
static void TutPass_Restart(void);
static int  TutPass_GetPauseMenu(void);
static void TutPass_Freeze(void);
static void TutPass_PlacePlayer(u8 index);
static int  VB_SMGT3TransTest_IntroDone(void);
static int  VB_SMGT3TransTest_DemoDone(void);
static int  VB_SMGT3TransTest_PassDone(void);
static int  VB_SMGT3TransTest_PostPassFinished(void);
static int  VB_SMGT3TransTest_Restart(void);
static int  VB_SMGT3TransTest_PreDemoDone(void);
static int  VB_SMGT3TransTest_InitBallDone(void);
static int  VB_SMGT3TransTest_ReadyToPass(void);
static int  VB_SMGT3TransTest_DemoAboutToPass(void);
static int  VB_SMGT3TransTest_DemoPassContact(void);
static int  VB_SMGT3TransTest_Demo2AboutToPass(void);
static int  VB_SMGT3TransTest_Demo2PassContact(void);
static int  VB_SMGT3TransTest_FirstPassContact(void);
static int  VB_SMGT3TransTest_SecondPassContact(void);
static int  VB_SMGT3TransTest_PauseFinished(void);
static int  VB_SMGT3TransTest_FirstPassFailed(void);
static int  VB_SMGT3TransTest_SecondPassFailed(void);
static int  VB_SMGT3TransTest_Quit(void);
static int  TutPass_IsPreAdvanced1Done(void);
static int  TutPass_IsGoodResultDone(void);
static int  TutPass_IsBadResultDone(void);
static int  TutPass_IsVenueGone(void);
static void TutPass_EnterIntro(void);
static void VB_SMGT3Exit_Intro(void);
static void TutPass_HideVenue(void);
static void TutPass_LeaveVenue(void);
static void VB_SMGT3Entry_PreDemo1(void);
static void VB_SMGT3Exit_PreDemo1(void);
static void TutPass_EnterDemo(void);
static void VB_SMGT3Exit_Demo1Start(void);
static void TutPass_UpdateText(void);
static void VB_SMGT3Entry_Demo1Pass(void);
static void VB_SMGT3Exit_Demo(void);
static void VB_SMGT3Entry_Demo1PassContact(void);
static void VB_SMGT3Entry_Demo2Pass(void);
static void VB_SMGT3Entry_Demo2PassContact(void);
static void VB_SMGT3Entry_Demo3Pass(void);
static void VB_SMGT3Entry_Demo3PassContact(void);
static void VB_SMGT3Entry_DemoFinish(void);
static void VB_SMGT3Exit_DemoFinish(void);
static void VB_SMGT3Entry_InitialiseBall(void);
static void VB_SMGT3Exit_InitBall(void);
static void TutPass_EnterThrowUpBall(void);
static void VB_SMGT3Entry_Pass1(void);
static void VB_SMGT3_UpdatePass1(void);
static void VB_SMGT3Entry_Pass2Fail(void);
static void VB_SMGT3_ExitFail(void);
static void VB_SMGT3Entry_Pass1Success(void);
static void VB_SMGT3_ExitPass1Success(void);
static void VB_SMGT3_UpdateTimeRate(void);
static void VB_SMGT3_UpdatePass2(void);
static void VB_SMGT3Entry_Pass2Success(void);
static void VB_SMGT3Entry_PostPassWait(void);
static void TutPass_EnterPassed(void);
static void VB_SMGT3Exit_PassFinished(void);
static void TutPass_UpdateAdvanced1(void);
static void TutPass_Judge(void);
static void TutPass_LeaveResult(void);
static void VB_SMGT3Entry_Quit(void);
static void TutPass_EnterEnd(void);
static void TutPass_UpdateState(void);

u32 gVB_SMGT3_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutPassMode = {
    TutPass_Init,
    TutPass_Update,
    TutPass_Reset,
    TutPass_Restart,
    TutPass_GetPauseMenu,
    0
};

sVec2 g_tutPassTarget = { 4.0f, -3.0f };

sVec3 g_tutPassBallPosition = { -10.0f, 2.0f, 0.0f };

char g_tutPassName[40] = "NULL";

sFsmTransition g_tutPassTransitions[] = {
    /*  0 */ { VB_SMGT3TransTest_IntroDone, GSTATE_TUT_PASS_EASY_HIDE_VENUE },
    /*  1 */ { VB_SMGT3TransTest_DemoDone, GSTATE_TUT_PASS_EASY_PASS_1 },    // no state uses it
    /*  2 */ { VB_SMGT3TransTest_PassDone, GSTATE_TUT_PASS_EASY_POST_PASS_WAIT },    // no state uses it
    /*  3 */ { VB_SMGT3TransTest_PostPassFinished, GSTATE_TUT_PASS_EASY_PASS_FINISHED },
    /*  4 */ { VB_SMGT3TransTest_Restart, GSTATE_TUT_PASS_EASY_INIT_BALL },
    /*  5 */ { VB_SMGT3TransTest_PreDemoDone, GSTATE_TUT_PASS_EASY_DEMO_1_START },
    /*  6 */ { VB_SMGT3TransTest_InitBallDone, GSTATE_TUT_PASS_EASY_THROW_UP_BALL },
    /*  7 */ { VB_SMGT3TransTest_ReadyToPass, GSTATE_TUT_PASS_EASY_PASS_1 },
    /*  8 */ { VB_SMGT3TransTest_DemoAboutToPass, GSTATE_TUT_PASS_EASY_DEMO_1_PASS },
    /*  9 */ { VB_SMGT3TransTest_DemoPassContact, GSTATE_TUT_PASS_EASY_DEMO_1_PASS_CONTACT },
    /* 10 */ { VB_SMGT3TransTest_Demo2AboutToPass, GSTATE_TUT_PASS_EASY_DEMO_2_PASS },
    /* 11 */ { VB_SMGT3TransTest_Demo2PassContact, GSTATE_TUT_PASS_EASY_DEMO_2_PASS_CONTACT },
    /* 12 */ { VB_SMGT3TransTest_PassDone, GSTATE_TUT_PASS_EASY_DEMO_FINISH },
    /* 13 */ { VB_SMGT3TransTest_DemoAboutToPass, GSTATE_TUT_PASS_EASY_DEMO_3_PASS },
    /* 14 */ { VB_SMGT3TransTest_DemoPassContact, GSTATE_TUT_PASS_EASY_DEMO_3_PASS_CONTACT },
    /* 15 */ { VB_SMGT3TransTest_FirstPassContact, GSTATE_TUT_PASS_EASY_PASS_1_SUCCESS },
    /* 16 */ { VB_SMGT3TransTest_SecondPassContact, GSTATE_TUT_PASS_EASY_PASS_2_SUCCESS },
    /* 17 */ { VB_SMGT3TransTest_PauseFinished, GSTATE_TUT_PASS_EASY_PASS_2 },
    /* 18 */ { VB_SMGT3TransTest_PauseFinished, GSTATE_TUT_PASS_EASY_POST_PASS_WAIT },
    /* 19 */ { VB_SMGT3TransTest_FirstPassFailed, GSTATE_TUT_PASS_EASY_PASS_1_FAIL },
    /* 20 */ { VB_SMGT3TransTest_SecondPassFailed, GSTATE_TUT_PASS_EASY_PASS_2_FAIL },
    /* 21 */ { VB_SMGT3TransTest_PauseFinished, GSTATE_TUT_PASS_EASY_INIT_BALL },
    /* 22 */ { VB_SMGT3TransTest_Quit, GSTATE_TUT_PASS_QUIT },    // no state uses it
    /* 23 */ { VB_SMGT3TransTest_IntroDone, GSTATE_TUT_PASS_NORMAL_HIDE_VENUE },
    /* 24 */ { TutPass_IsPreAdvanced1Done, GSTATE_TUT_PASS_NORMAL_THROW_UP_BALL },
    /* 25 */ { VB_SMGT3TransTest_ReadyToPass, GSTATE_TUT_PASS_NORMAL_ADVANCED_1 },
    /* 26 */ { PlCond_IsBallDead, GSTATE_TUT_PASS_NORMAL_RESULT },
    /* 27 */ { TutPass_IsGoodResultDone, GSTATE_TUT_PASS_NORMAL_PASS_FINISHED },
    /* 28 */ { TutPass_IsBadResultDone, GSTATE_TUT_PASS_NORMAL_INIT_BALL },
    /* 29 */ { Tutorial_IsTimeToSave, GSTATE_TUT_PASS_SAVE },
    /* 30 */ { Tutorial_IsSaveDone, GSTATE_TUT_PASS_AFTER_SAVE },
    /* 31 */ { TutPass_IsVenueGone, GSTATE_TUT_PASS_EASY_PRE_DEMO_1 },
    /* 32 */ { TutPass_IsVenueGone, GSTATE_TUT_PASS_NORMAL_INIT_BALL },
    /* 33 */ { PlCond_Always, GSTATE_TUT_PASS_END },
    /* 34 */ { Tutorial_IsTimeToEnd, GSTATE_TUT_PASS_END }
};

u32 g_tutPassGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_tutPassStates[] = {
    // GSTATE_TUT_PASS_EASY_INTRO
    { NULL, NULL, NULL, TutPass_EnterIntro, VB_SMGT3Exit_Intro, NULL,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_HIDE_VENUE
    { NULL, NULL, NULL, TutPass_HideVenue, TutPass_LeaveVenue, NULL,
      { 31, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PRE_DEMO_1
    { NULL, NULL, NULL, VB_SMGT3Entry_PreDemo1, VB_SMGT3Exit_PreDemo1, NULL,
      { 5, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_1_START
    { NULL, NULL, NULL, TutPass_EnterDemo, VB_SMGT3Exit_Demo1Start, TutPass_UpdateText,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_1_PASS
    { NULL, NULL, NULL, VB_SMGT3Entry_Demo1Pass, VB_SMGT3Exit_Demo, TutPass_UpdateText,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_1_PASS_CONTACT
    { NULL, NULL, NULL, VB_SMGT3Entry_Demo1PassContact, VB_SMGT3Exit_Demo, TutPass_UpdateText,
      { 10, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_2_PASS
    { NULL, NULL, NULL, VB_SMGT3Entry_Demo2Pass, VB_SMGT3Exit_Demo, TutPass_UpdateText,
      { 11, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_2_PASS_CONTACT
    { NULL, NULL, NULL, VB_SMGT3Entry_Demo2PassContact, VB_SMGT3Exit_Demo, TutPass_UpdateText,
      { 13, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_3_PASS
    { NULL, NULL, NULL, VB_SMGT3Entry_Demo3Pass, VB_SMGT3Exit_Demo, TutPass_UpdateText,
      { 14, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_3_PASS_CONTACT
    { NULL, NULL, NULL, VB_SMGT3Entry_Demo3PassContact, VB_SMGT3Exit_Demo, TutPass_UpdateText,
      { 12, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_DEMO_FINISH
    { NULL, NULL, NULL, VB_SMGT3Entry_DemoFinish, VB_SMGT3Exit_DemoFinish, TutPass_UpdateText,
      { 4, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_INIT_BALL
    { NULL, NULL, NULL, VB_SMGT3Entry_InitialiseBall, VB_SMGT3Exit_InitBall, NULL,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_THROW_UP_BALL
    { NULL, NULL, NULL, TutPass_EnterThrowUpBall, NULL, NULL,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_1
    { NULL, NULL, NULL, VB_SMGT3Entry_Pass1, NULL, VB_SMGT3_UpdatePass1,
      { 15, 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_1_FAIL
    { NULL, NULL, NULL, VB_SMGT3Entry_Pass2Fail, VB_SMGT3_ExitFail, TutPass_UpdateText,
      { 21, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_1_SUCCESS
    { NULL, NULL, NULL, VB_SMGT3Entry_Pass1Success, VB_SMGT3_ExitPass1Success, VB_SMGT3_UpdateTimeRate,
      { 17, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_2
    { NULL, NULL, NULL, NULL, NULL, VB_SMGT3_UpdatePass2,
      { 16, 20, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_2_FAIL
    { NULL, NULL, NULL, VB_SMGT3Entry_Pass2Fail, VB_SMGT3_ExitFail, TutPass_UpdateText,
      { 21, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_2_SUCCESS
    { NULL, NULL, NULL, VB_SMGT3Entry_Pass2Success, NULL, VB_SMGT3_UpdateTimeRate,
      { 18, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_POST_PASS_WAIT
    { NULL, NULL, NULL, VB_SMGT3Entry_PostPassWait, NULL, NULL,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_EASY_PASS_FINISHED
    { NULL, NULL, NULL, TutPass_EnterPassed, VB_SMGT3Exit_PassFinished, NULL,
      { 29, 34, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_INTRO
    { NULL, NULL, NULL, TutPass_EnterIntro, VB_SMGT3Exit_Intro, NULL,
      { 23, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_HIDE_VENUE
    { NULL, NULL, NULL, TutPass_HideVenue, TutPass_LeaveVenue, NULL,
      { 32, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PRE_DEMO_1
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_1_START
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_1_PASS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_1_PASS_CONTACT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_2_PASS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_2_PASS_CONTACT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_3_PASS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_3_PASS_CONTACT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_DEMO_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_INIT_BALL
    { NULL, NULL, NULL, VB_SMGT3Entry_InitialiseBall, VB_SMGT3Exit_InitBall, NULL,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_THROW_UP_BALL
    { NULL, NULL, NULL, TutPass_EnterThrowUpBall, NULL, NULL,
      { 25, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_ADVANCED_1
    { NULL, NULL, NULL, NULL, NULL, TutPass_UpdateAdvanced1,
      { 26, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PASS_1_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PASS_1_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PASS_2
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PASS_2_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PASS_2_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_RESULT
    { NULL, NULL, NULL, TutPass_Judge, TutPass_LeaveResult, NULL,
      { 27, 28, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NORMAL_PASS_FINISHED
    { NULL, NULL, NULL, TutPass_EnterPassed, VB_SMGT3Exit_PassFinished, NULL,
      { 29, 34, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_INTRO
    { NULL, NULL, NULL, TutPass_EnterIntro, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PRE_DEMO_1
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_1_START
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_1_PASS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_1_PASS_CONTACT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_2_PASS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_2_PASS_CONTACT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_3_PASS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_3_PASS_CONTACT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_DEMO_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_INIT_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_THROW_UP_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_1
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_1_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_1_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_2
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_2_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_2_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_RESULT
    { NULL, NULL, NULL, TutPass_Judge, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_HARD_PASS_FINISHED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_QUIT
    { NULL, NULL, NULL, VB_SMGT3Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_SAVE
    { NULL, NULL, NULL, Tutorial_EnterSave, NULL, NULL,
      { 30, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_AFTER_SAVE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 33, FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_END
    { NULL, NULL, NULL, TutPass_EnterEnd, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_PASS_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutPassFsm = {
    g_tutPassStates - GSTATE_TUT_PASS_EASY_INTRO,
    g_tutPassTransitions,
    TutPass_UpdateState,
    g_tutPassGlobalTransitions,
    GSTATE_TUT_PASS_EASY_INTRO,
    GSTATE_TUT_PASS_NULL
};

sTutPass g_tutPass;

/* Sets up the tutorial: players 0 and 1 on the court, the machine of the players (g_plTutPassMode) and the
   ball, with touchesAsked at 4. The machine of the tutorial waits in GSTATE_TUT_PASS_NULL for
   TutPass_Restart(). */
static void TutPass_Init(void) {
    u32 i;

    memset(&g_tutPass, 0, sizeof(g_tutPass));
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutPassMode;
        g_plTutPassMode.init(&g_players[i]);
        TutPass_PlacePlayer(i);
    }
    TutPass_Reset();
    g_tutPass.touchesAsked = 4;
    VB_Ball_RegisterNonPlayerHit(&g_balls[0], TRUE);
    g_ballInPlay = 0;
    g_match.servingTeam = 0;
    VB_BallDisableAll();
    g_balls[g_ballInPlay].flags |= BALL_ENABLED;
    Ball_ClearArrows();
    g_balls[g_ballInPlay].arrowId = 0;
    Marks_EnableArrow(0);
    Marks_DisableArrow(1);
    g_tutPass.launchTime = -1;
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Wipe_Reset();
}

static void TutPass_SetState(u32 state) {
    Fsm_SetState(state, g_tutPass.fsm, &g_tutPass.state, FALSE);
}

static void TutPass_Reset(void) {
    g_tutPass.fsm = &g_tutPassFsm;
    g_tutPass.state = GSTATE_TUT_PASS_NULL;
    TutPass_SetState(GSTATE_TUT_PASS_NULL);
}

/* Starts the level that was chosen (g_tutorialLevel, in subgame.c): the basic tutorial, the advanced one, or
   else the third. */
static void TutPass_Restart(void) {
    if (Tutorial_IsBasic()) {
        TutPass_SetState(GSTATE_TUT_PASS_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        TutPass_SetState(GSTATE_TUT_PASS_NORMAL_INTRO);
    } else {
        TutPass_SetState(GSTATE_TUT_PASS_HARD_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutPass_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutPass.fsm;
        state = &g_tutPass.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

static void TutPass_UpdateState(void) {
}

/* The menu of the pause: PAUSE_MENU_TRAINING in the lessons (from GSTATE_TUT_PASS_EASY_INIT_BALL to
   ..._EASY_POST_PASS_WAIT, and from ..._NORMAL_INIT_BALL to ..._NORMAL_RESULT in the advanced tutorial),
   where START opens it, and PAUSE_MENU_TRAINING_OVER, which opens by itself, in GSTATE_TUT_PASS_END.
   PAUSE_MENU_NONE otherwise. */
static int TutPass_GetPauseMenu(void) {
    switch (g_tutPass.state) {
        case GSTATE_TUT_PASS_EASY_INIT_BALL:
        case GSTATE_TUT_PASS_EASY_THROW_UP_BALL:
        case GSTATE_TUT_PASS_EASY_PASS_1:
        case GSTATE_TUT_PASS_EASY_PASS_1_FAIL:
        case GSTATE_TUT_PASS_EASY_PASS_1_SUCCESS:
        case GSTATE_TUT_PASS_EASY_PASS_2:
        case GSTATE_TUT_PASS_EASY_PASS_2_FAIL:
        case GSTATE_TUT_PASS_EASY_PASS_2_SUCCESS:
        case GSTATE_TUT_PASS_EASY_POST_PASS_WAIT:
        case GSTATE_TUT_PASS_NORMAL_INIT_BALL:
        case GSTATE_TUT_PASS_NORMAL_THROW_UP_BALL:
        case GSTATE_TUT_PASS_NORMAL_ADVANCED_1:
        case GSTATE_TUT_PASS_NORMAL_PASS_1_FAIL:
        case GSTATE_TUT_PASS_NORMAL_PASS_1_SUCCESS:
        case GSTATE_TUT_PASS_NORMAL_PASS_2:
        case GSTATE_TUT_PASS_NORMAL_PASS_2_FAIL:
        case GSTATE_TUT_PASS_NORMAL_PASS_2_SUCCESS:
        case GSTATE_TUT_PASS_NORMAL_RESULT:
            return PAUSE_MENU_TRAINING;
        case GSTATE_TUT_PASS_END:
            return PAUSE_MENU_TRAINING_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_TUT_PASS_NONE, which clears his action, his input and his script,
   without moving him. Nothing calls it. */
void TutPass_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_PASS_NONE);
}

/* Puts a player where the game starts. */
static void TutPass_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetStartPosition(player, &position);
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_IDLE_SMOOTHSANDRIGHT, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_PASS_NONE);
}

/* Puts the ball at `position` without speed. */
static void TutPass_DropBall(sBall *ball, sVec3 *position) {
    Ball_ResetFlags(ball);
    ball->thisFramesCollisions = 0;
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    VB_Ball_RegisterNonPlayerHit(&g_balls[g_players[0].ball], FALSE);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, position);
}

/* Enter handler of the introduction of the three levels (GSTATE_TUT_PASS_EASY_INTRO and its like): starts the
   flyby and MUSIC_LOADING, and shows the text for the basic or the advanced tutorial. The players and the
   ball are not drawn (gDrawChars). The advanced tutorial sets touchesAsked to 10. */
static void TutPass_EnterIntro(void) {
    Wipe_Reset();
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    VB_Hud_Clear(FALSE);
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    Controls_ClearAll();
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_FLYBY);
    g_tutPass.failed = FALSE;
    gDrawChars = FALSE;
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Hud_SetVenueText(TEXT_PASSING);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_CONTINUE);
    if (Tutorial_IsBasic()) {
        Hud_ShowDemoText(TEXT_TUT_PASS_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        g_tutPass.touchesAsked = 10;
        Hud_ShowDemoText(TEXT_TUT_PASS_NORMAL_INTRO);
    } else {
        Hud_ShowDemoText(TEXT_TUT_PASS_HARD_INTRO);
    }
}

static void TutPass_HideVenue(void) {
    Hud_Hide(HUD_VENUE);
}

/* Prepares the first demonstration of the pass tutorial. (prototype name) */
static void VB_SMGT3Entry_PreDemo1(void) {
    Hud_Show(HUD_DEMO);
    gDrawChars = TRUE;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutPass_PlacePlayer(0);
    TutPass_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_tutPass.startTime = g_game.time;
    g_tutPass.hitCount = 0;
    Team_ResetTouches(0);
    TutPass_DropBall(&g_balls[g_players[0].ball], &g_tutPassBallPosition);
}

/* Enter handler of GSTATE_TUT_PASS_EASY_DEMO_1_START: puts both players in place, throws the ball to player
   0, asks for the recorded demonstration (REPLAY_SHOW_TUTORIAL) and sets both random seeds to 0, with the
   time stopped until CROSS closes the first text. */
static void TutPass_EnterDemo(void) {
    gDrawChars = TRUE;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutPass_PlacePlayer(0);
    TutPass_PlacePlayer(1);
    Player_SetComputer(&g_players[1]);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_tutPass.startTime = g_game.time;
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_PASS_FIRST_MINE);
    g_game.playerMode->reset(&g_players[1], PSTATE_TUT_PASS_FIRST_PARTNERS);
    g_tutPass.startPauseTime = g_game.systemTime;
    g_replays.flags |= REPLAY_SHOW_TUTORIAL;
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
    g_game.timeScale = 0.0f;
    Team_ResetTouches(0);
    VB_Ball_FireToGround(&g_balls[g_players[0].ball], &g_balls[g_players[0].ball].prevVel,
                         g_tutPassTarget.x, g_tutPassTarget.y, 6.0f, 0.0f, 0.0f, 1.0f);
    VB_Ball_RegisterNonPlayerHit(&g_balls[g_players[0].ball], FALSE);
    Ball_SetMotion(&g_balls[g_players[0].ball], g_game.time, &g_balls[g_players[0].ball].prevVel,
                   &g_balls[g_players[0].ball].position);
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_DEMO_1_START);
    Hud_Show(HUD_CONTINUE);
}

/* Freezes the demonstration and explains the first pass. (prototype name) */
static void VB_SMGT3Entry_Demo1Pass(void) {
    TutPass_Freeze();
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_DEMO_1_PASS);
    Hud_Show(HUD_CONTINUE);
}

/* Does nothing. (prototype name) */
static void VB_SMGT3Entry_Demo1PassContact(void) {
}

/* The first pass succeeded: freezes the tutorial and says so. (prototype name) */
static void VB_SMGT3Entry_Pass1Success(void) {
    TutPass_Freeze();
    Hud_HideTutorial();
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_PASS_1_SUCCESS);
    Hud_Show(HUD_CONTINUE);
}

/* The first pass failed: freezes the tutorial and says so. No state uses it: GSTATE_TUT_PASS_EASY_PASS_1_FAIL
   has VB_SMGT3Entry_Pass2Fail(). (prototype name) */
void VB_SMGT3Entry_Pass1Fail(void) {
    TutPass_Freeze();
    Hud_HideTutorial();
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_PASS_1_FAIL);
    Hud_Show(HUD_CONTINUE);
}

/* Does nothing. (prototype name) */
static void VB_SMGT3Entry_Demo2Pass(void) {
}

/* Does nothing. (prototype name) */
static void VB_SMGT3Entry_Demo2PassContact(void) {
}

/* Does nothing. (prototype name) */
static void VB_SMGT3Entry_Pass2Success(void) {
}

/* The first or the second pass failed: freezes the tutorial and says so. (prototype name) */
static void VB_SMGT3Entry_Pass2Fail(void) {
    TutPass_Freeze();
    Hud_HideTutorialButtons();
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_PASS_2_FAIL);
    Hud_Show(HUD_CONTINUE);
}

/* Freezes the demonstration and explains the third pass. (prototype name) */
static void VB_SMGT3Entry_Demo3Pass(void) {
    TutPass_Freeze();
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_DEMO_3_PASS);
    Hud_Show(HUD_CONTINUE);
}

/* Freezes the demonstration at the contact of the third pass. (prototype name) */
static void VB_SMGT3Entry_Demo3PassContact(void) {
    TutPass_Freeze();
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_DEMO_3_CONTACT);
    Hud_Show(HUD_CONTINUE);
}

/* Freezes the tutorial at the end of the demonstration. (prototype name) */
static void VB_SMGT3Entry_DemoFinish(void) {
    TutPass_Freeze();
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_PASS_EASY_YOUR_TURN);
    Hud_Show(HUD_CONTINUE);
    Hud_Hide(HUD_DEMO);
}

/* Places the players and the ball for the pass tutorial, and explains it. (prototype name) */
static void VB_SMGT3Entry_InitialiseBall(void) {
    gDrawChars = TRUE;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    TutPass_PlacePlayer(0);
    TutPass_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_game.timeScale = 1.0f;
    g_tutPass.startTime = g_game.time;
    Team_ResetTouches(0);
    TutPass_DropBall(&g_balls[g_players[0].ball], &g_tutPassBallPosition);
    if (Tutorial_IsBasic()) {
        Hud_ShowText(TEXT_TUT_PASS_EASY_PASS_1);
    } else {
        Hud_ShowText(TEXT_TUT_PASS_NORMAL_PASS_1);
    }
    Hud_Show(HUD_CONTINUE);
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Enter handler of GSTATE_TUT_PASS_EASY_THROW_UP_BALL and ..._NORMAL_THROW_UP_BALL: puts both players in
   place and throws the ball to player 0, with the time at normal speed. Shows the CROSS button, and notes the
   time in launchTime. */
static void TutPass_EnterThrowUpBall(void) {
    sBall *ball = &g_balls[g_players[0].ball];

    gDrawChars = TRUE;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutPass_PlacePlayer(0);
    TutPass_PlacePlayer(1);
    Player_SetComputer(&g_players[1]);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_tutPass.startTime = g_game.time;
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_PASS_FIRST_MINE);
    g_game.playerMode->reset(&g_players[1], PSTATE_TUT_PASS_FIRST_PARTNERS);
    g_tutPass.startPauseTime = g_game.systemTime;
    g_tutPass.hitCount = 0;
    g_game.timeScale = 1.0f;
    Team_ResetTouches(0);
    VB_Ball_FireToGround(ball, &ball->prevVel, g_tutPassTarget.x, g_tutPassTarget.y, 6.0f, 0.0f, 0.0f, 1.0f);
    VB_Ball_RegisterNonPlayerHit(ball, FALSE);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, &ball->position);
    Marks_Show(MARKS_ARROWS);
    Hud_Show(HUD_TUT_CROSS);
    g_tutPass.launchTime = g_game.time;
}

/* Shows the CROSS button. (prototype name) */
static void VB_SMGT3Entry_Pass1(void) {
    Hud_Show(HUD_TUT_CROSS);
}

/* Notes when the pass ended. (prototype name) */
static void VB_SMGT3Entry_PostPassWait(void) {
    g_tutPass.judgeTime = g_game.time;
}

/* Judges the rally of the advanced tutorial and shows the result: good if sTeam.touches, which counts the
   next touch too, has come to touchesAsked. TEAM_WAITS, which one of the first three touches sets if it sends
   the ball over the net, is enough by itself. */
static void TutPass_Judge(void) {
    g_tutPass.judgeTime = g_game.time;
    if (g_teams[0].touches >= g_tutPass.touchesAsked) {
        g_tutPass.failed = FALSE;
        Hud_Show(HUD_TUT_OK);
    } else {
        g_tutPass.failed = TRUE;
        Hud_Show(HUD_TUT_FAILED);
    }
}

/* Enter handler of the end (GSTATE_TUT_PASS_EASY_PASS_FINISHED and ..._NORMAL_PASS_FINISHED): the tutorial is
   passed. Notes that in the profile, and shows what was unlocked, or the congratulations when there is
   nothing new. The time goes back to normal speed. */
static void TutPass_EnterPassed(void) {
    Hud_HideTutorialButtons();
    g_game.timeScale = 1.0f;
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_PASS);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
}

static void TutPass_Freeze(void) {
    g_tutPass.startPauseTime = g_game.systemTime;
    g_game.timeScale = 0.0f;
    Fx_Set(FX_BLURBACK);
}

/* Leaves the tutorial. No transition that a state tests leads here. (prototype name) */
static void VB_SMGT3Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

static void TutPass_EnterEnd(void) {
    gUnlockQueueLength = 0;
}

/* Leaves the introduction: normal effects and the level's music. (prototype name) */
static void VB_SMGT3Exit_Intro(void) {
    Fx_Set(FX_NORMAL);
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
}

static void TutPass_LeaveVenue(void) {
    VB_Game_EnableReplays();
    Hud_HideTutorial();
}

/* Hides the texts, though this state shows none; CROSS does not count until it is let go. (prototype name) */
static void VB_SMGT3Exit_PreDemo1(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Sets the time back to normal speed. (prototype name) */
static void VB_SMGT3Exit_Demo1Start(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
}

/* Hides the text of a step of the demonstration, though three of the six steps that end here show none, and
   clears the pad of player 0. (prototype name) */
static void VB_SMGT3Exit_Demo(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_ClearPlayer(0);
    Hud_HideTutorial();
}

/* Leaves the demonstration and stops its replay. (prototype name) */
static void VB_SMGT3Exit_DemoFinish(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Replay_Stop();
}

/* Hides the text. CROSS is ignored until it is let go. (prototype name) */
static void VB_SMGT3Exit_InitBall(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

static void TutPass_LeaveResult(void) {
    Hud_HideTutorial();
}

/* Hides the text and the unlocked item. CROSS is ignored until it is let go. (prototype name) */
static void VB_SMGT3Exit_PassFinished(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Hud_Hide(HUD_UNLOCKED);
}

/* Hides the text and shows the CROSS button. (prototype name) */
static void VB_SMGT3_ExitPass1Success(void) {
    Hud_HideTutorial();
    Hud_Show(HUD_TUT_CROSS);
}

/* Hides the text. CROSS is ignored until it is let go. (prototype name) */
static void VB_SMGT3_ExitFail(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* On CROSS, hides the text and lets the time run. No state uses it. (prototype name) */
void VB_SMGT3Update_Demo1Start(void) {
    TutPass_UpdateText();
}

/* On CROSS, puts the time back to normal speed and hides the text. */
static void TutPass_UpdateText(void) {
    sGame *game = &g_game;

    if (Controls_AnyPressed(BUTTON_CROSS)) {
        if (game->timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            game->timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
}

/* CROSS sets the time back to normal speed. (prototype name) */
static void VB_SMGT3_UpdateTimeRate(void) {
    sGame *game = &g_game;

    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        game->timeScale = 1.0f;
        Hud_HideTutorial();
    }
}

/* Shows the arrow of the ball after the throw, and hides the buttons once player 0 goes for it. (prototype
   name) */
static void VB_SMGT3_UpdatePass1(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutPass.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
    if (g_players[0].state == PSTATE_TUT_PASS_FIRST_GO) {
        Hud_HideTutorialButtons();
    }
}

/* The rally of the advanced tutorial (GSTATE_TUT_PASS_NORMAL_ADVANCED_1): shows the arrow of the ball when
   more than 500 ms are gone since the throw. Between 400 and 500 ms it also sets BALL_PLAYABLE_0, which
   changes nothing: PlTutPass_ResetPlayer() set it before the throw. (invented name) */
static void TutPass_UpdateAdvanced1(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutPass.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
}

/* Hides the buttons once player 0 goes for the ball. (prototype name) */
static void VB_SMGT3_UpdatePass2(void) {
    if (g_players[0].state == PSTATE_TUT_PASS_FIRST_GO) {
        Hud_HideTutorialButtons();
    }
}

/* Has CROSS been pressed on the introduction? (prototype name) */
static int VB_SMGT3TransTest_IntroDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed after the demonstration? No state tests it. (prototype name) */
static int VB_SMGT3TransTest_DemoDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has the demonstration waited long enough? (prototype name) */
static int VB_SMGT3TransTest_PreDemoDone(void) {
    u32 elapsed = g_game.time - g_tutPass.startTime;

    if (elapsed > 1500) {
        return TRUE;
    }
    return FALSE;
}

/* Is the ball dead? Makes player 0 the current one (g_player), as PlCond_IsBallDead() goes by him. (prototype
   name) */
static int VB_SMGT3TransTest_PassDone(void) {
    g_player = &g_players[0];
    return PlCond_IsBallDead();
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT3TransTest_PostPassFinished(void) {
    u32 elapsed = g_game.time - g_tutPass.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed to try again? (prototype name) */
static int VB_SMGT3TransTest_Restart(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed? Plays the sound of the menu if so. Nothing uses it. (invented name) */
int TutPass_IsCrossPressed(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been let go, after a fresh press, before the ball comes? (prototype name) */
static int VB_SMGT3TransTest_InitBallDone(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
    return FALSE;
}

/* Has CROSS been let go, after a fresh press, before the ball comes (GSTATE_TUT_PASS_NORMAL_INIT_BALL)? Plays
   the sound of the menu if so. (invented name) */
static int TutPass_IsPreAdvanced1Done(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
    return FALSE;
}

/* Always true. (prototype name) */
static int VB_SMGT3TransTest_ReadyToPass(void) {
    return TRUE;
}

/* Does the demonstrator go for the ball? (prototype name) */
static int VB_SMGT3TransTest_DemoAboutToPass(void) {
    return g_players[0].state == PSTATE_TUT_PASS_FIRST_GO;
}

/* Has the demonstrator touched the ball? (prototype name) */
static int VB_SMGT3TransTest_DemoPassContact(void) {
    return g_players[0].state == PSTATE_TUT_PASS_FIRST_AFTER;
}

/* Does the partner go for the ball? (prototype name) */
static int VB_SMGT3TransTest_Demo2AboutToPass(void) {
    return g_players[1].state == PSTATE_TUT_PASS_SECOND_GO;
}

/* Has the partner touched the ball? (prototype name) */
static int VB_SMGT3TransTest_Demo2PassContact(void) {
    return g_players[1].state == PSTATE_TUT_PASS_SECOND_AFTER;
}

/* Has player 0 touched the ball? (prototype name) */
static int VB_SMGT3TransTest_FirstPassContact(void) {
    return g_players[0].state == PSTATE_TUT_PASS_FIRST_AFTER;
}

/* Has player 0 touched the ball, with sTeam.touches at 3 or more? It counts the next touch too, and
   TEAM_WAITS is enough. (prototype name) */
static int VB_SMGT3TransTest_SecondPassContact(void) {
    if (g_teams[0].touches >= 3) {
        if (g_players[0].state == PSTATE_TUT_PASS_FIRST_AFTER) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Is the time running again? (prototype name) */
static int VB_SMGT3TransTest_PauseFinished(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Has a good result of the advanced tutorial been shown long enough? (invented name) */
static int TutPass_IsGoodResultDone(void) {
    if (!g_tutPass.failed) {
        return VB_SMGT3TransTest_PostPassFinished();
    }
    return FALSE;
}

/* Has a bad result of the advanced tutorial been shown long enough? (invented name) */
static int TutPass_IsBadResultDone(void) {
    if (g_tutPass.failed) {
        return VB_SMGT3TransTest_PostPassFinished();
    }
    return FALSE;
}

/* Is the ball dead? Makes player 0 the current one (g_player), as PlCond_IsBallDead() goes by him. (prototype
   name) */
static int VB_SMGT3TransTest_FirstPassFailed(void) {
    g_player = &g_players[0];
    return PlCond_IsBallDead();
}

/* Is the ball dead? Makes player 0 the current one (g_player), as PlCond_IsBallDead() goes by him. (prototype
   name) */
static int VB_SMGT3TransTest_SecondPassFailed(void) {
    g_player = &g_players[0];
    return PlCond_IsBallDead();
}

static int TutPass_IsVenueGone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Has START been pressed? No state tests it. (prototype name) */
static int VB_SMGT3TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
