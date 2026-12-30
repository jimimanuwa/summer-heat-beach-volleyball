// cheat.c -- cheat codes: words of five letters that unlock things, or that change the game
//
// Every name is invented, but for the words. A letter is the number that the menus give it: 0 for a space,
// 1 to 26 for A to Z, and 27 to 36 for the digits.

#include "ball.h"
#include "cheat.h"
#include "game.h"
#include "profile.h"
#include "setup.h"
#include "snd.h"
#include "tour.h"

#define WORD_SIZE           5
#define FE_SOUND_BANK       1               // the sounds of the front end: see fefuncs.c
#define FE_SOUND_CHEAT      37              // of FE_SOUND_BANK: a cheat did something

// For gFGravity, which is a force: 0.26 is the mass of a ball, and GAME_GRAVITY its real weight. CHEAT_ZIPPY
// takes the acceleration for the force, and the balls fall with 3.8 times as much
#define GRAVITY             -9.8f
#define GAME_GRAVITY        (GRAVITY * 0.26f)
#define SPACE_GRAVITY       (GRAVITY * 0.065f)

typedef struct {
    u8  word[8];                            // of WORD_SIZE letters; the next byte ends the table
    int (*function)(u32 arg);               // returns whether it did something
    u32 arg;
} sCheat;

// What Cheat_Unlock() takes
enum {
    UNLOCK_ALL_CHARACTERS,
    UNLOCK_ALL_LOCATIONS,
    UNLOCK_ALL_MINI_GAMES,
    UNLOCK_ALL_MUSIC_VIDEOS,
    UNLOCK_ALL_GAME_VIDEOS,
    UNLOCK_ALL_ACCESSORIES,
    UNLOCK_ALL_OUTFITS,
    UNLOCK_ALL_HOUSE,
    UNLOCK_ALL_DIFFICULTIES
};

static int Cheat_Unlock(u32 kind);
static int Cheat_Toggle(u32 cheat);

static sCheat cheats[] = {
    { { 16, 5, 5, 16, 19 }, Cheat_Unlock, UNLOCK_ALL_CHARACTERS },          // PEEPS
    { { 35, 27, 4, 1, 25 }, Cheat_Unlock, UNLOCK_ALL_LOCATIONS },           // 80DAY
    { { 13, 1, 10, 15, 18 }, Cheat_Unlock, UNLOCK_ALL_MINI_GAMES },         // MAJOR
    { { 13, 21, 19, 1, 11 }, Cheat_Unlock, UNLOCK_ALL_MUSIC_VIDEOS },       // MUSAK
    { { 7, 1, 13, 15, 14 }, Cheat_Unlock, UNLOCK_ALL_GAME_VIDEOS },         // GAMON
    { { 23, 5, 18, 9, 20 }, Cheat_Unlock, UNLOCK_ALL_ACCESSORIES },         // WERIT
    { { 7, 18, 5, 5, 4 }, Cheat_Unlock, UNLOCK_ALL_OUTFITS },               // GREED
    { { 13, 25, 16, 1, 4 }, Cheat_Unlock, UNLOCK_ALL_HOUSE },               // MYPAD
    { { 3, 8, 1, 13, 16 }, Cheat_Unlock, UNLOCK_ALL_DIFFICULTIES },         // CHAMP
    { { 14, 1, 9, 12, 19 }, Cheat_Toggle, CHEAT_NAILS },                    // NAILS
    { { 23, 8, 9, 14, 5 }, Cheat_Toggle, CHEAT_WHINE },                     // WHINE
    { { 8, 15, 20, 0, 28 }, Cheat_Toggle, CHEAT_HOT },                      // HOT 1
    { { 7, 15, 12, 5, 13 }, Cheat_Toggle, CHEAT_GOLEM },                    // GOLEM
    { { 13, 9, 12, 11, 25 }, Cheat_Toggle, CHEAT_MILKY },                   // MILKY
    { { 19, 16, 1, 3, 5 }, Cheat_Toggle, CHEAT_SPACE },                     // SPACE
    { { 26, 9, 16, 16, 25 }, Cheat_Toggle, CHEAT_ZIPPY },                   // ZIPPY
    { { 5, 24, 15, 19, 26 }, Cheat_Toggle, CHEAT_EXOSZ },                   // EXOSZ
    { { 13, 15, 21, 19, 5 }, Cheat_Toggle, CHEAT_MOUSE },                   // MOUSE
    { { 8, 15, 18, 19, 5 }, Cheat_Toggle, CHEAT_HORSE },                    // HORSE
    { { 8, 1, 12, 5, 14 }, Cheat_Toggle, CHEAT_HALEN },                     // HALEN
    { { 28, 8, 5, 1, 4 }, Cheat_Toggle, CHEAT_1HEAD },                      // 1HEAD
    { { 2, 9, 18, 4, 19 }, Cheat_Toggle, CHEAT_BIRDS },                     // BIRDS
    { { 0, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF }, NULL, 0 }
};

u32 g_cheats = 0;
f32 g_cheatScale = 1.0f;

/* Looks up a word of WORD_SIZE letters, with no 0 needed after them, and runs its cheat. One sound says that
   the cheat did something, another that it had nothing to unlock, and a third that there is no such word. */
void Cheat_Enter(const s8 *word) {
    sCheat *cheat;

    for (cheat = cheats; !cheat->word[WORD_SIZE]; cheat++) {
        int i;

        for (i = WORD_SIZE - 1; i >= 0; i--) {
            if (cheat->word[i] != (u8)word[i]) {
                break;
            }
        }
        if (i == -1) {
            if (cheat->function) {
                if (cheat->function(cheat->arg)) {
                    Snd_PlaySound(FE_SOUND_BANK, FE_SOUND_CHEAT);
                } else {
                    Snd_PlaySound(0, SND_MENU_SELECT);
                }
            }
            return;
        }
    }
    Snd_PlaySound(0, SND_MENU_REFUSE);
}

/* Wins every match of the tour, 30 to 0, until it is over. Returns whether there was a tour. Nothing calls
   it. */
int Cheat_WinTour(void) {
    if (gCurrentProfile.hasTour) {
        do {
            Tour_EndMatch(TRUE, 30, 0);
        } while (gCurrentProfile.hasTour);
        return TRUE;
    }
    return FALSE;
}

/* Unlocks the things of a kind, UNLOCK_ALL_..., and tells the menus. Returns whether gUnlockQueueLength
   counts anything new, and sets it to 0, so that no message shows what it was. That count goes back to 0 at
   MAX_NEW_UNLOCKS: with 16, 32, 48... new things it returns FALSE. */
static int Cheat_Unlock(u32 kind) {
    int i, j;

    switch (kind) {
    case UNLOCK_ALL_CHARACTERS:
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_ABBY, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_JULIANA, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_ROXY, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_TIA, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_BRADLEY, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_MEGAN, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_HAYLEY, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_NICOLE, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_JESSICA, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_LANCE, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_MAX, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_PIERRE, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_PEDRO, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_HANS, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_MANNEQUIN, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_TINA_GOLDING, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_DUMMY_MAN, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_HEPHAESTUS, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_ARTEMIS, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_ENIGMA, TRUE);
        Profile_SetUnlocked(UNLOCK_CHARACTERS + CHARACTER_INCOGNITO, TRUE);
        break;

    case UNLOCK_ALL_LOCATIONS:
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_PIER, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_SILVERSANDS, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_RESORT, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_MARINA, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_THEME_PARK, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_CAMPUS, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_VENICE_BEACH, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_HOTEL_PLAZA, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATION_BOWLS, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATION_MOUNTAIN, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATION_UTOPIA, TRUE);
        Profile_SetUnlocked(UNLOCK_LOCATION_HOUSE, TRUE);
        break;

    case UNLOCK_ALL_MINI_GAMES:
        Profile_SetUnlocked(UNLOCK_NERD_SMASH, TRUE);
        Profile_SetUnlocked(UNLOCK_ICE_COURT, TRUE);
        Profile_SetUnlocked(UNLOCK_BEACH_BOWLS, TRUE);
        break;

    case UNLOCK_ALL_MUSIC_VIDEOS:
        Profile_SetUnlocked(UNLOCK_VIDEO_SUM_41, TRUE);
        Profile_SetUnlocked(UNLOCK_VIDEO_PINK, TRUE);
        Profile_SetUnlocked(UNLOCK_VIDEO_KYLIE_1, TRUE);
        Profile_SetUnlocked(UNLOCK_VIDEO_SPRUNG_MONKEY, TRUE);
        Profile_SetUnlocked(UNLOCK_VIDEO_KYLIE_2, TRUE);
        break;

    case UNLOCK_ALL_GAME_VIDEOS:
        Profile_SetUnlocked(UNLOCK_GAME_VIDEO_VEXX, TRUE);
        Profile_SetUnlocked(UNLOCK_GAME_VIDEO_BURNOUT_2, TRUE);
        Profile_SetUnlocked(UNLOCK_GAME_VIDEO_SPEED_KINGS, TRUE);
        Profile_SetUnlocked(UNLOCK_GAME_VIDEO_ASB_2004, TRUE);
        Profile_SetUnlocked(UNLOCK_GAME_VIDEO_ATV, TRUE);
        Profile_SetUnlocked(UNLOCK_GAME_VIDEO_XGRA, TRUE);
        break;

    case UNLOCK_ALL_ACCESSORIES:
        for (i = 0; i < OPEN_CHARACTERS; i++) {
            for (j = 0; j < 5; j++) {
                Profile_SetUnlocked(UNLOCK_ACCESSORY(i, j), TRUE);
            }
        }
        break;

    case UNLOCK_ALL_OUTFITS:
        for (i = 0; i < OPEN_CHARACTERS; i++) {
            for (j = 0; j < 5; j++) {
                Profile_SetUnlocked(UNLOCK_OUTFIT(i, j), TRUE);
                Profile_SetUnlocked(UNLOCK_OUTFIT(i, 5 + j), TRUE);
            }
        }
        Profile_SetUnlocked(UNLOCK_OUTFIT(CHARACTER_ENIGMA, 0), TRUE);
        Profile_SetUnlocked(UNLOCK_OUTFIT(CHARACTER_ENIGMA, 5), TRUE);
        Profile_SetUnlocked(UNLOCK_OUTFIT(CHARACTER_INCOGNITO, 0), TRUE);
        Profile_SetUnlocked(UNLOCK_OUTFIT(CHARACTER_INCOGNITO, 5), TRUE);
        break;

    case UNLOCK_ALL_HOUSE:
        Profile_SetUnlocked(UNLOCK_HOUSE_TRUCK, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_BOOKENDS, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_XGRA_BIKE, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_HOT_TUB, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_PHOTO_ALBUM, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_TEAM_PHOTO, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_NOTICE_BOARD, TRUE);
        Profile_SetUnlocked(UNLOCK_HOUSE_SHOWERING_GIRL, TRUE);
        break;

    case UNLOCK_ALL_DIFFICULTIES:
        Profile_SetUnlocked(UNLOCK_TOUR_EASY, TRUE);
        Profile_SetUnlocked(UNLOCK_TOUR_MEDIUM, TRUE);
        Profile_SetUnlocked(UNLOCK_TOUR_HARD, TRUE);
        Profile_SetUnlocked(UNLOCK_TOUR_EXPERT, TRUE);
        Profile_SetUnlocked(UNLOCK_ARCADE_EASY, TRUE);
        Profile_SetUnlocked(UNLOCK_ARCADE_MEDIUM, TRUE);
        Profile_SetUnlocked(UNLOCK_ARCADE_HARD, TRUE);
        Profile_SetUnlocked(UNLOCK_ARCADE_EXPERT, TRUE);
        break;
    }
    Profile_GetUnlocks(&g_setup);
    if (gUnlockQueueLength) {
        gUnlockQueueLength = 0;
        return TRUE;
    }
    return FALSE;
}

/* Turns a cheat on, or off if it was on. There are three groups of which only one can be on. */
static int Cheat_Toggle(u32 cheat) {
    // BUG: this clears `cheat` too, and the end of the function never finds it on. So one of these groups can
    // only be changed for another of its own: none of them is ever turned off
    if (cheat & (CHEAT_HOT | CHEAT_GOLEM | CHEAT_MILKY)) {
        g_cheats &= ~(CHEAT_HOT | CHEAT_GOLEM | CHEAT_MILKY);
    }
    if (cheat & (CHEAT_MOUSE | CHEAT_HORSE)) {
        g_cheats &= ~(CHEAT_MOUSE | CHEAT_HORSE);
    }
    if (cheat & (CHEAT_1HEAD | CHEAT_BIRDS)) {
        g_cheats &= ~(CHEAT_1HEAD | CHEAT_BIRDS);
    }
    if (cheat & (CHEAT_SPACE | CHEAT_ZIPPY)) {
        if (g_cheats & cheat) {
            gFGravity.y = GAME_GRAVITY;
        } else if (g_cheats & CHEAT_SPACE) {
            // BUG: it should look at `cheat`. The ball falls slowly only if CHEAT_ZIPPY comes after
            // CHEAT_SPACE, which by itself makes it fall fast
            gFGravity.y = SPACE_GRAVITY;
        } else {
            gFGravity.y = GRAVITY;
        }
    }
    if (cheat & CHEAT_HALEN) {
        if (g_cheats & CHEAT_HALEN) {
            g_cheatScale = 1.0f;
        } else {
            g_cheatScale = 5.0f;
        }
    }
    if (cheat & CHEAT_NAILS) {
        if (g_cheats & CHEAT_NAILS) {
            g_setup.arcade.firstSkills[NUM_DIFFICULTIES - 1] = 60.0f;
            g_setup.arcade.lastSkills[NUM_DIFFICULTIES - 1] = 80.0f;
            g_tourSkills[NUM_DIFFICULTIES - 1].first = 60;
            g_tourSkills[NUM_DIFFICULTIES - 1].last = 80;
        } else {
            g_setup.arcade.firstSkills[NUM_DIFFICULTIES - 1] = 75.0f;
            g_setup.arcade.lastSkills[NUM_DIFFICULTIES - 1] = 100.0f;
            g_tourSkills[NUM_DIFFICULTIES - 1].first = 87;
            g_tourSkills[NUM_DIFFICULTIES - 1].last = 100;
        }
    }
    if (cheat & CHEAT_BARE_LEVEL) {
        if (g_cheats & CHEAT_BARE_LEVEL) {
            g_switches.showAnimObjects = TRUE;
            g_switches.showCloths = TRUE;
            g_switches.showCrowd = TRUE;
            g_switches.showShapes = TRUE;
            g_switches.showLitShapes = TRUE;
            g_switches.showSand = TRUE;
            g_switches.unk2C = TRUE;
            g_switches.showWater = TRUE;
        } else {
            g_switches.showAnimObjects = FALSE;
            g_switches.showCloths = FALSE;
            g_switches.showCrowd = FALSE;
            g_switches.showShapes = FALSE;
            g_switches.showLitShapes = FALSE;
            g_switches.showSand = TRUE;
            g_switches.unk2C = FALSE;
            g_switches.showWater = FALSE;
        }
    }
    if (g_cheats & cheat) {
        g_cheats &= ~cheat;
    } else {
        g_cheats |= cheat;
    }
    return TRUE;
}

/* Turns off those of `mask` that are on, except those that Cheat_Toggle() cannot turn off: CHEAT_HOT, which
   the tutorials ask for, stays on. */
void Cheat_TurnOff(int mask) {
    u32 i;

    for (i = 0; i < 32; i++) {
        if (mask & g_cheats & (1 << i)) {
            Cheat_Toggle(1 << i);
        }
    }
}
