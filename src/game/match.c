// match.c -- flow of a match: the rules, what is shown between the rallies, and what follows the match
//
// Names are invented unless noted.

#include "animobj.h"
#include "arcade.h"
#include "cameras.h"
#include "common.h"
#include "cheat.h"
#include "court.h"
#include "fefuncs.h"
#include "fsm.h"
#include "fx.h"
#include "game.h"
#include "gstate.h"
#include "house.h"
#include "hud.h"
#include "icecourt.h"
#include "igmenu.h"
#include "libc.h"
#include "mat.h"
#include "mcmenu.h"
#include "player.h"
#include "profile.h"
#include "plstate.h"
#include "random.h"
#include "replay.h"
#include "resdata.h"
#include "res.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "sound.h"
#include "sway.h"
#include "team.h"

#define LONG_RALLY          35000           // in milliseconds
#define CAMERA_NAME_SIZE    32

static void Match_Init(void);
static void Match_Reset(void);
static void Match_UpdateState(void);
static int  Match_IsWipeDone(void);
static void Match_EndRally(void);
static void Match_AddPointOnIce(void);
static void Match_AddPoint(void);
static int  Match_IsSetPoint(u8 team);
static int  Match_IsLastSet(u8 team);
static int  Match_IsDeuce(void);
static void Match_FindSituation(void);
static int  Match_GetPauseMenu(void);
static int  Match_WasPressed(int buttons);
static int  VB_SMGTransTest_IntroPlyr0(void);
static int  VB_SMGTransTest_IntroPlyr(void);
static int  VB_SMGTransTest_MatchDone(void);
static int  Match_IsOverOnIce(void);
static int  Match_IsIceEndLoaded(void);
static int  Match_IsIceFallDone(void);
static int  Match_IsIceWinDone(void);
static int  VB_SMGTransTest_SetDone(void);
static int  VB_SMGTransTest_NewSet(void);
static int  VB_SMGTransTest_NewMatch(void);
static int  VB_SMGTransTest_Rest(void);
static int  VB_SMGTransTest_PreServePause(void);
static int  VB_SMGTransTest_PreServeFromPlaying(void);
static int  VB_SMGTransTest_PlayingRally(void);
static int  VB_SMGTransTest_FinishedRally(void);
static int  VB_SMGTransTest_FinishedPause(void);
static int  VB_SMGTransTest_ReplayRequired(void);
static int  VB_SMGTransTest_NoReplayRequired(void);
static int  VB_SMGTransTest_ReplaysComplete(void);
static int  VB_SMGTransTest_FinishedPauseUmpire(void);
static int  VB_SMGTransTest_FinishedReplayRally(void);
static int  VB_SMGTransTest_FinishedReplay(void);
static int  Match_IsReactionSkipped(void);
static int  Match_IsSceneWipeDone(void);
static int  VB_SMGTransTest_TeamA_Reaction(void);
static int  VB_SMGTransTest_TeamB_Reaction(void);
static int  VB_SMGTransTest_FinishedUmpire(void);
static int  VB_SMGTransTest_SwitchSides(void);
static int  VB_SMGTransTest_NewServe(void);
static int  VB_SMGTransTest_ReplayMontage(void);
static int  Match_IsOnIce(void);
static int  Match_IsTimeForUnlocked(void);
static int  Match_IsTimeForArcadeOutcome(void);
static int  Match_WasBonusMatch(void);
static int  Match_HasOpenedBonusMatch(void);
static int  Match_IsArcadeCupDone(void);
static int  Match_IsNewChallengerDone(void);
static int  Match_Always(void);
static int  Match_IsContinueOffered(void);
static int  Match_WasContinueUsed(void);
static int  Match_IsCountDownOver(void);
static int  Match_IsTimeForTournamentCup(void);
static int  Match_IsTimeForTourCup(void);
static int  func_00179F60(void);
static int  Match_IsTimeToLeave(void);
static int  Match_IsGameOverDone(void);
static int  Match_IsBonusEndDone(void);
static int  Match_IsTourCupDone(void);
static int  Match_Never(void);
static int  Match_IsTimeToSave(void);
static int  Match_IsSaveDone(void);
static int  Match_IsTimeToLeaveTour(void);
static int  VB_SMGTransTest_PlyrStats(void);
static int  Match_IsIntroSkipped(void);
static int  Match_IsStatsDone(void);
static void Match_EnterVenue(void);
static void Match_EnterPlayer1(void);
static void Match_EnterPlayer2(void);
static void Match_EnterPlayer3(void);
static void Match_EnterPlayer4(void);
static void Match_EnterRules(void);
static void VB_SMGEntry_PreMatch(void);
static void Match_StartMatch(void);
static void Match_StartSet(void);
static void Match_EnterServe(void);
static void Match_ChooseAnims(void);
static void Match_LoadSideChange(void);
static void VB_SMGEntry_NewServe(void);
static void Match_EnterRally(void);
static void Match_EnterPoint(void);
static void VB_SMGEntry_ReactToPoint(void);
static void Match_LoadIceEnd(void);
static void Match_EnterIceFall(void);
static void Match_EnterIceWin(void);
static int  Match_IsAnimEnding(int numFrames);
static int  Match_ChooseCommonAnim(u8 team, u8 won);
static int  Match_ChooseMatchAnim(u8 won);
static int  Match_ChooseSetAnim(u8 won);
static int  Match_ChoosePointAnim(u8 team, u8 won, u8 numServes);
static void Match_LoadAnims(int slot, u8 team, int anim);
static u8   Match_ChooseAnimTeam(void);
static int  Match_ChooseCamera(u8 team);
static int  Match_AreAnimsLoaded(void);
static void Match_PlaceForAnims(u8 team, sVec3 *outPosition, sMat33 *outRotation);
static void Match_StartAnims(u8 team);
static void VB_SMGEntry_FinishedRally(void);
static void VB_SMGEntry_DisplayReplay(void);
static void Match_EnterMatchOver(void);
static void VB_SMGEntry_SetFinished(void);
static void VB_SMGEntry_Umpire(void);
static void VB_SMG_Entry_PostRallyReplay(void);
static void VB_SMGEntry_FinishedReplay(void);
static void Match_ClearCourt(void);
static void Match_EnterReaction(void);
static void VB_SMGEntry_TeamBReaction(void);
static void Match_EnterSideChange(void);
static void func_0017DBC8(void);
static void Match_EnterReplay(void);
static void Match_EnterStats(void);
static void Match_EnterPlayerStats(void);
static void VB_SMGEntry_HighlightViewEntry(void);
static void Match_EnterUnlocked(void);
static void Match_EnterArcadeOutcome(void);
static void Match_EnterBonusEnd(void);
static void Match_EnterArcadeCup(void);
static void Match_EnterNewChallenger(void);
static void Match_StartArcadeMatch(void);
static void Match_FadeToArcadeMatch(void);
static void Match_EnterContinue(void);
static void Match_GoToVenue(void);
static void Match_FadeToVenue(void);
static void Match_EnterGameOver(void);
static void Match_ShowCup(u8 team);
static void Match_EnterTournamentCup(void);
static void Match_EnterTourCup(void);
static void func_0017E3F0(void);
static void Match_Quit(void);
static void Match_FadeToQuit(void);
static void Match_StartCredits(void);
static void Match_FadeToCredits(void);
static void Match_EndSave(void);
static void Match_EnterSave(void);
static void Match_EnterAfterSave(void);
static void VB_SMGExit_NewMatch(void);
static void VB_SMGExit_NewSet(void);
static void VB_SMGExit_PreServePause(void);
static void VB_SMGExit_NewServe(void);
static void VB_SMGExit_PlayingRally(void);
static void VB_SMGExit_FinishedRally(void);
static void VB_SMGExit_PlayingReplay(void);
static void VB_SMGExit_PostRallyPause(void);
static void VB_SMGExit_ReactToPoint(void);
static void VB_SMGExit_Umpire(void);
static void VB_SMGExit_FinishedReplay(void);
static void Match_LeaveVenue(void);
static void VB_SMGExit_IntroPlyr(void);
static void VB_SMGExit_IntroPlyr3(void);
static void Match_LeaveRules(void);
static void VB_SMGExit_MatchFinished(void);
static void VB_SMGExit_TeamAReaction(void);
static void VB_SMGExit_TeamBReaction(void);
static void Match_LeaveSideChange(void);
static void VB_SMGExit_ReplayMontage(void);
static void Match_LeaveStats(void);
static void Match_LeavePlayerStats(void);
static void Match_LeaveUnlocked(void);
static void Match_LeaveBonusEnd(void);
static void Match_LeaveArcadeCup(void);
static void Match_LeaveNewChallenger(void);
static void Match_LeaveContinue(void);
static void Match_LeaveGameOver(void);
static void Match_LeaveTournamentCup(void);
static void Match_LeaveTourCup(void);
static void Match_LeaveIceFall(void);
static void Match_LeaveIceWin(void);
static void Match_LeaveSave(void);
static void Match_LeaveAfterSave(void);
static void Match_UpdateVenue(void);
static void Match_UpdatePlayer(void);
static void Match_UpdateRules(void);
static void Match_UpdatePreMatch(void);
static void VB_SMGUpdatePreServePause(void);
static void VB_SMGUpdate_FinishedRally(void);
static void Match_UpdateReactions(void);
static void VB_SMGUpdate_PostRallyPause(void);
static void VB_SMGUpdate_ReactToPoint(void);
static void VB_SMGUpdate_PlayingRally(void);
static void VB_SMGUpdate_RePlayingRally(void);
static void VB_SMGUpdate_PostReplayPause(void);
static void VB_SMGUpdate_Umpire(void);
static void VB_SMGUpdate_TeamReaction(void);
static void Match_UpdateSideChange(void);
static void VB_SMGUpdate_ReplayMontage(void);
static void Match_UpdateContinue(void);
static void Match_UpdateSave(void);
static void Match_UpdateTourCup(void);
static void VB_SMG_TeamInterestChange(u8 interest, u8 happyA, u8 happyB, u8 team);
static void VB_SMG_InterestSmallChange(void);
static void Match_JudgeBall(sBall *ball, u8 team);
static int  Match_GetReasonMessage(void);

sGameMode g_matchMode = {
    Match_Init,
    Match_Update,
    Match_Reset,
    Match_Restart,
    Match_GetPauseMenu,
    0
};

// 0 to 3 look at one side of the court, and 6 to 9 at the other: Match_ChooseCamera()
char g_matchCameraNames[12][CAMERA_NAME_SIZE] = {
    "cam_05_once", "cam_06_once", "cam_07_once", "cam_08_once", "", "", "cam_01_once", "cam_02_once",
    "cam_03_once", "cam_04_once", "", ""
};

// Animations of the two players of a pair after a rally, for Match_UpdateReactions(). The longer a team has
// held the serve, the further down it goes
int g_matchReactions[][2] = {
    // 0: a point was won
    { ANIM_SIGNAL_BOTHFIST, ANIM_SIGNAL_LEFTFIST },
    { ANIM_SIGNAL_BOTHTHUMB, ANIM_SIGNAL_LEFTTHUMB },
    { ANIM_SIGNAL_POINTFORWARDBOTH, ANIM_SIGNAL_LEFTTHUMB },
    { ANIM_SIGNAL_CLAPHEADHEIGHT, ANIM_SIGNAL_POINTFORWARDBOTH },
    { ANIM_SIGNAL_FISTINAIRLEFTARM, ANIM_SIGNAL_REACTGOODSHOT1 },
    { ANIM_SIGNAL_BOTHTHUMB, ANIM_SIGNAL_FISTSINAIRBOTHARMS },
    { ANIM_SIGNAL_REACTGOODSHOT1, ANIM_SIGNAL_FISTSINAIRBOTHARMS },
    { ANIM_SIGNAL_REACTGOODSHOT2, ANIM_SIGNAL_CLAPWAISTHEIGHT },
    { ANIM_SIGNAL_REACTGOODSHOT3, ANIM_SIGNAL_NOD },
    // 9: a point was lost
    { ANIM_DEFEAT_SHRUGARMSUP, ANIM_DEFEAT_FLICKHANDNEXTTOHEADLEFT },
    { ANIM_DEFEAT_KICKSANDLEFTFOOT, ANIM_DEFEAT_OPENHANDSTOGROUNDNARROW },
    { ANIM_DEFEAT_SHRUGSHOULDERSTHROWARMSFORWARD, ANIM_DEFEAT_APOLOGYLEFTHANDUP },
    { ANIM_DEFEAT_STAMPLEFT, ANIM_DEFEAT_SHRUGARMSUP },
    { ANIM_DEFEAT_OPENHANDSTOGROUNDNARROW, ANIM_DEFEAT_KICKSANDLEFTFOOT },
    { ANIM_DEFEAT_SHRUGSHOULDERSTHROWARMSFORWARD, ANIM_DEFEAT_STAMPBOTHFEET },
    { ANIM_DEFEAT_FALLDOWN, ANIM_DEFEAT_HANDSONHEAD },
    { ANIM_DEFEAT_FALLBACKONFLOORSITTINGUP, ANIM_DEFEAT_STAMPBOTHFEET },
    { ANIM_DEFEAT_STAMPLEFT, ANIM_DEFEAT_KICKSANDLEFTFOOT },
    // 18: the set was won; 19 and 20: the match
    { ANIM_SIGNAL_REACTGOODSHOT2, ANIM_SIGNAL_FISTSINAIRBOTHARMS },
    { ANIM_SIGNAL_REACTGOODSHOT1, ANIM_SIGNAL_REACTGOODSHOT2 },
    { ANIM_SIGNAL_REACTGOODSHOT2, ANIM_SIGNAL_REACTGOODSHOT3 },
    // 21: the set was lost; 22: the match
    { ANIM_DEFEAT_STAMPLEFT, ANIM_DEFEAT_KICKSANDLEFTFOOT },
    { ANIM_DEFEAT_FALLBACKONFLOORSITTINGUP, ANIM_DEFEAT_FALLDOWN }
};

sFsmTransition g_matchTransitions[] = {
    /*  0 */ { VB_SMGTransTest_MatchDone, GSTATE_MATCH_MATCH_OVER },
    /*  1 */ { VB_SMGTransTest_SetDone, GSTATE_MATCH_SET_FINISHED },
    /*  2 */ { VB_SMGTransTest_PreServePause, GSTATE_MATCH_SERVE },
    /*  3 */ { VB_SMGTransTest_PlayingRally, GSTATE_MATCH_RALLY },
    /*  4 */ { VB_SMGTransTest_FinishedRally, GSTATE_MATCH_POINT },
    /*  5 */ { VB_SMGTransTest_ReplayRequired, GSTATE_MATCH_DISPLAY_REPLAY },
    /*  6 */ { VB_SMGTransTest_NoReplayRequired, GSTATE_MATCH_FINISHED_RALLY },
    /*  7 */ { VB_SMGTransTest_ReplaysComplete, GSTATE_MATCH_FINISHED_REPLAY },
    /*  8 */ { VB_SMGTransTest_NewSet, GSTATE_MATCH_START_SET },
    /*  9 */ { VB_SMGTransTest_NewMatch, GSTATE_MATCH_START_MATCH },
    /* 10 */ { VB_SMGTransTest_FinishedPauseUmpire, GSTATE_MATCH_UMPIRE },
    /* 11 */ { VB_SMGTransTest_FinishedReplayRally, GSTATE_MATCH_POST_RALLY_REPLAY },
    /* 12 */ { VB_SMGTransTest_FinishedReplay, GSTATE_MATCH_FINISHED_RALLY },
    /* 13 */ { VB_SMGTransTest_FinishedPause, GSTATE_MATCH_REACT_TO_POINT },
    /* 14 */ { VB_SMGTransTest_PreServeFromPlaying, GSTATE_MATCH_SERVE },
    /* 15 */ { VB_SMGTransTest_IntroPlyr0, GSTATE_MATCH_PLAYER_1 },
    /* 16 */ { VB_SMGTransTest_IntroPlyr, GSTATE_MATCH_PLAYER_2 },
    /* 17 */ { VB_SMGTransTest_IntroPlyr, GSTATE_MATCH_PLAYER_3 },
    /* 18 */ { VB_SMGTransTest_IntroPlyr, GSTATE_MATCH_PLAYER_4 },
    /* 19 */ { VB_SMGTransTest_IntroPlyr, GSTATE_MATCH_RULES },
    /* 20 */ { VB_SMGTransTest_Rest, GSTATE_MATCH_REST },    // no state uses it
    /* 21 */ { VB_SMGTransTest_TeamA_Reaction, GSTATE_MATCH_REACTION },
    /* 22 */ { VB_SMGTransTest_TeamB_Reaction, GSTATE_MATCH_TEAM_B_REACTION },    // no state uses it
    /* 23 */ { VB_SMGTransTest_FinishedUmpire, GSTATE_MATCH_REACT_TO_POINT },
    /* 24 */ { VB_SMGTransTest_SwitchSides, GSTATE_MATCH_SIDE_CHANGE },
    /* 25 */ { VB_SMGTransTest_NewServe, GSTATE_MATCH_NEW_SERVE },
    /* 26 */ { VB_SMGTransTest_ReplayMontage, GSTATE_MATCH_REPLAY },
    /* 27 */ { VB_SMGTransTest_ReplaysComplete, GSTATE_MATCH_STATS },
    /* 28 */ { VB_SMGTransTest_PlyrStats, GSTATE_MATCH_PLAYER_STATS },
    /* 29 */ { VB_SMGTransTest_PlyrStats, GSTATE_MATCH_OVER },
    /* 30 */ { Match_IsTimeForUnlocked, GSTATE_MATCH_UNLOCKED },
    /* 31 */ { Match_WasBonusMatch, GSTATE_MATCH_BONUS_END },
    /* 32 */ { Match_HasOpenedBonusMatch, GSTATE_MATCH_ARCADE_CUP },
    /* 33 */ { Match_IsContinueOffered, GSTATE_MATCH_CONTINUE },
    /* 34 */ { Match_WasContinueUsed, GSTATE_MATCH_CONTINUED },
    /* 35 */ { Match_IsCountDownOver, GSTATE_MATCH_GAME_OVER },
    /* 36 */ { Match_IsTimeForTournamentCup, GSTATE_MATCH_TOURNAMENT_CUP },
    /* 37 */ { Match_IsTimeForTourCup, GSTATE_MATCH_TOUR_CUP },
    /* 38 */ { func_00179F60, GSTATE_42 },
    /* 39 */ { Match_IsTimeToLeave, GSTATE_MATCH_QUIT },
    /* 40 */ { Match_IsBonusEndDone, GSTATE_MATCH_CREDITS },
    /* 41 */ { Match_Never, GSTATE_MATCH_STATS },
    /* 42 */ { Match_IsGameOverDone, GSTATE_MATCH_QUIT },
    /* 43 */ { Match_IsOnIce, GSTATE_MATCH_STATS },
    /* 44 */ { Match_IsOverOnIce, GSTATE_MATCH_LOAD_ICE_END },
    /* 45 */ { Match_IsIceFallDone, GSTATE_MATCH_ICE_WIN },
    /* 46 */ { Match_IsTimeToSave, GSTATE_MATCH_SAVE },
    /* 47 */ { Match_IsSaveDone, GSTATE_MATCH_AFTER_SAVE },
    /* 48 */ { Match_IsTourCupDone, GSTATE_MATCH_QUIT },
    /* 49 */ { Match_IsTourCupDone, GSTATE_MATCH_CREDITS },
    /* 50 */ { Match_Always, GSTATE_MATCH_ARCADE_MATCH },
    /* 51 */ { Match_IsTimeToLeaveTour, GSTATE_MATCH_QUIT },
    /* 52 */ { PlCond_Always, GSTATE_MATCH_STATS },
    /* 53 */ { Match_IsIntroSkipped, GSTATE_MATCH_PRE_MATCH },
    /* 54 */ { Match_IsIceWinDone, GSTATE_MATCH_PLAYER_STATS },
    /* 55 */ { Match_IsReactionSkipped, GSTATE_MATCH_AFTER_SCENE },
    /* 56 */ { Match_IsSceneWipeDone, GSTATE_MATCH_AFTER_SCENE },
    /* 57 */ { Match_IsTimeForArcadeOutcome, GSTATE_MATCH_ARCADE_OUTCOME },
    /* 58 */ { Match_IsArcadeCupDone, GSTATE_MATCH_NEW_CHALLENGER },
    /* 59 */ { Match_IsNewChallengerDone, GSTATE_MATCH_ARCADE_MATCH },
    /* 60 */ { Match_IsIceEndLoaded, GSTATE_MATCH_ICE_FALL },
    /* 61 */ { Match_IsStatsDone, GSTATE_MATCH_OVER }
};

u32 g_matchGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_matchStates[] = {
    // GSTATE_MATCH_VENUE
    { NULL, NULL, NULL, Match_EnterVenue, Match_LeaveVenue, Match_UpdateVenue,
      { 53, 15, 41, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_PLAYER_1
    { NULL, NULL, NULL, Match_EnterPlayer1, VB_SMGExit_IntroPlyr, Match_UpdatePlayer,
      { 53, 16, 41, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_PLAYER_2
    { NULL, NULL, NULL, Match_EnterPlayer2, VB_SMGExit_IntroPlyr, Match_UpdatePlayer,
      { 53, 17, 41, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_PLAYER_3
    { NULL, NULL, NULL, Match_EnterPlayer3, VB_SMGExit_IntroPlyr, Match_UpdatePlayer,
      { 53, 18, 41, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_PLAYER_4
    { NULL, NULL, NULL, Match_EnterPlayer4, VB_SMGExit_IntroPlyr3, Match_UpdatePlayer,
      { 53, 19, 41, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_RULES
    { NULL, NULL, NULL, Match_EnterRules, Match_LeaveRules, Match_UpdateRules,
      { 9, 41, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_PRE_MATCH
    { NULL, NULL, NULL, VB_SMGEntry_PreMatch, NULL, Match_UpdatePreMatch,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_START_MATCH
    { NULL, NULL, NULL, Match_StartMatch, VB_SMGExit_NewMatch, NULL,
      { 1, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_START_SET
    { NULL, NULL, NULL, Match_StartSet, VB_SMGExit_NewSet, NULL,
      { 2, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_SERVE
    { NULL, NULL, NULL, Match_EnterServe, VB_SMGExit_PreServePause, VB_SMGUpdatePreServePause,
      { 25, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_NEW_SERVE
    { NULL, NULL, NULL, VB_SMGEntry_NewServe, VB_SMGExit_NewServe, NULL,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_RALLY
    { NULL, NULL, NULL, Match_EnterRally, VB_SMGExit_PlayingRally, VB_SMGUpdate_PlayingRally,
      { 4, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_POINT
    { NULL, NULL, NULL, Match_EnterPoint, VB_SMGExit_PostRallyPause, VB_SMGUpdate_PostRallyPause,
      { 44, 10, 13, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_REACT_TO_POINT
    { NULL, NULL, NULL, VB_SMGEntry_ReactToPoint, VB_SMGExit_ReactToPoint, VB_SMGUpdate_ReactToPoint,
      { 5, 6, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_FINISHED_RALLY
    { NULL, NULL, NULL, VB_SMGEntry_FinishedRally, VB_SMGExit_FinishedRally, VB_SMGUpdate_FinishedRally,
      { 0, 24, 55, 21, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_DISPLAY_REPLAY
    { NULL, NULL, NULL, VB_SMGEntry_DisplayReplay, VB_SMGExit_PlayingReplay, VB_SMGUpdate_RePlayingRally,
      { 11, 7, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_SET_FINISHED
    { NULL, NULL, NULL, VB_SMGEntry_SetFinished, NULL, NULL,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_MATCH_OVER
    { NULL, NULL, NULL, Match_EnterMatchOver, VB_SMGExit_MatchFinished, NULL,
      { 43, 26, 52, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_UMPIRE
    { NULL, NULL, NULL, VB_SMGEntry_Umpire, VB_SMGExit_Umpire, VB_SMGUpdate_Umpire,
      { 23, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_POST_RALLY_REPLAY
    { NULL, NULL, NULL, VB_SMG_Entry_PostRallyReplay, NULL, VB_SMGUpdate_PostReplayPause,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_FINISHED_REPLAY
    { NULL, NULL, NULL, VB_SMGEntry_FinishedReplay, VB_SMGExit_FinishedReplay, NULL,
      { 12, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_REST
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_MATCH_REACTION
    { NULL, NULL, NULL, Match_EnterReaction, VB_SMGExit_TeamAReaction, VB_SMGUpdate_TeamReaction,
      { 56, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_TEAM_B_REACTION
    { NULL, NULL, NULL, VB_SMGEntry_TeamBReaction, VB_SMGExit_TeamBReaction, NULL,
      { 0, 1, 14, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_SIDE_CHANGE
    { NULL, NULL, NULL, Match_EnterSideChange, Match_LeaveSideChange, Match_UpdateSideChange,
      { 56, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_AFTER_SCENE
    { NULL, NULL, NULL, func_0017DBC8, NULL, NULL,
      { 0, 1, 14, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_REPLAY
    { NULL, NULL, NULL, Match_EnterReplay, VB_SMGExit_ReplayMontage, VB_SMGUpdate_ReplayMontage,
      { 27, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_STATS
    { NULL, NULL, NULL, Match_EnterStats, Match_LeaveStats, NULL,
      { 28, 30, 46, 57, 36, 37, 38, 51, 61, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_PLAYER_STATS
    { NULL, NULL, NULL, Match_EnterPlayerStats, Match_LeavePlayerStats, NULL,
      { 30, 46, 57, 36, 37, 38, 51, 61, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_HIGHLIGHT_VIEW_INIT
    { NULL, NULL, NULL, VB_SMGEntry_HighlightViewEntry, NULL, NULL,
      { 29, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_HIGHLIGHT_VIEW
    { NULL, NULL, NULL, VB_SMGEntry_HighlightViewEntry, VB_SMGExit_ReplayMontage, VB_SMGUpdate_ReplayMontage,
      { FSM_NO_TRANSITION } },
    // GSTATE_MATCH_UNLOCKED
    { NULL, NULL, NULL, Match_EnterUnlocked, Match_LeaveUnlocked, NULL,
      { 46, 57, 36, 37, 38, 39, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_ARCADE_OUTCOME
    { NULL, NULL, NULL, Match_EnterArcadeOutcome, NULL, NULL,
      { 31, 32, 33, 50, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_BONUS_END
    { NULL, NULL, NULL, Match_EnterBonusEnd, Match_LeaveBonusEnd, NULL,
      { 40, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_ARCADE_CUP
    { NULL, NULL, NULL, Match_EnterArcadeCup, Match_LeaveArcadeCup, VB_SMGUpdate_TeamReaction,
      { 58, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_NEW_CHALLENGER
    { NULL, NULL, NULL, Match_EnterNewChallenger, Match_LeaveNewChallenger, NULL,
      { 59, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_ARCADE_MATCH
    { NULL, NULL, NULL, Match_FadeToArcadeMatch, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_MATCH_CONTINUE
    { NULL, NULL, NULL, Match_EnterContinue, Match_LeaveContinue, Match_UpdateContinue,
      { 34, 35, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_CONTINUED
    { NULL, NULL, NULL, Match_FadeToVenue, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_MATCH_GAME_OVER
    { NULL, NULL, NULL, Match_EnterGameOver, Match_LeaveGameOver, NULL,
      { 42, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_TOURNAMENT_CUP
    { NULL, NULL, NULL, Match_EnterTournamentCup, Match_LeaveTournamentCup, Match_UpdateTourCup,
      { 48, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_TOUR_CUP
    { NULL, NULL, NULL, Match_EnterTourCup, Match_LeaveTourCup, Match_UpdateTourCup,
      { 49, FSM_NO_TRANSITION } },
    // GSTATE_42
    { NULL, NULL, NULL, func_0017E3F0, NULL, NULL,
      { 39, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_QUIT
    { NULL, NULL, NULL, Match_FadeToQuit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_MATCH_CREDITS
    { NULL, NULL, NULL, Match_FadeToCredits, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_MATCH_LOAD_ICE_END
    { NULL, NULL, NULL, Match_LoadIceEnd, NULL, NULL,
      { 60, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_ICE_FALL
    { NULL, NULL, NULL, Match_EnterIceFall, Match_LeaveIceFall, NULL,
      { 45, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_ICE_WIN
    { NULL, NULL, NULL, Match_EnterIceWin, Match_LeaveIceWin, NULL,
      { 54, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_SAVE
    { NULL, NULL, NULL, Match_EnterSave, Match_LeaveSave, Match_UpdateSave,
      { 47, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_AFTER_SAVE
    { NULL, NULL, NULL, Match_EnterAfterSave, Match_LeaveAfterSave, NULL,
      { 57, 36, 37, 38, 39, FSM_NO_TRANSITION } },
    // GSTATE_MATCH_OVER
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_matchFsm = {
    g_matchStates - GSTATE_MATCH_VENUE,
    g_matchTransitions,
    Match_UpdateState,
    g_matchGlobalTransitions,
    GSTATE_MATCH_VENUE,
    GSTATE_MATCH_NULL
};

int g_ballInPlay = 0;                           // index into g_balls
int g_isSaveDone = FALSE;
static int s_isAfterSave = FALSE;               // in GSTATE_MATCH_AFTER_SAVE

sMatch g_match;

/* Gives each player its machine, and to a person the players that the settings say. */
static void Match_Init(void) {
    u32 i;

    memset(&g_match, 0, sizeof(g_match));
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plMatchMode;
        g_plMatchMode.init(&g_players[i]);
        Match_ResetPlayer(i);
        if (g_setup.players[i].isComputer) {
            g_players[i].flags |= PLAYER_COMPUTER;
        } else {
            g_players[i].flags &= ~PLAYER_COMPUTER;
        }
    }
    Match_Reset();
    g_match.fsm = &g_matchFsm;
    Level_FindNoisyObject();
    Wipe_Reset();
}

/* Puts the machine in a state (GSTATE_...): the exit handler of the present one runs, then the entry handler
   of the new one. */
static void Match_SetState(u32 state) {
    Fsm_SetState(state, g_match.fsm, &g_match.state, FALSE);
}

/* Leaves the machine in GSTATE_MATCH_REST, which does nothing and has no way out, until Match_Restart(). */
static void Match_Reset(void) {
    g_match.fsm = &g_matchFsm;
    Match_SetState(GSTATE_MATCH_REST);
}

/* Starts the part of the game that the settings ask for. */
void Match_Restart(void) {
    if (g_setup.type == SETUP_HIGHLIGHTS) {
        Match_SetState(GSTATE_MATCH_HIGHLIGHT_VIEW);
        g_switches.isOnCourt = 1;
    } else {
        Match_SetState(GSTATE_MATCH_VENUE);
        g_switches.isOnCourt = 0;
    }
    g_game.gameDeltaT = 7;
}

/* Runs the machine until it settles in a state. */
void Match_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_match.fsm;
        state = &g_match.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

static void Match_UpdateState(void) {
}

/* Forgets the last wipe. The next one is of this kind (WIPE_...), and Match_UpdateWipe() starts it. */
static void Match_SetWipe(int kind) {
    g_match.isWipeDone = 0;
    g_match.isWipeAsked = 0;
    g_match.isWipeStarted = 0;
    g_match.wipeKind = kind;
}

/* TRUE starts the wipe, unless it has started or another one still runs. Each call then notes whether it has
   covered the screen: Match_IsWipeDone() holds from there on. */
static void Match_UpdateWipe(int isAsked) {
    if (isAsked) {
        g_match.isWipeAsked = 1;
        if (g_match.isWipeStarted == 0) {
            Wipe_SetKind(g_match.wipeKind);
            g_match.isWipeStarted = Wipe_Start();
        }
    }
    if (g_match.isWipeStarted && !g_match.isWipeDone) {
        g_match.isWipeDone = Wipe_IsOver();
    }
}

/* Has the wipe covered the screen? It stays TRUE until Match_SetWipe(), or the introduction of a player,
   clears it. */
static int Match_IsWipeDone(void) {
    return g_match.isWipeDone;
}

/* Brings the players into the game, or takes them out. */
static void Match_SetPresent(u8 present) {
    sPlayer *player = g_players;
    u8 i;

    if (present) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            Player_SetPresent(player++);
        }
    } else {
        for (i = 0; i < MAX_PLAYERS; i++) {
            Player_SetAbsent(player++);
        }
    }
}

/* Notes which teams the computer plays. */
static void Match_FindComputerTeams(void) {
    u8 isComputer[2];
    u8 numComputers;
    u8 i;

    isComputer[0] = Player_IsComputer(&g_players[0]) && Player_IsComputer(&g_players[1]);
    isComputer[1] = Player_IsComputer(&g_players[2]) && Player_IsComputer(&g_players[3]);
    if (isComputer[0] && isComputer[1]) {
        g_match.computerTeams = COMPUTER_PLAYS_BOTH;
    } else if (!isComputer[0] && isComputer[1]) {
        g_match.computerTeams = COMPUTER_PLAYS_B;
    } else if (isComputer[0] && !isComputer[1]) {
        g_match.computerTeams = COMPUTER_PLAYS_A;
    } else if (!isComputer[0] && !isComputer[1]) {
        g_match.computerTeams = COMPUTER_PLAYS_NONE;
    }

    numComputers = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (Player_IsComputer(&g_players[i])) {
            numComputers++;
        }
    }
    g_match.isOnePerson = numComputers == 3;
}

/* Judges the rally, and adds it to the statistics and to the clip that the replays use: what won or lost the
   point (CLIP_...), and what is said over the replay (REPLAY_EVENT_...), partly by lot. */
static void Match_EndRally(void) {
    sBall *ball = &g_balls[g_ballInPlay];
    sClip *clip;
    int winner1;
    int winner2;
    int loser1;
    int loser2;

    if (g_teams[0].touches == 1) {
        Match_JudgeBall(ball, 1);
    } else if (g_teams[1].touches == 1) {
        Match_JudgeBall(ball, 0);
    } else if (ball->flags & BALL_TWO_TOUCHES) {
        g_match.winner = 1 - ball->playerLastHitIndex / 2;
        g_match.reason = RALLY_TWO_TOUCHES;
        g_match.bUseUmpire = 1;
    } else if (ball->flags & BALL_FOUR_TOUCHES) {
        g_match.winner = 1 - ball->playerLastHitIndex / 2;
        g_match.reason = RALLY_FOUR_TOUCHES;
        g_match.bUseUmpire = 1;
    } else {
        g_match.reason = RALLY_TOUCHED;
        if (g_teams[0].touches < TEAM_WAITS) {
            g_match.winner = 1;
        } else {
            g_match.winner = 0;
        }
    }
    if (g_game.flags & GAME_REPLAY) {
        return;
    }

    winner1 = g_match.winner * 2;
    winner2 = winner1 + 1;
    loser1 = winner1 ^ PLAYER_TEAM;
    loser2 = winner2 ^ PLAYER_TEAM;
    clip = &g_replays.clips[Replay_GetWorstClip()];
    if (g_match.isIceCourt == 0 && g_match.bUseUmpire != 0) {
        g_match.hasReaction = FALSE;
    } else {
        g_match.hasReaction = TRUE;
    }

    clip->flags = 0;
    if (g_stats.players[winner1].didAttack) {
        clip->flags = CLIP_ATTACK_WON;
        g_stats.players[winner1].attacksWon++;
    }
    if (g_stats.players[winner2].didAttack) {
        clip->flags |= CLIP_ATTACK_WON;
        g_stats.players[winner2].attacksWon++;
    }
    if (g_stats.players[loser1].didAttack) {
        g_stats.players[loser1].attacksLost++;
    }
    if (g_stats.players[loser2].didAttack) {
        g_stats.players[loser2].attacksLost++;
    }
    if (g_stats.players[winner1].didBlock) {
        clip->flags |= CLIP_BLOCK_WON;
        g_stats.players[winner1].blocksWon++;
    }
    if (g_stats.players[winner2].didBlock) {
        clip->flags |= CLIP_BLOCK_WON;
        g_stats.players[winner2].blocksWon++;
    }
    if (g_stats.players[loser1].didBlock) {
        clip->flags |= CLIP_BLOCK_LOST;
        g_stats.players[loser1].blocksLost++;
    }
    if (g_stats.players[loser2].didBlock) {
        clip->flags |= CLIP_BLOCK_LOST;
        g_stats.players[loser2].blocksLost++;
    }
    if (g_stats.players[winner1].didPickUp) {
        g_stats.players[winner1].pickUpsWon++;
    }
    if (g_stats.players[winner2].didPickUp) {
        g_stats.players[winner2].pickUpsWon++;
    }
    if (g_stats.players[loser1].didPickUp) {
        g_stats.players[loser1].pickUpsLost++;
    }
    if (g_stats.players[loser2].didPickUp) {
        g_stats.players[loser2].pickUpsLost++;
    }
    if (g_stats.players[winner1].didServe) {
        clip->flags |= CLIP_SERVE_WON;
        g_stats.players[winner1].servesWon++;
    }
    if (g_stats.players[winner2].didServe) {
        clip->flags |= CLIP_SERVE_WON;
        g_stats.players[winner2].servesWon++;
    }
    if (g_stats.players[loser1].didServe) {
        clip->flags |= CLIP_SERVE_LOST;
        g_stats.players[loser1].servesLost++;
    }
    if (g_stats.players[loser2].didServe) {
        clip->flags |= CLIP_SERVE_LOST;
        g_stats.players[loser2].servesLost++;
    }
    // BUG: Ball_SetMotion() has worked hitResult out again when the ball hit the ground. These two are about
    // where it comes down after the bounce: a ball that was in, and then bounces out, counts as out
    if (ball->hitResult == BALL_OVER_IN) {
        clip->flags |= CLIP_BALL_IN;
    }
    if (ball->hitResult < BALL_OVER_IN) {
        clip->flags |= CLIP_BALL_OUT;
    }
    if (g_teams[g_match.winner ^ 1].touches < 3) {
        clip->flags |= CLIP_FEW_TOUCHES;
    }
    if (g_game.time - g_serve.rallyTime > LONG_RALLY) {
        clip->flags |= CLIP_LONG_RALLY;
    }

    clip->secondEvent = REPLAY_EVENT_NONE;
    clip->firstEvent = REPLAY_EVENT_NONE;
    if ((clip->flags & (CLIP_ATTACK_WON | CLIP_BLOCK_LOST | CLIP_FEW_TOUCHES))
        == (CLIP_ATTACK_WON | CLIP_BLOCK_LOST | CLIP_FEW_TOUCHES)) {
        if (Random_GetFloat() < 0.3f) {
            clip->firstEvent = REPLAY_EVENT_ATTACK_WON;
        } else {
            clip->firstEvent = REPLAY_EVENT_BLOCK_LOST;
        }
    } else if ((clip->flags & (CLIP_ATTACK_WON | CLIP_FEW_TOUCHES)) == (CLIP_ATTACK_WON | CLIP_FEW_TOUCHES)) {
        clip->firstEvent = REPLAY_EVENT_ATTACK_WON;
    } else if (clip->flags & CLIP_ATTACK_WON) {
        if (Random_GetFloat() < 0.25f) {
            if (clip->flags & CLIP_BLOCK_LOST) {
                clip->firstEvent = REPLAY_EVENT_BLOCK_LOST;
            } else {
                clip->firstEvent = REPLAY_EVENT_ATTACK_WON;
            }
        } else {
            clip->firstEvent = REPLAY_EVENT_OTHER;
        }
    } else if ((clip->flags & (CLIP_BLOCK_WON | CLIP_FEW_TOUCHES)) == (CLIP_BLOCK_WON | CLIP_FEW_TOUCHES)) {
        clip->firstEvent = REPLAY_EVENT_BLOCK_WON;
    } else if (clip->flags & CLIP_BLOCK_WON) {
        if (Random_GetFloat() < 0.25f) {
            clip->firstEvent = REPLAY_EVENT_BLOCK_WON;
        } else {
            clip->firstEvent = REPLAY_EVENT_OTHER;
        }
    } else if (clip->flags & CLIP_BLOCK_LOST) {
        clip->firstEvent = REPLAY_EVENT_BLOCK_LOST;
    } else if (clip->flags & CLIP_SERVE_WON) {
        if (clip->flags & CLIP_FEW_TOUCHES) {
            clip->firstEvent = REPLAY_EVENT_SERVE_WON;
        } else {
            clip->firstEvent = REPLAY_EVENT_OTHER;
        }
    } else if (clip->flags & CLIP_SERVE_LOST) {
        clip->firstEvent = REPLAY_EVENT_SERVE_LOST;
    } else if (clip->flags & CLIP_BALL_IN) {
        clip->firstEvent = REPLAY_EVENT_BALL_IN;
    } else {
        clip->firstEvent = REPLAY_EVENT_OTHER;
    }
    if ((clip->flags & CLIP_LONG_RALLY) && Random_GetFloat() < 0.7f) {
        clip->secondEvent = REPLAY_EVENT_LONG_RALLY;
    } else if (clip->firstEvent < REPLAY_EVENT_BLOCK_LOST) {
        if (Random_GetFloat() < 0.4f) {
            clip->secondEvent = REPLAY_EVENT_9;
        }
    } else {
        if (Random_GetFloat() < 0.3f) {
            clip->secondEvent = REPLAY_EVENT_10;
        }
    }
    clip->eventTime = ball->playerHitTime;
}

/* Gives the rally on the ice court to its winner: points only count once the ice has broken. */
static void Match_AddPointOnIce(void) {
    u8 winner = g_match.winner;
    u8 loser = winner ^ 1;
    s16 set = g_match.set;

    if (g_iceCourt.isBroken) {
        g_match.scores[set].points[winner]++;
    }
    g_stats.streaks[winner].current++;
    g_stats.streaks[1 - winner].current = 0;
    if (g_stats.streaks[winner].longest < g_stats.streaks[winner].current) {
        g_stats.streaks[winner].longest = g_stats.streaks[winner].current;
    }
    if (g_match.scores[set].points[winner] > g_match.pointsToWin[set] - 1
        && g_match.scores[set].points[winner] >= g_match.scores[set].points[loser] + g_match.lead) {
        u8 i;
        u8 setsWon = 0;

        for (i = 0; i < g_match.set + 1; i++) {
            if (g_match.scores[i].points[winner] > g_match.scores[i].points[loser]) {
                setsWon++;
            }
        }
        if (setsWon > g_match.numSets / 2 || setsWon == g_match.numSets) {
            g_match.isMatchOver = TRUE;
        } else {
            g_match.isSetOver = TRUE;
        }
    } else {
        g_match.isPointOver = TRUE;
    }
    if (winner == g_match.servingTeam) {
        g_match.numServes++;
    } else {
        g_match.numServes = 1;
    }
}

/* Gives the rally to its winner, and finds whether the set or the match is over. The teams change sides every
   7 points, or 5 in the last set. */
static void Match_AddPoint(void) {
    u8 winner = g_match.winner;
    u8 loser = winner ^ 1;
    s16 set = g_match.set;
    u8 points;

    g_stats.streaks[winner].current++;
    g_stats.streaks[1 - winner].current = 0;
    g_match.scores[set].points[winner]++;
    if (g_stats.streaks[winner].longest < g_stats.streaks[winner].current) {
        g_stats.streaks[winner].longest = g_stats.streaks[winner].current;
    }
    if (g_match.scores[set].points[winner] > g_match.pointsToWin[set] - 1
        && g_match.scores[set].points[winner] >= g_match.scores[set].points[loser] + g_match.lead) {
        u8 i;
        u8 setsWon = 0;

        for (i = 0; i < g_match.set + 1; i++) {
            if (g_match.scores[i].points[winner] > g_match.scores[i].points[loser]) {
                setsWon++;
            }
        }
        if (setsWon > g_match.numSets / 2 || setsWon == g_match.numSets) {
            g_match.isMatchOver = TRUE;
        } else {
            g_match.isSetOver = TRUE;
        }
    } else {
        g_match.isPointOver = TRUE;
        if (g_match.numSets == g_match.set + 1) {
            g_match.pointsPerSide = 5;
        } else {
            g_match.pointsPerSide = 7;
        }
        points = g_match.scores[g_match.set].points[0] + g_match.scores[g_match.set].points[1];
        g_match.isSideChange = points % g_match.pointsPerSide == 0;
    }
    if (winner == g_match.servingTeam) {
        g_match.numServes++;
    } else {
        g_match.numServes = 1;
    }
}

/* Which team does a camera of the celebrations see? `cam` is an index into g_matchCameraNames. Nothing calls
   it. (prototype name) */
u8 VB_SMG_GetVisibleCelebTeam(u32 cam) {
    u8 team;

    if (cam < 4) {
        team = Team_IsFarSide(0) ? 0 : 1;
    } else {
        team = Team_IsFarSide(0) ? 1 : 0;
    }
    return team;
}

/* Does the next point give the set to this team? */
static int Match_IsSetPoint(u8 team) {
    u8 otherTeam = team ^ 1;
    u8 points = g_match.scores[g_match.set].points[team] + 1;

    if (points >= g_match.pointsToWin[g_match.set]
        && points >= g_match.scores[g_match.set].points[otherTeam] + g_match.lead) {
        return TRUE;
    }
    return FALSE;
}

/* Does one more set give the match to this team? */
static int Match_IsLastSet(u8 team) {
    u8 otherTeam = team ^ 1;
    u8 setsWon = 0;
    u8 i;
    u8 sets;

    for (i = 0; i < g_match.set; i++) {
        if (g_match.scores[i].points[team] > g_match.scores[i].points[otherTeam]) {
            setsWon++;
        }
    }
    sets = setsWon + 1;
    if (sets == g_match.numSets / 2 + 1) {
        return TRUE;
    } else {
        return FALSE;
    }
}

/* Is the score level, with a set that can be won by two points only? */
static int Match_IsDeuce(void) {
    u8 set = g_match.set;
    u8 points = g_match.scores[set].points[0];

    return points == g_match.scores[set].points[1] && points > g_match.pointsToWin[set] - 2;
}

/* Notes what is at stake in the next rally. */
static void Match_FindSituation(void) {
    g_match.situation &= ~SITUATION_SET_POINT_A;
    g_match.situation &= ~SITUATION_MATCH_POINT_A;
    g_match.situation &= ~SITUATION_SET_POINT_B;
    g_match.situation &= ~SITUATION_MATCH_POINT_B;
    g_match.situation &= ~SITUATION_DEUCE;
    if (g_match.isPointOver) {
        if (Match_IsSetPoint(0)) {
            if (Match_IsLastSet(0)) {
                g_match.situation |= SITUATION_MATCH_POINT_A;
            } else {
                g_match.situation |= SITUATION_SET_POINT_A;
            }
        } else if (Match_IsSetPoint(1)) {
            if (Match_IsLastSet(1)) {
                g_match.situation |= SITUATION_MATCH_POINT_B;
            } else {
                g_match.situation |= SITUATION_SET_POINT_B;
            }
        } else if (Match_IsDeuce()) {
            g_match.situation |= SITUATION_DEUCE;
        } else if (g_match.winner == 0) {
            g_match.situation |= SITUATION_POINT_A;
        } else {
            g_match.situation |= SITUATION_POINT_B;
        }
    }
}

/* The menu of the pause: PAUSE_MENU_MATCH in a rally, where START opens it. At the end (GSTATE_MATCH_OVER),
   PAUSE_MENU_MATCH_OVER for an exhibition and PAUSE_MENU_MINI_GAME_OVER for the ice court, which open by
   themselves. PAUSE_MENU_NONE otherwise. */
static int Match_GetPauseMenu(void) {
    switch (g_match.state) {
        case GSTATE_MATCH_RALLY:
            return PAUSE_MENU_MATCH;
        case GSTATE_MATCH_OVER:
            if (g_setup.type == SETUP_EXHIBITION) {
                return PAUSE_MENU_MATCH_OVER;
            }
            if (g_game.subGame == SUB_GAME_MATCH) {
                return PAUSE_MENU_MINI_GAME_OVER;
            }
            break;
    }
    return PAUSE_MENU_NONE;
}

/* Makes a player stand still, with nothing to do and no script, and puts his ball back in the game. */
void Match_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    g_game.playerMode->reset(player, PSTATE_STAND);
    player->action = ACT_NONE;
    VB_Script_PlyrDoScript(player, NULL);
    gVBPlyrHit[index].flags = 0;
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    VB_Anim_Init(&player->anim, player->skel, &gPlyrAnimOut[index]);
    player->anim.flags |= PLANIM_KEEPS_HEIGHT;
    VB_Anim_Construct(&player->anim, &g_anims[Player_GetSex(player)][ANIM_STAND_NO_BALL], g_game.time);
    VB_Plyr_AnimSet(player, ANIM_STAND_NO_BALL, 0, 1, TRUE, player->rate);
    PlayerAnim_EndBlend(&player->anim);
}

/* Did anybody press one of `buttons`? In a demonstration nobody does. */
static int Match_WasPressed(int buttons) {
    if (g_setup.demoFlags) {
        return FALSE;
    }
    if (Controls_WasPressed(&g_controls.pad[0], buttons)) {
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[1], buttons)) {
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[2], buttons)) {
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[3], buttons)) {
        return TRUE;
    }
    return FALSE;
}

/* Did anybody press one of `buttons`? In a demonstration nobody does. Only calls Match_WasPressed().
   (invented name) */
int Match_WasButtonPressed(int buttons) {
    return Match_WasPressed(buttons);
}

/* Did anybody let go of `buttons`: was one of them held on his pad, and now none is? In a demonstration
   nobody does. */
int Match_WasReleased(int buttons) {
    if (g_setup.demoFlags) {
        return FALSE;
    }
    if (Controls_WasReleased(&g_controls.pad[0], buttons)) {
        return TRUE;
    }
    if (Controls_WasReleased(&g_controls.pad[1], buttons)) {
        return TRUE;
    }
    if (Controls_WasReleased(&g_controls.pad[2], buttons)) {
        return TRUE;
    }
    if (Controls_WasReleased(&g_controls.pad[3], buttons)) {
        return TRUE;
    }
    return FALSE;
}

/* Does anybody hold one of `buttons`? In a demonstration nobody does. Nothing calls it. */
int Match_IsHeld(int buttons) {
    if (g_setup.demoFlags) {
        return FALSE;
    }
    if (Controls_IsHeld(&g_controls.pad[0], buttons)) {
        return TRUE;
    }
    if (Controls_IsHeld(&g_controls.pad[1], buttons)) {
        return TRUE;
    }
    if (Controls_IsHeld(&g_controls.pad[2], buttons)) {
        return TRUE;
    }
    if (Controls_IsHeld(&g_controls.pad[3], buttons)) {
        return TRUE;
    }
    return FALSE;
}

/* Is this a demonstration that has none of `flags` in its g_setup.demoFlags? Nothing calls it.
   (invented name) */
int Match_IsDemoWithout(u32 flags) {
    if (g_setup.demoFlags == 0) {
        return FALSE;
    }
    return (g_setup.demoFlags & flags) == 0;
}

/* Has the wipe after the view of the beach covered the screen? A demonstration does not wait for it, or, with
   bit 0 of g_setup.demoFlags, stays at the beach. (prototype name) */
static int VB_SMGTransTest_IntroPlyr0(void) {
    if (g_setup.demoFlags & 1) {
        return FALSE;
    }
    if (g_setup.demoFlags) {
        return TRUE;
    }
    return Match_IsWipeDone();
}

/* Is a player's introduction over: everything loaded, and the wipe or the script done? A demonstration does
   not wait, unless bit 1 of g_setup.demoFlags is set. (prototype name) */
static int VB_SMGTransTest_IntroPlyr(void) {
    if (g_setup.demoFlags && !(g_setup.demoFlags & 2)) {
        return TRUE;
    }
    return Res_IsQueueEmpty() && (g_match.isWipeDone || Script_IsDone());
}

/* Is the match over, and the wipe done? (prototype name) */
static int VB_SMGTransTest_MatchDone(void) {
    return g_match.isMatchOver && Match_IsWipeDone();
}

/* Is the match over, on the ice court? It does not wait for a wipe. (invented name) */
static int Match_IsOverOnIce(void) {
    return g_match.isMatchOver && g_match.isIceCourt;
}

/* Are they loaded: the animations of the script that were asked for until now, and those that the pair plays?
   (invented name) */
static int Match_IsIceEndLoaded(void) {
    return Script_IsLoaded() && Match_AreAnimsLoaded();
}

/* Is the match over, and has the script ended or was CROSS or START pressed? (invented name) */
static int Match_IsIceFallDone(void) {
    if (g_match.isMatchOver
        && (Script_IsDone() || Match_WasButtonPressed(BUTTON_CROSS)
            || Match_WasButtonPressed(BUTTON_START))) {
        return TRUE;
    }
    return FALSE;
}

/* Are the animations of the pair about to end, or was CROSS or START pressed? (invented name) */
static int Match_IsIceWinDone(void) {
    return Match_IsAnimEnding(6) || Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* Is the set over, and the wipe done (or a demo running)? (prototype name) */
static int VB_SMGTransTest_SetDone(void) {
    return g_match.isSetOver && (Match_IsWipeDone() || g_setup.demoFlags);
}

/* Always true: the next set starts at once. (prototype name) */
static int VB_SMGTransTest_NewSet(void) {
    return TRUE;
}

/* Has the wipe into the new match finished? (prototype name) */
static int VB_SMGTransTest_NewMatch(void) {
    return Match_IsWipeDone();
}

/* Always true, but no state uses this transition. (prototype name) */
static int VB_SMGTransTest_Rest(void) {
    return TRUE;
}

/* Is the point over and the wipe done, and are the pictures of the beach and of the statistics gone? A
   demonstration does not wait for the pictures. (prototype name) */
static int VB_SMGTransTest_PreServePause(void) {
    if (g_match.isPointOver && Match_IsWipeDone() && (VB_Hud_FEdone() || g_setup.demoFlags)) {
        return TRUE;
    }
    return FALSE;
}

/* Is the point over, and the wipe done? (prototype name) */
static int VB_SMGTransTest_PreServeFromPlaying(void) {
    if (g_match.isPointOver && Match_IsWipeDone()) {
        return TRUE;
    }
    return FALSE;
}

/* Always true: the rally follows the new serve at once. (prototype name) */
static int VB_SMGTransTest_PlayingRally(void) {
    return TRUE;
}

/* Has the rally ended? (prototype name) */
static int VB_SMGTransTest_FinishedRally(void) {
    return !g_match.bPlayingRally;
}

/* Is the pause over: its time ended, or START or CROSS pressed in its last 1.5 seconds? (prototype name) */
static int VB_SMGTransTest_FinishedPause(void) {
    if (g_game.time > g_match.endTime) {
        return TRUE;
    }
    if (g_game.time > g_match.endTime - 1500) {
        if (Match_WasButtonPressed(BUTTON_START) || Match_WasButtonPressed(BUTTON_CROSS)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Once the wipe is done: is the rally shown again? Half of the time, if there is a replay to show; never on
   the ice court, nor with the replays switched off. (prototype name) */
static int VB_SMGTransTest_ReplayRequired(void) {
    if (!g_switches.Replays) {
        return FALSE;
    }
    if (g_match.isIceCourt) {
        return FALSE;
    }
    if (!Match_IsWipeDone()) {
        return FALSE;
    }
    if (Random_GetFloat() < 0.5f) {
        return FALSE;
    }
    return g_match.bReplayToPlay;
}

/* Is the wipe done? It comes after VB_SMGTransTest_ReplayRequired(), when that one shows no replay.
   (prototype name) */
static int VB_SMGTransTest_NoReplayRequired(void) {
    if (Match_IsWipeDone()) {
        return TRUE;
    }
    return FALSE;
}

/* Have the replays ended? (prototype name) */
static int VB_SMGTransTest_ReplaysComplete(void) {
    return g_match.bReplayToPlay == 0;
}

/* Is the pause over, as VB_SMGTransTest_FinishedPause() asks, and does the umpire explain the point?
   (prototype name) */
static int VB_SMGTransTest_FinishedPauseUmpire(void) {
    if (g_game.time > g_match.endTime) {
        return g_match.bUseUmpire;
    }
    if (g_game.time > g_match.endTime - 1500
        && (Match_WasButtonPressed(BUTTON_START) || Match_WasButtonPressed(BUTTON_CROSS))) {
        return g_match.bUseUmpire;
    }
    return FALSE;
}

/* Has the replay of the rally ended? (prototype name) */
static int VB_SMGTransTest_FinishedReplayRally(void) {
    return g_match.bPlayingReplayRally == 0;
}

/* Starts the wipe after a replay, and waits for it. (prototype name) */
static int VB_SMGTransTest_FinishedReplay(void) {
    Match_UpdateWipe(TRUE);
    return Match_IsWipeDone();
}

/* Does the game go on with no reaction of a team? There is none once a replay was shown, nor after a point
   that the umpire decides, which never happens on the ice court. (invented name) */
static int Match_IsReactionSkipped(void) {
    return g_match.hasReaction == 0;
}

/* Is the wipe after a reaction, or after a change of sides, done? (invented name) */
static int Match_IsSceneWipeDone(void) {
    return Match_IsWipeDone();
}

/* Are the reactions loaded, unless the teams change sides? (prototype name) */
static int VB_SMGTransTest_TeamA_Reaction(void) {
    if (g_match.isSideChange) {
        return FALSE;
    }
    return Match_AreAnimsLoaded();
}

/* Has the reaction ended, or was START or CROSS pressed? No state uses this transition. (prototype name) */
static int VB_SMGTransTest_TeamB_Reaction(void) {
    if ((Script_IsDone() && Match_IsAnimEnding(6)) || Match_WasButtonPressed(BUTTON_START)
        || Match_WasButtonPressed(BUTTON_CROSS)) {
        return TRUE;
    }
    return FALSE;
}

/* Has the umpire finished, or was START or CROSS pressed? (prototype name) */
static int VB_SMGTransTest_FinishedUmpire(void) {
    if (Umpire_IsIdle() || Match_WasButtonPressed(BUTTON_START) || Match_WasButtonPressed(BUTTON_CROSS)) {
        return TRUE;
    }
    return FALSE;
}

/* Do the teams change sides after this point, and are the animations of that scene loaded? Never on the ice
   court. (prototype name) */
static int VB_SMGTransTest_SwitchSides(void) {
    if (g_match.isIceCourt == 0 && g_match.isPointOver && g_match.isSideChange && Script_IsLoaded()) {
        return TRUE;
    }
    return FALSE;
}

/* Has the time before the serve ended? (prototype name) */
static int VB_SMGTransTest_NewServe(void) {
    return g_game.time > g_match.endTime;
}

/* Is there a clip to show after the match? Chooses the first one. (prototype name) */
static int VB_SMGTransTest_ReplayMontage(void) {
    int clip = Replay_FindClip(TRUE, -1);

    if (clip == -1) {
        return FALSE;
    }
    g_replays.clip = clip;
    g_match.bReplayToPlay = TRUE;
    return TRUE;
}

/* Is this the ice court? The statistics would come without the replays, but its match never ends here:
   Match_IsOverOnIce() takes it another way first. (invented name) */
static int Match_IsOnIce(void) {
    return g_match.isIceCourt;
}

/* Always true. Nothing calls it. (prototype name) */
int VB_SMGTransTest_TeamStats(void) {
    return TRUE;
}

/* Was CROSS or START pressed, after a match that unlocked something? The next screen shows what.
   (invented name) */
static int Match_IsTimeForUnlocked(void) {
    return (g_match.outcome & OUTCOME_UNLOCKED) && Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* Was CROSS or START pressed, or did the menu of the save just close, after a match of the arcade? (invented
   name) */
static int Match_IsTimeForArcadeOutcome(void) {
    return (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || s_isAfterSave)
           && (g_match.outcome & OUTCOME_ARCADE);
}

/* Was it the bonus match of the arcade, won or lost? Returns the flag, and not TRUE. (invented name) */
static int Match_WasBonusMatch(void) {
    return g_match.outcome & OUTCOME_ARCADE_BONUS;
}

/* Did the match that was won open the bonus match of the arcade, the seventh? (invented name) */
static int Match_HasOpenedBonusMatch(void) {
    return (g_match.outcome & OUTCOME_ARCADE_WON) && g_setup.arcade.match == ARCADE_MATCHES;
}

/* Is the wipe after the cup of the arcade done? (invented name) */
static int Match_IsArcadeCupDone(void) {
    return Match_IsWipeDone();
}

/* Is the time of the new challenger's message over, or was CROSS or START pressed? It also tests
   `s_isAfterSave`, which is never set in this state. (invented name) */
static int Match_IsNewChallengerDone(void) {
    return g_game.time > g_match.endTime || Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)
           || s_isAfterSave;
}

/* Always true: the last choice after a match of the arcade, which goes on to the next match.
   (invented name) */
static int Match_Always(void) {
    return TRUE;
}

/* Was a match of the arcade lost, before the bonus one? Returns the flag, and not TRUE. (invented name) */
static int Match_IsContinueOffered(void) {
    return g_match.outcome & OUTCOME_ARCADE_LOST;
}

/* Was START pressed, to use a continue? (invented name) */
static int Match_WasContinueUsed(void) {
    return Match_WasButtonPressed(BUTTON_START);
}

/* Has the countdown of the continue left the screen? Then the game is over. (invented name) */
static int Match_IsCountDownOver(void) {
    return !Hud_IsShown(HUD_COUNT_DOWN);
}

/* Did the match win a tournament of the tour, and was CROSS or START pressed or did the menu of the save just
   close? (invented name) */
static int Match_IsTimeForTournamentCup(void) {
    return (g_match.outcome & OUTCOME_TOURNAMENT_WON)
           && (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || s_isAfterSave);
}

/* Did the match win the whole tour, and was CROSS or START pressed or did the menu of the save just close?
   (invented name) */
static int Match_IsTimeForTourCup(void) {
    return (g_match.outcome & OUTCOME_TOUR_WON)
           && (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || s_isAfterSave);
}

/* Is OUTCOME_10 set, and was CROSS or START pressed or did the menu of the save just close? Never:
   Setup_EndMatch() does not set that flag. */
static int func_00179F60(void) {
    return (g_match.outcome & OUTCOME_10)
           && (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || s_isAfterSave);
}

/* Was CROSS or START pressed, or did the menu of the save just close? Leads back to the front end. (invented
   name) */
static int Match_IsTimeToLeave(void) {
    return Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || s_isAfterSave;
}

/* Is the time of the game over message past? (invented name) */
static int Match_IsGameOverDone(void) {
    return g_game.time > g_match.endTime;
}

/* After the bonus match of the arcade: was CROSS or START pressed, or are the animations of the pair about to
   end? They count as ended if the pair does not play them. Leads to the credits. (invented name) */
static int Match_IsBonusEndDone(void) {
    return Match_IsAnimEnding(6) || Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* A cup of the tour is shown: is the scene done, or was CROSS or START pressed? (invented name) */
static int Match_IsTourCupDone(void) {
    return g_match.isSceneDone || Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* Always false: the way from the introductions straight to the statistics is shut. (invented name) */
static int Match_Never(void) {
    return FALSE;
}

/* Is it time to save: was CROSS or START pressed, after a match of the tour or one of the arcade that
   unlocked something? (invented name) */
static int Match_IsTimeToSave(void) {
    if (!Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)) {
        return FALSE;
    }
    if (g_setup.type == SETUP_TOUR) {
        return TRUE;
    }
    if (g_setup.type == SETUP_ARCADE && gUnlockQueueLength) {
        return TRUE;
    }
    return FALSE;
}

/* Has the menu of the save closed? It does not ask whether the save worked. (invented name) */
static int Match_IsSaveDone(void) {
    return g_isSaveDone;
}

/* Was CROSS or START pressed, after a match of the tour? It would lead back to the front end, but
   Match_IsTimeToSave() asks the same before it, and leads to the save. (invented name) */
static int Match_IsTimeToLeaveTour(void) {
    return g_setup.type == SETUP_TOUR && Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* Was CROSS pressed? START does not count here. (prototype name) */
static int VB_SMGTransTest_PlyrStats(void) {
    return Match_WasButtonPressed(BUTTON_CROSS);
}

/* Was START pressed, to skip the introductions and the rules? In a demonstration it never is.
   (invented name) */
static int Match_IsIntroSkipped(void) {
    if (g_setup.demoFlags) {
        return FALSE;
    }
    return Match_WasButtonPressed(BUTTON_START);
}

/* Was CROSS or START pressed? The last way out of the statistics, when the match brought nothing else to
   show. (invented name) */
static int Match_IsStatsDone(void) {
    return Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* Shows the beach before the match. In a demonstration it starts at once. */
static void Match_EnterVenue(void) {
    Wipe_Reset();
    Controls_ClearAll();
    g_match.cup = NULL;
    gUnlockQueueLength = 0;
    Res_ResetQueue();
    Controls_SetCameraPads(ALL_PADS);
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    VB_Plyrs_ResetToStartState();
    if (g_setup.demoFlags == 0) {
        g_switches.freecam_noHud = 2;
        g_switches.isOnCourt = 0;
        VB_Game_ToggleFreecamNoHud();
        VB_Game_DisableReplays();
        Hud_DrawBlack();
        VB_Res_LoadFE();
        Load_LoadLevelPictures(g_levelNames[g_setup.levelArchive]);
        VB_Hud_Clear(0);
        Hud_Show(HUD_VENUE);
        Wipe_SetKind(WIPE_NONE);
        Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
        Cameras_StartAnim(g_game.systemTime);
        AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
        IgMenu_OpenFirst(gpIntroScreen);
        IgMenu_ShowAfterLoading();
        Hud_Show(HUD_SKIP);
        Hud_Show(HUD_NEXT);
        Sway_SetTime(g_game.systemTime);
        Fx_Set(FX_FLYBY);
        gDrawChars = 0;
        Match_SetPresent(FALSE);
        g_game.shown &= ~GAME_SHOWS_MARKS;
        Match_FindComputerTeams();
        g_match.isIceCourt = g_game.subGame == SUB_GAME_MATCH;
        g_match.lead = g_match.isIceCourt ? 0 : 2;
        Script_Load(g_scriptMatchPlayer1, 4);
        VB_Plyr_SetAllPlyrCol(FALSE);
        Match_ResetPlayer(0);
        Match_ResetPlayer(1);
        Match_ResetPlayer(2);
        Match_ResetPlayer(3);
        VB_BallDisableAll();
        VB_Game_StoreState(&g_snapshot);
        g_match.isSceneDone = TRUE;
        Marks_EnableArrow(0);
        Marks_DisableArrow(1);
        Music_Set(MUSIC_LOADING, g_setup.levelArchive);
        Sound_PlayLevelName(g_setup.levelArchive);
        Sound_PlayLevelIntro(g_setup.levelArchive);
        Waves_Reset();
        switch (g_setup.type) {
            case SETUP_EXHIBITION:
                Hud_SetVenueText(TEXT_EXHIBITION);
                break;
            case SETUP_TOUR:
                Hud_SetVenueText(TEXT_TOURNAMENT);
                g_match.tournament = g_setup.tournament;
                break;
            case SETUP_ARCADE:
                Hud_SetVenueText(TEXT_ARCADE);
                break;
            default:
                if (g_match.isIceCourt) {
                    Hud_SetVenueText(TEXT_ICE_COURT);
                }
                break;
        }
        g_match.endTime = g_game.time + 60000;
        Match_SetWipe(WIPE_BLACK);
    } else {
        if (g_setup.demoFlags & 1) {
            Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
            Cameras_StartAnim(g_game.systemTime);
            gDrawChars = 0;
            Effect_ResetAll(1, g_game.time);
            Match_SetPresent(FALSE);
            g_switches.isOnCourt = 0;
        } else {
            VB_Hud_Clear(0);
            gDrawChars = 0;
            Match_SetPresent(FALSE);
            g_switches.isOnCourt = 1;
            Match_FindComputerTeams();
            g_match.lead = 2;
            VB_Game_DisableReplays();
            VB_Res_LoadFE();
            VB_Plyr_SetAllPlyrCol(FALSE);
            Match_ResetPlayer(0);
            Match_ResetPlayer(1);
            Match_ResetPlayer(2);
            Match_ResetPlayer(3);
            VB_BallDisableAll();
            VB_Game_StoreState(&g_snapshot);
            g_match.isSceneDone = TRUE;
            Marks_EnableArrow(0);
            Marks_DisableArrow(1);
            Music_Set(MUSIC_LOADING, g_setup.levelArchive);
            Sound_PlayLevelName(g_setup.levelArchive);
            Sound_PlayLevelIntro(g_setup.levelArchive);
            Waves_Reset();
            g_match.isSceneDone = TRUE;
        }
        AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
        Match_FindComputerTeams();
        g_match.isIceCourt = g_game.subGame == SUB_GAME_MATCH;
        g_match.lead = g_match.isIceCourt ? 0 : 2;
        VB_Game_DisableReplays();
        Hud_DrawBlack();
        VB_Res_LoadFE();
        VB_Hud_Clear(0);
        VB_Plyr_SetAllPlyrCol(FALSE);
        Match_ResetPlayer(0);
        Match_ResetPlayer(1);
        Match_ResetPlayer(2);
        Match_ResetPlayer(3);
        VB_BallDisableAll();
        VB_Game_StoreState(&g_snapshot);
    }
}

/* Introduces the first player, alone. */
static void Match_EnterPlayer1(void) {
    g_switches.isOnCourt = 1;
    gDrawChars = 1;
    Fx_Set(FX_NORMAL);
    Controls_WaitRelease(BUTTON_START);
    Controls_WaitRelease(BUTTON_CROSS);
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Player_SetPresent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Sound_StopVoices();
    Sound_StopSpeech();
    Sound_PlayFirstVoice(0, 1);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Wipe_SetKind(WIPE_BLACK);
    PlayerAnim_FreeClock(&g_players[0].anim);
    Match_ClearCourt();
    Script_Start(g_scriptMatchPlayer1);
    Hud_Show(HUD_STATS);
    Hud_Show(HUD_SKIP);
    Hud_Show(HUD_NEXT);
    VB_Hud_SetNames(&g_players[0], &g_players[1], &g_players[2], &g_players[3]);
    VB_Hud_SetPlyrStats(&g_players[0]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the second player. The first one stays present. */
static void Match_EnterPlayer2(void) {
    g_switches.isOnCourt = 1;
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 0);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Player_SetPresent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Sound_StopVoices();
    Sound_PlayFirstVoice(1, 1);
    Sound_StopEmitters(1);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Wipe_SetKind(WIPE_BLACK);
    PlayerAnim_FreeClock(&g_players[1].anim);
    Script_Start(g_scriptMatchPlayer2);
    VB_Hud_SetPlyrStats(&g_players[1]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the third player. The first one goes, and the second stays present. */
static void Match_EnterPlayer3(void) {
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 0);
    VB_Plyr_SetLOD(&g_players[2], 0);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Player_SetAbsent(&g_players[0]);
    Player_SetPresent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Sound_StopVoices();
    Sound_PlayFirstVoice(2, 1);
    Sound_StopEmitters(1);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Wipe_SetKind(WIPE_BALL);
    PlayerAnim_FreeClock(&g_players[2].anim);
    Script_Start(g_scriptMatchPlayer3);
    VB_Hud_SetPlyrStats(&g_players[2]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the fourth player. The first two go, and the third stays present. */
static void Match_EnterPlayer4(void) {
    g_switches.isOnCourt = 1;
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 0);
    VB_Plyr_SetLOD(&g_players[3], 0);
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetPresent(&g_players[3]);
    Sound_StopVoices();
    Sound_PlayFirstVoice(3, 1);
    Sound_StopEmitters(1);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Wipe_SetKind(WIPE_BLACK);
    PlayerAnim_FreeClock(&g_players[3].anim);
    Script_Start(g_scriptMatchPlayer4);
    VB_Hud_SetPlyrStats(&g_players[3]);
    g_match.isWipeDone = FALSE;
}

/* Shows how many sets and points are played. */
static void Match_EnterRules(void) {
    g_switches.isOnCourt = 0;
    Fx_Set(FX_FLYBY);
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Script_Start(g_scriptMatchRules);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Cameras_StartAnim(g_game.systemTime);
    AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
    Hud_SetRules(g_match.numSets, g_match.pointsToWin[0]);
    Hud_Show(HUD_MATCH_PLAYERS);
    if (!g_match.isIceCourt) {
        Hud_Show(HUD_MATCH_RULES);
    }
    Hud_Hide(HUD_STATS);
    gDrawChars = 0;
    Match_SetWipe(WIPE_BALL);
    g_match.endTime = g_game.time + 60000;
}

/* Before the match: ends the scripts and the voices of the introductions, and waits for a wipe.
   (prototype name) */
static void VB_SMGEntry_PreMatch(void) {
    VB_Plyr_SetAllPlyrCol(TRUE);
    Script_Start(NULL);
    VB_Script_PlyrDoScript(&g_players[0], NULL);
    VB_Script_PlyrDoScript(&g_players[1], NULL);
    VB_Script_PlyrDoScript(&g_players[2], NULL);
    VB_Script_PlyrDoScript(&g_players[3], NULL);
    Hud_Hide(HUD_STATS);
    Match_SetWipe(WIPE_BALL);
    VB_Hud_SetNames(&g_players[0], &g_players[1], &g_players[2], &g_players[3]);
    Sound_StopVoices();
    Sound_StopSpeech();
    Sound_StopLevelJingles();
}

/* Starts the match: no set was played, and the first server is drawn by lot. */
static void Match_StartMatch(void) {
    Stats_Clear();
    Replay_ForgetClips();
    gDrawChars = 1;
    g_ballInPlay = 0;
    g_balls[0].flags |= BALL_ENABLED;
    Fx_Set(FX_NORMAL);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
    g_match.fsm = &g_matchFsm;
    g_match.state = GSTATE_MATCH_START_MATCH;
    g_match.situation = 0;
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    Hud_Hide(HUD_SKIP);
    Hud_Hide(HUD_NEXT);
    g_match.set = -1;
    g_match.startTime = g_game.time;
    VB_Plyrs_ResetToStartState();
    VB_Hud_SetSets(0, 0);
    g_match.isSetOver = TRUE;
    g_match.residualInterest = 128.0f;
    g_match.residualHappy[0] = 128.0f;
    g_match.residualHappy[1] = 128.0f;
    g_match.levels.all = 128.0f;
    g_match.levels.teams[0] = 128.0f;
    g_match.levels.teams[1] = 128.0f;
    g_match.levels.modifyHappy[0] = 128.0f;
    g_match.levels.modifyHappy[1] = 128.0f;
    g_match.unk88 = 48.0f;
    g_match.unk8C = -48.0f;
    g_match.unk80 = 16.0f;
    g_match.unk84 = -16.0f;
    g_match.firstServer = Random_GetBool();
    Sound_StopEmitters(0);
}

/* Starts a set. The serve goes to the other team than in the last one, or is drawn by lot in the last set. */
static void Match_StartSet(void) {
    u8 i;
    u8 setsWon = 0;

    Fx_Set(FX_NORMAL);
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    g_match.set++;
    g_match.scores[g_match.set].points[0] = 0;
    g_match.scores[g_match.set].points[1] = 0;
    VB_Hud_SetScore(0, 0);
    for (i = 0; i < g_match.set; i++) {
        if (g_match.scores[i].points[0] > g_match.scores[i].points[1]) {
            setsWon++;
        }
    }
    VB_Hud_SetSets(setsWon, g_match.set - setsWon);
    if (g_match.numSets == g_match.set + 1) {
        g_match.servingTeam = g_match.winner = g_match.firstServer = Random_GetBool();
    } else {
        g_match.servingTeam = g_match.winner = g_match.firstServer ^ (g_match.set & 1);
    }
    g_match.levels.modifyHappy[0] = g_match.residualHappy[0] + setsWon * g_match.unk88
                             + (g_match.set - setsWon) * g_match.unk8C;
    g_match.levels.modifyHappy[1] = g_match.residualHappy[1] + setsWon * g_match.unk8C
                             + (g_match.set - setsWon) * g_match.unk88;
    g_match.isPointOver = TRUE;
    if (g_match.isIceCourt) {
        IceCourt_Reset(g_game.time);
    }
}

/* Gives the ball to the server. The serve passes to the partner each time a team wins it back. */
static void Match_EnterServe(void) {
    u16 set;

    Ball_ResetTrails(&g_balls[0]);
    g_marks.aimAlpha[0] = 0;
    g_marks.aimAlpha[1] = 0;
    g_marks.aimAlpha[2] = 0;
    g_marks.aimAlpha[3] = 0;
    g_marks.ringAlpha[0] = 0;
    g_marks.ringAlpha[1] = 0;
    g_marks.ringAlpha[2] = 0;
    g_marks.ringAlpha[3] = 0;
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    VB_FXPlyrReset(&g_players[0], g_game.time);
    VB_FXPlyrReset(&g_players[1], g_game.time);
    VB_FXPlyrReset(&g_players[2], g_game.time);
    VB_FXPlyrReset(&g_players[3], g_game.time);
    VB_FXBallReset(MAX_BALLS, g_game.time);
    g_switches.isOnCourt = 1;
    g_match.endTime = g_game.time + 1000;
    if (g_match.isIceCourt == 0) {
        VB_Game_EnableReplays();
    } else {
        VB_Game_DisableReplays();
    }
    Rdr_FXRender(1);
    g_game.shown |= GAME_SHOWS_MARKS;
    if (g_match.bPlayingReplayRally == 0) {
        VB_Plyr_SetLOD(&g_players[0], 1);
        VB_Plyr_SetLOD(&g_players[1], 1);
        VB_Plyr_SetLOD(&g_players[2], 1);
        VB_Plyr_SetLOD(&g_players[3], 1);
    } else {
        VB_Plyr_SetLOD(&g_players[0], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[1], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[2], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[3], SKIN_BY_DISTANCE);
    }
    gbPlayerCollisionsDisabled = 0;
    set = g_match.set;
    Marks_SetHeadAlpha(0, 8);
    VB_Hud_SetScore(g_match.scores[set].points[0], g_match.scores[set].points[1]);
    if (g_match.winner != g_match.servingTeam) {
        g_match.servingTeam = g_match.winner;
        g_match.serverOfTeam[g_match.servingTeam] ^= 1;
    }
    g_match.server = g_match.serverOfTeam[g_match.servingTeam];
    if (g_match.servingTeam) {
        g_match.server += 2;
    }
    VB_Hud_SetServePlayer(&g_players[g_match.server]);
    VB_Plyrs_ResetToStartState();
    Replay_Reset();
    g_switches.isOnCourt = 1;
    if ((g_cheats & CHEAT_1HEAD) && g_match.isOnePerson) {
        Cameras_Select(CAMERA_HEAD);
    } else if (g_cheats & CHEAT_BIRDS) {
        Cameras_Select(CAMERA_ABOVE);
    } else {
        Cameras_Select(g_setup.camera);
    }
    Cameras_SetManual(FALSE);
    Fx_Set(FX_NORMAL);
    if (g_players[g_match.servingTeam << 1].flags & PLAYER_FAR_SIDE) {
        Umpire_Play(UMPIRE_ANIM_TEAM_PERMISSION_TOSERVE0);
    } else {
        Umpire_Play(UMPIRE_ANIM_TEAM_PERMISSION_TOSERVE1);
    }
    if (g_match.isIceCourt == 0) {
        Hud_Show(HUD_MINI_SCORE);
        Hud_Show(HUD_SCORE);
        Hud_Show(HUD_SETS);
    }
    Hud_Show(HUD_SERVE_PLAYER);
    Hud_Show(HUD_NAMES);
    if (g_game.subGame != SUB_GAME_MATCH) {
        if (g_match.situation & SITUATION_SET_POINT_A) {
            Hud_SetPointTeam(0);
            Hud_Show(HUD_SET_POINT);
            Sound_PlayUmpire(UMPIRE_SAYS_SETPOINT, FALSE);
        } else if (g_match.situation & SITUATION_MATCH_POINT_A) {
            Hud_SetPointTeam(0);
            Hud_Show(HUD_MATCH_POINT);
            Sound_PlayUmpire(UMPIRE_SAYS_MATCHPOINT, FALSE);
        } else if (g_match.situation & SITUATION_SET_POINT_B) {
            Hud_SetPointTeam(1);
            Hud_Show(HUD_SET_POINT);
            Sound_PlayUmpire(UMPIRE_SAYS_SETPOINT, FALSE);
        } else if (g_match.situation & SITUATION_MATCH_POINT_B) {
            Hud_SetPointTeam(1);
            Hud_Show(HUD_MATCH_POINT);
            Sound_PlayUmpire(UMPIRE_SAYS_MATCHPOINT, FALSE);
        } else if (g_match.situation & SITUATION_DEUCE) {
            Hud_Show(HUD_DEUCE);
            Sound_PlayUmpire(UMPIRE_SAYS_DEUCE, FALSE);
        }
    }
    Marks_Show(MARKS_ALL_HEADS);
    Marks_Show(MARKS_BALL_OFF | MARKS_PLAYERS_OFF);
    Match_ChooseAnims();
}

/* Chooses how a team looks if it wins the next rally, and if it loses it, and loads the animations. There are
   none (-1) for a point that makes the teams change sides, but for one that ends the set or the match. */
static void Match_ChooseAnims(void) {
    int won;
    int lost;
    int isSideChange;
    u32 points;

    g_match.animTeam = Match_ChooseAnimTeam();
    if (g_match.isIceCourt && g_match.isMatchOver) {
        return;
    }
    if (g_match.numSets == g_match.set + 1) {
        g_match.pointsPerSide = 5;
    } else {
        g_match.pointsPerSide = 7;
    }
    points = g_match.scores[g_match.set].points[0] + g_match.scores[g_match.set].points[1] + 1;
    isSideChange = points % g_match.pointsPerSide == 0;
    if (g_match.animTeam == 0) {
        if (g_match.situation & SITUATION_MATCH_POINT_A) {
            won = Match_ChooseMatchAnim(TRUE);
        } else if (g_match.situation & SITUATION_SET_POINT_A) {
            won = Match_ChooseSetAnim(TRUE);
        } else if (!isSideChange) {
            if (g_match.winner == 0) {
                won = Match_ChoosePointAnim(g_match.animTeam, TRUE, g_match.numServes + 1);
            } else {
                won = Match_ChoosePointAnim(g_match.animTeam, TRUE, 1);
            }
        } else {
            won = -1;
        }
        if (g_match.situation & SITUATION_MATCH_POINT_B) {
            lost = Match_ChooseMatchAnim(FALSE);
        } else if (g_match.situation & SITUATION_SET_POINT_B) {
            lost = Match_ChooseSetAnim(FALSE);
        } else if (!isSideChange) {
            if (g_match.animTeam == g_match.winner) {
                lost = Match_ChoosePointAnim(g_match.animTeam, FALSE, 1);
            } else {
                lost = Match_ChoosePointAnim(g_match.animTeam, FALSE, g_match.numServes + 1);
            }
        } else {
            lost = -1;
        }
    } else {
        if (g_match.situation & SITUATION_MATCH_POINT_B) {
            won = Match_ChooseMatchAnim(TRUE);
        } else if (g_match.situation & SITUATION_SET_POINT_B) {
            won = Match_ChooseSetAnim(TRUE);
        } else if (!isSideChange) {
            if (g_match.animTeam == g_match.winner) {
                won = Match_ChoosePointAnim(g_match.animTeam, TRUE, g_match.numServes + 1);
            } else {
                won = Match_ChoosePointAnim(g_match.animTeam, TRUE, 1);
            }
        } else {
            won = -1;
        }
        if (g_match.situation & SITUATION_MATCH_POINT_A) {
            lost = Match_ChooseMatchAnim(FALSE);
        } else if (g_match.situation & SITUATION_SET_POINT_A) {
            lost = Match_ChooseSetAnim(FALSE);
        } else if (!isSideChange) {
            if (g_match.animTeam == g_match.winner) {
                lost = Match_ChoosePointAnim(g_match.animTeam, FALSE, 1);
            } else {
                lost = Match_ChoosePointAnim(g_match.animTeam, FALSE, g_match.numServes + 1);
            }
        } else {
            lost = -1;
        }
    }
    if (won != -1) {
        Match_LoadAnims(ANIMS_WON, g_match.animTeam, won);
    }
    if (lost != -1) {
        Match_LoadAnims(ANIMS_LOST, g_match.animTeam, lost);
    } else if (won == lost) {
        Match_LoadSideChange();
    }
}

/* Chooses by lot one of two scenes for a change of sides, 1 or 2, and asks for its animations. Kinds 0 and 3
   never come out. */
static void Match_LoadSideChange(void) {
    g_match.sideChangeKind = Random_GetUnsignedRange(1, 2);
    switch (g_match.sideChangeKind) {
        case 0:
            g_match.sideChangeScript = g_scriptSideChange0;
            break;
        case 1:
            g_match.sideChangeScript = g_scriptSideChange1;
            break;
        case 2:
            g_match.sideChangeScript = g_scriptSideChange2;
            break;
        default:
            g_match.sideChangeScript = g_scriptSideChange3;
            break;
    }
    Script_Load(g_match.sideChangeScript, 4);
}

/* Does nothing. (prototype name) */
static void VB_SMGEntry_NewServe(void) {
}

/* The rally starts. It lasts until a player machine clears g_match.bPlayingRally. */
static void Match_EnterRally(void) {
    Ball_ResetTrails(&g_balls[0]);
    g_switches.isOnCourt = 1;
    if (g_match.bPlayingReplayRally == 0) {
        VB_Plyr_SetLOD(&g_players[0], 1);
        VB_Plyr_SetLOD(&g_players[1], 1);
        VB_Plyr_SetLOD(&g_players[2], 1);
        VB_Plyr_SetLOD(&g_players[3], 1);
    } else {
        VB_Plyr_SetLOD(&g_players[0], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[1], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[2], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[3], SKIN_BY_DISTANCE);
    }
    g_match.bPlayingRally = TRUE;
    g_match.bUseUmpire = 0;
    PlayerAnim_RemoveLimb(&g_players[0].anim);
    PlayerAnim_RemoveLimb(&g_players[1].anim);
    PlayerAnim_RemoveLimb(&g_players[2].anim);
    PlayerAnim_RemoveLimb(&g_players[3].anim);
}

/* The rally is over: judges it and tells the result. */
static void Match_EnterPoint(void) {
    Sound_PlayCheer(g_setup.levelArchive);
    Waves_GetLouder();
    Match_EndRally();
    if (g_match.isIceCourt) {
        Match_AddPointOnIce();
    } else {
        Match_AddPoint();
    }
    Match_FindSituation();
    if (g_match.isMatchOver) {
        g_match.bReplayToPlay = FALSE;
        g_match.isSceneDone = TRUE;
    }
    Marks_Hide(MARKS_ARROWS);
    g_match.endTime = g_game.time + 2500;
    if (g_match.isIceCourt) {
        g_match.bUseUmpire = 0;
    } else if (g_match.bUseUmpire == 0) {
        Match_PlayUmpire();
        Match_ShowResult();
    }
    if (g_match.winner == g_match.animTeam) {
        g_match.firstAnim = ANIMS_WON;
    } else {
        g_match.firstAnim = ANIMS_LOST;
    }
}

/* The umpire shows who serves next, the rally is kept for the replays if it was long enough, and the usual
   levels of interest of the teams change. Then waits for a wipe. (prototype name) */
static void VB_SMGEntry_ReactToPoint(void) {
    u8 winner = g_match.winner;
    u8 loser = winner ^ 1;

    if (g_match.bPlayingReplayRally == 0) {
        VB_Plyr_SetLOD(&g_players[0], 1);
        VB_Plyr_SetLOD(&g_players[1], 1);
        VB_Plyr_SetLOD(&g_players[2], 1);
        VB_Plyr_SetLOD(&g_players[3], 1);
    } else {
        VB_Plyr_SetLOD(&g_players[0], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[1], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[2], SKIN_BY_DISTANCE);
        VB_Plyr_SetLOD(&g_players[3], SKIN_BY_DISTANCE);
    }
    if (g_match.isPointOver) {
        if (g_players[winner << 1].flags & PLAYER_FAR_SIDE) {
            Umpire_Play(UMPIRE_ANIM_TEAM_TOSERVE0);
        } else {
            Umpire_Play(UMPIRE_ANIM_TEAM_TOSERVE1);
        }
    }
    if (Replay_KeepRally(500, g_game.time - g_serve.rallyTime, 4) == -1) {
        g_match.bReplayToPlay = FALSE;
    }
    g_match.levels.modifyHappy[winner] += g_match.unk80;
    g_match.levels.modifyHappy[loser] += g_match.unk84;
    Match_SetWipe(WIPE_BALL);
}

/* The match is over on the ice court: asks for the script of the team that lost, and for the animations
   of the team that won. (invented name) */
static void Match_LoadIceEnd(void) {
    if (g_match.winner) {
        Script_Load(g_scriptTeamALost, 2);
    } else {
        Script_Load(g_scriptTeamBLost, 2);
    }
    g_match.firstAnim = ANIMS_WON;
    g_match.animTeam = g_match.winner;
    Match_LoadAnims(ANIMS_WON, g_match.animTeam, ANIM_PAIRED_CELEBRATIONCUDDLE14);
}

/* The ice court: the ice falls on the side of the losers, who are heard. (invented name) */
static void Match_EnterIceFall(void) {
    int loser = (g_match.winner ^ 1) * 2;
    sVec3 position;

    Wipe_SetKind(WIPE_BALL);
    Match_ClearCourt();
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    if (g_match.winner) {
        IceCourt_StartFall(g_game.time, 1);
        Script_Start(g_scriptTeamALost);
        Vec3_Set(&position, 4.0f, 0.0f, 0.0f);
    } else {
        IceCourt_StartFall(g_game.time, 0);
        Script_Start(g_scriptTeamBLost);
        Vec3_Set(&position, -4.0f, 0.0f, 0.0f);
    }
    Sound_PlayIce(0, &position);
    Sound_PlayVoice(loser, VOICE_SCREAM, TRUE, 3500);
    Sound_PlayVoice(loser + 1, VOICE_SCREAM, TRUE, 3400);
}

/* The ice court, after the fall: hides the ice that fell, and the winners play their animations before a
   camera chosen by lot. (invented name) */
static void Match_EnterIceWin(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    IceCourt_Hide(g_match.winner);
    Match_ClearCourt();
    Match_PlaceForAnims(g_match.animTeam, NULL, NULL);
    Match_StartAnims(g_match.animTeam);
    Cameras_SelectFile(g_matchCameraNames[Match_ChooseCamera(g_match.animTeam)], FILM_PLACE, 0);
    Match_SetWipe(WIPE_BLACK);
}

/* Do the two players' animations end within so many frames? Returns TRUE if they play something else. */
static int Match_IsAnimEnding(int numFrames) {
    u8 player = g_match.animTeam * 2;
    u8 slot = g_match.firstAnim;
    u8 i;

    for (i = 0; i < 2; i++) {
        sAnimEntry *anim = g_match.anims[slot++].anim;

        if (g_players[player].anim.layers[0].anim == anim
            && !Anim_IsEnding(&g_players[player].anim, g_game.nextSetTime, numFrames + 5)) {
            return FALSE;
        }
        player++;
    }
    return TRUE;
}

/* How a team takes one more point in the middle of a set. */
static int Match_ChooseCommonAnim(u8 team, u8 won) {
    u8 player1 = team * 2;
    u8 player2 = player1 | 1;
    int sex1;
    int sex2;
    u32 choice;

    if (won) {
        return Random_GetUnsignedRange(ANIM_PAIRED_CLAPFIRST, ANIM_PAIRED_CLAPLAST);
    }
    sex1 = Player_GetSex(&g_players[player1]);
    sex2 = Player_GetSex(&g_players[player2]);
    if (sex1 == SEX_WOMAN && sex2 == SEX_WOMAN) {
        choice = Random_GetUnsignedRange(0, 2);
        switch (choice) {
            case 0:
                return ANIM_PAIRED_CONTACTCLAPLEFTTWOLOW;
            case 1:
                return ANIM_PAIRED_CONTACTCLAPONEACROSSHIGH;
            default:
                return ANIM_PAIRED_CONTACTCLAPONEACROSSLOW;
        }
    } else if (sex1 == SEX_MAN && sex2 == SEX_MAN) {
        choice = Random_GetUnsignedRange(0, 2);
        switch (choice) {
            case 0:
                return ANIM_PAIRED_CONTACTCLAPLEFTONELOW;
            case 1:
                return ANIM_PAIRED_CONTACTCLAPLEFTONEMID;
            default:
                return ANIM_PAIRED_CONTACTCLAPONEACROSSLOW;
        }
    } else {
        choice = Random_GetUnsignedRange(0, 4);
        switch (choice) {
            case 0:
                return ANIM_PAIRED_ARGUMENT11WEAK1;
            case 1:
                return ANIM_PAIRED_ARGUMENT12WEAK2;
            case 2:
                return ANIM_PAIRED_CONTACTCLAPLEFTONELOW;
            case 3:
                return ANIM_PAIRED_CONTACTCLAPLEFTONEMID;
            default:
                return ANIM_PAIRED_CONTACTCLAPLEFTTWOLOW;
        }
    }
}

/* How a pair takes the end of a match that it won or lost, by lot. Returns a number for Match_LoadAnims(). */
static int Match_ChooseMatchAnim(u8 won) {
    f32 random = Random_GetFloat();
    int anim;

    if (won) {
        if (random < 0.1f) {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
        } else if (random < 0.3f) {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
        } else if (random < 0.5f) {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE14;
        } else {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE15;
        }
    } else {
        if (random < 0.5f) {
            anim = ANIM_PAIRED_ARGUMENT15HARD1;
        } else {
            anim = ANIM_PAIRED_ARGUMENT16HARD2;
        }
    }
    return anim;
}

/* How a pair takes the end of a set that it won or lost, by lot. Returns a number for Match_LoadAnims(). */
static int Match_ChooseSetAnim(u8 won) {
    f32 random = Random_GetFloat();
    int anim;

    if (won) {
        if (random < 0.5f) {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
        } else if (random < 0.8f) {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
        } else {
            anim = ANIM_PAIRED_CELEBRATIONCUDDLE14;
        }
    } else {
        if (random < 0.4f) {
            anim = ANIM_PAIRED_ARGUMENT12WEAK2;
        } else if (random < 0.6f) {
            anim = ANIM_PAIRED_ARGUMENT13MEDIUM1;
        } else if (random < 0.8f) {
            anim = ANIM_PAIRED_ARGUMENT13MEDIUM2;
        } else {
            anim = ANIM_PAIRED_ARGUMENT14MEDIUM2;
        }
    }
    return anim;
}

/* The longer a team holds the serve, the more its players show it. */
static int Match_ChoosePointAnim(u8 team, u8 won, u8 numServes) {
    f32 random = Random_GetFloat();
    int anim;

    if (numServes >= 4) {
        numServes += Random_GetUnsignedRange(0, 4);
    }
    if (won) {
        switch (numServes) {
            case 1:
            case 2:
                anim = Match_ChooseCommonAnim(team, won);
                break;
            case 3:
                if (random < 0.9f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                }
                break;
            case 4:
                if (random < 0.8f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                }
                break;
            case 5:
                if (random < 0.6f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
                }
                break;
            case 6:
                if (random < 0.5f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.75f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
                }
                break;
            case 7:
                if (random < 0.4f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.6f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE14;
                }
                break;
            case 8:
                if (random < 0.3f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.5f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                } else if (random < 0.7f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE14;
                }
                break;
            case 9:
                if (random < 0.2f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.4f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                } else if (random < 0.7f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE14;
                }
                break;
            default:
                if (random < 0.1f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE12;
                } else if (random < 0.3f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE13;
                } else if (random < 0.5f) {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE14;
                } else {
                    anim = ANIM_PAIRED_CELEBRATIONCUDDLE15;
                }
                break;
        }
    } else {
        switch (numServes) {
            case 1:
            case 2:
                anim = Match_ChooseCommonAnim(team, won);
                break;
            case 3:
                if (random < 0.8f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.9f) {
                    anim = ANIM_PAIRED_ARGUMENT11WEAK1;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT12WEAK2;
                }
                break;
            case 4:
                if (random < 0.6f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_ARGUMENT11WEAK1;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT12WEAK2;
                }
                break;
            case 5:
                if (random < 0.5f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.55f) {
                    anim = ANIM_PAIRED_ARGUMENT11WEAK1;
                } else if (random < 0.6f) {
                    anim = ANIM_PAIRED_ARGUMENT12WEAK2;
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM1;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM2;
                }
                break;
            case 6:
                if (random < 0.4f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.5f) {
                    anim = ANIM_PAIRED_ARGUMENT11WEAK1;
                } else if (random < 0.6f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM1;
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM2;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT14MEDIUM2;
                }
                break;
            case 7:
                if (random < 0.3f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.4f) {
                    anim = ANIM_PAIRED_ARGUMENT12WEAK2;
                } else if (random < 0.6f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM1;
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM2;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT14MEDIUM2;
                }
                break;
            case 8:
                if (random < 0.2f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.4f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM1;
                } else if (random < 0.6f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM2;
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_ARGUMENT14MEDIUM2;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT15HARD1;
                }
                break;
            case 9:
                if (random < 0.1f) {
                    anim = Match_ChooseCommonAnim(team, won);
                } else if (random < 0.2f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM1;
                } else if (random < 0.4f) {
                    anim = ANIM_PAIRED_ARGUMENT13MEDIUM2;
                } else if (random < 0.6f) {
                    anim = ANIM_PAIRED_ARGUMENT14MEDIUM2;
                } else if (random < 0.8f) {
                    anim = ANIM_PAIRED_ARGUMENT15HARD1;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT16HARD2;
                }
                break;
            default:
                if (random < 0.5f) {
                    anim = ANIM_PAIRED_ARGUMENT15HARD1;
                } else {
                    anim = ANIM_PAIRED_ARGUMENT16HARD2;
                }
                break;
        }
    }
    return anim;
}

/* Loads an animation of a pair, one part for each player. */
static void Match_LoadAnims(int slot, u8 team, int anim) {
    u8 player1 = team * 2;
    u8 player2 = player1 | 1;
    int number1 = VB_Plyr_GetPairedAnim(&g_players[player1], anim, 0);
    int number2 = VB_Plyr_GetPairedAnim(&g_players[player2], anim, 1);
    sAnimEntry *anim1 = &g_anims[Player_GetSexByIndex(player1)][number1];
    sAnimEntry *anim2 = &g_anims[Player_GetSexByIndex(player2)][number2];
    char path[128];

    strcpy(path, "\\res\\players\\anims\\");
    Res_SetPath(path);
    switch (slot) {
        case ANIMS_WON:
            g_match.anims[0].anim = anim1;
            g_match.anims[0].request = VB_Anim_StreamAdd(anim1, path);
            g_match.anims[1].anim = anim2;
            g_match.anims[1].request = VB_Anim_StreamAdd(anim2, path);
            break;
        case ANIMS_LOST:
            g_match.anims[2].anim = anim1;
            g_match.anims[2].request = VB_Anim_StreamAdd(anim1, path);
            g_match.anims[3].anim = anim2;
            g_match.anims[3].request = VB_Anim_StreamAdd(anim2, path);
            break;
    }
}

/* The team that the camera shows after the rally: the one with people in it. By lot, if both have them or
   neither does. */
static u8 Match_ChooseAnimTeam(void) {
    switch (g_match.computerTeams) {
        case COMPUTER_PLAYS_BOTH:
        case COMPUTER_PLAYS_NONE:
            return Random_GetFloat() < 0.5f;
        case COMPUTER_PLAYS_B:
            break;
        case COMPUTER_PLAYS_A:
            return 1;
        default:
            return 0;
    }
    return 0;
}

/* Chooses by lot one of the four cameras for the side where a team is. Returns an index into
   g_matchCameraNames. */
static int Match_ChooseCamera(u8 team) {
    int camera;

    if (g_players[team << 1].flags & PLAYER_FAR_SIDE) {
        camera = Random_GetUnsignedRange(0, 3);
    } else {
        camera = Random_GetUnsignedRange(6, 9);
    }
    return camera;
}

/* Are the two animations loaded that the pair plays next? `firstAnim` says which. */
static int Match_AreAnimsLoaded(void) {
    u8 slot = g_match.firstAnim;

    return Res_IsRequestDone(g_match.anims[slot].request)
           && Res_IsRequestDone(g_match.anims[slot + 1].request);
}

/* Puts a pair where its animation starts. Also gives the place and the direction, if they are wanted. */
static void Match_PlaceForAnims(u8 team, sVec3 *outPosition, sMat33 *outRotation) {
    u8 index1 = team * 2;
    u8 index2 = index1 | 1;
    sPlayer *player1 = &g_players[index1];
    sPlayer *player2 = &g_players[index2];
    u8 slot = g_match.firstAnim;
    sAnimEntry *anim1 = g_match.anims[slot].anim;
    sAnimEntry *anim2 = g_match.anims[slot + 1].anim;
    sAnim *data1;
    sAnim *data2;
    sVec3 position;
    sMat33 rotation;

    Player_SetPresent(player1);
    Player_SetPresent(player2);
    g_game.playerMode->reset(player1, PSTATE_STAND);
    g_game.playerMode->reset(player2, PSTATE_STAND);
    PlayerAnim_FreeClock(&player1->anim);
    PlayerAnim_FreeClock(&player2->anim);
    player1->flags &= ~PLAYER_RUNS_TO_BALL;
    player2->flags &= ~PLAYER_RUNS_TO_BALL;
    Mat33_SetIdentity(&rotation);
    if (g_players[index1].flags & PLAYER_FAR_SIDE) {
        Vec3_Set(&position, 5.0f, 0.0f, 0.0f);
        Mat33_SetRotationY(&rotation, 0x4000);
    } else {
        Vec3_Set(&position, -5.0f, 0.0f, 0.0f);
        Mat33_SetRotationY(&rotation, 0xC000);
    }
    data1 = anim1->data;
    data2 = anim2->data;
    data1->frames[0].rootPos = g_vec3Zero;
    data2->frames[0].rootPos = g_vec3Zero;
    VB_Anim_SetStartOrientation(&player1->anim.layers[0], &position, &rotation);
    VB_Anim_SetStartOrientation(&player1->anim.layers[1], &position, &rotation);
    VB_Anim_SetStartOrientation(&player2->anim.layers[0], &position, &rotation);
    VB_Anim_SetStartOrientation(&player2->anim.layers[1], &position, &rotation);
    VB_Plyr_SetLOD(&g_players[index1], 0);
    VB_Plyr_SetLOD(&g_players[index2], 0);
    if (outPosition) {
        *outPosition = position;
    }
    if (outRotation) {
        Mat33_Copy(outRotation, &rotation);
    }
}

/* Starts the animations of a pair, from where Match_PlaceForAnims() left it, before a camera chosen by lot.
   Stops the scripts of the scene and of the pair. */
static void Match_StartAnims(u8 team) {
    u8 player1 = team * 2;
    sPlayer *player = &g_players[player1];
    sPlayer *partner = &g_players[player1 | 1];
    u8 slot = g_match.firstAnim;
    sAnimEntry *anim1;
    sAnimEntry *anim2;

    Script_Start(NULL);
    VB_Script_PlyrDoScript(player, NULL);
    VB_Script_PlyrDoScript(partner, NULL);
    anim1 = g_match.anims[slot].anim;
    anim2 = g_match.anims[slot + 1].anim;
    VB_Anim_Construct(&player->anim, anim1, g_game.time - 16);
    VB_Plyr_AnimSetInfo(player, anim1, 0, 0, TRUE, PLAYER_ANIM_RATE, &player->anim.layers[0].position,
                        &player->anim.layers[0].rotation);
    PlayerAnim_EndBlend(&player->anim);
    PlayerAnim_RemoveLimb(&player->anim);
    VB_Anim_Construct(&partner->anim, anim2, g_game.time - 16);
    VB_Plyr_AnimSetInfo(partner, anim2, 0, 0, TRUE, PLAYER_ANIM_RATE, &partner->anim.layers[0].position,
                        &partner->anim.layers[0].rotation);
    PlayerAnim_EndBlend(&partner->anim);
    PlayerAnim_RemoveLimb(&partner->anim);
    Cameras_SelectFile(g_matchCameraNames[Match_ChooseCamera(team)], FILM_PLACE, 0);
}

/* Does nothing. (prototype name) */
static void VB_SMGEntry_FinishedRally(void) {
}

/* Shows the replay of the rally. Only the pads of one team turn its camera: that of the people, or that of
   the winner if both teams have people. (prototype name) */
static void VB_SMGEntry_DisplayReplay(void) {
    u8 pads = 0;

    g_match.hasReaction = FALSE;
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Ball_ResetTrails(&g_balls[0]);
    Sound_TurnOff();
    Replay_Show(FALSE);
    switch (g_match.computerTeams) {
        case COMPUTER_PLAYS_B:
            if (!Player_IsComputer(&g_players[0])) {
                pads |= 1 << g_players[0].padNum;
            }
            if (!Player_IsComputer(&g_players[1])) {
                pads |= 1 << g_players[1].padNum;
            }
            break;
        case COMPUTER_PLAYS_A:
            if (!Player_IsComputer(&g_players[2])) {
                pads |= 1 << g_players[2].padNum;
            }
            if (!Player_IsComputer(&g_players[3])) {
                pads |= 1 << g_players[3].padNum;
            }
            break;
        case COMPUTER_PLAYS_BOTH:
            Controls_SetCameraPads(ALL_PADS);
            break;
        case COMPUTER_PLAYS_NONE:
            if (g_match.winner) {
                if (!Player_IsComputer(&g_players[2])) {
                    pads |= 1 << g_players[2].padNum;
                }
                if (!Player_IsComputer(&g_players[3])) {
                    pads |= 1 << g_players[3].padNum;
                }
            } else {
                if (!Player_IsComputer(&g_players[0])) {
                    pads |= 1 << g_players[0].padNum;
                }
                if (!Player_IsComputer(&g_players[1])) {
                    pads |= 1 << g_players[1].padNum;
                }
            }
            break;
    }
    Controls_SetCameraPads(pads);                        // sic: no pad, if the computer plays both teams
    Match_SetWipe(WIPE_BALL);
    PlayerAnim_RemoveLimb(&g_players[0].anim);
    PlayerAnim_RemoveLimb(&g_players[1].anim);
    PlayerAnim_RemoveLimb(&g_players[2].anim);
    PlayerAnim_RemoveLimb(&g_players[3].anim);
}

/* The match is over: finds what it means for the tournament or the arcade. */
static void Match_EnterMatchOver(void) {
    Umpire_Play(UMPIRE_ANIM_END_OF_MATCH);
    g_match.outcome = Setup_EndMatch();
    if (g_match.outcome & OUTCOME_TOURNAMENT_WON) {
        Match_LoadAnims(ANIMS_WON, g_match.animTeam, ANIM_PAIRED_HOLD_CUP);
    } else if (g_match.outcome & OUTCOME_TOUR_WON) {
        Match_LoadAnims(ANIMS_WON, g_match.animTeam, ANIM_PAIRED_HOLD_CUP);
    } else if (g_match.outcome & OUTCOME_ARCADE_WON) {
        if (g_setup.arcade.match == ARCADE_MATCHES) {
            Match_LoadAnims(ANIMS_WON, g_match.animTeam, ANIM_PAIRED_HOLD_CUP);
        }
    }
}

/* After the first set, the umpire calls its end. (prototype name) */
static void VB_SMGEntry_SetFinished(void) {
    if (g_match.set > 0) {
        Umpire_Play(UMPIRE_ANIM_END_OF_MATCH);
    }
}

/* Shows the umpire and the result from the fixed camera. (prototype name) */
static void VB_SMGEntry_Umpire(void) {
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Cameras_Select(CAMERA_FIXED);
    Match_PlayUmpire();
    Match_ShowResult();
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
}

/* Resets the time of the stance of every player. (prototype name) */
static void VB_SMG_Entry_PostRallyReplay(void) {
    g_players[0].stanceTime = 0;
    g_players[1].stanceTime = 0;
    g_players[2].stanceTime = 0;
    g_players[3].stanceTime = 0;
}

/* Leaves the replay and goes back to the match. (prototype name) */
static void VB_SMGEntry_FinishedReplay(void) {
    Fx_Set(FX_NORMAL);
    Rdr_FXRender(1);
    g_match.bPlayingReplayRally = FALSE;
    Replay_Reset();
    Replay_Stop();
    Sound_TurnOn();
    Hud_Hide(HUD_CAMERA);
    Match_SetWipe(WIPE_BALL);
}

/* Sets sPlayer.action of all four players to ACT_NONE. */
void Players_ClearActions(void) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        g_players[i].action = ACT_NONE;
    }
}

/* Makes room for a scene: takes the balls out of the game, hides most of the marks, clears the actions, and
   lets the players go anywhere. It also flags that all of them were put somewhere else. */
static void Match_ClearCourt(void) {
    Players_ClearActions();
    VB_Plyr_SetAllPlyrCol(FALSE);
    VB_Plyr_SignalTeleport(NULL);
    VB_BallDisableAll();
    Marks_Hide(MARKS_SERVE | MARKS_ALL_VECTORS | MARKS_SPIKE_HELPER | MARKS_ARROWS | MARKS_ALL_AIMS);
}

/* Shows how the team takes the rally. */
static void Match_EnterReaction(void) {
    u8 otherPlayer;

    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Match_ClearCourt();
    Match_PlaceForAnims(g_match.animTeam, NULL, NULL);
    Match_StartAnims(g_match.animTeam);
    if (g_match.animTeam == g_match.winner) {
        Sound_PlayTeamVoice(g_match.animTeam, VOICE_POINTWIN, TRUE, 1300);
    } else {
        Sound_PlayTeamVoice(g_match.animTeam, VOICE_POINTLOSE, TRUE, 1300);
    }
    otherPlayer = (g_match.animTeam ^ 1) * 2;
    Player_SetAbsent(&g_players[otherPlayer]);
    Player_SetAbsent(&g_players[otherPlayer + 1]);
    Match_SetWipe(WIPE_BALL);
}

/* The second team is drawn with all its detail, and the first one with less. No transition leads here.
   (prototype name) */
static void VB_SMGEntry_TeamBReaction(void) {
    VB_Plyr_SignalTeleport(NULL);
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 0);
    VB_Plyr_SetLOD(&g_players[3], 0);
}

/* The teams change sides, with a message and the scene of Match_LoadSideChange(). Kind 1 shows only the first
   player of each pair, and kind 2 only the second. */
static void Match_EnterSideChange(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    g_players[0].script.command = NULL;
    g_players[1].script.command = NULL;
    g_players[2].script.command = NULL;
    g_players[3].script.command = NULL;
    Match_ClearCourt();
    VB_Hud_SetMessage(MESSAGE_COURT_CHANGE, MESSAGE_NONE);
    Hud_Show(HUD_MESSAGE);
    VB_Plyr_SwitchSides();
    VB_Plyr_SetAllPlyrCol(FALSE);
    Script_Start(g_match.sideChangeScript);
    Umpire_Play(UMPIRE_ANIM_COURT_CHANGE);
    Sound_PlayUmpire(UMPIRE_SAYS_COURTCHANGE, TRUE);
    switch (g_match.sideChangeKind) {
        case 0:
            Player_SetAbsent(&g_players[0]);
            Player_SetAbsent(&g_players[1]);
            Player_SetAbsent(&g_players[2]);
            Player_SetAbsent(&g_players[3]);
            break;
        case 1:
            Player_SetPresent(&g_players[0]);
            Player_SetAbsent(&g_players[1]);
            Player_SetPresent(&g_players[2]);
            Player_SetAbsent(&g_players[3]);
            break;
        case 2:
            Player_SetAbsent(&g_players[0]);
            Player_SetPresent(&g_players[1]);
            Player_SetAbsent(&g_players[2]);
            Player_SetPresent(&g_players[3]);
            break;
        default:
            Player_SetAbsent(&g_players[0]);
            Player_SetPresent(&g_players[1]);
            Player_SetAbsent(&g_players[2]);
            Player_SetPresent(&g_players[3]);
            break;
    }
    g_match.isSceneDone = FALSE;
    VB_Game_StoreState(&g_snapshot);
    Match_SetWipe(WIPE_BALL);
}

static void func_0017DBC8(void) {
}

/* Starts the replays, one clip after another, and calls Sound_TurnOff(). */
static void Match_EnterReplay(void) {
    Fx_Set(FX_REPLAY);
    gDrawChars = 1;
    Rdr_FXRender(1);
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Sound_TurnOff();
    Replay_Show(TRUE);
    g_match.bReplayToPlay = TRUE;
}

/* Shows the statistics of the match. */
static void Match_EnterStats(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    g_switches.isOnCourt = 0;
    gDrawChars = 0;
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Fx_Set(FX_FLYBY);
    Cameras_StartAnim(g_game.systemTime);
    AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
    Stats_WriteTeams();
    Hud_Show(HUD_TEAM_STATS);
    Hud_Show(HUD_SKIP);
    Hud_Show(HUD_NEXT);
    VB_Hud_SetNames(&g_players[0], &g_players[1], &g_players[2], &g_players[3]);
}

/* Shows the statistics of each player, and marks the best of the four. */
static void Match_EnterPlayerStats(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Stats_WritePlayers();
    Hud_Show(HUD_PLAYER_STATS);
    Hud_Show(HUD_NEXT);
}

/* Enters the highlights: resets the court, the players and the effects, then plays them. (prototype name) */
static void VB_SMGEntry_HighlightViewEntry(void) {
    g_switches.freecam_noHud = 2;
    g_switches.isOnCourt = 0;
    VB_Game_ToggleFreecamNoHud();
    VB_Hud_Clear(0);
    AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
    Sway_SetTime(g_game.systemTime);
    Fx_Set(FX_REPLAY);
    gDrawChars = 1;
    Rdr_FXRender(1);
    g_game.shown |= GAME_SHOWS_MARKS;
    Match_FindComputerTeams();
    g_match.isIceCourt = g_game.subGame == SUB_GAME_MATCH;
    g_match.lead = g_match.isIceCourt ? 0 : 2;
    Match_ResetPlayer(0);
    Match_ResetPlayer(1);
    Match_ResetPlayer(2);
    Match_ResetPlayer(3);
    VB_Game_StoreState(&g_snapshot);
    g_match.isSceneDone = TRUE;
    Marks_EnableArrow(0);
    Marks_DisableArrow(1);
    g_game.flags &= ~GAME_REPLAYS_OFF;
    Match_EnterReplay();
}

/* Shows what the match unlocked. (invented name) */
static void Match_EnterUnlocked(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Hud_SetUnlocked(gUnlockQueue, gUnlockQueueLength);
    Hud_Show(HUD_UNLOCKED);
    Hud_Show(HUD_NEXT);
}

/* The entries of GSTATE_MATCH_ARCADE_OUTCOME and GSTATE_MATCH_BONUS_END are empty. The first state only
   chooses what follows a match of the arcade, by sMatch.outcome, and the second comes after the bonus match.
   (invented names) */
static void Match_EnterArcadeOutcome(void) {
}

static void Match_EnterBonusEnd(void) {
}

/* The pair holds up the cup of the arcade, with a text for the difficulty. (invented name) */
static void Match_EnterArcadeCup(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Match_ShowCup(g_match.animTeam);
    Hud_SetCupArcade(g_setup.difficulty);
    Hud_Show(HUD_CUP);
    Hud_Show(HUD_NEXT);
    Match_SetWipe(WIPE_BALL);
}

/* Announces the bonus match of the arcade over a film of the level, for five seconds at most. */
static void Match_EnterNewChallenger(void) {
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Cameras_StartAnim(g_game.systemTime);
    AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Sound_PlayAnnouncer(ANNOUNCER_NEW_CHALLENGER_1, 1);
    Sound_PlayAnnouncer(ANNOUNCER_NEW_CHALLENGER_2, 0);
    Music_Set(MUSIC_NEW_CHALLENGER, g_setup.levelArchive);
    VB_Hud_SetMessage(MESSAGE_NEW_CHALLENGER, MESSAGE_NONE);
    Hud_Show(HUD_MESSAGE);
    g_match.endTime = g_game.time + 5000;
}

/* The screen is dark: loads the next match of the arcade, and starts it. (invented name) */
static void Match_StartArcadeMatch(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Effect_ResetAll(1, g_game.time);
    LoadScreen_Set(LOAD_SCREEN_NONE);
    Feck_Unload();
    VB_Arcade_StartMatch();
}

/* Fades to black. Then Match_StartArcadeMatch() starts the next match of the arcade. (invented name) */
static void Match_FadeToArcadeMatch(void) {
    Hud_SetOnDark(Match_StartArcadeMatch);
    Hud_Show(HUD_FADE);
}

/* Offers a continue, with a countdown. The arcade counts as broken from here on, even if nobody takes it. */
static void Match_EnterContinue(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    g_setup.arcade.isUnbroken = FALSE;
    Sound_PlayAnnouncer(ANNOUNCER_CONTINUE, 1);
    Music_Set(MUSIC_CONTINUE, g_setup.levelArchive);
    Hud_Show(HUD_COUNT_DOWN);
    Hud_Show(HUD_PRESS_START_CONTINUE);
    Hud_Hide(HUD_NEXT);
}

/* The screen is dark: starts the match again, from the view of the beach. (invented name) */
static void Match_GoToVenue(void) {
    Match_SetState(GSTATE_MATCH_VENUE);
}

/* A continue is used: fades to black, and then Match_GoToVenue() starts the same match again.
   (invented name) */
static void Match_FadeToVenue(void) {
    Hud_SetOnDark(Match_GoToVenue);
    Hud_Show(HUD_FADE);
}

/* Shows the message of the game over for four seconds. */
static void Match_EnterGameOver(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    VB_Hud_SetMessage(MESSAGE_GAME_OVER, MESSAGE_NONE);
    Hud_Show(HUD_MESSAGE);
    Sound_PlayAnnouncer(ANNOUNCER_GAME_OVER, 1);
    Music_Set(MUSIC_GAME_OVER, g_setup.levelArchive);
    g_match.endTime = g_game.time + 4000;
}

/* The pair holds up the cup, which has its own animation for women, for men and for a mixed pair. */
static void Match_ShowCup(u8 team) {
    u8 player1 = team * 2;
    u8 player2 = player1 | 1;
    int sex1 = Player_GetSexByIndex(player1);
    int sex2 = Player_GetSexByIndex(player2);
    sMat33 rotation;
    sVec3 position;
    void *phys;
    sAnimObject *cup;

    Match_ClearCourt();
    g_match.firstAnim = ANIMS_WON;
    Match_PlaceForAnims(team, &position, &rotation);
    Match_StartAnims(team);
    gDrawChars = 1;
    if (sex1 == SEX_WOMAN && sex2 == SEX_WOMAN) {
        cup = Res_Load("anim_cupFF.paf", NULL, 0, &phys, "anim_cupFF.paf");
    } else if (sex1 == SEX_MAN && sex2 == SEX_MAN) {
        cup = Res_Load("anim_cupMM.paf", NULL, 0, &phys, "anim_cupMM.paf");
    } else {
        cup = Res_Load("anim_cupMF.paf", NULL, 0, &phys, "anim_cupMF.paf");
    }
    cup->shape->pos = position;
    Mat33_Copy(&cup->shape->rot, &rotation);
    cup->flags |= ANIM_OBJECT_DRAWN;
    cup->shape->shape = gVBResMgr.trophy;
    AnimObject_Start(cup, g_game.time);
    g_match.cup = cup;
    g_match.isSceneDone = FALSE;
}

/* The pair holds up the cup of a tournament, with the number of the tournament. (invented name) */
static void Match_EnterTournamentCup(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Match_ShowCup(g_match.animTeam);
    Hud_SetCupTournament(g_match.tournament + 1);
    Hud_Show(HUD_CUP);
    Hud_Show(HUD_NEXT);
}

/* The pair holds up the cup of the whole tour, with a text for the difficulty. (invented name) */
static void Match_EnterTourCup(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Match_ShowCup(g_match.animTeam);
    Hud_SetCupTour(g_setup.difficulty);
    Hud_Show(HUD_CUP);
    Hud_Show(HUD_NEXT);
}

static void func_0017E3F0(void) {
}

/* The screen is dark: goes back to the front end. The cup is no longer drawn. (invented name) */
static void Match_Quit(void) {
    Hud_Hide(HUD_FADE);
    VB_Game_SetMode(GAME_FRONT_END);
    VB_Game_SetSubGame(SUB_GAME_NONE);
    if (g_match.cup) {
        g_match.cup->flags &= ~ANIM_OBJECT_DRAWN;
    }
}

/* Fades to black. Then Match_Quit() goes back to the front end. (invented name) */
static void Match_FadeToQuit(void) {
    Hud_SetOnDark(Match_Quit);
    Hud_Show(HUD_FADE);
}

/* The screen is dark: loads the credits, and starts them. The cup is no longer drawn. (invented name) */
static void Match_StartCredits(void) {
    Credits_Start(g_game.systemTime);
    if (g_match.cup) {
        g_match.cup->flags &= ~ANIM_OBJECT_DRAWN;
    }
}

/* Fades to black. Then Match_StartCredits() starts the credits. (invented name) */
static void Match_FadeToCredits(void) {
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
    Hud_SetOnDark(Match_StartCredits);
    Hud_Show(HUD_FADE);
}

/* The menu of the save has closed: the screens after the match go on. Nothing here asks whether the game was
   saved. (invented name) */
static void Match_EndSave(void) {
    g_isSaveMenuOpen = 0;
    g_isSaveDone = TRUE;
}

/* Saves the game after a match of the tour or of the arcade. */
static void Match_EnterSave(void) {
    g_isSaveMenuOpen = 1;
    g_feckOnClosed = Match_EndSave;
    s_isAfterSave = FALSE;
    g_isSaveDone = FALSE;
    Profile_KeepTournament();
    McMenu_Save(gCurrentProfile.name, &gCurrentProfile, sizeof(sProfile), 1);
    Hud_Hide(HUD_NEXT);
}

/* Notes that the menu of the save has closed: the next state comes without waiting for a button.
   (invented name) */
static void Match_EnterAfterSave(void) {
    s_isAfterSave = TRUE;
}

/* Clears the end of the match. (prototype name) */
static void VB_SMGExit_NewMatch(void) {
    g_match.isMatchOver = FALSE;
}

/* Clears the end of the set. (prototype name) */
static void VB_SMGExit_NewSet(void) {
    g_match.isSetOver = FALSE;
}

/* Leaves the pause before the serve: hides the point signs and stops the emitters. (prototype name) */
static void VB_SMGExit_PreServePause(void) {
    Hud_Hide(HUD_SET_POINT);
    Hud_Hide(HUD_MATCH_POINT);
    Hud_Hide(HUD_DEUCE);
    g_switches.isOnCourt = 1;
    Sound_StopEmitters(0);
}

/* The point is no longer over; the mark over the head starts to fade. (prototype name) */
static void VB_SMGExit_NewServe(void) {
    g_match.isPointOver = FALSE;
    Marks_SetHeadAlpha(255, -8);
}

/* Leaves the rally: hides the marks and the panels. (prototype name) */
static void VB_SMGExit_PlayingRally(void) {
    g_match.bReplayToPlay = TRUE;
    Marks_Hide(MARKS_BALL_OFF | MARKS_PLAYERS_OFF);
    Hud_Hide(HUD_MINI_SCORE);
}

/* Leaves the end of a rally: the players are free again, the sand is smoothed, the wipe is set (prototype
   name) */
static void VB_SMGExit_FinishedRally(void) {
    VB_Plyr_SetAllPlyrCol(TRUE);
    if (g_game.shown & GAME_SHOWS_SAND) {
        Sand_Smooth();
    }
    VB_FXPlyrReset(&g_players[0], g_game.time);
    VB_FXPlyrReset(&g_players[1], g_game.time);
    VB_FXPlyrReset(&g_players[2], g_game.time);
    VB_FXPlyrReset(&g_players[3], g_game.time);
    VB_FXBallReset(MAX_BALLS, g_game.time);
    Wipe_SetKind(WIPE_BALL);
}

/* The replay of the rally is over: each player drops the animation that he had for one limb.
   (prototype name) */
static void VB_SMGExit_PlayingReplay(void) {
    PlayerAnim_RemoveLimb(&g_players[0].anim);
    PlayerAnim_RemoveLimb(&g_players[1].anim);
    PlayerAnim_RemoveLimb(&g_players[2].anim);
    PlayerAnim_RemoveLimb(&g_players[3].anim);
}

/* Stops showing the marks. (prototype name) */
static void VB_SMGExit_PostRallyPause(void) {
    g_game.shown &= ~GAME_SHOWS_MARKS;
}

/* Hides the message that says who won the point. (prototype name) */
static void VB_SMGExit_ReactToPoint(void) {
    Hud_Hide(HUD_MESSAGE);
}

/* Does nothing. (prototype name) */
static void VB_SMGExit_Umpire(void) {
}

/* Puts the players back, and stops the script. (prototype name) */
static void VB_SMGExit_FinishedReplay(void) {
    Controls_WaitRelease(BUTTON_START);
    Match_ResetPlayer(0);
    Match_ResetPlayer(1);
    Match_ResetPlayer(2);
    Match_ResetPlayer(3);
    Script_Start(NULL);
}

/* Hides the sign of the level. A button that is held now does not count as pressed in what follows. */
static void Match_LeaveVenue(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Hud_Hide(HUD_VENUE);
}

/* Waits for CROSS to be released. (prototype name) */
static void VB_SMGExit_IntroPlyr(void) {
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Leaves the introduction of the players: stops the script and the voices. (prototype name) */
static void VB_SMGExit_IntroPlyr3(void) {
    VB_Plyr_SetAllPlyrCol(TRUE);
    Script_Start(NULL);
    g_snapshot.script.command = NULL;
    Sound_StopVoices();
    Sound_StopEmitters(0);
    Sound_StopLevelJingles();
    Hud_Hide(HUD_SKIP);
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
}

/* Hides the players and the rules. A button that is held now does not count as pressed in what follows. */
static void Match_LeaveRules(void) {
    Hud_Hide(HUD_MATCH_PLAYERS);
    Hud_Hide(HUD_MATCH_RULES);
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
}

/* Does nothing. (prototype name) */
static void VB_SMGExit_MatchFinished(void) {
}

/* Silences the players and waits for CROSS and START to be released. (prototype name) */
static void VB_SMGExit_TeamAReaction(void) {
    Sound_StopVoices();
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
}

/* Does nothing. (prototype name) */
static void VB_SMGExit_TeamBReaction(void) {
}

/* Ends the change of sides: the players have their limits again, and no script runs. */
static void Match_LeaveSideChange(void) {
    VB_Plyr_SetAllPlyrCol(TRUE);
    Hud_Hide(HUD_MESSAGE);
    g_match.isSideChange = FALSE;
    g_players[0].script.command = NULL;
    g_players[1].script.command = NULL;
    g_players[2].script.command = NULL;
    g_players[3].script.command = NULL;
    Script_Start(NULL);
}

/* Leaves the replays: the animation of each player goes on by itself again, and no longer follows the clock.
   In the prototype the body is empty. (prototype name) */
static void VB_SMGExit_ReplayMontage(void) {
    PlayerAnim_FreeClock(&g_players[0].anim);
    PlayerAnim_FreeClock(&g_players[1].anim);
    PlayerAnim_FreeClock(&g_players[2].anim);
    PlayerAnim_FreeClock(&g_players[3].anim);
}

/* Hides the statistics of the teams. The animation of each player no longer follows the clock. */
static void Match_LeaveStats(void) {
    Hud_Hide(HUD_TEAM_STATS);
    Hud_Hide(HUD_SKIP);
    Controls_WaitRelease(BUTTON_CROSS);
    PlayerAnim_FreeClock(&g_players[0].anim);
    PlayerAnim_FreeClock(&g_players[1].anim);
    PlayerAnim_FreeClock(&g_players[2].anim);
    PlayerAnim_FreeClock(&g_players[3].anim);
}

/* Hides the statistics of the players. A button that is held now does not count as pressed in what
   follows. */
static void Match_LeavePlayerStats(void) {
    Hud_Hide(HUD_PLAYER_STATS);
    Hud_Hide(HUD_NEXT);
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
}

/* Hides what was unlocked, and forgets it: it is not shown again. (invented name) */
static void Match_LeaveUnlocked(void) {
    gUnlockQueueLength = 0;
    Hud_Hide(HUD_UNLOCKED);
    Hud_Hide(HUD_NEXT);
}

/* Does nothing. (invented name) */
static void Match_LeaveBonusEnd(void) {
}

/* Takes the cup and its text away. (invented name) */
static void Match_LeaveArcadeCup(void) {
    if (g_match.cup) {
        g_match.cup->flags &= ~ANIM_OBJECT_DRAWN;
    }
    Hud_Hide(HUD_CUP);
    Hud_Hide(HUD_NEXT);
}

/* Hides the message of the new challenger. (invented name) */
static void Match_LeaveNewChallenger(void) {
    Hud_Hide(HUD_MESSAGE);
}

/* Hides HUD_PRESS_START_CONTINUE, which Match_EnterContinue() showed. If START was pressed, the countdown is
   still on the screen. (invented name) */
static void Match_LeaveContinue(void) {
    Hud_Hide(HUD_PRESS_START_CONTINUE);
}

static void Match_LeaveGameOver(void) {
}

/* The exits of GSTATE_MATCH_TOURNAMENT_CUP, GSTATE_MATCH_TOUR_CUP and GSTATE_MATCH_ICE_FALL: each one hides
   the message, if there is one. The first two states showed HUD_CUP and HUD_NEXT, which stay on the screen
   while it fades to black. (invented names) */
static void Match_LeaveTournamentCup(void) {
    Hud_Hide(HUD_MESSAGE);
}

static void Match_LeaveTourCup(void) {
    Hud_Hide(HUD_MESSAGE);
}

static void Match_LeaveIceFall(void) {
    Hud_Hide(HUD_MESSAGE);
}

/* Ends the scene of the ice court: nobody is present, and the camera goes to the film of the level.
   (invented name) */
static void Match_LeaveIceWin(void) {
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
}

static void Match_LeaveSave(void) {
}

/* The save is behind: the next screens wait for a button again. (invented name) */
static void Match_LeaveAfterSave(void) {
    s_isAfterSave = FALSE;
}

/* Once all is loaded, starts the wipe when somebody presses CROSS or START, or after a minute. In a
   demonstration it does nothing. */
static void Match_UpdateVenue(void) {
    int leave;

    if (g_setup.demoFlags & 1) {
        return;
    }
    if (g_setup.demoFlags == 0) {
        if (Res_IsQueueEmpty()
            && (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || g_game.time > g_match.endTime)) {
            leave = TRUE;
        } else {
            leave = FALSE;
        }
        Match_UpdateWipe(leave);
    }
}

/* CROSS or START ends the introduction of a player, but not before the wipe into it has covered the screen.
   The end of the script ends it too: see VB_SMGTransTest_IntroPlyr(). */
static void Match_UpdatePlayer(void) {
    if (g_match.isWipeDone == FALSE && Wipe_IsOver() && Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)) {
        g_match.isWipeDone = TRUE;
    }
}

/* Starts the wipe when somebody presses CROSS or START, or after a minute. A demonstration does not wait. */
static void Match_UpdateRules(void) {
    int leave;

    if (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || g_setup.demoFlags
        || g_game.time > g_match.endTime) {
        leave = TRUE;
    } else {
        leave = FALSE;
    }
    Match_UpdateWipe(leave);
}

/* Starts the wipe without waiting for a button, but not while another one runs. GSTATE_MATCH_PRE_MATCH lasts
   until it has covered the screen. (invented name) */
static void Match_UpdatePreMatch(void) {
    Match_UpdateWipe(TRUE);
}

/* Ignores the controls of every player. (prototype name) */
static void VB_SMGUpdatePreServePause(void) {
    Controls_ClearPlayer(0);
    Controls_ClearPlayer(1);
    Controls_ClearPlayer(2);
    Controls_ClearPlayer(3);
}

/* Does nothing. (prototype name) */
static void VB_SMGUpdate_FinishedRally(void) {
}

/* The players react after a rally, each as he won or lost it, and as long as the serve was held. */
static void Match_UpdateReactions(void) {
    u8 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (player->state == PSTATE_POINT_OVER && ++player->stanceTime > 10) {
            u32 role;
            int reaction;

            if (VB_Plyr_AnimIsBlockingandNotFinishing(player)) {
                return;
            }
            if (Script_GetPlayer(SCRIPT_WINNER_2) == player->index) {
                role = 0;
            } else if (Script_GetPlayer(SCRIPT_WINNER_1) == player->index) {
                role = 1;
            } else if (Script_GetPlayer(SCRIPT_LOSER_2) == player->index) {
                role = 2;
            } else {
                role = 3;
            }
            if (role < 2) {
                if (g_match.isMatchOver) {
                    reaction = Random_GetMatchRange(19, 20);
                } else if (g_match.isSetOver) {
                    reaction = 18;
                } else {
                    switch (g_match.numServes) {
                        case 1:
                        case 2:
                        case 3:
                            reaction = Random_GetMatchRange(0, 2);
                            break;
                        case 4:
                        case 5:
                        case 6:
                            reaction = Random_GetMatchRange(3, 5);
                            break;
                        default:
                            reaction = Random_GetMatchRange(6, 8);
                            break;
                    }
                }
            } else {
                if (g_match.isMatchOver) {
                    reaction = 22;
                } else if (g_match.isSetOver) {
                    reaction = 21;
                } else {
                    switch (g_match.numServes) {
                        case 1:
                        case 2:
                        case 3:
                            reaction = Random_GetMatchRange(9, 11);
                            break;
                        case 4:
                        case 5:
                        case 6:
                            reaction = Random_GetMatchRange(12, 14);
                            break;
                        default:
                            reaction = Random_GetMatchRange(15, 17);
                            break;
                    }
                }
            }
            if (role == 0 || role == 2) {
                reaction = g_matchReactions[reaction][0];
            } else {
                reaction = g_matchReactions[reaction][1];
            }
            VB_Plyr_AnimSet(player, reaction, 0, 15, FALSE, PLAYER_ANIM_RATE);
        }
    }
}

/* Updates the reactions. (prototype name) */
static void VB_SMGUpdate_PostRallyPause(void) {
    Match_UpdateReactions();
}

/* The reaction to a point: starts the wipe when its time and the script are over, or when somebody presses
   START or CROSS. (prototype name) */
static void VB_SMGUpdate_ReactToPoint(void) {
    int leave;

    VB_SMG_InterestSmallChange();
    if ((g_game.time > g_match.endTime && Script_IsDone()) || Match_WasButtonPressed(BUTTON_START)
        || Match_WasButtonPressed(BUTTON_CROSS)) {
        leave = TRUE;
    } else {
        leave = FALSE;
    }
    Match_UpdateWipe(leave);
}

/* The rally: only the interest of the crowd changes. (prototype name) */
static void VB_SMGUpdate_PlayingRally(void) {
    VB_SMG_InterestSmallChange();
}

/* The replay of the rally: only the interest of the crowd changes. (prototype name) */
static void VB_SMGUpdate_RePlayingRally(void) {
    VB_SMG_InterestSmallChange();
}

/* After the replay: the interest of the crowd and the reactions of the players. (prototype name) */
static void VB_SMGUpdate_PostReplayPause(void) {
    VB_SMG_InterestSmallChange();
    Match_UpdateReactions();
}

/* Does nothing. (prototype name) */
static void VB_SMGUpdate_Umpire(void) {
}

/* The reaction of a team, or the cup of the arcade: starts the wipe when the animations of the pair are about
   to end, with no script and, but for the ice court, an idle umpire, or when somebody presses CROSS or START.
   (prototype name) */
static void VB_SMGUpdate_TeamReaction(void) {
    if (g_match.isIceCourt) {
        g_match.isSceneDone = Match_IsAnimEnding(6) && Script_IsDone();
    } else {
        g_match.isSceneDone = Match_IsAnimEnding(6) && Script_IsDone() && Umpire_IsIdle();
    }
    Match_UpdateWipe(g_match.isSceneDone || Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START));
}

/* Starts the wipe when the scene ends, or when somebody presses CROSS or START. */
static void Match_UpdateSideChange(void) {
    int leave;

    g_match.isSceneDone = Script_IsDone();
    if (g_match.isSceneDone || Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)) {
        leave = TRUE;
    } else {
        leave = FALSE;
    }
    Match_UpdateWipe(leave);
}

/* Does nothing. (prototype name) */
static void VB_SMGUpdate_ReplayMontage(void) {
}

/* Below 8, a press of CROSS hurries the countdown: the next number comes at once, and while CROSS is held the
   numbers after that one last 250 ms each, and not a second. A press before that does nothing. */
static void Match_UpdateContinue(void) {
    if (Match_WasPressed(BUTTON_CROSS)) {
        Hud_SkipCountDown();
        Hud_SetCountDownStep(250);
    } else if (Match_WasReleased(BUTTON_CROSS)) {
        Hud_SetCountDownStep(1000);
    }
}

static void Match_UpdateSave(void) {
}

/* A cup of the tour is shown: the scene is done when the animations of the pair are about to end.
   (invented name) */
static void Match_UpdateTourCup(void) {
    g_match.isSceneDone = Match_IsAnimEnding(20);
}

/* Moves the levels of interest of all and of each team a third of the way to new ones. (prototype name) */
void VB_SMG_InterestChange(u8 interest, u8 happyA, u8 happyB) {
    g_match.levels.all = (g_match.levels.all * 2.0f + interest) / 3.0f;
    g_match.levels.teams[0] = (g_match.levels.teams[0] * 2.0f + happyA) / 3.0f;
    g_match.levels.teams[1] = (g_match.levels.teams[1] * 2.0f + happyB) / 3.0f;
}

/* Moves the levels of interest a third of the way to new ones: `happyA` for `team` and `happyB` for the
   other. (prototype name) */
static void VB_SMG_TeamInterestChange(u8 interest, u8 happyA, u8 happyB, u8 team) {
    g_match.levels.all = (g_match.levels.all * 2.0f + interest) / 3.0f;
    g_match.levels.teams[team] = (g_match.levels.teams[team] * 2.0f + happyA) / 3.0f;
    g_match.levels.teams[team ^ 1] = (g_match.levels.teams[team ^ 1] * 2.0f + happyB) / 3.0f;
}

/* Moves the level of interest of one team a third of the way to a new one. (prototype name) */
void VB_SMG_SingleTeamHappyChange(u8 happy, u8 team) {
    g_match.levels.teams[team] = (g_match.levels.teams[team] * 2.0f + happy) / 3.0f;
}

/* Moves the levels of interest a thousandth of the way to their usual ones. (prototype name) */
static void VB_SMG_InterestSmallChange(void) {
    g_match.levels.all = (g_match.levels.all * 999.0f + g_match.residualInterest) / 1000.0f;
    g_match.levels.teams[0] = (g_match.levels.teams[0] * 999.0f + g_match.levels.modifyHappy[0]) / 1000.0f;
    g_match.levels.teams[1] = (g_match.levels.teams[1] * 999.0f + g_match.levels.modifyHappy[1]) / 1000.0f;
}

/* Raises the interest of the crowd a quarter of the way to `target`. (prototype name) */
void VB_SMG_InterestUp(u8 target) {
    if (g_match.levels.all < target) {
        g_match.levels.all = (g_match.levels.all * 3.0f + target) / 4.0f;
    }
}

/* Lowers the interest of the crowd a quarter of the way to `target`. (prototype name) */
void VB_SMG_InterestDown(u8 target) {
    if (g_match.levels.all > target) {
        g_match.levels.all = (g_match.levels.all * 3.0f + target) / 4.0f;
    }
}

/* Who wins the rally, and why? `team` is the one that sent the ball over. */
static void Match_JudgeBall(sBall *ball, u8 team) {
    f32 x = ball->landing.x;
    f32 z = ball->landing.y;
    int isFarOut = FALSE;

    if (g_players[team * 2].flags & PLAYER_FAR_SIDE) {
        x = -x;
    }
    g_match.winner = team;
    g_match.reason = RALLY_IN;
    if (z < -g_court.z || z > g_court.z) {
        g_match.winner = team ^ 1;
        g_match.reason = RALLY_OUT;
        if (z > -g_court.z - 0.15f && z < g_court.z + 0.15f) {
            VB_SMG_TeamInterestChange(160, 32, 160, team);
            g_match.bUseUmpire = 1;
        } else {
            isFarOut = TRUE;
        }
    } else if (z < -g_court.z + 0.15f || z > g_court.z - 0.15f) {
        VB_SMG_TeamInterestChange(192, 160, 32, team);
        g_match.bUseUmpire = 1;
    }
    if (x > g_court.x) {
        g_match.winner = team ^ 1;
        g_match.reason = RALLY_OUT;
        if (x < g_court.x + 0.5f) {
            VB_SMG_TeamInterestChange(160, 32, 160, team);
            g_match.bUseUmpire = 1;
        } else {
            isFarOut = TRUE;
        }
    } else if (x > g_court.x - 0.5f) {
        VB_SMG_TeamInterestChange(192, 160, 32, team);
        g_match.bUseUmpire = 1;
    }
    if (isFarOut) {
        g_match.bUseUmpire = 0;
    }
    if (x < 0.0f) {
        g_match.winner = team ^ 1;
        g_match.reason = RALLY_TOUCHED;
        if (x < g_court.x + 0.5f) {
            VB_SMG_TeamInterestChange(144, 112, 144, team);
        }
    } else if (x < 0.5f) {
        VB_SMG_TeamInterestChange(208, 240, 48, team);
    }
    if (ball->flags & BALL_NET_CROSS_ERROR) {
        g_match.winner = team ^ 1;
        VB_SMG_TeamInterestChange(240, 32, 240, team);
        if (ball->flags & BALL_UNDER_NET) {
            g_match.reason = RALLY_BALL_UNDER_NET;
        } else {
            g_match.reason = RALLY_BALL_WIDE_NET;
        }
    }
    if (ball->flags & BALL_TWO_TOUCHES) {
        g_match.winner = team ^ 1;
        g_match.reason = RALLY_TWO_TOUCHES;
        g_match.bUseUmpire = 1;
    } else if (ball->flags & BALL_FOUR_TOUCHES) {
        g_match.winner = team ^ 1;
        g_match.reason = RALLY_FOUR_TOUCHES;
        g_match.bUseUmpire = 1;
    }
}

/* The umpire shows why the rally ended. */
void Match_PlayUmpire(void) {
    int sound = -1;

    switch (g_match.reason) {
        case RALLY_OUT:
            sound = UMPIRE_SAYS_BALLOUT;
            Umpire_Play(UMPIRE_ANIM_BALL_OUT);
            break;
        case RALLY_IN:
            sound = UMPIRE_SAYS_BALLIN;
            if (g_players[g_match.winner << 1].flags & PLAYER_FAR_SIDE) {
                Umpire_Play(UMPIRE_ANIM_BALL_IN0);
            } else {
                Umpire_Play(UMPIRE_ANIM_BALL_IN1);
            }
            break;
        case RALLY_TOUCHED:
            sound = UMPIRE_SAYS_TOUCHED;
            Umpire_Play(UMPIRE_ANIM_TOUCHED);
            break;
        case RALLY_FOUR_TOUCHES:
            sound = UMPIRE_SAYS_TOUCHED;
            Umpire_Play(UMPIRE_ANIM_FOUR_TOUCH_FOUL);
            break;
        case RALLY_TWO_TOUCHES:
            sound = UMPIRE_SAYS_TOUCHED;
            Umpire_Play(UMPIRE_ANIM_TWO_TOUCH_FOUL);
            break;
        case RALLY_PLAYER_UNDER_NET:
            break;
        case RALLY_BALL_UNDER_NET:
            sound = UMPIRE_SAYS_NET;
            Umpire_Play(UMPIRE_ANIM_BALL_UNDER_NET);
            break;
        case RALLY_BALL_WIDE_NET:
            sound = UMPIRE_SAYS_PYLON;
            Umpire_Play(UMPIRE_ANIM_ANTENNAE_FOUL);
            break;
    }
    if (!g_match.isMatchOver && sound != -1) {
        Sound_PlayUmpire(sound, TRUE);
    }
}

/* The MESSAGE_... for why the rally ended, or 0 if there is none. Four touches are a plain foul if the team
   that lost had served, and no touch that counts had sent the ball back to it since: didServe is cleared
   then. */
static int Match_GetReasonMessage(void) {
    int message = 0;

    switch (g_match.reason) {
        case RALLY_OUT:
            message = MESSAGE_OUT;
            break;
        case RALLY_IN:
            message = MESSAGE_IN;
            break;
        case RALLY_TOUCHED:
            message = g_match.isIceCourt ? 0 : MESSAGE_TOUCHED;
            break;
        case RALLY_FOUR_TOUCHES: {
            int player = g_match.winner * 2;

            if (g_stats.players[player ^ PLAYER_TEAM].didServe
                || g_stats.players[player ^ (PLAYER_TEAM | PLAYER_PARTNER)].didServe) {
                message = MESSAGE_FOUL;
            } else {
                message = MESSAGE_FOUR_TOUCHES;
            }
            break;
        }
        case RALLY_TWO_TOUCHES:
            message = MESSAGE_TWO_TOUCHES;
            break;
        case RALLY_PLAYER_UNDER_NET:
            message = MESSAGE_UNDER_NET;
            break;
    }
    return message;
}

/* Shows who won the point, the set or the match, and why. Against the computer, the end of the match says
   whether the people won, and not why, and changes the music. The end of any match calls the announcer. The
   ice court has cases here, but never comes. */
void Match_ShowResult(void) {
    u32 reason;
    u32 result = MESSAGE_NONE;

    if (g_match.isMatchOver) {
        result = g_match.winner ? MESSAGE_B_WINS_MATCH : MESSAGE_A_WINS_MATCH;
        if (g_match.computerTeams == COMPUTER_PLAYS_B) {
            reason = g_match.winner ? MESSAGE_YOU_LOSE : MESSAGE_YOU_WIN;
        } else if (g_match.computerTeams == COMPUTER_PLAYS_A) {
            reason = g_match.winner ? MESSAGE_YOU_WIN : MESSAGE_YOU_LOSE;
        } else {
            reason = Match_GetReasonMessage();
        }
        switch (reason) {
            case MESSAGE_YOU_LOSE:
                Music_Set(MUSIC_LOSE, g_setup.levelArchive);
                Sound_PlayAnnouncer(ANNOUNCER_YOU_LOSE, 1);
                break;
            case MESSAGE_YOU_WIN:
                Music_Set(MUSIC_WIN, g_setup.levelArchive);
                Sound_PlayAnnouncer(ANNOUNCER_YOU_WIN, 1);
                break;
            default:
                if (result == MESSAGE_A_WINS_MATCH) {
                    Sound_PlayAnnouncer(ANNOUNCER_A_WINS_MATCH, 1);
                } else {
                    Sound_PlayAnnouncer(ANNOUNCER_B_WINS_MATCH, 1);
                }
                break;
        }
    } else if (g_match.isSetOver) {
        if (!g_match.isIceCourt) {
            result = g_match.winner ? MESSAGE_B_WINS_SET : MESSAGE_A_WINS_SET;
        }
        reason = Match_GetReasonMessage();
    } else {
        if (!g_match.isIceCourt) {
            result = g_match.winner ? MESSAGE_B_WINS_POINT : MESSAGE_A_WINS_POINT;
        }
        reason = Match_GetReasonMessage();
    }
    if (g_game.subGame == SUB_GAME_MATCH) {
        reason = MESSAGE_NONE;
    }
    VB_Hud_SetMessage(reason, result);
    Hud_Show(HUD_MESSAGE);
}
