// startmenu.c -- starts a match with what sSetup says, and the menus of text that used to fill it in
//
// Names are invented unless noted.

#include "alpha.h"
#include "cameras.h"
#include "igmenu.h"
#include "feck.h"
#include "game.h"
#include "hud.h"
#include "inp.h"
#include "player.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "sway.h"

#define NUM_MENU_OUTFITS    8               // for each player
#define MAX_PADS            8
#define MAX_PEOPLE          4

// The menus take the numbers of their strings. The file of text of the disc has an "X" for each of them.

// Of the first characters. BUG: StartMenu_EnableOutfits() reads it for all of them, and past its end it finds
// pointers of `g_characterItems`: the others may choose all the outfits of the menu.
u32 g_numOutfits[8] = { 4, 2, 2, 3, 2, 2, 1, 1 };
sIgItem *g_characterItems[MAX_PLAYERS][NUM_CHARACTERS] = { { NULL } };
sIgItem *g_outfitItems[MAX_PLAYERS][NUM_MENU_OUTFITS] = { { NULL } };
sIgItem *g_peopleItems[MAX_PEOPLE + 1] = { NULL };       // 1, 2 opponents, 2 partners, 3, 4

sIgMenu *gAIMenu;                                // the first menu
sIgMenu *gExhibition_menu_PlayAgain;             // nothing uses it (prototype name)
sIgMenu *gpPoolParty;
sIgMenu *gResultsMenu;
sIgItem *gNoMaleLevel[2];
sIgItem *gAIItem;                                // shows the difficulty

/* Chooses the four players of the first match. */
void StartMenu_SetDefaults(void) {
    g_setup.players[0].character = CHARACTER_BRADLEY;
    g_setup.players[1].character = CHARACTER_LANCE;
    g_setup.players[2].character = CHARACTER_PIERRE;
    g_setup.players[3].character = CHARACTER_PEDRO;
}

/* Does nothing. (prototype name) */
void VB_Exhibition_Start(void) {
}

/* Does nothing. (prototype name) */
void VB_Exhibition_WinMatch(void) {
}

/* Does nothing. (prototype name) */
void VB_Exhibition_LoseMatch(void) {
}

/* Starts the match, or starts it again. */
void StartMenu_StartMatch(int isRestart) {
    u32 numComputers;
    u32 i;
    u32 j;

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
    if (!isRestart) {
        Sand_Load();
    }
    numComputers = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (g_setup.players[i].isComputer) {
            numComputers++;
            if (!(g_players[i].flags & PLAYER_COMPUTER)) {
                g_players[i].flags |= PLAYER_COMPUTER;
            }
        } else {
            if (g_players[i].flags & PLAYER_COMPUTER) {
                g_players[i].flags -= PLAYER_COMPUTER;   // sic
            }
        }
    }
    g_game.gameMode = &g_matchMode;
    g_game.gameMode->init();
    if (!isRestart) {
        VB_FXInit(1, g_game.time);
    }
    // Are there people on both teams? Sic: one |, and it also says so when both people are of the second team
    if (numComputers < 3
        && (numComputers < 2 || (g_setup.players[0].isComputer | g_setup.players[1].isComputer))) {
        g_match.unkE4 = TRUE;
    } else {
        g_match.unkE4 = FALSE;
    }
    g_match.numSets = g_setup.numRounds;
    for (j = 0; j < g_match.numSets; j++) {
        g_match.pointsToWin[j] = g_setup.numPoints;
    }
    Player_SetPad(0, g_setup.players[0].padNum);
    Player_SetPad(1, g_setup.players[1].padNum);
    Player_SetPad(2, g_setup.players[2].padNum);
    Player_SetPad(3, g_setup.players[3].padNum);
    PauseMenu_AllowRestart(TRUE);
}

/* Loads what the match needs, and starts it. */
void StartMenu_LoadMatch(void) {
    g_ballsToLoad[0] = g_ballNames[g_setup.ball];
    g_ballsToLoad[1] = NULL;
    Rdr_BlockUntilIdle();
    Snd_StopAll();
    Snd_Update(TRUE);
    Cameras_ForgetPrevious();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    g_playersToLoad[0] = g_playerNames[g_setup.players[0].character];
    g_playersToLoad[1] = g_playerNames[g_setup.players[1].character];
    g_playersToLoad[2] = g_playerNames[g_setup.players[2].character];
    g_playersToLoad[3] = g_playerNames[g_setup.players[3].character];
    g_outfitsToLoad[0] = g_setup.players[0].outfit;
    g_outfitsToLoad[1] = g_setup.players[1].outfit;
    g_outfitsToLoad[2] = g_setup.players[2].outfit;
    g_outfitsToLoad[3] = g_setup.players[3].outfit;
    g_umpireToLoad = g_umpireNames[g_setup.umpire];
    Umpire_SetPresent();
    g_setup.levelArchive = g_setup.location;
    Sound_Load(g_setup.location, SOUND_LOAD_ALL);
    LoadScreen_Set(LOAD_SCREEN_NAMES);
    LoadScreen_SetCharacters(g_setup.players[0].character, g_setup.players[1].character,
                             g_setup.players[2].character, g_setup.players[3].character);
    VB_Res_LoadFiles(g_levelNames[g_setup.levelArchive], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad,
                     g_umpireToLoad, NULL, NULL, 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    StartMenu_StartMatch(FALSE);
    VB_Game_StoreState(&g_snapshot);
    VB_Game_SetMode(GAME_MATCH);
}

/* Builds the menus. Returns the first one. */
sIgMenu *StartMenu_Create(void) {
    sIgMenu *characterMenus[6];
    sIgMenu *menus[6];
    int i;

    gResultsMenu = IgMenu_Create(668, TRUE, TRUE, 1, "/start");
    IgMenu_AddAction(607, IG_ACTION_EXHIBITION, NULL);
    IgMenu_AddAction(669, IG_ACTION_RESTART, NULL);
    menus[5] = IgMenu_Create(668, TRUE, TRUE, 3, "/start");
    IgMenu_AddNumber(621, 5, 15, 5, &g_setup.numPoints, NULL);
    IgMenu_AddNumber(10, 1, 5, 2, &g_setup.numRounds, NULL);
    gAIItem = IgMenu_AddAction(662, IG_ACTION_DIFFICULTY, NULL);
    IgMenu_AddAction(514, IG_ACTION_EXHIBITION, NULL);
    menus[4] = IgMenu_Create(470, TRUE, TRUE, 0, "/start");
    IgMenu_AddActionAndMenu(471, IG_ACTION_LOCATION, menus[5], NULL);
    IgMenu_AddActionAndMenu(472, IG_ACTION_LOCATION + 1, menus[5], NULL);
    IgMenu_AddActionAndMenu(473, IG_ACTION_LOCATION + 2, menus[5], NULL);
    IgMenu_AddActionAndMenu(474, IG_ACTION_LOCATION + 3, menus[5], NULL);
    IgMenu_AddActionAndMenu(475, IG_ACTION_LOCATION + 4, menus[5], NULL);
    IgMenu_AddActionAndMenu(476, IG_ACTION_LOCATION + 5, menus[5], NULL);
    gNoMaleLevel[0] = IgMenu_AddActionAndMenu(477, IG_ACTION_LOCATION + 6, menus[5], NULL);
    gNoMaleLevel[1] = IgMenu_AddActionAndMenu(478, IG_ACTION_LOCATION + 7, menus[5], NULL);
    for (i = 3; i >= 0; i--) {
        sIgMenu *menu;

        characterMenus[i] = IgMenu_Create(485 + i, TRUE, TRUE, 0, "/start");
        // sic: 21, NUM_CHARACTERS, and not the 8 that IgMenu_Run() goes by
        g_outfitItems[i][0] = IgMenu_AddActionAndMenu(713, i * 21 + IG_ACTION_OUTFIT_1, menus[i + 1], NULL);
        g_outfitItems[i][1] = IgMenu_AddActionAndMenu(714, i * 21 + IG_ACTION_OUTFIT_1 + 1,
                                                      menus[i + 1], NULL);
        g_outfitItems[i][2] = IgMenu_AddActionAndMenu(715, i * 21 + IG_ACTION_OUTFIT_1 + 2,
                                                      menus[i + 1], NULL);
        g_outfitItems[i][3] = IgMenu_AddActionAndMenu(716, i * 21 + IG_ACTION_OUTFIT_1 + 3,
                                                      menus[i + 1], NULL);
        g_outfitItems[i][4] = IgMenu_AddActionAndMenu(717, i * 21 + IG_ACTION_OUTFIT_1 + 4,
                                                      menus[i + 1], NULL);
        g_outfitItems[i][5] = IgMenu_AddActionAndMenu(718, i * 21 + IG_ACTION_OUTFIT_1 + 5,
                                                      menus[i + 1], NULL);
        g_outfitItems[i][6] = IgMenu_AddActionAndMenu(719, i * 21 + IG_ACTION_OUTFIT_1 + 6,
                                                      menus[i + 1], NULL);
        g_outfitItems[i][7] = IgMenu_AddActionAndMenu(720, i * 21 + IG_ACTION_OUTFIT_1 + 7,
                                                      menus[i + 1], NULL);
        menu = characterMenus[i];
        menus[i] = IgMenu_Create(485 + i, TRUE, TRUE, i, "/start");
        g_characterItems[i][0] = IgMenu_AddActionAndMenu(616, i * 21 + IG_ACTION_CHARACTER_1, menu, NULL);
        g_characterItems[i][1] = IgMenu_AddActionAndMenu(617, i * 21 + IG_ACTION_CHARACTER_1 + 1, menu, NULL);
        g_characterItems[i][2] = IgMenu_AddActionAndMenu(618, i * 21 + IG_ACTION_CHARACTER_1 + 2, menu, NULL);
        g_characterItems[i][3] = IgMenu_AddActionAndMenu(619, i * 21 + IG_ACTION_CHARACTER_1 + 3, menu, NULL);
        g_characterItems[i][5] = IgMenu_AddActionAndMenu(694, i * 21 + IG_ACTION_CHARACTER_1 + 5, menu, NULL);
        g_characterItems[i][4] = IgMenu_AddActionAndMenu(620, i * 21 + IG_ACTION_CHARACTER_1 + 4, menu, NULL);
        g_characterItems[i][6] = IgMenu_AddActionAndMenu(695, i * 21 + IG_ACTION_CHARACTER_1 + 6, menu, NULL);
        g_characterItems[i][7] = IgMenu_AddActionAndMenu(696, i * 21 + IG_ACTION_CHARACTER_1 + 7, menu, NULL);
        g_characterItems[i][8] = IgMenu_AddActionAndMenu(697, i * 21 + IG_ACTION_CHARACTER_1 + 8, menu, NULL);
        g_characterItems[i][9] = IgMenu_AddActionAndMenu(698, i * 21 + IG_ACTION_CHARACTER_1 + 9, menu, NULL);
        g_characterItems[i][10] = IgMenu_AddActionAndMenu(699, i * 21 + IG_ACTION_CHARACTER_1 + 10,
                                                          menu, NULL);
        g_characterItems[i][11] = IgMenu_AddActionAndMenu(700, i * 21 + IG_ACTION_CHARACTER_1 + 11,
                                                          menu, NULL);
        g_characterItems[i][12] = IgMenu_AddActionAndMenu(701, i * 21 + IG_ACTION_CHARACTER_1 + 12,
                                                          menu, NULL);
        g_characterItems[i][13] = IgMenu_AddActionAndMenu(702, i * 21 + IG_ACTION_CHARACTER_1 + 13,
                                                          menu, NULL);
        g_characterItems[i][14] = IgMenu_AddActionAndMenu(703, i * 21 + IG_ACTION_CHARACTER_1 + 14,
                                                          menu, NULL);
        g_characterItems[i][15] = IgMenu_AddActionAndMenu(704, i * 21 + IG_ACTION_CHARACTER_1 + 15,
                                                          menu, NULL);
        g_characterItems[i][16] = IgMenu_AddActionAndMenu(705, i * 21 + IG_ACTION_CHARACTER_1 + 16,
                                                          menu, NULL);
        g_characterItems[i][17] = IgMenu_AddActionAndMenu(706, i * 21 + IG_ACTION_CHARACTER_1 + 17,
                                                          menu, NULL);
        g_characterItems[i][18] = IgMenu_AddActionAndMenu(707, i * 21 + IG_ACTION_CHARACTER_1 + 18,
                                                          menu, NULL);
        g_characterItems[i][19] = IgMenu_AddActionAndMenu(708, i * 21 + IG_ACTION_CHARACTER_1 + 19,
                                                          menu, NULL);
        g_characterItems[i][20] = IgMenu_AddActionAndMenu(709, i * 21 + IG_ACTION_CHARACTER_1 + 20,
                                                          menu, NULL);
    }
    gAIMenu = IgMenu_Create(519, TRUE, TRUE, 0, "/start");
    IgMenu_AddActionAndMenu(667, IG_ACTION_NO_PEOPLE, menus[0], NULL);
    g_peopleItems[0] = IgMenu_AddActionAndMenu(611, IG_ACTION_1_PERSON, menus[0], NULL);
    g_peopleItems[1] = IgMenu_AddActionAndMenu(612, IG_ACTION_2_OPPONENTS, menus[0], NULL);
    g_peopleItems[2] = IgMenu_AddActionAndMenu(613, IG_ACTION_2_PARTNERS, menus[0], NULL);
    g_peopleItems[3] = IgMenu_AddActionAndMenu(614, IG_ACTION_3_PEOPLE, menus[0], NULL);
    g_peopleItems[4] = IgMenu_AddActionAndMenu(615, IG_ACTION_4_PEOPLE, menus[0], NULL);
    return gAIMenu;
}

/* Lets the menus choose only the outfits that each chosen character has, as `g_numOutfits` says. */
void StartMenu_EnableOutfits(void) {
    u32 i;
    u32 j;

    gNoMaleLevel[0]->isEnabled = TRUE;
    gNoMaleLevel[1]->isEnabled = TRUE;
    for (i = 0; i < MAX_PLAYERS; i++) {
        for (j = 0; j < NUM_MENU_OUTFITS; j++) {
            g_outfitItems[i][j]->isEnabled = j < g_numOutfits[g_setup.players[i].character];
        }
    }
}

/* Goes on to the next difficulty, from the last one to the first, and shows its name in the menu. The
   computer gets the skill of it later, in Setup_Start(). */
void StartMenu_NextDifficulty(void) {
    g_setup.difficulty++;
    g_setup.difficulty %= NUM_DIFFICULTIES;
    switch (g_setup.difficulty) {
        case 0:
            gAIItem->text = 662;
            gAIItem->string = NULL;
            break;
        case 1:
            gAIItem->text = 663;
            gAIItem->string = NULL;
            break;
        case 2:
            gAIItem->text = 664;
            gAIItem->string = NULL;
            break;
        case 3:
            gAIItem->text = 665;
            gAIItem->string = NULL;
            break;
        case 4:
            gAIItem->text = 666;
            gAIItem->string = NULL;
            break;
    }
    IgMenu_Show();
}

/* Lets the menu choose only as many people as there are controllers, or one if there is none, when their
   number has changed. */
void StartMenu_CountPads(void) {
    static int numPads;
    u32 count = 0;
    u32 lastItem;                           // of `g_peopleItems` that may be chosen
    u32 i;

    for (i = 0; i < MAX_PADS; i++) {
        if (Inp_IsConnected(i)) {
            count++;
        }
    }
    if (count != numPads) {
        switch (count) {
            case 0:
                lastItem = 0;
                break;
            case 1:
                lastItem = 0;
                break;
            case 2:
                lastItem = 2;
                break;
            case 3:
                lastItem = 3;
                break;
            default:
                lastItem = 4;
                break;
        }
        for (i = 0; i <= MAX_PEOPLE; i++) {
            if (i <= lastItem) {
                g_peopleItems[i]->isEnabled = TRUE;
            } else {
                g_peopleItems[i]->isEnabled = FALSE;
            }
        }
        numPads = count;
        IgMenu_Show();
    }
}
