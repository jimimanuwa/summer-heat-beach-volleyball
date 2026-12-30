// tutset.c -- flow of the tutorial on setting
//
// Names are invented unless noted. In those of the states, EASY is the basic tutorial, NORMAL the advanced
// one, and HARD a third level that is never started.

#include "cameras.h"
#include "common.h"
#include "fnt.h"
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
#define NUM_ZONES           10
#define RESULT_TIME         2500            // how long a result is shown, in milliseconds

static void TutSet_Init(void);
static void TutSet_Update(void);
static void TutSet_Reset(void);
static void TutSet_Restart(void);
static int  TutSet_GetPauseMenu(void);
static void TutSet_PlacePlayer(u8 index);
static int  VB_SMGT4TransTest_IntroDone(void);
static int  VB_SMGT4TransTest_DemoDone(void);
static int  VB_SMGT4TransTest_SetDone(void);
static int  VB_SMGT4TransTest_PostSetFinished(void);
static int  VB_SMGT4TransTest_Restart(void);
static int  VB_SMGT4TransTest_InitBallDone(void);
static int  VB_SMGT4TransTest_ReadyToSet(void);
static int  VB_SMGT4TransTest_FirstSetContact(void);
static int  VB_SMGT4TransTest_SetFailed(void);
static int  VB_SMGT4TransTest_RetrySet1(void);
static int  VB_SMGT4TransTest_ReadyForSet2(void);
static int  VB_SMGT4TransTest_SecondSetContact(void);
static int  VB_SMGT4TransTest_RetrySet2(void);
static int  VB_SMGT4TransTest_Set2FinishedDone(void);
static int  VB_SMGT4TransTest_Quit(void);
static int  TutSet_HasAdvanced2Succeeded(void);
static int  TutSet_IsAdvanced2SuccessDone(void);
static int  TutSet_IsVenueGone(void);
static int  TutSet_IsDemoAfterText1Done(void);
static int  TutSet_IsDemoBallTouched(void);
static int  TutSet_IsDemoAfterText2Done(void);
static int  TutSet_IsDemoFinishDone(void);
static int  TutSet_IsDemoText2Done(void);
static int  TutSet_IsDemoText3Done(void);
static int  TutSet_IsDemoBallAtRest(void);
static int  TutSet_IsDemoText4Done(void);
static void TutSet_EnterIntro(void);
static void VB_SMGT4Exit_Intro(void);
static void TutSet_HideVenue(void);
static void TutSet_LeaveVenue(void);
static void TutSet_EnterDemo(void);
static void VB_SMGT4Exit_Demo(void);
static void TutSet_EnterDemoAfterText1(void);
static void TutSet_LeaveDemoAfterText1(void);
static void TutSet_EnterDemoThrow(void);
static void TutSet_EnterDemoText2(void);
static void TutSet_LeaveDemoText2(void);
static void TutSet_UpdateDemoAfterText2(void);
static void TutSet_EnterDemoText3(void);
static void TutSet_EnterDemoText4(void);
static void TutSet_EnterDemoFinish(void);
static void TutSet_LeaveDemoFinish(void);
static void VB_SMGT4Entry_Set1InitBall(void);
static void VB_SMGT4Exit_InitBall(void);
static void VB_SMGT4Entry_Set1ThrowUpBall(void);
static void VB_SMGT4Exit_Set1(void);
static void VB_SMGT4_UpdateSet1(void);
static void VB_SMGT4Entry_Set1Fail(void);
static void VB_SMGT4Exit_Set1Fail(void);
static void VB_SMGT4Entry_Set1Success(void);
static void VB_SMGT4Exit_Set1Success(void);
static void VB_SMGT4Entry_Set1Complete(void);
static void VB_SMGT4Exit_Set1Complete(void);
static void VB_SMGT4_UpdateSet1Complete(void);
static void VB_SMGT4Entry_Set2InitBall(void);
static void VB_SMGT4Entry_Set2ThrowUpBall(void);
static void VB_SMGT4Exit_Set2(void);
static void VB_SMGT4_UpdateSet2(void);
static void VB_SMGT4Entry_Set2Fail(void);
static void VB_SMGT4Exit_Set2Fail(void);
static void VB_SMGT4Entry_Set2Success(void);
static void TutSet_EnterPassed(void);
static void VB_SMGT4Exit_Set2Complete(void);
static void VB_SMGT4_UpdateSet2Complete(void);
static void VB_SMGT4Entry_PostSetWait(void);
static void TutSet_EnterSetFinished(void);
static void VB_SMGT4Exit_SetFinished(void);
static void TutSet_ClearControls(void);
static void TutSet_EnterPreAdvanced1(void);
static void TutSet_EnterPreAdvanced2(void);
static void TutSet_EnterAdvanced2ThrowUpBall(void);
static void TutSet_UpdateAdvanced2(void);
static void VB_SMGT4Entry_Quit(void);
static void TutSet_EnterEnd(void);
static void TutSet_UpdateState(void);

u32 gVB_SMGT4_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutSetMode = {
    TutSet_Init,
    TutSet_Update,
    TutSet_Reset,
    TutSet_Restart,
    TutSet_GetPauseMenu,
    0
};

sVec3 g_tutSetBallPosition = { -10.0f, 2.0f, 0.0f };

char g_tutSetName[40] = "NULL";

static sVec3 s_tutSetZones[NUM_ZONES] = {
    { 2.5f, 0.2f, -3.0f },
    { 2.5f, 0.2f, 0.0f },
    { 2.5f, 0.2f, 3.0f },
    { 2.5f, 0.2f, 0.0f },
    { 2.5f, 0.2f, -3.0f },
    { 2.5f, 0.2f, 0.0f },
    { 2.5f, 0.2f, 3.0f },
    { 2.5f, 0.2f, 0.0f },
    { 2.5f, 0.2f, -3.0f },
    { 2.5f, 0.2f, 0.0f }
};

sVec2 g_tutSetTarget1 = { 4.0f, -3.0f };
static sVec2 s_tutSetTarget2 = { 4.0f, 3.0f };

sFsmTransition g_tutSetTransitions[] = {
    /*  0 */ { VB_SMGT4TransTest_IntroDone, GSTATE_TUT_SET_EASY_HIDE_VENUE },
    /*  1 */ { VB_SMGT4TransTest_DemoDone, GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_1 },
    /*  2 */ { VB_SMGT4TransTest_SetDone, GSTATE_TUT_SET_EASY_POST_SET_WAIT },
    /*  3 */ { VB_SMGT4TransTest_PostSetFinished, GSTATE_TUT_SET_EASY_SET_FINISHED },
    /*  4 */ { VB_SMGT4TransTest_Restart, GSTATE_TUT_SET_EASY_DEMO_START },    // no state uses it
    /*  5 */ { VB_SMGT4TransTest_InitBallDone, GSTATE_TUT_SET_EASY_SET_1_THROW_UP_BALL },
    /*  6 */ { VB_SMGT4TransTest_ReadyToSet, GSTATE_TUT_SET_EASY_SET_1 },
    /*  7 */ { VB_SMGT4TransTest_FirstSetContact, GSTATE_TUT_SET_EASY_SET_1_SUCCESS },
    /*  8 */ { VB_SMGT4TransTest_SetFailed, GSTATE_TUT_SET_EASY_SET_1_FAIL },
    /*  9 */ { VB_SMGT4TransTest_RetrySet1, GSTATE_TUT_SET_EASY_SET_1_INIT_BALL },
    /* 10 */ { VB_SMGT4TransTest_ReadyForSet2, GSTATE_TUT_SET_EASY_SET_2_INIT_BALL },
    /* 11 */ { VB_SMGT4TransTest_InitBallDone, GSTATE_TUT_SET_EASY_SET_2_THROW_UP_BALL },
    /* 12 */ { VB_SMGT4TransTest_ReadyToSet, GSTATE_TUT_SET_EASY_SET_2 },
    /* 13 */ { VB_SMGT4TransTest_SecondSetContact, GSTATE_TUT_SET_EASY_SET_2_SUCCESS },
    /* 14 */ { VB_SMGT4TransTest_SetFailed, GSTATE_TUT_SET_EASY_SET_2_FAIL },
    /* 15 */ { VB_SMGT4TransTest_RetrySet2, GSTATE_TUT_SET_EASY_SET_2_INIT_BALL },
    /* 16 */ { VB_SMGT4TransTest_Set2FinishedDone, GSTATE_TUT_SET_EASY_SET_FINISHED },
    /* 17 */ { VB_SMGT4TransTest_Restart, GSTATE_TUT_SET_EASY_SET_1_INIT_BALL },    // no state uses it
    /* 18 */ { PlCond_IsBallDead, GSTATE_TUT_SET_EASY_SET_1_COMPLETE },
    /* 19 */ { PlCond_IsBallDead, GSTATE_TUT_SET_EASY_SET_2_COMPLETE },
    /* 20 */ { VB_SMGT4TransTest_Quit, GSTATE_TUT_SET_QUIT },    // no state uses it
    /* 21 */ { Tutorial_IsTimeToSave, GSTATE_TUT_SET_SAVE },
    /* 22 */ { Tutorial_IsSaveDone, GSTATE_TUT_SET_AFTER_SAVE },
    /* 23 */ { VB_SMGT4TransTest_IntroDone, GSTATE_TUT_SET_NORMAL_SET_1_INIT_BALL },
    /* 24 */ { VB_SMGT4TransTest_InitBallDone, GSTATE_TUT_SET_NORMAL_SET_1_THROW_UP_BALL },
    /* 25 */ { VB_SMGT4TransTest_ReadyToSet, GSTATE_TUT_SET_NORMAL_SET_1 },
    /* 26 */ { VB_SMGT4TransTest_FirstSetContact, GSTATE_TUT_SET_NORMAL_SET_1_SUCCESS },
    /* 27 */ { VB_SMGT4TransTest_SetFailed, GSTATE_TUT_SET_NORMAL_SET_1_FAIL },
    /* 28 */ { VB_SMGT4TransTest_RetrySet1, GSTATE_TUT_SET_NORMAL_SET_1_INIT_BALL },
    /* 29 */ { PlCond_IsBallDead, GSTATE_TUT_SET_NORMAL_SET_1_COMPLETE },
    /* 30 */ { VB_SMGT4TransTest_ReadyForSet2, GSTATE_TUT_SET_NORMAL_SET_2_INIT_BALL },
    /* 31 */ { VB_SMGT4TransTest_InitBallDone, GSTATE_TUT_SET_NORMAL_SET_2_THROW_UP_BALL },
    /* 32 */ { VB_SMGT4TransTest_ReadyToSet, GSTATE_TUT_SET_NORMAL_SET_2 },
    /* 33 */ { TutSet_HasAdvanced2Succeeded, GSTATE_TUT_SET_NORMAL_SET_2_SUCCESS },
    /* 34 */ { VB_SMGT4TransTest_SetFailed, GSTATE_TUT_SET_NORMAL_SET_2_FAIL },
    /* 35 */ { VB_SMGT4TransTest_RetrySet2, GSTATE_TUT_SET_NORMAL_SET_2_INIT_BALL },
    /* 36 */ { VB_SMGT4TransTest_Set2FinishedDone, GSTATE_TUT_SET_NORMAL_SET_FINISHED },
    /* 37 */ { TutSet_IsAdvanced2SuccessDone, GSTATE_TUT_SET_NORMAL_SET_2_COMPLETE },
    /* 38 */ { TutSet_IsVenueGone, GSTATE_TUT_SET_EASY_DEMO_START },
    /* 39 */ { TutSet_IsVenueGone, GSTATE_TUT_SET_NORMAL_SET_1_INIT_BALL },
    /* 40 */ { PlCond_Always, GSTATE_TUT_SET_END },
    /* 41 */ { Tutorial_IsTimeToEnd, GSTATE_TUT_SET_END },
    /* 42 */ { TutSet_IsDemoAfterText1Done, GSTATE_TUT_SET_EASY_DEMO_THROW },
    /* 43 */ { TutSet_IsDemoBallTouched, GSTATE_TUT_SET_EASY_DEMO_TEXT_2 },
    /* 44 */ { TutSet_IsDemoAfterText2Done, GSTATE_TUT_SET_EASY_DEMO_TEXT_3 },
    /* 45 */ { TutSet_IsDemoFinishDone, GSTATE_TUT_SET_EASY_SET_1_INIT_BALL },
    /* 46 */ { TutSet_IsDemoText2Done, GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_2 },
    /* 47 */ { TutSet_IsDemoText3Done, GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_3 },
    /* 48 */ { TutSet_IsDemoBallAtRest, GSTATE_TUT_SET_EASY_DEMO_TEXT_4 },
    /* 49 */ { TutSet_IsDemoText4Done, GSTATE_TUT_SET_EASY_DEMO_FINISH }
};

u32 g_tutSetGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_tutSetStates[] = {
    // GSTATE_TUT_SET_EASY_INTRO
    { NULL, NULL, NULL, TutSet_EnterIntro, VB_SMGT4Exit_Intro, NULL,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_HIDE_VENUE
    { NULL, NULL, NULL, TutSet_HideVenue, TutSet_LeaveVenue, NULL,
      { 38, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_START
    { NULL, NULL, NULL, TutSet_EnterDemo, VB_SMGT4Exit_Demo, NULL,
      { 1, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_1
    { NULL, NULL, NULL, TutSet_EnterDemoAfterText1, TutSet_LeaveDemoAfterText1, NULL,
      { 42, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_THROW
    { NULL, NULL, NULL, TutSet_EnterDemoThrow, NULL, NULL,
      { 43, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_TEXT_2
    { NULL, NULL, NULL, TutSet_EnterDemoText2, TutSet_LeaveDemoText2, NULL,
      { 46, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_2
    { NULL, NULL, NULL, NULL, NULL, TutSet_UpdateDemoAfterText2,
      { 44, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_TEXT_3
    { NULL, NULL, NULL, TutSet_EnterDemoText3, VB_SMGT4Exit_Demo, NULL,
      { 47, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_3
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 48, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_TEXT_4
    { NULL, NULL, NULL, TutSet_EnterDemoText4, VB_SMGT4Exit_Demo, NULL,
      { 49, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_DEMO_FINISH
    { NULL, NULL, NULL, TutSet_EnterDemoFinish, TutSet_LeaveDemoFinish, NULL,
      { 45, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_1_INIT_BALL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1InitBall, VB_SMGT4Exit_InitBall, NULL,
      { 5, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_1_THROW_UP_BALL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1ThrowUpBall, NULL, NULL,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_1
    { NULL, NULL, NULL, NULL, VB_SMGT4Exit_Set1, VB_SMGT4_UpdateSet1,
      { 7, 8, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_1_FAIL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1Fail, VB_SMGT4Exit_Set1Fail, NULL,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_1_SUCCESS
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1Success, VB_SMGT4Exit_Set1Success, NULL,
      { 18, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_1_COMPLETE
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1Complete, VB_SMGT4Exit_Set1Complete, VB_SMGT4_UpdateSet1Complete,
      { 10, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_2_INIT_BALL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set2InitBall, VB_SMGT4Exit_InitBall, NULL,
      { 11, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_2_THROW_UP_BALL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set2ThrowUpBall, NULL, NULL,
      { 12, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_2
    { NULL, NULL, NULL, NULL, VB_SMGT4Exit_Set2, VB_SMGT4_UpdateSet2,
      { 13, 14, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_2_FAIL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set2Fail, VB_SMGT4Exit_Set2Fail, NULL,
      { 15, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_2_SUCCESS
    { NULL, NULL, NULL, VB_SMGT4Entry_Set2Success, NULL, NULL,
      { 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_2_COMPLETE
    { NULL, NULL, NULL, TutSet_EnterPassed, VB_SMGT4Exit_Set2Complete, VB_SMGT4_UpdateSet2Complete,
      { 16, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 2, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_POST_SET_WAIT
    { NULL, NULL, NULL, VB_SMGT4Entry_PostSetWait, NULL, NULL,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_EASY_SET_FINISHED
    { NULL, NULL, NULL, TutSet_EnterSetFinished, VB_SMGT4Exit_SetFinished, TutSet_ClearControls,
      { 21, 41, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_INTRO
    { NULL, NULL, NULL, TutSet_EnterIntro, VB_SMGT4Exit_Intro, NULL,
      { 23, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_HIDE_VENUE
    { NULL, NULL, NULL, TutSet_HideVenue, TutSet_LeaveVenue, NULL,
      { 39, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_DEMO_START
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_1_INIT_BALL
    { NULL, NULL, NULL, TutSet_EnterPreAdvanced1, VB_SMGT4Exit_InitBall, NULL,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_1_THROW_UP_BALL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1ThrowUpBall, NULL, NULL,
      { 25, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_1
    { NULL, NULL, NULL, NULL, VB_SMGT4Exit_Set1, VB_SMGT4_UpdateSet1,
      { 26, 27, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_1_FAIL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1Fail, VB_SMGT4Exit_Set1Fail, NULL,
      { 28, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_1_SUCCESS
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1Success, VB_SMGT4Exit_Set1Success, NULL,
      { 29, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_1_COMPLETE
    { NULL, NULL, NULL, VB_SMGT4Entry_Set1Complete, VB_SMGT4Exit_Set1Complete, NULL,
      { 30, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_2_INIT_BALL
    { NULL, NULL, NULL, TutSet_EnterPreAdvanced2, VB_SMGT4Exit_InitBall, NULL,
      { 31, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_2_THROW_UP_BALL
    { NULL, NULL, NULL, TutSet_EnterAdvanced2ThrowUpBall, NULL, NULL,
      { 32, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_2
    { NULL, NULL, NULL, NULL, VB_SMGT4Exit_Set2, TutSet_UpdateAdvanced2,
      { 33, 34, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_2_FAIL
    { NULL, NULL, NULL, VB_SMGT4Entry_Set2Fail, VB_SMGT4Exit_Set2Fail, NULL,
      { 35, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_2_SUCCESS
    { NULL, NULL, NULL, VB_SMGT4Entry_Set2Success, NULL, NULL,
      { 37, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_2_COMPLETE
    { NULL, NULL, NULL, TutSet_EnterPassed, VB_SMGT4Exit_Set2Complete, VB_SMGT4_UpdateSet2Complete,
      { 36, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_POST_SET_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NORMAL_SET_FINISHED
    { NULL, NULL, NULL, TutSet_EnterSetFinished, VB_SMGT4Exit_SetFinished, TutSet_ClearControls,
      { 21, 41, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_INTRO
    { NULL, NULL, NULL, TutSet_EnterIntro, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_DEMO_START
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_1_INIT_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_1_THROW_UP_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_1
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_1_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_1_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_1_COMPLETE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_2_INIT_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_2_THROW_UP_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_2
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_2_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_2_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_2_COMPLETE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_POST_SET_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_HARD_SET_FINISHED
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_QUIT
    { NULL, NULL, NULL, VB_SMGT4Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_SAVE
    { NULL, NULL, NULL, Tutorial_EnterSave, NULL, NULL,
      { 22, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_AFTER_SAVE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 40, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_END
    { NULL, NULL, NULL, TutSet_EnterEnd, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SET_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutSetFsm = {
    g_tutSetStates - GSTATE_TUT_SET_EASY_INTRO,
    g_tutSetTransitions,
    TutSet_UpdateState,
    g_tutSetGlobalTransitions,
    GSTATE_TUT_SET_EASY_INTRO,
    GSTATE_TUT_SET_NULL
};

sTutSet g_tutSet;

/* Sets up the tutorial: players 0 and 1 on the court, the machine of the players (g_plTutSetMode), the ball
   and the zone, with touchesAsked at 1. The machine of the tutorial waits in GSTATE_TUT_SET_NULL for
   TutSet_Restart(). */
static void TutSet_Init(void) {
    u32 i;

    memset(&g_tutSet, 0, sizeof(g_tutSet));
    Zone_Init(&g_tutSet.zone);
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutSetMode;
        g_plTutSetMode.init(&g_players[i]);
        TutSet_PlacePlayer(i);
    }
    TutSet_Reset();
    g_tutSet.touchesAsked = 1;
    VB_Ball_RegisterNonPlayerHit(&g_balls[0], TRUE);
    g_ballInPlay = 0;
    g_match.servingTeam = 0;
    VB_BallDisableAll();
    g_balls[g_ballInPlay].flags |= BALL_ENABLED;
    Ball_ClearArrows();
    g_balls[g_ballInPlay].arrowId = 0;
    Marks_EnableArrow(0);
    Marks_DisableArrow(1);
    g_tutPass.launchTime = -1;                  // sic: this is the tutorial on setting
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Wipe_Reset();
}

static void TutSet_SetState(u32 state) {
    Fsm_SetState(state, g_tutSet.fsm, &g_tutSet.state, FALSE);
}

static void TutSet_Reset(void) {
    g_tutSet.fsm = &g_tutSetFsm;
    g_tutSet.state = GSTATE_TUT_SET_NULL;
    TutSet_SetState(GSTATE_TUT_SET_NULL);
}

/* Starts the level that was chosen (g_tutorialLevel, in subgame.c): the basic tutorial, the advanced one, or
   else the third. */
static void TutSet_Restart(void) {
    if (Tutorial_IsBasic()) {
        TutSet_SetState(GSTATE_TUT_SET_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        TutSet_SetState(GSTATE_TUT_SET_NORMAL_INTRO);
    } else {
        TutSet_SetState(GSTATE_TUT_SET_HARD_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutSet_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutSet.fsm;
        state = &g_tutSet.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

/* Runs in each step, whatever the state is, and only sets how text is written: it writes none. */
static void TutSet_UpdateState(void) {
    Fnt_SetColor(Color_FromBytes(255, 255, 255, 255));
    Fnt_SetScale(1.5f, 1.5f);
}

/* The menu of the pause: PAUSE_MENU_TRAINING in the lessons (from GSTATE_TUT_SET_EASY_SET_1_INIT_BALL to
   ..._EASY_POST_SET_WAIT, and the same ones of ..._NORMAL in the advanced tutorial), where START opens it,
   and PAUSE_MENU_TRAINING_OVER, which opens by itself, in GSTATE_TUT_SET_END. PAUSE_MENU_NONE otherwise. */
static int TutSet_GetPauseMenu(void) {
    switch (g_tutSet.state) {
        case GSTATE_TUT_SET_EASY_SET_1_INIT_BALL:
        case GSTATE_TUT_SET_EASY_SET_1_THROW_UP_BALL:
        case GSTATE_TUT_SET_EASY_SET_1:
        case GSTATE_TUT_SET_EASY_SET_1_FAIL:
        case GSTATE_TUT_SET_EASY_SET_1_SUCCESS:
        case GSTATE_TUT_SET_EASY_SET_1_COMPLETE:
        case GSTATE_TUT_SET_EASY_SET_2_INIT_BALL:
        case GSTATE_TUT_SET_EASY_SET_2_THROW_UP_BALL:
        case GSTATE_TUT_SET_EASY_SET_2:
        case GSTATE_TUT_SET_EASY_SET_2_FAIL:
        case GSTATE_TUT_SET_EASY_SET_2_SUCCESS:
        case GSTATE_TUT_SET_EASY_SET_2_COMPLETE:
        case GSTATE_TUT_SET_EASY_SET:
        case GSTATE_TUT_SET_EASY_POST_SET_WAIT:
        case GSTATE_TUT_SET_NORMAL_SET_1_INIT_BALL:
        case GSTATE_TUT_SET_NORMAL_SET_1_THROW_UP_BALL:
        case GSTATE_TUT_SET_NORMAL_SET_1:
        case GSTATE_TUT_SET_NORMAL_SET_1_FAIL:
        case GSTATE_TUT_SET_NORMAL_SET_1_SUCCESS:
        case GSTATE_TUT_SET_NORMAL_SET_1_COMPLETE:
        case GSTATE_TUT_SET_NORMAL_SET_2_INIT_BALL:
        case GSTATE_TUT_SET_NORMAL_SET_2_THROW_UP_BALL:
        case GSTATE_TUT_SET_NORMAL_SET_2:
        case GSTATE_TUT_SET_NORMAL_SET_2_FAIL:
        case GSTATE_TUT_SET_NORMAL_SET_2_SUCCESS:
        case GSTATE_TUT_SET_NORMAL_SET_2_COMPLETE:
        case GSTATE_TUT_SET_NORMAL_SET:
        case GSTATE_TUT_SET_NORMAL_POST_SET_WAIT:
            return PAUSE_MENU_TRAINING;
        case GSTATE_TUT_SET_END:
            return PAUSE_MENU_TRAINING_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_TUT_SET_NONE, which clears his action, his input and his script,
   without moving him. Nothing calls it. */
void TutSet_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_SET_NONE);
}

/* Puts a player where the game starts. */
static void TutSet_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetStartPosition(player, &position);
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_IDLE_SMOOTHSANDRIGHT, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_SET_NONE);
}

/* Puts the ball at `position` without speed. */
static void TutSet_DropBall(sBall *ball, sVec3 *position) {
    Ball_ResetFlags(ball);
    ball->thisFramesCollisions = 0;
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    Vec3_Copy(&ball->position, position);
    Vec3_Copy(&ball->prevPos, position);
    VB_Ball_RegisterNonPlayerHit(ball, FALSE);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, position);
}

/* The place (0 to 2) where the partner asks for the ball in the advanced tutorial, by the number of marked
   places reached. Ai_ChooseAskedPlace() takes it instead of its own choice. (invented name) */
int TutSet_GetAskedPlace(void) {
    int result = 1;

    switch (g_tutSet.numReached) {
        case 1:
        case 5:
        case 9:
            result = 0;
            break;
        case 0:
        case 2:
        case 4:
        case 6:
        case 8:
            result = 1;
            break;
        case 3:
        case 7:
            result = 2;
            break;
    }
    return result;
}

/* Enter handler of the introduction of the three levels (GSTATE_TUT_SET_EASY_INTRO and its like): starts the
   flyby and MUSIC_LOADING, and shows the text for the basic or the advanced tutorial. The players and the
   ball are not drawn (gDrawChars). */
static void TutSet_EnterIntro(void) {
    Wipe_Reset();
    VB_Hud_Clear(FALSE);
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    Controls_ClearAll();
    Fx_Set(FX_FLYBY);
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_SetVenueText(TEXT_SETTING);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_CONTINUE);
    gDrawChars = FALSE;
    g_tutSet.failed = FALSE;
    if (Tutorial_IsBasic()) {
        Hud_ShowDemoText(TEXT_TUT_SET_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        Hud_ShowDemoText(TEXT_TUT_SET_NORMAL_INTRO);
    } else {
        Hud_ShowDemoText(TEXT_TUT_SET_HARD_INTRO);
    }
}

static void TutSet_HideVenue(void) {
    Hud_Hide(HUD_VENUE);
}

/* Enter handler of the start of the demonstration (GSTATE_TUT_SET_EASY_DEMO_START): puts both players and the
   ball in place, asks for the recorded demonstration (REPLAY_SHOW_TUTORIAL), sets both random seeds to 0, and
   stops the time until CROSS closes the first text. */
static void TutSet_EnterDemo(void) {
    Hud_Show(HUD_DEMO);
    g_replays.flags |= REPLAY_SHOW_TUTORIAL;
    gDrawChars = TRUE;
    g_game.timeScale = 0.0f;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutSet_PlacePlayer(0);
    TutSet_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_tutSet.startTime = g_game.time;
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
    Team_ResetTouches(0);
    TutSet_DropBall(&g_balls[g_players[0].ball], &g_tutSetBallPosition);
    Hud_ShowText(TEXT_TUT_SET_EASY_DEMO_1_INTRO);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

static void TutSet_EnterDemoAfterText1(void) {
}

/* Puts both players in place and the ball without speed, with the time at normal speed, and sets both random
   seeds to 0. */
static void TutSet_PrepareSet(void) {
    gDrawChars = TRUE;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutSet_PlacePlayer(0);
    TutSet_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_game.timeScale = 1.0f;
    g_tutPass.startTime = g_game.time;          // sic
    Team_ResetTouches(0);
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
    TutSet_DropBall(&g_balls[g_players[0].ball], &g_tutSetBallPosition);
}

/* Shows the text before the first set (another one after a failure). (prototype name) */
static void VB_SMGT4Entry_Set1InitBall(void) {
    if (g_tutSet.failed) {
        Hud_ShowText(TEXT_TUT_SET_EASY_TAP_FAIL);
    } else {
        Hud_ShowText(TEXT_TUT_SET_EASY_TAP);
    }
    Hud_Show(HUD_CONTINUE);
    TutSet_PrepareSet();
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* GSTATE_TUT_SET_NORMAL_SET_1_INIT_BALL: shows the text before the first part of the advanced tutorial
   (another one after a failure), and puts the players and the ball in place. (invented name) */
static void TutSet_EnterPreAdvanced1(void) {
    if (g_tutSet.failed) {
        Hud_ShowText(TEXT_TUT_SET_NORMAL_DO_SET_FAIL);
    } else {
        Hud_ShowText(TEXT_TUT_SET_NORMAL_DO_SET);
    }
    Hud_Show(HUD_CONTINUE);
    TutSet_PrepareSet();
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Shows the text before the second set (another one after a failure). (prototype name) */
static void VB_SMGT4Entry_Set2InitBall(void) {
    Hud_Show(HUD_CONTINUE);
    if (g_tutSet.failed) {
        Hud_ShowText(TEXT_TUT_SET_EASY_HOLD_FAIL);
    } else {
        Hud_ShowText(TEXT_TUT_SET_EASY_HOLD);
    }
    TutSet_PrepareSet();
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* GSTATE_TUT_SET_NORMAL_SET_2_INIT_BALL: shows the text before the second part of the advanced tutorial
   (another one after a failure), puts the players and the ball in place, and asks for 6 marked places
   (touchesAsked). (invented name) */
static void TutSet_EnterPreAdvanced2(void) {
    g_tutSet.touchesAsked = 6;
    Hud_Show(HUD_CONTINUE);
    if (g_tutSet.failed) {
        Hud_ShowText(TEXT_TUT_SET_NORMAL_RECEIVE_SET_FAIL);
    } else {
        Hud_ShowText(TEXT_TUT_SET_NORMAL_RECEIVE_SET);
    }
    TutSet_PrepareSet();
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Puts the players in place and throws the ball in from the other side, to player 0 or to player 1. The one
   it is thrown to takes the first touch. */
static void TutSet_Launch(int toPlayer0) {
    sVec2 *target;

    gDrawChars = TRUE;
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutSet_PlacePlayer(0);
    TutSet_PlacePlayer(1);
    Player_SetComputer(&g_players[1]);
    VB_Plyr_SetAllPlyrCol(TRUE);
    g_tutSet.startTime = g_game.time;
    if (toPlayer0) {
        target = &g_tutSetTarget1;
        g_game.playerMode->reset(&g_players[0], PSTATE_TUT_SET_FIRST_MINE);
        g_game.playerMode->reset(&g_players[1], PSTATE_TUT_SET_FIRST_PARTNERS);
    } else {
        target = &s_tutSetTarget2;
        g_game.playerMode->reset(&g_players[0], PSTATE_TUT_SET_FIRST_PARTNERS);
        g_game.playerMode->reset(&g_players[1], PSTATE_TUT_SET_FIRST_MINE);
    }
    g_game.timeScale = 1.0f;
    Team_ResetTouches(0);
    VB_Ball_FireToGround(&g_balls[g_players[0].ball], &g_balls[g_players[0].ball].prevVel, target->x,
                         target->y, 6.0f, 0.0f, 0.0f, 1.0f);
    VB_Ball_RegisterNonPlayerHit(&g_balls[g_players[0].ball], FALSE);
    Ball_SetMotion(&g_balls[g_players[0].ball], g_game.time, &g_balls[g_players[0].ball].prevVel,
                   &g_balls[g_players[0].ball].position);
    g_tutSet.launchTime = g_game.time;
}

static void TutSet_EnterDemoThrow(void) {
    TutSet_Launch(TRUE);
    Hud_Show(HUD_TUT_SQUARE);
}

/* GSTATE_TUT_SET_EASY_DEMO_TEXT_2, after player 0 has touched the ball: stops the demonstration and shows its
   second text. (invented name) */
static void TutSet_EnterDemoText2(void) {
    Hud_ShowText(TEXT_TUT_SET_EASY_DEMO_1_TAP);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
    g_game.timeScale = 0.0f;
}

/* GSTATE_TUT_SET_EASY_DEMO_TEXT_3: stops the demonstration and shows its third text. (invented name) */
static void TutSet_EnterDemoText3(void) {
    Hud_ShowText(TEXT_TUT_SET_EASY_DEMO_1_ARROW);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
    g_game.timeScale = 0.0f;
}

/* GSTATE_TUT_SET_EASY_DEMO_TEXT_4, when the ball is at rest: stops the demonstration and shows its fourth
   text. (invented name) */
static void TutSet_EnterDemoText4(void) {
    Hud_ShowText(TEXT_TUT_SET_EASY_DEMO_1_WAS_OK);
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
    g_game.timeScale = 0.0f;
}

/* GSTATE_TUT_SET_EASY_DEMO_FINISH: shows the fifth and last text of the demonstration and hides HUD_DEMO. The
   time runs on. (invented name) */
static void TutSet_EnterDemoFinish(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_ShowText(TEXT_TUT_SET_EASY_YOUR_TURN);
    Hud_Show(HUD_CONTINUE);
    Hud_Hide(HUD_DEMO);
}

/* Throws the ball up for the first set and shows the SQUARE button. (prototype name) */
static void VB_SMGT4Entry_Set1ThrowUpBall(void) {
    TutSet_Launch(TRUE);
    Hud_Show(HUD_TUT_SQUARE);
}

/* Throws the ball up for the second set and shows the SQUARE button. (prototype name) */
static void VB_SMGT4Entry_Set2ThrowUpBall(void) {
    TutSet_Launch(TRUE);
    Hud_Show(HUD_TUT_SQUARE);
}

/* GSTATE_TUT_SET_NORMAL_SET_2_THROW_UP_BALL, the second part of the advanced tutorial: throws the ball to
   player 1, who takes the first touch, and shows the first marked place, with none reached yet. (invented
   name) */
static void TutSet_EnterAdvanced2ThrowUpBall(void) {
    sZone *zone = &g_tutSet.zone;

    TutSet_Launch(FALSE);
    Hud_Show(HUD_TUT_SQUARE);
    g_tutSet.numReached = 0;
    g_tutSet.lastTouches = 0;
    Zone_Place(zone, ZONE_2_BY_2, ZONE_PLAIN, &s_tutSetZones[0]);
}

/* Judges the first set as failed. (prototype name) */
static void VB_SMGT4Entry_Set1Fail(void) {
    Hud_HideTutorial();
    g_tutSet.judgeTime = g_game.time;
    g_tutSet.failed = TRUE;
    Hud_Show(HUD_TUT_FAILED);
}

/* Judges the second set as failed. (prototype name) */
static void VB_SMGT4Entry_Set2Fail(void) {
    Hud_HideTutorial();
    g_tutSet.judgeTime = g_game.time;
    g_tutSet.failed = TRUE;
    Hud_Show(HUD_TUT_FAILED);
}

/* The first set succeeded. (prototype name) */
static void VB_SMGT4Entry_Set1Success(void) {
    g_tutSet.failed = FALSE;
}

/* The first set is done: notes the time, and shows HUD_TUT_OK. (prototype name) */
static void VB_SMGT4Entry_Set1Complete(void) {
    g_tutSet.judgeTime = g_game.time;
    Hud_Show(HUD_TUT_OK);
}

/* The second set succeeded. (prototype name) */
static void VB_SMGT4Entry_Set2Success(void) {
    g_tutSet.failed = FALSE;
}

/* Enter handler of the end (GSTATE_TUT_SET_EASY_SET_2_COMPLETE and ..._NORMAL_SET_2_COMPLETE): the tutorial
   is passed. Notes that in the profile, and shows what was unlocked, or the congratulations when there is
   nothing new. */
static void TutSet_EnterPassed(void) {
    g_tutSet.judgeTime = g_game.time;
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_SET);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
}

/* Notes when the set ended. (prototype name) */
static void VB_SMGT4Entry_PostSetWait(void) {
    g_tutSet.judgeTime = g_game.time;
}

static void TutSet_EnterSetFinished(void) {
    Hud_Show(HUD_CONTINUE);
}

/* Leaves the tutorial. No transition that a state tests leads here. (prototype name) */
static void VB_SMGT4Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

static void TutSet_EnterEnd(void) {
    gUnlockQueueLength = 0;
}

/* Leaves the introduction: the level's music and normal effects. (prototype name) */
static void VB_SMGT4Exit_Intro(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
    Hud_HideTutorial();
    Fx_Set(FX_NORMAL);
}

static void TutSet_LeaveVenue(void) {
    VB_Game_EnableReplays();
    Hud_HideTutorial();
}

/* Leaves the first, the third or the fourth text of the demonstration, with the time back to normal.
   (prototype name) */
static void VB_SMGT4Exit_Demo(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_ClearPlayer(0);
    Hud_HideTutorial();
    g_game.timeScale = 1.0f;
}

static void TutSet_LeaveDemoAfterText1(void) {
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
}

static void TutSet_LeaveDemoText2(void) {
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
    g_game.timeScale = 1.0f;
}

static void TutSet_LeaveDemoFinish(void) {
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
    Replay_Stop();
}

/* Hides the text. (prototype name) */
static void VB_SMGT4Exit_InitBall(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the buttons. (prototype name) */
static void VB_SMGT4Exit_Set1(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the message of a failed first set; CROSS does not count until it is let go. (prototype name) */
static void VB_SMGT4Exit_Set1Fail(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the messages, though this state shows none; CROSS does not count until it is let go. (prototype
   name) */
static void VB_SMGT4Exit_Set1Success(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides HUD_TUT_OK, the message that ends the first part; CROSS does not count until it is let go.
   (prototype name) */
static void VB_SMGT4Exit_Set1Complete(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the buttons. (prototype name) */
static void VB_SMGT4Exit_Set2(void) {
    Hud_HideTutorial();
}

/* Hides the message of a failed second set; CROSS does not count until it is let go. (prototype name) */
static void VB_SMGT4Exit_Set2Fail(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the text. (prototype name) */
static void VB_SMGT4Exit_Set2Complete(void) {
    Hud_HideTutorial();
}

/* Hides the unlocked item and the texts. (prototype name) */
static void VB_SMGT4Exit_SetFinished(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_Hide(HUD_UNLOCKED);
    Hud_HideTutorial();
}

/* Shows the arrow of the ball after the throw, and hides the buttons once player 0 goes for it. (prototype
   name) */
static void VB_SMGT4_UpdateSet1(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutSet.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
    if (g_players[0].state == PSTATE_TUT_SET_FIRST_GO) {
        Hud_HideTutorialButtons();
    }
}

/* GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_2: shows the arrow of the ball. The 400 and 500 ms count from the throw
   of GSTATE_TUT_SET_EASY_DEMO_THROW, and this state only comes after player 0 has touched the ball
   (GSTATE_TUT_SET_EASY_DEMO_TEXT_2): guess: by then they are past, so BALL_PLAYABLE_0 is not set here and
   TutSet_IsDemoAfterText2Done() ends the state at once. (invented name) */
static void TutSet_UpdateDemoAfterText2(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutSet.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
}

/* Does nothing. (prototype name) */
static void VB_SMGT4_UpdateSet1Complete(void) {
}

/* Lights the zone while player 0 is in it. */
static void TutSet_LightZone(void) {
    sZone *zone = &g_tutSet.zone;

    if (Zone_Contains(zone, &g_players[0].position)) {
        Zone_SetLit(zone, TRUE);
    } else {
        Zone_SetLit(zone, FALSE);
    }
}

/* Shows the arrow of the ball after the throw, and hides the buttons once player 0 goes for it. (prototype
   name) */
static void VB_SMGT4_UpdateSet2(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutSet.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
    if (g_players[0].state == PSTATE_TUT_SET_FIRST_GO) {
        Hud_HideTutorialButtons();
    }
}

/* Update of the second part of the advanced tutorial (GSTATE_TUT_SET_NORMAL_SET_2): lights the zone, shows
   the arrow of the ball, and counts a marked place when player 0 has touched the ball in the zone. The zone
   then goes to the next place, or hides after touchesAsked of them. (invented name) */
static void TutSet_UpdateAdvanced2(void) {
    sZone *zone = &g_tutSet.zone;
    u32 elapsed = g_game.time - g_tutSet.launchTime;
    sBall *ball = &g_balls[g_players[0].ball];

    TutSet_LightZone();
    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
    if (g_balls[0].playerLastHitIndex == 0 && g_teams[0].touches != g_tutSet.lastTouches) {
        g_tutSet.lastTouches = g_teams[0].touches;
        if (Zone_Contains(zone, &g_players[0].position)) {
            g_tutSet.numReached++;
            g_tutSet.numReached %= NUM_ZONES;
            if (g_tutSet.numReached >= g_tutSet.touchesAsked) {
                Zone_Hide(zone);
            } else {
                Zone_Place(zone, ZONE_2_BY_2, ZONE_PLAIN, &s_tutSetZones[g_tutSet.numReached]);
            }
        }
    }
}

/* Does nothing. (prototype name) */
static void VB_SMGT4_UpdateSet2Complete(void) {
}

static void TutSet_ClearControls(void) {
    Controls_ClearPlayer(0);
}

/* Has CROSS been pressed on the introduction? (prototype name) */
static int VB_SMGT4TransTest_IntroDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed after the demonstration? (prototype name) */
static int VB_SMGT4TransTest_DemoDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Is g_player in PSTATE_TUT_SET_NONE, with the ball dead? Only GSTATE_TUT_SET_EASY_SET asks it, and no
   transition leads there. (prototype name) */
static int VB_SMGT4TransTest_SetDone(void) {
    if (g_player->state == PSTATE_TUT_SET_NONE) {
        return PlCond_IsBallDead();
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT4TransTest_PostSetFinished(void) {
    u32 elapsed = g_game.time - g_tutSet.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed? Plays the sound of the menu if so. No state tests it. (prototype name) */
static int VB_SMGT4TransTest_Restart(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been let go, after a fresh press, before the ball comes? (prototype name) */
static int VB_SMGT4TransTest_InitBallDone(void) {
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
static int VB_SMGT4TransTest_ReadyToSet(void) {
    return TRUE;
}

/* Has player 0 touched the ball? (prototype name) */
static int VB_SMGT4TransTest_FirstSetContact(void) {
    return g_players[0].state == PSTATE_TUT_SET_FIRST_AFTER;
}

/* Is the ball dead? Makes player 0 the current one (g_player), as PlCond_IsBallDead() goes by him. (prototype
   name) */
static int VB_SMGT4TransTest_SetFailed(void) {
    g_player = &g_players[0];
    if (PlCond_IsBallDead()) {
        return TRUE;
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT4TransTest_RetrySet1(void) {
    u32 elapsed = g_game.time - g_tutSet.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT4TransTest_ReadyForSet2(void) {
    u32 elapsed = g_game.time - g_tutSet.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has player 0 touched the ball, with its quality over 0.9? (prototype name) */
static int VB_SMGT4TransTest_SecondSetContact(void) {
    if (g_players[0].state == PSTATE_TUT_SET_FIRST_AFTER) {
        if (g_balls[0].quality > 0.9f) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Have touchesAsked marked places been reached, and is the ball dead? (invented name) */
static int TutSet_HasAdvanced2Succeeded(void) {
    if (g_tutSet.numReached >= g_tutSet.touchesAsked) {
        return PlCond_IsBallDead();
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT4TransTest_RetrySet2(void) {
    u32 elapsed = g_game.time - g_tutSet.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT4TransTest_Set2FinishedDone(void) {
    u32 elapsed = g_game.time - g_tutSet.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Always true: TutSet_HasAdvanced2Succeeded() has waited for the ball to be dead. (invented name) */
static int TutSet_IsAdvanced2SuccessDone(void) {
    return TRUE;
}

static int TutSet_IsVenueGone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Always true: GSTATE_TUT_SET_EASY_DEMO_AFTER_TEXT_1 passes at once to the throw. (invented name) */
static int TutSet_IsDemoAfterText1Done(void) {
    return TRUE;
}

static int TutSet_IsDemoBallTouched(void) {
    return g_players[0].state == PSTATE_TUT_SET_FIRST_AFTER;
}

/* Nothing uses it. */
int func_00185C68(void) {
    return TRUE;
}

/* Has CROSS been pressed on the second text of the demonstration (GSTATE_TUT_SET_EASY_DEMO_TEXT_2)? Plays the
   sound of the menu if so. (invented name) */
static int TutSet_IsDemoText2Done(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Are more than 550 ms gone since the ball was thrown? (invented name) */
static int TutSet_IsDemoAfterText2Done(void) {
    u32 elapsed = g_game.time - g_tutSet.launchTime;

    if (elapsed > 550) {
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed on the third text of the demonstration (GSTATE_TUT_SET_EASY_DEMO_TEXT_3)? Plays the
   sound of the menu if so. (invented name) */
static int TutSet_IsDemoText3Done(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

static int TutSet_IsDemoBallAtRest(void) {
    return Ball_IsAtRest(&g_balls[0]);
}

/* Has CROSS been pressed on the fourth text of the demonstration (GSTATE_TUT_SET_EASY_DEMO_TEXT_4)? Plays the
   sound of the menu if so. (invented name) */
static int TutSet_IsDemoText4Done(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed on the last text of the demonstration (GSTATE_TUT_SET_EASY_DEMO_FINISH)? Plays the
   sound of the menu if so. (invented name) */
static int TutSet_IsDemoFinishDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has START been pressed? No state tests it. (prototype name) */
static int VB_SMGT4TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
