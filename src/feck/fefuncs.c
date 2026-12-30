// fefuncs.c -- what the menus of the front end do
//
// "Feck\*.dat" calls these by their number in g_feckFunctions, and says what each one gets: `unused` is an
// argument that it passes to all of one kind. Names are invented unless noted.

#include "arcade.h"
#include "cameras.h"
#include "fefuncs.h"
#include "cardslot.h"
#include "cardsys.h"
#include "cheat.h"
#include "feck.h"
#include "fnt.h"
#include "inp.h"
#include "libc.h"
#include "mat.h"
#include "mcmenu.h"
#include "menu.h"
#include "profile.h"
#include "random.h"
#include "setup.h"
#include "snd.h"
#include "sound.h"
#include "tour.h"
#include "vbfe.h"
#include "vec.h"

#define NUM_OPENING_SOUNDS  6
#define NUM_CAMERAS         3
#define LAST_INITIAL        36
#define TITLE_TIME          (30 * 60)       // frames that a screen waits for the player before the demo
#define TEX_PADLOCK         109             // in "Feck\Main.dat"
#define TEX_PORT_2A         59
#define TEX_PORT_1A         63
#define TEX_PORT_2          130
#define TEX_PORT_1          131

// An entry changes when its time passes ENTRY_TIME. The time goes faster as the button stays down.
#define ENTRY_TIME          2000
#define ENTRY_FIRST_SPEED   50
#define ENTRY_LAST_SPEED    300

#define PORTRAITS_IN_ROW    11
#define FIRST_PLAYER        2               // in g_fePlayerOfPad: 0 is no controller, 1 one that nobody has
#define STAR_LEVEL          9               // of an ability that gets a star
#define STAT_WIDTH          11              // of the bar, for each point
#define STICK_DEAD_ZONE     32
#define TURN_SPEED          5               // of a model, in degrees
#define MAX_IDLE_FRAMES     10              // before a model turns back by itself

#define GET_R(rgba)         ((u8)(rgba))
#define GET_G(rgba)         ((u8)((rgba) >> 8))
#define GET_B(rgba)         ((u8)((rgba) >> 16))
#define GET_A(rgba)         ((u8)((rgba) >> 24))
#define FE_SOUND_BANK       1

// Sounds of FE_SOUND_BANK. The longest takes three seconds: they are not the music, which is a stream
#define FE_SOUND_DIFFICULTY     1
#define FE_SOUND_ARCADE         8
#define FE_SOUND_EXHIBITION     19
#define FE_SOUND_TOUR           28
#define FE_SOUND_MINI_GAMES     29
#define FE_SOUND_TRAINING       30
#define FE_SOUND_BEACH_BOWLS    31
#define FE_SOUND_ICE_COURT      32
#define FE_SOUND_NERD_SMASH     33

// Strings of the dictionary
#define TEXT_SETS_OF_3      1069            // "3 SET MATCH"
#define TEXT_SETS_OF_5      1070            // "5 SET MATCH"
#define TEXT_SETS_OF_1      1085            // "1 SET MATCH"
#define TEXT_MUSIC_TRACK    1224            // "MUSIC TRACK"
#define TEXT_RESUME_GAME    1249            // "RESUME GAME"
#define TEXT_CAMERA         1253            // "CAMERA"
#define TEXT_BLANK          1362            // " "
#define TEXT_NEXT_SKILL     1437            // "NEXT SKILL"
#define TEXT_UNLOCKS        1497            // "UNLOCKS AVAILABLE"
#define TEXT_ONE_UNLOCK     1498            // "1 UNLOCK AVAILABLE"
#define TEXT_NO_UNLOCKS     1499            // "NO UNLOCKS AVAILABLE"

typedef struct {
    s8  character;                  // -1 until it is chosen
    s8  outfit;
    s8  unk2[4];
    u16 flags;                      // one bit for each accessory: see outfitParts
} sPlayerChoice;

#define NOT_CHOSEN          { -1, -1, { -1, -1, -1, -1 }, 0 }

typedef struct {
    s8 state;                       // SLOT_...
    s8 team;
    s8 member;                      // of the team
    s8 padNum;
    u16 angle;                      // of the model
    u8 turn;                        // of those with the same controller. Only 0 plays with it, and chooses
                                    // for the others in turn
    u8 isActive;                    // its turn has come
} sPlayerSlot;

// sPlayerSlot.state
enum {
    SLOT_EMPTY,
    SLOT_CHARACTER,                 // choosing one
    SLOT_READY,
    SLOT_OUTFIT,                    // choosing one
    SLOT_PART,                      // and the four parts of it
    SLOT_LAST_PART = SLOT_PART + 3
};

typedef struct {
    s8 numTeams;
    s8 teamSize;
    s8 numPeople;                   // with a controller
    s8 numPlayers;
    sPlayerSlot players[SETUP_MAX_PLAYERS];
} sPlayerSetup;

typedef void sOptionSetter();               // of the profile: some take a byte and some a word

// As the screens show them: of the player, and then of each saved game
static u8 nameInitials[CARDSLOT_GAMES + 1][PROFILE_NAME_SIZE] = {
    "A.S.C", "A.S.C", "A.S.C", "A.S.C", "A.S.C", "A.S.C"
};

// What is being entered: the initials of a new profile, and a cheat code. 0 is a blank, 1 to 26 are the
// letters and 27 to 36 the digits
static s8 entries[2][6] = { { 0 } };

sPlayerChoice g_fePlayerChoices[FE_MODE_DEMO][SETUP_MAX_PLAYERS] = {
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN },
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN },
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN },
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN },
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN },
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN },
    { NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN, NOT_CHOSEN }
};

// Controller of each player, or -1, as it was chosen the last time
s8 g_fePlayerPads[FE_MODE_TRAINING][SETUP_MAX_PLAYERS] = {
    { -1, -1, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 },
    { -1, -1, -1, -1 }
};

// Controller of each player, or -1, while it is being chosen
static s8 chosenPads[FE_MODE_TRAINING][SETUP_MAX_PLAYERS] = {
    { -1, -1, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 },
    { -1, -1, -1, -1 }
};

// Where the model of each player stands, for each FE_GetModelFormation() and each SEX_.... The third place is
// for the question mark, before there is a character
static sVec3 modelPositions[3][SETUP_MAX_PLAYERS][3] = {
    {
        { { -0.45f, -0.56f, -5.8f }, { -0.45f, -0.55f, -5.6f }, { -0.45f, 0.5f, -5.5f } },
        { { 0.45f, -0.56f, -5.8f }, { 0.45f, -0.55f, -5.6f }, { 0.45f, 0.5f, -5.5f } },
        { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }
    },
    {
        { { -1.7f, -0.6f, -5.5f }, { -1.8f, -0.6f, -5.1f }, { -2.0f, 0.9f, -4.2f } },
        { { -0.7f, -0.6f, -5.5f }, { -0.7f, -0.6f, -5.1f }, { -0.9f, 0.9f, -4.2f } },
        { { 0.5f, -0.6f, -5.5f }, { 0.6f, -0.6f, -5.1f }, { 0.7f, 0.9f, -4.2f } },
        { { 1.5f, -0.6f, -5.5f }, { 1.7f, -0.6f, -5.1f }, { 2.1f, 0.9f, -4.2f } }
    },
    {
        { { -1.7f, -0.6f, -5.5f }, { -1.8f, -0.6f, -5.1f }, { -2.0f, 0.9f, -4.2f } },
        { { -0.7f, -0.6f, -5.5f }, { -0.7f, -0.6f, -5.1f }, { -0.9f, 0.9f, -4.2f } },
        { { 0.5f, -0.6f, -5.5f }, { 0.6f, -0.6f, -5.1f }, { 0.7f, 0.9f, -4.2f } },
        { { 1.5f, -0.6f, -5.5f }, { 1.7f, -0.6f, -5.1f }, { 2.1f, 0.9f, -4.2f } }
    }
};

// Bits of sPlayerChoice.flags that belong to each of the four parts of an outfit, for each character. Those
// after the 14th have none
static u8 outfitParts[NUM_CHARACTERS][4] = {
    { 0x00, 0x10, 0x03, 0x0C }, { 0x00, 0x00, 0x03, 0x1C }, { 0x00, 0x00, 0x03, 0x1C },
    { 0x00, 0x00, 0x03, 0x1C }, { 0x18, 0x04, 0x03, 0x00 }, { 0x00, 0x04, 0x03, 0x18 },
    { 0x00, 0x00, 0x03, 0x1C }, { 0x04, 0x00, 0x03, 0x18 }, { 0x00, 0x00, 0x03, 0x1C },
    { 0x10, 0x00, 0x03, 0x0C }, { 0x10, 0x00, 0x0B, 0x04 }, { 0x10, 0x00, 0x0B, 0x04 },
    { 0x10, 0x00, 0x03, 0x0C }, { 0x00, 0x00, 0x13, 0x0C }
};

// Turn in each frame of the three suns behind the menus
s16 g_feSunTurns[2][3] = { { -16, 16, -8 }, { -3200, 3328, -3328 } };

// Sound of each character, which plays when it is chosen
int g_feCharacterSounds[NUM_CHARACTERS] = {
    3, 7, 4, 10, 12, 9, 5, 6, 11, 13, 14, 15, 16, 17, 23, 18, 21, 25, 24, 27, 26
};

// One of them, in turns, plays when the title screen opens, and when the front end begins with the main menu
static int openingSounds[NUM_OPENING_SOUNDS] = { 22, 34, 22, 36, 22, 35 };

static int volumeSounds[] = { 4, 5, 6 };    // played when a volume changes

// Screen of each tournament. Nothing reads the second one
static struct {
    s16 screen;
    s16 screenAfterMatch;
} tournamentScreens[SETUP_NUM_TOURNAMENTS] = {
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_LEAGUE, FE_SCREEN_LEAGUE_PLAYED },
    { FE_SCREEN_LEAGUE, FE_SCREEN_LEAGUE_PLAYED },
    { FE_SCREEN_ONE_OFF, FE_SCREEN_ONE_OFF },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_LEAGUE, FE_SCREEN_LEAGUE_PLAYED },
    { FE_SCREEN_DOUBLE_LEAGUE, FE_SCREEN_DOUBLE_LEAGUE_PLAYED },
    { FE_SCREEN_ONE_OFF, FE_SCREEN_ONE_OFF },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_LEAGUE, FE_SCREEN_LEAGUE_PLAYED },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED },
    { FE_SCREEN_DOUBLE_LEAGUE, FE_SCREEN_DOUBLE_LEAGUE_PLAYED },
    { FE_SCREEN_ONE_OFF, FE_SCREEN_ONE_OFF },
    { FE_SCREEN_ONE_OFF, FE_SCREEN_ONE_OFF },
    { FE_SCREEN_DOUBLE_LEAGUE, FE_SCREEN_DOUBLE_LEAGUE_PLAYED },
    { FE_SCREEN_LEAGUE, FE_SCREEN_LEAGUE_PLAYED },
    { FE_SCREEN_KNOCKOUT, FE_SCREEN_KNOCKOUT_PLAYED }
};

static u32 modelIdleFrames[SETUP_MAX_PLAYERS] = { 0 };    // since the player turned the model

sPlayerSetup g_fePlayerSetup = { 0 };

// The options as they were when their screen opened, for the player to go back to
static struct {
    u8 soundMode;
    u8 speechVolume;
    u8 effectsVolume;
    u8 musicVolume;
    u8 vibration;
    u8 camera;
    s8 screenX;
    s8 screenY;
    u8 points;
    u8 sets;
} savedOptions = { 0 };

s8 s_SunWobble = 0;                         // which row of g_feSunTurns. Nothing writes it (prototype name)
s8 s_SuperSpike = 0;                        // an option of the prototype. Here nothing writes it
                                            // (prototype name)
int g_feMode = FE_MODE_NONE;
int g_feSoundHandle = -1;
int g_feLastSound = -1;
u16 g_feSwing = 0;                          // angle that the padlocks swing with
static u8 savedGames = 0;                   // one bit for each on the memory card
int g_feCanChangeCamera = 1;
int g_feCanResume = 1;
int g_feHasNextSkill = 1;
static int isAsking = 0;                    // whether to give up the tournament in play
float g_fePulse = 0.0f;
float g_fePulseStep = 0.033f;
int g_feHasLookedAtCard = 0;

s8 g_fePad;                                 // the one that started the game
s8 g_fePlayerOfPad[INP_MAX_PADS];           // number of the player plus 2, or 0
u32 g_feCharacters;                         // sSetup.characters, less those that are taken
s16 g_feScreenBeforeOptions;

char g_feDifferences[10][32];               // texts
char g_feRoundText[32];
char g_feNumRoundsText[32];
// Pairs of the tournament, in the order that a screen shows them. On the board of a knockout, below 0: the
// pair lost in the round of that row, as -(pair + 1)
s8 g_feOrder[16];

static void FE_PlayOpeningSound(void);
static void FE_PlaySound(u8 bank, int sound);
static void FE_SetUpPlayers(void);
static void FE_UpdateOptionsDoor(sObject *object);
static void FE_UpdateLock(sObject *object);
static void FE_UpdateFixturesLayer(sObject *object);
static void FE_UpdateControllerLayer(sObject *object);
static void FE_UpdateCharacterLayer(sObject *object);
static void FE_NextOutfit(u16 *flags, int character, u8 part);
static void FE_PreviousOutfit(u16 *flags, u8 character, u8 part);
static void FE_TurnModel(int player);
static void FE_UpdateModel(sObject *object);
static void FE_FinishLookingAtCard(sFeckLayer *layer);
static void FE_FinishLoadingGames(sFeckLayer *layer, int loaded);

/* Chooses the screen that the front end opens with: where the player left it. */
int FE_GetFirstScreen(void) {
    int screen;

    if (g_feMode != FE_MODE_DEMO) {
        Music_Set(MUSIC_MENUS, 0);
    }

    switch (g_feMode) {
    case FE_MODE_DEMO:
        screen = FE_SCREEN_TITLE;
        break;

    case FE_MODE_ARCADE:
    case FE_MODE_EXHIBITION:
    case FE_MODE_MAIN_DEMO:
    case FE_MODE_NONE:
    default:
        screen = FE_SCREEN_MAIN;
        FE_PlayOpeningSound();
        break;

    case FE_MODE_BEACH_BOWLS:
    case FE_MODE_ICE_COURT:
    case FE_MODE_NERD_SMASH:
        screen = FE_SCREEN_MINI_GAMES;
        break;

    case FE_MODE_TRAINING:
        screen = FE_SCREEN_TRAINING;
        break;

    case FE_MODE_TOUR:
        screen = FE_SCREEN_TOUR;
        g_feCharacters = g_setup.characters & ~(1 << g_setup.players[0].character) &
                         ~(1 << g_setup.players[1].character);
        if (g_setup.tourResult == TOUR_TOURNAMENT_LOST || g_setup.tourResult == TOUR_NEXT_MATCH) {
            switch (g_setup.tournaments[g_setup.tournament].type) {
            case TOURNAMENT_KNOCKOUT:
                screen = FE_SCREEN_KNOCKOUT;
                if (g_setup.tourResult == TOUR_TOURNAMENT_LOST) {
                    screen = FE_SCREEN_KNOCKOUT_PLAYED;
                }
                break;

            case TOURNAMENT_LEAGUE:
                screen = FE_SCREEN_LEAGUE;
                if (g_setup.tourResult == TOUR_TOURNAMENT_LOST) {
                    screen = FE_SCREEN_LEAGUE_PLAYED;
                }
                break;

            case TOURNAMENT_GROUPS:
            case TOURNAMENT_GROUPS_SEMIS:
                screen = FE_SCREEN_DOUBLE_LEAGUE;
                if (g_setup.tourResult == TOUR_TOURNAMENT_LOST) {
                    screen = FE_SCREEN_DOUBLE_LEAGUE_PLAYED;
                }
                break;
            }
        }
        if (g_setup.tourResult == TOUR_WON) {
            screen = FE_SCREEN_MAIN;
        }
        break;
    }
    return screen;
}

/* Gives the match its players: those who have been chosen, and computer players drawn by lot. */
static void FE_SetUpPlayers(void) {
    int i;

    for (i = 0; i < SETUP_MAX_PLAYERS; i++) {
        if (i < g_fePlayerSetup.numPlayers) {
            g_setup.players[i].character = g_fePlayerChoices[g_feMode][i].character;
            g_setup.players[i].outfit = g_fePlayerChoices[g_feMode][i].outfit;
            g_setup.players[i].accessories = g_fePlayerChoices[g_feMode][i].flags;
            if (g_setup.players[i].accessories & (1 << 4)) {
                g_setup.players[i].accessories |= 1 << 5;      // the last two go together
            }
            g_setup.players[i].isComputer = 1;
            if (!g_fePlayerSetup.players[i].turn) {
                g_setup.players[i].isComputer = 0;
                g_setup.players[i].padNum = g_fePlayerSetup.players[i].padNum;
            }
        } else {
            int character;
            int outfit;

            g_setup.players[i].isComputer = 1;
            while (1) {
                character = Random_GetUnsignedRange(0, NUM_CHARACTERS - 1);
                if (g_feCharacters & (1 << character)) {
                    g_setup.players[i].character = character;
                    g_feCharacters &= ~(1 << character);
                    break;
                }
                if (!g_feCharacters) {
                    break;
                }
            }
            while (1) {
                outfit = Random_GetUnsignedRange(0, NUM_OUTFITS - 1);
                if ((g_setup.outfits[character] >> outfit) & 1) {
                    g_setup.players[i].outfit = outfit;
                    break;
                }
            }
        }
    }
}

/* Gives the match everything that has been chosen in the menus. */
void FE_SetUpMatch(void) {
    switch (g_feMode) {
    case FE_MODE_ARCADE:
        FE_SetUpPlayers();
        g_setup.type = SETUP_ARCADE;
        g_setup.difficulty = g_feckValues[FE_VALUE_ARCADE_DIFFICULTY] + 1;
        Profile_SetPoints(Profile_GetPoints());
        Profile_SetSets(Profile_GetSets());
        break;

    case FE_MODE_EXHIBITION:
        FE_SetUpPlayers();
        g_setup.type = SETUP_EXHIBITION;
        g_setup.difficulty = g_feckValues[FE_VALUE_EXHIBITION_DIFFICULTY] + 1;
        g_setup.location = g_feckValues[FE_VALUE_LOCATION];
        Profile_SetPoints(Profile_GetPoints());
        Profile_SetSets(Profile_GetSets());
        break;

    case FE_MODE_TOUR:
        FE_SetUpPlayers();
        g_setup.type = SETUP_TOUR;
        g_setup.difficulty = g_feckValues[FE_VALUE_TOUR_DIFFICULTY] + 1;
        g_setup.tournament = g_feckValues[FE_VALUE_TOURNAMENT];
        break;

    case FE_MODE_BEACH_BOWLS:
    case FE_MODE_ICE_COURT:
    case FE_MODE_NERD_SMASH:
        FE_SetUpPlayers();
        switch (g_feMode) {
        case FE_MODE_BEACH_BOWLS:
            g_setup.location = MINI_GAME_BEACH_BOWLS;
            break;
        case FE_MODE_ICE_COURT:
            g_setup.location = MINI_GAME_ICE_COURT;
            break;
        case FE_MODE_NERD_SMASH:
            g_setup.location = MINI_GAME_NERD_SMASH;
            break;
        }
        g_setup.type = SETUP_MINI_GAME;
        g_setup.difficulty = 1;
        break;

    case FE_MODE_TRAINING:
        g_setup.type = SETUP_TRAINING;
        g_setup.difficulty = g_feckValues[FE_VALUE_TRAINING_LEVEL] + 1;
        g_setup.location = g_feckValues[FE_VALUE_TRAINING_SKILL];
        g_setup.players[0].padNum = g_fePad;
        break;

    case FE_MODE_DEMO:
    case FE_MODE_MAIN_DEMO:
        g_setup.type = SETUP_DEMO;
        g_setup.location = Random_GetUnsignedRange(0, NUM_LOCATIONS - 1);
        g_setup.difficulty = 0;
        break;
    }
}

/* Plays the next of openingSounds, or skips it if another sound is playing. */
static void FE_PlayOpeningSound(void) {
    FE_PlaySound(FE_SOUND_BANK, openingSounds[g_game.openingSound]);
    g_game.openingSound++;
    g_game.openingSound %= NUM_OPENING_SOUNDS;
}

/* Action: starts the music of the menus. The start button of the title screen calls it. */
void FE_StartMenuMusic(void) {
    Music_Set(MUSIC_MENUS, 0);
}

/* Plays a sound of the front end in place of the one that is playing. */
static void FE_PlaySoundNow(u8 bank, int sound) {
    if (g_feSoundHandle != -1) {
        Snd_Stop(g_feSoundHandle);
        Snd_ReleaseSource(g_feSoundHandle, SND_RELEASE_NOW);
    }
    g_feLastSound = sound;
    Snd_CreateTrackedSource(bank, sound, &g_feSoundHandle);
    Snd_Play(g_feSoundHandle, 0);
    Snd_ReleaseSource(g_feSoundHandle, SND_RELEASE_WHEN_DONE);
}

/* Plays a sound of the front end, unless another is playing. */
static void FE_PlaySound(u8 bank, int sound) {
    if (g_feSoundHandle == -1) {
        g_feLastSound = sound;
        Snd_CreateTrackedSource(bank, sound, &g_feSoundHandle);
        Snd_Play(g_feSoundHandle, 0);
        Snd_ReleaseSource(g_feSoundHandle, SND_RELEASE_WHEN_DONE);
    }
}

/* Effect: plays the sound of the screens that ask for the difficulty of a match, after the one that is
   playing ends. It does not play again until another sound has. The training asks for its own without it. */
void FE_PlayDifficultySound(void) {
    static int delay = -1;                  // frames until it plays

    if (g_feLastSound != FE_SOUND_DIFFICULTY) {
        if (g_feSoundHandle != -1) {
            delay = 1;
        } else if (delay <= 0) {
            FE_PlaySound(FE_SOUND_BANK, FE_SOUND_DIFFICULTY);
            delay = -1;
        } else {
            delay--;
        }
    }
}

/* The next actions choose a mode, and play its sound unless another is playing. This one only plays:
   the mode comes with the mini game. */
void FE_ChooseMiniGames(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_MINI_GAMES);
}

void FE_ChooseArcade(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_ARCADE);
    g_feMode = FE_MODE_ARCADE;
}

void FE_ChooseExhibition(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_EXHIBITION);
    g_feMode = FE_MODE_EXHIBITION;
}

void FE_ChooseTour(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_TOUR);
    g_feMode = FE_MODE_TOUR;
}

void FE_ChooseBeachBowls(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_BEACH_BOWLS);
    g_feMode = FE_MODE_BEACH_BOWLS;
}

void FE_ChooseIceCourt(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_ICE_COURT);
    g_feMode = FE_MODE_ICE_COURT;
}

void FE_ChooseNerdSmash(void) {
    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_NERD_SMASH);
    g_feMode = FE_MODE_NERD_SMASH;
}

/* Action: chooses the training, and plays its sound unless another is playing. The controller that chose it
   is the one that plays. */
void FE_ChooseTraining(void) {
    int i;

    FE_PlaySound(FE_SOUND_BANK, FE_SOUND_TRAINING);
    g_feMode = FE_MODE_TRAINING;
    g_fePlayerSetup.numPlayers = 1;
    g_feCharacters = g_setup.characters;
    g_fePlayerSetup.players[0].turn = 0;
    g_fePlayerChoices[FE_MODE_TRAINING][0].character = CHARACTER_TINA_GOLDING;
    g_fePlayerChoices[FE_MODE_TRAINING][0].outfit = 0;
    g_menuPadMask = 0xFF;
    for (i = 0; i < INP_MAX_PADS; i++) {
        if (g_menuPads[i].pressed & MENU_CROSS) {
            g_menuPadMask = 1 << i;
            g_fePlayerSetup.players[0].padNum = i;
            break;
        }
    }
}

/* Action: closes the menus, and goes to the beach house. */
void FE_ChooseBeachHouse(void) {
    g_setup.type = SETUP_BEACH_HOUSE;
    g_feckOnClosed = VB_Game_FeckMain_ExitToBeachHouse;
    Feck_CloseScreen();
}

/* Effect: moves an item to its first key, for every option: nothing writes s_SuperSpike. */
void FE_SetKey(sFeckItem *item) {
    item->to = &item->keys[s_SuperSpike];
    item->object.flags |= FECK_ITEM_OWN_KEYS;
}

/* Effect: shows how many things a game may still unlock. */
void FE_ShowUnlocks(sFeckText *text, s8 oneTournament) {
    static char buffer[32];
    int count;

    switch (g_feMode) {
    default:
        count = 0;
        break;

    case FE_MODE_ARCADE:
        count = Arcade_CountLocked(g_feckValues[FE_VALUE_ARCADE_DIFFICULTY]);
        break;

    case FE_MODE_TRAINING:
        count = Tutorial_CountLocked(g_feckValues[FE_VALUE_TRAINING_LEVEL]);
        break;

    case FE_MODE_TOUR:
        if (oneTournament) {
            count = Tour_CountLocked(gCurrentProfile.tourDifficulty, g_feckValues[FE_VALUE_TOURNAMENT]);
        } else {
            count = Tour_CountLocked(g_feckValues[FE_VALUE_TOUR_DIFFICULTY] + 1, -1);
        }
        break;
    }

    // BUG: the first case takes the second one's place, and the text reads "1 UNLOCKS AVAILABLE"
    if (count > 0) {
        sprintf(buffer, "%d %s", count, FE_GetString(TEXT_UNLOCKS));
    } else if (count == 1) {
        strcpy(buffer, FE_GetString(TEXT_ONE_UNLOCK));
    } else if (count == 0) {
        strcpy(buffer, FE_GetString(TEXT_NO_UNLOCKS));
    } else {
        strcpy(buffer, " ");
    }
    text->string = buffer;
}

/* Effect: moves the bars of a sound spectrum at random. The louder the music, the higher they are. */
void FE_UpdateSpectrum(sFeckSprite *sprite) {
    int left;
    s16 level;

    sprite->item.move = 0.0f;
    sprite->item.object.flags |= FECK_ITEM_OWN_KEYS;
    level = Random_GetRange(-1, 1);
    level += sprite->level;
    if (level < 6) {
        level = 6;
    } else if (level > 15) {
        level = 15;
    }
    sprite->level = level;
    left = (100 - Profile_GetMusicVolume()) / 6 * 16 + 245;
    sprite->item.object.x = level * 16 - left;
    if (g_sound.musicSource == -1) {
        sprite->item.object.x = -501.0f;
    }
}

/* Effect: explains the selected skill of the training. */
void FE_ShowSkill(sFeckText *text) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += g_feckValues[FE_VALUE_TRAINING_SKILL];
    }
    text->string = strings[index];
}

/* Creates the only layer of a screen that leads to the options, or back from them. */
void *FE_CreateOptionsDoor(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->object.life = 20;
        layer->object.update = FE_UpdateOptionsDoor;
    }
    return layer;
}

/* Opens the options, or the screen that they were opened from. */
static void FE_UpdateOptionsDoor(sObject *object) {
    sFeckLayer *layer = (sFeckLayer *)object;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    if (menu->object.flags & OBJECT_DYING) {
        if (layer->index == menu->def->activeLayer) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            g_feckValues[screen->value] = layer->info->option;
        }
        layer->object.life = 0;
        return;
    }

    if (layer->object.life == 1) {
        layer->object.life = OBJECT_FOREVER;
        if (menu->lastScreen == FE_SCREEN_OPTIONS) {
            menu->nextScreen = g_feScreenBeforeOptions;
        } else {
            g_feScreenBeforeOptions = menu->lastScreen;
            menu->nextScreen = FE_SCREEN_OPTIONS;
            g_feckValues[FE_VALUE_OPTIONS] = 0;
            g_feckValues[FE_VALUE_UNUSED_GAME_SETTINGS] = 0;
            g_feckValues[FE_VALUE_SOUND_OPTIONS] = 0;
        }
    }
}

static int savedLanguage = 0;

/* Action: opens the game settings. */
void FE_OpenGameSettings(void) {
    savedLanguage = Profile_GetLanguage();
    savedOptions.vibration = gCurrentProfile.vibration;
    savedOptions.points = gCurrentProfile.points;
    savedOptions.sets = gCurrentProfile.sets;
}

/* Action: leaves the game settings as they were. */
void FE_CancelGameSettings(void) {
    Profile_SetLanguage((s8)savedLanguage);
    Profile_SetVibration(savedOptions.vibration);
    Profile_SetPoints(savedOptions.points);
    Profile_SetSets(savedOptions.sets);
}

/* Effect: shows one of the game settings, and changes it if it is the selected one. */
void FE_UpdateGameSetting(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;

    if (option == layer->info->option) {
        sOptionSetter *set;
        s8 value;
        int last;
        sFeckTextStyle *style;
        char **strings;
        int index;

        switch (option) {
        case 0:
            value = Profile_GetVibration();
            set = (sOptionSetter *)Profile_SetVibration;
            last = 1;
            break;

        case 1:
            value = Profile_GetPoints();
            set = Profile_SetPoints;
            last = 3;
            break;

        case 2:
            value = Profile_GetSets();
            set = Profile_SetSets;
            last = 2;
            break;

        default:
            return;
        }

        if (g_menuInput.pressed & MENU_SIDEWAYS) {
            Snd_PlaySound(0, SND_MENU_MOVE);
            if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                value++;
                if (value > last) {
                    value = 0;
                }
            } else {
                value--;
                if (value < 0) {
                    value = last;
                }
            }
            set((u8)value);
        }
        text->stringOffset = value;
        style = &g_feckData->textStyles[text->item.from->look];
        strings = g_feckDictionary->strings;
        index = 0;
        if (style->string >= g_feckDictionary->firstString) {
            index = style->string - g_feckDictionary->firstString;
            index += value;
        }
        text->string = strings[index];
    }
}

/* Action: opens the sound options. */
void FE_OpenSoundOptions(void) {
    savedOptions.soundMode = gCurrentProfile.soundMode;
    savedOptions.musicVolume = gCurrentProfile.musicVolume;
    savedOptions.effectsVolume = gCurrentProfile.effectsVolume;
    savedOptions.speechVolume = gCurrentProfile.speechVolume;
}

/* Action: leaves the sound options as they were. */
void FE_CancelSoundOptions(void) {
    Profile_SetSoundMode(savedOptions.soundMode);
    Profile_SetMusicVolume(savedOptions.musicVolume);
    Profile_SetEffectsVolume(savedOptions.effectsVolume);
    Profile_SetSpeechVolume(savedOptions.speechVolume);
}

/* Effect: shows whether the sound is stereo or surround, and changes it if it is the selected option. */
void FE_UpdateAudioMode(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;

    if (option == layer->info->option && (g_menuInput.pressed & MENU_SIDEWAYS)) {
        Snd_PlaySound(0, SND_MENU_MOVE);
        Profile_SetSoundMode(gCurrentProfile.soundMode ^ 1);
    }
    text->stringOffset = gCurrentProfile.soundMode;
    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += text->stringOffset;
    }
    text->string = strings[index];
}

/* Action: opens the screen adjustment. */
void FE_OpenScreenAdjust(void) {
    savedOptions.screenX = gCurrentProfile.screenX;
    savedOptions.screenY = gCurrentProfile.screenY;
}

/* Action: leaves the picture where it was. */
void FE_CancelScreenAdjust(void) {
    gCurrentProfile.screenX = savedOptions.screenX;
    gCurrentProfile.screenY = savedOptions.screenY;
    Screen_SetOffset(gCurrentProfile.screenX, gCurrentProfile.screenY);
}

/* Action: puts the picture back in the middle. */
void FE_ResetScreenAdjust(void) {
    gCurrentProfile.screenX = 0;
    gCurrentProfile.screenY = 0;
    Screen_SetOffset(gCurrentProfile.screenX, gCurrentProfile.screenY);
}

/* Input of the screen adjustment: moves the picture. */
void FE_InputScreenAdjust(void) {
    if (g_menuInput.held & (MENU_SIDEWAYS | MENU_ANY_UP | MENU_ANY_DOWN)) {
        if ((g_menuInput.held & MENU_ANY_LEFT) && gCurrentProfile.screenX > -40) {
            gCurrentProfile.screenX--;
        }
        if ((g_menuInput.held & MENU_ANY_RIGHT) && gCurrentProfile.screenX < 40) {
            gCurrentProfile.screenX++;
        }
        if ((g_menuInput.held & MENU_ANY_UP) && gCurrentProfile.screenY > -40) {
            gCurrentProfile.screenY--;
        }
        if ((g_menuInput.held & MENU_ANY_DOWN) && gCurrentProfile.screenY < 40) {
            gCurrentProfile.screenY++;
        }
        Screen_SetOffset(gCurrentProfile.screenX, gCurrentProfile.screenY);
    }
}

/* Creates the layer that lists the saved games: only those that exist may be selected. */
void *FE_CreateProfileLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = savedGames;
    }
    return layer;
}

/* Effect: shows the initials of a saved game, or of the player for 0. */
void FE_ShowInitials(sFeckText *text, s8 profile) {
    text->string = (char *)nameInitials[profile];
}

/* Action: loads the profile of the selected saved game. */
void FE_LoadProfile(void) {
    int slot = g_feckValues[FE_VALUE_PROFILE];
    sSavedGame *game;

    nameInitials[0][0] = nameInitials[slot + 1][0];
    nameInitials[0][2] = nameInitials[slot + 1][2];
    nameInitials[0][4] = nameInitials[slot + 1][4];
    game = CardSlot_GetGame(0, slot, 0);
    g_mcMenuGame = *game;
    gCurrentProfile = *(sProfile *)game->data;
    Profile_Apply();
}

/* Returns the character that an initial stands for. */
static u8 FE_GetInitial(u8 initial) {
    if (initial) {
        if (initial < 27) {
            return initial + 'A' - 1;
        }
        return initial + '0' - 27;
    }
    return ' ';
}

/* Action: makes a new profile with the initials that have been entered, and saves it. */
void FE_CreateProfile(void) {
    g_mcMenuGame.id = 0;
    nameInitials[0][0] = FE_GetInitial(entries[0][0]);
    nameInitials[0][2] = FE_GetInitial(entries[0][1]);
    nameInitials[0][4] = FE_GetInitial(entries[0][2]);
    if (nameInitials[0][0] == ' ' && nameInitials[0][2] == ' ' && nameInitials[0][4] == ' ') {
        nameInitials[0][0] = 'A';
        nameInitials[0][2] = 'S';
        nameInitials[0][4] = 'C';
    }
    Profile_Create((char *)nameInitials[0]);
    Profile_Apply();
    Profile_KeepTournament();
    McMenu_Save(gCurrentProfile.name, &gCurrentProfile, sizeof(gCurrentProfile), 0);
}

/* Creates the layer of the title screen, which stays for half a minute, and looks at the memory card. */
void *FE_CreateTitleLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer;

    g_menuPadMask = 0xFF;
    g_feMode = FE_MODE_NONE;
    layer = Feck_CreateLayer(menu, ref, index);
    if (layer) {
        layer->object.life = TITLE_TIME;
    }
    McMenu_FindFile(FE_FinishLookingAtCard, layer);
    return layer;
}

/* Action: loads the saved games. */
void FE_LoadGames(sFeckLayer *layer) {
    McMenu_Load(FE_FinishLoadingGames, layer);
}

/* Goes on from the title screen. */
static void FE_FinishLookingAtCard(sFeckLayer *layer) {
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    menu->nextScreen = FE_SCREEN_TITLE;
    g_feHasLookedAtCard = 1;
    g_feckValues[FE_VALUE_PROFILE_MENU] = g_cardSys.fileExists;
}

/* Shows the saved games to choose from. */
static void FE_FinishLoadingGames(sFeckLayer *layer, int loaded) {
    int i, j;

    savedGames = 0;
    if (loaded) {
        CardSlot_LoadConfig(0, &g_mcMenuConfig);
        for (i = 0; i < CARDSLOT_GAMES; i++) {
            sSavedGame *game = CardSlot_GetGame(0, i, 0);

            if (game->id) {
                savedGames |= 1 << i;
                for (j = 0; j < PROFILE_NAME_SIZE - 1; j++) {
                    nameInitials[i + 1][j] = game->name[j];
                }
            } else {
                for (j = 0; j < PROFILE_NAME_SIZE - 1; j++) {
                    nameInitials[i + 1][j] = '.';
                }
            }
            nameInitials[i + 1][PROFILE_NAME_SIZE - 1] = 0;
        }
    }

    if (savedGames & ((1 << CARDSLOT_GAMES) - 1)) {
        sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

        menu->nextScreen = FE_SCREEN_PROFILES;
        g_feckValues[FE_VALUE_PROFILE] = g_mcMenuConfig.slot;
        while (!((savedGames >> g_feckValues[FE_VALUE_PROFILE]) & 1)) {
            g_feckValues[FE_VALUE_PROFILE]++;
            if (g_feckValues[FE_VALUE_PROFILE] >= CARDSLOT_GAMES) {
                g_feckValues[FE_VALUE_PROFILE] = 0;
            }
        }
    }
}

/* Action: saves the profile. */
void FE_SaveProfile(void) {
    Profile_KeepTournament();
    McMenu_Save(gCurrentProfile.name, &gCurrentProfile, sizeof(gCurrentProfile), 0);
}

/* Effect: shows a character of the initials or of the cheat code, and changes it if it is the selected
   one. */
void FE_UpdateEntry(sFeckText *text, s8 row, s8 column) {
    static u16 entrySpeed = ENTRY_FIRST_SPEED;
    static u16 entryTime = ENTRY_TIME + 1;
    s8 *entry = &entries[row][column];
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;

    if (column == layer->info->option) {
        if (g_menuInput.held & (MENU_ANY_UP | MENU_ANY_DOWN)) {
            if (entryTime > ENTRY_TIME) {
                entryTime = 0;
                Snd_PlaySound(0, SND_MENU_MOVE);
                if (g_menuInput.held & MENU_ANY_DOWN) {
                    (*entry)--;
                    if (*entry < 0) {
                        *entry = LAST_INITIAL;
                    }
                } else {
                    (*entry)++;
                    if (*entry > LAST_INITIAL) {
                        *entry = 0;
                    }
                }
            }
            entryTime += entrySpeed;
            entrySpeed = MIN(entrySpeed + 3, ENTRY_LAST_SPEED);
        } else {
            entrySpeed = ENTRY_FIRST_SPEED;
            entryTime = ENTRY_TIME + 1;
        }
    }
    text->stringOffset = *entry;
    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += text->stringOffset;
    }
    text->string = strings[index];
}

/* Creates the layer where a cheat code is entered. */
void *FE_CreateCheatLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->object.update = FE_UpdateCheatLayer;
    }
    return layer;
}

/* Feck_UpdateLayer() for the layer where a cheat code is entered: only the cross and the triangle do
   something, and left and right choose the character. */
void FE_UpdateCheatLayer(sObject *object) {
    sFeckLayer *layer = (sFeckLayer *)object;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    if (menu->object.flags & OBJECT_DYING) {
        if (layer->index == menu->def->activeLayer) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            g_feckValues[screen->value] = layer->info->option;
        }
        layer->object.life = 0;
        return;
    }

    if (layer->move == 0.0f) {
        if (layer->index == menu->def->activeLayer) {
            sFeckLayerInfo *info = layer->info;
            int option = info->option;

            if (g_menuInput.pressed & (MENU_CROSS | MENU_TRIANGLE)) {
                sFeckScreen *screen = &g_feckData->screens[menu->screen];
                int action = FECK_NONE;

                if (g_menuInput.pressed & MENU_CROSS) {
                    Cheat_Enter(entries[1]);
                    action = screen->onOption + info->option;
                } else if (g_menuInput.pressed & MENU_TRIANGLE) {
                    action = screen->onTriangle;
                    Snd_PlaySound(0, SND_MENU_BACK);
                }
                if (action != FECK_NONE) {
                    sFeckAction *chosen = &g_feckData->actions[action];

                    if (chosen->screen != FECK_NONE) {
                        menu->nextScreen = chosen->screen;
                    }
                    return;
                }
            }

            if (g_menuInput.pressed & MENU_ANY_LEFT) {
                do {
                    info->option--;
                    if (info->option < 0) {
                        info->option = info->lastOption;
                    }
                } while (!(layer->options & (1 << info->option)));
            }
            if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                do {
                    info->option++;
                    if (info->option > info->lastOption) {
                        info->option = 0;
                    }
                } while (!(layer->options & (1 << info->option)));
            }
            if (info->option != option) {
                Snd_PlaySound(0, SND_MENU_MOVE);
                layer->move = 1.0f;
            }
        }
    } else {
        layer->move -= layer->moveStep;
        if (layer->move < 0.0f) {
            layer->move = 0.0f;
        }
    }
}

/* Effect: while its option is selected, a sprite goes to and fro between two colours. */
void FE_PulseSprite(sFeckSprite *sprite, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)sprite->item.object.parent;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    if (layer->index == menu->def->activeLayer && option == layer->info->option) {
        s8 key = option + 1;
        u32 from = sprite->item.from->rgba;
        u32 to;
        u32 rgba;
        u8 last;                            // a channel of `to`, and the same one of `from`
        u8 first;

        if (key > sprite->item.lastKey) {
            key = 0;
        }
        to = sprite->item.keys[key].rgba;

        last = GET_R(to);
        first = GET_R(from);
        rgba = (u8)(first + (last - first) * g_fePulse);

        last = GET_G(to);
        first = GET_G(from);
        rgba |= (u8)(first + (last - first) * g_fePulse) << 8;

        last = GET_B(to);
        first = GET_B(from);
        rgba |= (u8)(first + (last - first) * g_fePulse) << 16;

        last = GET_A(to);
        first = GET_A(from);
        rgba |= (u8)(first + (last - first) * g_fePulse) << 24;

        sprite->quad.vertices[0].color = rgba;
        sprite->quad.vertices[1].color = rgba;
        sprite->quad.vertices[2].color = rgba;
        sprite->quad.vertices[3].color = rgba;
    }
}

/* Effect: while its option is selected, a text goes to and fro between two colours. Nothing calls it. */
void FE_PulseText(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    if (layer->index == menu->def->activeLayer && option == layer->info->option) {
        s8 key = option + 1;
        u32 from = text->item.from->rgba;
        u32 to;
        u32 rgba;
        u8 last;                            // a channel of `to`, and the same one of `from`
        u8 first;

        if (key > text->item.lastKey) {
            key = 0;
        }
        to = text->item.keys[key].rgba;

        last = GET_R(to);
        first = GET_R(from);
        rgba = (u8)(first + (last - first) * g_fePulse);

        last = GET_G(to);
        first = GET_G(from);
        rgba |= (u8)(first + (last - first) * g_fePulse) << 8;

        last = GET_B(to);
        first = GET_B(from);
        rgba |= (u8)(first + (last - first) * g_fePulse) << 16;

        last = GET_A(to);
        first = GET_A(from);
        rgba |= (u8)(first + (last - first) * g_fePulse) << 24;

        text->rgba = rgba;
    }
}

/* Effect: a sprite fades out and back in. The colour that it fades to keeps only the low four bits of the
   alpha. */
void FE_BlinkSprite(sFeckSprite *sprite, s8 unkArg1, s8 unkArg2) {
    u32 from = sprite->item.from->rgba;
    u32 to = from & 0x0FFFFFFF;
    u32 rgba;
    u8 last;                                // a channel of `to`, and the same one of `from`
    u8 first;

    last = GET_R(to);
    first = GET_R(from);
    rgba = (u8)(first + (last - first) * g_fePulse);

    last = GET_G(to);
    first = GET_G(from);
    rgba |= (u8)(first + (last - first) * g_fePulse) << 8;

    last = GET_B(to);
    first = GET_B(from);
    rgba |= (u8)(first + (last - first) * g_fePulse) << 16;

    last = GET_A(to);
    first = GET_A(from);
    rgba |= (u8)(first + (last - first) * g_fePulse) << 24;

    sprite->quad.vertices[0].color = rgba;
    sprite->quad.vertices[1].color = rgba;
    sprite->quad.vertices[2].color = rgba;
    sprite->quad.vertices[3].color = rgba;
}

/* Effect: a text fades out and back in; the colour it fades to keeps only the low four bits of the alpha.
   Nothing calls it. */
void FE_BlinkText(sFeckText *text, s8 unkArg1, s8 unkArg2) {
    u32 from = text->item.from->rgba;
    u32 to = from & 0x0FFFFFFF;
    u32 rgba;
    u8 last;                                // a channel of `to`, and the same one of `from`
    u8 first;

    last = GET_R(to);
    first = GET_R(from);
    rgba = (u8)(first + (last - first) * g_fePulse);

    last = GET_G(to);
    first = GET_G(from);
    rgba |= (u8)(first + (last - first) * g_fePulse) << 8;

    last = GET_B(to);
    first = GET_B(from);
    rgba |= (u8)(first + (last - first) * g_fePulse) << 16;

    last = GET_A(to);
    first = GET_A(from);
    rgba |= (u8)(first + (last - first) * g_fePulse) << 24;

    text->rgba = rgba;
}

/* Action: closes the menus and starts the match. The controller that does it is the one that plays. */
void FE_StartMatch(sFeckLayer *layer) {
    int i;

    g_fePad = -1;
    for (i = 0; i < INP_MAX_PADS; i++) {
        if (g_menuPads[i].pressed & MENU_CROSS) {
            g_fePad = i;
            break;
        }
    }
    g_feckOnClosed = VB_Game_FeckMain_Exit;
    Feck_CloseScreen();
}

/* Effect: the first option of the pause menu, which is not there when there is nothing to go back to. The
   start button does the same. */
void FE_ShowResume(sFeckText *text) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckLayerInfo *info = layer->info;
    char **strings = g_feckDictionary->strings;

    if (g_feCanResume) {
        text->string = strings[TEXT_RESUME_GAME - g_feckDictionary->firstString];
        if (!(layer->options & 1)) {
            info->option = 0;
        }
        layer->options |= 1;
        if (g_menuInput.pressed & MENU_START) {
            g_feckOnClosed = VB_Game_FeckPause_Resume;
            Feck_CloseScreen();
        }
    } else {
        text->string = strings[TEXT_BLANK - g_feckDictionary->firstString];
        if (layer->options & 1) {
            info->option = 3;
        }
        layer->options &= ~1;
    }
}

/* Effect: the first option after a training, which is not there when its skill is the last one. */
void FE_ShowNextSkill(sFeckText *text) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckLayerInfo *info = layer->info;
    char **strings = g_feckDictionary->strings;

    if (g_feHasNextSkill) {
        text->string = strings[TEXT_NEXT_SKILL - g_feckDictionary->firstString];
        if (!(layer->options & 1)) {
            info->option = 0;
        }
        layer->options |= 1;
    } else {
        text->string = strings[TEXT_BLANK - g_feckDictionary->firstString];
        if (layer->options & 1) {
            info->option = 3;
        }
        layer->options &= ~1;
    }
}

/* Effect: the camera option of the pause menu, which is not there in some games. The start button goes back
   to the match here too, as in FE_ShowResume(). */
void FE_ShowCamera(sFeckText *text) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    char **strings = g_feckDictionary->strings;

    if (g_feCanChangeCamera) {
        text->string = strings[TEXT_CAMERA - g_feckDictionary->firstString];
        layer->options |= 1 << 4;
        if (g_menuInput.pressed & MENU_START) {
            g_feckOnClosed = VB_Game_FeckPause_Resume;
            Feck_CloseScreen();
        }
    } else {
        text->string = strings[TEXT_BLANK - g_feckDictionary->firstString];
        layer->options &= ~(1 << 4);
    }
}

/* Action: plays the same match again. */
void FE_Replay(void) {
    g_feckOnClosed = Game_FadeToRestart;
    Feck_CloseScreen();
}

/* Action: goes on to the next skill of the training. */
void FE_StartNextSkill(void) {
    g_feckOnClosed = Game_FadeToNextSkill;
    Feck_CloseScreen();
}

/* Action: trains the same skill again. */
void FE_Retry(void) {
    g_feckOnClosed = Game_FadeToSameSkill;
    Feck_CloseScreen();
}

/* Action: goes back to the match. */
void FE_Resume(void) {
    g_feckOnClosed = VB_Game_FeckPause_Resume;
    Feck_CloseScreen();
}

/* Action: leaves the match. */
void FE_Quit(void) {
    g_feckOnClosed = Game_FadeToQuit;
    Feck_CloseScreen();
}

/* Action: closes the menu of a spot of the beach house, and the camera goes away from it. */
void FE_LeaveHouseSpot(void) {
    g_feckOnClosed = Game_LeaveHouseSpot;
    Feck_CloseScreen();
}

int g_feTrack = 0;

/* Effect: shows the name of a track of music. If it is the selected option, left and right choose another,
   and the cross plays it. */
void FE_UpdateTrack(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;

    if (option == layer->info->option) {
        if (g_menuInput.pressed & MENU_SIDEWAYS) {
            if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                g_feTrack++;
                if (g_feTrack >= NUM_TRACKS) {
                    g_feTrack = 0;
                }
            } else {
                g_feTrack--;
                if (g_feTrack < 0) {
                    g_feTrack = NUM_TRACKS - 1;
                }
            }
            Snd_PlaySound(0, SND_MENU_MOVE);
        }
        if (g_menuInput.pressed & MENU_CROSS) {
            g_sound.track = g_feTrack;
            Music_Start();
        }
    }

    text->stringOffset = g_feTrack;
    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += g_feTrack;
    }
    if (g_feTrack >= 0) {
        text->string = strings[index];
    } else {
        text->string = FE_GetString(TEXT_MUSIC_TRACK);
    }
}

/* Effect: shows whether the controllers vibrate, and changes it if it is the selected option. */
void FE_UpdateVibration(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;

    if (option == layer->info->option && (g_menuInput.pressed & MENU_SIDEWAYS)) {
        Profile_SetVibration(gCurrentProfile.vibration ^ 1);
        Snd_PlaySound(0, SND_MENU_MOVE);
    }
    text->stringOffset = gCurrentProfile.vibration;
    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += text->stringOffset;
    }
    text->string = strings[index];
}

/* Effect: shows the camera, and changes it if it is the selected option. */
void FE_UpdateCamera(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;

    if (option == layer->info->option) {
        if (g_feCanChangeCamera) {
            if (g_menuInput.pressed & MENU_SIDEWAYS) {
                if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                    g_setup.camera++;
                } else {
                    g_setup.camera += NUM_CAMERAS - 1;
                }
                g_setup.camera %= NUM_CAMERAS;
                Cameras_SelectAfterWipe(g_setup.camera);
                Snd_PlaySound(0, SND_MENU_MOVE);
            }
        } else {
            layer->info->option = 0;
        }
    }

    text->stringOffset = g_setup.camera;
    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += text->stringOffset;
    }
    if (g_feCanChangeCamera) {
        text->string = strings[index];
        layer->options |= 1 << option;
    } else {
        text->string = strings[TEXT_BLANK - g_feckDictionary->firstString];
        layer->options &= ~(1 << option);
    }
}

/* Effect: shows a volume as the length of a bar, and changes it if it is the selected option. */
void FE_UpdateVolume(sFeckSprite *sprite, s8 option, s8 channel) {
    sFeckLayer *layer;
    sOptionSetter *set;
    u8 volume;
    int isChanged = 1;

    switch (channel) {
    case 0:
        volume = Profile_GetMusicVolume();
        set = (sOptionSetter *)Profile_SetMusicVolume;
        break;

    case 1:
        volume = Profile_GetEffectsVolume();
        set = (sOptionSetter *)Profile_SetEffectsVolume;
        break;

    case 2:
        volume = Profile_GetSpeechVolume();
        set = (sOptionSetter *)Profile_SetSpeechVolume;
        break;

    default:
        return;
    }

    layer = (sFeckLayer *)sprite->item.object.parent;
    if (option == layer->info->option && (g_menuInput.pressed & MENU_SIDEWAYS)) {
        if (g_menuInput.pressed & MENU_ANY_RIGHT) {
            if (volume < 90) {
                volume += 10;
            } else {
                if (volume == 100) {
                    isChanged = 0;
                }
                volume = 100;
            }
        } else {
            if (volume > 10) {
                volume -= 10;
            } else {
                if (volume == 0) {
                    isChanged = 0;
                }
                volume = 0;
            }
        }
        set(volume);
        if (isChanged) {
            Snd_PlaySound(0, volumeSounds[channel]);
        }
    }

    if (volume) {
        sprite->item.object.flags |= OBJECT_VISIBLE;
        sprite->item.width = volume * 2;
    } else {
        sprite->item.object.flags &= ~OBJECT_VISIBLE;
    }
}

/* Action: opens the settings of the pause menu. */
void FE_OpenPauseSettings(void) {
    savedOptions.vibration = gCurrentProfile.vibration;
    savedOptions.speechVolume = gCurrentProfile.speechVolume;
    savedOptions.effectsVolume = gCurrentProfile.effectsVolume;
    savedOptions.musicVolume = gCurrentProfile.musicVolume;
    savedOptions.camera = g_setup.camera;
}

/* Action: leaves the settings of the pause menu as they were. */
void FE_CancelPauseSettings(void) {
    Profile_SetVibration(savedOptions.vibration);
    Profile_SetEffectsVolume(savedOptions.effectsVolume);
    Profile_SetMusicVolume(savedOptions.musicVolume);
    Profile_SetSpeechVolume(savedOptions.speechVolume);
    g_setup.camera = savedOptions.camera;
    if (g_feCanChangeCamera) {
        Cameras_SelectAfterWipe(g_setup.camera);
    }
}

/* Effect: moves a sprite across the screen, over and over. */
void FE_Cross(sFeckSprite *sprite, s8 toTheLeft) {
    if (!toTheLeft) {
        sprite->item.object.x += 0.5f;
        if (sprite->item.object.x > 640.0f) {
            sprite->item.object.x = -sprite->item.width;
        }
    } else {
        sprite->item.object.x -= 0.5f;
        if (sprite->item.object.x < -sprite->item.width) {
            sprite->item.object.x = 640.0f;
        }
    }
}

/* Effect: moves one of three pictures that follow each other across the screen. */
void FE_Scroll(sFeckSprite *sprite) {
    sprite->item.object.x -= 0.125f;
    if (sprite->item.object.x <= -480.0f) {
        sprite->item.object.x += 3 * 480.0f;
    }
}

/* Effect: turns one of the three suns behind the menus. */
void FE_TurnSun(sFeckSprite *sprite, s8 sun) {
    sprite->item.angle += g_feSunTurns[s_SunWobble][sun];
}

/* Creates a sprite with a padlock on it. FE_UpdateLock() hides the padlock when the option can be
   selected. */
void *FE_CreateLockable(sFeckLayer *layer, sFeckItemDef *def) {
    sFeckSprite *sprite = Feck_CreateSprite(layer, def);

    if (sprite) {
        sFeckSprite *lock = Object_CreateChild(&g_feckSpritePool, sprite, sprite);

        if (lock) {
            sPrimQuad *quad;

            lock->item.id = 0xFFFF;
            lock->item.object.flags = OBJECT_RELATIVE | OBJECT_SPRITE;
            lock->item.object.x = 6.0f;
            lock->item.object.y = 3.0f;
            lock->item.object.z = 0.0f;
            lock->item.width = 41.0f;
            lock->item.height = 41.0f;
            lock->item.offsetX = 0.0f;
            lock->item.offsetY = 0.0f;
            lock->item.offsetZ = 0.0f;
            lock->item.angle = 0;
            lock->item.object.life = OBJECT_FOREVER;
            lock->item.object.update = FE_UpdateLock;
            quad = &lock->quad;
            *quad = gPrimBufSpriteIdentity;
            quad->gsState = GS_STATE_BLEND_NO_DEPTH;
            quad->texture = g_feckTextures[TEX_PADLOCK];
            lock->shadow = 5;
            quad->vertices[0].pos.z = 0.01f;
            quad->vertices[1].pos.z = 0.01f;
            quad->vertices[2].pos.z = 0.01f;
            quad->vertices[3].pos.z = 0.01f;
            quad->vertices[0].color = Color_FromBytes(255, 255, 255, 255);
            quad->vertices[1].color = Color_FromBytes(255, 255, 255, 255);
            quad->vertices[2].color = Color_FromBytes(255, 255, 255, 255);
            quad->vertices[3].color = Color_FromBytes(255, 255, 255, 255);
        }
    }
    return sprite;
}

/* Effect: makes the padlocks swing. Only the one of the first option does it, for all. */
void FE_SwingLocks(sFeckSprite *sprite, s8 option) {
    if (option == 0) {
        g_feSwing += 1280;
    }
}

/* Hangs a padlock on its place, out of step with those of the other options. */
static inline void FE_HangLock(sFeckSprite *lock, int option, float x, float y) {
    lock->item.angle = Angle_Sin(g_feSwing + option * 8192) * 4096.0f;
    lock->item.offsetX = Angle_Sin(lock->item.angle) * x;
    lock->item.offsetY = Angle_Cos(lock->item.angle) * y;
}

/* Shows the padlock of FE_CreateLockable() while the option of its sprite cannot be selected. */
static void FE_UpdateLock(sObject *object) {
    sFeckSprite *lock = (sFeckSprite *)object;
    sFeckItem *item = (sFeckItem *)lock->item.object.parent;

    if (item->object.flags & OBJECT_DYING) {
        lock->item.object.life = 0;
        return;
    }
    lock->item.object.flags &= ~OBJECT_VISIBLE;
    if (item->effect) {
        sFeckLayer *layer = (sFeckLayer *)item->object.parent;
        int option = item->effect->args[0];

        if (!(layer->options & (1 << option))) {
            lock->item.object.flags |= OBJECT_VISIBLE;
            FE_HangLock(lock, option, -10.0f, 5.0f);
        }
    }
}

/* Creates the layer where a beach is chosen. */
void *FE_CreateLocationLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = g_setup.locations;
    }
    return layer;
}

/* Effect: shows a padlock on a beach that cannot be chosen. */
void FE_UpdateLocationLock(sFeckSprite *lock, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)lock->item.object.parent;

    lock->item.object.flags &= ~OBJECT_VISIBLE;
    if (!(layer->options & (1 << option))) {
        lock->item.object.flags |= OBJECT_VISIBLE;
        FE_HangLock(lock, option, -10.0f, 5.0f);
    }
    g_feSwing += 128;
}

/* Effect: shows a padlock on a video of the beach house that has not been unlocked. The videos are in the
   order of their files in igmenu.c. */
void FE_UpdateVideoLock(sFeckSprite *lock, s8 video) {
    int unlocked;
    int key = 0;

    lock->item.object.flags |= FECK_ITEM_OWN_KEYS;
    switch (video) {
    case 0:
        unlocked = Profile_IsUnlocked(UNLOCK_VIDEO_PINK);
        break;
    case 1:
        unlocked = Profile_IsUnlocked(UNLOCK_VIDEO_KYLIE_1);
        break;
    case 2:
        unlocked = Profile_IsUnlocked(UNLOCK_VIDEO_KYLIE_2);
        break;
    case 3:
        unlocked = Profile_IsUnlocked(UNLOCK_VIDEO_SPRUNG_MONKEY);
        break;
    case 4:
        unlocked = Profile_IsUnlocked(UNLOCK_VIDEO_SUM_41);
        break;
    case 5:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_SPEED_KINGS);
        break;
    case 6:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_VEXX);
        break;
    case 7:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_BURNOUT_2);
        break;
    case 8:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_ASB_2004);
        break;
    case 9:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_ATV);
        break;
    case 10:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_XGRA);
        break;
    default:
        unlocked = 0;
        break;
    }

    lock->item.object.flags &= ~OBJECT_VISIBLE;
    if (!unlocked) {
        lock->item.object.flags |= OBJECT_VISIBLE;
        FE_HangLock(lock, video, -10.0f, 5.0f);
        key = 1;
    }
    lock->item.to = &lock->item.keys[key];
    g_feSwing -= 128;
}

/* Creates the layer where the difficulty of the arcade is chosen. */
void *FE_CreateArcadeLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = g_setup.arcadeDifficulties;
    }
    return layer;
}

/* Creates the layer of the main menu that is behind a question. */
void *FE_CreateMainLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    return Feck_CreateLayer(menu, ref, index);
}

/* Creates the layer where a tour is begun or continued, if there is one. */
void *FE_CreateTourLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer;

    g_feckValues[FE_VALUE_TOUR_MENU] = 1;
    if (gCurrentProfile.hasTour) {
        g_feckValues[FE_VALUE_TOUR_MENU] = 0;
        g_feckValues[FE_VALUE_TOUR_DIFFICULTY] = gCurrentProfile.tourDifficulty - 1;
    } else {
        g_feckValues[FE_VALUE_TOURNAMENT] = 0;
    }
    layer = Feck_CreateLayer(menu, ref, index);
    if (layer) {
        layer->options = 2;
        if (gCurrentProfile.openInTour) {
            layer->options = 3;
        }
    }
    return layer;
}

/* Action: begins a tour. */
void FE_BeginTour(void) {
    g_setup.difficulty = g_feckValues[FE_VALUE_TOUR_DIFFICULTY] + 1;
    FE_SetUpPlayers();
    Tour_Begin();
}

/* Creates the layer where the difficulty of the tour is chosen. */
void *FE_CreateTourDifficultyLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = g_setup.tourDifficulties;
    }
    return layer;
}

/* Creates the layer where the level of the training is chosen. */
void *FE_CreateTrainingLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = g_setup.trainingLevels;
    }
    return layer;
}

/* Creates the layer that shows the skills of the training, or where one is chosen. */
void *FE_CreateSkillLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = g_setup.skills[g_feckValues[FE_VALUE_TRAINING_LEVEL]];
        if (g_feckValues[FE_VALUE_TRAINING_SKILL] >= 0) {
            while (!(layer->options & (1 << g_feckValues[FE_VALUE_TRAINING_SKILL]))) {
                g_feckValues[FE_VALUE_TRAINING_SKILL]--;
            }
        }
    }
    return layer;
}

/* Creates the layer where a mini game is chosen. */
void *FE_CreateMiniGameLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->options = g_setup.miniGames;
    }
    return layer;
}

/* Effect: shows a padlock on a mini game that cannot be chosen. */
void FE_UpdateMiniGameLock(sFeckSprite *lock, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)lock->item.object.parent;
    int key = 0;

    lock->item.object.flags |= FECK_ITEM_OWN_KEYS;
    if (!(layer->options & (1 << option))) {
        FE_HangLock(lock, option, -30.0f, 15.0f);
        key = 1;
    }
    lock->item.to = &lock->item.keys[key];
    g_feSwing += 640;
}

/* Creates the layer of the title screen that asks for the start button. */
void *FE_CreateStartLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer;

    g_menuPadMask = 0xFF;
    g_feMode = FE_MODE_NONE;
    layer = Feck_CreateLayer(menu, ref, index);
    if (layer) {
        layer->object.life = TITLE_TIME;
        FE_PlayOpeningSound();
    }
    return layer;
}

/* Input of the title screen: starts the demo when nobody has touched a button for a while. */
void FE_InputStart(sFeckLayer *layer) {
    if (!g_menuInput.held) {
        if (layer->object.life == 1) {
            if (g_cardSys.state == CARDSYS_IDLE) {
                layer->object.life = OBJECT_FOREVER;
                g_fePlayerSetup.numPlayers = 0;
                g_feCharacters = g_setup.characters;
                g_feMode = FE_MODE_DEMO;
                g_feckOnClosed = VB_Game_FeckMain_Exit;
                Feck_CloseScreen();
            } else {
                layer->object.life = TITLE_TIME;
            }
        }
    } else {
        layer->object.life = TITLE_TIME;
    }
}

/* Creates the layer of the main menu. */
void *FE_CreateMainMenuLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer;

    g_menuPadMask = 0xFF;
    g_feMode = FE_MODE_NONE;
    layer = Feck_CreateLayer(menu, ref, index);
    if (layer) {
        layer->object.life = TITLE_TIME;
        layer->options = 0x3F;
    }
    return layer;
}

/* Input of the main menu: up and down, and the demo. The four buttons on the shoulders together put the
   unlocks of the profile in force. */
void FE_InputMainMenu(sFeckLayer *layer) {
    Feck_InputUpDown(layer);
    Fnt_SetColor(0xFFFFFFFF);
    Fnt_SetLetterSpacing(1);
    Fnt_SetLineSpacing(1);
    if ((g_menuInput.held & MENU_SHOULDERS) == MENU_SHOULDERS) {
        func_0012BA48();
        Profile_GetUnlocks(&g_setup);
    }
    if (g_menuInput.held) {
        layer->object.life = TITLE_TIME;
    } else if (layer->object.life == 1) {
        layer->object.life = OBJECT_FOREVER;
        g_fePlayerSetup.numPlayers = 0;
        g_feCharacters = g_setup.characters;
        g_feMode = FE_MODE_MAIN_DEMO;
        g_feckOnClosed = VB_Game_FeckMain_Exit;
        Feck_CloseScreen();
    }
}

/* Effect: gives an item its second key if its option can be selected. */
void FE_ShowAvailable(sFeckItem *item, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)item->object.parent;
    int key = 1;

    item->object.flags |= FECK_ITEM_OWN_KEYS;
    if (!(layer->options & (1 << option))) {
        key = 0;
    }
    item->to = &item->keys[key];
}

/* Effect: shows one of the options of Nerd Smash, and changes it if it is the selected one. */
void FE_UpdateNerdSmashOption(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;
    s8 *value;
    int last;

    if (option == 0) {
        value = &g_setup.nerdSmashLength;
        last = 2;
    } else {
        value = &g_setup.nerdSmashDifficulty;
        last = 2;
    }

    if (layer->info->option == option) {
        if (g_menuInput.pressed & MENU_SIDEWAYS) {
            Snd_PlaySound(0, SND_MENU_MOVE);
            if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                (*value)++;
                if (*value > last) {
                    *value = 0;
                }
            } else {
                (*value)--;
                if (*value < 0) {
                    *value = last;
                }
            }
        }
    }

    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += *value;
    }
    text->string = strings[index];
}

/* Effect: shows one of the options of Ice Court, and changes it if it is the selected one. */
void FE_UpdateIceCourtOption(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;
    s8 *value;
    int last;

    if (option == 0) {
        value = &g_setup.iceCourtStrength;
        last = 2;
    } else {
        value = &g_setup.iceCourtDifficulty;
        last = 3;
    }

    if (layer->info->option == option) {
        if (g_menuInput.pressed & MENU_SIDEWAYS) {
            Snd_PlaySound(0, SND_MENU_MOVE);
            if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                (*value)++;
                if (*value > last) {
                    *value = 0;
                }
            } else {
                (*value)--;
                if (*value < 0) {
                    *value = last;
                }
            }
        }
    }

    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += *value;
    }
    text->string = strings[index];
}

/* Effect: shows one of the options of Beach Bowls, and changes it if it is the selected one. */
void FE_UpdateBeachBowlsOption(sFeckText *text, s8 option) {
    sFeckLayer *layer = (sFeckLayer *)text->item.object.parent;
    sFeckTextStyle *style;
    char **strings;
    int index;
    s8 *value;
    int last;

    if (option == 0) {
        value = &g_setup.beachBowlsBalls;
        if (g_setup.beachBowlsUnkE7 == 2) {
            last = 5;
        } else if (g_setup.beachBowlsUnkE7 == 3) {
            last = 3;
        } else {
            last = 2;
        }
        if (*value > last) {
            *value = last;
        }
    } else if (option == 1) {
        value = &g_setup.beachBowlsJack;
        last = 1;
    } else if (option == 2) {
        value = &g_setup.beachBowlsDifficulty;
        last = 3;
    } else {
        value = &g_setup.beachBowlsRounds;
        last = 2;
    }

    if (layer->info->option == option) {
        if (g_menuInput.pressed & MENU_SIDEWAYS) {
            Snd_PlaySound(0, SND_MENU_MOVE);
            if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                (*value)++;
                if (*value > last) {
                    *value = 0;
                }
            } else {
                (*value)--;
                if (*value < 0) {
                    *value = last;
                }
            }
        }
    }

    style = &g_feckData->textStyles[text->item.from->look];
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += *value;
    }
    text->string = strings[index];
}

/* Action: starts the selected tournament, unless another has to be given up first. */
void FE_StartTournament(void) {
    if (!isAsking) {
        Tour_StartTournament(g_feckValues[FE_VALUE_TOURNAMENT]);
    }
}

/* Creates the map where a tournament is chosen. It opens on the one in play, or on the first one not won. */
void *FE_CreateTournamentLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer;

    isAsking = 0;
    layer = Feck_CreateLayer(menu, ref, index);
    if (layer) {
        sFeckLayerInfo *info = layer->info;
        int i, j;

        layer->options = g_setup.openTournaments;
        if (gCurrentProfile.hasTour) {
            info->option = gCurrentProfile.tournament;
            g_feckValues[FE_VALUE_TOURNAMENT] = gCurrentProfile.tournament;
        } else {
            g_feckValues[FE_VALUE_TOURNAMENT] = 0;
            info->option = 0;
            for (i = 0; g_setup.openTournaments & (1 << i); i++) {
                if (!(g_setup.wonTournaments & (1 << i))) {
                    info->option = i;
                    g_feckValues[FE_VALUE_TOURNAMENT] = i;
                    break;
                }
            }
        }
        for (j = 0; j < 2; j++) {
            gCurrentProfile.players[j].isComputer = g_fePlayerPads[g_feMode][j] == -1;
            gCurrentProfile.players[j].padNum = g_fePlayerPads[g_feMode][j];
        }
    }
    return layer;
}

/* Input of the map of tournaments. They are in columns from left to right, and those of one column follow
   each other. */
void FE_InputTournaments(sFeckLayer *layer) {
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;
    sFeckLayerInfo *info;
    sFeckScreen *screen;
    sFeckAction *action;
    int option;
    int chosen;
    int numSets;

    if (layer->index != menu->def->activeLayer) {
        return;
    }

    info = layer->info;
    option = info->option;
    chosen = -1;
    numSets = g_setup.tournaments[option].sets[gCurrentProfile.tourDifficulty];
    // Each tournament has one of these three texts, and the number is its first character
    *FE_GetString(TEXT_SETS_OF_3) = '0' + numSets;
    *FE_GetString(TEXT_SETS_OF_5) = '0' + numSets;
    *FE_GetString(TEXT_SETS_OF_1) = '0' + numSets;

    if (g_menuInput.pressed & MENU_ANY_LEFT) {
        chosen = option;
        switch (option) {
        case 0:
        case 1:
        case 2:
            chosen = 0;
            break;
        case 3:
        case 4:
            chosen = 1;
            break;
        case 5:
        case 6:
        case 7:
            chosen = 3;
            break;
        case 8:
            chosen = 5;
            break;
        case 9:
        case 10:
        case 11:
        case 12:
            chosen = 8;
            break;
        case 13:
        case 14:
        case 15:
            chosen = 9;
            break;
        case 16:
        case 17:
            chosen = 13;
            break;
        case 18:
            chosen = 16;
            break;
        case 19:
            chosen = 18;
            break;
        }
    }
    if (g_menuInput.pressed & MENU_ANY_RIGHT) {
        chosen = option;
        switch (option) {
        case 0:
            if (layer->options & (1 << 1)) {
                chosen = 1;
            }
            break;
        case 1:
        case 2:
            if (layer->options & (1 << 3)) {
                chosen = 3;
            }
            break;
        case 3:
        case 4:
            if (layer->options & (1 << 5)) {
                chosen = 5;
            }
            break;
        case 5:
        case 6:
        case 7:
            if (layer->options & (1 << 8)) {
                chosen = 8;
            }
            break;
        case 8:
            if (layer->options & (1 << 9)) {
                chosen = 9;
            }
            break;
        case 9:
        case 10:
        case 11:
        case 12:
            if (layer->options & (1 << 13)) {
                chosen = 13;
            }
            break;
        case 13:
        case 14:
        case 15:
            if (layer->options & (1 << 16)) {
                chosen = 16;
            }
            break;
        case 16:
        case 17:
            if (layer->options & (1 << 18)) {
                chosen = 18;
            }
            break;
        case 18:
            if (layer->options & (1 << 19)) {
                chosen = 19;
            }
            break;
        case 19:
            chosen = 19;
            break;
        }
    }
    if (g_menuInput.pressed & (MENU_ANY_UP | MENU_ANY_DOWN)) {
        int first;
        int last;

        switch (option) {
        default:
        case 0:
            first = 0;
            last = 0;
            break;
        case 1:
        case 2:
            first = 1;
            last = 2;
            break;
        case 3:
        case 4:
            first = 3;
            last = 4;
            break;
        case 5:
        case 6:
        case 7:
            first = 5;
            last = 7;
            break;
        case 8:
            first = 8;
            last = 8;
            break;
        case 9:
        case 10:
        case 11:
        case 12:
            first = 9;
            last = 12;
            break;
        case 13:
        case 14:
        case 15:
            first = 13;
            last = 15;
            break;
        case 16:
        case 17:
            first = 16;
            last = 17;
            break;
        case 18:
            first = 18;
            last = 18;
            break;
        case 19:
            first = 19;
            last = 19;
            break;
        }
        if (g_menuInput.pressed & MENU_ANY_UP) {
            chosen = option - 1;
            if (chosen < first) {
                chosen = last;
            }
        }
        if (g_menuInput.pressed & MENU_ANY_DOWN) {
            chosen = option + 1;
            if (chosen > last) {
                chosen = first;
            }
        }
    }

    if (chosen != -1) {
        if (option != chosen) {
            info->option = chosen;
            Snd_PlaySound(0, SND_MENU_MOVE);
            return;
        }
        Snd_PlaySound(0, SND_MENU_REFUSE);
    }

    screen = &g_feckData->screens[menu->screen];
    if (g_menuInput.pressed & MENU_CROSS) {
        action = &g_feckData->actions[screen->onOption + info->option];
        if (gCurrentProfile.hasTour && g_setup.tournament != info->option) {
            if (isAsking) {
                action->screen = tournamentScreens[info->option].screen;
                isAsking = 0;
            } else {
                isAsking = 1;
                action->screen = FECK_NONE;
            }
        } else {
            action->screen = tournamentScreens[info->option].screen;
        }
    }
    if (g_menuInput.pressed & MENU_TRIANGLE) {
        action = &g_feckData->actions[screen->onTriangle];
        if (isAsking) {
            isAsking = 0;
            action->screen = FECK_NONE;
        } else {
            action->screen = FE_SCREEN_TOUR_MENU;
        }
    }
}

/* Input of the question whether to give up the tournament in play: slides it in and out. */
void FE_InputQuestion(sFeckLayer *layer) {
    sFeckLayerInfo *info = layer->info;

    if (isAsking) {
        if (layer->object.y > 0.0f) {
            layer->object.y -= MIN(layer->object.y, 32.0f);
        }
        info->option = 1;
    } else {
        if (layer->object.y < 512.0f) {
            layer->object.y += 32.0f;
        }
        info->option = 0;
    }
}

/* Effect: gives a tournament on the map a colour for selected and one for won. */
void FE_ColorTournament(sFeckSprite *sprite, s8 tournament) {
    sFeckLayer *layer = (sFeckLayer *)sprite->item.object.parent;
    u32 rgba;

    if (tournament != layer->info->option) {
        rgba = (g_setup.wonTournaments & (1 << tournament)) ? 0x7F400040 : 0x7F404040;
    } else {
        rgba = (g_setup.wonTournaments & (1 << tournament)) ? 0x7F7F0040 : 0x7F7F0000;
    }
    sprite->quad.vertices[0].color = rgba;
    sprite->quad.vertices[1].color = rgba;
    sprite->quad.vertices[2].color = rgba;
    sprite->quad.vertices[3].color = rgba;
}

/* Creates the table of a league of six. */
void *FE_CreateSmallTableLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        int i;

        for (i = 0; i < 6; i++) {
            g_feOrder[i] = tournament->u.league.ranking[i];
        }
    }
    return layer;
}

/* Creates the table of a league of eight. */
void *FE_CreateTableLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        sTournament *tournament;
        int i;

        layer->object.update = FE_UpdateFixturesLayer;
        tournament = &g_setup.tournaments[g_setup.tournament];
        for (i = 0; i < TOURNAMENT_PAIRS; i++) {
            g_feOrder[i] = tournament->u.league.ranking[i];
        }
    }
    return layer;
}

/* Feck_UpdateLayer() for the list of matches: the cross goes to the next round until the last one, and
   then starts the match. */
static void FE_UpdateFixturesLayer(sObject *object) {
    sFeckLayer *layer = (sFeckLayer *)object;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    if (menu->object.flags & OBJECT_DYING) {
        if (layer->index == menu->def->activeLayer) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            g_feckValues[screen->value] = layer->info->option;
        }
        layer->object.life = 0;
        return;
    }

    if (layer->index == menu->def->activeLayer &&
        (g_menuInput.pressed & (MENU_CROSS | MENU_SQUARE | MENU_TRIANGLE | MENU_START))) {
        sFeckScreen *screen = &g_feckData->screens[menu->screen];
        int action = FECK_NONE;

        if (g_menuInput.pressed & MENU_CROSS) {
            sTournament *tournament;

            Snd_PlaySound(0, SND_MENU_SELECT);
            tournament = &g_setup.tournaments[g_setup.tournament];
            if (tournament->u.league.round != tournament->u.league.numRounds) {
                action = screen->onCross;
            } else {
                FE_StartMatch(layer);
                return;
            }
        } else if (g_menuInput.pressed & MENU_TRIANGLE) {
            action = screen->onTriangle;
            if (action != FECK_NONE) {
                Snd_PlaySound(0, SND_MENU_BACK);
            }
        } else if (g_menuInput.pressed & MENU_START) {
            action = screen->onStart;
            Snd_PlaySound(0, SND_MENU_SELECT);
        } else if (g_menuInput.pressed & MENU_SQUARE) {
            action = screen->onSquare;
        }

        if (action != FECK_NONE) {
            sFeckAction *chosen = &g_feckData->actions[action];

            if (chosen->function != FECK_NONE) {
                g_feckFunctions[chosen->function](layer, 0, 0);
            }
            if (chosen->screen != FECK_NONE) {
                menu->nextScreen = chosen->screen;
            }
            return;
        }
    }

    if (layer->def->input != FECK_NONE) {
        sFeckScreen *screen;

        ((sFeckInput *)g_feckFunctions[layer->def->input])(layer);
        screen = &g_feckData->screens[menu->screen];
        g_feckValues[screen->value] = layer->info->option;
    }
}

/* Returns a character of a tournament. Those of the players come after all the others. */
static inline s8 FE_GetEntrant(sTournament *tournament, int pair, int player) {
    s8 character = tournament->pairs[pair].players[player].character;

    if (character == -1) {
        character = player + NUM_CHARACTERS;
    }
    return character;
}

/* Effect: shows the name of a player of the table. */
void FE_ShowPairName(sFeckText *text, s8 row, s8 player) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        int pair;

        index = style->string - g_feckDictionary->firstString;
        if (tournament->type == TOURNAMENT_ONE_OFF) {
            pair = row;
        } else {
            pair = g_feOrder[row];
        }
        index += FE_GetEntrant(tournament, pair, player);
    }
    text->string = strings[index];
}

/* Effect: shows a number of the table: matches played, won, lost, or the difference without its sign. */
void FE_ShowStanding(sFeckText *text, s8 row, s8 column) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];

        index = style->string - g_feckDictionary->firstString;
        if (tournament->type == TOURNAMENT_LEAGUE || tournament->type == TOURNAMENT_GROUPS ||
            tournament->type == TOURNAMENT_GROUPS_SEMIS) {
            int pair = g_feOrder[row];
            sStanding *standing = &tournament->u.league.standings[pair];

            if (pair < 0) {
                return;
            }
            switch (column) {
            case 0:
                index += standing->played;
                break;
            case 1:
                index += standing->wins;
                break;
            case 2:
                index += standing->played - standing->wins;
                break;
            case 3:
                sprintf(g_feDifferences[pair], "%03d", abs(standing->difference));
                text->string = g_feDifferences[pair];
                return;
            }
        } else {
            return;
        }
    }
    text->string = strings[index];
}

/* Effect: shows the sign of a difference of the table. */
void FE_ShowSign(sFeckText *text, s8 row) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        sStanding *standing = &tournament->u.league.standings[g_feOrder[row]];

        index = style->string - g_feckDictionary->firstString;
        if (standing->difference >= 0) {
            index++;
        }
    }
    text->string = strings[index];
}

/* Creates the list of the matches of the round. */
void *FE_CreateFixturesLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        int i;
        int count = 0;

        for (i = 0; i < TOURNAMENT_PAIRS; i++) {
            int opponent = tournament->u.league.opponents[i][tournament->u.league.round];

            if (i < opponent) {
                g_feOrder[count++] = i;
                g_feOrder[count++] = opponent;
            }
        }
    }
    return layer;
}

/* Effect: shows the number of the round, or how many there are. */
void FE_ShowRound(sFeckText *text, s8 total) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];

    if (!total) {
        sprintf(g_feRoundText, "%d", tournament->u.league.round + 1);
        text->string = g_feRoundText;
    } else {
        sprintf(g_feNumRoundsText, "%d", tournament->u.league.numRounds);
        text->string = g_feNumRoundsText;
    }
}

/* Creates the list of the matches of the round, on another screen than that of FE_CreateFixturesLayer(). */
void *FE_CreateSmallFixturesLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        int i;
        int count = 0;

        for (i = 0; i < TOURNAMENT_PAIRS; i++) {
            int opponent = tournament->u.league.opponents[i][tournament->u.league.round];

            if (i < opponent) {
                g_feOrder[count++] = i;
                g_feOrder[count++] = opponent;
            }
        }
    }
    return layer;
}

/* Effect: shows the number of a pair of the table. */
void FE_ShowPairNumber(sFeckText *text, s8 row) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += g_feOrder[row] + 1;
    }
    text->string = strings[index];
}

/* Effect: shows the name of a player of the list of matches. */
void FE_ShowFixtureName(sFeckText *text, s8 row, s8 player) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += FE_GetEntrant(&g_setup.tournaments[g_setup.tournament], g_feOrder[row], player);
    }
    text->string = strings[index];
}

/* Effect: gives its second key to a pair that did not lose in the round of the row. */
void FE_ShowKnockoutPair(sFeckItem *item, s8 row) {
    if (g_feOrder[row] >= 0) {
        item->to = &item->keys[1];
    } else {
        item->to = item->keys;
    }
}

/* Effect: shows the name of a player on the board of the knockout, whose rows are the 8 pairs of the first
   round, the 4 of the second and the 2 of the last. The rows of the rounds to come are hidden. */
void FE_ShowKnockoutName(sFeckText *text, s8 row, s8 player) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        int pair;

        index = style->string - g_feckDictionary->firstString;
        text->item.object.flags |= OBJECT_VISIBLE;
        if (tournament->u.knockout.round < 2) {
            if (tournament->u.knockout.round == 1) {
                if (row >= TOURNAMENT_PAIRS + TOURNAMENT_PAIRS / 2) {
                    text->item.object.flags &= ~OBJECT_VISIBLE;
                }
            } else {
                if (row >= TOURNAMENT_PAIRS) {
                    text->item.object.flags &= ~OBJECT_VISIBLE;
                }
            }
        }
        pair = g_feOrder[row];
        if (pair < 0) {                     // it lost: see g_feOrder
            pair = -pair - 1;
        }
        index += FE_GetEntrant(tournament, pair, player);
    }
    text->string = strings[index];
}

/* Creates the board of a knockout: the pairs of each round, and those that lost in it as -(pair + 1). */
void *FE_CreateKnockoutLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
        sKnockout *knockout = &tournament->u.knockout;
        int round;
        int count;
        int i;

        for (i = 0; i < 14; i++) {          // 8 pairs, then 4, then 2
            g_feOrder[i] = 0;
        }
        count = 0;
        for (round = 1; round <= knockout->round + 1; round++) {
            for (i = 0; i < TOURNAMENT_PAIRS; i++) {
                if (knockout->lostIn[i] == 0 || knockout->lostIn[i] > round) {
                    g_feOrder[count++] = i;
                } else if (knockout->lostIn[i] == round) {
                    g_feOrder[count++] = -(i + 1);
                }
            }
        }
    }
    return layer;
}

/* Effect: shows the name of a player of the final, once the league is over. */
void FE_ShowFinalist(sFeckText *text, s8 side, s8 player) {
    sFeckTextStyle *style = &g_feckData->textStyles[text->item.from->look];
    char **strings = g_feckDictionary->strings;
    int index = 0;

    if (style->string >= g_feckDictionary->firstString) {
        sTournament *tournament = &g_setup.tournaments[g_setup.tournament];

        index = style->string - g_feckDictionary->firstString;
        text->item.object.flags &= ~OBJECT_VISIBLE;
        if (tournament->u.league.round == tournament->u.league.numRounds) {
            text->item.object.flags |= OBJECT_VISIBLE;
        }
        index += tournament->pairs[tournament->u.league.finalists[side]].players[player].character;
    }
    text->string = strings[index];
}

/* Effect: gives an item its second key once the league is over. */
void FE_ShowFinal(sFeckItem *item) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];

    if (tournament->u.league.round != tournament->u.league.numRounds) {
        item->to = item->keys;
    } else {
        item->to = &item->keys[1];
    }
}

/* Effect: shows how many sets a match of the tournament has. */
void FE_ShowSets(sFeckText *text) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];

    sprintf(g_feNumRoundsText, "%d", tournament->sets[gCurrentProfile.tourDifficulty]);
    text->string = g_feNumRoundsText;
}

/* Creates the layer where the players choose their controllers: everybody starts without one. */
void *FE_CreateControllerLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        int team;
        int count;
        int numPlayers;
        int i;

        layer->object.update = FE_UpdateControllerLayer;
        g_fePlayerSetup.numTeams = layer->def->numTeams;
        g_fePlayerSetup.teamSize = layer->def->teamSize;
        g_fePlayerSetup.numPlayers = g_fePlayerSetup.numTeams * g_fePlayerSetup.teamSize;
        memset(g_fePlayerSetup.players, -1, sizeof(g_fePlayerSetup.players));
        count = 0;
        for (team = 0; team < g_fePlayerSetup.numTeams; team++) {
            for (i = 0; i < g_fePlayerSetup.teamSize; i++) {
                g_fePlayerSetup.players[count].state = SLOT_EMPTY;
                g_fePlayerSetup.players[count].team = team;
                g_fePlayerSetup.players[count].member = i;
                g_fePlayerSetup.players[count].isActive = 0;
                count++;
            }
        }
        for (i = 0; i < INP_MAX_PADS; i++) {
            g_fePlayerOfPad[i] = 0;
        }
        numPlayers = g_fePlayerSetup.numPlayers;
        for (i = 0; i < numPlayers; i++) {
            if (g_fePlayerPads[g_feMode][i] != -1) {
                g_fePlayerOfPad[g_fePlayerPads[g_feMode][i]] = i + FIRST_PLAYER;
            }
        }
    }
    return layer;
}

/* Feck_UpdateLayer() for the layer where the players choose their controllers. Left and right move each
   controller between the teams and the middle, where nobody has it. When the first player of a team of two
   leaves it, the second takes his place: that is written out six times, four for players 0 and 1 and two for
   players 2 and 3. */
static void FE_UpdateControllerLayer(sObject *object) {
    sFeckLayer *layer = (sFeckLayer *)object;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;
    int i, j;

    if (menu->object.flags & OBJECT_DYING) {
        if (layer->index == menu->def->activeLayer) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            g_feckValues[screen->value] = layer->info->option;
        }
        layer->object.life = 0;
        return;
    }

    if (layer->move == 0.0f) {
        if (g_menuInput.pressed & MENU_SQUARE) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            if (screen->onSquare != FECK_NONE) {
                sFeckAction *chosen = &g_feckData->actions[screen->onSquare];

                if (chosen->function != FECK_NONE) {
                    g_feckFunctions[chosen->function](layer, 0, 0);
                }
                if (chosen->screen != FECK_NONE) {
                    menu->nextScreen = chosen->screen;
                }
                return;
            }
        }

        for (i = 0; i < INP_MAX_PADS; i++) {
            int player = g_fePlayerOfPad[i];

            if (!((g_menuPadsConnected >> i) & 1)) {
                switch (g_feMode) {
                case FE_MODE_ARCADE:
                case FE_MODE_TOUR:
                    if (player >= FIRST_PLAYER) {
                        if (player == FIRST_PLAYER) {
                            chosenPads[g_feMode][0] = chosenPads[g_feMode][1];
                            if (chosenPads[g_feMode][0] != -1) {
                                g_fePlayerOfPad[chosenPads[g_feMode][0]]--;
                            }
                        }
                        chosenPads[g_feMode][1] = -1;
                    }
                    break;

                case FE_MODE_EXHIBITION:
                case FE_MODE_ICE_COURT:
                    if (player >= FIRST_PLAYER) {
                        if (player < FIRST_PLAYER + 2) {
                            if (player == FIRST_PLAYER) {
                                chosenPads[g_feMode][0] = chosenPads[g_feMode][1];
                                if (chosenPads[g_feMode][0] != -1) {
                                    g_fePlayerOfPad[chosenPads[g_feMode][0]]--;
                                }
                            }
                            chosenPads[g_feMode][1] = -1;
                        } else {
                            if (player == FIRST_PLAYER + 2) {
                                chosenPads[g_feMode][2] = chosenPads[g_feMode][3];
                                if (chosenPads[g_feMode][2] != -1) {
                                    g_fePlayerOfPad[chosenPads[g_feMode][2]]--;
                                }
                            }
                            chosenPads[g_feMode][3] = -1;
                        }
                    }
                    break;

                case FE_MODE_BEACH_BOWLS:
                    if (player >= FIRST_PLAYER) {
                        for (j = player - FIRST_PLAYER; j < SETUP_MAX_PLAYERS - 1; j++) {
                            chosenPads[g_feMode][j] = chosenPads[g_feMode][j + 1];
                            if (chosenPads[g_feMode][j] != -1) {
                                g_fePlayerOfPad[chosenPads[g_feMode][j]]--;
                            }
                        }
                        chosenPads[g_feMode][SETUP_MAX_PLAYERS - 1] = -1;
                    }
                    break;

                case FE_MODE_NERD_SMASH:
                    if (player >= FIRST_PLAYER) {
                        chosenPads[g_feMode][player - FIRST_PLAYER] = -1;
                    }
                    break;
                }
                player = 0;
            } else if (player == 0) {
                player = 1;
            } else {
                if (g_menuPads[i].pressed & MENU_TRIANGLE) {
                    sFeckScreen *screen;
                    sFeckAction *chosen;

                    memcpy(chosenPads, g_fePlayerPads, sizeof(chosenPads));
                    Snd_PlaySound(0, SND_MENU_BACK);
                    screen = &g_feckData->screens[menu->screen];
                    chosen = &g_feckData->actions[screen->onTriangle];
                    menu->nextScreen = chosen->screen;
                    return;
                }
                if (player >= FIRST_PLAYER && (g_menuPads[i].pressed & MENU_CROSS)) {
                    sFeckScreen *screen;
                    sFeckAction *chosen;

                    memcpy(g_fePlayerPads, chosenPads, sizeof(g_fePlayerPads));
                    Snd_PlaySound(0, SND_MENU_SELECT);
                    screen = &g_feckData->screens[menu->screen];
                    chosen = &g_feckData->actions[screen->onCross];
                    menu->nextScreen = chosen->screen;
                    return;
                }

                switch (g_feMode) {
                case FE_MODE_ARCADE:
                case FE_MODE_TOUR:
                    if (player >= FIRST_PLAYER) {
                        if (g_menuPads[i].pressed & MENU_ANY_RIGHT) {
                            if (player == FIRST_PLAYER) {
                                chosenPads[g_feMode][0] = chosenPads[g_feMode][1];
                                if (chosenPads[g_feMode][0] != -1) {
                                    g_fePlayerOfPad[chosenPads[g_feMode][0]]--;
                                }
                            }
                            chosenPads[g_feMode][1] = -1;
                            player = 1;
                            Snd_PlaySound(0, SND_MENU_MOVE);
                        }
                    } else if (g_menuPads[i].pressed & MENU_ANY_LEFT) {
                        for (j = 0; j < 2; j++) {
                            if (chosenPads[g_feMode][j] == -1) {
                                chosenPads[g_feMode][j] = i;
                                player = j + FIRST_PLAYER;
                                Snd_PlaySound(0, SND_MENU_MOVE);
                                break;
                            }
                        }
                    }
                    break;

                case FE_MODE_EXHIBITION:
                case FE_MODE_ICE_COURT:
                    if (player >= FIRST_PLAYER) {
                        if (player < FIRST_PLAYER + 2) {
                            if (g_menuPads[i].pressed & MENU_ANY_RIGHT) {
                                if (player == FIRST_PLAYER) {
                                    chosenPads[g_feMode][0] = chosenPads[g_feMode][1];
                                    if (chosenPads[g_feMode][0] != -1) {
                                        g_fePlayerOfPad[chosenPads[g_feMode][0]]--;
                                    }
                                }
                                chosenPads[g_feMode][1] = -1;
                                player = 1;
                                Snd_PlaySound(0, SND_MENU_MOVE);
                            }
                        } else {
                            if (g_menuPads[i].pressed & MENU_ANY_LEFT) {
                                if (player == FIRST_PLAYER + 2) {
                                    chosenPads[g_feMode][2] = chosenPads[g_feMode][3];
                                    if (chosenPads[g_feMode][2] != -1) {
                                        g_fePlayerOfPad[chosenPads[g_feMode][2]]--;
                                    }
                                }
                                chosenPads[g_feMode][3] = -1;
                                player = 1;
                                Snd_PlaySound(0, SND_MENU_MOVE);
                            }
                        }
                    } else if (g_menuPads[i].pressed & MENU_ANY_LEFT) {
                        for (j = 0; j < 2; j++) {
                            if (chosenPads[g_feMode][j] == -1) {
                                chosenPads[g_feMode][j] = i;
                                player = j + FIRST_PLAYER;
                                Snd_PlaySound(0, SND_MENU_MOVE);
                                break;
                            }
                        }
                    } else if (g_menuPads[i].pressed & MENU_ANY_RIGHT) {
                        for (j = 2; j < 4; j++) {
                            if (chosenPads[g_feMode][j] == -1) {
                                chosenPads[g_feMode][j] = i;
                                player = j + FIRST_PLAYER;
                                Snd_PlaySound(0, SND_MENU_MOVE);
                                break;
                            }
                        }
                    }
                    break;

                case FE_MODE_BEACH_BOWLS:
                    if (player >= FIRST_PLAYER) {
                        if (g_menuPads[i].pressed & MENU_ANY_RIGHT) {
                            for (j = player - FIRST_PLAYER; j < SETUP_MAX_PLAYERS - 1; j++) {
                                chosenPads[g_feMode][j] = chosenPads[g_feMode][j + 1];
                                if (chosenPads[g_feMode][j] != -1) {
                                    g_fePlayerOfPad[chosenPads[g_feMode][j]]--;
                                }
                            }
                            chosenPads[g_feMode][SETUP_MAX_PLAYERS - 1] = -1;
                            player = 1;
                            Snd_PlaySound(0, SND_MENU_MOVE);
                        }
                    } else if (g_menuPads[i].pressed & MENU_ANY_LEFT) {
                        for (j = 0; j < 4; j++) {
                            if (chosenPads[g_feMode][j] == -1) {
                                chosenPads[g_feMode][j] = i;
                                player = j + FIRST_PLAYER;
                                Snd_PlaySound(0, SND_MENU_MOVE);
                                break;
                            }
                        }
                    }
                    break;

                case FE_MODE_NERD_SMASH:
                    if (player >= FIRST_PLAYER) {
                        if ((g_menuPads[i].pressed & MENU_ANY_RIGHT) && player == FIRST_PLAYER) {
                            chosenPads[g_feMode][0] = -1;
                            player = 1;
                            Snd_PlaySound(0, SND_MENU_MOVE);
                        } else if ((g_menuPads[i].pressed & MENU_ANY_LEFT) && player == FIRST_PLAYER + 1) {
                            chosenPads[g_feMode][1] = -1;
                            player = 1;
                            Snd_PlaySound(0, SND_MENU_MOVE);
                        }
                    } else {
                        if ((g_menuPads[i].pressed & MENU_ANY_LEFT) && chosenPads[g_feMode][0] == -1) {
                            chosenPads[g_feMode][0] = i;
                            player = FIRST_PLAYER;
                            Snd_PlaySound(0, SND_MENU_MOVE);
                        } else if ((g_menuPads[i].pressed & MENU_ANY_RIGHT) &&
                                   chosenPads[g_feMode][1] == -1) {
                            chosenPads[g_feMode][1] = i;
                            player = FIRST_PLAYER + 1;
                            Snd_PlaySound(0, SND_MENU_MOVE);
                        }
                    }
                    break;
                }
            }
            g_fePlayerOfPad[i] = player;
        }
    } else {
        layer->move -= layer->moveStep;
        if (layer->move < 0.0f) {
            layer->move = 0.0f;
        }
    }
    g_feSwing += 1024;
}

/* Effect: shows a controller next to the player who has it. The two sockets are "1" and "2", or "1A" and
   "2A" with a multitap. */
void FE_UpdatePadIcon(sFeckSprite *sprite, s8 pad, s8 socket) {
    int player;

    sprite->item.object.flags |= FECK_ITEM_OWN_KEYS;
    player = g_fePlayerOfPad[pad];
    if (player) {
        sprite->item.angle = Angle_Sin(g_feSwing + pad * 8192) * 4096.0f;
        if (socket & 3) {
            if (socket == 1) {
                sprite->quad.texture = g_feckTextures[TEX_PORT_1];
                if (Pad_GetMultitap(0)) {
                    sprite->quad.texture = g_feckTextures[TEX_PORT_1A];
                }
            } else {
                sprite->quad.texture = g_feckTextures[TEX_PORT_2];
                if (Pad_GetMultitap(1)) {
                    sprite->quad.texture = g_feckTextures[TEX_PORT_2A];
                }
            }
        }
    }
    sprite->item.to = &sprite->item.keys[player];
}

/* Effect: gives an item its second key when a person plays, and not the computer. */
void FE_ShowPerson(sFeckItem *item, s8 player) {
    int key;

    item->object.flags |= FECK_ITEM_OWN_KEYS;
    key = chosenPads[g_feMode][player] != -1;
    item->to = &item->keys[key];
}

/* Creates the layer where the characters are chosen. Coming from the choice of controllers, everybody
   begins with the character of the last time; coming back from a later screen, the last player goes on. The
   original asks twice for FE_SCREEN_ARCADE_PADS. */
void *FE_CreateCharacterLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Feck_CreateLayer(menu, ref, index);

    if (layer) {
        layer->object.update = FE_UpdateCharacterLayer;
        if (menu->lastScreen != FE_SCREEN_EXHIBITION_PADS && menu->lastScreen != FE_SCREEN_ICE_COURT_PADS &&
            menu->lastScreen != FE_SCREEN_UNUSED_TOUR_PADS && menu->lastScreen != FE_SCREEN_TOUR_PADS &&
            menu->lastScreen != FE_SCREEN_ARCADE_PADS && menu->lastScreen != FE_SCREEN_BEACH_BOWLS_PADS &&
            menu->lastScreen != FE_SCREEN_NERD_SMASH_PADS && menu->lastScreen != FE_SCREEN_ARCADE_PADS &&
            menu->lastScreen != FE_SCREEN_CONTINUE_PADS) {
            g_fePlayerSetup.players[g_fePlayerSetup.numPlayers - 1].state = SLOT_OUTFIT;
        } else {
            int i;

            g_feCharacters = g_setup.characters;
            g_fePlayerSetup.numPeople = 0;
            for (i = 0; i < g_fePlayerSetup.numPlayers; i++) {
                if (g_fePlayerPads[g_feMode][i] != -1) {
                    int character;

                    g_fePlayerSetup.numPeople++;
                    g_fePlayerSetup.players[i].padNum = g_fePlayerPads[g_feMode][i];
                    g_fePlayerSetup.players[i].state = SLOT_CHARACTER;
                    g_fePlayerSetup.players[i].turn = 0;
                    g_fePlayerSetup.players[i].isActive = 1;
                    // the one that he had, if it is free, or else the first that is
                    character = g_fePlayerChoices[g_feMode][i].character;
                    if (character == -1 || !(g_feCharacters & (1 << character))) {
                        for (character = 0; character < NUM_CHARACTERS; character++) {
                            if (g_feCharacters & (1 << character)) {
                                break;
                            }
                        }
                    }
                    g_feCharacters &= ~(1 << character);
                    g_fePlayerChoices[g_feMode][i].character = character;
                    g_fePlayerChoices[g_feMode][i].outfit = 0;
                    g_fePlayerSetup.players[i].angle = 0;
                }
            }

            if (g_fePlayerSetup.numPeople < g_fePlayerSetup.numPlayers) {
                int padNum = -1;
                int turn = 0;
                int done;

                // The others are chosen with the controller of the person before them
                do {
                    done = 1;
                    for (i = 0; i < g_fePlayerSetup.numPlayers; i++) {
                        if (g_fePlayerSetup.players[i].padNum != -1) {
                            if (g_fePlayerSetup.players[i].member == 0) {
                                if (g_fePlayerSetup.numTeams != 4 || padNum == -1) {
                                    padNum = g_fePlayerSetup.players[i].padNum;
                                    turn = 1;
                                }
                            }
                        } else if (padNum != -1) {
                            g_fePlayerSetup.players[i].turn = turn;
                            g_fePlayerSetup.players[i].padNum = padNum;
                            turn++;
                        } else {
                            done = 0;
                        }
                    }
                } while (!done);
            }
        }
    }
    return layer;
}

/* Chooses the next thing to wear, of one part of the outfit. Each has a bit in `flags`. */
static void FE_NextOutfit(u16 *flags, int character, u8 part) {
    u32 bit = *flags & outfitParts[character][part];

    if (bit) {
        bit <<= 1;
    } else {
        bit = 1;
    }
    do {
        if (outfitParts[character][part] & g_setup.accessories[character] & bit) {
            break;
        }
        bit <<= 1;
    } while (bit);
    *flags = (*flags & ~outfitParts[character][part]) | bit;
}

/* Chooses the previous thing to wear, of one part of the outfit. Each has a bit in `flags`. */
static void FE_PreviousOutfit(u16 *flags, u8 character, u8 part) {
    u32 bit = *flags & outfitParts[character][part];

    if (!bit) {
        bit = 0x80000000;
    } else {
        bit >>= 1;
    }
    do {
        if (outfitParts[character][part] & g_setup.accessories[character] & bit) {
            break;
        }
        bit >>= 1;
    } while (bit);
    *flags = (*flags & ~outfitParts[character][part]) | bit;
}

// Has a character something to choose for a part of the outfit?
#define HAS_CHOICE(character, part)                                         \
    (outfitParts[character][part] && (g_setup.accessories[character] & outfitParts[character][part]))

/* Feck_UpdateLayer() for the layer where the characters are chosen. Each controller has the slot of its
   player, and then those of the computer players that follow it. */
static void FE_UpdateCharacterLayer(sObject *object) {
    sFeckLayer *layer = (sFeckLayer *)object;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;
    int i, j;

    if (menu->object.flags & OBJECT_DYING) {
        if (layer->index == menu->def->activeLayer) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            g_feckValues[screen->value] = layer->info->option;
        }
        layer->object.life = 0;
        return;
    }

    if (layer->move == 0.0f) {
        for (i = 0; i < g_fePlayerSetup.numPlayers; i++) {
            sPlayerSlot *slot = &g_fePlayerSetup.players[i];
            sPlayerChoice *choice = &g_fePlayerChoices[g_feMode][i];
            int padNum = slot->padNum;

            if (!slot->isActive) {
                continue;
            }

            if (slot->state == SLOT_CHARACTER) {
                if (g_menuPads[padNum].pressed & MENU_TRIANGLE) {
                    if (slot->turn) {
                        // Back to the one before
                        int turn = slot->turn - 1;
                        int other;

                        for (other = 0; other < g_fePlayerSetup.numPlayers; other++) {
                            if (g_fePlayerSetup.players[other].padNum == padNum &&
                                g_fePlayerSetup.players[other].turn == turn) {
                                g_feCharacters |= 1 << choice->character;
                                slot->isActive = 0;
                                slot->state = SLOT_EMPTY;
                                VB_FE_SetChar(i, -1, 0, 0, 0, 0);
                                g_fePlayerSetup.players[other].isActive = 1;
                                g_fePlayerSetup.players[other].state = SLOT_OUTFIT;
                                break;
                            }
                        }
                    } else {
                        int canLeave = TRUE;

                        for (j = 0; j < g_fePlayerSetup.numPlayers; j++) {
                            if (g_fePlayerSetup.players[j].state >= SLOT_READY) {
                                canLeave = FALSE;
                                break;
                            }
                        }
                        if (canLeave == TRUE) {
                            sFeckScreen *screen;
                            sFeckAction *action;

                            Snd_PlaySound(0, SND_MENU_BACK);
                            screen = &g_feckData->screens[menu->screen];
                            action = &g_feckData->actions[screen->onTriangle];
                            menu->nextScreen = action->screen;
                            for (j = 0; j < SETUP_MAX_PLAYERS; j++) {
                                VB_FE_SetChar(j, -1, 0, 0, 0, 0);
                            }
                            return;
                        }
                    }
                }

                if (g_menuPads[padNum].pressed & MENU_CROSS) {
                    Snd_PlaySound(0, SND_MENU_SELECT);
                    // He has two sounds
                    if (choice->character == CHARACTER_DUMMY_MAN && Random_GetUnsignedRange(0, 1)) {
                        FE_PlaySoundNow(FE_SOUND_BANK, 2);
                    } else {
                        FE_PlaySoundNow(FE_SOUND_BANK, g_feCharacterSounds[choice->character]);
                    }
                    slot->state = SLOT_OUTFIT;
                    return;
                }

                if (g_menuPads[padNum].pressed &
                    (MENU_SIDEWAYS | MENU_ANY_UP | MENU_ANY_DOWN | MENU_CIRCLE)) {
                    int character = choice->character;

                    g_feCharacters |= 1 << character;
                    if (g_menuPads[padNum].pressed & MENU_ANY_RIGHT) {
                        do {
                            character++;
                            if (character >= NUM_CHARACTERS) {
                                character = 0;
                            }
                        } while (!(g_feCharacters & (1 << character)));
                    }
                    if (g_menuPads[padNum].pressed & MENU_ANY_LEFT) {
                        do {
                            character--;
                            if (character < 0) {
                                character = NUM_CHARACTERS - 1;
                            }
                        } while (!(g_feCharacters & (1 << character)));
                    }
                    if (g_menuPads[padNum].pressed & MENU_ANY_DOWN) {
                        if (character < PORTRAITS_IN_ROW - 1) {
                            if (g_feCharacters & (1 << (character + PORTRAITS_IN_ROW))) {
                                character += PORTRAITS_IN_ROW;
                            }
                        }
                    }
                    if (g_menuPads[padNum].pressed & MENU_ANY_UP) {
                        if (character >= PORTRAITS_IN_ROW) {
                            if (g_feCharacters & (1 << (character - PORTRAITS_IN_ROW))) {
                                character -= PORTRAITS_IN_ROW;
                            }
                        }
                    }
                    if (g_menuPads[padNum].pressed & MENU_CIRCLE) {
                        do {
                            character = Random_GetUnsignedRange(0, NUM_CHARACTERS - 1);
                        } while (!(g_feCharacters & (1 << character)));
                    }
                    if (choice->character != character) {
                        Snd_PlaySound(0, SND_MENU_MOVE);
                        choice->character = character;
                        choice->outfit = 0;
                        choice->flags = 0;
                    }
                    g_feCharacters &= ~(1 << character);
                }
            } else if (slot->state == SLOT_READY) {
                int allReady;

                if (g_menuPads[padNum].pressed & MENU_TRIANGLE) {
                    slot->state = SLOT_OUTFIT;
                }
                allReady = TRUE;
                for (j = 0; j < g_fePlayerSetup.numPlayers; j++) {
                    if (g_fePlayerSetup.players[j].state != SLOT_READY) {
                        allReady = FALSE;
                        break;
                    }
                }
                if (allReady == TRUE) {
                    sFeckScreen *screen;
                    sFeckAction *action;

                    Snd_PlaySound(0, SND_MENU_SELECT);
                    screen = &g_feckData->screens[menu->screen];
                    action = &g_feckData->actions[screen->onCross];
                    if (action->function != FECK_NONE) {
                        g_feckFunctions[action->function](layer, 0, 0);
                    }
                    menu->nextScreen = action->screen;
                    for (j = 0; j < SETUP_MAX_PLAYERS; j++) {
                        VB_FE_SetChar(j, -1, 0, 0, 0, 0);
                    }
                    return;
                }
            } else if (slot->state != SLOT_EMPTY) {
                if (g_menuPads[padNum].pressed & MENU_TRIANGLE) {
                    Snd_PlaySound(0, SND_MENU_BACK);
                    slot->state = SLOT_CHARACTER;
                } else if (g_menuPads[padNum].pressed & MENU_CROSS) {
                    int turn;
                    int other;

                    slot->state = SLOT_READY;
                    turn = slot->turn + 1;
                    for (other = 0; other < g_fePlayerSetup.numPlayers; other++) {
                        if (g_fePlayerSetup.players[other].padNum == padNum &&
                            g_fePlayerSetup.players[other].turn == turn) {
                            slot->isActive = 0;
                            g_fePlayerSetup.players[other].isActive = 1;
                            break;
                        }
                    }
                } else if (g_menuPads[padNum].pressed & (MENU_ANY_UP | MENU_ANY_DOWN)) {
                    int oldPart = slot->state - SLOT_PART;
                    int part;

                    if (g_menuPads[padNum].pressed & MENU_ANY_UP) {
                        do {
                            slot->state++;
                            if (slot->state > SLOT_LAST_PART) {
                                slot->state = SLOT_OUTFIT;
                            }
                            part = slot->state - SLOT_PART;
                        } while (part >= 0 && !HAS_CHOICE(choice->character, part));
                    } else {
                        do {
                            slot->state--;
                            if (slot->state < SLOT_OUTFIT) {
                                slot->state = SLOT_LAST_PART;
                            }
                            part = slot->state - SLOT_PART;
                        } while (part >= 0 && !HAS_CHOICE(choice->character, part));
                    }
                    if (oldPart != part) {
                        Snd_PlaySound(0, SND_MENU_MOVE);
                    } else {
                        Snd_PlaySound(0, SND_MENU_REFUSE);
                    }
                } else {
                    FE_TurnModel(i);
                    switch (slot->state) {
                    case SLOT_OUTFIT:
                        if (g_menuPads[padNum].pressed & MENU_SIDEWAYS) {
                            Snd_PlaySound(0, SND_MENU_MOVE);
                            if (g_menuPads[padNum].pressed & MENU_ANY_RIGHT) {
                                do {
                                    choice->outfit++;
                                    if (choice->outfit >= 32) {
                                        choice->outfit = 0;
                                    }
                                } while (!((g_setup.outfits[choice->character] >> choice->outfit) & 1));
                            } else {
                                do {
                                    choice->outfit--;
                                    if (choice->outfit < 0) {
                                        choice->outfit = 31;
                                    }
                                } while (!((g_setup.outfits[choice->character] >> choice->outfit) & 1));
                            }
                        }
                        break;

                    case SLOT_PART:
                    case SLOT_PART + 1:
                    case SLOT_PART + 2:
                    case SLOT_LAST_PART:
                        if (g_menuPads[padNum].pressed & MENU_SIDEWAYS) {
                            Snd_PlaySound(0, SND_MENU_MOVE);
                            if (g_menuPads[padNum].pressed & MENU_ANY_RIGHT) {
                                FE_NextOutfit(&choice->flags, choice->character, slot->state - SLOT_PART);
                            } else {
                                FE_PreviousOutfit(&choice->flags, choice->character, slot->state - SLOT_PART);
                            }
                        }
                        break;
                    }
                }
            } else {
                int character = g_fePlayerChoices[g_feMode][i].character;

                // as in FE_CreateCharacterLayer(): his own, or the first that is free
                if (character == -1 || !(g_feCharacters & (1 << character))) {
                    for (character = 0; character < NUM_CHARACTERS; character++) {
                        if (g_feCharacters & (1 << character)) {
                            break;
                        }
                    }
                }
                g_feCharacters &= ~(1 << character);
                g_fePlayerChoices[g_feMode][i].character = character;
                g_fePlayerChoices[g_feMode][i].outfit = 0;
                g_fePlayerSetup.players[i].angle = 0;
                slot->state = SLOT_CHARACTER;
            }
        }
    } else {
        layer->move -= layer->moveStep;
        if (layer->move < 0.0f) {
            layer->move = 0.0f;
        }
    }
}

/* Turns the model of a player with the right stick. Left alone, it turns back to the front. */
static void FE_TurnModel(int player) {
    sPlayerSlot *slot = &g_fePlayerSetup.players[player];
    s16 stick = g_menuPads[slot->padNum].sticks[2];

    if (stick > STICK_DEAD_ZONE) {
        slot->angle -= Angle_FromDegrees(TURN_SPEED);
        modelIdleFrames[player] = 0;
    } else if (stick < -STICK_DEAD_ZONE) {
        slot->angle += Angle_FromDegrees(TURN_SPEED);
        modelIdleFrames[player] = 0;
    } else if (++modelIdleFrames[player] > MAX_IDLE_FRAMES) {
        u32 degrees = slot->angle * (360.0f / 65536.0f);

        if (degrees) {
            u32 step;

            if (degrees > 180) {
                step = (360 - degrees) / 18.0f + 1.5f;
                if (step > 4) {
                    step = 4;
                }
                slot->angle += Angle_FromDegrees(step);
            } else {
                step = degrees / 18.0f + 1.5f;
                if (step > 4) {
                    step = 4;
                }
                slot->angle -= Angle_FromDegrees(step);
            }
        }
    }
}

/* Which of the groups of positions the models have in the mode. */
static inline int FE_GetModelFormation(void) {
    int formation = 2;

    if (g_feMode != FE_MODE_BEACH_BOWLS) {
        formation = 1;
        if (g_feMode != FE_MODE_EXHIBITION && g_feMode != FE_MODE_ICE_COURT) {
            formation = 0;
        }
    }
    return formation;
}

/* Creates the model of a player's character. */
void *FE_CreateModel(sFeckLayer *layer, sFeckItemDef *def) {
    sFeckModel *model = Object_CreateChild(&g_feckModelPool, layer, layer);

    if (model) {
        sFeckItem *item = &model->item;
        sFeckKey *key;

        item->effect = NULL;
        if (def->effect.function != FECK_NONE) {
            item->effect = &def->effect;
        }
        item->keys = &g_feckData->keys[def->firstKey];
        item->id = def->id;
        item->object.flags = (def->flags << 8) | OBJECT_MODEL | OBJECT_VISIBLE;
        item->lastKey = def->lastKey;
        item->from = item->keys;
        item->to = item->keys;
        if (!(item->object.flags & FECK_ITEM_OWN_KEYS)) {
            u8 option = layer->info->option;

            if (item->lastKey < option) {
                option = item->lastKey;
            }
            item->to = &item->keys[option];
        }
        item->move = 0.0f;

        key = item->from;
        item->object.x = key->x;
        item->object.y = key->y;
        item->object.z = layer->index + FECK_FIRST_Z;
        item->angle = 0;
        item->offsetX = 0.0f;
        item->offsetY = 0.0f;
        item->offsetZ = 0.0f;
        model->player = def->player;
        item->object.update = FE_UpdateModel;
        item->object.life = OBJECT_FOREVER;
        Mat33_SetIdentity(&model->rotation);
        if (g_menuInput.held & MENU_CROSS) {
            model->character = -1;
        }
        model->outfit = -1;
    }
    return model;
}

/* Update of a model: shows the character and the outfit that its player chooses. */
static void FE_UpdateModel(sObject *object) {
    sFeckModel *model = (sFeckModel *)object;

    if (model->item.object.parent->flags & OBJECT_DYING) {
        model->item.object.life = 0;
    } else {
        sPlayerChoice *choice = &g_fePlayerChoices[g_feMode][model->player];
        sPlayerSlot *slot = &g_fePlayerSetup.players[model->player];

        if (choice->character != -1 && slot->state != SLOT_EMPTY) {
            int random = Random_GetUnsignedRange(0, 2);
            int character;

            if (model->item.object.flags & OBJECT_SHAPE) {
                model->item.object.flags &= ~OBJECT_SHAPE;
                model->item.object.flags |= OBJECT_MODEL;
                model->item.angle = 0;
                model->position.y -= 1.0f;
                model->position.z -= 1.0f;
                Mat33_SetIdentity(&model->rotation);
            }
            if (model->character != choice->character) {
                model->character = choice->character;
                model->outfit = 0;
                model->flags = 0;
                choice->outfit = 0;
                choice->flags = 0;
                VB_FE_SetChar(model->player, model->character, model->outfit, random, model->flags,
                              g_game.systemTime);
            } else if (model->outfit != choice->outfit || model->flags != choice->flags) {
                model->outfit = choice->outfit;
                model->flags = choice->flags;
                VB_FE_SetChar(model->player, model->character, model->outfit, random, model->flags,
                              g_game.systemTime);
            }
            character = gaFEChar[model->player].character;
            if (character != -1) {
                sVec3 *position = modelPositions[FE_GetModelFormation()][model->player];

                position += gVBResMgr.characters[character]->sex;
                model->position = *position;
            }
            if (model->item.angle != g_fePlayerSetup.players[model->player].angle) {
                model->item.angle = g_fePlayerSetup.players[model->player].angle;
                Mat33_SetRotationY(&model->rotation, model->item.angle);
            }
        } else {
            sVec3 *position;

            if (model->item.object.flags & OBJECT_MODEL) {
                model->item.object.flags &= ~OBJECT_MODEL;
                model->item.object.flags |= OBJECT_SHAPE;
                model->outfit = -1;
                model->position.y += 1.0f;
                model->position.z += 1.0f;
            }
            position = modelPositions[FE_GetModelFormation()][model->player];
            position += 2;
            model->position = *position;
            model->item.angle -= 256;
            Mat33_SetRotationY(&model->rotation, model->item.angle);
        }
    }
}

/* Effect: gives an item its second key if its character may be chosen. */
void FE_ShowLockedCharacter(sFeckItem *item, s8 character) {
    int key = 1;

    item->object.flags |= FECK_ITEM_OWN_KEYS;
    if (!(g_setup.characters & (1 << character))) {
        key = 0;
    }
    item->to = &item->keys[key];
}

/* Effect: moves the frame of a player to the portrait of the character. */
void FE_ShowPortrait(sFeckItem *item, s8 player) {
    int key = 0;

    item->object.flags |= FECK_ITEM_OWN_KEYS;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        key = g_fePlayerChoices[g_feMode][player].character + 1;
    }
    item->to = &item->keys[key];
}

/* Effect: shows the name of a player's character. */
void FE_ShowCharacterName(sFeckText *text, s8 player) {
    text->item.object.flags &= ~OBJECT_VISIBLE;
    text->item.object.flags |= FECK_ITEM_OWN_KEYS;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        sFeckTextStyle *style;
        char **strings;
        int index;

        text->item.object.flags |= OBJECT_VISIBLE;
        style = &g_feckData->textStyles[text->item.from->look];
        strings = g_feckDictionary->strings;
        index = 0;
        if (style->string >= g_feckDictionary->firstString) {
            index = style->string - g_feckDictionary->firstString;
            index += g_fePlayerChoices[g_feMode][player].character;
        }
        text->string = strings[index];
    }
}

static inline sCharacterInfo *FE_GetCharacterInfo(int player) {
    return gVBResMgr.characters[g_fePlayerChoices[g_feMode][player].character];
}

/* Effect: shows the date of birth of a player's character. */
void FE_ShowBirthDate(sFeckText *text, s8 player) {
    text->item.object.flags &= ~OBJECT_VISIBLE;
    text->item.object.flags |= FECK_ITEM_OWN_KEYS;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        text->string = FE_GetCharacterInfo(player)->birthDate;
        text->item.object.flags |= OBJECT_VISIBLE;
    }
}

/* Effect: shows the country of a player's character. */
void FE_ShowCountry(sFeckText *text, s8 player) {
    text->item.object.flags &= ~OBJECT_VISIBLE;
    text->item.object.flags |= FECK_ITEM_OWN_KEYS;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        text->string = FE_GetCharacterInfo(player)->country;
        text->item.object.flags |= OBJECT_VISIBLE;
    }
}

/* Effect: shows the speed of a player's character as the length of a bar. */
void FE_ShowSpeed(sFeckSprite *sprite, s8 player) {
    sprite->item.object.flags |= FECK_ITEM_OWN_KEYS;
    sprite->item.width = 10 * STAT_WIDTH;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        sprite->item.width = FE_GetCharacterInfo(player)->speed * STAT_WIDTH;
    }
}

/* Effect: shows the control of a player's character as the length of a bar. */
void FE_ShowControl(sFeckSprite *sprite, s8 player) {
    sprite->item.object.flags |= FECK_ITEM_OWN_KEYS;
    sprite->item.width = 10 * STAT_WIDTH;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        sprite->item.width = FE_GetCharacterInfo(player)->control * STAT_WIDTH;
    }
}

/* Effect: shows the power of a player's character as the length of a bar. */
void FE_ShowPower(sFeckSprite *sprite, s8 player) {
    sprite->item.object.flags |= FECK_ITEM_OWN_KEYS;
    sprite->item.width = 10 * STAT_WIDTH;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        sprite->item.width = FE_GetCharacterInfo(player)->power * STAT_WIDTH;
    }
}

/* Effect: gives a star to an ability of a player's character that is nearly full. */
void FE_ShowStar(sFeckItem *item, s8 player, s8 ability) {
    int key = 0;

    item->object.flags |= FECK_ITEM_OWN_KEYS;
    if (g_fePlayerSetup.players[player].state != SLOT_EMPTY) {
        sCharacterInfo *info = FE_GetCharacterInfo(player);

        key = info->power;
        if (ability > 0) {
            key = info->control;
            if (ability >= 2) {
                key = info->speed;
            }
        }
        key = key >= STAR_LEVEL;
    }
    item->to = &item->keys[key];
}

/* Effect: shows how far a player has come with the choice of the character. */
void FE_ShowPlayerState(sFeckSprite *sprite, s8 player) {
    int key;

    sprite->item.object.flags |= FECK_ITEM_OWN_KEYS;
    key = g_fePlayerSetup.players[player].state - SLOT_READY;
    if (key < 0) {
        key = 0;
    }
    sprite->item.to = &sprite->item.keys[key];
    FE_BlinkSprite(sprite, 0, 0);
}

/* Returns a string of the dictionary, or NULL for one before its first. */
char *FE_GetString(int id) {
    char **strings = g_feckDictionary->strings;

    if (id >= g_feckDictionary->firstString) {
        id -= g_feckDictionary->firstString;
        return strings[id];
    }
    return NULL;
}
