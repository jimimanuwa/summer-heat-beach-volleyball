// game.c -- what the game is doing: which part of it runs, and how it goes from one to another
//
// Names are invented unless noted.

#include "animobj.h"
#include "cameras.h"
#include "cardsys.h"
#include "cheat.h"
#include "crowd.h"
#include "feck.h"
#include "fefuncs.h"
#include "fnt.h"
#include "fx.h"
#include "game.h"
#include "gamedraw.h"
#include "house.h"
#include "icecourt.h"
#include "hud.h"
#include "igmenu.h"
#include "libc.h"
#include "mcmenu.h"
#include "menu.h"
#include "nerd.h"
#include "picture.h"
#include "player.h"
#include "plhit.h"
#include "plhold.h"
#include "plstate.h"
#include "profile.h"
#include "random.h"
#include "rdr.h"
#include "replay.h"
#include "resdata.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "sway.h"
#include "team.h"
#include "timer.h"
#include "vbfe.h"
#include "vibrate.h"

#define PICTURE_94          94
#define ONE_FRAME           16              // milliseconds, as the game counts them
#define TWO_FRAMES          32
#define THREE_FRAMES        48
#define START_TIME          10000           // of the clocks

// Where VB_Game_UpdateBallArrow() places the circle. Below TARGET_SERVE, the index of the player who attacks
enum {
    TARGET_HIDDEN = -2,
    TARGET_LANDING,
    TARGET_SERVE = 16                       // and the index of the one who serves
};

int g_isSaveMenuOpen = FALSE;
static int isSameSkill = FALSE;             // the menu of the pause asked for the same skill again

// Names of archives, by number
char g_levelNames[][32] = {
    "level3",                               // LEVEL_PIER
    "level1",                               // LEVEL_SILVERSANDS
    "level6",                               // LEVEL_RESORT
    "level4",                               // LEVEL_MARINA
    "level5",                               // LEVEL_THEME_PARK
    "level7",                               // LEVEL_CAMPUS
    "level2",                               // LEVEL_VENICE_BEACH
    "level8",                               // LEVEL_HOTEL_PLAZA
    "level11",                              // LEVEL_CREDITS
    "level10",                              // LEVEL_ICE_COURT
    "level12",                              // LEVEL_NERD_SMASH
    "level9",                               // LEVEL_POOL_PARTY
    "level13"                               // LEVEL_BEACH_HOUSE
};
char g_playerNames[NUM_CHARACTERS][32] = {  // by CHARACTER_...
    "player0", "player1", "player2", "player3", "player4", "player5", "player6",
    "player7", "player8", "player9", "player10", "player11", "player12", "player13",
    "player14", "player15", "player16", "player17", "player18", "player19", "player20"
};
char g_ballNames[16][32] = {
    "ball1", "ball2", "ball3", "ball4", "ball5", "ball6", "ball7",
    "ball8", "ball9", "ball10", "ball11", "ball12", "ball13"
};
char g_trophyNames[6][32] = { "trophy1", "trophy2", "trophy3", "trophy4", "trophy5", "trophy6" };
char g_tutorialNames[8][32] = { "tut", "tut1", "tut2", "tut3", "tut4", "tut5", "tut6", "tut7" };
char g_umpireNames[5][32] = { "umpire0", "umpire1", "umpire2", "umpire3", "umpire4" };

// What VB_Res_LoadFiles() is given. Of a list, the last one is NULL
char *g_playersToLoad[MAX_PLAYERS + 1] = {
    g_playerNames[CHARACTER_ABBY], g_playerNames[CHARACTER_JULIANA], g_playerNames[CHARACTER_ROXY],
    g_playerNames[CHARACTER_TIA], NULL
};
int   g_outfitsToLoad[MAX_PLAYERS + 1] = { 0 };
char *g_ballsToLoad[MAX_BALLS + 1] = { g_ballNames[0], NULL };
char *g_trophyToLoad = g_trophyNames[0];    // nothing uses it: the callers name theirs (invented name)
char *g_umpireToLoad = g_umpireNames[0];

static char fontNames[NUM_GAME_FONTS][32] = { "volleyball26", "volleynumbers36" };

static sAiTable aiTable = {
    { {
        { 0.0f, 0.0f, -1.0f },
        { 4.0f, 6.0f, 1.0f },
        { 1.35f, -0.1f, 0.1f },
        { -0.15f, 0.15f, 0.0f },
        { 0.8f, 0.1f, 0.5f },
        { 0.3f, 0.2f, 1.0f },
        { 0.3f, 0.0f, 1.0f },
        { 0.0f, 0.15f, 1.0f },
        { 0.4f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f },
        { 0.0f, 0.6f, 1.0f },
        { 0.8f, 0.5f, 1.0f },
        { 650.0f, 200.0f, 1.0f },
        { 500.0f, 500.0f, 1.0f },
        { 0.0f, 0.1f, 1.0f },
        { 0.9f, 0.9f, 1.0f },
        { 0.0f, 0.8f, 1.0f },
        { 0.7f, 0.8f, 1.0f },
        { 0.1f, 0.4f, 1.0f },
        { 0.2f, 0.4f, 1.0f },
        { 0.5f, 0.5f, 0.5f },
        { 0.5f, 0.5f, 0.5f },
        { 0.4f, 1.1f, 1.0f },
        { 0.5f, 1.1f, 1.0f }
    } },
    { 0.0f, 2.0f, -3.0f, 0.0f, 0.5f, 1.0f, -1.0f, 0.4f, 1.0f, -1.0f, 0.2f, 0.5f, -1.0f },
    {
        { { { 1.4f, 1.8f, 1.1f, 1.4f }, { 1.8f, 1.8f, 1.5f, 1.8f } } },
        { { { 3.5f, 3.8f, 2.4f, 1.5f }, { 5.0f, 3.8f, 3.95f, 3.5f } } },
        { { { 3.5f, 5.0f, 3.4f, 2.5f }, { 5.0f, 5.0f, 4.95f, 4.5f } } },
        { { { 3.0f, 3.5f, 2.7f, 2.8f }, { 3.5f, 3.5f, 2.7f, 3.2f } } },
        { { { 3.3f, 6.0f, 5.0f, 4.5f }, { 4.0f, 6.0f, 4.2f, 4.0f } } },
        { { { 5.0f, 10.0f, 3.25f, 3.2f }, { 8.0f, 10.0f, 2.61f, 2.8f } } },
        { { { 0.2f, 0.4f, 0.2f, 0.1f }, { 0.4f, 0.4f, 0.4f, 0.6f } } },
        { { { 0.9f, 1.0f, 0.9f, 0.95f }, { 0.9f, 1.0f, 0.9f, 0.95f } } },
        { { { 0.2f, 0.2f, 0.3f, 0.62f }, { 0.2f, 0.2f, 0.3f, 0.5f } } }
    },
    { { { 0.4f, 0.6f, 0.35f, 0.6f }, { 0.8f, 0.6f, 0.7f, 1.0f } } },
    { { { 0.4f, 0.6f, 0.35f, 0.6f }, { 0.8f, 0.6f, 0.7f, 1.0f } } },
    { { { 0.25f, 0.25f, 0.25f, 0.25f }, { 0.5f, 0.5f, 0.5f, 0.5f } } },
    { { { 1.4f, 1.2f, 1.4f, 1.0f }, { 1.7f, 1.4f, 1.6f, 1.4f } } },
    { { { 2.0f, 3.0f, 2.5f, 3.5f }, { 2.4f, 5.0f, 3.8f, 5.0f } } },
    { { { 3.0f, 2.0f, 2.5f, 3.5f }, { 3.2f, 4.0f, 3.8f, 5.0f } } },
    { { { 2.2f, 1.5f, 1.5f, 0.8f }, { 2.6f, 2.2f, 2.8f, 1.5f } } },
    { { { 1.4f, 1.6f, 2.0f, 2.0f }, { 1.6f, 1.8f, 1.7f, 1.5f } } },
    { { { 0.9f, 1.0f, 1.6f, 1.5f }, { 0.9f, 1.2f, 1.0f, 1.2f } } },
    { { { 1.4f, 1.1f, 1.4f, 1.4f }, { 1.4f, 1.3f, 1.6f, 0.9f } } },
    { { { 0.8f, 0.5f, 0.8f, 0.8f }, { 0.8f, 0.7f, 1.0f, 0.9f } } },
    { { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } } },
    {
        { { 0.5f, 0.3f, 0.55f, 0.6f, 0.8f, 0.6f, 1.6f },
          { { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
            { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f } },
          { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
          { 0.4f, 0.4f, 0.4f, 0.4f } },
        { { 0.7f, 0.5f, 0.5f, 0.5f, 0.6f, 0.5f, 1.4f },
          { { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
            { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f } },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.4f, 0.4f, 0.4f, 0.4f } },
        { { 0.9f, 0.7f, 0.8f, 0.5f, 0.6f, 0.5f, 1.4f },
          { { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f },
            { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
            { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f } },
          { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.1f, 0.1f, 0.1f, 0.1f },
          { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
          { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.6f, 0.6f, 0.6f },
          { 0.1f, 0.1f, 0.1f, 0.1f } },
        { { 0.6f, 0.4f, 0.9f, 0.4f, 0.4f, 0.5f, 1.2f },
          { { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f },
            { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f } },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.3f, 0.3f, 0.3f, 0.3f },
          { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.3f, 0.3f, 0.3f, 0.3f } },
        { { 0.7f, 0.5f, 0.65f, 0.7f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.4f, 0.4f, 0.4f, 0.4f } },
        { { 0.8f, 0.6f, 0.5f, 0.7f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f },
            { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.3f, 0.3f, 0.3f, 0.3f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f },
          { 0.3f, 0.3f, 0.3f, 0.3f } },
        { { 0.6f, 0.4f, 0.65f, 0.7f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.4f, 0.4f, 0.4f, 0.4f } },
        { { 0.7f, 0.5f, 0.65f, 0.7f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.4f, 0.4f, 0.4f, 0.4f } },
        { { 0.7f, 0.5f, 0.4f, 0.8f, 0.9f, 0.65f, 1.7f },
          { { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f },
            { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f } },
          { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.3f, 0.3f, 0.3f, 0.3f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.3f, 0.3f, 0.3f, 0.3f } },
        { { 0.4f, 0.2f, 0.65f, 0.8f, 0.9f, 0.65f, 1.7f },
          { { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f } },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.6f, 0.6f, 0.6f, 0.6f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.6f, 0.6f, 0.6f, 0.6f } },
        { { 0.7f, 0.5f, 0.3f, 0.9f, 1.0f, 0.7f, 1.8f },
          { { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.2f, 0.2f, 0.2f, 0.2f }, { 0.2f, 0.2f, 0.2f, 0.2f },
            { 0.2f, 0.2f, 0.2f, 0.2f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f },
            { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f } },
          { 0.2f, 0.2f, 0.2f, 0.2f }, { 0.2f, 0.2f, 0.2f, 0.2f }, { 0.2f, 0.2f, 0.2f, 0.2f },
          { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.2f, 0.2f, 0.2f, 0.2f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f },
          { 0.2f, 0.2f, 0.2f, 0.2f }, { 0.2f, 0.2f, 0.2f, 0.2f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.2f, 0.2f, 0.2f, 0.2f } },
        { { 0.9f, 0.7f, 0.65f, 0.3f, 0.3f, 0.5f, 1.1f },
          { { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f } },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.0f, 0.0f, 0.0f, 0.0f } },
        { { 0.7f, 0.5f, 0.7f, 0.5f, 0.6f, 0.5f, 1.4f },
          { { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
            { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f } },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.4f, 0.4f, 0.4f, 0.4f },
          { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.6f, 0.6f, 0.6f, 0.6f }, { 0.6f, 0.6f, 0.6f, 0.6f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.4f, 0.4f, 0.4f, 0.4f } },
        { { 0.9f, 0.7f, 0.9f, 0.3f, 0.3f, 0.5f, 1.1f },
          { { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f } },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.2f, 0.2f, 0.2f, 0.2f },
          { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.3f, 0.3f, 0.3f, 0.3f }, { 0.3f, 0.3f, 0.3f, 0.3f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.2f, 0.2f, 0.2f, 0.2f } },
        { { 1.0f, 0.8f, 0.8f, 0.6f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.5f, 0.5f, 0.5f, 0.5f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.5f, 0.5f, 0.5f, 0.5f } },
        { { 0.7f, 0.5f, 0.9f, 0.7f, 0.9f, 0.6f, 1.7f },
          { { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f } },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.8f, 0.8f, 0.8f, 0.8f } },
        { { 1.0f, 0.8f, 0.8f, 0.6f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.5f, 0.5f, 0.5f, 0.5f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.5f, 0.5f, 0.5f, 0.5f } },
        { { 0.7f, 0.5f, 0.8f, 0.8f, 0.9f, 0.6f, 1.7f },
          { { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f } },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.7f, 0.7f, 0.7f, 0.7f } },
        { { 1.0f, 0.8f, 0.8f, 0.6f, 0.7f, 0.55f, 1.5f },
          { { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
            { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f } },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.5f, 0.5f, 0.5f, 0.5f },
          { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.7f, 0.7f, 0.7f, 0.7f }, { 0.7f, 0.7f, 0.7f, 0.7f },
          { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.5f, 0.5f, 0.5f, 0.5f } },
        { { 0.9f, 0.7f, 0.9f, 0.9f, 1.0f, 0.7f, 1.8f },
          { { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f },
            { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f } },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.9f, 0.9f, 0.9f, 0.9f } },
        { { 1.0f, 0.8f, 0.9f, 0.8f, 0.9f, 0.65f, 1.7f },
          { { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
            { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f } },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.8f, 0.8f, 0.8f, 0.8f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f }, { 0.9f, 0.9f, 0.9f, 0.9f },
          { 0.8f, 0.8f, 0.8f, 0.8f } }
    }
};

sAiTable *g_aiTable = &aiTable;

sGame     g_game;
sSnapshot g_snapshot;

int gbVisualsOnly;
int gDrawChars;
int g_numPicks;
int gbPlayerCollisionsDisabled;
f32 gPauseResumeStep;                       // how much of the pause is still seen

static void Game_Quit(void);
static void Game_Restart(void);
static void VB_Game_UpdateLogic(void);
static void VB_Game_UpdateBallArrows(u32 time);

/* Nothing is left of it. */
void func_00138C98(void) {
}

/* Gives each of the first `numPlayers` players the skills of his character, if the table says so, or else the
   first skills of the table: see sPlayer.skillsIndex. The only table does not say so: all have the first
   ones. (invented name) */
void Players_SetSkills(int numPlayers) {
    int i;

    for (i = 0; i < numPlayers; i++) {
        if (g_aiTable->u.unk0) {
            g_players[i].skillsIndex = g_players[i].character->id;
        } else {
            g_players[i].skillsIndex = 0;
        }
    }
}

/* A value of the table, for the skill of the computer: between that of the worst and that of the best.
   (invented name) */
f32 Ai_GetRangeValue(int index) {
    f32 skill = g_game.aiSkill * 0.01f;
    sAiRange *ranges = g_aiTable->u.ranges;

    return skill * ranges[index + AI_FIRST_SKILL].best
           + (1.0f - skill) * ranges[index + AI_FIRST_SKILL].worst;
}

/* A value of the table, for the skill of the computer and for the partner of a player: that of `index` if the
   computer plays the partner, and the next one if a person does. (invented name) */
f32 Ai_GetPlayerRangeValue(int index, sPlayer *player) {
    if (Player_IsComputer(&g_players[player->index ^ PLAYER_PARTNER])) {
        return Ai_GetRangeValue(index);
    }
    return Ai_GetRangeValue(index + 1);
}

/* Sets up the game when the machine starts. (prototype name) */
void VB_Game_Init(void) {
    Fnt_Set(&g_game.fonts[0]);
    Random_SetMatchSeed(0);
    VB_AnimTriggerSetup();
    func_00138C98();
    GameDraw_Init();
    g_game.flags = 0;
    g_game.time = START_TIME;
    g_game.fwdTime = START_TIME;
    g_game.systemTime = START_TIME;
    g_game.tickCount = Timer_GetTime();
    g_game.timeScale = 1.0f;
    g_game.ticksSinceLastFrame = 0;
    g_game.camMode = 0;
    g_game.gameDeltaT = 0;
    g_game.openingSound = 0;
    g_game.wasReplay = FALSE;
    VB_Res_Init();
    VB_Res_LoadFE();
    Pictures_Init();
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        VB_Ball_Init(&g_balls[gBallCurrentIndex], BALL_RADIUS, 0);
    }
    VB_Ball_Init(&g_bowlThrow.ball, BALL_RADIUS, 0);
    Court_SetFloor(&gColSurfArenaFloor_Normal);
    Hold_Init();
    Vibrate_Init();
    Script_Init();
    Umpire_Reset();
    g_game.gameMode = &g_matchMode;
    g_game.playerMode = &g_plMatchMode;
    VB_Res_SetupFrontEndRdrMem();
    Profile_Init();
    CardSys_Init();
    Setup_SetDefaults();
    Profile_GetUnlocks(&g_setup);
    Profile_SetChecksum(&gCurrentProfile);
    Game_SetLanguage(gCurrentProfile.language);
    Cameras_Init();
}

/* Loads the texts of the language, and the pictures with words. Only the American one is left: `language`
   changes nothing. (invented name) */
void Game_SetLanguage(int language) {
    Texts_SetLanguage("us");
}

/* What runs in each frame. (prototype name) */
void VB_Game_MainGameLoop(void) {
    VB_Game_UpdateTimer();
    switch (VB_Game_GetMode()) {
    case GAME_MATCH:
        VB_Game_Update();
        break;

    case GAME_SUB_GAME:
        VB_Game_Update();
        VB_SubGame_Update();
        break;

    case GAME_PAUSE:
        Controls_CheckRemoved();
        Fx_Set(FX_PAUSE);
        Sway_Update(g_game.fwdTime, g_game.time);
        AnimObjects_Update(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
        Crowd_Update(g_game.time);
        GameDraw_Draw();
        Feck_Update();
        break;

    case GAME_UNPAUSE:
        Sway_Update(g_game.fwdTime, g_game.time);
        AnimObjects_Update(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
        Crowd_Update(g_game.time);
        GameDraw_Draw();
        gPauseResumeStep -= ONE_FRAME / 150.0f;
        if (gPauseResumeStep < 0.0f) {
            Fx_Set(g_unpausedFx);
            VB_Game_SetModeNow(g_game.prevflags);
        } else {
            Fx_Blend(FX_PAUSE, g_unpausedFx, gPauseResumeStep);
        }
        break;

    case GAME_FRONT_END:
        g_game.time += ONE_FRAME;
        Feck_Update();
        VB_FE_CharUpdate(g_game.systemTime);
        break;

    case GAME_START:
        VB_Game_SetMode(GAME_FRONT_END);
        break;

    case GAME_HOUSE:
        House_Update(g_game.systemTime);
        break;

    case GAME_DEMO:
        Cameras_Update(g_game.systemTime, ONE_FRAME);
        Sway_Update(g_game.systemTime, g_game.time);
        AnimObjects_Update(gVBResMgr.animObjects, gVBNumPathAnim, g_game.systemTime);
        Cameras_Apply();
        GameDraw_DrawCredits(g_game.systemTime);
        Credits_Update();
        break;
    }
    if (g_game.flags & GAME_REPLAY) {
        Vibrate_StopAll();
    } else if (!g_game.wasReplay) {
        Vibrate_Update(g_game.systemTime);
    }
    if (g_switches.showPictures) {
        Pictures_Draw();
    }
    if (g_setup.launch) {
        Setup_Start();
    }
    if (g_game.nextMode != -1) {
        VB_Game_SetModeNow(g_game.nextMode);
        g_game.nextMode = -1;
    }
    if (g_game.flags & GAME_REPLAY) {
        g_game.wasReplay = TRUE;
    } else {
        g_game.wasReplay = FALSE;
    }
}

/* Goes on with g_game.systemTime, the clock that a pause does not stop: by one frame, or by two or three if
   the last one took that long. Never by more. (prototype name) */
void VB_Game_UpdateTimer(void) {
    u32 last = g_game.tickCount;

    g_game.tickCount = Timer_GetTime();
    g_game.ticksSinceLastFrame = g_game.tickCount - last;
    if (g_game.ticksSinceLastFrame < TWO_FRAMES) {
        g_game.systemTime += ONE_FRAME;
    } else if (g_game.ticksSinceLastFrame < THREE_FRAMES) {
        g_game.systemTime += TWO_FRAMES;
    } else {
        g_game.systemTime += THREE_FRAMES;
    }
}

/* Ends a demonstration: goes back to the front end. (invented name) */
void Demo_Quit(void) {
    Hud_Hide(HUD_FADE);
    VB_Game_SetMode(GAME_FRONT_END);
    g_setup.demoFlags = 0;
}

/* Runs a match or a sub game for one frame, in as many steps as the time that went by needs.
   (prototype name) */
void VB_Game_Update(void) {
    // MATCH-PENDING: before Controls_UpdateGame() something reads a member of g_game, and nobody uses what it
    // read: only the address of g_game is left, in a saved register, up to the test of timeScale. The bytes
    // do not say which member, nor which variable took it: of the eight members tried, all match. The first
    // assignment to `change` is a stand-in. A pointer to g_game that is used only for timeScale gives the
    // same code, but then the prototype, which has the same address there, would list it among its locals.
    u8 i;
    int change;                                 // of `gameDeltaT`: what this frame adds to it
    int elapsed;

    if (g_setup.demoFlags) {
        if (g_game.systemTime > g_setup.demoEndTime && Res_IsQueueEmpty()) {
            Hud_SetOnDark(Demo_Quit);
            Hud_Show(HUD_FADE);
            Hud_Hide(HUD_DEMO_LOGO);
        } else {
            Hud_Show(HUD_DEMO_LOGO);
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (Player_IsComputer(&g_players[i])) {
            Controls_Erase(i);
        } else {
            Controls_Read(i, g_players[i].padNum);
        }
    }
    if ((g_game.flags & GAME_REPLAY) && !(g_game.flags & GAME_PAUSE)) {
        if (!g_match.bReplayToPlay) {
            Replay_Reset();
            Replay_Stop();
            Sound_TurnOn();
        }
    }
    change = g_game.gameDeltaT;                 // stand-in: see above
    Controls_UpdateGame();
    Controls_ChangeCamera();
    Cameras_Apply();
    VB_Plyr_Markers();
    GameDraw_Draw();
    if (g_isSaveMenuOpen) {
        Feck_Update();
    }
    VB_Game_RestoreState(&g_snapshot);
    if (VB_Game_AreReplaysOn()) {
        int margin = g_replays.step + 2;
        int framesBefore = g_replays.frame - margin;
        int framesAfter = Clip_GetLength(g_replays.clip) - g_replays.frame;

        if ((g_game.flags & GAME_REPLAY) && (g_replays.flags & REPLAY_MANUAL)) {
            if (g_game.timeScale < 0.0f) {
                if (framesBefore < 20) {
                    g_game.timeScale = g_game.timeScale * framesBefore * 0.05f;
                }
            } else if (framesAfter < 20) {
                g_game.timeScale = g_game.timeScale * framesAfter * 0.05f;
            }
        }
        Replay_UpdateHud(framesBefore, framesAfter);
    }
    change = g_game.gameDeltaT;
    if (g_game.ticksSinceLastFrame < TWO_FRAMES) {
        g_game.gameDeltaT += (int)(g_game.timeScale * ONE_FRAME);
    } else if (g_game.ticksSinceLastFrame < THREE_FRAMES) {
        g_game.gameDeltaT += (int)(g_game.timeScale * TWO_FRAMES);
    } else {
        g_game.gameDeltaT += (int)(g_game.timeScale * THREE_FRAMES);
    }
    if (g_game.timeScale == 1.0f) {
        g_game.gameDeltaT = (g_game.gameDeltaT + ONE_FRAME - 1) / ONE_FRAME * ONE_FRAME;
    }
    change = g_game.gameDeltaT - change;
    elapsed = change;
    if (elapsed < 0) {
        elapsed = -elapsed;
    }
    while (g_game.gameDeltaT < 0) {
        g_game.timeInc = ONE_FRAME;
        g_game.nextSetTime = g_game.settime = g_game.time;
        if (change <= -ONE_FRAME) {
            change += ONE_FRAME;
            g_game.fwdTime += ONE_FRAME;
        }
        if (!(g_game.flags & GAME_PAUSE)) {
            g_game.time += g_game.timeInc;
        }
        gbVisualsOnly = FALSE;
        g_replays.step = -1;
        VB_Game_UpdateLogic();
        g_game.gameDeltaT += ONE_FRAME;
        AnimObjects_Delay(gVBResMgr.animObjects, gVBNumPathAnim, 2 * ONE_FRAME);
        Crowd_ShiftTime(2 * ONE_FRAME);
    }
    while (g_game.gameDeltaT >= ONE_FRAME) {
        u32 step = ONE_FRAME;

        if (!(g_game.flags & GAME_REPLAY)) {
            if (!(g_game.flags & GAME_PAUSE) && g_game.gameDeltaT >= TWO_FRAMES) {
                step = TWO_FRAMES;
                g_replays.nextPads = 0;
                g_replays.nextState = 0;
                g_replays.nextPose = 0;
                g_replays.flags &= ~REPLAY_STATES_FULL;
            }
        }
        g_game.timeInc = step;
        g_game.nextSetTime = g_game.settime = g_game.time;
        if (change >= step) {
            change -= step;
            g_game.fwdTime += step;
        }
        if (!(g_game.flags & GAME_PAUSE)) {
            g_game.time += g_game.timeInc;
        }
        gbVisualsOnly = FALSE;
        g_replays.step = 1;
        VB_Game_UpdateLogic();
        g_game.gameDeltaT -= step;
    }
    if (g_game.flags & GAME_SUB_GAME) {
        g_game.gameMode->update();
    }
    Crowd_Update(g_game.time);
    VB_Game_StoreState(&g_snapshot);
    if (g_game.flags & GAME_REPLAY) {
        if ((g_game.gameDeltaT > 0 || (g_replays.flags & REPLAY_MANUAL)) && !(g_game.flags & GAME_PAUSE)) {
            g_game.timeInc = g_game.gameDeltaT;
            g_game.nextSetTime = g_game.settime = g_game.time;
            g_game.time += g_game.timeInc;
            g_game.fwdTime += (u32)Float_Abs(change);
            gbVisualsOnly = TRUE;
            VB_Game_UpdateLogic();
        }
    }
    if (elapsed || (g_game.flags & GAME_ALL_TELEPORTED)) {
        VB_Plyr_AnimateAllSubSkels(elapsed);
    }
    AnimObjects_Update(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
    func_00169A18();
}

/* Keeps what changes in a match. (prototype name) */
void VB_Game_StoreState(sSnapshot *snapshot) {
    sPlayer *players = g_players;
    sBall *balls = g_balls;
    sTeam *teams = g_teams;
    sServe *serve = &g_serve;
    sVBPlyrHit *pHit = gVBPlyrHit;
    sVBPlyrSpike *pSpike = gVBPlyrSpike;
    sFrameInput *controls = &gStepInput;
    sScript *script = &g_sceneScript;
    sMatchLevels *levels = &g_match.levels;
    u32 i;

    VBScript_CheckGameScript();
    snapshot->stepCount = g_game.stepCount;
    snapshot->time = g_game.time;
    snapshot->randomSeed = Random_GetSeed();
    snapshot->matchRandomSeed = Random_GetMatchSeed();
    memcpy(&snapshot->players[0], &players[0], sizeof(snapshot->players[0]));
    memcpy(&snapshot->players[1], &players[1], sizeof(snapshot->players[1]));
    memcpy(&snapshot->players[2], &players[2], sizeof(snapshot->players[2]));
    memcpy(&snapshot->players[3], &players[3], sizeof(snapshot->players[3]));
    for (i = 0; i < MAX_BALLS; i++) {
        memcpy(snapshot->balls[i], &balls[i], sizeof(snapshot->balls[i]));
    }
    memcpy(snapshot->teams, teams, sizeof(snapshot->teams));
    memcpy(&snapshot->serve, serve, sizeof(snapshot->serve));
    memcpy(snapshot->hit, pHit, sizeof(snapshot->hit));
    memcpy(snapshot->spike, pSpike, sizeof(snapshot->spike));
    memcpy(&snapshot->controls, controls, sizeof(snapshot->controls));
    memcpy(&snapshot->script, script, sizeof(snapshot->script));
    memcpy(&snapshot->matchLevels, levels, sizeof(snapshot->matchLevels));
    memcpy(snapshot->umpire, &gUmpire.anim, sizeof(snapshot->umpire));
    memcpy(&snapshot->tutServe, &g_tutServe, sizeof(snapshot->tutServe));
    memcpy(&snapshot->tutMove, &g_tutMove, sizeof(snapshot->tutMove));
    memcpy(&snapshot->tutPass, &g_tutPass, sizeof(snapshot->tutPass));
    memcpy(&snapshot->tutSet, &g_tutSet, sizeof(snapshot->tutSet));
    memcpy(&snapshot->tutAttack, &g_tutAttack, sizeof(snapshot->tutAttack));
    memcpy(&snapshot->tutBlock, &g_tutBlock, sizeof(snapshot->tutBlock));
    memcpy(&snapshot->tutSpike, &g_tutSpike, sizeof(snapshot->tutSpike));
}

/* Puts back what VB_Game_StoreState() kept. (prototype name) */
void VB_Game_RestoreState(sSnapshot *snapshot) {
    sPlayer *players = g_players;
    sBall *balls = g_balls;
    sTeam *teams = g_teams;
    sServe *serve = &g_serve;
    sVBPlyrHit *pHit = gVBPlyrHit;
    sVBPlyrSpike *pSpike = gVBPlyrSpike;
    sFrameInput *controls = &gStepInput;
    sScript *script = &g_sceneScript;
    sMatchLevels *levels = &g_match.levels;
    u32 i;

    VBScript_CheckGameScript();
    g_game.stepCount = snapshot->stepCount;
    g_game.time = snapshot->time;
    Random_SetMatchSeed(snapshot->matchRandomSeed);
    Random_SetSeed(snapshot->randomSeed);
    memcpy(&players[0], &snapshot->players[0], sizeof(snapshot->players[0]));
    memcpy(&players[1], &snapshot->players[1], sizeof(snapshot->players[1]));
    memcpy(&players[2], &snapshot->players[2], sizeof(snapshot->players[2]));
    memcpy(&players[3], &snapshot->players[3], sizeof(snapshot->players[3]));
    for (i = 0; i < MAX_BALLS; i++) {
        memcpy(&balls[i], snapshot->balls[i], sizeof(snapshot->balls[i]));
    }
    memcpy(teams, snapshot->teams, sizeof(snapshot->teams));
    memcpy(serve, &snapshot->serve, sizeof(snapshot->serve));
    memcpy(pHit, snapshot->hit, sizeof(snapshot->hit));
    memcpy(pSpike, snapshot->spike, sizeof(snapshot->spike));
    memcpy(controls, &snapshot->controls, sizeof(snapshot->controls));
    memcpy(script, &snapshot->script, sizeof(snapshot->script));
    memcpy(levels, &snapshot->matchLevels, sizeof(snapshot->matchLevels));
    VBScript_CheckGameScript();
    memcpy(&gUmpire.anim, snapshot->umpire, sizeof(snapshot->umpire));
    memcpy(&g_tutServe, &snapshot->tutServe, sizeof(snapshot->tutServe));
    memcpy(&g_tutMove, &snapshot->tutMove, sizeof(snapshot->tutMove));
    memcpy(&g_tutPass, &snapshot->tutPass, sizeof(snapshot->tutPass));
    memcpy(&g_tutSet, &snapshot->tutSet, sizeof(snapshot->tutSet));
    memcpy(&g_tutAttack, &snapshot->tutAttack, sizeof(snapshot->tutAttack));
    memcpy(&g_tutBlock, &snapshot->tutBlock, sizeof(snapshot->tutBlock));
    memcpy(&g_tutSpike, &snapshot->tutSpike, sizeof(snapshot->tutSpike));
}

/* One step of a match or of a sub game. (prototype name) */
static void VB_Game_UpdateLogic(void) {
    u32 frame;
    u32 time;
    u32 i;

    g_numPicks = 0;
    frame = g_replays.frame;
    VBScript_CheckGameScript();
    Sand_ClearChanged();
    g_game.stepCount++;
    for (i = 0; i < MAX_PLAYERS; i++) {
        VB_Plyr_AnimUpdateBlendFlag(&g_players[i], g_game.nextSetTime);
    }
    {
        // the machines of the players: first those that have to go before the others
        int isDone[MAX_PLAYERS] = { 0 };

        for (i = 0; i < MAX_PLAYERS; i++) {
            sPlayer *player = &g_players[i];

            if (Player_IsPresent(player)) {
                if (g_game.playerMode->isDependentState(player)) {
                    g_game.playerMode->update(player,
                                              Player_IsComputer(player) && !(g_game.flags & GAME_REPLAY));
                    isDone[i] = TRUE;
                }
            }
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            sPlayer *player = &g_players[i];

            if (Player_IsPresent(player)) {
                if (!isDone[i]) {
                    g_game.playerMode->update(player,
                                              Player_IsComputer(player) && !(g_game.flags & GAME_REPLAY));
                }
            }
        }
    }
    g_game.gameMode->update();
    gbPlayerCollisionsDisabled = 0;
    if (VB_Game_AreReplaysOn()) {
        if ((g_game.flags & GAME_REPLAY) && !(g_game.flags & GAME_PAUSE)) {
            if (g_replays.frame < 3) {
                gbPlayerCollisionsDisabled = 1;
            }
            if (g_replays.step > 0) {
                if (Replay_PlayFrame(g_replays.frame)) {
                    Replay_PlayFrame(g_replays.frame - 1);
                    if (!(g_replays.flags & REPLAY_MANUAL) && !gbVisualsOnly) {
                        if (g_game.flags & GAME_HIGHLIGHTS) {
                            Replay_EndClip(TRUE);
                        } else {
                            Replay_EndClip(FALSE);
                        }
                    }
                } else {
                    g_replays.frame += g_replays.step;
                }
            } else {
                Replay_PlayFrame(g_replays.frame);
                if ((int)(g_replays.step + g_replays.frame) >= 0) {
                    g_replays.frame += g_replays.step;
                } else {
                    g_replays.frame = 0;
                }
            }
        } else if (!gbVisualsOnly) {
            if (g_replays.flags & REPLAY_START_RECORDING) {
                g_replays.flags &= ~REPLAY_START_RECORDING;
                Replay_StartRecording();
            }
            if (g_replays.flags & REPLAY_STOP_RECORDING) {
                g_replays.flags &= ~REPLAY_STOP_RECORDING;
                Replay_StopRecording(0);
            }
            if (g_replays.flags & REPLAY_SHOW_TUTORIAL) {
                g_replays.flags &= ~REPLAY_SHOW_TUTORIAL;
                Replay_ShowTutorial(0);
            }
        }
        if (!gbVisualsOnly && !(g_game.flags & GAME_REPLAY)) {
            Replay_Record();
        }
    }
    VBStateMachHistoryStateDisplay();
    Script_UpdateScene();
    if (VB_Game_AreReplaysOn()) {
        Script_UpdateReplay();
    }
    VBScript_CheckGameScript();
    Controls_UpdatePlayers();
    Team_UpdateAll();
    time = g_game.time;
    VB_Plyr_Col();
    Hold_Clear();
    VB_Plyr_AnimateAll(time);
    VB_Plyr_UpdateCol(time);
    if (g_game.subGame == SUB_GAME_NERD_SMASH) {
        Nerds_Update(time);
        Nerds_PlaceBlockers(time);
    }
    if (g_setup.levelArchive == LEVEL_ICE_COURT) {
        IceCourt_Update(time);
    }
    if (VB_Game_GetMode() == GAME_MATCH && !gbVisualsOnly) {
        Level_PlaceNoise(time);
    }
    VB_Balls_Motion(time);
    Umpire_Update(time);
    Sway_Update(g_game.fwdTime, time);
    if (Marks_IsShown(MARKS_ARROWS)) {
        VB_Game_UpdateBallArrows(time);
    }
    if (!gbVisualsOnly) {
        Marks_UpdateAlphas();
    }
    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        if ((g_balls[gBallCurrentIndex].flags & BALL_ENABLED) &&
            (g_balls[gBallCurrentIndex].flags & BALL_HELD)) {
            for (i = 0; i < MAX_PLAYERS; i++) {
                sPlayer *player = &g_players[i];

                if (player->movement <= MOVEMENT_CPU_CTRL_SERVE) {
                    VB_Ball_StickToPlyrHand(&g_balls[gBallCurrentIndex], player);
                    if (g_balls[gBallCurrentIndex].flags2 & BALL2_RESET_TRAILS) {
                        Effect_ResetBallTrails(&g_balls[gBallCurrentIndex], time);
                        g_balls[gBallCurrentIndex].flags2 &= ~BALL2_RESET_TRAILS;
                    }
                }
            }
        }
    }
    if (!gbVisualsOnly && !(g_game.flags & GAME_REPLAY)) {
        VB_Game_UpdateCurrentInputs();
    }
    VBScript_CheckGameScript();
    Cameras_Update(g_game.systemTime, ONE_FRAME);
    if (gbVisualsOnly) {
        g_replays.frame = frame;
    }
    Sand_LightChanged();
}

/* Gives their controllers to the players that are people. (prototype name) */
void VB_Game_UpdateCurrentInputs(void) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            if (Player_IsComputer(player)) {
                Controls_ClearPlayer(i);
            } else {
                Controls_ReadPlayer(i, player->padNum);
                Controls_TurnPlayerStick(i);
            }
        }
    }
}

/* Asks for another part of the game: one of GAME_PAUSE and so on. (prototype name) */
void VB_Game_SetMode(int part) {
    g_game.nextMode = part;
}

/* Ends the part of the game that runs, and starts another one. (prototype name) */
void VB_Game_SetModeNow(u32 part) {
    u32 last = VB_Game_GetMode();
    u32 current;
    int screen;

    switch (last) {
    case GAME_START:
        g_game.flags &= ~GAME_START;
        VB_Menu_ClearBackground();
        IgMenu_Hide();
        break;

    case GAME_MATCH:
        g_game.flags &= ~GAME_MATCH;
        VB_Hud_StoreState();
        VB_Hud_Clear(0);
        Marks_Hide(MARKS_BALL_OFF | MARKS_PLAYERS_OFF);
        Wipe_SetKind(WIPE_NONE);
        break;

    case GAME_SUB_GAME:
        VB_Hud_StoreState();
        VB_Hud_Clear(0);
        g_game.flags &= ~GAME_SUB_GAME;
        g_game.flags &= ~GAME_RAW_STICK;
        Court_SetFloor(&gColSurfArenaFloor_Normal);
        break;

    case GAME_PAUSE:
        Sound_Unpause();
        g_game.flags &= ~GAME_PAUSE;
        break;

    case GAME_UNPAUSE:
        Fx_SetStrength(1.0f);
        g_game.flags &= ~GAME_UNPAUSE;
        break;

    case GAME_DEMO:
        g_game.flags &= ~GAME_DEMO;
        VB_Hud_StoreState();
        VB_Hud_Clear(0);
        Marks_Hide(MARKS_BALL_OFF | MARKS_PLAYERS_OFF);
        Wipe_SetKind(WIPE_NONE);
        break;

    case GAME_FRONT_END:
        IgMenu_Hide();
        Profile_GetUnlocks(&g_setup);
        g_rdr.lightInTurns = 1;
        g_game.flags &= ~GAME_FRONT_END;
        Replay_Stop();
        break;

    case GAME_HOUSE:
        g_game.flags &= ~GAME_HOUSE;
        break;
    }
    g_game.flags |= part;
    current = VB_Game_GetMode();
    switch (current) {
    case GAME_START:
        VB_Hud_Clear(0);
        g_setup.demoFlags = 0;
        IgMenu_OpenFirst(gpSplashScreen);
        Fx_Set(FX_NONE);
        if (g_setup.type == 0) {
            Sound_Pause();
            LoadScreen_Set(LOAD_SCREEN_TEXT);
            Feck_Load("Feck\\Main.dat", "Feck\\TxMain.all", "Feck\\DictsUS.all", "Feck\\Models.all");
            g_FeckDrawImmediate = 1;
            VB_FE_LoadAnims();
            VB_FE_CharInit();
            g_feckValues[FE_VALUE_LOCATION] = 1;
            Sound_Unpause();
            Snd_LoadBank(1, TRUE);
        }
        break;

    case GAME_MATCH:
        g_game.prevflags = current;
        g_switches.isOnCourt = 1;
        g_pictures[PICTURE_94].isShown = TRUE;
        VB_Hud_SetDisplay(1);
        Sway_SetTime(g_game.fwdTime);
        if (!(last & GAME_UNPAUSE)) {
            Match_Restart();
        }
        Match_Update();
        break;

    case GAME_SUB_GAME:
        g_setup.demoFlags = 0;
        g_game.prevflags = current;
        Sway_SetTime(g_game.fwdTime);
        break;

    case GAME_PAUSE:
        Sound_Pause();
        Sway_SetTime(g_game.systemTime);
        Fx_Set(FX_PAUSE);
        switch (g_game.pauseMenu) {
        case PAUSE_MENU_TRAINING_OVER:
            screen = 4;
            g_feCanChangeCamera = FALSE;
            break;

        case PAUSE_MENU_8:
            screen = 4;
            g_feCanChangeCamera = FALSE;
            g_feHasNextSkill = FALSE;
            break;

        case PAUSE_MENU_MINI_GAME_OVER:
            screen = 5;
            g_feCanChangeCamera = FALSE;
            break;

        case PAUSE_MENU_NO_PAD:
            screen = 0;
            g_feCanChangeCamera = FALSE;
            break;

        case PAUSE_MENU_MATCH_OVER:
            screen = 3;
            g_feCanChangeCamera = FALSE;
            break;

        case PAUSE_MENU_MINI_GAME:
            if (g_game.subGame == SUB_GAME_MATCH) {
                g_feCanChangeCamera = TRUE;
            } else {
                g_feCanChangeCamera = FALSE;
            }
            screen = 0;
            break;

        case PAUSE_MENU_TRAINING:
            g_feCanChangeCamera = FALSE;
            screen = 0;
            break;

        case PAUSE_MENU_NONE:
        case PAUSE_MENU_MATCH:
        default:
            screen = 0;
            g_feCanChangeCamera = TRUE;
            break;
        }
        Feck_SetValue(screen, -1);
        Feck_OpenScreen(screen);
        Menu_SetPads(g_game.pausePads);
        break;

    case GAME_UNPAUSE:
        gPauseResumeStep = 1.0f;
        break;

    case GAME_FRONT_END:
        Snd_StopAll();
        Snd_Update(TRUE);
        Profile_GetUnlocks(&g_setup);
        g_setup.demoFlags = 0;
        Rdr_FXCleanUp();
        VB_Plyr_Markers();
        Hud_Hide(HUD_SCORE);
        Hud_Hide(HUD_NAMES);
        Fx_Set(FX_NONE);
        g_rdr.lightInTurns = 0;
        if (g_setup.type) {
            Feck_Unload();
            Cameras_ForgetPrevious();
            VB_Crowd_Clear();
            VB_Res_UnLoadFiles();
            LoadScreen_Set(LOAD_SCREEN_TEXT);
            VB_Res_SetupFrontEndRdrMem();
            Feck_Load("Feck\\Main.dat", "Feck\\TxMain.all", "Feck\\DictsUS.all", "Feck\\Models.all");
            g_FeckDrawImmediate = 1;
            VB_FE_LoadAnims();
            VB_FE_CharInit();
            Snd_LoadBank(1, TRUE);
            screen = FE_GetFirstScreen();
            if (screen == FE_SCREEN_TITLE || screen == FE_SCREEN_FIRST_TITLE) {
                Music_ClearChoices();
            }
            Feck_OpenScreen(screen);
        } else if (g_feHasLookedAtCard) {
            Feck_OpenScreen(FE_SCREEN_TITLE);
        } else {
            Feck_OpenScreen(FE_SCREEN_FIRST_TITLE);
        }
        Menu_SetPads(ALL_PADS);
        break;

    case GAME_HOUSE:
        House_Start(g_game.time);
        break;

    case GAME_DEMO:
        g_game.prevflags = current;
        VB_Hud_SetDisplay(1);
        Sway_SetTime(g_game.fwdTime);
        Fx_Set(FX_FLYBY);
        Sand_Load();
        break;
    }
}

/* The part of the game that runs. (prototype name) */
u32 VB_Game_GetMode(void) {
    if (g_game.flags & GAME_MATCH) {
        return GAME_MATCH;
    } else if (g_game.flags & GAME_SUB_GAME) {
        return GAME_SUB_GAME;
    } else if (g_game.flags & GAME_PAUSE) {
        return GAME_PAUSE;
    } else if (g_game.flags & GAME_FRONT_END) {
        return GAME_FRONT_END;
    } else if (g_game.flags & GAME_UNPAUSE) {
        return GAME_UNPAUSE;
    } else if (g_game.flags & GAME_START) {
        return GAME_START;
    } else if (g_game.flags & GAME_HOUSE) {
        return GAME_HOUSE;
    } else if (g_game.flags & GAME_DEMO) {
        return GAME_DEMO;
    } else {
        return 0;
    }
}

/* Chooses the machine that runs in GAME_SUB_GAME: see SubGame_Select(). SUB_GAME_NONE is for a match, and
   leaves the machine as it is. (prototype name) */
void VB_Game_SetSubGame(int subGame) {
    g_game.subGame = subGame;
    SubGame_Select(subGame);
}

/* Returns the subgame being played. (prototype name) */
eSubGame VB_Game_GetSubGame(void) {
    return g_game.subGame;
}

/* Updates the arrow of every ball that has one. (prototype name) */
static void VB_Game_UpdateBallArrows(u32 time) {
    u32 i;

    for (i = 0; i < MAX_BALLS; i++) {
        if (g_balls[i].arrowId != -1) {
            VB_Game_UpdateBallArrow(&g_balls[i], time);
        }
    }
}

/* Places the arrow on the ground that goes with a ball: from the ball to where it comes down, or from the one
 * who serves or attacks to the place that he has chosen. While he chooses his serve, both arrows are out of
 * sight. (prototype name) */
void VB_Game_UpdateBallArrow(sBall *ball, u32 time) {
    u8 index = ball->arrowId;
    int target = TARGET_LANDING;
    u32 i;

    g_marks.arrows[index].flags &= ~ARROW_HIDDEN;
    if (VB_Game_GetSubGame() == SUB_GAME_NONE) {
        if (Ball_HasPlayer(ball)) {
            sTeam *team = &g_teams[ball->playerLastHitIndex / 2];

            if (team->touches > 3 && team->touches < TEAM_WAITS) {
                g_marks.arrows[index].flags |= ARROW_HIDDEN;
            }
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            if (g_game.playerMode->isServing(player)) {
                if (ball == &g_balls[player->ball]) {
                    target = TARGET_SERVE + i;
                }
            }
            if (player->state == PSTATE_SERVE_CHOOSE || player->state == PSTATE_TUT_SERVE_CHOOSE) {
                if (ball == &g_balls[player->ball]) {
                    target = TARGET_HIDDEN;
                }
            }
            if (g_game.playerMode->isAttacking(player)) {
                if (ball == &g_balls[player->ball]) {
                    target = i;
                }
            }
        }
    }
    if (target >= TARGET_SERVE) {
        if (g_serve.flags & SERVE_RELEASED) {
            Marks_SetArrowTo(index, g_serve.aim.x + g_serve.unk3C.x, g_serve.aim.y + g_serve.unk3C.y);
        } else {
            Marks_SetArrowTo(index, g_serve.aim.x, g_serve.aim.y);
        }
        Marks_SetArrowFrom(index, g_players[target - TARGET_SERVE].position.x,
                           g_players[target - TARGET_SERVE].position.z);
        g_marks.arrows[index].flags &= ~ARROW_BLINKS;
        Marks_ColorArrow(index, FALSE);
        g_marks.arrows[index].flags |= ARROW_AIMED;
        g_player = &g_players[target - TARGET_SERVE];
        g_marks.aimGreen[g_player->index] = g_marks.arrows[index].power =
            220.0f - g_serve.gauge.value * 2.5f;
    } else if (target == TARGET_LANDING) {
        Marks_SetArrowTo(index, ball->unk88.x, ball->unk88.y);
        Marks_SetArrowFrom(index, ball->position.x, ball->position.z);
        g_marks.arrows[index].flags &= ~ARROW_BLINKS;
        g_marks.arrows[index].flags &= ~ARROW_AIMED;
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (g_players[i].flags & PLAYER_CAN_ATTACK) {
                g_marks.arrows[index].flags |= ARROW_BLINKS;
            }
        }
    } else if (target == TARGET_HIDDEN) {
        Marks_SetArrowAlpha(0, 0);
        Marks_SetArrowAlpha(1, 0);
    } else {
        Marks_SetArrowTo(index, gVBPlyrSpike[target].target.x, gVBPlyrSpike[target].target.y);
        Marks_SetArrowFrom(index, gVBPlyrSpike[target].vConeStart.x, gVBPlyrSpike[target].vConeStart.y);
        g_marks.arrows[index].flags &= ~ARROW_BLINKS;
        Marks_ColorArrow(index, FALSE);
        g_marks.arrows[index].flags |= ARROW_AIMED;
        g_player = &g_players[target];
        g_marks.aimGreen[g_player->index] = g_marks.arrows[index].power =
            220.0f - Hit_GetHeld(FALSE) * 250.0f;
    }
}

/* Turns the skill of the computer (the prototype passes it sGame.aiSkill) into a level of difficulty, one for
   each 20, and drops it: level 3 if no person plays. Nothing calls it. In the prototype a `switch` on
   levelToUse follows, which sets what the computer does at each level. (prototype name) */
void VB_Game_SetDifficultyLevel(u32 level) {
    u32 levelToUse = 3;
    int i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (!Player_IsComputer(&g_players[i])) {
            levelToUse = 0;
            if (level > 20) {
                // the bytes keep only the check for a division by zero; the values are the prototype's
                levelToUse = (level - 20) / 20;
            }
        }
    }
}

/* Goes on to the next value of g_switches.freecam_noHud: from the camera of the settings to CAMERA_FREE, then
   to the same without the pictures, and back. (prototype name) */
void VB_Game_ToggleFreecamNoHud(void) {
    g_switches.freecam_noHud++;
    g_switches.freecam_noHud %= 3;
    switch (g_switches.freecam_noHud) {
    case 2:
        g_switches.showPictures = FALSE;
        Cameras_SetManualAfterWipe(FALSE);
        Cameras_SelectAfterWipe(CAMERA_FREE);
        break;

    case 1:
        g_switches.showPictures = TRUE;
        Cameras_SetManualAfterWipe(FALSE);
        Cameras_SelectAfterWipe(CAMERA_FREE);
        break;

    default:
        g_switches.showPictures = TRUE;
        Cameras_SetManualAfterWipe(FALSE);
        Cameras_SelectAfterWipe(g_setup.camera);
        break;
    }
}

/* Turns the replays off. (prototype name) */
void VB_Game_DisableReplays(void) {
    g_game.flags |= GAME_REPLAYS_OFF;
}

/* Turns the replays on, and first unloads the pictures of the front end and of the level: they are in the
   memory of the replays. (prototype name) */
void VB_Game_EnableReplays(void) {
    VB_Res_UnloadFE();
    Load_UnloadLevelPictures();
    g_game.flags &= ~GAME_REPLAYS_OFF;
}

/* Are replays shown? (prototype name) */
int VB_Game_AreReplaysOn(void) {
    return (g_game.flags & GAME_REPLAYS_OFF) == 0;
}

/* Sets the computer players to the lowest skill. (prototype name) */
void VB_Game_SetDiffVeryEasy(void) {
    g_game.aiSkill = 0;
}

/* Sets the skill of the computer to easy. (prototype name) */
void VB_Game_SetDiffEasy(void) {
    g_game.aiSkill = 10;
}

/* Sets the skill of the computer to normal. (prototype name) */
void VB_Game_SetDiffNormal(void) {
    g_game.aiSkill = 20;
}

/* Sets the skill of the computer to hard. (prototype name) */
void VB_Game_SetDiffHard(void) {
    g_game.aiSkill = 50;
}

/* Sets the skill of the computer to very hard. (prototype name) */
void VB_Game_SetDiffVeryHard(void) {
    g_game.aiSkill = 80;
}

/* Is the skill of the computer below 20? These names do not agree with those of the functions above: what
   VB_Game_SetDiffEasy() sets is very easy here, what VB_Game_SetDiffNormal() sets is easy, and what
   VB_Game_SetDiffHard() sets is normal. In the prototype, which sets 10, 30, 50, 70 and 90, they do.
   (prototype name) */
int VB_Game_IsDiffVeryEasy(void) {
    return g_game.aiSkill < 20;
}

/* Is the skill of the computer easy (20 to 39)? (prototype name) */
int VB_Game_IsDiffEasy(void) {
    return g_game.aiSkill >= 20 && g_game.aiSkill < 40;
}

/* Is the skill of the computer normal (40 to 59)? (prototype name) */
int VB_Game_IsDiffNormal(void) {
    return g_game.aiSkill >= 40 && g_game.aiSkill < 60;
}

/* Is the skill of the computer hard (60 to 79)? (prototype name) */
int VB_Game_IsDiffHard(void) {
    return g_game.aiSkill >= 60 && g_game.aiSkill < 80;
}

/* Is the skill of the computer 80 or more? (prototype name) */
int VB_Game_IsDiffVeryHard(void) {
    return g_game.aiSkill >= 80;
}

/* Leaves the front end for what was chosen in it, a match or a sub game: VB_Game_MainGameLoop() starts it at
   the end of the frame, with Setup_Start(). (prototype name) */
void VB_Game_FeckMain_Exit(void) {
    int i;

    Snd_UnloadBank(1);
    VB_FE_CharTerm();
    VB_FE_FreeAnims();
    Feck_Unload();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    FE_SetUpMatch();
    for (i = 0; i < NUM_TRACKS; i++) {
        g_musicTracks[i].isOn = gCurrentProfile.tracks & (1 << i);
    }
    g_setup.launch = 1;
}

/* From the front end to the beach house. (prototype name) */
void VB_Game_FeckMain_ExitToBeachHouse(void) {
    Snd_UnloadBank(1);
    VB_FE_CharTerm();
    VB_FE_FreeAnims();
    Feck_Unload();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    VB_Game_SetMode(GAME_HOUSE);
}

/* Goes back to the front end. A match of the tour is given up. (invented name) */
static void Game_Quit(void) {
    Feck_Unload();
    VB_Game_SetMode(GAME_FRONT_END);
    Hud_Hide(HUD_FADE);
    if (g_setup.type == SETUP_TOUR) {
        g_setup.tourResult = TOUR_TOURNAMENT_LOST;
        gCurrentProfile.hasTour = FALSE;
    }
    g_game.subGame = SUB_GAME_NONE;
}

/* Fades to black, and then Game_Quit() goes back to the front end. The game goes at its normal speed again.
   (invented name) */
void Game_FadeToQuit(void) {
    g_game.timeScale = 1.0f;
    Hud_SetOnDark(Game_Quit);
    Hud_Show(HUD_FADE);
}

/* Starts what was chosen in the menu that opens at the end: the next skill of a training, or the same one if
   isSameSkill, or the same mini game or match. After any other menu the game only goes on. (invented name) */
static void Game_Restart(void) {
    if (g_game.pauseMenu == PAUSE_MENU_TRAINING_OVER) {
        if (!isSameSkill) {
            Tutorial_SelectNext();
        }
        SubGame_Start(g_game.subGame, TRUE);
        isSameSkill = FALSE;
    }
    if (g_game.pauseMenu == PAUSE_MENU_MINI_GAME_OVER) {
        if (g_game.subGame == SUB_GAME_MATCH) {
            Match_Restart();
        }
        SubGame_Start(g_game.subGame, TRUE);
    }
    if (g_game.pauseMenu == PAUSE_MENU_MATCH_OVER) {
        StartMenu_StartMatch(TRUE);
        Match_Restart();
    }
    VB_Game_SetMode(g_game.prevflags);
}

/* Fades to black, and then Game_Restart() starts the next skill of the training. (invented name) */
void Game_FadeToNextSkill(void) {
    g_game.timeScale = 1.0f;
    isSameSkill = FALSE;
    Hud_SetOnDark(Game_Restart);
    Hud_Show(HUD_FADE);
}

/* Fades to black, and then Game_Restart() starts the same skill of the training again. (invented name) */
void Game_FadeToSameSkill(void) {
    g_game.timeScale = 1.0f;
    isSameSkill = TRUE;
    Hud_SetOnDark(Game_Restart);
    Hud_Show(HUD_FADE);
}

/* Fades to black, and then Game_Restart() plays the same match or mini game again. The code is that of
   Game_FadeToNextSkill(): the menu that is open decides what starts. (invented name) */
void Game_FadeToRestart(void) {
    g_game.timeScale = 1.0f;
    isSameSkill = FALSE;
    Hud_SetOnDark(Game_Restart);
    Hud_Show(HUD_FADE);
}

/* Goes back to the match from the pause menu; the prototype has the same calls, without the switch.
   (prototype name) */
void VB_Game_FeckPause_Resume(void) {
    switch (g_game.pauseMenu) {
    case PAUSE_MENU_MATCH:
    case PAUSE_MENU_TRAINING:
    case PAUSE_MENU_MINI_GAME:
    case PAUSE_MENU_NO_PAD:
        VB_Hud_RestoreState();
        break;
    }
    VB_Game_SetMode(GAME_UNPAUSE);
}

/* The menu of a spot of the beach house has closed: the camera goes back from the spot. (invented name) */
void Game_LeaveHouseSpot(void) {
    House_LeaveSpot();
}

/* Loads one of the two fonts: 0 is "volleyball26", and 1 "volleynumbers36". (invented name) */
void Game_LoadFont(int font) {
    Fnt_Load(&g_game.fonts[font], fontNames[font]);
}

/* Loads both fonts. Nothing calls it. (invented name) */
void Game_LoadFonts(void) {
    u32 i;

    for (i = 0; i < NUM_GAME_FONTS; i++) {
        Game_LoadFont(i);
    }
}

/* How large the only font is drawn in the place of another, whose file had that number of points.
   (invented name) */
f32 Game_GetFontScale(u32 size) {
    switch (size) {
    case 14:
        return 0.39f;

    case 17:
        return 0.42f;

    case 28:
        return 0.6f;

    case 38:
        return 0.9f;
    }
    return 1.0f;
}

/* Prepares the font of what is written next, for a text that asks for one of `size` points: the letters
   always come from the first font, larger or smaller as Game_GetFontScale() says. The scale goes to the font
   that is current before the call. (invented name) */
void Game_SetFont(u32 size, f32 width, f32 height) {
    f32 scale = Game_GetFontScale(size);

    Fnt_SetScale(scale * width, scale * height);
    Fnt_Set(&g_game.fonts[0]);
}

/* TRUE unless Beach Bowls is the sub game that runs. The ball asks it before it looks for the net.
   (invented name) */
int Game_IsNotBowls(void) {
    return !SubGame_IsInPlay(SUB_GAME_BEACH_BOWLS);
}

/* The controllers that play: one bit for each. (invented name) */
int Players_GetPads(void) {
    int pads = 0;
    int i;

    for (i = 0; i < g_game.numPlayers; i++) {
        if (!Player_IsComputer(&g_players[i])) {
            pads |= 1 << g_players[i].padNum;
        }
    }
    return pads;
}

/* Finds the animated object of the level that makes a noise. (invented name) */
void Level_FindNoisyObject(void) {
    char name[32];
    u32 i;

    g_match.noisyObject = -1;
    switch (g_setup.levelArchive) {
    case LEVEL_ICE_COURT:
        strcpy(name, "anim_chopper_dynlit.shp");
        break;

    case LEVEL_SILVERSANDS:
        strcpy(name, "anim_c_sea_plane.anm");
        break;

    case LEVEL_MARINA:
        strcpy(name, "anim_jackcar_c_.shp");
        break;

    default:
        return;
    }
    for (i = 0; i < gVBNumPathAnim; i++) {
        if (strcmp(name, gVBResMgr.animObjects[i]->name) == 0) {
            g_match.noisyObject = i;
        }
    }
}

/* Places the noise of the animated object that Level_FindNoisyObject() found. (invented name) */
void Level_PlaceNoise(u32 time) {
    sVec3 position;
    sAnimObject *object;

    if (g_match.noisyObject == -1) {
        return;
    }
    object = gVBResMgr.animObjects[g_match.noisyObject];
    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
        Vec3_Add(&position, &object->shape->position->value, &object->shape->pos);
    } else {
        position = object->skinned->pose.pos[0];
    }
    switch (g_setup.levelArchive) {
    case LEVEL_ICE_COURT:
        Sound_PlaceHelicopter(&position, time);
        break;

    case LEVEL_SILVERSANDS:
        if (g_switches.isOnCourt) {
            Sound_StopPlane();
        } else {
            Sound_PlacePlane(&position, time);
        }
        break;

    case LEVEL_MARINA:
        if (g_switches.isOnCourt) {
            Sound_StopCar();
        } else {
            Sound_PlaceCar(&position, time);
        }
        break;
    }
}

/* The menu of the save has closed. Nothing here asks whether the profile was saved. (invented name) */
static void Tutorial_EndSave(void) {
    g_isSaveMenuOpen = FALSE;
    g_isSaveDone = TRUE;
}

/* Entry of the save in the tutorials: opens the menu that saves the profile. (invented name) */
void Tutorial_EnterSave(void) {
    g_isSaveMenuOpen = TRUE;
    g_feckOnClosed = Tutorial_EndSave;
    g_isSaveDone = FALSE;
    Profile_KeepTournament();
    McMenu_Save(gCurrentProfile.name, &gCurrentProfile, sizeof(gCurrentProfile), TRUE);
}

/* Has the menu of the save closed? If so, it also finds again what the profile unlocks. (invented name) */
int Tutorial_IsSaveDone(void) {
    if (g_isSaveDone) {
        Profile_GetUnlocks(&g_setup);
        return TRUE;
    }
    return FALSE;
}

/* Is it time to save: was CROSS or START pressed, after a training that unlocked something? It answers for
   the tour and the arcade too, but only the tutorials ask it. A press plays the sound of a choice in a menu.
   (invented name) */
int Tutorial_IsTimeToSave(void) {
    if (!Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)) {
        return FALSE;
    }
    Snd_PlaySound(0, SND_MENU_SELECT);
    if (g_setup.type == SETUP_TOUR) {
        return TRUE;
    }
    if (g_setup.type == SETUP_ARCADE && gUnlockQueueLength) {
        return TRUE;
    }
    if (g_setup.type == SETUP_TRAINING && gUnlockQueueLength) {
        return TRUE;
    }
    return FALSE;
}

/* Was CROSS or START pressed? If so, plays the sound of a choice in a menu. It leads to the last state of a
   tutorial, when Tutorial_IsTimeToSave(), which is asked first, did not lead to the save. (invented name) */
int Tutorial_IsTimeToEnd(void) {
    if (Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)) {
        Snd_PlaySound(0, SND_MENU_SELECT);
        return TRUE;
    }
    return FALSE;
}

/* FALSE for the credits, the ice court and the pool party, and TRUE for any other level. (invented name) */
int Level_IsBeach(u32 levelArchive) {
    switch (levelArchive) {
    case LEVEL_CREDITS:
    case LEVEL_ICE_COURT:
    case LEVEL_POOL_PARTY:
        return FALSE;
    }
    return TRUE;
}
