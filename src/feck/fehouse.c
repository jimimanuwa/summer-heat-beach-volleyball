// fehouse.c -- what the menus of the beach house do: videos, jukebox, scoreboard
//
// "Feck\House.dat" calls these by their number in g_feckFunctions. Every name is invented.

#include "fefuncs.h"
#include "feck.h"
#include "libc.h"
#include "menu.h"
#include "movie.h"
#include "profile.h"
#include "setup.h"
#include "snd.h"
#include "sound.h"
#include "timer.h"

#define BANK_MUSIC          7               // of sound.c: streams
#define TRACK_MENU          NUM_TRACKS      // "MENU MUSIC", the last line of the jukebox
#define ROWS                5               // that the jukebox shows

// Indices in g_feckValues: the option selected last on a screen of "Feck\House.dat"
#define VALUE_MUSIC_VIDEO   154
#define VALUE_GAME_VIDEO    147

// g_movieToPlay for the first video of each list
#define FIRST_MUSIC_VIDEO   1
#define FIRST_GAME_VIDEO    6

// Strings of the dictionary
#define TEXT_CHARACTERS     1259            // before the names of the characters
#define TEXT_TRACKS         1284            // the names of the tracks
#define TEXT_BLANK          1362            // " "
#define TEXT_NUMBERS        1454            // "1.", "2."...

static u8 trackStreams[] = { 11, 12, 14, 10, 13, 4, 0, 2, 6, 5, 8 };   // plus one

static int playedTrack = 0;
static int jukeboxRow = 0;                  // the selected one
static int firstTrack = 0;                  // in the first row of the jukebox
static int numLines = NUM_TRACKS;

/* Creates a layer of the beach house. */
void *FE_CreateHouseLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    return Feck_CreateLayer(menu, ref, index);
}

/* Action: plays the selected video of the first list, a music video, if it has been unlocked. */
void FE_PlayMusicVideo(void) {
    u32 video = g_feckValues[VALUE_MUSIC_VIDEO];
    int unlocked = FALSE;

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
    }

    if (unlocked) {
        g_movieToPlay = video + FIRST_MUSIC_VIDEO;
    } else {
        Snd_PlaySound(0, SND_MENU_REFUSE);
    }
}

/* Action: plays the selected video of the second list, that of another game, if it has been unlocked. */
void FE_PlayGameVideo(void) {
    u32 video = g_feckValues[VALUE_GAME_VIDEO];
    int unlocked = FALSE;

    switch (video) {
    case 0:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_SPEED_KINGS);
        break;
    case 1:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_VEXX);
        break;
    case 2:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_BURNOUT_2);
        break;
    case 3:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_ASB_2004);
        break;
    case 4:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_ATV);
        break;
    case 5:
        unlocked = Profile_IsUnlocked(UNLOCK_GAME_VIDEO_XGRA);
        break;
    }

    if (unlocked) {
        g_movieToPlay = video + FIRST_GAME_VIDEO;
    } else {
        Snd_PlaySound(0, SND_MENU_REFUSE);
    }
}

/* Creates another layer of the beach house. Nothing calls it. */
void *FE_CreateJukeboxLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    return Feck_CreateLayer(menu, ref, index);
}

/* Plays a track of the jukebox by itself. Nothing calls it. */
void FE_PlayTrackStream(int track) {
    int stream = trackStreams[track] - 1;

    g_sound.track = stream;
    if (stream == -1) {
        return;
    }
    if (g_sound.musicSource != -1) {
        Snd_Stop(g_sound.musicSource);
        Snd_ReleaseSource(g_sound.musicSource, SND_RELEASE_NOW);
    }
    g_sound.musicStartTime = Timer_GetTime();
    Snd_CreateTrackedSource(BANK_MUSIC, g_sound.track, &g_sound.musicSource);
    if (g_sound.musicSource != -1) {
        Snd_OverrideVol(g_sound.musicSource, g_sound.musicVolume);
        Snd_Play(g_sound.musicSource, 0);
        Snd_ReleaseSource(g_sound.musicSource, SND_RELEASE_WHEN_DONE);
    }
}

/* Action: plays the selected track of the jukebox, or the music of the menus. */
void FE_PlaySelectedTrack(void) {
    playedTrack = jukeboxRow + firstTrack;
    if (playedTrack == TRACK_MENU) {
        Music_Set(MUSIC_MENUS, 0);
        g_sound.musicKind = MUSIC_MENUS;
    } else {
        g_sound.track = playedTrack;
        Music_Start();
    }
}

/* Effect: scrolls the list of the jukebox with up and down. The cursor gets to the first and to the last row
   only when the list cannot scroll. */
void FE_ScrollJukebox(void) {
    if (g_menuInput.pressed & MENU_ANY_DOWN) {
        if (jukeboxRow < ROWS - 2) {
            jukeboxRow++;
            Snd_PlaySound(0, SND_MENU_MOVE);
        } else if (firstTrack < numLines - ROWS) {
            firstTrack++;
            Snd_PlaySound(0, SND_MENU_MOVE);
        } else if (jukeboxRow < ROWS - 1) {
            jukeboxRow++;
            Snd_PlaySound(0, SND_MENU_MOVE);
        } else {
            Snd_PlaySound(0, SND_MENU_REFUSE);
        }
    }
    if (g_menuInput.pressed & MENU_ANY_UP) {
        if (jukeboxRow > 1) {
            jukeboxRow--;
            Snd_PlaySound(0, SND_MENU_MOVE);
        } else if (firstTrack > 0) {
            firstTrack--;
            Snd_PlaySound(0, SND_MENU_MOVE);
        } else if (jukeboxRow > 0) {
            jukeboxRow--;
            Snd_PlaySound(0, SND_MENU_MOVE);
        } else {
            Snd_PlaySound(0, SND_MENU_REFUSE);
        }
    }
}

/* Effect: shows whether the track of a line is played in the matches. */
void FE_ShowTrackOn(sFeckItem *item, s8 line) {
    u8 track = line + firstTrack;
    int isOn = (gCurrentProfile.tracks >> track) & 1;

    item->object.flags |= FECK_ITEM_OWN_KEYS;
    item->to = &item->keys[isOn];
}

/* Action: has the selected track played in the matches, or not. */
void FE_ToggleTrack(void) {
    u8 track = jukeboxRow + firstTrack;
    u8 i;

    gCurrentProfile.tracks ^= 1 << track;
    for (i = 0; i < NUM_TRACKS; i++) {
        g_musicTracks[i].isOn = gCurrentProfile.tracks & (1 << i);
    }
}

/* Effect: shows the name of the track of a line. */
void FE_ShowTrackName(sFeckText *text, s8 line) {
    int track = line + firstTrack;
    int key = jukeboxRow;

    text->string = FE_GetString(track + TEXT_TRACKS);
    text->item.object.flags |= FECK_ITEM_OWN_KEYS;
    text->item.to = &text->item.keys[key];
}

/* Effect: shows the number of the track of a line. */
void FE_ShowTrackNumber(sFeckText *text, s8 line) {
    int track = line + firstTrack;
    int key = jukeboxRow;

    text->string = FE_GetString(track + TEXT_NUMBERS);
    text->item.object.flags |= FECK_ITEM_OWN_KEYS;
    text->item.to = &text->item.keys[key];
}

/* Effect: shows the name of the track that plays. */
void FE_ShowPlayedTrack(sFeckText *text) {
    int track = 0;

    if (g_sound.musicKind == MUSIC_MENUS) {
        track = TRACK_MENU;
    } else {
        track = g_sound.track;
    }
    if (track >= 0 && track <= TRACK_MENU) {
        text->string = FE_GetString(track + TEXT_TRACKS);
    } else {
        text->string = FE_GetString(TEXT_BLANK);
    }
}

/* Effect: shows for how long the track has played. */
void FE_ShowTrackTime(sFeckText *text) {
    static char buffer[8];
    int time = Timer_GetTime() - g_sound.musicStartTime;
    int minutes = time / 60000 % 60;
    int seconds = time / 1000 % 60;
    int hundredths = time / 10 % 100;       // never shown, but its constants are still in the code

    sprintf(buffer, "%02d:%02d", minutes, seconds);
    if (g_sound.track >= 0 && g_sound.track <= TRACK_MENU) {
        text->string = buffer;
    } else {
        text->string = FE_GetString(TEXT_BLANK);
    }
}

/* Returns how many bits are set, bit 31 aside. */
static int FE_CountBits(u32 bits) {
    int count = 0;
    u8 i;

    for (i = 30; i != 255; i--) {           // 255 is below 0
        if (bits & (1 << i)) {
            count++;
        }
    }
    return count;
}

/* Effect: gives its second key to what the player has completed: 0 is the skills of a level of the training,
   1 the arcade at a difficulty, 2 all the tournaments of a tour. The arcade counts once its last match has
   been played, won or lost: only then has gCurrentProfile.winners a pair. */
void FE_ShowCompleted(sFeckItem *item, s8 kind, s8 difficulty) {
    int isCompleted;

    switch (kind) {
    case 0:
        isCompleted = FE_CountBits(gCurrentProfile.passedSkills[difficulty]) == NUM_SKILLS;
        break;
    case 1:
        if (gCurrentProfile.winners[difficulty][0] + gCurrentProfile.winners[difficulty][1] > 0) {
            isCompleted = TRUE;
        } else {
            isCompleted = FALSE;
        }
        break;
    case 2:
        isCompleted = FE_CountBits(gCurrentProfile.wonTournaments[difficulty]) == SETUP_NUM_TOURNAMENTS;
        break;
    default:
        return;
    }
    item->object.flags |= FECK_ITEM_OWN_KEYS;
    item->to = &item->keys[isCompleted];
}

/* Effect: shows how many skills of the training have been passed, or tournaments of a tour won. */
void FE_ShowNumCompleted(sFeckText *text, s8 ofTour, s8 difficulty) {
    static char buffers[4][4];
    int count;

    if (!ofTour) {
        count = FE_CountBits(gCurrentProfile.passedSkills[difficulty]);
    } else {
        count = FE_CountBits(gCurrentProfile.wonTournaments[difficulty]);
    }
    sprintf(buffers[difficulty], "%d", count);
    text->string = buffers[difficulty];
}

/* Effect: shows the name of a player of the pair that last came to the end of the arcade at a difficulty,
   won or lost, or a blank if there is none. */
void FE_ShowWinner(sFeckText *text, s8 difficulty, s8 player) {
    if (gCurrentProfile.winners[difficulty][0] + gCurrentProfile.winners[difficulty][1] > 0) {
        text->string = FE_GetString(TEXT_CHARACTERS + gCurrentProfile.winners[difficulty][player]);
    } else {
        text->string = FE_GetString(TEXT_BLANK);
    }
}

/* Action: begins a new tour, or asks first if there is one to lose. */
void FE_ChooseNewTour(sFeckLayer *layer) {
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;
    sFeckScreen *screen = &g_feckData->screens[menu->screen];
    sFeckAction *action = &g_feckData->actions[screen->onOption + 1];

    if (!gCurrentProfile.openInTour) {
        action->screen = FE_SCREEN_TOUR_DIFFICULTY;
        g_feckValues[FE_VALUE_TOURNAMENT] = 0;
    } else {
        action->screen = FE_SCREEN_LOSE_TOUR;
    }
}
