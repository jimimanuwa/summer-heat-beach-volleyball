// tour.c -- the tour: twenty tournaments, opened a few at a time, and what they unlock
//
// Names are invented unless noted.

#include "tour.h"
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

#define NUM_GROUPS          10
#define NUM_TROPHIES        6u
#define NUM_TOUR_MENUS      14
#define NUM_TOUR_ITEMS      31

// How many tournaments open together
u32 g_tourGroupSizes[NUM_GROUPS] = { 1, 2, 2, 3, 1, 4, 3, 2, 1, 1 };

// What is unlocked for winning every tournament of a group, for each difficulty.
// The last line is for winning them all.
static int s_groupUnlocks[NUM_GROUPS + 1][4] = {
    { UNLOCK_ACCESSORY(CHARACTER_JESSICA, 0), UNLOCK_OUTFIT(CHARACTER_HANS, 4), -1, -1 },
    { UNLOCK_VIDEO_SUM_41, UNLOCK_VIDEO_PINK, -1, -1 },
    { UNLOCK_OUTFIT(CHARACTER_MAX, 4), UNLOCK_OUTFIT(CHARACTER_ROXY, 5), -1, -1 },
    { UNLOCK_HOUSE_TEAM_PHOTO, UNLOCK_HOUSE_NOTICE_BOARD, -1, -1 },
    { UNLOCK_ACCESSORY(CHARACTER_ABBY, 1), UNLOCK_ACCESSORY(CHARACTER_PEDRO, 2),
      UNLOCK_VIDEO_KYLIE_2, UNLOCK_LOCATION_UTOPIA },
    { UNLOCK_GAME_VIDEO_XGRA, UNLOCK_GAME_VIDEO_SPEED_KINGS, -1, -1 },
    { UNLOCK_ACCESSORY(CHARACTER_LANCE, 2), UNLOCK_ACCESSORY(CHARACTER_ABBY, 3), -1, -1 },
    { UNLOCK_VIDEO_KYLIE_1, UNLOCK_HOUSE_SHOWERING_GIRL, -1, -1 },
    { UNLOCK_GAME_VIDEO_ATV, UNLOCK_ACCESSORY(CHARACTER_MAX, 3), -1, -1 },
    { UNLOCK_CHARACTERS + CHARACTER_MANNEQUIN, UNLOCK_CHARACTERS + CHARACTER_DUMMY_MAN,
      UNLOCK_CHARACTERS + CHARACTER_ENIGMA, UNLOCK_CHARACTERS + CHARACTER_INCOGNITO },
    { -1, UNLOCK_TOUR_HARD, UNLOCK_TOUR_EXPERT, UNLOCK_OUTFIT(CHARACTER_INCOGNITO, 5) }
};

sTourSkills g_tourSkills[NUM_DIFFICULTIES] = {
    { 0, 10 },
    { 0, 40 },
    { 30, 60 },
    { 50, 70 },
    { 60, 80 }
};

sIgMenu *gTournament_menu_Results;          // seven of the menus that Tour_CreateMenus() builds
sIgMenu *gTournament_menu_Failure;
sIgMenu *gTournament_menu_Update;
sIgMenu *gTournament_menu_Congratulations;
sIgMenu *gTournament_menu_Main;
sIgMenu *gTournament_menu_TSelect;
sIgMenu *gTournament_menu_T1;

static void Tour_WinTournament(u32 place);
static void Tour_DrawPairs(void);
static void Tour_CheckNextMatch(void);
static void League_Sort(u8 first, u8 last);
static void League_AddResult(u32 pair1, u32 pair2, int isWon, int points1, int points2);
static void League_PlayRound(int isWon, int points1, int points2);
static int  League_IsAhead(u8 pair1, u8 pair2);
static void League_DrawRounds(u8 numPairs, int isDouble, sLeague *league);
static int  Tour_CountLockedOfGroup(int difficulty, int group);

/* Sets what never changes in the twenty tournaments, and forgets the tour that the profile keeps. */
void Tour_Init(void) {
    g_setup.tournament = 0;
    gCurrentProfile.wonInTour = 0;
    gCurrentProfile.openInTour = 0;
    gCurrentProfile.hasTour = FALSE;

    g_setup.tournaments[0].level = LEVEL_PIER;
    g_setup.tournaments[0].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[0].sets[1] = 1;
    g_setup.tournaments[0].sets[2] = 1;
    g_setup.tournaments[0].sets[3] = 1;
    g_setup.tournaments[0].sets[4] = 1;
    g_setup.tournaments[0].numPairs = 8;
    g_setup.tournaments[0].firstSkill = 0;
    g_setup.tournaments[0].lastSkill = 20;
    g_setup.tournaments[0].u.knockout.unlocks[1][0] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[2][0] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[3][0] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[4][0] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[1][1] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[2][1] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[3][1] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[4][1] = -1;
    g_setup.tournaments[0].u.knockout.unlocks[1][2] = UNLOCK_ACCESSORY(CHARACTER_TIA, 0);
    g_setup.tournaments[0].u.knockout.unlocks[2][2] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 4);
    g_setup.tournaments[0].u.knockout.unlocks[3][2] = UNLOCK_ACCESSORY(CHARACTER_PIERRE, 3);
    g_setup.tournaments[0].u.knockout.unlocks[4][2] = UNLOCK_OUTFIT(CHARACTER_TIA, 7);

    g_setup.tournaments[1].level = LEVEL_SILVERSANDS;
    g_setup.tournaments[1].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[1].sets[1] = 1;
    g_setup.tournaments[1].sets[2] = 1;
    g_setup.tournaments[1].sets[3] = 1;
    g_setup.tournaments[1].sets[4] = 1;
    g_setup.tournaments[1].numPairs = 8;
    g_setup.tournaments[1].firstSkill = 9;
    g_setup.tournaments[1].lastSkill = 29;
    g_setup.tournaments[1].u.knockout.unlocks[1][0] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[2][0] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[3][0] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[4][0] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[1][1] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[2][1] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[3][1] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[4][1] = -1;
    g_setup.tournaments[1].u.knockout.unlocks[1][2] = UNLOCK_OUTFIT(CHARACTER_ABBY, 4);
    g_setup.tournaments[1].u.knockout.unlocks[2][2] = UNLOCK_ACCESSORY(CHARACTER_TIA, 2);
    g_setup.tournaments[1].u.knockout.unlocks[3][2] = UNLOCK_ACCESSORY(CHARACTER_JULIANA, 3);
    g_setup.tournaments[1].u.knockout.unlocks[4][2] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 7);

    g_setup.tournaments[2].level = LEVEL_PIER;
    g_setup.tournaments[2].type = TOURNAMENT_LEAGUE;
    g_setup.tournaments[2].sets[1] = 1;
    g_setup.tournaments[2].sets[2] = 1;
    g_setup.tournaments[2].sets[3] = 3;
    g_setup.tournaments[2].sets[4] = 3;
    g_setup.tournaments[2].numPairs = 6;
    g_setup.tournaments[2].firstSkill = 9;
    g_setup.tournaments[2].lastSkill = 29;
    g_setup.tournaments[2].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[2].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[2].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[2].u.league.isDouble[4] = FALSE;
    g_setup.tournaments[2].u.league.places[1] = 2;
    g_setup.tournaments[2].u.league.places[2] = 2;
    g_setup.tournaments[2].u.league.places[3] = 2;
    g_setup.tournaments[2].u.league.places[4] = 1;
    g_setup.tournaments[2].u.league.firstUnlocks[1] = UNLOCK_OUTFIT(CHARACTER_BRADLEY, 4);
    g_setup.tournaments[2].u.league.firstUnlocks[2] = UNLOCK_ACCESSORY(CHARACTER_JESSICA, 2);
    g_setup.tournaments[2].u.league.firstUnlocks[3] = UNLOCK_ACCESSORY(CHARACTER_PEDRO, 3);
    g_setup.tournaments[2].u.league.firstUnlocks[4] = UNLOCK_OUTFIT(CHARACTER_ABBY, 9);
    g_setup.tournaments[2].u.league.unlocks[1] = UNLOCK_ACCESSORY(CHARACTER_ROXY, 1);
    g_setup.tournaments[2].u.league.unlocks[2] = UNLOCK_ACCESSORY(CHARACTER_ABBY, 2);
    g_setup.tournaments[2].u.league.unlocks[3] = UNLOCK_ACCESSORY(CHARACTER_MEGAN, 2);
    g_setup.tournaments[2].u.league.unlocks[4] = -1;

    g_setup.tournaments[3].level = LEVEL_SILVERSANDS;
    g_setup.tournaments[3].type = TOURNAMENT_LEAGUE;
    g_setup.tournaments[3].sets[1] = 1;
    g_setup.tournaments[3].sets[2] = 1;
    g_setup.tournaments[3].sets[3] = 1;
    g_setup.tournaments[3].sets[4] = 1;
    g_setup.tournaments[3].numPairs = 6;
    g_setup.tournaments[3].firstSkill = 18;
    g_setup.tournaments[3].lastSkill = 38;
    g_setup.tournaments[3].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[3].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[3].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[3].u.league.isDouble[4] = FALSE;
    g_setup.tournaments[3].u.league.places[1] = 1;
    g_setup.tournaments[3].u.league.places[2] = 1;
    g_setup.tournaments[3].u.league.places[3] = 1;
    g_setup.tournaments[3].u.league.places[4] = 1;
    g_setup.tournaments[3].u.league.firstUnlocks[1] = UNLOCK_ACCESSORY(CHARACTER_LANCE, 1);
    g_setup.tournaments[3].u.league.firstUnlocks[2] = UNLOCK_ACCESSORY(CHARACTER_BRADLEY, 2);
    g_setup.tournaments[3].u.league.firstUnlocks[3] = UNLOCK_ACCESSORY(CHARACTER_HANS, 2);
    g_setup.tournaments[3].u.league.firstUnlocks[4] = UNLOCK_OUTFIT(CHARACTER_BRADLEY, 9);
    g_setup.tournaments[3].u.league.unlocks[1] = -1;
    g_setup.tournaments[3].u.league.unlocks[2] = -1;
    g_setup.tournaments[3].u.league.unlocks[3] = -1;
    g_setup.tournaments[3].u.league.unlocks[4] = -1;

    g_setup.tournaments[4].level = LEVEL_RESORT;
    g_setup.tournaments[4].type = TOURNAMENT_ONE_OFF;
    g_setup.tournaments[4].sets[1] = 1;
    g_setup.tournaments[4].sets[2] = 1;
    g_setup.tournaments[4].sets[3] = 3;
    g_setup.tournaments[4].sets[4] = 3;
    g_setup.tournaments[4].firstSkill = 18;
    g_setup.tournaments[4].lastSkill = 38;
    g_setup.tournaments[4].u.oneOff.isPlayed = FALSE;
    g_setup.tournaments[4].u.oneOff.unlocks[1] = UNLOCK_OUTFIT(CHARACTER_HAYLEY, 4);
    g_setup.tournaments[4].u.oneOff.unlocks[2] = UNLOCK_LOCATIONS + LEVEL_RESORT;
    g_setup.tournaments[4].u.oneOff.unlocks[3] = UNLOCK_ACCESSORY(CHARACTER_TIA, 3);
    g_setup.tournaments[4].u.oneOff.unlocks[4] = UNLOCK_OUTFIT(CHARACTER_ROXY, 9);

    g_setup.tournaments[5].level = LEVEL_RESORT;
    g_setup.tournaments[5].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[5].sets[1] = 1;
    g_setup.tournaments[5].sets[2] = 1;
    g_setup.tournaments[5].sets[3] = 3;
    g_setup.tournaments[5].sets[4] = 3;
    g_setup.tournaments[5].numPairs = 8;
    g_setup.tournaments[5].firstSkill = 27;
    g_setup.tournaments[5].lastSkill = 47;
    g_setup.tournaments[5].u.knockout.unlocks[1][0] = UNLOCK_ACCESSORY(CHARACTER_NICOLE, 1);
    g_setup.tournaments[5].u.knockout.unlocks[2][0] = UNLOCK_OUTFIT(CHARACTER_LANCE, 5);
    g_setup.tournaments[5].u.knockout.unlocks[3][0] = UNLOCK_ACCESSORY(CHARACTER_JESSICA, 3);
    g_setup.tournaments[5].u.knockout.unlocks[4][0] = UNLOCK_OUTFIT(CHARACTER_LANCE, 9);
    g_setup.tournaments[5].u.knockout.unlocks[1][1] = UNLOCK_ACCESSORY(CHARACTER_PIERRE, 1);
    g_setup.tournaments[5].u.knockout.unlocks[2][1] = UNLOCK_ACCESSORY(CHARACTER_HAYLEY, 2);
    g_setup.tournaments[5].u.knockout.unlocks[3][1] = UNLOCK_OUTFIT(CHARACTER_ABBY, 7);
    g_setup.tournaments[5].u.knockout.unlocks[4][1] = UNLOCK_OUTFIT(CHARACTER_ENIGMA, 5);
    g_setup.tournaments[5].u.knockout.unlocks[1][2] = UNLOCK_OUTFIT(CHARACTER_JULIANA, 4);
    g_setup.tournaments[5].u.knockout.unlocks[2][2] = UNLOCK_ACCESSORY(CHARACTER_MAX, 2);
    g_setup.tournaments[5].u.knockout.unlocks[3][2] = UNLOCK_OUTFIT(CHARACTER_BRADLEY, 7);
    g_setup.tournaments[5].u.knockout.unlocks[4][2] = UNLOCK_OUTFIT(CHARACTER_HAYLEY, 9);

    g_setup.tournaments[6].level = LEVEL_MARINA;
    g_setup.tournaments[6].type = TOURNAMENT_LEAGUE;
    g_setup.tournaments[6].sets[1] = 1;
    g_setup.tournaments[6].sets[2] = 1;
    g_setup.tournaments[6].sets[3] = 1;
    g_setup.tournaments[6].sets[4] = 1;
    g_setup.tournaments[6].numPairs = 6;
    g_setup.tournaments[6].firstSkill = 27;
    g_setup.tournaments[6].lastSkill = 47;
    g_setup.tournaments[6].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[6].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[6].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[6].u.league.isDouble[4] = FALSE;
    g_setup.tournaments[6].u.league.places[1] = 2;
    g_setup.tournaments[6].u.league.places[2] = 2;
    g_setup.tournaments[6].u.league.places[3] = 2;
    g_setup.tournaments[6].u.league.places[4] = 1;
    g_setup.tournaments[6].u.league.firstUnlocks[1] = UNLOCK_OUTFIT(CHARACTER_PEDRO, 4);
    g_setup.tournaments[6].u.league.firstUnlocks[2] = UNLOCK_OUTFIT(CHARACTER_NICOLE, 5);
    g_setup.tournaments[6].u.league.firstUnlocks[3] = UNLOCK_OUTFIT(CHARACTER_ROXY, 7);
    g_setup.tournaments[6].u.league.firstUnlocks[4] = UNLOCK_OUTFIT(CHARACTER_MAX, 9);
    g_setup.tournaments[6].u.league.unlocks[1] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 3);
    g_setup.tournaments[6].u.league.unlocks[2] = UNLOCK_LOCATIONS + LEVEL_MARINA;
    g_setup.tournaments[6].u.league.unlocks[3] = UNLOCK_OUTFIT(CHARACTER_LANCE, 7);
    g_setup.tournaments[6].u.league.unlocks[4] = -1;

    g_setup.tournaments[7].level = LEVEL_SILVERSANDS;
    g_setup.tournaments[7].type = TOURNAMENT_GROUPS;
    g_setup.tournaments[7].sets[1] = 1;
    g_setup.tournaments[7].sets[2] = 1;
    g_setup.tournaments[7].sets[3] = 1;
    g_setup.tournaments[7].sets[4] = 1;
    g_setup.tournaments[7].numPairs = 8;
    g_setup.tournaments[7].firstSkill = 27;
    g_setup.tournaments[7].lastSkill = 47;
    g_setup.tournaments[7].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[7].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[7].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[7].u.league.isDouble[4] = TRUE;
    g_setup.tournaments[7].u.league.places[1] = 2;
    g_setup.tournaments[7].u.league.places[2] = 2;
    g_setup.tournaments[7].u.league.places[3] = 2;
    g_setup.tournaments[7].u.league.places[4] = 2;
    g_setup.tournaments[7].u.league.firstUnlocks[1] = UNLOCK_OUTFIT(CHARACTER_HANS, 3);
    g_setup.tournaments[7].u.league.firstUnlocks[2] = UNLOCK_OUTFIT(CHARACTER_PIERRE, 5);
    g_setup.tournaments[7].u.league.firstUnlocks[3] = UNLOCK_OUTFIT(CHARACTER_HAYLEY, 6);
    g_setup.tournaments[7].u.league.firstUnlocks[4] = UNLOCK_OUTFIT(CHARACTER_NICOLE, 9);
    g_setup.tournaments[7].u.league.unlocks[1] = UNLOCK_ACCESSORY(CHARACTER_TIA, 1);
    g_setup.tournaments[7].u.league.unlocks[2] = UNLOCK_ACCESSORY(CHARACTER_JULIANA, 2);
    g_setup.tournaments[7].u.league.unlocks[3] = UNLOCK_LOCATION_BOWLS;
    g_setup.tournaments[7].u.league.unlocks[4] = UNLOCK_OUTFIT(CHARACTER_PIERRE, 9);

    g_setup.tournaments[8].level = LEVEL_THEME_PARK;
    g_setup.tournaments[8].type = TOURNAMENT_ONE_OFF;
    g_setup.tournaments[8].numPairs = 2;
    g_setup.tournaments[8].sets[1] = 1;
    g_setup.tournaments[8].sets[2] = 1;
    g_setup.tournaments[8].sets[3] = 3;
    g_setup.tournaments[8].sets[4] = 3;
    g_setup.tournaments[8].firstSkill = 36;
    g_setup.tournaments[8].lastSkill = 56;
    g_setup.tournaments[8].u.oneOff.unlocks[1] = UNLOCK_ACCESSORY(CHARACTER_JESSICA, 1);
    g_setup.tournaments[8].u.oneOff.unlocks[2] = UNLOCK_LOCATIONS + LEVEL_THEME_PARK;
    g_setup.tournaments[8].u.oneOff.unlocks[3] = UNLOCK_OUTFIT(CHARACTER_MAX, 6);
    g_setup.tournaments[8].u.oneOff.unlocks[4] = UNLOCK_OUTFIT(CHARACTER_JULIANA, 9);

    g_setup.tournaments[9].level = LEVEL_THEME_PARK;
    g_setup.tournaments[9].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[9].sets[1] = 1;
    g_setup.tournaments[9].sets[2] = 1;
    g_setup.tournaments[9].sets[3] = 1;
    g_setup.tournaments[9].sets[4] = 1;
    g_setup.tournaments[9].numPairs = 8;
    g_setup.tournaments[9].firstSkill = 45;
    g_setup.tournaments[9].lastSkill = 65;
    g_setup.tournaments[9].u.knockout.unlocks[1][0] = UNLOCK_ACCESSORY(CHARACTER_BRADLEY, 1);
    g_setup.tournaments[9].u.knockout.unlocks[2][0] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 5);
    g_setup.tournaments[9].u.knockout.unlocks[3][0] = UNLOCK_OUTFIT(CHARACTER_NICOLE, 7);
    g_setup.tournaments[9].u.knockout.unlocks[4][0] = UNLOCK_OUTFIT(CHARACTER_PEDRO, 9);
    g_setup.tournaments[9].u.knockout.unlocks[1][1] = UNLOCK_OUTFIT(CHARACTER_ROXY, 4);
    g_setup.tournaments[9].u.knockout.unlocks[2][1] = UNLOCK_OUTFIT(CHARACTER_HANS, 5);
    g_setup.tournaments[9].u.knockout.unlocks[3][1] = UNLOCK_OUTFIT(CHARACTER_PIERRE, 7);
    g_setup.tournaments[9].u.knockout.unlocks[4][1] = UNLOCK_OUTFIT(CHARACTER_TIA, 8);
    g_setup.tournaments[9].u.knockout.unlocks[1][2] = UNLOCK_OUTFIT(CHARACTER_LANCE, 4);
    g_setup.tournaments[9].u.knockout.unlocks[2][2] = UNLOCK_OUTFIT(CHARACTER_TIA, 4);
    g_setup.tournaments[9].u.knockout.unlocks[3][2] = UNLOCK_OUTFIT(CHARACTER_JULIANA, 7);
    g_setup.tournaments[9].u.knockout.unlocks[4][2] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 8);

    g_setup.tournaments[10].level = LEVEL_MARINA;
    g_setup.tournaments[10].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[10].sets[1] = 1;
    g_setup.tournaments[10].sets[2] = 1;
    g_setup.tournaments[10].sets[3] = 1;
    g_setup.tournaments[10].sets[4] = 1;
    g_setup.tournaments[10].numPairs = 8;
    g_setup.tournaments[10].firstSkill = 45;
    g_setup.tournaments[10].lastSkill = 65;
    g_setup.tournaments[10].u.knockout.unlocks[1][0] = UNLOCK_ACCESSORY(CHARACTER_HAYLEY, 1);
    g_setup.tournaments[10].u.knockout.unlocks[2][0] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 4);
    g_setup.tournaments[10].u.knockout.unlocks[3][0] = UNLOCK_OUTFIT(CHARACTER_PEDRO, 7);
    g_setup.tournaments[10].u.knockout.unlocks[4][0] = UNLOCK_ACCESSORY(CHARACTER_ABBY, 4);
    g_setup.tournaments[10].u.knockout.unlocks[1][1] = UNLOCK_ACCESSORY(CHARACTER_MAX, 1);
    g_setup.tournaments[10].u.knockout.unlocks[2][1] = UNLOCK_OUTFIT(CHARACTER_ABBY, 6);
    g_setup.tournaments[10].u.knockout.unlocks[3][1] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 7);
    g_setup.tournaments[10].u.knockout.unlocks[4][1] = UNLOCK_ACCESSORY(CHARACTER_BRADLEY, 4);
    g_setup.tournaments[10].u.knockout.unlocks[1][2] = UNLOCK_OUTFIT(CHARACTER_NICOLE, 4);
    g_setup.tournaments[10].u.knockout.unlocks[2][2] = UNLOCK_OUTFIT(CHARACTER_BRADLEY, 6);
    g_setup.tournaments[10].u.knockout.unlocks[3][2] = UNLOCK_OUTFIT(CHARACTER_HANS, 7);
    g_setup.tournaments[10].u.knockout.unlocks[4][2] = UNLOCK_ACCESSORY(CHARACTER_ROXY, 4);

    g_setup.tournaments[11].level = LEVEL_RESORT;
    g_setup.tournaments[11].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[11].sets[1] = 1;
    g_setup.tournaments[11].sets[2] = 1;
    g_setup.tournaments[11].sets[3] = 3;
    g_setup.tournaments[11].sets[4] = 3;
    g_setup.tournaments[11].numPairs = 8;
    g_setup.tournaments[11].firstSkill = 45;
    g_setup.tournaments[11].lastSkill = 65;
    g_setup.tournaments[11].u.knockout.unlocks[1][0] = UNLOCK_OUTFIT(CHARACTER_PIERRE, 4);
    g_setup.tournaments[11].u.knockout.unlocks[2][0] = UNLOCK_OUTFIT(CHARACTER_ROXY, 6);
    g_setup.tournaments[11].u.knockout.unlocks[3][0] = UNLOCK_OUTFIT(CHARACTER_TIA, 6);
    g_setup.tournaments[11].u.knockout.unlocks[4][0] = UNLOCK_ACCESSORY(CHARACTER_LANCE, 4);
    g_setup.tournaments[11].u.knockout.unlocks[1][1] = UNLOCK_ACCESSORY(CHARACTER_JULIANA, 1);
    g_setup.tournaments[11].u.knockout.unlocks[2][1] = UNLOCK_OUTFIT(CHARACTER_LANCE, 6);
    g_setup.tournaments[11].u.knockout.unlocks[3][1] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 6);
    g_setup.tournaments[11].u.knockout.unlocks[4][1] = UNLOCK_ACCESSORY(CHARACTER_HAYLEY, 4);
    g_setup.tournaments[11].u.knockout.unlocks[1][2] = UNLOCK_ACCESSORY(CHARACTER_PEDRO, 1);
    g_setup.tournaments[11].u.knockout.unlocks[2][2] = UNLOCK_OUTFIT(CHARACTER_NICOLE, 6);
    g_setup.tournaments[11].u.knockout.unlocks[3][2] = UNLOCK_OUTFIT(CHARACTER_ABBY, 8);
    g_setup.tournaments[11].u.knockout.unlocks[4][2] = UNLOCK_ACCESSORY(CHARACTER_MAX, 4);

    g_setup.tournaments[12].level = LEVEL_CAMPUS;
    g_setup.tournaments[12].type = TOURNAMENT_LEAGUE;
    g_setup.tournaments[12].sets[1] = 1;
    g_setup.tournaments[12].sets[2] = 1;
    g_setup.tournaments[12].sets[3] = 1;
    g_setup.tournaments[12].sets[4] = 1;
    g_setup.tournaments[12].numPairs = 6;
    g_setup.tournaments[12].firstSkill = 45;
    g_setup.tournaments[12].lastSkill = 65;
    g_setup.tournaments[12].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[12].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[12].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[12].u.league.isDouble[4] = FALSE;
    g_setup.tournaments[12].u.league.places[1] = 1;
    g_setup.tournaments[12].u.league.places[2] = 1;
    g_setup.tournaments[12].u.league.places[3] = 1;
    g_setup.tournaments[12].u.league.places[4] = 1;
    g_setup.tournaments[12].u.league.firstUnlocks[1] = UNLOCK_ACCESSORY(CHARACTER_MEGAN, 1);
    g_setup.tournaments[12].u.league.firstUnlocks[2] = UNLOCK_OUTFIT(CHARACTER_PIERRE, 6);
    g_setup.tournaments[12].u.league.firstUnlocks[3] = UNLOCK_LOCATIONS + LEVEL_CAMPUS;
    g_setup.tournaments[12].u.league.firstUnlocks[4] = UNLOCK_ACCESSORY(CHARACTER_MEGAN, 3);
    g_setup.tournaments[12].u.league.unlocks[1] = -1;
    g_setup.tournaments[12].u.league.unlocks[2] = -1;
    g_setup.tournaments[12].u.league.unlocks[3] = -1;
    g_setup.tournaments[12].u.league.unlocks[4] = -1;

    g_setup.tournaments[13].level = LEVEL_THEME_PARK;
    g_setup.tournaments[13].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[13].sets[1] = 1;
    g_setup.tournaments[13].sets[2] = 1;
    g_setup.tournaments[13].sets[3] = 1;
    g_setup.tournaments[13].sets[4] = 1;
    g_setup.tournaments[13].numPairs = 8;
    g_setup.tournaments[13].firstSkill = 54;
    g_setup.tournaments[13].lastSkill = 74;
    g_setup.tournaments[13].u.knockout.unlocks[1][0] = UNLOCK_ACCESSORY(CHARACTER_HANS, 1);
    g_setup.tournaments[13].u.knockout.unlocks[2][0] = UNLOCK_OUTFIT(CHARACTER_JULIANA, 6);
    g_setup.tournaments[13].u.knockout.unlocks[3][0] = UNLOCK_OUTFIT(CHARACTER_BRADLEY, 8);
    g_setup.tournaments[13].u.knockout.unlocks[4][0] = UNLOCK_ACCESSORY(CHARACTER_HANS, 3);
    g_setup.tournaments[13].u.knockout.unlocks[1][1] = UNLOCK_OUTFIT(CHARACTER_TIA, 3);
    g_setup.tournaments[13].u.knockout.unlocks[2][1] = UNLOCK_OUTFIT(CHARACTER_PEDRO, 6);
    g_setup.tournaments[13].u.knockout.unlocks[3][1] = UNLOCK_OUTFIT(CHARACTER_ROXY, 8);
    g_setup.tournaments[13].u.knockout.unlocks[4][1] = UNLOCK_ACCESSORY(CHARACTER_TIA, 4);
    g_setup.tournaments[13].u.knockout.unlocks[1][2] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 3);
    g_setup.tournaments[13].u.knockout.unlocks[2][2] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 6);
    g_setup.tournaments[13].u.knockout.unlocks[3][2] = UNLOCK_OUTFIT(CHARACTER_LANCE, 8);
    g_setup.tournaments[13].u.knockout.unlocks[4][2] = UNLOCK_ACCESSORY(CHARACTER_JESSICA, 4);

    g_setup.tournaments[14].level = LEVEL_VENICE_BEACH;
    g_setup.tournaments[14].type = TOURNAMENT_GROUPS;
    g_setup.tournaments[14].sets[1] = 1;
    g_setup.tournaments[14].sets[2] = 1;
    g_setup.tournaments[14].sets[3] = 1;
    g_setup.tournaments[14].sets[4] = 1;
    g_setup.tournaments[14].numPairs = 8;
    g_setup.tournaments[14].firstSkill = 54;
    g_setup.tournaments[14].lastSkill = 74;
    g_setup.tournaments[14].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[14].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[14].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[14].u.league.isDouble[4] = TRUE;
    g_setup.tournaments[14].u.league.places[1] = 2;
    g_setup.tournaments[14].u.league.places[2] = 2;
    g_setup.tournaments[14].u.league.places[3] = 2;
    g_setup.tournaments[14].u.league.places[4] = 2;
    g_setup.tournaments[14].u.league.firstUnlocks[1] = UNLOCK_OUTFIT(CHARACTER_ABBY, 5);
    g_setup.tournaments[14].u.league.firstUnlocks[2] = UNLOCK_OUTFIT(CHARACTER_HANS, 6);
    g_setup.tournaments[14].u.league.firstUnlocks[3] = UNLOCK_OUTFIT(CHARACTER_HAYLEY, 8);
    g_setup.tournaments[14].u.league.firstUnlocks[4] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 9);
    g_setup.tournaments[14].u.league.unlocks[1] = UNLOCK_OUTFIT(CHARACTER_BRADLEY, 5);
    g_setup.tournaments[14].u.league.unlocks[2] = UNLOCK_OUTFIT(CHARACTER_TIA, 5);
    g_setup.tournaments[14].u.league.unlocks[3] = UNLOCK_LOCATIONS + LEVEL_VENICE_BEACH;
    g_setup.tournaments[14].u.league.unlocks[4] = UNLOCK_OUTFIT(CHARACTER_HANS, 9);

    g_setup.tournaments[15].level = LEVEL_VENICE_BEACH;
    g_setup.tournaments[15].type = TOURNAMENT_ONE_OFF;
    g_setup.tournaments[15].sets[1] = 1;
    g_setup.tournaments[15].sets[2] = 1;
    g_setup.tournaments[15].sets[3] = 1;
    g_setup.tournaments[15].sets[4] = 1;
    g_setup.tournaments[15].firstSkill = 54;
    g_setup.tournaments[15].lastSkill = 74;
    g_setup.tournaments[15].u.oneOff.unlocks[1] = UNLOCK_ACCESSORY(CHARACTER_ROXY, 2);
    g_setup.tournaments[15].u.oneOff.unlocks[2] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 5);
    g_setup.tournaments[15].u.oneOff.unlocks[3] = UNLOCK_OUTFIT(CHARACTER_MAX, 8);
    g_setup.tournaments[15].u.oneOff.unlocks[4] = UNLOCK_OUTFIT(CHARACTER_TIA, 9);

    g_setup.tournaments[16].level = LEVEL_THEME_PARK;
    g_setup.tournaments[16].type = TOURNAMENT_ONE_OFF;
    g_setup.tournaments[16].sets[1] = 1;
    g_setup.tournaments[16].sets[2] = 1;
    g_setup.tournaments[16].sets[3] = 1;
    g_setup.tournaments[16].sets[4] = 1;
    g_setup.tournaments[16].firstSkill = 63;
    g_setup.tournaments[16].lastSkill = 83;
    g_setup.tournaments[16].u.oneOff.unlocks[1] = UNLOCK_OUTFIT(CHARACTER_HAYLEY, 5);
    g_setup.tournaments[16].u.oneOff.unlocks[2] = UNLOCK_ACCESSORY(CHARACTER_BRADLEY, 3);
    g_setup.tournaments[16].u.oneOff.unlocks[3] = UNLOCK_OUTFIT(CHARACTER_NICOLE, 8);
    g_setup.tournaments[16].u.oneOff.unlocks[4] = UNLOCK_OUTFIT(CHARACTER_JESSICA, 9);

    g_setup.tournaments[17].level = LEVEL_CAMPUS;
    g_setup.tournaments[17].type = TOURNAMENT_GROUPS;
    g_setup.tournaments[17].sets[1] = 1;
    g_setup.tournaments[17].sets[2] = 1;
    g_setup.tournaments[17].sets[3] = 1;
    g_setup.tournaments[17].sets[4] = 1;
    g_setup.tournaments[17].numPairs = 8;
    g_setup.tournaments[17].firstSkill = 63;
    g_setup.tournaments[17].lastSkill = 83;
    g_setup.tournaments[17].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[17].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[17].u.league.isDouble[3] = FALSE;
    g_setup.tournaments[17].u.league.isDouble[4] = TRUE;
    g_setup.tournaments[17].u.league.places[1] = 1;
    g_setup.tournaments[17].u.league.places[2] = 1;
    g_setup.tournaments[17].u.league.places[3] = 2;
    g_setup.tournaments[17].u.league.places[4] = 2;
    g_setup.tournaments[17].u.league.firstUnlocks[1] = UNLOCK_OUTFIT(CHARACTER_MAX, 5);
    g_setup.tournaments[17].u.league.firstUnlocks[2] = UNLOCK_ACCESSORY(CHARACTER_ROXY, 3);
    g_setup.tournaments[17].u.league.firstUnlocks[3] = UNLOCK_OUTFIT(CHARACTER_PIERRE, 8);
    g_setup.tournaments[17].u.league.firstUnlocks[4] = UNLOCK_ACCESSORY(CHARACTER_NICOLE, 4);
    g_setup.tournaments[17].u.league.unlocks[1] = UNLOCK_ACCESSORY(CHARACTER_NICOLE, 2);
    g_setup.tournaments[17].u.league.unlocks[2] = UNLOCK_ACCESSORY(CHARACTER_LANCE, 3);
    g_setup.tournaments[17].u.league.unlocks[3] = UNLOCK_OUTFIT(CHARACTER_JULIANA, 8);
    g_setup.tournaments[17].u.league.unlocks[4] = UNLOCK_ACCESSORY(CHARACTER_PIERRE, 4);

    g_setup.tournaments[18].level = LEVEL_VENICE_BEACH;
    g_setup.tournaments[18].type = TOURNAMENT_LEAGUE;
    g_setup.tournaments[18].sets[1] = 1;
    g_setup.tournaments[18].sets[2] = 1;
    g_setup.tournaments[18].sets[3] = 3;
    g_setup.tournaments[18].sets[4] = 3;
    g_setup.tournaments[18].numPairs = 6;
    g_setup.tournaments[18].firstSkill = 71;
    g_setup.tournaments[18].lastSkill = 91;
    g_setup.tournaments[18].u.league.isDouble[1] = FALSE;
    g_setup.tournaments[18].u.league.isDouble[2] = FALSE;
    g_setup.tournaments[18].u.league.isDouble[3] = TRUE;
    g_setup.tournaments[18].u.league.isDouble[4] = TRUE;
    g_setup.tournaments[18].u.league.places[1] = 1;
    g_setup.tournaments[18].u.league.places[2] = 1;
    g_setup.tournaments[18].u.league.places[3] = 1;
    g_setup.tournaments[18].u.league.places[4] = 1;
    g_setup.tournaments[18].u.league.firstUnlocks[1] = UNLOCK_ACCESSORY(CHARACTER_PIERRE, 2);
    g_setup.tournaments[18].u.league.firstUnlocks[2] = UNLOCK_ACCESSORY(CHARACTER_HAYLEY, 3);
    g_setup.tournaments[18].u.league.firstUnlocks[3] = UNLOCK_OUTFIT(CHARACTER_PEDRO, 8);
    g_setup.tournaments[18].u.league.firstUnlocks[4] = UNLOCK_ACCESSORY(CHARACTER_JULIANA, 4);
    g_setup.tournaments[18].u.league.unlocks[1] = -1;
    g_setup.tournaments[18].u.league.unlocks[2] = -1;
    g_setup.tournaments[18].u.league.unlocks[3] = -1;
    g_setup.tournaments[18].u.league.unlocks[4] = -1;

    g_setup.tournaments[19].level = LEVEL_HOTEL_PLAZA;
    g_setup.tournaments[19].type = TOURNAMENT_KNOCKOUT;
    g_setup.tournaments[19].sets[1] = 1;
    g_setup.tournaments[19].sets[2] = 1;
    g_setup.tournaments[19].sets[3] = 3;
    g_setup.tournaments[19].sets[4] = 3;
    g_setup.tournaments[19].numPairs = 8;
    g_setup.tournaments[19].firstSkill = 80;
    g_setup.tournaments[19].lastSkill = 100;
    g_setup.tournaments[19].u.knockout.unlocks[1][0] = UNLOCK_VIDEO_SPRUNG_MONKEY;
    g_setup.tournaments[19].u.knockout.unlocks[2][0] = -1;
    g_setup.tournaments[19].u.knockout.unlocks[3][0] = UNLOCK_OUTFIT(CHARACTER_MEGAN, 8);
    g_setup.tournaments[19].u.knockout.unlocks[4][0] = UNLOCK_ACCESSORY(CHARACTER_PEDRO, 4);
    g_setup.tournaments[19].u.knockout.unlocks[1][1] = UNLOCK_OUTFIT(CHARACTER_JULIANA, 5);
    g_setup.tournaments[19].u.knockout.unlocks[2][1] = UNLOCK_ACCESSORY(CHARACTER_NICOLE, 3);
    g_setup.tournaments[19].u.knockout.unlocks[3][1] = UNLOCK_OUTFIT(CHARACTER_HANS, 8);
    g_setup.tournaments[19].u.knockout.unlocks[4][1] = UNLOCK_ACCESSORY(CHARACTER_MEGAN, 4);
    g_setup.tournaments[19].u.knockout.unlocks[1][2] = UNLOCK_OUTFIT(CHARACTER_PEDRO, 5);
    g_setup.tournaments[19].u.knockout.unlocks[2][2] = UNLOCK_BEACH_BOWLS;
    g_setup.tournaments[19].u.knockout.unlocks[3][2] = UNLOCK_LOCATIONS + LEVEL_HOTEL_PLAZA;
    g_setup.tournaments[19].u.knockout.unlocks[4][2] = UNLOCK_ACCESSORY(CHARACTER_HANS, 4);
}

/* The player has won the tournament in play: opens the next ones when it was the last one of its group.
   `place` is not used. */
static void Tour_WinTournament(u32 place) {
    u32 count;
    u32 won;
    u32 i;

    gCurrentProfile.wonInTour |= 1 << g_setup.tournament;
    gCurrentProfile.wonTournaments[gCurrentProfile.tourDifficulty - 1] |= 1 << g_setup.tournament;
    g_setup.wonTournaments |= 1 << g_setup.tournament;
    g_setup.tourResult = TOUR_TOURNAMENT_WON;
    if (g_setup.wonTournaments == g_setup.openTournaments) {
        won = g_setup.wonTournaments;
        count = 0;
        while (won) {
            won >>= g_tourGroupSizes[count++];
        }
        Profile_SetUnlocked(s_groupUnlocks[count - 1][gCurrentProfile.tourDifficulty - 1], TRUE);
        if (count < NUM_GROUPS) {
            for (i = 0; i < g_tourGroupSizes[count]; i++) {
                g_setup.openTournaments = g_setup.openTournaments * 2 + 1;
            }
            gCurrentProfile.openInTour = g_setup.openTournaments;
            g_setup.tourResult = TOUR_GROUP_WON;
        } else {
            g_setup.tourResult = TOUR_WON;
            Profile_SetUnlocked(s_groupUnlocks[NUM_GROUPS][gCurrentProfile.tourDifficulty - 1], TRUE);
        }
    }
    gCurrentProfile.hasTour = FALSE;
}

/* Starts the tour anew, with the first tournament open. */
void Tour_Begin(void) {
    u32 i;

    memcpy(&gCurrentProfile.players[0], &g_setup.players[0], sizeof(sSetupPlayer));
    memcpy(&gCurrentProfile.players[1], &g_setup.players[1], sizeof(sSetupPlayer));
    for (i = 0; i < SETUP_NUM_TOURNAMENTS; i++) {
        Tour_StartTournament(i);
    }
    gCurrentProfile.hasTour = FALSE;
    g_setup.wonTournaments = 0;
    gCurrentProfile.wonInTour = 0;
    g_setup.openTournaments = 1;
    gCurrentProfile.openInTour = 1;
    g_setup.tournament = 0;
    gCurrentProfile.tournament = 0;
    gCurrentProfile.tourDifficulty = g_setup.difficulty;
}

/* Starts a tournament, unless it is the one in play. */
void Tour_StartTournament(int index) {
    sTournament *tournament = &g_setup.tournaments[index];
    u32 difficulty = gCurrentProfile.tourDifficulty;
    u32 i;
    u32 round;

    if (gCurrentProfile.hasTour && index == g_setup.tournament) {
        return;
    }
    gCurrentProfile.hasTour = TRUE;
    g_setup.tournament = index;
    gCurrentProfile.tournament = index;
    tournament->pairs[0].players[0] = gCurrentProfile.players[0];
    tournament->pairs[0].players[1] = gCurrentProfile.players[1];
    switch (tournament->type) {
    case TOURNAMENT_KNOCKOUT:
        for (i = 0; i < tournament->numPairs; i++) {
            tournament->u.knockout.lostIn[i] = 0;
        }
        tournament->u.knockout.round = 0;
        break;

    case TOURNAMENT_LEAGUE:
        League_DrawRounds(tournament->numPairs, tournament->u.league.isDouble[difficulty],
                          &tournament->u.league);
        memset(tournament->u.league.standings, 0, sizeof(tournament->u.league.standings));
        for (i = 0; i < 6; i++) {
            tournament->u.league.ranking[i] = i;
        }
        tournament->u.league.round = 0;
        break;

    case TOURNAMENT_GROUPS:
    case TOURNAMENT_GROUPS_SEMIS:
        if (tournament->u.league.isDouble[gCurrentProfile.tourDifficulty]) {
            tournament->u.league.numRounds = 6;
        } else {
            tournament->u.league.numRounds = 3;
        }
        for (round = 0; round < tournament->u.league.numRounds; round += 3) {
            tournament->u.league.opponents[0][round] = 1;
            tournament->u.league.opponents[1][round] = 0;
            tournament->u.league.opponents[2][round] = 3;
            tournament->u.league.opponents[3][round] = 2;
            tournament->u.league.opponents[0][round + 1] = 2;
            tournament->u.league.opponents[1][round + 1] = 3;
            tournament->u.league.opponents[2][round + 1] = 0;
            tournament->u.league.opponents[3][round + 1] = 1;
            tournament->u.league.opponents[0][round + 2] = 3;
            tournament->u.league.opponents[1][round + 2] = 2;
            tournament->u.league.opponents[2][round + 2] = 1;
            tournament->u.league.opponents[3][round + 2] = 0;
            tournament->u.league.opponents[4][round] = 5;
            tournament->u.league.opponents[5][round] = 4;
            tournament->u.league.opponents[6][round] = 7;
            tournament->u.league.opponents[7][round] = 6;
            tournament->u.league.opponents[4][round + 1] = 6;
            tournament->u.league.opponents[5][round + 1] = 7;
            tournament->u.league.opponents[6][round + 1] = 4;
            tournament->u.league.opponents[7][round + 1] = 5;
            tournament->u.league.opponents[4][round + 2] = 7;
            tournament->u.league.opponents[5][round + 2] = 6;
            tournament->u.league.opponents[6][round + 2] = 5;
            tournament->u.league.opponents[7][round + 2] = 4;
        }
        memset(tournament->u.league.standings, 0, sizeof(tournament->u.league.standings));
        tournament->u.league.round = 0;
        for (i = 0; i < TOURNAMENT_PAIRS; i++) {
            tournament->u.league.ranking[i] = i;
        }
        break;

    case TOURNAMENT_ONE_OFF:
        tournament->u.oneOff.isPlayed = FALSE;
        break;

    case TOURNAMENT_NONE:
    default:
        printf(" Can't start. Invalid tounrnament type.\n");
        break;
    }
    Tour_DrawPairs();
    Tour_FindNextMatch();
    VB_Tournament_DisplayState();
}

/* Printed the state of the tournament. Only the empty loops are left, and the warning of
   Tour_CheckNextMatch(). (prototype name) */
void VB_Tournament_DisplayState(void) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
    u8 i;

    if (!gCurrentProfile.hasTour) {
        return;
    }
    switch (tournament->type) {
    case TOURNAMENT_NONE:
        break;

    case TOURNAMENT_KNOCKOUT:
        for (i = 0; i < tournament->numPairs; i++) {
        }
        break;

    case TOURNAMENT_LEAGUE:
        for (i = 0; i < tournament->numPairs; i++) {
        }
        break;

    case TOURNAMENT_GROUPS:
    case TOURNAMENT_GROUPS_SEMIS:
        for (i = 0; i < tournament->numPairs; i++) {
        }
        break;

    case TOURNAMENT_ONE_OFF:
        break;
    }
    Tour_CheckNextMatch();
}

/* Draws the other pairs by lot, from the characters that are always open. */
static void Tour_DrawPairs(void) {
    int characters[2 * TOURNAMENT_PAIRS];
    u32 count = 0;
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
    s16 first;
    s16 second;
    u8 i;

    for (i = 0; i < OPEN_CHARACTERS; i++) {
        if (i != tournament->pairs[0].players[0].character
            && i != tournament->pairs[0].players[1].character) {
            characters[count++] = i;
        }
    }
    switch (tournament->type) {
    case TOURNAMENT_KNOCKOUT:
    case TOURNAMENT_LEAGUE:
    case TOURNAMENT_GROUPS:
    case TOURNAMENT_GROUPS_SEMIS:
        for (i = 1; i < tournament->numPairs; i++) {
            if (count >= 2) {
                first = Random_GetUnsignedRange(0, count - 1);
                second = Random_GetUnsignedRange(0, count - 1);
                while (first == second) {
                    second = (second + 1) % count;
                }
                tournament->pairs[i].players[0].character = characters[first];
                tournament->pairs[i].players[1].character = characters[second];
                tournament->pairs[i].players[0].outfit = 0;
                tournament->pairs[i].players[1].outfit = 1;
                if (second != count - 1) {
                    count--;
                    characters[first] = characters[count];
                    count--;
                    characters[second] = characters[count];
                } else {
                    count -= 2;
                    characters[first] = characters[count];
                }
            } else {
                // Nobody is left to draw.
                // RULE-EXCEPTION: R30, here the two are the characters, not places in `characters`: the bytes
                // keep the -1 in the register of `second`
                first = second = -1;
                tournament->pairs[i].players[0].character = first;
                tournament->pairs[i].players[1].character = second;
                tournament->pairs[i].players[0].outfit = 0;
                tournament->pairs[i].players[1].outfit = 1;
            }
        }
        break;

    case TOURNAMENT_ONE_OFF:
        first = Random_GetUnsignedRange(0, count - 1);
        second = Random_GetUnsignedRange(0, count - 1);
        while (first == second) {
            second = (second + 1) % count;
        }
        tournament->pairs[1].players[0].character = characters[first];
        tournament->pairs[1].players[1].character = characters[second];
        tournament->pairs[1].players[0].outfit = 0;
        tournament->pairs[1].players[1].outfit = 1;
        break;

    case TOURNAMENT_NONE:
    default:
        printf(" No current tournament!\n");
        break;
    }
    Tour_CheckNextMatch();
}

/* Warns when nobody has been chosen for the player to meet. */
static void Tour_CheckNextMatch(void) {
    if (gCurrentProfile.hasTour) {
        if (g_setup.tournaments[g_setup.tournament].opponent == -1) {
            printf("No next match\n");
        }
    }
}

// What the player unlocks with a place that wins
static inline void League_Unlock(const sLeague *league, u32 place) {
    u32 difficulty = gCurrentProfile.tourDifficulty;

    if (place == 1) {
        Profile_SetUnlocked(league->firstUnlocks[difficulty], TRUE);
    }
    Profile_SetUnlocked(league->unlocks[difficulty], TRUE);
}

/* Finds whom the player meets next, or how the tournament ended. */
void Tour_FindNextMatch(void) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
    u32 difficulty = gCurrentProfile.tourDifficulty;
    u32 place = 0;
    int next = -1;
    u32 isWon = FALSE;
    u32 i;

    if (!gCurrentProfile.hasTour) {
        return;
    }
    switch (tournament->type) {
    case TOURNAMENT_NONE:
        break;

    case TOURNAMENT_KNOCKOUT:
        if (tournament->u.knockout.lostIn[0] == 0) {
            for (i = 1; i < tournament->numPairs; i++) {
                if (tournament->u.knockout.lostIn[i] == 0) {
                    next = i;
                    break;
                }
            }
            isWon = next == -1;
        }
        break;

    case TOURNAMENT_LEAGUE:
        if (tournament->u.league.round == tournament->u.league.numRounds) {
            u32 ownPlace = 1;

            for (i = 1; i < tournament->numPairs; i++) {
                if (League_IsAhead(i, 0)) {
                    ownPlace++;
                }
            }
            isWon = FALSE;
            if (ownPlace <= tournament->u.league.places[difficulty]) {
                isWon = TRUE;
                place = ownPlace;
                League_Unlock(&tournament->u.league, place);
            }
        } else {
            int needed = 0;                 // the wins that the player must have by now to become the first
            u32 pair;

            next = tournament->u.league.opponents[0][tournament->u.league.round];
            for (pair = 0; pair < tournament->numPairs; pair++) {
                if (tournament->u.league.standings[pair].wins > needed) {
                    needed = tournament->u.league.standings[pair].wins;
                }
            }
            // as many as the best pair has, less the rounds that are left
            needed += tournament->u.league.round;
            needed -= tournament->u.league.numRounds;
            if (tournament->u.league.standings[0].wins < needed) {
                next = -1;                  // the player cannot be the first one any more
                isWon = FALSE;
            }
        }
        break;

    case TOURNAMENT_GROUPS:
        if (tournament->u.league.round == tournament->u.league.numRounds) {
            u8 first[2] = { 0, 4 };

            for (i = 1; i < 4; i++) {
                if (!League_IsAhead(first[0], i)) {
                    first[0] = i;
                }
                if (!League_IsAhead(first[1], i + 4)) {
                    first[1] = i + 4;
                }
            }
            tournament->u.league.finalists[0] = first[0];
            tournament->u.league.finalists[1] = first[1];
            if (first[0] == 0) {
                next = first[1];
                Profile_SetUnlocked(tournament->u.league.unlocks[gCurrentProfile.tourDifficulty], TRUE);
            } else {
                next = -1;
                isWon = FALSE;
            }
        } else if (tournament->u.league.round > tournament->u.league.numRounds) {
            next = -1;
            if (g_match.winner == 0) {
                place = 1;
                Profile_SetUnlocked(tournament->u.league.firstUnlocks[gCurrentProfile.tourDifficulty], TRUE);
            } else {
                place = 2;
            }
            isWon = place <= tournament->u.league.places[gCurrentProfile.tourDifficulty];
        } else {
            next = tournament->u.league.opponents[0][tournament->u.league.round];
        }
        break;

    case TOURNAMENT_GROUPS_SEMIS:
        if (tournament->u.league.round == tournament->u.league.numRounds) {
            u8 first[2] = { 0, 4 };
            u8 second[2];
            u32 j;

            for (i = 1; i < 4; i++) {
                if (!League_IsAhead(first[0], i)) {
                    first[0] = i;
                }
                if (!League_IsAhead(first[1], i + 4)) {
                    first[1] = i + 4;
                }
            }
            second[0] = (first[0] + 1) % 4;
            second[1] = (first[1] + 1) % 4 + 4;
            for (i = 0; i < 4; i++) {
                for (j = 0; j < 2; j++) {
                    if (i != first[0] && !League_IsAhead(second[0], i)) {
                        second[0] = i;
                    }
                    if (i + 4 != first[1] && !League_IsAhead(second[1], i + 4)) {
                        second[1] = i + 4;
                    }
                }
            }
            tournament->u.league.semifinalists[0] = first[0];
            tournament->u.league.semifinalists[1] = second[1];
            tournament->u.league.semifinalists[2] = first[1];
            tournament->u.league.semifinalists[3] = second[0];
            if (first[0] == 0) {
                next = second[1];
                Profile_SetUnlocked(tournament->u.league.unlocks[gCurrentProfile.tourDifficulty], TRUE);
            } else if (second[0] == 0) {
                next = first[1];
                Profile_SetUnlocked(tournament->u.league.unlocks[gCurrentProfile.tourDifficulty], TRUE);
            } else {
                next = -1;
                isWon = FALSE;
            }
        } else if (tournament->u.league.round == tournament->u.league.numRounds + 1) {
            if (tournament->u.league.semifinalists[0] == 0) {
                tournament->u.league.finalists[0] = tournament->u.league.semifinalists[0];
                tournament->u.league.finalists[1] = tournament->u.league.semifinalists[2];
                next = tournament->u.league.finalists[0];           // BUG: this is the player's own pair
            } else {
                tournament->u.league.finalists[0] = tournament->u.league.semifinalists[2];
                tournament->u.league.finalists[1] = tournament->u.league.semifinalists[1];
                next = tournament->u.league.finalists[1];
            }
            if (g_match.winner) {
                next = -1;
                isWon = FALSE;
            }
        } else if (tournament->u.league.round > tournament->u.league.numRounds) {
            Profile_SetUnlocked(tournament->u.league.firstUnlocks[gCurrentProfile.tourDifficulty], TRUE);
            next = -1;
            isWon = g_match.winner == 0;
        } else {
            next = tournament->u.league.opponents[0][tournament->u.league.round];
        }
        break;

    case TOURNAMENT_ONE_OFF:
        if (tournament->u.oneOff.isPlayed) {
            next = -1;
            isWon = tournament->u.oneOff.isWon;
        } else {
            next = 1;
        }
        break;
    }
    if (next != -1) {
        tournament->opponent = next;
        g_setup.tourResult = TOUR_NEXT_MATCH;
    } else {
        if (isWon) {
            Tour_WinTournament(place);
        } else {
            g_setup.tourResult = TOUR_TOURNAMENT_LOST;
        }
        gCurrentProfile.hasTour = FALSE;
    }
}

/* Takes the result of the match of the player, and plays those of the others. */
void Tour_EndMatch(int isWon, int points, int opponentPoints) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
    u32 waiting = 0;
    int isWaiting;
    u32 i;

    if (!gCurrentProfile.hasTour) {
        return;
    }
    switch (tournament->type) {
    case TOURNAMENT_NONE:
        break;

    case TOURNAMENT_KNOCKOUT:
        tournament->u.knockout.round++;
        if (isWon) {
            tournament->u.knockout.lostIn[tournament->opponent] = tournament->u.knockout.round;
            Profile_SetUnlocked(
                tournament->u.knockout.unlocks[gCurrentProfile.tourDifficulty]
                                              [tournament->u.knockout.round - 1],
                TRUE);
        } else {
            tournament->u.knockout.lostIn[0] = tournament->u.knockout.round;
        }
        isWaiting = FALSE;
        for (i = 1; i < tournament->numPairs; i++) {
            if (i != tournament->opponent && tournament->u.knockout.lostIn[i] == 0) {
                if (!isWaiting) {
                    isWaiting = TRUE;
                    waiting = i;
                } else {
                    isWaiting = FALSE;
                    if (tournament->pairs[i].players[0].character == -1) {
                        tournament->u.knockout.lostIn[i] = tournament->u.knockout.round;
                    } else if (tournament->pairs[waiting].players[0].character == -1) {
                        tournament->u.knockout.lostIn[waiting] = tournament->u.knockout.round;
                    } else if (Random_GetBool() == TRUE) {
                        tournament->u.knockout.lostIn[waiting] = tournament->u.knockout.round;
                    } else {
                        tournament->u.knockout.lostIn[i] = tournament->u.knockout.round;
                    }
                }
            }
        }
        break;

    case TOURNAMENT_LEAGUE:
        League_PlayRound(isWon, points, opponentPoints);
        League_Sort(0, 5);
        break;

    case TOURNAMENT_GROUPS:
        if (tournament->u.league.round < tournament->u.league.numRounds) {
            League_PlayRound(isWon, points, opponentPoints);
            League_Sort(0, 3);
            League_Sort(4, 7);
        } else {
            tournament->u.league.round++;
            // sic: also when the final is lost
            Profile_SetUnlocked(tournament->u.league.firstUnlocks[gCurrentProfile.tourDifficulty], TRUE);
        }
        break;

    case TOURNAMENT_GROUPS_SEMIS:
        if (tournament->u.league.round < tournament->u.league.numRounds) {
            League_PlayRound(isWon, points, opponentPoints);
            League_Sort(0, 3);
            League_Sort(4, 7);
        } else {
            tournament->u.league.round++;
            if (tournament->u.league.round == tournament->u.league.numRounds) {         // sic: it never is
                Profile_SetUnlocked(tournament->u.league.firstUnlocks[gCurrentProfile.tourDifficulty], TRUE);
            }
        }
        break;

    case TOURNAMENT_ONE_OFF:
        tournament->u.oneOff.isPlayed = TRUE;
        tournament->u.oneOff.isWon = isWon;
        if (isWon) {
            Profile_SetUnlocked(tournament->u.oneOff.unlocks[gCurrentProfile.tourDifficulty], TRUE);
        }
        break;
    }
}

/* Sorts the ranking from one place to another, both included. */
static void League_Sort(u8 first, u8 last) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
    int isSorted;
    u8 i;

    do {
        isSorted = TRUE;
        for (i = first; i < last; i++) {
            if (!League_IsAhead(tournament->u.league.ranking[i], tournament->u.league.ranking[i + 1])) {
                u8 pair = tournament->u.league.ranking[i];

                tournament->u.league.ranking[i] = tournament->u.league.ranking[i + 1];
                tournament->u.league.ranking[i + 1] = pair;
                isSorted = FALSE;
            }
        }
    } while (!isSorted);
}

/* Adds a match to the standings of the two pairs. */
static void League_AddResult(u32 pair1, u32 pair2, int isWon, int points1, int points2) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];

    if (isWon) {
        tournament->u.league.standings[pair1].wins++;
    } else {
        tournament->u.league.standings[pair2].wins++;
    }
    tournament->u.league.standings[pair1].played++;
    tournament->u.league.standings[pair2].played++;
    tournament->u.league.standings[pair1].difference += points1 - points2;
    tournament->u.league.standings[pair2].difference += points2 - points1;
}

/* Plays a round: the player's match is given, and the others are drawn by lot. Goes on while he has none. */
static void League_PlayRound(int isWon, int points1, int points2) {
    sTournament *tournament = &g_setup.tournaments[g_setup.tournament];
    u32 round = tournament->u.league.round;
    u32 opponent = tournament->opponent;
    u32 i;

    if (opponent != -1) {
        League_AddResult(0, opponent, isWon, points1, points2);
        tournament->u.league.opponents[tournament->opponent][round] = -1;
        tournament->u.league.opponents[0][round] = -1;
    }
    for (i = 0; i < tournament->numPairs; i++) {
        if (tournament->u.league.opponents[i][round] != -1) {
            int other = tournament->u.league.opponents[i][round];
            u32 ownPoints = Random_GetUnsignedRange(4, tournament->sets[gCurrentProfile.tourDifficulty] * 15);
            u32 otherPoints = Random_GetUnsignedRange(4,
                                                      tournament->sets[gCurrentProfile.tourDifficulty] * 15);

            // equal: less than a point apart
            if (ownPoints < otherPoints + 1 && otherPoints < ownPoints + 1) {
                if (Random_GetUnsignedRange(0, 10) > 5) {
                    ownPoints += 2;
                } else {
                    otherPoints += 2;
                }
            }
            if (tournament->pairs[i].players[0].character == -1) {
                ownPoints = 0;
                otherPoints = 15;
            }
            if (tournament->pairs[other].players[0].character == -1) {
                ownPoints = 15;
                otherPoints = 0;
            }
            League_AddResult(i, other, ownPoints > otherPoints, ownPoints, otherPoints);
            tournament->u.league.opponents[i][round] = -1;
            tournament->u.league.opponents[other][round] = -1;
        }
    }
    tournament->u.league.round++;
    if (tournament->u.league.round < tournament->u.league.numRounds
        && tournament->u.league.opponents[0][tournament->u.league.round] == -1) {
        League_PlayRound(FALSE, 0, 0);
    }
}

/* Is the first pair above the second one? */
static int League_IsAhead(u8 pair1, u8 pair2) {
    sLeague *league = &g_setup.tournaments[g_setup.tournament].u.league;

    if (league->standings[pair1].wins > league->standings[pair2].wins) {
        return TRUE;
    }
    if (league->standings[pair1].wins < league->standings[pair2].wins) {
        return FALSE;
    }
    if (league->standings[pair1].played < league->standings[pair2].played) {
        return TRUE;
    }
    if (league->standings[pair1].played > league->standings[pair2].played) {
        return FALSE;
    }
    if (league->standings[pair1].difference > league->standings[pair2].difference) {
        return TRUE;
    }
    if (league->standings[pair1].difference < league->standings[pair2].difference) {
        return FALSE;
    }
    return pair1 < pair2;
}

/* Works out who meets whom in each round: all but the first pair go round a table. */
static void League_DrawRounds(u8 numPairs, int isDouble, sLeague *league) {
    u8 table[TOURNAMENT_ROUNDS];
    u8 count;                               // an even number: the last one may be nobody
    u8 i;
    u8 j;

    if (numPairs % 2 == 1) {
        league->numRounds = numPairs;
        count = numPairs + 1;
    } else {
        league->numRounds = numPairs - 1;
        count = numPairs;
    }
    for (i = 0; i < count; i++) {
        table[i] = i;
    }
    for (i = 0; i < league->numRounds; i++) {
        for (j = 1; j < count; j++) {
            table[j - 1] = table[j];
        }
        table[count - 1] = table[0];
        table[0] = 0;
        for (j = 0; j < count / 2; j++) {
            if (table[j] == numPairs) {
                league->opponents[table[count - j - 1]][i] = -1;
            } else if (table[count - j - 1] == numPairs) {
                league->opponents[table[j]][i] = -1;
            } else {
                league->opponents[table[j]][i] = table[count - j - 1];
                league->opponents[table[count - j - 1]][i] = table[j];
            }
        }
    }
    if (isDouble) {
        for (i = 0; i < league->numRounds; i++) {
            for (j = 0; j < count; j++) {
                league->opponents[j][i + league->numRounds] = league->opponents[j][i];
            }
        }
        league->numRounds *= 2;
    }
}

// How much better the opponents become along the tour, for the difficulty
static inline u8 Tour_GetSkillRange(void) {
    return g_tourSkills[gCurrentProfile.tourDifficulty].last
           - g_tourSkills[gCurrentProfile.tourDifficulty].first;
}

// `skill` is from 0, for the weakest ones of the tour, to 1
static inline void Tour_UseSkill(f32 skill, u8 range) {
    g_game.aiSkill = (u8)(g_tourSkills[gCurrentProfile.tourDifficulty].first + (int)(range * skill));
}

// The opponents of a tournament get better from its first match to the last one
static inline void Tour_SetSkill(const sTournament *tournament, int numMatches, int match) {
    f32 skill = tournament->lastSkill - tournament->firstSkill;
    u8 range = Tour_GetSkillRange();

    if (numMatches >= 2) {
        skill /= numMatches - 1;
        skill *= match;
    }
    skill += tournament->firstSkill;
    skill *= 0.01f;
    Tour_UseSkill(skill, range);
}

// The opponents of a league get better from one round to the next, and in the matches that come after it
static inline void League_SetSkill(const sTournament *tournament, int numFinals, int round) {
    f32 skill = tournament->lastSkill - tournament->firstSkill;
    u8 range = Tour_GetSkillRange();

    if (tournament->u.league.numRounds + numFinals >= 2) {
        skill /= tournament->u.league.numRounds + numFinals - 1;
        skill *= round;
    }
    skill += tournament->firstSkill;
    skill *= 0.01f;
    Tour_UseSkill(skill, range);
}

/* Loads the next match, and starts it. */
void Tour_StartMatch(void) {
    sTournament *tournament = &g_setup.tournaments[gCurrentProfile.tournament];
    sSetupPlayer *players = g_setup.players;
    int opponent = tournament->opponent;
    u32 trophy;
    u32 i;

    switch (tournament->type) {
    case TOURNAMENT_NONE:
        break;

    case TOURNAMENT_KNOCKOUT:
        Tour_SetSkill(tournament, 3, tournament->u.knockout.round);
        break;

    case TOURNAMENT_LEAGUE:
        League_SetSkill(tournament, 0, tournament->u.league.round);
        break;

    case TOURNAMENT_GROUPS:
        League_SetSkill(tournament, 1, tournament->u.league.round);
        break;

    case TOURNAMENT_GROUPS_SEMIS:
        League_SetSkill(tournament, 2, tournament->u.league.round);
        break;

    case TOURNAMENT_ONE_OFF:
        Tour_SetSkill(tournament, 1, 0);
        break;
    }
    Rdr_BlockUntilIdle();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    Cameras_ForgetPrevious();
    Setup_ChooseBall();
    players[0].character = tournament->pairs[0].players[0].character;
    players[1].character = tournament->pairs[0].players[1].character;
    players[2].character = tournament->pairs[opponent].players[0].character;
    players[3].character = tournament->pairs[opponent].players[1].character;
    g_ballsToLoad[0] = g_ballNames[g_setup.ball];
    g_ballsToLoad[1] = NULL;
    g_playersToLoad[0] = g_playerNames[players[0].character];
    g_playersToLoad[1] = g_playerNames[players[1].character];
    g_playersToLoad[2] = g_playerNames[players[2].character];
    g_playersToLoad[3] = g_playerNames[players[3].character];
    g_outfitsToLoad[0] = tournament->pairs[0].players[0].outfit;
    g_outfitsToLoad[1] = tournament->pairs[0].players[1].outfit;
    g_outfitsToLoad[2] = tournament->pairs[opponent].players[0].outfit;
    g_outfitsToLoad[3] = tournament->pairs[opponent].players[1].outfit;
    g_players[0].accessories = tournament->pairs[0].players[0].accessories;
    g_players[1].accessories = tournament->pairs[0].players[1].accessories;
    // sic: not those of the opponent
    g_players[2].accessories = tournament->pairs[1].players[0].accessories;
    g_players[3].accessories = tournament->pairs[1].players[1].accessories;
    g_setup.umpire = Random_GetUnsignedRange(0, NUM_UMPIRES - 1);
    g_umpireToLoad = g_umpireNames[g_setup.umpire];
    Umpire_SetPresent();
    Snd_StopAll();
    Snd_Update(TRUE);
    g_setup.levelArchive = tournament->level;
    Sound_Load(g_setup.levelArchive, SOUND_LOAD_ALL);
    trophy = (g_setup.tournament + gCurrentProfile.tourDifficulty) % NUM_TROPHIES;
    LoadScreen_Set(LOAD_SCREEN_NAMES);
    LoadScreen_SetCharacters(g_setup.players[0].character, g_setup.players[1].character,
                             g_setup.players[2].character, g_setup.players[3].character);
    VB_Res_LoadFiles(g_levelNames[g_setup.levelArchive], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad,
                     g_umpireToLoad, NULL, g_trophyNames[trophy], 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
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
    g_players[0].flags &= ~PLAYER_COMPUTER;
    if (gCurrentProfile.players[1].isComputer) {
        g_players[1].flags |= PLAYER_COMPUTER;
    } else {
        g_players[1].flags &= ~PLAYER_COMPUTER;
    }
    for (i = 2; i < MAX_PLAYERS; i++) {
        g_players[i].flags |= PLAYER_COMPUTER;
    }
    g_match.unkE4 = FALSE;
    g_match.numSets = tournament->sets[gCurrentProfile.tourDifficulty];
    for (i = 0; i < g_match.numSets; i++) {
        g_match.pointsToWin[i] = 15;
    }
    Player_SetPad(0, gCurrentProfile.players[0].padNum);
    Player_SetPad(1, gCurrentProfile.players[1].padNum);
    PauseMenu_AllowRestart(TRUE);
    VB_Game_StoreState(&g_snapshot);
    VB_Game_SetMode(GAME_MATCH);
}

/* How many of the things that a tournament unlocks are still locked. -1 is for the whole tour. */
int Tour_CountLocked(int difficulty, int index) {
    int count = 0;
    u32 i;

    if (index == -1) {
        for (i = 0; i < SETUP_NUM_TOURNAMENTS; i++) {
            count += Tour_CountLocked(difficulty, i);
        }
        for (i = 0; i < NUM_GROUPS; i++) {  // sic: not those of the whole tour
            count += Tour_CountLockedOfGroup(difficulty, i);
        }
    } else {
        sTournament *tournament = &g_setup.tournaments[index];

        switch (tournament->type) {
        case TOURNAMENT_NONE:
            break;

        case TOURNAMENT_KNOCKOUT:
            if (!Profile_IsUnlocked(tournament->u.knockout.unlocks[difficulty][0])) {
                count++;
            }
            if (!Profile_IsUnlocked(tournament->u.knockout.unlocks[difficulty][1])) {
                count++;
            }
            if (!Profile_IsUnlocked(tournament->u.knockout.unlocks[difficulty][2])) {
                count++;
            }
            break;

        case TOURNAMENT_LEAGUE:
        case TOURNAMENT_GROUPS:
        case TOURNAMENT_GROUPS_SEMIS:
            if (!Profile_IsUnlocked(tournament->u.league.firstUnlocks[difficulty])) {
                count++;
            }
            if (!Profile_IsUnlocked(tournament->u.league.unlocks[difficulty])) {
                count++;
            }
            break;

        case TOURNAMENT_ONE_OFF:
            if (!Profile_IsUnlocked(tournament->u.oneOff.unlocks[difficulty])) {
                count++;
            }
            break;
        }
    }
    return count;
}

/* Is what a group of tournaments unlocks at a difficulty still locked? 1 or 0. With -1 as the group, the
   number of groups for which it is. */
static int Tour_CountLockedOfGroup(int difficulty, int group) {
    int count = 0;
    u32 i;

    if (group == -1) {
        for (i = 0; i < NUM_GROUPS; i++) {
            count += Tour_CountLockedOfGroup(difficulty, i);
        }
    } else {
        if (!Profile_IsUnlocked(s_groupUnlocks[group][difficulty - 1])) {
            count++;
        }
    }
    return count;
}

/*
 * Builds the menus of text of the tour, by hand, as Arcade_CreateMenus() does.
 * Returns the first one. Nobody calls it.
 */
sIgMenu *Tour_CreateMenus(void) {
    static sIgMenu menus[NUM_TOUR_MENUS];
    static sIgItem items[NUM_TOUR_ITEMS];
    static sIgMenu *targets[14];            // for IG_ITEM_MENU. The first one is not used
    static sIgActionAndMenu pairs[9];       // for IG_ITEM_ACTION_AND_MENU
    static u16 actions[8];                  // for IG_ITEM_ACTION
    int i;

    gTournament_menu_Results = &menus[9];
    gTournament_menu_Failure = &menus[10];
    gTournament_menu_Update = &menus[11];
    gTournament_menu_Congratulations = &menus[12];
    gTournament_menu_Main = &menus[2];
    gTournament_menu_TSelect = &menus[6];
    gTournament_menu_T1 = &menus[7];

    for (i = 0; i < NUM_TOUR_ITEMS; i++) {
        items[i].isEnabled = TRUE;
    }

    menus[0].title = 527;
    menus[0].isNested = TRUE;
    menus[0].numItems = 1;
    menus[0].items = &items[0];
    menus[0].startItem = &items[0];
    items[0].kind = IG_ITEM_ACTION_AND_MENU;
    items[0].data = &pairs[0];
    items[0].text = 508;
    pairs[0].menu = &menus[1];
    pairs[0].action = IG_ACTION_EXHIBITION + 1;

    menus[1].title = 528;
    menus[1].isNested = TRUE;
    menus[1].numItems = 2;
    menus[1].items = &items[1];
    menus[1].startItem = &items[1];
    items[1].kind = IG_ITEM_ACTION_AND_MENU;
    items[1].data = &pairs[1];
    items[1].text = 489;
    pairs[1].menu = &menus[2];
    pairs[1].action = IG_ACTION_FIRST_CHARACTER;
    items[2].kind = IG_ITEM_ACTION_AND_MENU;
    items[2].data = &pairs[2];
    items[2].text = 490;
    pairs[2].menu = &menus[2];
    pairs[2].action = IG_ACTION_FIRST_CHARACTER + 1;

    menus[2].title = 529;
    menus[2].isNested = TRUE;
    menus[2].numItems = 10;
    menus[2].items = &items[3];
    menus[2].startItem = &items[30];
    items[3].kind = IG_ITEM_MENU;
    items[3].data = &targets[1];
    items[3].text = 530;
    targets[1] = &menus[3];
    items[4].kind = IG_ITEM_MENU;
    items[4].data = &targets[2];
    items[4].text = 531;
    targets[2] = &menus[4];
    items[5].kind = IG_ITEM_MENU;
    items[5].data = &targets[3];
    items[5].text = 532;
    targets[3] = &menus[5];
    items[6].kind = IG_ITEM_ACTION;
    items[6].data = &actions[0];
    items[6].text = 533;
    actions[0] = IG_ACTION_NONE;
    items[7].kind = IG_ITEM_MENU;
    items[7].data = &targets[4];
    items[7].text = 526;
    targets[4] = gpMainMenu;
    items[8].kind = IG_ITEM_ACTION_AND_MENU;
    items[8].data = &pairs[3];
    items[8].text = 541;
    pairs[3].menu = &menus[6];
    pairs[3].action = 141;
    items[9].kind = IG_ITEM_ACTION_AND_MENU;
    items[9].data = &pairs[4];
    items[9].text = 542;
    pairs[4].menu = &menus[6];
    pairs[4].action = 142;
    items[10].kind = IG_ITEM_ACTION_AND_MENU;
    items[10].data = &pairs[5];
    items[10].text = 543;
    pairs[5].menu = &menus[6];
    pairs[5].action = 143;
    items[11].kind = IG_ITEM_ACTION_AND_MENU;
    items[11].data = &pairs[6];
    items[11].text = 544;
    pairs[6].menu = &menus[6];
    pairs[6].action = 144;
    items[12].kind = IG_ITEM_ACTION_AND_MENU;
    items[12].data = &pairs[7];
    items[12].text = 545;
    pairs[7].menu = &menus[6];
    pairs[7].action = 145;

    menus[3].title = 530;
    menus[3].isNested = TRUE;
    menus[3].numItems = 1;
    menus[3].items = &items[13];
    menus[3].startItem = &items[30];
    items[13].kind = IG_ITEM_MENU;
    items[13].data = &targets[5];
    items[13].text = 513;
    targets[5] = &menus[2];

    menus[4].title = 531;
    menus[4].isNested = TRUE;
    menus[4].numItems = 1;
    menus[4].items = &items[14];
    menus[4].startItem = &items[30];
    items[14].kind = IG_ITEM_MENU;
    items[14].data = &targets[6];
    items[14].text = 513;
    targets[6] = &menus[2];

    menus[5].title = 532;
    menus[5].isNested = TRUE;
    menus[5].numItems = 1;
    menus[5].items = &items[15];
    menus[5].startItem = &items[30];
    items[15].kind = IG_ITEM_MENU;
    items[15].data = &targets[7];
    items[15].text = 513;
    targets[7] = &menus[2];

    menus[6].title = 534;
    menus[6].isNested = TRUE;
    menus[6].numItems = 2;
    menus[6].items = &items[16];
    menus[6].startItem = &items[30];
    items[16].kind = IG_ITEM_MENU;
    items[16].data = &targets[8];
    items[16].text = 517;
    targets[8] = &menus[2];
    items[17].kind = IG_ITEM_MENU;
    items[17].data = &targets[9];
    items[17].text = 516;
    targets[9] = &menus[7];

    menus[7].title = 535;
    menus[7].isNested = FALSE;
    menus[7].numItems = 1;
    menus[7].items = &items[18];
    menus[7].startItem = &items[18];
    items[18].kind = IG_ITEM_MENU;
    items[18].data = &targets[10];
    items[18].text = 513;
    targets[10] = &menus[8];

    menus[8].title = 536;
    menus[8].isNested = TRUE;
    menus[8].numItems = 3;
    menus[8].items = &items[19];
    menus[8].startItem = &items[19];
    items[19].kind = IG_ITEM_ACTION;
    items[19].data = &actions[1];
    items[19].text = 513;
    actions[1] = IG_ACTION_TOUR_START;
    items[20].kind = IG_ITEM_ACTION;
    items[20].data = &actions[2];
    items[20].text = 557;
    actions[2] = 147;
    items[21].kind = IG_ITEM_ACTION;
    items[21].data = &actions[3];
    items[21].text = 558;
    actions[3] = 148;

    menus[9].title = 537;
    menus[9].isNested = TRUE;
    menus[9].numItems = 1;
    menus[9].items = &items[22];
    menus[9].startItem = &items[22];
    items[22].kind = IG_ITEM_ACTION;
    items[22].data = &actions[4];
    items[22].text = 513;
    actions[4] = IG_ACTION_TOUR_NEXT;

    menus[10].title = 538;
    menus[10].isNested = TRUE;
    menus[10].numItems = 2;
    menus[10].items = &items[23];
    menus[10].startItem = &items[24];
    items[23].kind = IG_ITEM_ACTION_AND_MENU;
    items[23].data = &pairs[8];
    items[23].text = 516;
    pairs[8].menu = &menus[7];
    pairs[8].action = 146;
    items[24].kind = IG_ITEM_MENU;
    items[24].data = &targets[11];
    items[24].text = 517;
    targets[11] = &menus[2];

    menus[11].title = 539;
    menus[11].isNested = TRUE;
    menus[11].numItems = 1;
    menus[11].items = &items[25];
    menus[11].startItem = &items[25];
    items[25].kind = IG_ITEM_MENU;
    items[25].data = &targets[12];
    items[25].text = 513;
    targets[12] = &menus[7];

    menus[12].title = 540;
    menus[12].isNested = TRUE;
    menus[12].numItems = 1;
    menus[12].items = &items[26];
    menus[12].startItem = &items[26];
    items[26].kind = IG_ITEM_MENU;
    items[26].data = &targets[11];
    items[26].text = 513;

    menus[13].title = 559;
    menus[13].isNested = TRUE;
    menus[13].numItems = 3;
    menus[13].items = &items[27];
    menus[13].startItem = &items[29];
    items[27].kind = IG_ITEM_ACTION;
    items[27].data = &actions[5];
    items[27].text = 560;
    actions[5] = IG_ACTION_NONE;
    items[28].kind = IG_ITEM_ACTION;
    items[28].data = &actions[6];
    items[28].text = 561;
    actions[6] = IG_ACTION_NONE;
    items[29].kind = IG_ITEM_ACTION;
    items[29].data = &actions[7];
    items[29].text = 562;
    actions[7] = IG_ACTION_BACK;
    items[30].kind = IG_ITEM_MENU;
    items[30].data = &targets[13];
    targets[13] = &menus[13];

    return menus;
}
