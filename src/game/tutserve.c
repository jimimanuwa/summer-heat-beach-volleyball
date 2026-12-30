// tutserve.c -- flow of the tutorial on serving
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

#define MENU_BANK           0               // of sounds
#define RESULT_TIME         2500            // how long a result is shown, in milliseconds

static void TutServe_Init(void);
static void TutServe_Update(void);
static void TutServe_Reset(void);
static void TutServe_Restart(void);
static int  TutServe_GetPauseMenu(void);
static void VB_SMGT1UpdateTimeRate(void);
static void VB_SMGT1_PauseDemo(void);
static void TutServe_PlacePlayer(u8 index);
static int  VB_SMGT1TransTest_IntroDone(void);
static int  VB_SMGT1TransTest_DemoDone(void);
static int  VB_SMGT1TransTest_ServeDone(void);
static int  VB_SMGT1TransTest_PostServeFinishedGood(void);
static int  VB_SMGT1TransTest_Restart(void);
static int  VB_SMGT1TransTest_PreServeDone(void);
static int  VB_SMGT1TransTest_Demo1StartDone(void);
static int  VB_SMGT1TransTest_Demo1MoveDone(void);
static int  VB_SMGT1TransTest_Demo1TargetDone(void);
static int  VB_SMGT1TransTest_Demo1AfterTouchDone(void);
static int  VB_SMGT1TransTest_Demo1ContactDone(void);
static int  TutServe_IsPreOverServeDone(void);
static int  VB_SMGT1TransTest_PostServeFinishedBad(void);
static int  VB_SMGT1TransTest_Quit(void);
static int  TutServe_IsVenueGone(void);
static void VB_SMGT1Entry_Intro(void);
static void VB_SMGT1Exit_Intro(void);
static void VB_SMGT1Update_Intro(void);
static void TutServe_HideVenue(void);
static void TutServe_LeaveVenue(void);
static void VB_SMGT1Entry_Easy_Demo1Start(void);
static void VB_SMGT1Exit_Demo1Start(void);
static void VB_SMGT1Update_Demo1Start(void);
static void VB_SMGT1Entry_Easy_Demo1Move(void);
static void VB_SMGT1Exit_Demo1Move(void);
static void VB_SMGT1Update_Demo1Move(void);
static void VB_SMGT1Entry_Easy_Demo1Target(void);
static void VB_SMGT1Exit_Demo1Target(void);
static void VB_SMGT1Update_Demo1Target(void);
static void VB_SMGT1Entry_Easy_Demo1AfterTouch(void);
static void VB_SMGT1Exit_Demo1AfterTouch(void);
static void VB_SMGT1Update_Demo1AfterTouch(void);
static void VB_SMGT1Entry_Easy_Demo1Contact(void);
static void VB_SMGT1Exit_Demo1Contact(void);
static void VB_SMGT1Update_Demo1Contact(void);
static void VB_SMGT1Entry_Easy_Demo2Finish(void);
static void VB_SMGT1Exit_Demo2Finish(void);
static void VB_SMGT1Entry_PreUnderServe(void);
static void VB_SMGT1Exit_PreUnderServe(void);
static void VB_SMGT1Update_PreServe(void);
static void VB_SMGT1Entry_Serve(void);
static void VB_SMGT1Exit_Serve(void);
static void VB_SMGT1Update_Serve(void);
static void VB_SMGT1Entry_Easy_PostServeWait(void);
static void VB_SMGT1Exit_PostServeWait(void);
static void VB_SMGT1Entry_PreOverServe(void);
static void VB_SMGT1Exit_PreOverServe(void);
static void TutServe_UpdatePreOverServe(void);
static void VB_SMGT1Entry_PreJumpServe(void);
static void VB_SMGT1Exit_PreJumpServe(void);
static void VB_SMGT1Entry_ServeFinished(void);
static void VB_SMGT1Exit_ServeFinished(void);
static void VB_SMGT1Entry_Normal_PostServeWait(void);
static void VB_SMGT1Entry_Hard_PostServeWait(void);
static void VB_SMGT1Entry_Quit(void);
static void TutServe_EnterEnd(void);
static void TutServe_UpdateState(void);

u32 gVB_SMGT1_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutServeMode = {
    TutServe_Init,
    TutServe_Update,
    TutServe_Reset,
    TutServe_Restart,
    TutServe_GetPauseMenu,
    0
};

char g_tutServeName[40] = "NULL";

sFsmTransition g_tutServeTransitions[] = {
    /*  0 */ { VB_SMGT1TransTest_IntroDone, GSTATE_TUT_SERVE_EASY_HIDE_VENUE },
    /*  1 */ { VB_SMGT1TransTest_DemoDone, GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE },    // no state uses it
    /*  2 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_EASY_POST_UNDERARM_SERVE_WAIT },
    /*  3 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE },
    /*  4 */ { VB_SMGT1TransTest_Restart, GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE },    // no state uses it
    /*  5 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_EASY_UNDERARM_SERVE },
    /*  6 */ { VB_SMGT1TransTest_Demo1StartDone, GSTATE_TUT_SERVE_EASY_DEMO_1_MOVE },
    /*  7 */ { VB_SMGT1TransTest_Demo1MoveDone, GSTATE_TUT_SERVE_EASY_DEMO_1_TARGET },
    /*  8 */ { VB_SMGT1TransTest_Demo1TargetDone, GSTATE_TUT_SERVE_EASY_DEMO_1_AFTER_TOUCH },
    /*  9 */ { VB_SMGT1TransTest_Demo1AfterTouchDone, GSTATE_TUT_SERVE_EASY_DEMO_1_CONTACT },
    /* 10 */ { VB_SMGT1TransTest_Demo1ContactDone, GSTATE_TUT_SERVE_EASY_DEMO_2_FINISH },
    /* 11 */ { VB_SMGT1TransTest_DemoDone, GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE },
    /* 12 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE },
    /* 13 */ { TutServe_IsPreOverServeDone, GSTATE_TUT_SERVE_EASY_OVERARM_SERVE },
    /* 14 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_EASY_POST_OVERARM_SERVE_WAIT },
    /* 15 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_EASY_PRE_JUMP_SERVE },
    /* 16 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_EASY_JUMP_SERVE },
    /* 17 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_EASY_POST_JUMP_SERVE_WAIT },
    /* 18 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_EASY_SERVE_FINISHED },
    /* 19 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE },
    /* 20 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE },
    /* 21 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_EASY_PRE_JUMP_SERVE },
    /* 22 */ { VB_SMGT1TransTest_IntroDone, GSTATE_TUT_SERVE_NORMAL_HIDE_VENUE },
    /* 23 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_NORMAL_UNDERARM_SERVE },
    /* 24 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_NORMAL_POST_UNDERARM_SERVE_WAIT },
    /* 25 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_NORMAL_PRE_OVERARM_SERVE },
    /* 26 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_NORMAL_PRE_UNDERARM_SERVE },
    /* 27 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_NORMAL_OVERARM_SERVE },
    /* 28 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_NORMAL_POST_OVERARM_SERVE_WAIT },
    /* 29 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_NORMAL_PRE_JUMP_SERVE },
    /* 30 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_NORMAL_PRE_OVERARM_SERVE },
    /* 31 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_NORMAL_JUMP_SERVE },
    /* 32 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_NORMAL_POST_JUMP_SERVE_WAIT },
    /* 33 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_NORMAL_SERVE_FINISHED },
    /* 34 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_NORMAL_PRE_JUMP_SERVE },
    /* 35 */ { VB_SMGT1TransTest_Restart, GSTATE_TUT_SERVE_NORMAL_PRE_UNDERARM_SERVE },    // no state uses it
    /* 36 */ { VB_SMGT1TransTest_IntroDone, GSTATE_TUT_SERVE_HARD_PRE_UNDERARM_SERVE },
    /* 37 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_HARD_UNDERARM_SERVE },
    /* 38 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_HARD_POST_UNDERARM_SERVE_WAIT },
    /* 39 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_HARD_PRE_OVERARM_SERVE },
    /* 40 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_HARD_PRE_UNDERARM_SERVE },
    /* 41 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_HARD_OVERARM_SERVE },
    /* 42 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_HARD_POST_OVERARM_SERVE_WAIT },
    /* 43 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_HARD_PRE_JUMP_SERVE },
    /* 44 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_HARD_PRE_OVERARM_SERVE },
    /* 45 */ { VB_SMGT1TransTest_PreServeDone, GSTATE_TUT_SERVE_HARD_JUMP_SERVE },
    /* 46 */ { VB_SMGT1TransTest_ServeDone, GSTATE_TUT_SERVE_HARD_POST_JUMP_SERVE_WAIT },
    /* 47 */ { VB_SMGT1TransTest_PostServeFinishedGood, GSTATE_TUT_SERVE_HARD_SERVE_FINISHED },
    /* 48 */ { VB_SMGT1TransTest_PostServeFinishedBad, GSTATE_TUT_SERVE_HARD_PRE_JUMP_SERVE },
    /* 49 */ { VB_SMGT1TransTest_Restart, GSTATE_TUT_SERVE_HARD_PRE_UNDERARM_SERVE },
    /* 50 */ { VB_SMGT1TransTest_Quit, GSTATE_TUT_SERVE_QUIT },    // no state uses it
    /* 51 */ { Tutorial_IsTimeToSave, GSTATE_TUT_SERVE_SAVE },
    /* 52 */ { Tutorial_IsSaveDone, GSTATE_TUT_SERVE_AFTER_SAVE },
    /* 53 */ { TutServe_IsVenueGone, GSTATE_TUT_SERVE_EASY_DEMO_1_START },
    /* 54 */ { TutServe_IsVenueGone, GSTATE_TUT_SERVE_NORMAL_PRE_UNDERARM_SERVE },
    /* 55 */ { PlCond_Always, GSTATE_TUT_SERVE_END },
    /* 56 */ { Tutorial_IsTimeToEnd, GSTATE_TUT_SERVE_END }
};

u32 g_tutServeGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_tutServeStates[] = {
    // GSTATE_TUT_SERVE_EASY_INTRO
    { NULL, NULL, NULL, VB_SMGT1Entry_Intro, VB_SMGT1Exit_Intro, VB_SMGT1Update_Intro,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_HIDE_VENUE
    { NULL, NULL, NULL, TutServe_HideVenue, TutServe_LeaveVenue, NULL,
      { 53, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_1_START
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_Demo1Start, VB_SMGT1Exit_Demo1Start, VB_SMGT1Update_Demo1Start,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_1_MOVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_Demo1Move, VB_SMGT1Exit_Demo1Move, VB_SMGT1Update_Demo1Move,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_1_TARGET
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_Demo1Target, VB_SMGT1Exit_Demo1Target, VB_SMGT1Update_Demo1Target,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_1_AFTER_TOUCH
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_Demo1AfterTouch, VB_SMGT1Exit_Demo1AfterTouch,
      VB_SMGT1Update_Demo1AfterTouch,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_1_CONTACT
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_Demo1Contact, VB_SMGT1Exit_Demo1Contact,
      VB_SMGT1Update_Demo1Contact,
      { 10, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_1_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 11, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_DEMO_2_FINISH
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_Demo2Finish, VB_SMGT1Exit_Demo2Finish, NULL,
      { 12, 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreUnderServe, VB_SMGT1Exit_PreUnderServe, VB_SMGT1Update_PreServe,
      { 5, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_UNDERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 2, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_POST_UNDERARM_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 3, 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreOverServe, VB_SMGT1Exit_PreOverServe, TutServe_UpdatePreOverServe,
      { 13, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_OVERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 14, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_POST_OVERARM_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 15, 20, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_PRE_JUMP_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreJumpServe, VB_SMGT1Exit_PreJumpServe, VB_SMGT1Update_PreServe,
      { 16, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_JUMP_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 17, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_POST_JUMP_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Easy_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 18, 21, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_SERVE_FINISHED
    { NULL, NULL, NULL, VB_SMGT1Entry_ServeFinished, VB_SMGT1Exit_ServeFinished, NULL,
      { 51, 56, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_EASY_REST
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_INTRO
    { NULL, NULL, NULL, VB_SMGT1Entry_Intro, VB_SMGT1Exit_Intro, NULL,
      { 22, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_HIDE_VENUE
    { NULL, NULL, NULL, TutServe_HideVenue, TutServe_LeaveVenue, NULL,
      { 54, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_PRE_UNDERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreUnderServe, VB_SMGT1Exit_PreUnderServe, VB_SMGT1Update_PreServe,
      { 23, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_UNDERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_POST_UNDERARM_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Normal_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 25, 26, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_PRE_OVERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreOverServe, VB_SMGT1Exit_PreOverServe, TutServe_UpdatePreOverServe,
      { 27, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_OVERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 28, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_POST_OVERARM_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Normal_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 29, 30, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_PRE_JUMP_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreJumpServe, VB_SMGT1Exit_PreJumpServe, VB_SMGT1Update_PreServe,
      { 31, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_JUMP_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 32, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_POST_JUMP_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Normal_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 33, 34, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NORMAL_SERVE_FINISHED
    { NULL, NULL, NULL, VB_SMGT1Entry_ServeFinished, VB_SMGT1Exit_ServeFinished, NULL,
      { 51, 56, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_INTRO
    { NULL, NULL, NULL, VB_SMGT1Entry_Intro, VB_SMGT1Exit_Intro, NULL,
      { 36, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_PRE_UNDERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreUnderServe, VB_SMGT1Exit_PreUnderServe, VB_SMGT1Update_PreServe,
      { 37, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_UNDERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 38, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_POST_UNDERARM_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Hard_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 39, 40, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_PRE_OVERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreOverServe, VB_SMGT1Exit_PreOverServe, VB_SMGT1Update_PreServe,
      { 41, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_OVERARM_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 42, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_POST_OVERARM_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Hard_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 43, 44, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_PRE_JUMP_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_PreJumpServe, VB_SMGT1Exit_PreJumpServe, VB_SMGT1Update_PreServe,
      { 45, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_JUMP_SERVE
    { NULL, NULL, NULL, VB_SMGT1Entry_Serve, VB_SMGT1Exit_Serve, VB_SMGT1Update_Serve,
      { 46, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_POST_JUMP_SERVE_WAIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Hard_PostServeWait, VB_SMGT1Exit_PostServeWait, NULL,
      { 47, 48, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_HARD_SERVE_FINISHED
    { NULL, NULL, NULL, VB_SMGT1Entry_ServeFinished, VB_SMGT1Exit_ServeFinished, NULL,
      { 49, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_QUIT
    { NULL, NULL, NULL, VB_SMGT1Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_SAVE
    { NULL, NULL, NULL, Tutorial_EnterSave, NULL, NULL,
      { 52, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_AFTER_SAVE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { 55, FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_END
    { NULL, NULL, NULL, TutServe_EnterEnd, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_SERVE_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutServeFsm = {
    g_tutServeStates - GSTATE_TUT_SERVE_EASY_INTRO,
    g_tutServeTransitions,
    TutServe_UpdateState,
    g_tutServeGlobalTransitions,
    GSTATE_TUT_SERVE_EASY_INTRO,
    GSTATE_TUT_SERVE_NULL
};

sTutServe g_tutServe;

/* Sets up the tutorial: player 0 alone on the court, the machine of the players (g_plTutServeMode), the ball
   and the zone. The machine of the tutorial waits in GSTATE_TUT_SERVE_EASY_REST for TutServe_Restart(). */
static void TutServe_Init(void) {
    u32 i;

    memset(&g_tutServe, 0, sizeof(g_tutServe));
    Zone_Init(&g_tutServe.zone);
    g_tutServe.startTime = g_game.time;
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutServeMode;
        g_plTutServeMode.init(&g_players[i]);
        TutServe_PlacePlayer(i);
    }
    TutServe_Reset();
    Marks_InitTarget();
    g_ballInPlay = 0;
    g_match.servingTeam = 0;
    VB_BallDisableAll();
    g_balls[g_ballInPlay].flags |= BALL_ENABLED;
    Ball_ClearArrows();
    g_balls[g_ballInPlay].arrowId = 0;
    Marks_EnableArrow(0);
    Marks_DisableArrow(1);
    Player_SetPresent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Wipe_Reset();
}

static void TutServe_SetState(u32 state) {
    Fsm_SetState(state, g_tutServe.fsm, &g_tutServe.state, FALSE);
}

static void TutServe_Reset(void) {
    g_tutServe.fsm = &g_tutServeFsm;
    g_tutServe.state = GSTATE_TUT_SERVE_NULL;
    TutServe_SetState(GSTATE_TUT_SERVE_EASY_REST);
}

/* Starts the level that was chosen (g_tutorialLevel, in subgame.c): the basic tutorial, the advanced one, or
   else the third. */
static void TutServe_Restart(void) {
    if (Tutorial_IsBasic()) {
        TutServe_SetState(GSTATE_TUT_SERVE_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        TutServe_SetState(GSTATE_TUT_SERVE_NORMAL_INTRO);
    } else {
        TutServe_SetState(GSTATE_TUT_SERVE_HARD_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutServe_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutServe.fsm;
        state = &g_tutServe.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

/* Runs in each step, whatever the state is, and changes nothing: the result of the division is not used. */
static void TutServe_UpdateState(void) {
    u32 seconds;

    // MATCH-PENDING: the dividend is a guess, and the bytes do not decide it: only the check for a division
    // by zero is left. What they fix is an integer divided by 1000, for `/` or `%`. These match too:
    // g_game.systemTime, g_game.time + 500, the time since startTime, judgeTime or startPauseTime, a signed
    // dividend, and even a count, as serveNo. TutMove and NerdSmash show (timeLeft + 500) / 1000, but this
    // tutorial has no time left.
    // The prototype (gVBStateMachGameTut1StateMachineFn1) has the same bytes, and shows a little more. It has
    // a block, so it declares a local (not an array: there is no frame), as its empty twins in the other
    // tutorials do. It takes no more labels than they do: there was no if, no `?:`, no u32 turned into f32,
    // and no inline, which leaves out Timer_GetTime(). The division is four lines below the opening brace,
    // and the closing one 43 lines below the division, with no code and no string between them: the text that
    // showed the result was not compiled. The result was in a local: `(void)(x / 1000)` leaves no check.
    // guess: the seconds since startTime. Nothing reads startTime, serveNo, numGood or startPauseTime, as if
    // that text had been their only use. TutAttack and TutSpike do not read their startTime either, and have
    // no division, but their functions lost 25 and 18 lines in the same way.
    seconds = g_game.time / 1000;
}

/* The menu of the pause: PAUSE_MENU_TRAINING in the lessons (from GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE to
   ..._EASY_POST_JUMP_SERVE_WAIT, and the same ones of ..._NORMAL in the advanced tutorial) and in
   GSTATE_TUT_SERVE_EASY_REST, where START opens it, and PAUSE_MENU_TRAINING_OVER, which opens by itself, in
   GSTATE_TUT_SERVE_END. PAUSE_MENU_NONE otherwise, and in the lessons of the third level
   (GSTATE_TUT_SERVE_HARD_...). */
static int TutServe_GetPauseMenu(void) {
    switch (g_tutServe.state) {
        case GSTATE_TUT_SERVE_EASY_PRE_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_POST_UNDERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_EASY_POST_OVERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_EASY_PRE_JUMP_SERVE:
        case GSTATE_TUT_SERVE_EASY_JUMP_SERVE:
        case GSTATE_TUT_SERVE_EASY_POST_JUMP_SERVE_WAIT:
        case GSTATE_TUT_SERVE_EASY_REST:
        case GSTATE_TUT_SERVE_NORMAL_PRE_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_UNDERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_POST_UNDERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_NORMAL_PRE_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_OVERARM_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_POST_OVERARM_SERVE_WAIT:
        case GSTATE_TUT_SERVE_NORMAL_PRE_JUMP_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_JUMP_SERVE:
        case GSTATE_TUT_SERVE_NORMAL_POST_JUMP_SERVE_WAIT:
            return PAUSE_MENU_TRAINING;
        case GSTATE_TUT_SERVE_END:
            return PAUSE_MENU_TRAINING_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_TUT_SERVE_IDLE_WITH_BALL, without moving him. */
void TutServe_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_SERVE_IDLE_WITH_BALL);
}

/* Puts a player where the game starts. */
static void TutServe_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetServePosition(player, &position);
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_STAND_BALLCENTRE, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_SERVE_IDLE_WITH_BALL);
}

/* Judges the shot against the court. (prototype name) */
static void VB_SMGT1Entry_Easy_EvaluateResult(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    f32 x = ball->landing.x;
    f32 z = ball->landing.y;

    if (VB_Plyr_IsPlyrOnWestSide(&g_players[0])) {
        x = -x;
    }
    g_tutServe.result = RALLY_IN;
    if (z < -g_court.z || z > g_court.z) {
        g_tutServe.result = RALLY_OUT;
    }
    if (x > g_court.x) {
        g_tutServe.result = RALLY_OUT;
    }
    if (x < 0.0f) {
        g_tutServe.result = RALLY_OUT;
    }
    if (ball->flags & BALL_NET_CROSS_ERROR) {
        if (ball->flags & BALL_UNDER_NET) {
            g_tutServe.result = RALLY_BALL_UNDER_NET;
        } else {
            g_tutServe.result = RALLY_BALL_WIDE_NET;
        }
    }
    if (g_tutServe.result == RALLY_IN) {
        g_tutServe.numGood++;
    }
}

/* Judges the shot against the target. (prototype name) */
static void VB_SMGT1EvaluateResultWithTarget(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    sZone *zone = &g_tutServe.zone;
    f32 x = ball->landing.x;
    f32 z = ball->landing.y;

    g_tutServe.result = RALLY_IN;
    if (z < zone->position.z - zone->width * 0.5f
        || z > zone->position.z + zone->width * 0.5f) {
        g_tutServe.result = RALLY_OUT;
    }
    if (x > zone->position.x + zone->length * 0.5f) {
        g_tutServe.result = RALLY_OUT;
    }
    if (x < zone->position.x - zone->length * 0.5f) {
        g_tutServe.result = RALLY_OUT;
    }
    if (ball->flags & BALL_NET_CROSS_ERROR) {
        if (ball->flags & BALL_UNDER_NET) {
            g_tutServe.result = RALLY_BALL_UNDER_NET;
        } else {
            g_tutServe.result = RALLY_BALL_WIDE_NET;
        }
    }
    if (g_tutServe.result == RALLY_IN) {
        g_tutServe.numGood++;
    }
}

/* Enters the introduction of the serve tutorial. (prototype name) */
static void VB_SMGT1Entry_Intro(void) {
    Wipe_Reset();
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    Controls_ClearAll();
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Fx_Set(FX_FLYBY);
    VB_Hud_Clear(FALSE);
    gDrawChars = FALSE;
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Hud_SetVenueText(TEXT_SERVING);
    Hud_Show(HUD_VENUE);
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_SERVE_IDLE_WITH_BALL);
    Hud_Show(HUD_CONTINUE);
    if (Tutorial_IsBasic()) {
        Hud_ShowDemoText(TEXT_TUT_SERVE_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        sVec3 position = { -4.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutServe.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        Hud_ShowDemoText(TEXT_TUT_SERVE_NORMAL_INTRO);
    } else {
        sVec3 position = { -7.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutServe.zone, ZONE_1_BY_8, ZONE_PLAIN, &position);
        Hud_ShowDemoText(TEXT_TUT_SERVE_HARD_INTRO);
    }
}

static void TutServe_HideVenue(void) {
    Hud_Hide(HUD_VENUE);
}

/* Starts the demonstration of the basic tutorial: puts player 0 in place to choose a serve, asks for the
   recorded demonstration (REPLAY_SHOW_TUTORIAL) and sets both random seeds to 0. It leaves the time running,
   and so the next state follows in the same step. (prototype name) */
static void VB_SMGT1Entry_Easy_Demo1Start(void) {
    Hud_Show(HUD_DEMO);
    gDrawChars = TRUE;
    Cameras_SetManual(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutServe_PlacePlayer(0);
    g_tutServe.startTime = g_game.time;
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_SERVE_CHOOSE);
    g_tutServe.startPauseTime = g_game.systemTime;
    g_game.timeScale = 1.0f;
    g_replays.flags |= REPLAY_SHOW_TUTORIAL;
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
}

/* Says which serves there are, at the start of the demonstration, and pauses it. (prototype name) */
static void VB_SMGT1Entry_Easy_Demo1Move(void) {
    Hud_ShowText(TEXT_TUT_SERVE_EASY_DEMO_1_MOVE);
    Hud_Show(HUD_CONTINUE);
    VB_SMGT1_PauseDemo();
}

/* Explains the target in the demonstration and pauses it. (prototype name) */
static void VB_SMGT1Entry_Easy_Demo1Target(void) {
    Hud_ShowText(TEXT_TUT_SERVE_EASY_DEMO_1_TARGET);
    Hud_Show(HUD_CONTINUE);
    VB_SMGT1_PauseDemo();
}

/* Explains the aftertouch in the demonstration and pauses it. (prototype name) */
static void VB_SMGT1Entry_Easy_Demo1AfterTouch(void) {
    Hud_ShowText(TEXT_TUT_SERVE_EASY_DEMO_1_AFTER_TOUCH);
    Hud_Show(HUD_CONTINUE);
    VB_SMGT1_PauseDemo();
}

/* Explains the contact in the demonstration and pauses it. (prototype name) */
static void VB_SMGT1Entry_Easy_Demo1Contact(void) {
    Hud_ShowText(TEXT_TUT_SERVE_EASY_DEMO_1_CONTACT);
    Hud_Show(HUD_CONTINUE);
    VB_SMGT1_PauseDemo();
}

/* Pauses the demonstration, with the background blurred. (prototype name) */
static void VB_SMGT1_PauseDemo(void) {
    Fx_Set(FX_BLURBACK);
    g_tutServe.startPauseTime = g_game.systemTime;
    g_game.timeScale = 0.0f;
}

/* Ends the demonstration, the only one here, and tells the player that it is his turn. (prototype name) */
static void VB_SMGT1Entry_Easy_Demo2Finish(void) {
    g_tutServe.judgeTime = g_game.time;
    g_tutServe.failed = FALSE;
    Hud_ShowText(TEXT_TUT_SERVE_EASY_YOUR_TURN);
    Hud_Show(HUD_CONTINUE);
    Hud_Hide(HUD_DEMO);
}

/* Places the player for the serve, with the time stopped. (prototype name) */
static void VB_SMGT1Entry_PreServe(void) {
    gDrawChars = TRUE;
    Cameras_SetManual(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    TutServe_PlacePlayer(0);
    g_tutServe.startTime = g_game.time;
    g_tutServe.startPauseTime = g_game.systemTime;
    g_game.timeScale = 0.0f;
}

/* Places the player and explains the underarm serve. (prototype name) */
static void VB_SMGT1Entry_PreUnderServe(void) {
    VB_SMGT1Entry_PreServe();
    Hud_HideTutorialButtons();
    if (Tutorial_IsBasic()) {
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_EASY_UNDERARM_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_EASY_UNDERARM);
        }
    } else if (Tutorial_IsAdvanced()) {
        sVec3 position = { -4.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutServe.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_NORMAL_UNDERARM_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_NORMAL_UNDERARM);
        }
    } else {
        sVec3 position = { -4.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutServe.zone, ZONE_1_BY_8, ZONE_PLAIN, &position);
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_HARD_UNDERARM_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_HARD_UNDERARM);
        }
    }
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* Places the player and explains the overarm serve. (prototype name) */
static void VB_SMGT1Entry_PreOverServe(void) {
    VB_SMGT1Entry_PreServe();
    Hud_HideTutorialButtons();
    if (Tutorial_IsBasic()) {
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_EASY_OVERARM_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_EASY_OVERARM);
        }
    } else if (Tutorial_IsAdvanced()) {
        sVec3 position = { -5.0f, 0.2f, -2.0f };

        Zone_Place(&g_tutServe.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_NORMAL_OVERARM_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_NORMAL_OVERARM);
        }
    } else {
        sVec3 position = { -4.0f, 0.2f, 1.5f };

        Zone_Place(&g_tutServe.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_HARD_OVERARM_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_HARD_OVERARM);
        }
    }
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Places the player and explains the jump serve. (prototype name) */
static void VB_SMGT1Entry_PreJumpServe(void) {
    VB_SMGT1Entry_PreServe();
    Hud_HideTutorialButtons();
    if (Tutorial_IsBasic()) {
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_EASY_JUMP_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_EASY_JUMP);
        }
    } else if (Tutorial_IsAdvanced()) {
        sVec3 position = { -3.0f, 0.2f, 2.0f };

        Zone_Place(&g_tutServe.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_NORMAL_JUMP_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_NORMAL_JUMP);
        }
    } else {
        sVec3 position = { 0.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutServe.zone, ZONE_1_BY_8, ZONE_PLAIN, &position);
        if (g_tutServe.failed) {
            Hud_ShowText(TEXT_TUT_SERVE_HARD_JUMP_FAIL);
        } else {
            Hud_ShowText(TEXT_TUT_SERVE_HARD_JUMP);
        }
    }
    Hud_Show(HUD_CONTINUE);
    Fx_Set(FX_BLURBACK);
}

/* A serve of the training starts: its time is kept, here on the clock of sGame.systemTime, and it is counted.
   Nothing reads either. (prototype name) */
static void VB_SMGT1Entry_Serve(void) {
    g_tutServe.startTime = g_game.systemTime;
    g_tutServe.serveNo++;
}

/* Judges the serve and shows the result. (prototype name) */
static void VB_SMGT1Entry_Easy_PostServeWait(void) {
    g_tutServe.judgeTime = g_game.time;
    g_tutServe.failed = TRUE;
    VB_SMGT1Entry_Easy_EvaluateResult();
    switch (g_tutServe.result) {
        case RALLY_OUT:
        case RALLY_BALL_UNDER_NET:
        case RALLY_BALL_WIDE_NET:
            Hud_Show(HUD_TUT_FAILED);
            break;
        case RALLY_IN:
            Hud_Show(HUD_TUT_OK);
            g_tutServe.failed = FALSE;
            break;
        case RALLY_TOUCHED:
            Hud_Show(HUD_TUT_FAILED);
            break;
    }
}

/* Judges the serve against the target and shows the result. (prototype name) */
static void VB_SMGT1Entry_Normal_PostServeWait(void) {
    sZone *zone = &g_tutServe.zone;

    g_tutServe.judgeTime = g_game.time;
    g_tutServe.failed = TRUE;
    VB_SMGT1EvaluateResultWithTarget();
    switch (g_tutServe.result) {
        case RALLY_OUT:
        case RALLY_BALL_UNDER_NET:
        case RALLY_BALL_WIDE_NET:
            Hud_Show(HUD_TUT_FAILED);
            break;
        case RALLY_IN:
            Hud_Show(HUD_TUT_OK);
            g_tutServe.failed = FALSE;
            Zone_Place(zone, zone->kind, ZONE_LIT, &zone->position);
            break;
        case RALLY_TOUCHED:
            Hud_Show(HUD_TUT_FAILED);
            break;
    }
}

/* Judges the serve against the target and shows the result, as VB_SMGT1Entry_Normal_PostServeWait() does, in
   the third level. (prototype name) */
static void VB_SMGT1Entry_Hard_PostServeWait(void) {
    sZone *zone = &g_tutServe.zone;

    g_tutServe.judgeTime = g_game.time;
    g_tutServe.failed = TRUE;
    VB_SMGT1EvaluateResultWithTarget();
    switch (g_tutServe.result) {
        case RALLY_OUT:
        case RALLY_BALL_UNDER_NET:
        case RALLY_BALL_WIDE_NET:
            Hud_Show(HUD_TUT_FAILED);
            break;
        case RALLY_IN:
            Hud_Show(HUD_TUT_OK);
            g_tutServe.failed = FALSE;
            Zone_Place(zone, zone->kind, ZONE_LIT, &zone->position);
            break;
        case RALLY_TOUCHED:
            Hud_Show(HUD_TUT_FAILED);
            break;
    }
}

/* The serve training is passed: notes it in the profile, and shows what that unlocks or, if nothing, the
   congratulations. (prototype name) */
static void VB_SMGT1Entry_ServeFinished(void) {
    Hud_HideTutorial();
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_SERVE);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
}

/* Leaves the tutorial. No transition that a state tests leads here. (prototype name) */
static void VB_SMGT1Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

/* Leaves the introduction: hides its text and starts the music of the court. (prototype name) */
static void VB_SMGT1Exit_Intro(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_HideTutorial();
    Fx_Set(FX_NORMAL);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
}

static void TutServe_LeaveVenue(void) {
    VB_Game_EnableReplays();
    Hud_HideTutorial();
}

/* Hides the texts and sets the normal speed, though this step shows none and has not stopped the time.
   (prototype name) */
static void VB_SMGT1Exit_Demo1Start(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_HideTutorial();
    g_game.timeScale = 1.0f;
}

/* Hides the text of this step and sets the normal speed, if VB_SMGT1UpdateTimeRate() has not done it on
   CROSS. (prototype name) */
static void VB_SMGT1Exit_Demo1Move(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_HideTutorial();
    g_game.timeScale = 1.0f;
}

/* Hides the text of this step and sets the normal speed, if VB_SMGT1UpdateTimeRate() has not done it on
   CROSS. (prototype name) */
static void VB_SMGT1Exit_Demo1Target(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_HideTutorial();
    g_game.timeScale = 1.0f;
}

/* Hides the text of this step, the last one, and sets the normal speed, if VB_SMGT1UpdateTimeRate() has not
   done it on CROSS. (prototype name) */
static void VB_SMGT1Exit_Demo1Contact(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_HideTutorial();
    g_game.timeScale = 1.0f;
}

/* Hides the text of this step and sets the normal speed, if VB_SMGT1UpdateTimeRate() has not done it on
   CROSS. (prototype name) */
static void VB_SMGT1Exit_Demo1AfterTouch(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_HideTutorial();
    g_game.timeScale = 1.0f;
}

/* Leaves the demonstration and stops its replay. (prototype name) */
static void VB_SMGT1Exit_Demo2Finish(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Replay_Stop();
}

/* Leaves the explanation of a serve: hides the text, lets the time run and puts the player back in place, to
   choose his serve. (prototype name) */
static void VB_SMGT1Exit_PreServe(void) {
    sPlayer *player = &g_players[0];

    g_game.timeScale = 1.0f;
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitPlayerRelease();
    TutServe_ResetPlayer(0);
    TutServe_PlacePlayer(0);
    g_game.playerMode->reset(player, PSTATE_TUT_SERVE_CHOOSE);
    Hud_HideTutorial();
}

/* Leaves the explanation and shows the TRIANGLE button. (prototype name) */
static void VB_SMGT1Exit_PreUnderServe(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    VB_SMGT1Exit_PreServe();
    Hud_HideTutorial();
    Hud_Show(HUD_TUT_TRIANGLE);
}

/* Leaves the explanation and shows the CROSS button. (prototype name) */
static void VB_SMGT1Exit_PreOverServe(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    VB_SMGT1Exit_PreServe();
    Hud_HideTutorial();
    Hud_Show(HUD_TUT_CROSS);
}

/* Leaves the explanation and shows the SQUARE button. (prototype name) */
static void VB_SMGT1Exit_PreJumpServe(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    VB_SMGT1Exit_PreServe();
    Hud_HideTutorial();
    Hud_Show(HUD_TUT_SQUARE);
}

/* Waits for CROSS to be released and hides the text. (prototype name) */
static void VB_SMGT1Exit_Serve(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the result of a serve and waits for CROSS to be released. (prototype name) */
static void VB_SMGT1Exit_PostServeWait(void) {
    Hud_HideTutorial();
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Waits for CROSS to be released and hides the text and the unlocked sign. (prototype name) */
static void VB_SMGT1Exit_ServeFinished(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Hud_Hide(HUD_UNLOCKED);
}

static void TutServe_EnterEnd(void) {
    gUnlockQueueLength = 0;
}

/* Keeps the input clear. (prototype name) */
static void VB_SMGT1Update_Intro(void) {
    Controls_ClearPlayer(0);
}

/* Update of the text before the overarm serve (GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE and
   ..._NORMAL_PRE_OVERARM_SERVE): when CROSS is let go after a fresh press, hides the text and puts the time
   back to normal speed, which ends the state. guess: it waits for that because CROSS is also the button of
   this serve. (invented name) */
static void TutServe_UpdatePreOverServe(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        g_game.timeScale = 1.0f;
        Hud_HideTutorial();
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
}

/* On CROSS, hides the text and lets the time run, which ends the state. (prototype name) */
static void VB_SMGT1Update_PreServe(void) {
    VB_SMGT1UpdateTimeRate();
}

/* Hides the buttons once the player has begun to serve. (prototype name) */
static void VB_SMGT1Update_Serve(void) {
    if (g_players[0].state >= PSTATE_TUT_SERVE_TOSS) {
        Hud_HideTutorialButtons();
    }
}

/* Keeps the input clear. No state uses it. (prototype name) */
void VB_SMGT1Update_Demo(void) {
    Controls_ClearPlayer(0);
}

/* On CROSS, hides the text and lets the time run. (prototype name) */
static void VB_SMGT1Update_Demo1Start(void) {
    VB_SMGT1UpdateTimeRate();
}

/* On CROSS, hides the text and lets the time run. (prototype name) */
static void VB_SMGT1Update_Demo1Move(void) {
    VB_SMGT1UpdateTimeRate();
}

/* On CROSS, hides the text and lets the time run. (prototype name) */
static void VB_SMGT1Update_Demo1Target(void) {
    VB_SMGT1UpdateTimeRate();
}

/* On CROSS, hides the text and lets the time run. (prototype name) */
static void VB_SMGT1Update_Demo1AfterTouch(void) {
    VB_SMGT1UpdateTimeRate();
}

/* On CROSS, hides the text and lets the time run. (prototype name) */
static void VB_SMGT1Update_Demo1Contact(void) {
    VB_SMGT1UpdateTimeRate();
}

/* On CROSS, puts the time back to normal speed and hides the text. (prototype name) */
static void VB_SMGT1UpdateTimeRate(void) {
    sGame *game = &g_game;

    if (Controls_AnyPressed(BUTTON_CROSS)) {
        if (game->timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            game->timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
}

/* Waits for CROSS, with the menu sound. (prototype name) */
static int VB_SMGT1TransTest_IntroDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Waits for CROSS, with the menu sound. (prototype name) */
static int VB_SMGT1TransTest_DemoDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Is the time running? VB_SMGT1Entry_Easy_Demo1Start() has set it going, so that this is true at once.
   (prototype name) */
static int VB_SMGT1TransTest_Demo1StartDone(void) {
    if (g_game.timeScale != 0.0f) {
        return TRUE;
    }
    return FALSE;
}

/* Has the demonstrator chosen his serve? (prototype name) */
static int VB_SMGT1TransTest_Demo1MoveDone(void) {
    return g_players[0].state == PSTATE_TUT_SERVE_TOSS;
}

/* Has the demonstrator thrown the ball up? (prototype name) */
static int VB_SMGT1TransTest_Demo1TargetDone(void) {
    return g_players[0].state == PSTATE_TUT_SERVE_HIT;
}

/* Has the demonstrator hit the ball? (prototype name) */
static int VB_SMGT1TransTest_Demo1AfterTouchDone(void) {
    return g_players[0].state == PSTATE_TUT_SERVE_IDLE;
}

/* Is the ball that the demonstrator served dead? (prototype name) */
static int VB_SMGT1TransTest_Demo1ContactDone(void) {
    return g_players[0].state == PSTATE_TUT_SERVE_COMPLETE;
}

/* Has CROSS closed the text before the overarm serve of the basic tutorial
   (GSTATE_TUT_SERVE_EASY_PRE_OVERARM_SERVE)? The time then runs at normal speed. The same test as
   VB_SMGT1TransTest_PreServeDone(), which serves the other texts. (invented name) */
static int TutServe_IsPreOverServeDone(void) {
    return g_game.timeScale == 1.0f;
}

/* Has CROSS closed the text before a serve? The time then runs at normal speed. (prototype name; there it
   also has the place of TutServe_IsPreOverServeDone() in the table) */
static int VB_SMGT1TransTest_PreServeDone(void) {
    return g_game.timeScale == 1.0f;
}

/* Is the serve over, and the ball dead? (prototype name) */
static int VB_SMGT1TransTest_ServeDone(void) {
    if (g_players[0].state == PSTATE_TUT_SERVE_COMPLETE) {
        return PlCond_IsBallDead();
    }
    return FALSE;
}

/* Has the result been shown long enough? (prototype name) */
static int VB_SMGT1_PostServeFinished(void) {
    u32 elapsed = g_game.time - g_tutServe.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has a good serve been shown long enough? It also ends the last text of the demonstration, whose entry
   clears g_tutServe.failed. (prototype name) */
static int VB_SMGT1TransTest_PostServeFinishedGood(void) {
    if (!g_tutServe.failed) {
        return VB_SMGT1_PostServeFinished();
    }
    return FALSE;
}

/* Has a bad serve been shown long enough? (prototype name) */
static int VB_SMGT1TransTest_PostServeFinishedBad(void) {
    if (g_tutServe.failed) {
        return VB_SMGT1_PostServeFinished();
    }
    return FALSE;
}

/* Has CROSS been pressed to try again? (prototype name) */
static int VB_SMGT1TransTest_Restart(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

static int TutServe_IsVenueGone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Has START been pressed? No state tests it. (prototype name) */
static int VB_SMGT1TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
