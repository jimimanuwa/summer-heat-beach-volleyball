// tutattack.c -- flow of the tutorial on attacking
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
#include "plhit.h"
#include "plstate.h"
#include "random.h"
#include "replay.h"
#include "snd.h"
#include "sound.h"
#include "team.h"
#include "vec.h"

#define MENU_BANK           0               // of sounds
#define SHOT_TIME           249             // from the launch of the ball, in milliseconds
#define RESULT_TIME         2500            // how long a result is shown, in milliseconds

static void TutAttack_Init(void);
static void TutAttack_Update(void);
static void TutAttack_Reset(void);
static void TutAttack_Restart(void);
static int  TutAttack_GetPauseMenu(void);
static void TutAttack_PlacePlayer(u8 index);
static int  VB_SMGT5TransTest_IntroDone(void);
static int  VB_SMGT5TransTest_PrePowerDone(void);
static int  VB_SMGT5TransTest_PowerDone(void);
static int  VB_SMGT5TransTest_PostPowerDoneGood(void);
static int  VB_SMGT5TransTest_PostPowerDoneBad(void);
static int  VB_SMGT5TransTest_PrePosnDone(void);
static int  VB_SMGT5TransTest_PosnDone(void);
static int  VB_SMGT5TransTest_PostPosnDoneGood(void);
static int  VB_SMGT5TransTest_PostPosnDoneBad(void);
static int  VB_SMGT5TransTest_PreFeintDone(void);
static int  VB_SMGT5TransTest_FeintDone(void);
static int  VB_SMGT5TransTest_PostFeintDoneGood(void);
static int  VB_SMGT5TransTest_PostFeintDoneBad(void);
static int  VB_SMGT5TransTest_DemoIntroDone(void);
static int  VB_SMGT5TransTest_Demo1TargetDone(void);
static int  VB_SMGT5TransTest_Demo1PowerDone(void);
static int  VB_SMGT5TransTest_Demo1AimDone(void);
static int  VB_SMGT5TransTest_Demo1ReleaseDone(void);
static int  VB_SMGT5TransTest_DemoFinishDone(void);
static int  VB_SMGT5TransTest_Quit(void);
static int  TutAttack_IsVenueGone(void);
static void TutAttack_EnterIntro(void);
static void VB_SMGT5Exit_Intro(void);
static void TutAttack_HideVenue(void);
static void TutAttack_LeaveVenue(void);
static void TutAttack_EnterDemo(void);
static void VB_SMGT5Exit_DemoIntro(void);
static void TutAttack_UpdateDemo(void);
static void VB_SMGT5Entry_Demo1Target(void);
static void VB_SMGT5Exit_Demo1Target(void);
static void VB_SMGT5Entry_Demo1Power(void);
static void VB_SMGT5Exit_Demo1Power(void);
static void VB_SMGT5Entry_Demo1Aim(void);
static void VB_SMGT5Exit_Demo1Aim(void);
static void VB_SMGT5Entry_Demo1Release(void);
static void VB_SMGT5Exit_Demo1Release(void);
static void VB_SMGT5Entry_DemoFinish(void);
static void VB_SMGT5Exit_DemoFinish(void);
static void TutAttack_UpdateDemoFinish(void);
static void VB_SMGT5Entry_PrePower(void);
static void VB_SMGT5Exit_PrePower(void);
static void VB_SMGT5Entry_Power(void);
static void VB_SMGT5Exit_Power(void);
static void TutAttack_UpdateShot(void);
static void VB_SMGT5Entry_PostPowerWait(void);
static void VB_SMGT5Exit_PostPowerWait(void);
static void VB_SMGT5TransTest_PostPowerUpdate(void);
static void VB_SMGT5Entry_PrePosn(void);
static void VB_SMGT5Exit_PrePosn(void);
static void VB_SMGT5Entry_Posn(void);
static void VB_SMGT5Exit_Posn(void);
static void VB_SMGT5Entry_PostPosnWait(void);
static void VB_SMGT5Exit_PostPosnWait(void);
static void VB_SMGT5Entry_PreFeint(void);
static void VB_SMGT5Exit_PreFeint(void);
static void VB_SMGT5Entry_Feint(void);
static void VB_SMGT5Exit_Feint(void);
static void VB_SMGT5Entry_PostFeintWait(void);
static void VB_SMGT5Exit_PostFeintWait(void);
static void TutAttack_EnterPassed(void);
static void TutAttack_LeavePassed(void);
static void TutAttack_ClearControls(void);
static void VB_SMGT5Entry_Quit(void);
static void TutAttack_EnterEnd(void);
static void TutAttack_UpdateState(void);

u32 gVB_SMGT5_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_tutAttackMode = {
    TutAttack_Init,
    TutAttack_Update,
    TutAttack_Reset,
    TutAttack_Restart,
    TutAttack_GetPauseMenu,
    0
};

sVec3 g_tutAttackBallPosition = { 4.0f, 2.0f, 5.0f };

char g_tutAttackName[40] = "NULL";

// Two for each step of the advanced tutorial
static sVec3 s_tutAttackOpponents[] = {
    { -4.0f, 0.0f, -2.0f },
    { -4.0f, 0.0f, 2.0f },
    { -4.0f, 0.0f, -0.75f },
    { -4.0f, 0.0f, 0.75f },
    { -7.0f, 0.0f, -3.0f },
    { -0.75f, 0.0f, 0.25f }
};

sFsmTransition g_tutAttackTransitions[] = {
    /*  0 */ { VB_SMGT5TransTest_IntroDone, GSTATE_TUT_ATTACK_EASY_HIDE_VENUE },
    /*  1 */ { NULL, GSTATE_TUT_ATTACK_NULL },    // no state uses it
    /*  2 */ { NULL, GSTATE_TUT_ATTACK_NULL },    // no state uses it
    /*  3 */ { NULL, GSTATE_TUT_ATTACK_NULL },    // no state uses it
    /*  4 */ { NULL, GSTATE_TUT_ATTACK_NULL },    // no state uses it
    /*  5 */ { VB_SMGT5TransTest_PrePowerDone, GSTATE_TUT_ATTACK_EASY_POWER },
    /*  6 */ { VB_SMGT5TransTest_PowerDone, GSTATE_TUT_ATTACK_EASY_POST_POWER_WAIT },
    /*  7 */ { VB_SMGT5TransTest_PostPowerDoneGood, GSTATE_TUT_ATTACK_EASY_PRE_POSN },
    /*  8 */ { VB_SMGT5TransTest_PostPowerDoneBad, GSTATE_TUT_ATTACK_EASY_PRE_POWER },
    /*  9 */ { VB_SMGT5TransTest_PrePosnDone, GSTATE_TUT_ATTACK_EASY_POSN },
    /* 10 */ { VB_SMGT5TransTest_PosnDone, GSTATE_TUT_ATTACK_EASY_POST_POSN_WAIT },
    /* 11 */ { VB_SMGT5TransTest_PostPosnDoneGood, GSTATE_TUT_ATTACK_EASY_PRE_FEINT },
    /* 12 */ { VB_SMGT5TransTest_PostPosnDoneBad, GSTATE_TUT_ATTACK_EASY_PRE_POSN },
    /* 13 */ { VB_SMGT5TransTest_PreFeintDone, GSTATE_TUT_ATTACK_EASY_FEINT },
    /* 14 */ { VB_SMGT5TransTest_FeintDone, GSTATE_TUT_ATTACK_EASY_POST_FEINT_WAIT },
    /* 15 */ { VB_SMGT5TransTest_PostFeintDoneGood, GSTATE_TUT_ATTACK_EASY_COMPLETE },
    /* 16 */ { VB_SMGT5TransTest_PostFeintDoneBad, GSTATE_TUT_ATTACK_EASY_PRE_FEINT },
    /* 17 */ { VB_SMGT5TransTest_DemoIntroDone, GSTATE_TUT_ATTACK_EASY_DEMO_1_TARGET },
    /* 18 */ { VB_SMGT5TransTest_Demo1TargetDone, GSTATE_TUT_ATTACK_EASY_DEMO_1_POWER },
    /* 19 */ { VB_SMGT5TransTest_Demo1PowerDone, GSTATE_TUT_ATTACK_EASY_DEMO_1_AIM },
    /* 20 */ { VB_SMGT5TransTest_Demo1AimDone, GSTATE_TUT_ATTACK_EASY_DEMO_1_RELEASE },
    /* 21 */ { VB_SMGT5TransTest_Demo1ReleaseDone, GSTATE_TUT_ATTACK_EASY_DEMO_FINISH },
    /* 22 */ { VB_SMGT5TransTest_DemoFinishDone, GSTATE_TUT_ATTACK_EASY_PRE_POWER },
    /* 23 */ { VB_SMGT5TransTest_Quit, GSTATE_TUT_ATTACK_QUIT },    // no state uses it
    /* 24 */ { VB_SMGT5TransTest_IntroDone, GSTATE_TUT_ATTACK_NORMAL_HIDE_VENUE },
    /* 25 */ { VB_SMGT5TransTest_PrePowerDone, GSTATE_TUT_ATTACK_NORMAL_POWER },
    /* 26 */ { VB_SMGT5TransTest_PowerDone, GSTATE_TUT_ATTACK_NORMAL_POST_POWER_WAIT },
    /* 27 */ { VB_SMGT5TransTest_PostPowerDoneGood, GSTATE_TUT_ATTACK_NORMAL_PRE_POSN },
    /* 28 */ { VB_SMGT5TransTest_PostPowerDoneBad, GSTATE_TUT_ATTACK_NORMAL_PRE_POWER },
    /* 29 */ { VB_SMGT5TransTest_PrePosnDone, GSTATE_TUT_ATTACK_NORMAL_POSN },
    /* 30 */ { VB_SMGT5TransTest_PosnDone, GSTATE_TUT_ATTACK_NORMAL_POST_POSN_WAIT },
    /* 31 */ { VB_SMGT5TransTest_PostPosnDoneGood, GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT },
    /* 32 */ { VB_SMGT5TransTest_PostPosnDoneBad, GSTATE_TUT_ATTACK_NORMAL_PRE_POSN },
    /* 33 */ { VB_SMGT5TransTest_PreFeintDone, GSTATE_TUT_ATTACK_NORMAL_FEINT },
    /* 34 */ { VB_SMGT5TransTest_FeintDone, GSTATE_TUT_ATTACK_NORMAL_POST_FEINT_WAIT },
    /* 35 */ { VB_SMGT5TransTest_PostFeintDoneGood, GSTATE_TUT_ATTACK_NORMAL_COMPLETE },
    /* 36 */ { VB_SMGT5TransTest_PostFeintDoneBad, GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT },
    /* 37 */ { Tutorial_IsTimeToSave, GSTATE_TUT_ATTACK_SAVE },
    /* 38 */ { Tutorial_IsSaveDone, GSTATE_TUT_ATTACK_AFTER_SAVE },
    /* 39 */ { TutAttack_IsVenueGone, GSTATE_TUT_ATTACK_EASY_DEMO_1_INTRO },
    /* 40 */ { TutAttack_IsVenueGone, GSTATE_TUT_ATTACK_NORMAL_PRE_POWER },
    /* 41 */ { PlCond_Always, GSTATE_TUT_ATTACK_END },
    /* 42 */ { Tutorial_IsTimeToEnd, GSTATE_TUT_ATTACK_END }
};

u32 g_tutAttackGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_tutAttackStates[] = {
    // GSTATE_TUT_ATTACK_EASY_INTRO
    { NULL, NULL, NULL, TutAttack_EnterIntro, VB_SMGT5Exit_Intro, NULL,
      { 0, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_HIDE_VENUE
    { NULL, NULL, NULL, TutAttack_HideVenue, TutAttack_LeaveVenue, NULL,
      { 39, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_DEMO_1_INTRO
    { NULL, NULL, NULL, TutAttack_EnterDemo, VB_SMGT5Exit_DemoIntro, TutAttack_UpdateDemo,
      { 17, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_DEMO_1_TARGET
    { NULL, NULL, NULL, VB_SMGT5Entry_Demo1Target, VB_SMGT5Exit_Demo1Target, TutAttack_UpdateDemo,
      { 18, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_DEMO_1_POWER
    { NULL, NULL, NULL, VB_SMGT5Entry_Demo1Power, VB_SMGT5Exit_Demo1Power, TutAttack_UpdateDemo,
      { 19, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_DEMO_1_AIM
    { NULL, NULL, NULL, VB_SMGT5Entry_Demo1Aim, VB_SMGT5Exit_Demo1Aim, TutAttack_UpdateDemo,
      { 20, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_DEMO_1_RELEASE
    { NULL, NULL, NULL, VB_SMGT5Entry_Demo1Release, VB_SMGT5Exit_Demo1Release, TutAttack_UpdateDemo,
      { 21, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_DEMO_FINISH
    { NULL, NULL, NULL, VB_SMGT5Entry_DemoFinish, VB_SMGT5Exit_DemoFinish, TutAttack_UpdateDemoFinish,
      { 22, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_PRE_POWER
    { NULL, NULL, NULL, VB_SMGT5Entry_PrePower, VB_SMGT5Exit_PrePower, NULL,
      { 5, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_POWER
    { NULL, NULL, NULL, VB_SMGT5Entry_Power, VB_SMGT5Exit_Power, TutAttack_UpdateShot,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_POST_POWER_WAIT
    { NULL, NULL, NULL, VB_SMGT5Entry_PostPowerWait, VB_SMGT5Exit_PostPowerWait,
      VB_SMGT5TransTest_PostPowerUpdate,
      { 7, 8, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_PRE_POSN
    { NULL, NULL, NULL, VB_SMGT5Entry_PrePosn, VB_SMGT5Exit_PrePosn, NULL,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_POSN
    { NULL, NULL, NULL, VB_SMGT5Entry_Posn, VB_SMGT5Exit_Posn, TutAttack_UpdateShot,
      { 10, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_POST_POSN_WAIT
    { NULL, NULL, NULL, VB_SMGT5Entry_PostPosnWait, VB_SMGT5Exit_PostPosnWait, NULL,
      { 11, 12, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_PRE_FEINT
    { NULL, NULL, NULL, VB_SMGT5Entry_PreFeint, VB_SMGT5Exit_PreFeint, NULL,
      { 13, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_FEINT
    { NULL, NULL, NULL, VB_SMGT5Entry_Feint, VB_SMGT5Exit_Feint, TutAttack_UpdateShot,
      { 14, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_POST_FEINT_WAIT
    { NULL, NULL, NULL, VB_SMGT5Entry_PostFeintWait, VB_SMGT5Exit_PostFeintWait, NULL,
      { 15, 16, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_EASY_COMPLETE
    { NULL, NULL, NULL, TutAttack_EnterPassed, TutAttack_LeavePassed, TutAttack_ClearControls,
      { 37, 42, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_INTRO
    // BUG: the exit handler is missing. GSTATE_TUT_ATTACK_EASY_INTRO has VB_SMGT5Exit_Intro(), which sets
    // MUSIC_LEVEL. Here MUSIC_LOADING goes on in the lessons
    { NULL, NULL, NULL, TutAttack_EnterIntro, NULL, NULL,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_HIDE_VENUE
    { NULL, NULL, NULL, TutAttack_HideVenue, TutAttack_LeaveVenue, NULL,
      { 40, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_DEMO_1_INTRO
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_DEMO_1_TARGET
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_DEMO_1_POWER
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_DEMO_1_AIM
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_DEMO_1_RELEASE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_DEMO_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_PRE_POWER
    { NULL, NULL, NULL, VB_SMGT5Entry_PrePower, VB_SMGT5Exit_PrePower, NULL,
      { 25, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_POWER
    { NULL, NULL, NULL, VB_SMGT5Entry_Power, VB_SMGT5Exit_Power, TutAttack_UpdateShot,
      { 26, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_POST_POWER_WAIT
    { NULL, NULL, NULL, VB_SMGT5Entry_PostPowerWait, VB_SMGT5Exit_PostPowerWait,
      VB_SMGT5TransTest_PostPowerUpdate,
      { 27, 28, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_PRE_POSN
    { NULL, NULL, NULL, VB_SMGT5Entry_PrePosn, VB_SMGT5Exit_PrePosn, NULL,
      { 29, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_POSN
    { NULL, NULL, NULL, VB_SMGT5Entry_Posn, VB_SMGT5Exit_Posn, TutAttack_UpdateShot,
      { 30, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_POST_POSN_WAIT
    { NULL, NULL, NULL, VB_SMGT5Entry_PostPosnWait, VB_SMGT5Exit_PostPosnWait, NULL,
      { 31, 32, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT
    { NULL, NULL, NULL, VB_SMGT5Entry_PreFeint, VB_SMGT5Exit_PreFeint, NULL,
      { 33, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_FEINT
    { NULL, NULL, NULL, VB_SMGT5Entry_Feint, VB_SMGT5Exit_Feint, TutAttack_UpdateShot,
      { 34, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_POST_FEINT_WAIT
    { NULL, NULL, NULL, VB_SMGT5Entry_PostFeintWait, VB_SMGT5Exit_PostFeintWait, NULL,
      { 35, 36, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NORMAL_COMPLETE
    { NULL, NULL, NULL, TutAttack_EnterPassed, TutAttack_LeavePassed, TutAttack_ClearControls,
      { 37, 42, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_INTRO
    { NULL, NULL, NULL, TutAttack_EnterIntro, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_DEMO_1_INTRO
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_DEMO_1_TARGET
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_DEMO_1_POWER
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_DEMO_1_AIM
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_DEMO_1_RELEASE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_DEMO_FINISH
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_PRE_POWER
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_POWER
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_POST_POWER_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_PRE_POSN
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_POSN
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_POST_POSN_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_PRE_FEINT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_FEINT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_POST_FEINT_WAIT
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_HARD_COMPLETE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_QUIT
    { NULL, NULL, NULL, VB_SMGT5Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_SAVE
    { NULL, NULL, NULL, Tutorial_EnterSave, NULL, TutAttack_ClearControls,
      { 38, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_AFTER_SAVE
    { NULL, NULL, NULL, NULL, NULL, TutAttack_ClearControls,
      { 41, FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_END
    { NULL, NULL, NULL, TutAttack_EnterEnd, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_TUT_ATTACK_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_tutAttackFsm = {
    g_tutAttackStates - GSTATE_TUT_ATTACK_EASY_INTRO,
    g_tutAttackTransitions,
    TutAttack_UpdateState,
    g_tutAttackGlobalTransitions,
    GSTATE_TUT_ATTACK_EASY_INTRO,
    GSTATE_TUT_ATTACK_NULL
};

sTutAttack g_tutAttack;

/* Sets up the tutorial: who is on the court (player 0 alone, or with players 1 and 2 as his opponents in the
   advanced one), the machine of the players (g_plTutAttackMode) and the ball. The machine of the tutorial
   waits in GSTATE_TUT_ATTACK_NULL for TutAttack_Restart(). */
static void TutAttack_Init(void) {
    u32 i;

    memset(&g_tutAttack, 0, sizeof(g_tutAttack));
    Zone_Init(&g_tutAttack.zone);
    Zone_Init(&g_tutAttack.otherZone);
    if (Tutorial_IsBasic()) {
        Player_SetPresent(&g_players[0]);
        Player_SetAbsent(&g_players[1]);
        Player_SetAbsent(&g_players[2]);
        Player_SetAbsent(&g_players[3]);
    } else {
        Player_SetPresent(&g_players[0]);
        Player_SetPresent(&g_players[1]);
        Player_SetPresent(&g_players[2]);
        Player_SetAbsent(&g_players[3]);
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plTutAttackMode;
        g_plTutAttackMode.init(&g_players[i]);
        TutAttack_PlacePlayer(i);
    }
    TutAttack_Reset();
    VB_Ball_RegisterNonPlayerHit(&g_balls[0], TRUE);
    g_ballInPlay = 0;
    g_match.servingTeam = 0;
    VB_BallDisableAll();
    g_balls[g_ballInPlay].flags |= BALL_ENABLED;
    Ball_ClearArrows();
    g_balls[g_ballInPlay].arrowId = 0;
    Marks_EnableArrow(0);
    Marks_DisableArrow(1);
    g_tutAttack.launchTime = -1;
    Wipe_Reset();
}

static void TutAttack_SetState(u32 state) {
    Fsm_SetState(state, g_tutAttack.fsm, &g_tutAttack.state, FALSE);
}

static void TutAttack_Reset(void) {
    g_tutAttack.fsm = &g_tutAttackFsm;
    g_tutAttack.state = GSTATE_TUT_ATTACK_NULL;
    TutAttack_SetState(GSTATE_TUT_ATTACK_NULL);
}

/* Starts the level that was chosen (g_tutorialLevel, in subgame.c): the basic tutorial, the advanced one, or
   else the third. */
static void TutAttack_Restart(void) {
    if (Tutorial_IsBasic()) {
        TutAttack_SetState(GSTATE_TUT_ATTACK_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        TutAttack_SetState(GSTATE_TUT_ATTACK_NORMAL_INTRO);
    } else {
        TutAttack_SetState(GSTATE_TUT_ATTACK_HARD_INTRO);
    }
}

/* Runs the machine until it settles in a state. */
static void TutAttack_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_tutAttack.fsm;
        state = &g_tutAttack.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

static void TutAttack_UpdateState(void) {
}

/* The menu of the pause: PAUSE_MENU_TRAINING in the lessons (from GSTATE_TUT_ATTACK_EASY_PRE_POWER to
   ..._EASY_POST_FEINT_WAIT, and from ..._NORMAL_PRE_POWER to ..._NORMAL_POST_FEINT_WAIT in the advanced
   tutorial), where START opens it, and PAUSE_MENU_TRAINING_OVER, which opens by itself, in
   GSTATE_TUT_ATTACK_END. PAUSE_MENU_NONE otherwise. */
static int TutAttack_GetPauseMenu(void) {
    switch (g_tutAttack.state) {
        case GSTATE_TUT_ATTACK_EASY_PRE_POWER:
        case GSTATE_TUT_ATTACK_EASY_POWER:
        case GSTATE_TUT_ATTACK_EASY_POST_POWER_WAIT:
        case GSTATE_TUT_ATTACK_EASY_PRE_POSN:
        case GSTATE_TUT_ATTACK_EASY_POSN:
        case GSTATE_TUT_ATTACK_EASY_POST_POSN_WAIT:
        case GSTATE_TUT_ATTACK_EASY_PRE_FEINT:
        case GSTATE_TUT_ATTACK_EASY_FEINT:
        case GSTATE_TUT_ATTACK_EASY_POST_FEINT_WAIT:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_POWER:
        case GSTATE_TUT_ATTACK_NORMAL_POWER:
        case GSTATE_TUT_ATTACK_NORMAL_POST_POWER_WAIT:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_POSN:
        case GSTATE_TUT_ATTACK_NORMAL_POSN:
        case GSTATE_TUT_ATTACK_NORMAL_POST_POSN_WAIT:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT:
        case GSTATE_TUT_ATTACK_NORMAL_FEINT:
        case GSTATE_TUT_ATTACK_NORMAL_POST_FEINT_WAIT:
            return PAUSE_MENU_TRAINING;
        case GSTATE_TUT_ATTACK_END:
            return PAUSE_MENU_TRAINING_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_TUT_ATTACK_NONE, which clears his action, his input and his script,
   without moving him. Nothing calls it. */
void TutAttack_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_TUT_ATTACK_NONE);
}

/* Where an opponent stands (`index` is 1 or 2), by the state that the tutorial is in. The three lessons have
   two places each; any state but GSTATE_TUT_ATTACK_NORMAL_PRE_POSN and GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT
   gives those of the first lesson. */
static void TutAttack_GetOpponentPosition(u8 index, sVec3 *position) {
    int step = 0;

    switch (g_tutAttack.state) {
        case GSTATE_TUT_ATTACK_NORMAL_INTRO:
        case GSTATE_TUT_ATTACK_NORMAL_PRE_POWER:
            step = 0;
            break;
        case GSTATE_TUT_ATTACK_NORMAL_PRE_POSN:
            step = 1;
            break;
        case GSTATE_TUT_ATTACK_NORMAL_PRE_FEINT:
            step = 2;
            break;
    }
    *position = s_tutAttackOpponents[index - 1 + step * 2];
}

static void TutAttack_GetOpponentFacing(u8 index, sVec2 *facing) {
    facing->x = 1.0f;
    facing->y = 0.0f;
}

/* Puts a player where the game starts. Player 0 is the one who learns. */
static void TutAttack_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    if (index != 0) {
        TutAttack_GetOpponentPosition(index, &position);
        TutAttack_GetOpponentFacing(index, &facing);
    } else {
        Player_GetStartPosition(player, &position);
        Player_GetStartFacing(player, &facing);
    }
    Player_Place(player, ANIM_IDLE_SMOOTHSANDRIGHT, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_TUT_ATTACK_NONE);
}

/* Puts the ball at `position` without speed. */
static void TutAttack_DropBall(sBall *ball, sVec3 *position) {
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

/* Throws the ball from where it is to `target` on the ground, for player 0 to attack with a strength of 1,
   and notes the time in launchTime. The touches of his team start anew. */
static void TutAttack_Launch(sBall *ball, sVec2 *target) {
    Team_ResetTouches(0);
    VB_Ball_FireToGround(ball, &ball->prevVel, target->x, target->y, 7.0f, 0.0f, 0.0f, 1.0f);
    VB_Ball_RegisterNonPlayerHit(ball, FALSE);
    ball->flags |= BALL_PLAYABLE_0 | BALL_PLAYABLE_1 | BALL_PLAYABLE_2;
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, &ball->prevPos);
    Marks_Show(MARKS_ARROWS);
    Hit_SetAttackable(ball, TRUE);
    VB_Ball_ForceBallQuality(ball, &g_players[0], 1.0f);
    g_tutAttack.launchTime = g_game.time;
}

static void TutAttack_Freeze(void) {
    g_game.timeScale = 0.0f;
    Fx_Set(FX_BLURBACK);
}

static void TutAttack_Unfreeze(void) {
    g_game.timeScale = 1.0f;
    Fx_Hide();
}

/* Puts player 0 (and in the advanced tutorial his two opponents) back in place, and the ball, without speed,
   where TutAttack_StartShot() throws it from. Clears `failed`. */
static void TutAttack_PrepareShot(void) {
    g_tutAttack.failed = FALSE;
    TutAttack_PlacePlayer(0);
    if (Tutorial_IsAdvanced()) {
        TutAttack_PlacePlayer(1);
        TutAttack_PlacePlayer(2);
    }
    TutAttack_DropBall(&g_balls[g_players[0].ball], &g_tutAttackBallPosition);
}

/* Does the ball come down in the court after an attack? */
int TutAttack_IsShotGood(void) {
    sBall *ball = &g_balls[g_players[0].ball];
    f32 x = ball->landing.x;
    f32 z = ball->landing.y;
    int good = TRUE;

    if (ball->lastHit != LAST_HIT_SPIKE && ball->lastHit != LAST_HIT_POKE) {
        return FALSE;
    }
    if (VB_Plyr_IsPlyrOnWestSide(&g_players[0])) {
        x = -x;
    }
    if (z < -g_court.z || z > g_court.z) {
        good = FALSE;
    }
    if (x > g_court.x) {
        good = FALSE;
    }
    if (x < 0.0f) {
        good = FALSE;
    }
    if (ball->flags & BALL_NET_CROSS_ERROR) {
        good = FALSE;
    }
    return good;
}

/* Judges the last shot of player 0 by where it comes down, in the zone or not, and puts the verdict in
   g_tutAttack.result. A foul at the net counts before that. What was not an attack is out. */
static void TutAttack_JudgeShot(sZone *zone) {
    sBall *ball = &g_balls[g_players[0].ball];
    f32 x = ball->landing.x;
    f32 z = ball->landing.y;

    g_tutAttack.result = RALLY_IN;
    if (z < zone->position.z - zone->width * 0.5f || z > zone->position.z + zone->width * 0.5f) {
        g_tutAttack.result = RALLY_OUT;
    }
    if (x > zone->position.x + zone->length * 0.5f) {
        g_tutAttack.result = RALLY_OUT;
    }
    if (x < zone->position.x - zone->length * 0.5f) {
        g_tutAttack.result = RALLY_OUT;
    }
    if (ball->flags & BALL_NET_CROSS_ERROR) {
        if (ball->flags & BALL_UNDER_NET) {
            g_tutAttack.result = RALLY_BALL_UNDER_NET;
        } else {
            g_tutAttack.result = RALLY_BALL_WIDE_NET;
        }
    }
    if (ball->lastHit != LAST_HIT_SPIKE && ball->lastHit != LAST_HIT_POKE) {
        g_tutAttack.result = RALLY_OUT;
    }
}

/* Clears the input of all the controllers, puts the players back in place, player 0 in
   PSTATE_TUT_ATTACK_THIRD_MINE, from which he can attack, and throws the ball to the middle of his side. */
static void TutAttack_StartShot(void) {
    sVec2 target = { 4.0f, 0.0f };

    Controls_ClearAll();
    TutAttack_PlacePlayer(0);
    if (Tutorial_IsAdvanced()) {
        TutAttack_PlacePlayer(1);
        TutAttack_PlacePlayer(2);
    }
    g_game.playerMode->reset(&g_players[0], PSTATE_TUT_ATTACK_THIRD_MINE);
    TutAttack_Launch(&g_balls[g_players[0].ball], &target);
}

/* Enter handler of the introduction of the three levels (GSTATE_TUT_ATTACK_EASY_INTRO and its like): starts
   the flyby and MUSIC_LOADING, puts the players and the ball in place, and shows the text of the level, one
   of three. */
static void TutAttack_EnterIntro(void) {
    Wipe_Reset();
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    VB_Hud_Clear(FALSE);
    Cameras_Select(CAMERA_POINT);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    g_switches.isOnCourt = FALSE;
    Controls_ClearAll();
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_FLYBY);
    TutAttack_PlacePlayer(0);
    if (Tutorial_IsAdvanced()) {
        TutAttack_PlacePlayer(1);
        TutAttack_PlacePlayer(2);
    }
    VB_Plyr_SetAllPlyrCol(TRUE);
    Hud_SetVenueText(TEXT_ATTACKING);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_CONTINUE);
    g_tutAttack.startTime = g_game.time;
    TutAttack_DropBall(&g_balls[g_players[0].ball], &g_tutAttackBallPosition);
    if (Tutorial_IsBasic()) {
        Hud_ShowDemoText(TEXT_TUT_ATTACK_EASY_INTRO);
    } else if (Tutorial_IsAdvanced()) {
        Hud_ShowDemoText(TEXT_TUT_ATTACK_NORMAL_INTRO);
    } else {
        Hud_ShowDemoText(TEXT_TUT_ATTACK_HARD_INTRO);
    }
    Marks_Hide(MARKS_ARROWS);
}

static void TutAttack_HideVenue(void) {
    Hud_Hide(HUD_VENUE);
}

/* Does nothing; no state uses it. (prototype name) */
void VB_SMGT5Entry_Demo(void) {
}

/* Enter handler of the demonstration (GSTATE_TUT_ATTACK_EASY_DEMO_1_INTRO): asks for the recorded
   demonstration (REPLAY_SHOW_TUTORIAL), sets both random seeds to 0 and throws the ball, with the time
   stopped until CROSS closes the first text. */
static void TutAttack_EnterDemo(void) {
    Hud_Show(HUD_DEMO);
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    g_switches.isOnCourt = TRUE;
    Hud_Hide(HUD_VENUE);
    Random_SetMatchSeed(0);
    Random_SetSeed(0);
    Hud_ShowText(TEXT_TUT_ATTACK_EASY_DEMO_1_INTRO);
    TutAttack_Freeze();
    TutAttack_PrepareShot();
    TutAttack_StartShot();
    g_replays.flags |= REPLAY_SHOW_TUTORIAL;
    Hud_Show(HUD_CONTINUE);
}

/* Stops the demonstration and explains the target. (prototype name) */
static void VB_SMGT5Entry_Demo1Target(void) {
    TutAttack_Freeze();
    Hud_ShowText(TEXT_TUT_ATTACK_EASY_DEMO_1_TARGET);
    Hud_Show(HUD_CONTINUE);
}

/* Stops the demonstration and explains the power. (prototype name) */
static void VB_SMGT5Entry_Demo1Power(void) {
    TutAttack_Freeze();
    Hud_ShowText(TEXT_TUT_ATTACK_EASY_DEMO_1_POWER);
    Hud_Show(HUD_CONTINUE);
}

/* Stops the demonstration and explains the aim. (prototype name) */
static void VB_SMGT5Entry_Demo1Aim(void) {
    TutAttack_Freeze();
    Hud_ShowText(TEXT_TUT_ATTACK_EASY_DEMO_1_AIM);
    Hud_Show(HUD_CONTINUE);
}

/* Stops the demonstration and explains the release. (prototype name) */
static void VB_SMGT5Entry_Demo1Release(void) {
    TutAttack_Freeze();
    Hud_ShowText(TEXT_TUT_ATTACK_EASY_DEMO_RELEASE);
    Hud_Show(HUD_CONTINUE);
}

/* Shows the closing text of the demonstration. (prototype name) */
static void VB_SMGT5Entry_DemoFinish(void) {
    Hud_ShowText(TEXT_TUT_ATTACK_EASY_YOUR_TURN);
    Hud_Show(HUD_CONTINUE);
}

/* Notes when the attack ended; no state uses it. (prototype name) */
void VB_SMGT5Entry_PostAttackWait(void) {
    g_tutAttack.judgeTime = g_game.time;
}

/* Sets up the lesson on power: camera, the zone to hit and its text. (prototype name) */
static void VB_SMGT5Entry_PrePower(void) {
    Cameras_SetManualAfterWipe(FALSE);
    Cameras_SelectAfterWipe(CAMERA_DYNAMIC_3);
    Hud_Hide(HUD_VENUE);
    g_switches.isOnCourt = TRUE;
    Marks_Hide(MARKS_ARROWS);
    TutAttack_Freeze();
    Hud_Show(HUD_CONTINUE);
    if (Tutorial_IsBasic()) {
        sVec3 position = { -4.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutAttack.zone, ZONE_4_BY_4, ZONE_PLAIN, &position);
        Hud_ShowText(TEXT_TUT_ATTACK_EASY_ATTACK_1);
    } else {
        sVec3 position = { -4.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutAttack.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        Hud_ShowText(TEXT_TUT_ATTACK_NORMAL_ATTACK_SPLIT);
    }
    TutAttack_PrepareShot();
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Shows the CROSS button. (prototype name) */
static void VB_SMGT5Entry_Power(void) {
    Hud_Show(HUD_TUT_CROSS);
}

/* Judges the power attack and shows the result. (prototype name) */
static void VB_SMGT5Entry_PostPowerWait(void) {
    sZone *zone;

    g_tutAttack.judgeTime = g_game.time;
    zone = &g_tutAttack.zone;
    TutAttack_JudgeShot(zone);
    switch (g_tutAttack.result) {
        case RALLY_IN:
            Hud_Show(HUD_TUT_OK);
            g_tutAttack.failed = FALSE;
            Zone_SetHit(zone);
            break;
        case RALLY_OUT:
        case RALLY_BALL_UNDER_NET:
        case RALLY_BALL_WIDE_NET:
            Hud_Show(HUD_TUT_FAILED);
            g_tutAttack.failed = TRUE;
            break;
        case RALLY_TOUCHED:
            Hud_Show(HUD_TUT_FAILED);
            g_tutAttack.failed = TRUE;
            break;
    }
}

/* Sets up the lesson on aiming: one zone, or two in the advanced tutorial, and the text. (prototype name) */
static void VB_SMGT5Entry_PrePosn(void) {
    TutAttack_Freeze();
    Hud_Show(HUD_CONTINUE);
    if (Tutorial_IsBasic()) {
        sVec3 position = { -6.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutAttack.zone, ZONE_4_BY_4, ZONE_PLAIN, &position);
        Hud_ShowText(TEXT_TUT_ATTACK_EASY_ATTACK_2);
    } else {
        sVec3 left = { -4.0f, 0.2f, -4.0f };
        sVec3 right = { -4.0f, 0.2f, 4.0f };

        Zone_Place(&g_tutAttack.zone, ZONE_8_BY_1, ZONE_PLAIN, &left);
        Zone_Place(&g_tutAttack.otherZone, ZONE_8_BY_1, ZONE_PLAIN, &right);
        Hud_ShowText(TEXT_TUT_ATTACK_NORMAL_ATTACK_SIDES);
    }
    TutAttack_PrepareShot();
    Marks_Hide(MARKS_ARROWS);
    g_game.needsPress = TRUE;
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Shows the SQUARE button. (prototype name) */
static void VB_SMGT5Entry_Posn(void) {
    Hud_Show(HUD_TUT_SQUARE);
}

/* Judges the aimed attack (against either zone in the advanced tutorial) and shows the result. (prototype
   name) */
static void VB_SMGT5Entry_PostPosnWait(void) {
    sZone *zone;

    g_tutAttack.judgeTime = g_game.time;
    g_tutAttack.failed = FALSE;
    if (Tutorial_IsBasic()) {
        zone = &g_tutAttack.zone;
        TutAttack_JudgeShot(zone);
        switch (g_tutAttack.result) {
            case RALLY_IN:
                Hud_Show(HUD_TUT_OK);
                g_tutAttack.failed = FALSE;
                Zone_SetHit(zone);
                break;
            case RALLY_OUT:
            case RALLY_BALL_UNDER_NET:
            case RALLY_BALL_WIDE_NET:
                Hud_Show(HUD_TUT_FAILED);
                g_tutAttack.failed = TRUE;
                break;
            case RALLY_TOUCHED:
                Hud_Show(HUD_TUT_FAILED);
                g_tutAttack.failed = TRUE;
                break;
        }
    } else {
        zone = &g_tutAttack.zone;
        TutAttack_JudgeShot(zone);
        if (g_tutAttack.result != RALLY_IN) {
            zone = &g_tutAttack.otherZone;
            TutAttack_JudgeShot(zone);
        }
        if (g_tutAttack.result == RALLY_IN) {
            Hud_Show(HUD_TUT_OK);
            Zone_SetHit(zone);
        } else {
            Hud_Show(HUD_TUT_FAILED);
            g_tutAttack.failed = TRUE;
        }
    }
}

/* Sets up the lesson on the feint: the zone to hit and its text. (prototype name) */
static void VB_SMGT5Entry_PreFeint(void) {
    TutAttack_Freeze();
    Hud_Show(HUD_CONTINUE);
    if (Tutorial_IsBasic()) {
        sVec3 position = { -2.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutAttack.zone, ZONE_4_BY_4, ZONE_PLAIN, &position);
        Hud_ShowText(TEXT_TUT_ATTACK_EASY_ATTACK_3);
    } else {
        sVec3 position = { -4.0f, 0.2f, 0.0f };

        Zone_Place(&g_tutAttack.zone, ZONE_2_BY_2, ZONE_PLAIN, &position);
        Zone_Hide(&g_tutAttack.otherZone);
        Hud_ShowText(TEXT_TUT_ATTACK_NORMAL_ATTACK_FEINT);
    }
    TutAttack_PrepareShot();
    Marks_Hide(MARKS_ARROWS);
}

/* Shows the TRIANGLE button. (prototype name) */
static void VB_SMGT5Entry_Feint(void) {
    Hud_Show(HUD_TUT_TRIANGLE);
}

/* Judges the feint and shows the result. (prototype name) */
static void VB_SMGT5Entry_PostFeintWait(void) {
    g_tutAttack.judgeTime = g_game.time;
    g_tutAttack.failed = FALSE;
    TutAttack_JudgeShot(&g_tutAttack.zone);
    if (g_tutAttack.result == RALLY_IN) {
        Hud_Show(HUD_TUT_OK);
        Zone_SetHit(&g_tutAttack.zone);
    } else {
        Hud_Show(HUD_TUT_FAILED);
        g_tutAttack.failed = TRUE;
    }
}

/* Enter handler of the end (GSTATE_TUT_ATTACK_EASY_COMPLETE and ..._NORMAL_COMPLETE): the tutorial is passed.
   Notes that in the profile, and shows what was unlocked, or the congratulations when there is nothing
   new. */
static void TutAttack_EnterPassed(void) {
    Hud_Show(HUD_CONTINUE);
    Tutorial_SetPassed(TUTORIAL_ATTACK);
    if (gUnlockQueueLength) {
        Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
        Hud_Show(HUD_UNLOCKED);
    } else {
        Hud_Show(HUD_TUT_CONGRATULATIONS);
    }
}

/* Leaves the tutorial. No transition that a state tests leads here. (prototype name) */
static void VB_SMGT5Entry_Quit(void) {
    Hud_HideTutorial();
    Setup_EndSubGame();
}

static void TutAttack_EnterEnd(void) {
    gUnlockQueueLength = 0;
}

/* Leaves the introduction: replays on, normal effects and the level's music. (prototype name) */
static void VB_SMGT5Exit_Intro(void) {
    VB_Game_EnableReplays();
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Fx_Set(FX_NORMAL);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
}

static void TutAttack_LeaveVenue(void) {
    VB_Game_EnableReplays();
    Hud_HideTutorial();
}

/* Shows the arrows. Hides the text and lets the time run too, if TutAttack_UpdateText() has not done it on
   CROSS. (prototype name) */
static void VB_SMGT5Exit_DemoIntro(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    TutAttack_Unfreeze();
    Marks_Show(MARKS_ARROWS);
    Hud_HideTutorial();
}

/* Hides the text. (prototype name) */
static void VB_SMGT5Exit_Demo1Target(void) {
    Hud_HideTutorial();
}

/* Hides the text. (prototype name) */
static void VB_SMGT5Exit_Demo1Power(void) {
    Hud_HideTutorial();
}

/* Hides the text. (prototype name) */
static void VB_SMGT5Exit_Demo1Aim(void) {
    Hud_HideTutorial();
}

/* Hides the text. (prototype name) */
static void VB_SMGT5Exit_Demo1Release(void) {
    Hud_HideTutorial();
}

/* Hides HUD_DEMO and the closing text, and stops the replay. (prototype name) */
static void VB_SMGT5Exit_DemoFinish(void) {
    Hud_Hide(HUD_DEMO);
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Replay_Stop();
}

/* Hides the text; no state uses it. (prototype name) */
void VB_SMGT5Exit_PostAttackWait(void) {
    Hud_HideTutorial();
}

/* Hides the text after CROSS; no state uses it. (prototype name) */
void VB_SMGT5Exit_AttackFinished(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the text and starts the shot. (prototype name) */
static void VB_SMGT5Exit_PrePower(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    TutAttack_Unfreeze();
    TutAttack_StartShot();
    Marks_Show(MARKS_ARROWS);
}

/* Hides the button. (prototype name) */
static void VB_SMGT5Exit_Power(void) {
    Hud_HideTutorial();
}

/* Hides the result. (prototype name) */
static void VB_SMGT5Exit_PostPowerWait(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

static void TutAttack_LeavePassed(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    Hud_Hide(HUD_UNLOCKED);
}

/* Hides the text and starts the shot. (prototype name) */
static void VB_SMGT5Exit_PrePosn(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    TutAttack_Unfreeze();
    TutAttack_StartShot();
    Marks_Show(MARKS_ARROWS);
}

/* Hides the button. (prototype name) */
static void VB_SMGT5Exit_Posn(void) {
    Hud_HideTutorial();
}

/* Hides the result. (prototype name) */
static void VB_SMGT5Exit_PostPosnWait(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* Hides the text and starts the shot. (prototype name) */
static void VB_SMGT5Exit_PreFeint(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
    TutAttack_Unfreeze();
    TutAttack_StartShot();
    Marks_Show(MARKS_ARROWS);
}

/* Hides the button. (prototype name) */
static void VB_SMGT5Exit_Feint(void) {
    Hud_HideTutorial();
}

/* Hides the result. (prototype name) */
static void VB_SMGT5Exit_PostFeintWait(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_HideTutorial();
}

/* On CROSS, puts the time back to normal speed and hides the text. */
static void TutAttack_UpdateText(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        if (g_game.timeScale < 1.0f) {
            Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
            g_game.timeScale = 1.0f;
        }
        Hud_HideTutorial();
    }
}

static void TutAttack_ClearControls(void) {
    Controls_ClearPlayer(0);
}

/* Update of the shots of the lessons (GSTATE_TUT_ATTACK_EASY_POWER, ..._POSN and ..._FEINT, and the same
   three of ..._NORMAL): enables the arrows from 200 to 248 ms after the launch of the ball. (invented
   name) */
static void TutAttack_UpdateShot(void) {
    u32 elapsed = g_game.time - g_tutAttack.launchTime;

    if (g_tutAttack.launchTime != -1) {
        if (elapsed >= 200 && elapsed < SHOT_TIME) {
            Marks_EnableArrows();
        }
    }
}

/* Update of the demonstration, from GSTATE_TUT_ATTACK_EASY_DEMO_1_INTRO to ..._DEMO_1_RELEASE: CROSS hides
   the text and puts the time back to normal speed, and the arrows are enabled in the first 248 ms after the
   launch of the ball. (invented name) */
static void TutAttack_UpdateDemo(void) {
    u32 elapsed = g_game.time - g_tutAttack.launchTime;

    TutAttack_UpdateText();
    if (g_tutAttack.launchTime != -1 && elapsed < SHOT_TIME) {
        Marks_EnableArrows();
    }
}

static void TutAttack_UpdateDemoFinish(void) {
    Controls_ClearPlayer(0);
}

/* Update of the wait after the power attack (GSTATE_TUT_ATTACK_EASY_POST_POWER_WAIT and the same of
   ..._NORMAL): throws away the player's input. The other two attacks have none. (prototype name) */
static void VB_SMGT5TransTest_PostPowerUpdate(void) {
    Controls_ClearPlayer(0);
}

/* Has CROSS been pressed on the introduction? (prototype name) */
static int VB_SMGT5TransTest_IntroDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has the result of the attack been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostAttackFinished(void) {
    u32 elapsed = g_game.time - g_tutAttack.judgeTime;

    if (elapsed > RESULT_TIME) {
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been pressed? Nothing uses it. (prototype name) */
int VB_SMGT5TransTest_Restart(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Has CROSS been let go, after a fresh press, before the power lesson? (prototype name) */
static int VB_SMGT5TransTest_PrePowerDone(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
    return FALSE;
}

/* Is the ball dead after the power attack? (prototype name) */
static int VB_SMGT5TransTest_PowerDone(void) {
    return PlCond_IsBallDead();
}

/* Has a good power attack been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostPowerDoneGood(void) {
    if (!g_tutAttack.failed) {
        return VB_SMGT5TransTest_PostAttackFinished();
    }
    return FALSE;
}

/* Has a bad power attack been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostPowerDoneBad(void) {
    if (g_tutAttack.failed) {
        return VB_SMGT5TransTest_PostAttackFinished();
    }
    return FALSE;
}

/* Has CROSS been let go, after a fresh press, before the aiming lesson? (prototype name) */
static int VB_SMGT5TransTest_PrePosnDone(void) {
    if (Controls_WasReleased(&g_controls.pad[0], BUTTON_CROSS) && !g_game.needsPress) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[0], BUTTON_CROSS)) {
        g_game.needsPress = FALSE;
    }
    return FALSE;
}

/* Is the ball dead after the aimed attack? (prototype name) */
static int VB_SMGT5TransTest_PosnDone(void) {
    return PlCond_IsBallDead();
}

/* Has a good aimed attack been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostPosnDoneGood(void) {
    if (!g_tutAttack.failed) {
        return VB_SMGT5TransTest_PostAttackFinished();
    }
    return FALSE;
}

/* Has a bad aimed attack been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostPosnDoneBad(void) {
    if (g_tutAttack.failed) {
        return VB_SMGT5TransTest_PostAttackFinished();
    }
    return FALSE;
}

/* Has CROSS been pressed before the feint lesson? (prototype name) */
static int VB_SMGT5TransTest_PreFeintDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* Is the ball dead after the feint? (prototype name) */
static int VB_SMGT5TransTest_FeintDone(void) {
    return PlCond_IsBallDead();
}

/* Has a good feint been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostFeintDoneGood(void) {
    if (!g_tutAttack.failed) {
        return VB_SMGT5TransTest_PostAttackFinished();
    }
    return FALSE;
}

/* Has a bad feint been shown long enough? (prototype name) */
static int VB_SMGT5TransTest_PostFeintDoneBad(void) {
    if (g_tutAttack.failed) {
        return VB_SMGT5TransTest_PostAttackFinished();
    }
    return FALSE;
}

/* Does the demonstrator go for the attack? (prototype name) */
static int VB_SMGT5TransTest_DemoIntroDone(void) {
    return g_players[0].state == PSTATE_TUT_ATTACK_ATTACK_GO;
}

/* Has the demonstrator hit the ball? (prototype name) */
static int VB_SMGT5TransTest_Demo1TargetDone(void) {
    return g_players[0].state == PSTATE_TUT_ATTACK_ATTACK_HIT;
}

/* Is the demonstrator past the hit? (prototype name) */
static int VB_SMGT5TransTest_Demo1PowerDone(void) {
    return g_players[0].state == PSTATE_TUT_ATTACK_ATTACK_AFTER;
}

/* Is the demonstrator past the hit? He already is when GSTATE_TUT_ATTACK_EASY_DEMO_1_AIM begins. (prototype
   name) */
static int VB_SMGT5TransTest_Demo1AimDone(void) {
    return g_players[0].state == PSTATE_TUT_ATTACK_ATTACK_AFTER;
}

/* Is the ball of the demonstration dead? (prototype name) */
static int VB_SMGT5TransTest_Demo1ReleaseDone(void) {
    return PlCond_IsBallDead();
}

/* Has CROSS been pressed after the demonstration? (prototype name) */
static int VB_SMGT5TransTest_DemoFinishDone(void) {
    if (Controls_AnyPressed(BUTTON_CROSS)) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

static int TutAttack_IsVenueGone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Has START been pressed? No state tests it. (prototype name) */
static int VB_SMGT5TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}
