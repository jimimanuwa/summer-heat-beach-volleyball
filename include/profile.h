// profile.h -- the player's profile: options, unlocks and tournament. It is what a saved game keeps.
//
// Names are invented unless noted. Unknown ranges are named by their offset.

#ifndef PROFILE_H
#define PROFILE_H

#include "common.h"
#include "setup.h"

#define PROFILE_NAME_SIZE   6

#define NUM_SKILLS          6               // of the training

typedef struct {
    char name[PROFILE_NAME_SIZE];   // three initials and two dots: "A.S.C"
    u8   unk6[2];
    f32  version;                   // 1 (prototype name)
    u8   checksum;                  // makes the sum of all the bytes 0
    u8   unkD[3];
    u32  soundMode:1;               // SOUND_SURROUND or SOUND_STEREO (sound.h)
    u32  vibration:1;
    u32  points:2;                  // to win a set: 5, 7, 10 or 15
    u32  sets:2;                    // in a match: 1, 3 or 5
    u32  unk10:2;
    u32  musicVolume:8;             // 0 to 100
    u32  effectsVolume:8;
    u32  speechVolume:8;
    u16  tracks;                    // one bit for each that the jukebox plays in a match
    s8   screenX;                   // where the picture is on the screen
    s8   screenY;
    u32  unlocked[44];              // one bit for each id
    int  tournament;                // the one in play
    sTournament tournamentState;    // what sSetup keeps about it
    u32  wonInTour;                 // what sSetup.wonTournaments and openTournaments will be. With none open,
    u32  openInTour;                // `tournamentState` does not hold
    int  tourDifficulty;
    sSetupPlayer players[2];        // of the tour
    u32  wonTournaments[4];         // one bit for each, for each difficulty of the tour
    u8   winners[4][2];             // for each difficulty, the pair that last ended the arcade, or 0
    u8   passedSkills[2];           // one bit for each, for each level of the training
    u8   hasTour;
    s8   language;                  // LANGUAGE_...
    u8   unk388[4];
} sProfile;

// sProfile.language: which dictionary the menus of "Feck\*.dat" take, in the order of feck.c. The other texts
// are in English only: see Game_SetLanguage()
enum {
    LANGUAGE_ENGLISH,
    LANGUAGE_FRENCH,
    LANGUAGE_GERMAN,
    LANGUAGE_ITALIAN,
    LANGUAGE_SPANISH
};

// What may be unlocked: for each kind, the id of its first bit in sProfile.unlocked. sSetup takes them from
// there. The disc has a text for nearly every id, in "unlockunicode_us.txt" (g_unlockTexts), and the names of
// the last locations, of the difficulties, of the videos and of the things of the beach house are from it.
enum {
    UNLOCK_LOCATIONS = 0,           // LEVEL_...: the menu puts the one chosen in sSetup.levelArchive
    // For the player, the last four have other names than the levels have here
    UNLOCK_LOCATION_BOWLS = 8,      // "BEACH BOWLS": LEVEL_CREDITS
    UNLOCK_LOCATION_MOUNTAIN,       // "MOUNTAIN VIEW": LEVEL_ICE_COURT
    UNLOCK_LOCATION_UTOPIA,         // "UTOPIA BEACH": LEVEL_NERD_SMASH
    UNLOCK_LOCATION_HOUSE,          // "BEACH HOUSE": LEVEL_POOL_PARTY, and not LEVEL_BEACH_HOUSE
    UNLOCK_CHARACTERS = 32,         // CHARACTER_...
    UNLOCK_OUTFITS = 64,            // 16 for each character: see UNLOCK_OUTFIT()
    UNLOCK_ACCESSORIES = 416,       // 8 for each character: see UNLOCK_ACCESSORY()
    UNLOCK_MINI_GAMES = 608,
    UNLOCK_NERD_SMASH = 608,        // the order of the menu, and not that of MINI_GAME_...
    UNLOCK_ICE_COURT,
    UNLOCK_BEACH_BOWLS,
    UNLOCK_TOUR_DIFFICULTIES = 616,
    UNLOCK_TOUR_EASY = 616,
    UNLOCK_TOUR_MEDIUM,
    UNLOCK_TOUR_HARD,
    UNLOCK_TOUR_EXPERT,
    UNLOCK_ARCADE_DIFFICULTIES = 624,
    UNLOCK_ARCADE_EASY = 624,
    UNLOCK_ARCADE_MEDIUM,
    UNLOCK_ARCADE_HARD,
    UNLOCK_ARCADE_EXPERT,
    UNLOCK_VIDEO_SUM_41 = 640,      // the music videos
    UNLOCK_VIDEO_PINK,
    UNLOCK_VIDEO_KYLIE_1,
    UNLOCK_VIDEO_SPRUNG_MONKEY,
    UNLOCK_VIDEO_KYLIE_2,
    UNLOCK_GAME_VIDEO_VEXX,         // and those of other games
    UNLOCK_GAME_VIDEO_BURNOUT_2,
    UNLOCK_GAME_VIDEO_SPEED_KINGS,
    UNLOCK_GAME_VIDEO_ASB_2004,
    UNLOCK_GAME_VIDEO_MISSING,      // there is no such video
    UNLOCK_GAME_VIDEO_ATV,
    UNLOCK_GAME_VIDEO_XGRA,
    UNLOCK_HOUSE_TRUCK,             // things of the beach house: see g_houseFiles
    UNLOCK_HOUSE_BOOKENDS,
    UNLOCK_HOUSE_XGRA_BIKE,
    UNLOCK_HOUSE_HOT_TUB,
    UNLOCK_HOUSE_PHOTO_ALBUM,
    UNLOCK_HOUSE_TEAM_PHOTO,
    UNLOCK_HOUSE_NOTICE_BOARD,
    UNLOCK_HOUSE_SHOWERING_GIRL,
    UNLOCK_TRAINING_LEVELS = 672,
    UNLOCK_NORMAL_TRAINING = 672,
    UNLOCK_ADVANCED_TRAINING,
    UNLOCK_SKILLS = 680,            // in the order of TUTORIAL_MOVE, and so on
    UNLOCK_NORMAL_MOVE = 680,
    UNLOCK_NORMAL_SERVE,
    UNLOCK_NORMAL_PASS,
    UNLOCK_NORMAL_SET,
    UNLOCK_NORMAL_ATTACK,
    UNLOCK_NORMAL_BLOCK,
    UNLOCK_ADVANCED_SKILLS = 688,
    UNLOCK_ADVANCED_MOVE = 688,
    UNLOCK_ADVANCED_SERVE,
    UNLOCK_ADVANCED_PASS,
    UNLOCK_ADVANCED_SET,
    UNLOCK_ADVANCED_ATTACK,
    UNLOCK_ADVANCED_BLOCK
};

#define OPEN_CHARACTERS     14              // the others have to be unlocked
#define OUTFITS_STRIDE      16
#define ACCESSORIES_STRIDE  8

// The id of one outfit, or of one accessory, of a character. The first five outfits are the colors of one
// model, and the next five, those of another
#define UNLOCK_OUTFIT(character, outfit) \
    (UNLOCK_OUTFITS + (character) * OUTFITS_STRIDE + (outfit))
#define UNLOCK_ACCESSORY(character, accessory) \
    (UNLOCK_ACCESSORIES + (character) * ACCESSORIES_STRIDE + (accessory))
#define MAX_NEW_UNLOCKS     16

extern sProfile gCurrentProfile;

// profile.c
void Profile_Init(void);
void Profile_Create(const char *name);
void Profile_ResetUnlocks(void);
void Profile_SetSoundMode(u32 soundMode);
void Profile_SetEffectsVolume(u8 effectsVolume);
void Profile_SetMusicVolume(u8 musicVolume);
void Profile_SetSpeechVolume(u8 speechVolume);
void Profile_SetVibration(u8 vibration);
void Profile_SetLanguage(int language);
int  Profile_GetLanguage(void);
void Profile_SetPoints(u32 points);
void Profile_SetSets(u32 sets);
void Profile_SetTrack(u8 track, int isOn);
void func_0012BA48(void);                       // empty
void Profile_KeepTournament(void);              // keeps the tournament in play in the profile
void Profile_Apply(void);                       // the game takes the options, unlocks and tournament
void Profile_SetUnlocked(int id, int unlock);
u32  Profile_GetSoundMode(void);
u8   Profile_GetEffectsVolume(void);
u8   Profile_GetMusicVolume(void);
u8   Profile_GetSpeechVolume(void);
u8   Profile_GetVibration(void);
u32  Profile_GetPoints(void);
u32  Profile_GetSets(void);
int  Profile_HasTrack(u8 track);
int  Profile_IsUnlocked(int id);
void Profile_GetUnlocks(sSetup *setup);
void Profile_SetChecksum(sProfile *profile);
int  Profile_Check(const sProfile *profile);
int  Profile_GetOutfitId(int character, int outfit);
int  Profile_GetAccessoryId(int character, int accessory);

void Screen_SetOffset(s16 x, s16 y);            // moves the picture on the screen

#endif
