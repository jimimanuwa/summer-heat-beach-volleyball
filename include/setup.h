// setup.h -- the game that is about to be played, or being played: what the front end leaves for the match
//
// Names are invented unless noted. Unknown ranges are named by their offset.

#ifndef SETUP_H
#define SETUP_H

#include "common.h"

#define SETUP_MAX_PLAYERS       4
#define SETUP_NUM_TOURNAMENTS   20
#define NUM_CHARACTERS          21

// The characters, named after the files of their pictures and the texts of "unlockunicode_us.txt", which has
// the names of the last two the other way round
#define CHARACTER_ABBY          0
#define CHARACTER_JULIANA       1
#define CHARACTER_ROXY          2
#define CHARACTER_TIA           3
#define CHARACTER_BRADLEY       4
#define CHARACTER_MEGAN         5
#define CHARACTER_HAYLEY        6
#define CHARACTER_NICOLE        7
#define CHARACTER_JESSICA       8
#define CHARACTER_LANCE         9
#define CHARACTER_MAX           10
#define CHARACTER_PIERRE        11
#define CHARACTER_PEDRO         12
#define CHARACTER_HANS          13
#define CHARACTER_MANNEQUIN     14
#define CHARACTER_TINA_GOLDING  15
#define CHARACTER_DUMMY_MAN     16
#define CHARACTER_HEPHAESTUS    17
#define CHARACTER_ARTEMIS       18
#define CHARACTER_ENIGMA        19
#define CHARACTER_INCOGNITO     20
#define NUM_OUTFITS             9
#define NUM_LOCATIONS           8
#define NUM_UMPIRES             4

// sSetup.levelArchive. The names are the prototype's, but for three: it has the beach bowls in the place of
// the credits, another level in that of the nerds, and no house
#define LEVEL_PIER              0
#define LEVEL_SILVERSANDS       1
#define LEVEL_RESORT            2
#define LEVEL_MARINA            3
#define LEVEL_THEME_PARK        4
#define LEVEL_CAMPUS            5
#define LEVEL_VENICE_BEACH      6
#define LEVEL_HOTEL_PLAZA       7
#define LEVEL_CREDITS           8           // and Beach Bowls
#define LEVEL_ICE_COURT         9
#define LEVEL_NERD_SMASH        10
#define LEVEL_POOL_PARTY        11          // and the tutorials
#define LEVEL_BEACH_HOUSE       12

// sSetup.type
typedef enum {
    SETUP_EXHIBITION = 1,
    SETUP_TOUR = 2,
    SETUP_ARCADE = 3,
    SETUP_TRAINING = 4,
    SETUP_MINI_GAME = 5,
    SETUP_BEACH_HOUSE = 6,
    SETUP_HIGHLIGHTS = 7,
    SETUP_CREDITS = 8,
    SETUP_DEMO = 9                  // nobody has touched the controllers: the game plays itself
} eSetupType;

// sSetup.location when a mini game is played
enum {
    MINI_GAME_BEACH_BOWLS,
    MINI_GAME_ICE_COURT,
    MINI_GAME_NERD_SMASH
};

typedef struct {
    s8  character;
    s8  outfit;
    s8  padNum;                        // of a person
    s8  ball;                          // in Beach Bowls
    u16 accessories;                   // goes to sPlayer.accessories (invented name)
    int isComputer;
} sSetupPlayer;

// sTournament.type: how it is played
enum {
    TOURNAMENT_NONE = 0,
    TOURNAMENT_KNOCKOUT = 1,
    TOURNAMENT_LEAGUE = 2,
    TOURNAMENT_GROUPS = 3,          // two groups of four, and a final of the winners
    TOURNAMENT_GROUPS_SEMIS = 4,    // two groups, semifinals of the first two of each, and a final
    TOURNAMENT_ONE_OFF = 5
};

// sSetup.tourResult: what Tour_FindNextMatch() found
enum {
    TOUR_WON = 1,                   // all of it
    TOUR_GROUP_WON,                 // and others are open now
    TOUR_TOURNAMENT_WON,
    TOUR_TOURNAMENT_LOST,           // or given up
    TOUR_NEXT_MATCH                 // it goes on
};

#define NUM_DIFFICULTIES    5       // 0 is not used in the arcade, nor in the tour

#define TOURNAMENT_PAIRS    8
#define TOURNAMENT_ROUNDS   16

typedef struct {
    sSetupPlayer players[2];        // the character is -1 in the player's pair
} sTournamentPair;

// What each kind of tournament keeps.
// The ids are of what it unlocks, for each difficulty: see sProfile.unlocked
typedef struct {
    u32 round;
    u32 lostIn[TOURNAMENT_PAIRS];   // round after which each pair went out, or 0
    u32 unlocks[NUM_DIFFICULTIES][3];       // for each round that is won
} sKnockout;

typedef struct {
    int wins;
    int played;
    int difference;
} sStanding;

// TOURNAMENT_LEAGUE, and the two that end with a final
typedef struct {
    sStanding standings[TOURNAMENT_PAIRS];
    s8  ranking[TOURNAMENT_PAIRS];  // pairs, the first one first
    s16 opponents[TOURNAMENT_PAIRS][TOURNAMENT_ROUNDS];     // in each round. -1: none, or it is played
    s8  semifinalists[4];           // pairs. The first meets the second, and the third the fourth
    s8  finalists[2];
    s8  numRounds;
    s8  round;
    s8  places[NUM_DIFFICULTIES];   // the last one that wins
    u32 unlocks[NUM_DIFFICULTIES];          // for a place that wins
    u32 firstUnlocks[NUM_DIFFICULTIES];     // for the first place
    u8  isDouble[NUM_DIFFICULTIES];         // everybody meets twice
} sLeague;

typedef struct {
    u32 isPlayed;
    u32 isWon;
    u32 unlocks[NUM_DIFFICULTIES];
} sOneOff;

typedef struct {
    u32 type;                       // TOURNAMENT_...
    sTournamentPair pairs[TOURNAMENT_PAIRS];        // the first one is that of the player
    u32 level;                      // LEVEL_...
    s8  numPairs;
    s8  opponent;                   // pair that the player meets next, or -1
    s8  sets[NUM_DIFFICULTIES];     // in a match
    u8  firstSkill;                 // of 100: how good the opponents are in the first round
    u8  lastSkill;                  // and in the last one: see g_tourSkills
    union {
        sKnockout knockout;
        sLeague   league;
        sOneOff   oneOff;
    } u;
} sTournament;

#define ARCADE_MATCHES      7       // the last one is the bonus match
#define ARCADE_MAX_MATCHES  10      // there is room for these

// sArcade.state. The names are the prototype's, with ARCADE_ for VB_ARCADE_LASTSTATE_
enum {
    ARCADE_COMPLETE = 1,            // the bonus match was lost
    ARCADE_COMPLETE_BONUS,          // and here won
    ARCADE_LOST                     // before the bonus match
};

// The seven matches of the arcade
typedef struct {
    sSetupPlayer pairs[1 + ARCADE_MAX_MATCHES][2];  // that of the player, and whom it meets in each match
    u32          levels[ARCADE_MAX_MATCHES];        // LEVEL_...
    u32          difficulty[ARCADE_MAX_MATCHES][NUM_DIFFICULTIES - 1];      // of each match, from 0 to 4. Sic:
                                                    // the difficulty of the arcade goes from 1 to 4, and the
                                                    // last one is in the next row. Nothing reads it
                                                    // (prototype name)
    f32          firstSkills[NUM_DIFFICULTIES];     // sGame.aiSkill in the first match.
                                                    // CHEAT_NAILS changes the last
    f32          lastSkills[NUM_DIFFICULTIES];      // and after it has grown in every one
    u32          match;             // from 1 to 7
    u32          state;             // how it ended: ARCADE_... Nothing reads it (prototype name)
    u32          isUnbroken;        // nobody has used a continue
} sArcade;

typedef struct {
    int          launch;            // (prototype name)
    eSetupType   type;
    u32          location;          // the beach; a skill in a training; MINI_GAME_...
    u32          levelArchive;      // number of the file of the level
    u32          difficulty;        // from 1; 0 for SETUP_DEMO
    int          superSpike;        // (prototype name)
    u32          numPlayers;        // of Beach Bowls
    u32          numRounds;         // of Beach Bowls, or sets: who wins more than half wins
    u32          numPoints;         // to win a set
    u32          scores[4][2];      // of each set, for each team
    sSetupPlayer players[SETUP_MAX_PLAYERS];
    u32          umpire;
    int          ball;
    u32          locations;         // one bit for each that may be chosen
    u32          characters;        // the same, for the characters
    u16          outfits[NUM_CHARACTERS];   // the same, for each character
    u8           accessories[NUM_CHARACTERS];       // the same, for the accessories
    u8           unkC3;
    u32          camera;            // one of three
    u32          speechVolume;      // from 1 to 100
    u32          effectsVolume;
    u32          musicVolume;
    int          tournament;        // the one in play, or chosen last
    u8           arcadeDifficulties;        // one bit for each that may be chosen, and so on
    u8           tourDifficulties;
    u8           trainingLevels;
    u8           miniGames;         // in the order of UNLOCK_NERD_SMASH, and so on
    u8           skills[2];         // for each level of the training
    s8           nerdSmashLength;   // options of the mini games
    s8           nerdSmashDifficulty;
    u8           unkE0;
    s8           iceCourtDifficulty;
    s8           iceCourtStrength;
    s8           beachBowlsRounds;  // 0 to 3: 1, 3, 5 or 7 rounds
    s8           beachBowlsDifficulty;
    s8           beachBowlsBalls;   // index of the number of bowls
    s8           beachBowlsJack;    // who throws the jack
    s8           beachBowlsUnkE7;   // 2 or 3 give more numbers of bowls to choose from. Nothing writes it
    sArcade      arcade;
    u32          tourResult;        // TOUR_...
    sTournament  tournaments[SETUP_NUM_TOURNAMENTS];
    u32          openTournaments;   // one bit for each
    u32          wonTournaments;
    u32          numBowls;          // of each player in Beach Bowls
    u32          isJackRandom;      // 0 gives the jack to the one with the fewest points
    u32          highlightNumber;               // (prototype name)
    u32          demoFlags;         // not 0 while the game plays itself, with nobody at the pads: 4 or 5
    u32          demoEndTime;
} sSetup;

extern sSetup g_setup;

#endif
