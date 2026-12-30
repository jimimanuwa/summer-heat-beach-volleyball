// tutblock.c -- flow of the tutorial on blocking
//
// Names are invented unless noted. In those of the states, EASY is the basic tutorial, NORMAL the advanced
// one, and HARD a third level that is never started.

#include "cameras.h"
#include "common.h"
#include "court.h"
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
#define MAX_HEIGHT          6.0f            // of the path of an attack
#define RESULT_TIME         2500            // how long a result is shown, in milliseconds
#define WAIT_TIME           2500            // before the attack

static void TutBlock_Init(void);
static void TutBlock_Update(void);
static void TutBlock_Reset(void);
static void TutBlock_Restart(void);
static int  TutBlock_GetPauseMenu(void);
static void TutBlock_PlacePlayer(u8 index);
static int  VB_SMGT6TransTest_IntroDone(void);
static int  VB_SMGT6TransTest_PreShalDone(void);
static int  VB_SMGT6TransTest_BlockFailed(void);
static int  VB_SMGT6TransTest_BlockSuccess(void);
static int  VB_SMGT6TransTest_PauseFinished(void);
static int  VB_SMGT6TransTest_WaitBallFinished(void);
static int  VB_SMGT6TransTest_FinishedComplete(void);
static int  VB_SMGT6TransTest_PreDeepDone(void);
static int  VB_SMGT6TransTest_Restart(void);
static int  VB_SMGT6TransTest_Quit(void);
static int  TutBlock_IsPreAdvanced1Done(void);
static int  TutBlock_IsPreAdvanced2Done(void);
static int  TutBlock_HasAdvanced2Failed(void);
static int  TutBlock_HasAdvanced2Succeeded(void);
static int  TutBlock_IsVenueGone(void);
static int  TutBlock_IsDemoDone(void);
static int  TutBlock_IsUnusedDemoTextDone(void);
static int  TutBlock_IsDemoBallDead(void);
static int  TutBlock_IsDemoFinishDone(void);
static int  TutBlock_IsDemoAttackDone(void);
static void TutBlock_EnterIntro(void);
static void VB_SMGT6Exit_Intro(void);
static void TutBlock_HideVenue(void);
static void TutBlock_LeaveVenue(void);
static void TutBlock_EnterDemo(void);
static void TutBlock_LeaveDemo(void);
static void TutBlock_UpdateDemo(void);
static void TutBlock_EnterUnusedDemoText(void);
static void TutBlock_LeaveUnusedDemoText(void);
static void TutBlock_UpdateText(void);
static void TutBlock_EnterDemoWaitBall(void);
static void TutBlock_LeaveDemoWaitBall(void);
static void TutBlock_EnterDemoAttack(void);
static void TutBlock_UpdateDemoAttack(void);
static void TutBlock_EnterDemoText2(void);
static void TutBlock_EnterDemoFinish(void);
static void TutBlock_LeaveDemoFinish(void);
static void VB_SMGT6Entry_PreShal(void);
static void VB_SMGT6Exit_PreShal(void);
static void TutBlock_UpdatePreShal(void);
static void VB_SMGT6Entry_ShalWaitBall(void);
static void VB_SMGT6Exit_ShalWaitBall(void);
static void VB_SMGT6Entry_Shal(void);
static void VB_SMGT6Exit_Shal(void);
static void VB_SMGT6Update_Shal(void);
static void VB_SMGT6Entry_ShalFail(void);
static void VB_SMGT6Exit_ShalFail(void);
static void VB_SMGT6Update_ShalFail(void);
static void VB_SMGT6Entry_ShalSuccess(void);
static void VB_SMGT6Exit_ShalSuccess(void);
static void VB_SMGT6Update_ShalSuccess(void);
static void VB_SMGT6Entry_ShalComplete(void);
static void VB_SMGT6Exit_ShalComplete(void);
static void VB_SMGT6Entry_PreDeep(void);
static void VB_SMGT6Exit_PreDeep(void);
static void VB_SMGT6Entry_DeepWaitBall(void);
static void VB_SMGT6Exit_DeepWaitBall(void);
static void VB_SMGT6Entry_Deep(void);
static void VB_SMGT6Exit_Deep(void);
static void VB_SMGT6Update_Deep(void);
static void VB_SMGT6Entry_DeepFail(void);
static void VB_SMGT6Exit_DeepFail(void);
static void VB_SMGT6Update_DeepFail(void);
static void VB_SMGT6Entry_DeepSuccess(void);
static void VB_SMGT6Exit_DeepSuccess(void);
static void VB_SMGT6Update_DeepSuccess(void);
static void VB_SMGT6Entry_DeepComplete(void);
static void VB_SMGT6Exit_DeepComplete(void);
static void TutBlock_ClearControls(void);
static void TutBlock_EnterPreAdvanced1(void);
static void TutBlock_LeavePreAdvanced1(void);
static void TutBlock_UpdatePreAdvanced1(void);
static void TutBlock_EnterAdvanced1WaitBall(void);
static void TutBlock_LeaveAdvanced1WaitBall(void);
static void TutBlock_EnterAdvanced1(void);
static void TutBlock_LeaveAdvanced1(void);
static void TutBlock_UpdateAdvanced1(void);
static void TutBlock_EnterAdvanced1Fail(void);
static void TutBlock_LeaveAdvanced1Fail(void);
static void TutBlock_EnterAdvanced1Success(void);
static void TutBlock_LeaveAdvanced1Success(void);
static void TutBlock_UpdateAdvanced1Success(void);
static void TutBlock_EnterAdvanced1Complete(void);
static void TutBlock_LeaveAdvanced1Complete(void);
static void TutBlock_EnterPreAdvanced2(void);
static void TutBlock_LeavePreAdvanced2(void);
static void TutBlock_UpdatePreAdvanced2(void);
static void TutBlock_EnterAdvanced2WaitBall(void);
static void TutBlock_LeaveAdvanced2WaitBall(void);
static void TutBlock_LightZone(void);
static void TutBlock_EnterAdvanced2(void);
static void TutBlock_LeaveAdvanced2(void);
static void TutBlock_UpdateAdvanced2(void);
static void TutBlock_EnterAdvanced2Fail(void);
static void TutBlock_LeaveAdvanced2Fail(void);
static void TutBlock_EnterAdvanced2Success(void);
static void TutBlock_LeaveAdvanced2Success(void);
static void TutBlock_EnterPassed(void);
static void TutBlock_LeavePassed(void);
static void VB_SMGT6Entry_Quit(void);
static void TutBlock_EnterEnd(void);
static void TutBlock_UpdateState(void);

u32 gVB_SMGT6_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutBlockMode = {
    TutBlock_Init,
    TutBlock_Update,
    TutBlock_Reset,
    TutBlock_Restart,
    TutBlock_GetPauseMenu,
    0
};

sVec3 g_tutBlockBallPosition = { -10.0f, 2.0f, 0.0f };
static sVec3 s_tutBlockZonePosition = { 1.0f, 0.2f, 2.0f };

char g_tutBlockName[40] = "NULL";

sVec2 g_tutBlockPosition = { 1.0f, 0.0f };
static sVec2 s_tutBlockTarget = { 4.0f, 1.5f };

sFsmTransition g_tutBlockTransitions[] = {
    /*  0 */ { VB_SMGT6TransTest_IntroDone, GSTATE_TUT_BLOCK_EASY_HIDE_VENUE },
    /*  1 */ { VB_SMGT6TransTest_PreShalDone, GSTATE_TUT_BLOCK_EASY_SHAL_WAIT_BALL },
    /*  2 */ { VB_SMGT6TransTest_BlockFailed, GSTATE_TUT_BLOCK_EASY_SHAL_FAIL },
    /*  3 */ { VB_SMGT6TransTest_BlockSuccess, GSTATE_TUT_BLOCK_EASY_SHAL_SUCCESS },
    /*  4 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_EASY_PRE_SHAL },
    /*  5 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_EASY_SHAL_COMPLETE },
    /*  6 */ { VB_SMGT6TransTest_WaitBallFinished, GSTATE_TUT_BLOCK_EASY_SHAL },
    /*  7 */ { VB_SMGT6TransTest_FinishedComplete, GSTATE_TUT_BLOCK_EASY_PRE_DEEP },
    /*  8 */ { VB_SMGT6TransTest_PreDeepDone, GSTATE_TUT_BLOCK_EASY_DEEP_WAIT_BALL },
    /*  9 */ { VB_SMGT6TransTest_WaitBallFinished, GSTATE_TUT_BLOCK_EASY_DEEP },
    /* 10 */ { VB_SMGT6TransTest_BlockFailed, GSTATE_TUT_BLOCK_EASY_DEEP_FAIL },
    /* 11 */ { VB_SMGT6TransTest_BlockSuccess, GSTATE_TUT_BLOCK_EASY_DEEP_SUCCESS },
    /* 12 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_EASY_PRE_DEEP },
    /* 13 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_EASY_DEEP_COMPLETE },
    /* 14 */ { VB_SMGT6TransTest_Restart, GSTATE_TUT_BLOCK_EASY_PRE_SHAL },    // no state uses it
    /* 15 */ { VB_SMGT6TransTest_Quit, GSTATE_TUT_BLOCK_QUIT },    // no state uses it
    /* 16 */ { Tutorial_IsTimeToSave, GSTATE_TUT_BLOCK_SAVE },
    /* 17 */ { Tutorial_IsSaveDone, GSTATE_TUT_BLOCK_AFTER_SAVE },
    /* 18 */ { VB_SMGT6TransTest_IntroDone, GSTATE_TUT_BLOCK_NORMAL_HIDE_VENUE },
    /* 19 */ { TutBlock_IsPreAdvanced1Done, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_WAIT_BALL },
    /* 20 */ { VB_SMGT6TransTest_WaitBallFinished, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1 },
    /* 21 */ { VB_SMGT6TransTest_BlockFailed, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_FAIL },
    /* 22 */ { VB_SMGT6TransTest_BlockSuccess, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_SUCCESS },
    /* 23 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1 },
    /* 24 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_COMPLETE },
    /* 25 */ { VB_SMGT6TransTest_FinishedComplete, GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2 },
    /* 26 */ { TutBlock_IsPreAdvanced2Done, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL },
    /* 27 */ { VB_SMGT6TransTest_WaitBallFinished, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2 },
    /* 28 */ { TutBlock_HasAdvanced2Failed, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_FAIL },
    /* 29 */ { TutBlock_HasAdvanced2Succeeded, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_SUCCESS },
    /* 30 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_COMPLETE },
    /* 31 */ { VB_SMGT6TransTest_PauseFinished, GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2 },
    /* 32 */ { TutBlock_IsVenueGone, GSTATE_TUT_BLOCK_EASY_DEMO_START },
    /* 33 */ { TutBlock_IsVenueGone, GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1 },
    /* 34 */ { PlCond_Always, GSTATE_TUT_BLOCK_END },
    /* 35 */ { Tutorial_IsTimeToEnd, GSTATE_TUT_BLOCK_END },
    /* 36 */ { TutBlock_IsDemoDone, GSTATE_TUT_BLOCK_EASY_DEMO_WAIT_BALL },
    /* 37 */ { TutBlock_IsUnusedDemoTextDone, GSTATE_TUT_BLOCK_EASY_DEMO_WAIT_BALL },
    /* 38 */ { VB_SMGT6TransTest_WaitBallFinished, GSTATE_TUT_BLOCK_EASY_DEMO_ATTACK },
    /* 39 */ { TutBlock_IsDemoBallDead, GSTATE_TUT_BLOCK_EASY_DEMO_FINISH },
    /* 40 */ { TutBlock_IsDemoFinishDone, GSTATE_TUT_BLOCK_EASY_PRE_SHAL },
    /* 41 */ { TutBlock_IsDemoAttackDone, GSTATE_TUT_BLOCK_EASY_DEMO_TEXT_2 }
};

u32 g_tutBlockGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_tutBlockStates[] = {
    // GSTATE_TUT_BLOCK_EASY_INTRO
    { NULL, NULL, NULL, TutBlock_EnterIntro, VB_SMGT6Exit_Intro, NULL,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_HIDE_VENUE
    { NULL, NULL, NULL, TutBlock_HideVenue, TutBlock_LeaveVenue, NULL,
      { 32, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEMO_START
    { NULL, NULL, NULL, TutBlock_EnterDemo, TutBlock_LeaveDemo, TutBlock_UpdateDemo,
      { 36, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_UNUSED_DEMO_TEXT
    { NULL, NULL, NULL, TutBlock_EnterUnusedDemoText, TutBlock_LeaveUnusedDemoText, TutBlock_UpdateText,
      { 37, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEMO_WAIT_BALL
    { NULL, NULL, NULL, TutBlock_EnterDemoWaitBall, TutBlock_LeaveDemoWaitBall, NULL,
      { 38, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEMO_ATTACK
    { NULL, NULL, NULL, TutBlock_EnterDemoAttack, NULL, TutBlock_UpdateDemoAttack,
      { 41, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEMO_TEXT_2
    { NULL, NULL, NULL, TutBlock_EnterDemoText2, NULL, TutBlock_UpdateText,
      { 39, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEMO_FINISH
    { NULL, NULL, NULL, TutBlock_EnterDemoFinish, TutBlock_LeaveDemoFinish, TutBlock_UpdateText,
      { 40, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_PRE_SHAL
    { NULL, NULL, NULL, VB_SMGT6Entry_PreShal, VB_SMGT6Exit_PreShal, TutBlock_UpdatePreShal,
      { 1, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_SHAL_WAIT_BALL
    { NULL, NULL, NULL, VB_SMGT6Entry_ShalWaitBall, VB_SMGT6Exit_ShalWaitBall, NULL,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_SHAL
    { NULL, NULL, NULL, VB_SMGT6Entry_Shal, VB_SMGT6Exit_Shal, VB_SMGT6Update_Shal,
      { 2, 3, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_SHAL_FAIL
    { NULL, NULL, NULL, VB_SMGT6Entry_ShalFail, VB_SMGT6Exit_ShalFail, VB_SMGT6Update_ShalFail,
      { 4, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_SHAL_SUCCESS
    { NULL, NULL, NULL, VB_SMGT6Entry_ShalSuccess, VB_SMGT6Exit_ShalSuccess, VB_SMGT6Update_ShalSuccess,
      { 5, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_SHAL_COMPLETE
    { NULL, NULL, NULL, VB_SMGT6Entry_ShalComplete, VB_SMGT6Exit_ShalComplete, NULL,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_PRE_DEEP
    { NULL, NULL, NULL, VB_SMGT6Entry_PreDeep, VB_SMGT6Exit_PreDeep, TutBlock_UpdateText,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEEP_WAIT_BALL
    { NULL, NULL, NULL, VB_SMGT6Entry_DeepWaitBall, VB_SMGT6Exit_DeepWaitBall, NULL,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEEP
    { NULL, NULL, NULL, VB_SMGT6Entry_Deep, VB_SMGT6Exit_Deep, VB_SMGT6Update_Deep,
      { 10, 11, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEEP_FAIL
    { NULL, NULL, NULL, VB_SMGT6Entry_DeepFail, VB_SMGT6Exit_DeepFail, VB_SMGT6Update_DeepFail,
      { 12, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEEP_SUCCESS
    { NULL, NULL, NULL, VB_SMGT6Entry_DeepSuccess, VB_SMGT6Exit_DeepSuccess, VB_SMGT6Update_DeepSuccess,
      { 13, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_EASY_DEEP_COMPLETE
    { NULL, NULL, NULL, VB_SMGT6Entry_DeepComplete, VB_SMGT6Exit_DeepComplete, TutBlock_ClearControls,
      { 16, 35, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_INTRO
    { NULL, NULL, NULL, TutBlock_EnterIntro, VB_SMGT6Exit_Intro, NULL,
      { 18, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_HIDE_VENUE
    { NULL, NULL, NULL, TutBlock_HideVenue, TutBlock_LeaveVenue, NULL,
      { 33, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1
    { NULL, NULL, NULL, TutBlock_EnterPreAdvanced1, TutBlock_LeavePreAdvanced1, TutBlock_UpdatePreAdvanced1,
      { 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_WAIT_BALL
    { NULL, NULL, NULL, TutBlock_EnterAdvanced1WaitBall, TutBlock_LeaveAdvanced1WaitBall, NULL,
      { 20, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1
    { NULL, NULL, NULL, TutBlock_EnterAdvanced1, TutBlock_LeaveAdvanced1, TutBlock_UpdateAdvanced1,
      { 21, 22, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_FAIL
    { NULL, NULL, NULL, TutBlock_EnterAdvanced1Fail, TutBlock_LeaveAdvanced1Fail, NULL,
      { 23, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_SUCCESS
    { NULL, NULL, NULL, TutBlock_EnterAdvanced1Success, TutBlock_LeaveAdvanced1Success,
      TutBlock_UpdateAdvanced1Success,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_COMPLETE
    { NULL, NULL, NULL, TutBlock_EnterAdvanced1Complete, TutBlock_LeaveAdvanced1Complete, NULL,
      { 25, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2
    { NULL, NULL, NULL, TutBlock_EnterPreAdvanced2, TutBlock_LeavePreAdvanced2, TutBlock_UpdatePreAdvanced2,
      { 26, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL
    { NULL, NULL, NULL, TutBlock_EnterAdvanced2WaitBall, TutBlock_LeaveAdvanced2WaitBall, TutBlock_LightZone,
      { 27, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2
    { NULL, NULL, NULL, TutBlock_EnterAdvanced2, TutBlock_LeaveAdvanced2, TutBlock_UpdateAdvanced2,
      { 28, 29, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_FAIL
    { NULL, NULL, NULL, TutBlock_EnterAdvanced2Fail, TutBlock_LeaveAdvanced2Fail, NULL,
      { 31, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_SUCCESS
    { NULL, NULL, NULL, TutBlock_EnterAdvanced2Success, TutBlock_LeaveAdvanced2Success, NULL,
      { 30, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_COMPLETE
    { NULL, NULL, NULL, TutBlock_EnterPassed, TutBlock_LeavePassed, TutBlock_ClearControls,
      { 16, 35, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_INTRO
    { NULL, NULL, NULL, TutBlock_EnterIntro, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_PRE_SHAL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_SHAL_WAIT_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_SHAL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_SHAL_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_SHAL_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_SHAL_COMPLETE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_PRE_DEEP
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_DEEP_WAIT_BALL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_DEEP
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_DEEP_FAIL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_DEEP_SUCCESS
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_HARD_DEEP_COMPLETE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_QUIT
    { NULL, NULL, NULL, VB_SMGT6Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_SAVE
    { NULL, NULL, NULL, Tutorial_EnterSave, NULL, TutBlock_ClearControls,
      { 17, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_AFTER_SAVE
    { NULL, NULL, NULL, NULL, NULL, TutBlock_ClearControls,
      { 34, FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_END
    { NULL, NULL, NULL, TutBlock_EnterEnd, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_BLOCK_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutBlockFsm = {
    g_tutBlockStates - GSTATE_TUT_BLOCK_EASY_INTRO,
    g_tutBlockTransitions,
    TutBlock_UpdateState,
    g_tutBlockGlobalTransitions,
    GSTATE_TUT_BLOCK_EASY_INTRO,
    GSTATE_TUT_BLOCK_NULL
};

sTutBlock g_tutBlock;

/* Sets up the tutorial: player 0 alone on the court, the machine of the players (g_plTutBlockMode), the ball
   and the zone. The machine of the tutorial waits in GSTATE_TUT_BLOCK_NULL for TutBlock_Restart(). */
static void TutBlock_Init(void) {
    u32 i;

    memset(&g_tutBlock, 0, sizeof(g_tutBlock));
    Zone_Init(&g_tutBlock.zone);
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutBlockMode;
        g_plTutBlockMode.init(&g_players[i]);
        TutBlock_PlacePlayer(i);
    }
    TutBlock_Reset();
    VB_Ball_RegisterNonPlayerHit(&g_balls[0], TRUE);
    g_ballInPlay = 0;
    g_match.servingTeam = 0;
    VB_BallDisableAll();
    g_balls[g_ballInPlay].flags |= BALL_ENABLED;
    Ball_ClearArrows();
    g_balls[g_ballInPlay].arrowId = 0;
    Marks_EnableArrow(0);
    Marks_DisableArrow(1);
    g_tutBlock.launchTime = -1;
    Player_SetPresent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Wipe_Reset();
}

static void TutBlock_SetState(u32 state) {
    Fsm_SetState(state, g_tutBlock.fsm, &g_tutBlock.state, FALSE);
}

static void TutBlock_Reset(void) {
    g_tutBlock.fsm = &g_tutBlockFsm;
    g_tutBlock.state = GSTATE_TUT_BLOCK_NULL;
    TutBlock_SetState(GSTATE_TUT_BLOCK_NULL);
}

/* Starts the level that was chosen (g_tutorialLevel, in subgame.c): the basic tutorial, the advanced one, or
   else the third. */
static void TutBlock_Restart(void) {
    if (Tutorial_IsBasic()) {
        TutBlock_SetState(GSTATE_TUT_BLOCK_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        TutBlock_SetState(GSTATE_TUT_BLOCK_NORMAL_INTRO);
    } else {
        TutBlock_SetState(GSTATE_TUT_BLOCK_HARD_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutBlock_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutBlock.fsm;
        state = &g_tutBlock.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

static void TutBlock_UpdateState(void) {
}

/* The menu of the pause: PAUSE_MENU_TRAINING in the lessons (from GSTATE_TUT_BLOCK_EASY_PRE_SHAL to
   ..._EASY_DEEP_SUCCESS, and from ..._NORMAL_PRE_ADVANCED_1 to ..._NORMAL_ADVANCED_2_SUCCESS in the advanced
   tutorial), where START opens it. PAUSE_MENU_NONE otherwise, at the end too: from there TutBlock_EnterEnd()
   goes back to the front end. */
static int TutBlock_GetPauseMenu(void) {
    switch (g_tutBlock.state) {
        case GSTATE_TUT_BLOCK_EASY_PRE_SHAL:
        case GSTATE_TUT_BLOCK_EASY_SHAL_WAIT_BALL:
        case GSTATE_TUT_BLOCK_EASY_SHAL:
        case GSTATE_TUT_BLOCK_EASY_SHAL_FAIL:
        case GSTATE_TUT_BLOCK_EASY_SHAL_SUCCESS:
        case GSTATE_TUT_BLOCK_EASY_SHAL_COMPLETE:
        case GSTATE_TUT_BLOCK_EASY_PRE_DEEP:
        case GSTATE_TUT_BLOCK_EASY_DEEP_WAIT_BALL:
        case GSTATE_TUT_BLOCK_EASY_DEEP:
        case GSTATE_TUT_BLOCK_EASY_DEEP_FAIL:
        case GSTATE_TUT_BLOCK_EASY_DEEP_SUCCESS:
        case GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_WAIT_BALL:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_FAIL:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_SUCCESS:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_COMPLETE:
        case GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_FAIL:
        case GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_SUCCESS:
            return PAUSE_MENU_TRAINING;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_TUT_BLOCK_NONE, which clears his action, his input and his script,
   without moving him. Nothing calls it. */
void TutBlock_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_BLOCK_NONE);
}

/* Puts a player where the game starts: at the net. */
static void TutBlock_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetServePosition(player, &position);
    position.x = g_tutBlockPosition.x;
    position.y = 0.0f;
    position.z = g_tutBlockPosition.y;
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_IDLE_SMOOTHSANDRIGHT, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_BLOCK_NONE);
}

/* Puts the ball at `position` without speed. */
static void TutBlock_DropBall(sBall *ball, sVec3 *position) {
    Ball_ResetFlags(ball);
    ball->thisFramesCollisions = 0;
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->position, position);
    Vec3_Copy(&ball->prevPos, position);
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    VB_Ball_RegisterNonPlayerHit(ball, FALSE);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, position);
}

static void TutBlock_Freeze(void) {
    g_game.timeScale = 0.0f;
    Fx_Set(FX_BLURBACK);
}

static void TutBlock_Unfreeze(void) {
    g_game.timeScale = 1.0f;
    Fx_Hide();
}

/* Aims the ball at a place on the court, on the lowest path over the net that does not touch it. The last
   ball of g_balls tries the paths, 15 centimetres higher each time. */
static void TutBlock_AimAttack(sBall *ball, f32 x, f32 z) {
    f32 height = 0.85f;
    int found = FALSE;

    ball->lastHit = LAST_HIT_RETURN;
    Vec3_Copy(&g_balls[MAX_BALLS - 1].prevPos, &ball->prevPos);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].position, &ball->position);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].f, &ball->f);
    do {
        sBall *trial = &g_balls[MAX_BALLS - 1];

        height += 0.15f;
        VB_Ball_RegisterNonPlayerHit(trial, FALSE);
        VB_Ball_FireToGround(trial, &trial->vel, x, z, height, 0.0f, 0.0f, 1.0f);
        Ball_SetMotion(trial, trial->lastTime, &trial->prevVel, &trial->prevPos);
        if (trial->hitResult < BALL_SAME_SIDE) {
            if (trial->bPerformNetCollision == 0) {
                found = TRUE;
            }
        }
        if (height > MAX_HEIGHT) {
            found = TRUE;
        }
    } while (!found);
    VB_Ball_RegisterNonPlayerHit(ball, TRUE);
    VB_Ball_FireToGround(ball, &ball->vel, x, z, height, 0.0f, 0.0f, 1.0f);
}

/* Puts player 0 back at the net, with his input cleared, and the ball, without speed, where
   TutBlock_LaunchAttack() sends it from. He starts in PSTATE_TUT_BLOCK_BACK, and as he is near the net his
   machine goes on to PSTATE_TUT_BLOCK_NET. */
static void TutBlock_PrepareAttack(void) {
    Controls_ClearPlayer(0);
    TutBlock_PlacePlayer(0);
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_BLOCK_BACK);
    TutBlock_DropBall(&g_balls[g_players[0].ball], &g_tutBlockBallPosition);
}

static void TutBlock_ResetBlocker(void) {
    Controls_ClearPlayer(0);
    TutBlock_PlacePlayer(0);
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_BLOCK_BACK);
}

/* Sends the attack over the net to the middle of the blocker's side, or to s_tutBlockTarget in the second
   lesson of the advanced tutorial (GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL). */
static void TutBlock_LaunchAttack(void) {
    sBall *ball = &g_balls[g_players[0].ball];

    Team_ResetTouches(0);
    if (g_tutBlock.state == GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL) {
        TutBlock_AimAttack(ball, s_tutBlockTarget.x, s_tutBlockTarget.y);
    } else {
        TutBlock_AimAttack(ball, 4.0f, 0.0f);
    }
    ball->flags |= BALL_PLAYABLE_0 | BALL_PLAYABLE_1;
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, &ball->position);
    VB_Ball_ForceBallQuality(ball, &g_players[0], 1.0f);
    Marks_Show(MARKS_ARROWS);
    // BUG: the time of another tutorial is set. g_tutBlock.launchTime was meant, which stays at -1.
    g_tutAttack.launchTime = g_game.time;
}

/* Does the ball come down in the court, on the side of those who attack? */
static int TutBlock_IsBallIn(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    f32 x = ball->landing.x;
    f32 z = ball->landing.y;
    int in = TRUE;

    if (VB_Plyr_IsPlyrOnWestSide(&g_players[0])) {
        x = -x;
    }
    if (z < -g_court.z || z > g_court.z) {
        in = FALSE;
    }
    if (x > g_court.x) {
        in = FALSE;
    }
    if (x < 0.0f) {
        in = FALSE;
    }
    if (ball->flags & BALL_NET_CROSS_ERROR) {
        in = FALSE;
    }
    return in;
}

/* Enter handler of the introduction of the three levels (GSTATE_TUT_BLOCK_EASY_INTRO and its like): starts
   the flyby and MUSIC_LOADING, puts player 0 and the ball in place, and shows the text for the basic or the
   advanced tutorial. */
static void TutBlock_EnterIntro(void) {
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    VB_Hud_Clear(FALSE);
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Controls_ClearAll();
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_FLYBY);
    TutBlock_PlacePlayer(0);
    TutBlock_PlacePlayer(1);
    VB_Plyr_SetAllPlyrCol(TRUE);
    Hud_SetVenueText(TEXT_BLOCKING);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_CONTINUE);
    g_tutBlock.startTime = g_game.time;
    TutBlock_DropBall(&g_balls[g_players[0].ball], &g_tutBlockBallPosition);
    if (Tutorial_IsBasic()) {
        Hud_ShowDemoText(TEXT_TUT_BLOCK_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        Hud_ShowDemoText(TEXT_TUT_BLOCK_NORMAL_INTRO);
    } else {
        Hud_ShowDemoText(TEXT_TUT_BLOCK_HARD_INTRO);
    }
    Marks_Hide(MARKS_ARROWS);
}

static void TutBlock_HideVenue(void) {
    Hud_Hide(HUD_VENUE);
}

/* Enter handler of the start of the demonstration (GSTATE_TUT_BLOCK_EASY_DEMO_START): puts player 0 and the
   ball in place, asks for the recorded demonstration (REPLAY_SHOW_TUTORIAL), sets both random seeds to 0, and
   stops the time until CROSS closes the first text. */
static void TutBlock_EnterDemo(void) {
    Wipe_Reset();
    Hud_Show(HUD_DEMO);
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Show(HUD_CONTINUE);
    TutBlock_PrepareAttack();
    TutBlock_Freeze();
    g_replays.flags |= REPLAY_SHOW_TUTORIAL;
    g_tutBlock.startTime = g_game.time;
    g_tutPass.startPauseTime = g_game.systemTime;             // sic
    g_game.timeScale = 0.0f;
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_BLOCK_EASY_DEMO_1_INTRO);
    Hud_Show(HUD_CONTINUE);
}

/* Enter handler of GSTATE_TUT_BLOCK_EASY_UNUSED_DEMO_TEXT, to which no transition leads: shows a text of the
   demonstration, with the picture blurred. (invented name) */
static void TutBlock_EnterUnusedDemoText(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_BLOCK_EASY_DEMO_1_SHALLOW);
    Hud_Show(HUD_CONTINUE);
}

static void TutBlock_EnterDemoWaitBall(void) {
    g_tutBlock.startTime = g_game.time;
}

/* Enter handler of GSTATE_TUT_BLOCK_EASY_DEMO_TEXT_2, after the launch of the attack: stops the demonstration
   and shows its second text. (invented name) */
static void TutBlock_EnterDemoText2(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_BLURBACK);
    Hud_ShowText(TEXT_TUT_BLOCK_EASY_DEMO_1_ARROW);
    Hud_Show(HUD_CONTINUE);
    g_game.timeScale = 0.0f;
}

static void TutBlock_EnterDemoAttack(void) {
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Enter handler of GSTATE_TUT_BLOCK_EASY_DEMO_FINISH: shows the third and last text of the demonstration and
   hides HUD_DEMO. The time runs on. (invented name) */
static void TutBlock_EnterDemoFinish(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_ShowText(TEXT_TUT_BLOCK_EASY_YOU_TRY);
    Hud_Show(HUD_CONTINUE);
    Hud_Hide(HUD_DEMO);
}

/* Sets up the lesson on the shallow block: camera, the attack, and its text. (prototype name) */
static void VB_SMGT6Entry_PreShal(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Show(HUD_CONTINUE);
    TutBlock_PrepareAttack();
    TutBlock_Freeze();
    Hud_ShowText(TEXT_TUT_BLOCK_EASY_SHALLOW);
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Sets up the first lesson of the advanced tutorial (GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1): the camera,
   player 0 and the ball in place, and the text, with the time stopped. (invented name) */
static void TutBlock_EnterPreAdvanced1(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Show(HUD_CONTINUE);
    TutBlock_PrepareAttack();
    TutBlock_Freeze();
    Hud_ShowText(TEXT_TUT_BLOCK_NORMAL_REACH_OVER);
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Notes when the wait for the shallow ball starts. (prototype name) */
static void VB_SMGT6Entry_ShalWaitBall(void) {
    g_tutBlock.startTime = g_game.time;
}

/* Starts the wait for the attack in the first lesson of the advanced tutorial
   (GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1_WAIT_BALL): notes the time, and shows the CROSS and SQUARE buttons and
   HUD_TUT_LINE. (invented name) */
static void TutBlock_EnterAdvanced1WaitBall(void) {
    g_tutBlock.startTime = g_game.time;
    Hud_Show(HUD_TUT_CROSS);
    Hud_Show(HUD_TUT_SQUARE);
    Hud_Show(HUD_TUT_LINE);
}

/* Starts the wait for the attack in the second lesson of the advanced tutorial
   (GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_WAIT_BALL): notes the time, and shows the CROSS and SQUARE buttons and
   HUD_TUT_LINE. (invented name) */
static void TutBlock_EnterAdvanced2WaitBall(void) {
    g_tutBlock.startTime = g_game.time;
    Hud_Show(HUD_TUT_CROSS);
    Hud_Show(HUD_TUT_SQUARE);
    Hud_Show(HUD_TUT_LINE);
}

/* Starts the shallow block: shows the button and the mark. (prototype name) */
static void VB_SMGT6Entry_Shal(void) {
    g_tutBlock.startTime = g_game.time;
    Hud_Show(HUD_TUT_CROSS);
    Marks_Show(MARKS_ARROWS);
}

static void TutBlock_EnterAdvanced1(void) {
    g_tutBlock.startTime = g_game.time;
    Marks_Show(MARKS_ARROWS);
}

static void TutBlock_EnterAdvanced2(void) {
    g_tutBlock.startTime = g_game.time;
    Marks_Show(MARKS_ARROWS);
}

/* The shallow block failed: says so. (prototype name) */
static void VB_SMGT6Entry_ShalFail(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = TRUE;
    Hud_Show(HUD_TUT_FAILED);
}

static void TutBlock_EnterAdvanced1Fail(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = TRUE;
    Hud_Show(HUD_TUT_FAILED);
}

static void TutBlock_EnterAdvanced2Fail(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = TRUE;
    Hud_Show(HUD_TUT_FAILED);
}

/* The shallow block succeeded: says so. (prototype name) */
static void VB_SMGT6Entry_ShalSuccess(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = FALSE;
    Hud_Show(HUD_TUT_OK);
}

static void TutBlock_EnterAdvanced1Success(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = FALSE;
    Hud_Show(HUD_TUT_OK);
}

static void TutBlock_EnterAdvanced2Success(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = FALSE;
    Hud_Show(HUD_TUT_OK);
}

/* Freezes the tutorial after the shallow blocks. (prototype name) */
static void VB_SMGT6Entry_ShalComplete(void) {
    TutBlock_Freeze();
}

static void TutBlock_EnterAdvanced1Complete(void) {
    TutBlock_Freeze();
}

/* Enter handler of the end of the advanced tutorial (GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2_COMPLETE): the
   tutorial is passed. Notes that in the profile, and shows what was unlocked, or the congratulations when
   there is nothing new. (invented name) */
static void TutBlock_EnterPassed(void) {
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_BLOCK);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
    Hud_Show(HUD_CONTINUE);
}

/* Prepares the deep attack, freezes the tutorial and explains it. (prototype name) */
static void VB_SMGT6Entry_PreDeep(void) {
    TutBlock_PrepareAttack();
    Hud_Show(HUD_CONTINUE);
    TutBlock_Freeze();
    Hud_ShowText(TEXT_TUT_BLOCK_EASY_DEEP);
}

/* Sets up the second lesson of the advanced tutorial (GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2), a block from
   inside a zone: player 0 and the ball in place, the zone, and the text (another one after a failure), with
   the time stopped. (invented name) */
static void TutBlock_EnterPreAdvanced2(void) {
    TutBlock_PrepareAttack();
    g_tutBlock.wasInZone = FALSE;
    Hud_Show(HUD_CONTINUE);
    TutBlock_Freeze();
    if (g_tutBlock.failed) {
        Hud_ShowText(TEXT_TUT_BLOCK_NORMAL_REACH_SIDE_FAIL);
    } else {
        Hud_ShowText(TEXT_TUT_BLOCK_NORMAL_REACH_SIDE);
    }
    Zone_Place(&g_tutBlock.zone, ZONE_2_BY_2, ZONE_PLAIN, &s_tutBlockZonePosition);
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Notes when the wait for the deep ball starts. (prototype name) */
static void VB_SMGT6Entry_DeepWaitBall(void) {
    g_tutBlock.startTime = g_game.time;
}

/* Starts the deep block: shows the button and the mark. (prototype name) */
static void VB_SMGT6Entry_Deep(void) {
    g_tutBlock.startTime = g_game.time;
    Hud_Show(HUD_TUT_SQUARE);
    Marks_Show(MARKS_ARROWS);
}

/* The deep block failed: says so. (prototype name) */
static void VB_SMGT6Entry_DeepFail(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = TRUE;
    Hud_Show(HUD_TUT_FAILED);
}

/* The deep block succeeded: says so. (prototype name) */
static void VB_SMGT6Entry_DeepSuccess(void) {
    g_tutBlock.judgeTime = g_game.time;
    g_tutBlock.failed = FALSE;
    Hud_Show(HUD_TUT_OK);
}

/* The tutorial is passed: shows what it unlocked, or congratulations. (prototype name) */
static void VB_SMGT6Entry_DeepComplete(void) {
    Tutorial_SetPassed(TUTORIAL_BLOCK);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
    Hud_Show(HUD_CONTINUE);
}

/* Leaves the tutorial. No transition that a state tests leads here. (prototype name) */
static void VB_SMGT6Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

static void TutBlock_EnterEnd(void) {
    gUnlockQueueLength = 0;
    Game_FadeToQuit();
}

/* Leaves the introduction: normal effects and the level's music. (prototype name) */
static void VB_SMGT6Exit_Intro(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_NORMAL);
    Hud_HideTutorial();
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
}

static void TutBlock_LeaveVenue(void) {
    VB_Game_EnableReplays();
    Hud_HideTutorial();
}

static void TutBlock_LeaveDemo(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
}

static void TutBlock_LeaveUnusedDemoText(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Ends the wait of the demonstration (GSTATE_TUT_BLOCK_EASY_DEMO_WAIT_BALL): launches the attack, with the
   time at normal speed. (invented name) */
static void TutBlock_LeaveDemoWaitBall(void) {
    g_game.timeScale = 1.0f;
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
    TutBlock_LaunchAttack();
}

/* Hides the text of a tutorial, with CROSS ignored until it is let go and the input of player 0 cleared.
   Nothing uses it. (invented name) */
void TutBlock_LeaveText(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_ClearPlayer(0);
    Hud_HideTutorial();
}

static void TutBlock_LeaveDemoFinish(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Replay_Stop();
}

/* Lets the time run, puts the blocker back and hides the text. The attack comes later, from
   VB_SMGT6Exit_ShalWaitBall(). (prototype name) */
static void VB_SMGT6Exit_PreShal(void) {
    TutBlock_Unfreeze();
    TutBlock_ResetBlocker();
    Hud_HideTutorial();
}

static void TutBlock_LeavePreAdvanced1(void) {
    TutBlock_Unfreeze();
    TutBlock_ResetBlocker();
    Hud_HideTutorial();
}

/* Launches the shallow attack. (prototype name) */
static void VB_SMGT6Exit_ShalWaitBall(void) {
    TutBlock_LaunchAttack();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced1WaitBall(void) {
    TutBlock_LaunchAttack();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced2WaitBall(void) {
    TutBlock_LaunchAttack();
    Hud_HideTutorial();
}

/* Leaves the shallow block: unfreezes and hides the mark. (prototype name) */
static void VB_SMGT6Exit_Shal(void) {
    TutBlock_Unfreeze();
    Marks_Hide(MARKS_ARROWS);
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced1(void) {
    TutBlock_Unfreeze();
    Marks_Hide(MARKS_ARROWS);
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced2(void) {
    TutBlock_Unfreeze();
    Marks_Hide(MARKS_ARROWS);
    Hud_HideTutorial();
}

/* Hides the tutorial after a failed shallow block. (prototype name) */
static void VB_SMGT6Exit_ShalFail(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced1Fail(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced2Fail(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

/* Hides the tutorial after a good shallow block. (prototype name) */
static void VB_SMGT6Exit_ShalSuccess(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced1Success(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced2Success(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

/* Unfreezes the tutorial after the shallow blocks. (prototype name) */
static void VB_SMGT6Exit_ShalComplete(void) {
    TutBlock_Unfreeze();
    Hud_HideTutorial();
}

static void TutBlock_LeaveAdvanced1Complete(void) {
    TutBlock_Unfreeze();
    Hud_HideTutorial();
}

static void TutBlock_LeavePassed(void) {
    TutBlock_Unfreeze();
    Hud_HideTutorial();
    Hud_Hide(HUD_UNLOCKED);
}

/* Unfreezes the tutorial and puts the blocker back. (prototype name) */
static void VB_SMGT6Exit_PreDeep(void) {
    TutBlock_Unfreeze();
    TutBlock_ResetBlocker();
    Hud_HideTutorial();
}

static void TutBlock_LeavePreAdvanced2(void) {
    TutBlock_Unfreeze();
    TutBlock_ResetBlocker();
    Hud_HideTutorial();
}

/* Launches the deep attack. (prototype name) */
static void VB_SMGT6Exit_DeepWaitBall(void) {
    TutBlock_LaunchAttack();
    Hud_HideTutorial();
}

/* Leaves the deep block: unfreezes and hides the mark. (prototype name) */
static void VB_SMGT6Exit_Deep(void) {
    TutBlock_Unfreeze();
    Marks_Hide(MARKS_ARROWS);
    Hud_HideTutorial();
}

/* Hides the tutorial after a failed deep block. (prototype name) */
static void VB_SMGT6Exit_DeepFail(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

/* Hides the tutorial after a good deep block. (prototype name) */
static void VB_SMGT6Exit_DeepSuccess(void) {
    Hud_HideTutorialButtons();
    Hud_HideTutorial();
}

/* Hides the texts and the unlocked item. (prototype name) */
static void VB_SMGT6Exit_DeepComplete(void) {
    Hud_HideTutorialTexts();
    Hud_Hide(HUD_UNLOCKED);
    Hud_HideTutorial();
}

/* On CROSS, puts the time back to normal speed and hides the text. */
static void TutBlock_UpdateText(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        if (g_game.timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            g_game.timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
}

/* Update of GSTATE_TUT_BLOCK_EASY_PRE_SHAL: when CROSS is let go after a fresh press, hides the text and puts
   the time back to normal speed, which ends the state. (invented name) */
static void TutBlock_UpdatePreShal(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        if (g_game.timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            g_game.timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
}

/* Update of GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1: when CROSS is let go after a fresh press, hides the text
   and puts the time back to normal speed, which ends the state. (invented name) */
static void TutBlock_UpdatePreAdvanced1(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        if (g_game.timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            g_game.timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
}

/* Update of GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2: when CROSS is let go after a fresh press, hides the text
   and puts the time back to normal speed, which ends the state. (invented name) */
static void TutBlock_UpdatePreAdvanced2(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        if (g_game.timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            g_game.timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
}

static void TutBlock_UpdateDemo(void) {
    TutBlock_UpdateText();
}

/* Update of GSTATE_TUT_BLOCK_EASY_DEMO_ATTACK, when the attack of the demonstration has been launched: shows
   the arrow of the ball at once. The 400 and 500 ms count from g_tutBlock.launchTime, which stays at -1 (see
   TutBlock_LaunchAttack()), so BALL_PLAYABLE_0 is not set here. (invented name) */
static void TutBlock_UpdateDemoAttack(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutBlock.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
}

/* Update of the shallow attack: shows the arrow of the ball, and hides the buttons once player 0 blocks. It
   does not judge the block. (prototype name) */
static void VB_SMGT6Update_Shal(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutBlock.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
    }
    if (g_player->state == PSTATE_TUT_BLOCK_BLOCK) {
        Hud_HideTutorialButtons();
    }
}

/* Keeps the input clear. (prototype name) */
static void VB_SMGT6Update_ShalFail(void) {
    Controls_ClearPlayer(0);
}

/* Keeps the input clear. (prototype name) */
static void VB_SMGT6Update_ShalSuccess(void) {
    Controls_ClearPlayer(0);
}

/* Update of the first lesson of the advanced tutorial (GSTATE_TUT_BLOCK_NORMAL_ADVANCED_1): shows the arrow
   of the ball at once. The 400 and 500 ms count from g_tutBlock.launchTime, which stays at -1 (see
   TutBlock_LaunchAttack()), so BALL_PLAYABLE_0 is not set here. (invented name) */
static void TutBlock_UpdateAdvanced1(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutBlock.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
}

static void TutBlock_UpdateAdvanced1Success(void) {
    Controls_ClearPlayer(0);
}

/* Lights the zone while player 0 is in it. */
static void TutBlock_LightZone(void) {
    sZone *zone = &g_tutBlock.zone;

    if (Zone_Contains(zone, &g_players[0].position)) {
        Zone_SetLit(zone, TRUE);
    } else {
        Zone_SetLit(zone, FALSE);
    }
}

/* Update of the second lesson of the advanced tutorial (GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2): lights the zone,
   shows the arrow of the ball (at once, as g_tutBlock.launchTime stays at -1), and sets wasInZone once player
   0 is the last who touched the ball and is in the zone, even if he comes into it after the touch. (invented
   name) */
static void TutBlock_UpdateAdvanced2(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutBlock.launchTime;

    TutBlock_LightZone();
    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (!g_tutBlock.wasInZone && g_balls[0].playerLastHitIndex == 0 && g_teams[0].touches >= 2
        && Zone_Contains(&g_tutBlock.zone, &g_players[0].position)) {
        g_tutBlock.wasInZone = TRUE;
    }
}

/* Update of the deep attack: shows the arrow of the ball, and hides the buttons once player 0 blocks. It does
   not judge the block. (prototype name) */
static void VB_SMGT6Update_Deep(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    u32 elapsed = g_game.time - g_tutBlock.launchTime;

    if (elapsed > 500) {
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (elapsed > 400 && elapsed < 500) {
        ball->flags |= BALL_PLAYABLE_0;
        Marks_EnableArrow(0);
        Marks_Show(MARKS_ARROWS);
    }
    if (g_player->state == PSTATE_TUT_BLOCK_BLOCK) {
        Hud_HideTutorialButtons();
    }
}

/* Keeps the input clear. (prototype name) */
static void VB_SMGT6Update_DeepFail(void) {
    Controls_ClearPlayer(0);
}

/* Keeps the input clear. (prototype name) */
static void VB_SMGT6Update_DeepSuccess(void) {
    Controls_ClearPlayer(0);
}

static void TutBlock_ClearControls(void) {
    Controls_ClearPlayer(0);
}

/* Has CROSS been pressed on the introduction? (prototype name) */
static int VB_SMGT6TransTest_IntroDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Is g_player in PSTATE_TUT_BLOCK_NONE, with the ball dead? Nothing uses it. (prototype name) */
int VB_SMGT6TransTest_BlockDone(void) {
    if (g_player->state == PSTATE_TUT_BLOCK_NONE) {
        return PlCond_IsBallDead();
    }
    return FALSE;
}

/* Has the result been shown long enough? Nothing uses it. (prototype name) */
int VB_SMGT6TransTest_PostBlockFinished(void) {
    u32 elapsed = g_game.time - g_tutBlock.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed to try again? No state tests it. (prototype name) */
static int VB_SMGT6TransTest_Restart(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Is the time running again? (prototype name) */
static int VB_SMGT6TransTest_PreShalDone(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Is the time running again after the text of GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_1? */
static int TutBlock_IsPreAdvanced1Done(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Half a second on, is the ball dead, and not in the court of the attackers? (prototype name) */
static int VB_SMGT6TransTest_BlockFailed(void) {
    u32 elapsed = g_game.time - g_tutBlock.startTime;

    if (elapsed > 500) {
        if (PlCond_IsBallDead()) {
            if (!TutBlock_IsBallIn()) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* Half a second on, is the ball dead, in the court of the attackers? (prototype name) */
static int VB_SMGT6TransTest_BlockSuccess(void) {
    u32 elapsed = g_game.time - g_tutBlock.startTime;

    if (elapsed > 500) {
        if (PlCond_IsBallDead()) {
            if (TutBlock_IsBallIn()) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* Has the second lesson of the advanced tutorial failed? The ball is dead, more than half a second after
   GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2 began, and TutBlock_IsBallIn() is FALSE or wasInZone is not set.
   (invented name) */
static int TutBlock_HasAdvanced2Failed(void) {
    if (g_game.time - g_tutBlock.startTime > 500
        && PlCond_IsBallDead() && (!TutBlock_IsBallIn() || !g_tutBlock.wasInZone)) {
        return TRUE;
    }
    return FALSE;
}

/* Has the second lesson of the advanced tutorial gone well? The ball is dead, more than half a second after
   GSTATE_TUT_BLOCK_NORMAL_ADVANCED_2 began, with TutBlock_IsBallIn() TRUE and wasInZone set. (invented
   name) */
static int TutBlock_HasAdvanced2Succeeded(void) {
    if (g_game.time - g_tutBlock.startTime > 500 && g_tutBlock.wasInZone
        && PlCond_IsBallDead() && TutBlock_IsBallIn()) {
        return TRUE;
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT6TransTest_PauseFinished(void) {
    u32 elapsed = g_game.time - g_tutBlock.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has the wait before the attack lasted long enough? (prototype name) */
static int VB_SMGT6TransTest_WaitBallFinished(void) {
    u32 elapsed = g_game.time - g_tutBlock.startTime;

    if (elapsed > WAIT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Always true. (prototype name) */
static int VB_SMGT6TransTest_FinishedComplete(void) {
    return TRUE;
}

/* Is the time running again? (prototype name) */
static int VB_SMGT6TransTest_PreDeepDone(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Is the time running again after the text of GSTATE_TUT_BLOCK_NORMAL_PRE_ADVANCED_2? */
static int TutBlock_IsPreAdvanced2Done(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

static int TutBlock_IsVenueGone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Is the time running again after the first text of the demonstration? */
static int TutBlock_IsDemoDone(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Is the time running again? Only GSTATE_TUT_BLOCK_EASY_UNUSED_DEMO_TEXT asks, to which nothing leads. */
static int TutBlock_IsUnusedDemoTextDone(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Nothing uses it. */
int TutBlock_IsTimeRunning(void) {
    if (g_game.timeScale > 0.0f) {
        return TRUE;
    }
    return FALSE;
}

static int TutBlock_IsDemoBallDead(void) {
    return PlCond_IsBallDead();
}

/* Has CROSS been pressed on the last text of the demonstration (GSTATE_TUT_BLOCK_EASY_DEMO_FINISH)? Plays the
   sound of the menu if so. (invented name) */
static int TutBlock_IsDemoFinishDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Are more than 550 ms gone since g_tutBlock.launchTime? That stays at -1 (see TutBlock_LaunchAttack()), so
   it is TRUE from the start, and GSTATE_TUT_BLOCK_EASY_DEMO_ATTACK ends at once. (invented name) */
static int TutBlock_IsDemoAttackDone(void) {
    u32 elapsed = g_game.time - g_tutBlock.launchTime;

    if (elapsed > 550) {
        return TRUE;
    }
    return FALSE;
}

/* Has START been pressed? No state tests it. (prototype name) */
static int VB_SMGT6TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
