// arcade.c -- the arcade: seven matches against pairs drawn by lot, and what they unlock
//
// Names are invented, but for the ones marked (prototype name).

#include "arcade.h"
#include "alpha.h"
#include "cameras.h"
#include "common.h"
#include "feck.h"
#include "game.h"
#include "hud.h"
#include "igmenu.h"
#include "libc.h"
#include "player.h"
#include "profile.h"
#include "random.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "sway.h"

#define NUM_ARCADE_UNLOCKS  10
#define NUM_ARCADE_MENUS    13
#define NUM_ARCADE_ITEMS    16

// The rows of s_arcadeUnlocks: one for each match that is not the last one, and then these
#define FOR_BONUS_MATCH     6               // two, for coming to the last one
#define FOR_NO_CONTINUE     8               // for coming to it without a continue
#define FOR_BONUS_WIN       9

// What is unlocked, for each difficulty: ids of profile.h, or -1.
static int s_arcadeUnlocks[NUM_ARCADE_UNLOCKS][4] = {
    { UNLOCK_OUTFIT(CHARACTER_ABBY, 2), UNLOCK_OUTFIT(CHARACTER_NICOLE, 2),
      UNLOCK_OUTFIT(CHARACTER_TIA, 2), UNLOCK_OUTFIT(CHARACTER_HAYLEY, 3) },
    { UNLOCK_OUTFIT(CHARACTER_BRADLEY, 2), UNLOCK_OUTFIT(CHARACTER_PIERRE, 2),
      UNLOCK_OUTFIT(CHARACTER_JESSICA, 2), UNLOCK_OUTFIT(CHARACTER_MAX, 3) },
    { UNLOCK_OUTFIT(CHARACTER_ROXY, 2), UNLOCK_OUTFIT(CHARACTER_JULIANA, 2),
      UNLOCK_OUTFIT(CHARACTER_ABBY, 3), UNLOCK_OUTFIT(CHARACTER_NICOLE, 3) },
    { UNLOCK_OUTFIT(CHARACTER_LANCE, 2), UNLOCK_OUTFIT(CHARACTER_PEDRO, 2),
      UNLOCK_OUTFIT(CHARACTER_BRADLEY, 3), UNLOCK_OUTFIT(CHARACTER_PIERRE, 3) },
    { UNLOCK_OUTFIT(CHARACTER_HAYLEY, 2), UNLOCK_OUTFIT(CHARACTER_MEGAN, 2),
      UNLOCK_OUTFIT(CHARACTER_ROXY, 3), UNLOCK_OUTFIT(CHARACTER_JULIANA, 3) },
    { UNLOCK_OUTFIT(CHARACTER_MAX, 2), UNLOCK_OUTFIT(CHARACTER_HANS, 2),
      UNLOCK_OUTFIT(CHARACTER_LANCE, 3), UNLOCK_OUTFIT(CHARACTER_PEDRO, 3) },
    // FOR_BONUS_MATCH
    { UNLOCK_GAME_VIDEO_BURNOUT_2, UNLOCK_ICE_COURT, UNLOCK_HOUSE_HOT_TUB, UNLOCK_LOCATION_MOUNTAIN },
    { -1, UNLOCK_ARCADE_HARD, UNLOCK_ARCADE_EXPERT, -1 },
    // FOR_NO_CONTINUE
    { UNLOCK_HOUSE_TRUCK, UNLOCK_HOUSE_BOOKENDS, UNLOCK_HOUSE_XGRA_BIKE, UNLOCK_HOUSE_PHOTO_ALBUM },
    // FOR_BONUS_WIN
    { UNLOCK_GAME_VIDEO_VEXX, UNLOCK_GAME_VIDEO_ASB_2004, UNLOCK_CHARACTERS + CHARACTER_HEPHAESTUS,
      UNLOCK_CHARACTERS + CHARACTER_ARTEMIS }
};

sIgMenu *gArcade_menu_Victory;              // five of the menus that Arcade_CreateMenus() builds
sIgMenu *gArcade_menu_MiniGameVictory;
sIgMenu *gArcade_menu_MiniGameResult;
sIgMenu *gArcade_menu_LoseCredit;
sIgMenu *gArcade_menu_Lose;

/* Sets the levels of the matches, and how good the opponents are at each difficulty. Of all this, only the
   last skills change later, with CHEAT_NAILS. (prototype name) */
void VB_Arcade_Init(void) {
    g_setup.arcade.levels[0] = LEVEL_SILVERSANDS;
    g_setup.arcade.difficulty[0][1] = 0;
    g_setup.arcade.difficulty[0][2] = 1;
    g_setup.arcade.difficulty[0][3] = 1;
    g_setup.arcade.difficulty[0][4] = 2;
    g_setup.arcade.levels[1] = LEVEL_PIER;
    g_setup.arcade.difficulty[1][1] = 0;
    g_setup.arcade.difficulty[1][2] = 1;
    g_setup.arcade.difficulty[1][3] = 2;
    g_setup.arcade.difficulty[1][4] = 3;
    g_setup.arcade.levels[2] = LEVEL_RESORT;
    g_setup.arcade.difficulty[2][1] = 0;
    g_setup.arcade.difficulty[2][2] = 1;
    g_setup.arcade.difficulty[2][3] = 2;
    g_setup.arcade.difficulty[2][4] = 3;
    g_setup.arcade.levels[3] = LEVEL_MARINA;
    g_setup.arcade.difficulty[3][1] = 1;
    g_setup.arcade.difficulty[3][2] = 1;
    g_setup.arcade.difficulty[3][3] = 3;
    g_setup.arcade.difficulty[3][4] = 4;
    g_setup.arcade.levels[4] = LEVEL_CAMPUS;
    g_setup.arcade.difficulty[4][1] = 1;
    g_setup.arcade.difficulty[4][2] = 2;
    g_setup.arcade.difficulty[4][3] = 3;
    g_setup.arcade.difficulty[4][4] = 4;
    g_setup.arcade.levels[5] = LEVEL_VENICE_BEACH;
    g_setup.arcade.difficulty[5][1] = 1;
    g_setup.arcade.difficulty[5][2] = 2;
    g_setup.arcade.difficulty[5][3] = 3;
    g_setup.arcade.difficulty[5][4] = 4;
    g_setup.arcade.levels[6] = LEVEL_HOTEL_PLAZA;
    g_setup.arcade.difficulty[6][1] = 2;
    g_setup.arcade.difficulty[6][2] = 3;
    g_setup.arcade.difficulty[6][3] = 3;
    g_setup.arcade.difficulty[6][4] = 4;
    g_setup.arcade.firstSkills[0] = 0;
    g_setup.arcade.lastSkills[0] = 0;
    g_setup.arcade.firstSkills[1] = 0;
    g_setup.arcade.lastSkills[1] = 40.0f;
    g_setup.arcade.firstSkills[2] = 30.0f;
    g_setup.arcade.lastSkills[2] = 60.0f;
    g_setup.arcade.firstSkills[3] = 50.0f;
    g_setup.arcade.lastSkills[3] = 70.0f;
    g_setup.arcade.firstSkills[4] = 60.0f;
    g_setup.arcade.lastSkills[4] = 80.0f;
}

// Is it neither of the pair of the player? A macro, as the original tests the members one by one.
#define ARCADE_IS_FREE(id) \
    (g_setup.arcade.pairs[0][0].character != (id) && g_setup.arcade.pairs[0][1].character != (id))

/*
 * Starts the arcade: the pair of the player is the first one of the set-up, and the others are drawn by lot.
 * (prototype name)
 */
void VB_Arcade_Start(void) {
    int characters[2 * OPEN_CHARACTERS];        // twice as many as it needs: the size is a guess
    u32 count = 0;
    u32 i;

    g_setup.arcade.match = 1;
    g_setup.arcade.pairs[0][0] = g_setup.players[0];
    g_setup.arcade.pairs[0][1] = g_setup.players[1];
    for (i = 0; i < OPEN_CHARACTERS; i++) {
        if (i != g_setup.arcade.pairs[0][0].character && i != g_setup.arcade.pairs[0][1].character) {
            characters[count++] = i;
        }
    }
    g_setup.arcade.isUnbroken = TRUE;
    for (i = 1; i < ARCADE_MATCHES; i++) {
        u32 first = Random_GetUnsignedRange(0, count - 1);
        u32 second = Random_GetUnsignedRange(0, count - 1);

        while (characters[first] == characters[second]) {
            second = (second + 1) % count;
        }
        g_setup.arcade.pairs[i][0].character = characters[first];
        g_setup.arcade.pairs[i][0].outfit = 0;
        g_setup.arcade.pairs[i][1].character = characters[second];
        g_setup.arcade.pairs[i][1].outfit = 1;
        characters[first] = characters[--count];
        characters[second] = characters[--count];
    }
    // The last pair is of characters that have to be unlocked, unless the player has them
    if (ARCADE_IS_FREE(CHARACTER_HEPHAESTUS)) {
        g_setup.arcade.pairs[ARCADE_MATCHES][0].character = CHARACTER_HEPHAESTUS;
    } else if (ARCADE_IS_FREE(CHARACTER_ENIGMA)) {
        g_setup.arcade.pairs[ARCADE_MATCHES][0].character = CHARACTER_ENIGMA;
    } else {
        g_setup.arcade.pairs[ARCADE_MATCHES][0].character = CHARACTER_INCOGNITO;
    }
    g_setup.arcade.pairs[ARCADE_MATCHES][0].outfit = 0;
    if (ARCADE_IS_FREE(CHARACTER_ARTEMIS)) {
        g_setup.arcade.pairs[ARCADE_MATCHES][1].character = CHARACTER_ARTEMIS;
    } else if (ARCADE_IS_FREE(CHARACTER_INCOGNITO)) {
        // sic: it is the first one again
        g_setup.arcade.pairs[ARCADE_MATCHES][0].character = CHARACTER_INCOGNITO;
    } else {
        g_setup.arcade.pairs[ARCADE_MATCHES][0].character = CHARACTER_ENIGMA;
    }
    g_setup.arcade.pairs[ARCADE_MATCHES][1].outfit = 0;
    g_setup.arcade.isUnbroken = TRUE;
    for (i = 0; i < 1 + ARCADE_MATCHES; i++) {
        // sic: nothing is left of what it did
    }
}

/* The player has won a match: goes on to the next one, and unlocks what this one gives. After the bonus match
   the arcade is over, and his pair is kept in the profile. (prototype name) */
void VB_Arcade_WinMatch(void) {
    if (g_setup.arcade.match < ARCADE_MATCHES) {
        g_setup.arcade.match++;
        Profile_SetUnlocked(s_arcadeUnlocks[g_setup.arcade.match - 2][g_setup.difficulty - 1], TRUE);
        if (g_setup.arcade.match == ARCADE_MATCHES) {
            Profile_SetUnlocked(s_arcadeUnlocks[FOR_BONUS_MATCH][g_setup.difficulty - 1], TRUE);
            Profile_SetUnlocked(s_arcadeUnlocks[FOR_BONUS_MATCH + 1][g_setup.difficulty - 1], TRUE);
            if (g_setup.arcade.isUnbroken) {
                Profile_SetUnlocked(s_arcadeUnlocks[FOR_NO_CONTINUE][g_setup.difficulty - 1], TRUE);
            }
        }
    } else {
        gCurrentProfile.winners[g_setup.difficulty - 1][0] = g_setup.players[0].character;
        gCurrentProfile.winners[g_setup.difficulty - 1][1] = g_setup.players[1].character;
        g_setup.arcade.match++;
        g_setup.arcade.state = ARCADE_COMPLETE_BONUS;
        Profile_SetUnlocked(s_arcadeUnlocks[FOR_BONUS_WIN][g_setup.difficulty - 1], TRUE);
    }
}

/* The player has lost a match. If it was the bonus match, he has still ended the arcade: his pair is kept in
   the profile, as when he wins. (prototype name) */
void VB_Arcade_LoseMatch(void) {
    if (g_setup.arcade.match < ARCADE_MATCHES) {
        g_setup.arcade.state = ARCADE_LOST;
    } else {
        gCurrentProfile.winners[g_setup.difficulty - 1][0] = g_setup.players[0].character;
        gCurrentProfile.winners[g_setup.difficulty - 1][1] = g_setup.players[1].character;
        g_setup.arcade.state = ARCADE_COMPLETE;
        g_setup.arcade.match++;
    }
}

/* Loads the next match, and starts it. After the last one, goes back to the front end. (prototype name) */
void VB_Arcade_StartMatch(void) {
    char name[128];
    sArcade *arcade = &g_setup.arcade;
    sSetupPlayer *players = g_setup.players;
    u32 index = arcade->match - 1;
    int i;

    if (arcade->match == ARCADE_MATCHES) {
        sprintf(name, "Bonus Match");
    } else {
        sprintf(name, "Match %d of 6", arcade->match);
    }
    if (arcade->match <= ARCADE_MATCHES) {
        Rdr_BlockUntilIdle();
        VB_Crowd_Clear();
        VB_Res_UnLoadFiles();
        Cameras_ForgetPrevious();
        g_game.aiSkill = arcade->firstSkills[g_setup.difficulty]
                         + (arcade->match - 1)
                               * (arcade->lastSkills[g_setup.difficulty]
                                  - arcade->firstSkills[g_setup.difficulty])
                               / (f32)(ARCADE_MATCHES - 1);
        g_setup.umpire = Random_GetUnsignedRange(0, NUM_UMPIRES - 1);
        Setup_ChooseBall();
        players[0].character = arcade->pairs[0][0].character;
        players[1].character = arcade->pairs[0][1].character;
        players[2].character = arcade->pairs[arcade->match][0].character;
        players[3].character = arcade->pairs[arcade->match][1].character;
        g_ballsToLoad[0] = g_ballNames[g_setup.ball];
        g_ballsToLoad[1] = NULL;
        g_playersToLoad[0] = g_playerNames[players[0].character];
        g_playersToLoad[1] = g_playerNames[players[1].character];
        g_playersToLoad[2] = g_playerNames[players[2].character];
        g_playersToLoad[3] = g_playerNames[players[3].character];
        g_outfitsToLoad[0] = arcade->pairs[0][0].outfit;
        g_outfitsToLoad[1] = arcade->pairs[0][1].outfit;
        g_outfitsToLoad[2] = arcade->pairs[arcade->match][0].outfit;
        g_outfitsToLoad[3] = arcade->pairs[arcade->match][1].outfit;
        g_umpireToLoad = g_umpireNames[g_setup.umpire];
        Umpire_SetPresent();
        Snd_StopAll();
        Snd_Update(TRUE);
        g_setup.levelArchive = arcade->levels[index];
        Sound_Load(g_setup.levelArchive, SOUND_LOAD_ALL);
        LoadScreen_Set(LOAD_SCREEN_ARCADE_MATCH);
        LoadScreen_SetArcadeMatch(arcade->match, ARCADE_MATCHES - 1, arcade->match == ARCADE_MATCHES);
        LoadScreen_SetCharacters(players[0].character, players[1].character, players[2].character,
                                 players[3].character);
        VB_Res_LoadFiles(g_levelNames[g_setup.levelArchive], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad,
                         g_umpireToLoad, NULL, g_trophyNames[0], 0);
        Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
        g_FeckDrawImmediate = 0;
        Player_SetPresent(&g_players[0]);
        Player_SetPresent(&g_players[1]);
        Player_SetPresent(&g_players[2]);
        Player_SetPresent(&g_players[3]);
        g_players[0].accessories = g_setup.players[0].accessories;
        g_players[1].accessories = g_setup.players[1].accessories;
        g_players[2].accessories = g_setup.players[2].accessories;
        g_players[3].accessories = g_setup.players[3].accessories;
        VB_Plyr_Init();
        Music_SetChoices(g_setup.levelArchive);
        Sway_SetTime(g_game.systemTime);
        if (g_setup.levelArchive != LEVEL_ICE_COURT) {
            g_game.shown |= GAME_SHOWS_SAND;
        } else {
            g_game.shown &= ~GAME_SHOWS_SAND;
        }
        g_game.shown |= GAME_SHOWS_NET;
        Sand_Load();
        g_game.gameMode = &g_matchMode;
        g_game.gameMode->init();
        VB_FXInit(1, g_game.time);
        for (i = 0; i < 2; i++) {
            g_players[i + 2].flags |= PLAYER_COMPUTER;
        }
        g_players[0].flags &= ~PLAYER_COMPUTER;
        if (arcade->pairs[0][1].isComputer) {
            g_players[1].flags |= PLAYER_COMPUTER;
        } else {
            g_players[1].flags &= ~PLAYER_COMPUTER;
        }
        g_match.unkE4 = FALSE;
        g_match.numSets = g_setup.numRounds;
        for (i = 0; i < g_match.numSets; i++) {
            g_match.pointsToWin[i] = g_setup.numPoints;
        }
        Player_SetPad(0, g_setup.players[0].padNum);
        Player_SetPad(1, g_setup.players[1].padNum);
        Player_SetPad(2, g_setup.players[2].padNum);
        Player_SetPad(3, g_setup.players[3].padNum);
        PauseMenu_AllowRestart(FALSE);
        g_balls[0].flags = 0;
        VB_Game_StoreState(&g_snapshot);
        VB_Game_SetMode(GAME_MATCH);
    } else {
        LoadScreen_Set(LOAD_SCREEN_TEXT);
        VB_Game_SetMode(GAME_FRONT_END);
        VB_Game_SetSubGame(SUB_GAME_NONE);
    }
}

/* How many of the things that a difficulty unlocks are still locked. `difficulty` goes from 0, and not from 1
   as sSetup.difficulty. */
int Arcade_CountLocked(int difficulty) {
    int count = 0;
    u32 i;

    for (i = 0; i < NUM_ARCADE_UNLOCKS; i++) {
        if (!Profile_IsUnlocked(s_arcadeUnlocks[i][difficulty])) {
            count++;
        }
    }
    return count;
}

/*
 * Builds the menus of text of the arcade, by hand and not with the functions of igmenu.c. Returns the first
 * one. Nobody calls it.
 */
sIgMenu *Arcade_CreateMenus(void) {
    static sIgMenu menus[NUM_ARCADE_MENUS];
    static sIgItem items[NUM_ARCADE_ITEMS];
    static sIgMenu *targets[NUM_ARCADE_ITEMS];          // for IG_ITEM_MENU, by the item
    static void (*functions[4])(void);              // for IG_ITEM_FUNCTION. Only the first one is set
    static sIgActionAndMenu newArcade;
    int i;

    for (i = 0; i < NUM_ARCADE_ITEMS - 1; i++) {        // sic: not the last one, which has no text either
        items[i].isEnabled = TRUE;
    }

    gArcade_menu_Victory = &menus[7];
    gArcade_menu_MiniGameVictory = &menus[4];
    gArcade_menu_MiniGameResult = &menus[6];
    gArcade_menu_LoseCredit = &menus[8];
    gArcade_menu_Lose = &menus[11];

    menus[0].title = 499;
    menus[0].isNested = 0;
    menus[0].numItems = 1;
    menus[0].items = &items[0];
    menus[0].startItem = &items[0];
    items[0].kind = IG_ITEM_MENU;
    items[0].data = &targets[0];
    items[0].text = 508;
    targets[0] = &menus[1];

    menus[1].title = 500;
    menus[1].isNested = 0;
    menus[1].numItems = 2;
    menus[1].items = &items[1];
    menus[1].startItem = &items[15];
    items[1].kind = IG_ITEM_ACTION_AND_MENU;
    items[1].data = &newArcade;
    items[1].text = 513;
    newArcade.menu = &menus[2];
    newArcade.action = IG_ACTION_ARCADE;
    items[2].kind = IG_ITEM_MENU;
    items[2].data = &targets[2];
    items[2].text = 518;
    targets[2] = gpMainMenu;

    menus[2].title = 501;
    menus[2].isNested = 1;
    menus[2].numItems = 1;
    menus[2].items = &items[3];
    menus[2].startItem = &items[3];
    items[3].kind = IG_ITEM_MENU;
    items[3].data = &targets[3];
    items[3].text = 508;
    targets[3] = &menus[3];

    menus[3].title = 502;
    menus[3].isNested = 1;
    menus[3].numItems = 1;
    menus[3].items = &items[4];
    menus[3].startItem = &items[4];
    items[4].kind = IG_ITEM_FUNCTION;
    items[4].data = &functions[0];
    items[4].text = 514;
    functions[0] = VB_Arcade_StartMatch;

    menus[4].title = 503;
    menus[4].isNested = 0;
    menus[4].numItems = 1;
    menus[4].items = &items[5];
    menus[4].startItem = &items[5];
    items[5].kind = IG_ITEM_MENU;
    items[5].data = &targets[5];
    items[5].text = 513;
    targets[5] = &menus[5];

    menus[5].title = 504;
    menus[5].isNested = 1;
    menus[5].numItems = 1;
    menus[5].items = &items[6];
    menus[5].startItem = &items[6];
    items[6].kind = IG_ITEM_FUNCTION;
    items[6].data = &functions[1];
    items[6].text = 515;

    menus[6].title = 505;
    menus[6].isNested = 1;
    menus[6].numItems = 1;
    menus[6].items = &items[7];
    menus[6].startItem = &items[7];
    items[7].kind = IG_ITEM_MENU;
    items[7].data = &targets[7];
    items[7].text = 513;
    targets[7] = &menus[2];

    menus[7].title = 506;
    menus[7].isNested = 1;
    menus[7].numItems = 1;
    menus[7].items = &items[8];
    menus[7].startItem = &items[8];
    items[8].kind = IG_ITEM_MENU;
    items[8].data = &targets[8];
    items[8].text = 513;
    targets[8] = &menus[2];

    menus[8].title = 507;
    menus[8].isNested = 0;
    menus[8].numItems = 1;
    menus[8].items = &items[9];
    menus[8].startItem = &items[9];
    items[9].kind = IG_ITEM_MENU;
    items[9].data = &targets[9];
    items[9].text = 512;
    targets[9] = &menus[9];

    menus[9].title = 508;
    menus[9].isNested = 1;
    menus[9].numItems = 2;
    menus[9].items = &items[10];
    menus[9].startItem = &items[10];
    items[10].kind = IG_ITEM_MENU;
    items[10].data = &targets[10];
    items[10].text = 516;
    targets[10] = &menus[10];
    items[11].kind = IG_ITEM_MENU;
    items[11].data = &targets[11];
    items[11].text = 517;
    targets[11] = &menus[12];

    menus[10].title = 509;
    menus[10].isNested = 1;
    menus[10].numItems = 1;
    menus[10].items = &items[12];
    menus[10].startItem = &items[12];
    items[12].kind = IG_ITEM_MENU;
    items[12].data = &targets[12];
    items[12].text = 513;
    targets[12] = &menus[3];

    menus[11].title = 510;
    menus[11].isNested = 0;
    menus[11].numItems = 1;
    menus[11].items = &items[13];
    menus[11].startItem = &items[13];
    items[13].kind = IG_ITEM_MENU;
    items[13].data = &targets[13];
    items[13].text = 513;
    targets[13] = &menus[12];

    menus[12].title = 511;
    menus[12].isNested = 1;
    menus[12].numItems = 1;
    menus[12].items = &items[14];
    menus[12].startItem = &items[14];
    items[14].kind = IG_ITEM_MENU;
    items[14].data = &targets[14];
    items[14].text = 518;
    targets[14] = gpMainMenu;
    items[15].kind = IG_ITEM_MENU;
    items[15].data = &targets[15];
    targets[15] = gpMainMenu;

    return menus;
}
