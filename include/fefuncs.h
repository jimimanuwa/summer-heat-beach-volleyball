// fefuncs.h -- what the menus of the front end do: the functions that the "Feck\*.dat" files call by number
//
// The prefix is from the tags "VB_FE_CharTerm", "VB_FE_Crunch" and "VB_FE_ClearSlot"; the names are invented
// unless noted.

#ifndef FEFUNCS_H
#define FEFUNCS_H

#include "cardslot.h"
#include "feck.h"
#include "game.h"
#include "resdata.h"
#include "setup.h"

// What has been chosen in the main menu. The order of g_feModePlayers and of two jump tables.
enum {
    FE_MODE_ARCADE,
    FE_MODE_EXHIBITION,
    FE_MODE_TOUR,
    FE_MODE_BEACH_BOWLS,
    FE_MODE_ICE_COURT,
    FE_MODE_NERD_SMASH,
    FE_MODE_TRAINING,
    FE_MODE_DEMO,                   // nobody has touched the controllers in the title screen
    FE_MODE_MAIN_DEMO,              // nor in the main menu: the front end comes back to it
    FE_MODE_NONE
};

// Screens of "Feck\Main.dat"
enum {
    FE_SCREEN_PROFILES = 2,
    FE_SCREEN_MAIN = 3,
    FE_SCREEN_EXHIBITION_PADS = 5,  // _PADS: where the controllers are chosen
    FE_SCREEN_ICE_COURT_PADS = 6,
    FE_SCREEN_OPTIONS = 11,
    FE_SCREEN_TOUR_MENU = 28,
    FE_SCREEN_TOUR_DIFFICULTY = 30,
    FE_SCREEN_UNUSED_TOUR_PADS = 33,    // the same menu as the next one. Only the triangle of two screens
                                        // leads to it, and nothing leads to those two
    FE_SCREEN_TOUR_PADS = 34,
    FE_SCREEN_TOUR = 35,
    FE_SCREEN_KNOCKOUT = 37,
    FE_SCREEN_LEAGUE = 38,
    FE_SCREEN_ONE_OFF = 40,         // the four of tournamentScreens that are TOURNAMENT_ONE_OFF
    FE_SCREEN_DOUBLE_LEAGUE = 41,
    FE_SCREEN_TRAINING = 43,
    FE_SCREEN_MINI_GAMES = 45,
    FE_SCREEN_BEACH_BOWLS_PADS = 47,
    FE_SCREEN_NERD_SMASH_PADS = 50,
    FE_SCREEN_ARCADE_PADS = 53,
    FE_SCREEN_TITLE = 59,
    FE_SCREEN_CONTINUE_PADS = 61,   // of the tour that is saved
    FE_SCREEN_LOSE_TOUR = 62,       // asks whether to give up the tour that is saved
    FE_SCREEN_KNOCKOUT_PLAYED = 63, // the same three after a match
    FE_SCREEN_LEAGUE_PLAYED = 64,
    FE_SCREEN_DOUBLE_LEAGUE_PLAYED = 65,
    FE_SCREEN_FIRST_TITLE = 66      // when the game starts: it looks at the memory card, and then goes on to
                                    // FE_SCREEN_TITLE
};

#define NUM_TRACKS          11              // of the match

// Indices in g_feckValues: the option selected last on a screen of "Feck\Main.dat". Each screen of that file
// keeps its option at its own number
enum {
    FE_VALUE_PROFILE_MENU = 0,      // "NEW PROFILE" or "LOAD PROFILE"
    FE_VALUE_PROFILE = 2,
    FE_VALUE_EXHIBITION_DIFFICULTY = 4,
    FE_VALUE_LOCATION = 10,
    FE_VALUE_OPTIONS = 11,
    FE_VALUE_UNUSED_GAME_SETTINGS = 23, // no action of the file leads to this screen: the settings are on 55
    FE_VALUE_SOUND_OPTIONS = 24,
    FE_VALUE_ARCADE_DIFFICULTY = 26,
    FE_VALUE_TOUR_MENU = 28,        // "CONTINUE", for the tour that is saved, or "NEW GAME"
    FE_VALUE_TOUR_DIFFICULTY = 30,
    FE_VALUE_TOURNAMENT = 35,
    FE_VALUE_TRAINING_LEVEL = 43,   // basic or advanced
    FE_VALUE_TRAINING_SKILL = 44
};

//
// fefuncs.c: FE_GetFirstScreen(), FE_SetUpMatch() and FE_GetString() are called by name, the others by number
//
extern int g_feCanChangeCamera;         // in the menu of the pause
extern int g_feHasNextSkill;
extern int g_feCanResume;               // not while a controller is missing
extern int g_feHasLookedAtCard;         // FE_FinishLookingAtCard() has run once (invented name)

int FE_GetFirstScreen(void);
void FE_SetUpMatch(void);
void FE_StartMenuMusic(void);
void FE_PlayDifficultySound(void);
void FE_ChooseMiniGames(void);
void FE_ChooseArcade(void);
void FE_ChooseExhibition(void);
void FE_ChooseTour(void);
void FE_ChooseBeachBowls(void);
void FE_ChooseIceCourt(void);
void FE_ChooseNerdSmash(void);
void FE_ChooseTraining(void);
void FE_ChooseBeachHouse(void);
void FE_SetKey(sFeckItem *item);
void FE_ShowUnlocks(sFeckText *text, s8 oneTournament);
void FE_UpdateSpectrum(sFeckSprite *sprite);
void FE_ShowSkill(sFeckText *text);
void *FE_CreateOptionsDoor(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_OpenGameSettings(void);
void FE_CancelGameSettings(void);
void FE_UpdateGameSetting(sFeckText *text, s8 option);
void FE_OpenSoundOptions(void);
void FE_CancelSoundOptions(void);
void FE_UpdateAudioMode(sFeckText *text, s8 option);
void FE_OpenScreenAdjust(void);
void FE_CancelScreenAdjust(void);
void FE_ResetScreenAdjust(void);
void FE_InputScreenAdjust(void);
void *FE_CreateProfileLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_ShowInitials(sFeckText *text, s8 profile);
void FE_LoadProfile(void);
void FE_CreateProfile(void);
void *FE_CreateTitleLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_LoadGames(sFeckLayer *layer);
void FE_SaveProfile(void);
void FE_UpdateEntry(sFeckText *text, s8 row, s8 column);
void *FE_CreateCheatLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void  FE_UpdateCheatLayer(sObject *object);
void FE_PulseSprite(sFeckSprite *sprite, s8 option);
void FE_PulseText(sFeckText *text, s8 option);
void FE_BlinkSprite(sFeckSprite *sprite, s8 unkArg1, s8 unkArg2);
void FE_BlinkText(sFeckText *text, s8 unkArg1, s8 unkArg2);
void FE_StartMatch(sFeckLayer *layer);
void FE_ShowResume(sFeckText *text);
void FE_ShowNextSkill(sFeckText *text);
void FE_ShowCamera(sFeckText *text);
void FE_Replay(void);
void FE_StartNextSkill(void);
void FE_Retry(void);
void FE_Resume(void);
void FE_Quit(void);
void FE_LeaveHouseSpot(void);
void FE_UpdateTrack(sFeckText *text, s8 option);
void FE_UpdateVibration(sFeckText *text, s8 option);
void FE_UpdateCamera(sFeckText *text, s8 option);
void FE_UpdateVolume(sFeckSprite *sprite, s8 option, s8 channel);
void FE_OpenPauseSettings(void);
void FE_CancelPauseSettings(void);
void FE_Cross(sFeckSprite *sprite, s8 toTheLeft);
void FE_Scroll(sFeckSprite *sprite);
void FE_TurnSun(sFeckSprite *sprite, s8 sun);
void *FE_CreateLockable(sFeckLayer *layer, sFeckItemDef *def);
void FE_SwingLocks(sFeckSprite *sprite, s8 option);
void *FE_CreateLocationLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_UpdateLocationLock(sFeckSprite *lock, s8 option);
void FE_UpdateVideoLock(sFeckSprite *lock, s8 video);
void *FE_CreateArcadeLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateMainLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateTourLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_BeginTour(void);
void *FE_CreateTourDifficultyLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateTrainingLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateSkillLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateMiniGameLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_UpdateMiniGameLock(sFeckSprite *lock, s8 option);
void *FE_CreateStartLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_InputStart(sFeckLayer *layer);
void *FE_CreateMainMenuLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_InputMainMenu(sFeckLayer *layer);
void FE_ShowAvailable(sFeckItem *item, s8 option);
void FE_UpdateNerdSmashOption(sFeckText *text, s8 option);
void FE_UpdateIceCourtOption(sFeckText *text, s8 option);
void FE_UpdateBeachBowlsOption(sFeckText *text, s8 option);
void FE_StartTournament(void);
void *FE_CreateTournamentLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_InputTournaments(sFeckLayer *layer);
void FE_InputQuestion(sFeckLayer *layer);
void FE_ColorTournament(sFeckSprite *sprite, s8 tournament);
void *FE_CreateSmallTableLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateTableLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_ShowPairName(sFeckText *text, s8 row, s8 player);
void FE_ShowStanding(sFeckText *text, s8 row, s8 column);
void FE_ShowSign(sFeckText *text, s8 row);
void *FE_CreateFixturesLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_ShowRound(sFeckText *text, s8 total);
void *FE_CreateSmallFixturesLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_ShowPairNumber(sFeckText *text, s8 row);
void FE_ShowFixtureName(sFeckText *text, s8 row, s8 player);
void FE_ShowKnockoutPair(sFeckItem *item, s8 row);
void FE_ShowKnockoutName(sFeckText *text, s8 row, s8 player);
void *FE_CreateKnockoutLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_ShowFinalist(sFeckText *text, s8 side, s8 player);
void FE_ShowFinal(sFeckItem *item);
void FE_ShowSets(sFeckText *text);
void *FE_CreateControllerLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *FE_CreateCharacterLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_UpdatePadIcon(sFeckSprite *sprite, s8 pad, s8 socket);
void FE_ShowPerson(sFeckItem *item, s8 player);
void *FE_CreateModel(sFeckLayer *layer, sFeckItemDef *def);
void FE_ShowLockedCharacter(sFeckItem *item, s8 character);
void FE_ShowPortrait(sFeckItem *item, s8 player);
void FE_ShowCharacterName(sFeckText *text, s8 player);
void FE_ShowBirthDate(sFeckText *text, s8 player);
void FE_ShowCountry(sFeckText *text, s8 player);
void FE_ShowSpeed(sFeckSprite *sprite, s8 player);
void FE_ShowControl(sFeckSprite *sprite, s8 player);
void FE_ShowPower(sFeckSprite *sprite, s8 player);
void FE_ShowStar(sFeckItem *item, s8 player, s8 ability);
void FE_ShowPlayerState(sFeckSprite *sprite, s8 player);
char *FE_GetString(int id);

//
// fehouse.c: all called by number
//
void *FE_CreateHouseLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_PlayMusicVideo(void);
void FE_PlayGameVideo(void);
void *FE_CreateJukeboxLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void FE_PlayTrackStream(int track);
void FE_PlaySelectedTrack(void);
void FE_ScrollJukebox(void);
void FE_ShowTrackOn(sFeckItem *item, s8 line);
void FE_ToggleTrack(void);
void FE_ShowTrackName(sFeckText *text, s8 line);
void FE_ShowTrackNumber(sFeckText *text, s8 line);
void FE_ShowPlayedTrack(sFeckText *text);
void FE_ShowTrackTime(sFeckText *text);
void FE_ShowCompleted(sFeckItem *item, s8 kind, s8 difficulty);
void FE_ShowNumCompleted(sFeckText *text, s8 ofTour, s8 difficulty);
void FE_ShowWinner(sFeckText *text, s8 difficulty, s8 player);
void FE_ChooseNewTour(sFeckLayer *layer);

#endif
