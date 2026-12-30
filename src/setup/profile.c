// profile.c -- the player's profile: options, unlocks and tournament
//
// Names are invented unless noted. Unlocked things are bits with a number, the id:
// see the first id of each kind in profile.h.

#include "profile.h"
#include "libc.h"
#include "sound.h"
#include "vibrate.h"

#define FULL_VOLUME         100

static void Profile_ResetCharacters(void);

// Ids of the last things unlocked, for a message. -1 is nothing
u16      gUnlockQueue[MAX_NEW_UNLOCKS] = { 0 };
int      gUnlockQueueLength = 0;            // how many
sProfile gCurrentProfile;

static void Profile_CreateDefault(void);

void Profile_Init(void) {
    Profile_CreateDefault();
}

static void Profile_CreateDefault(void) {
    char name[PROFILE_NAME_SIZE] = "A.S.C";

    Profile_Create(name);
}

/* Makes gCurrentProfile a new one, with the default options and what is unlocked at first. It reads
   PROFILE_NAME_SIZE characters of `name`, whatever its length. The sound, the vibration and the rules change
   at once; the unlocks and the place of the picture wait for Profile_Apply(). */
void Profile_Create(const char *name) {
    int i;

    memset(&gCurrentProfile, 0, sizeof(gCurrentProfile));
    for (i = 0; i < PROFILE_NAME_SIZE; i++) {
        gCurrentProfile.name[i] = name[i];
    }
    gCurrentProfile.version = 1.0f;
    gCurrentProfile.tracks = 0xFFFF;
    gCurrentProfile.screenX = 0;
    gCurrentProfile.screenY = 0;
    gCurrentProfile.language = LANGUAGE_ENGLISH;
    Profile_SetSoundMode(SOUND_STEREO);
    Profile_SetMusicVolume(FULL_VOLUME);
    Profile_SetEffectsVolume(FULL_VOLUME);
    Profile_SetSpeechVolume(FULL_VOLUME);
    Profile_SetVibration(TRUE);
    Profile_SetPoints(2);                       // 10
    Profile_SetSets(0);                         // one
    Profile_ResetUnlocks();
    Profile_ResetCharacters();
    Profile_SetChecksum(&gCurrentProfile);
    gCurrentProfile.openInTour = 0;
    gCurrentProfile.tournament = 0;
    gUnlockQueueLength = 0;
}

/* Leaves only what a new game has. */
void Profile_ResetUnlocks(void) {
    u32 i;

    memset(gCurrentProfile.unlocked, 0, sizeof(gCurrentProfile.unlocked));
    Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_PIER, TRUE);
    Profile_SetUnlocked(UNLOCK_LOCATIONS + LEVEL_SILVERSANDS, TRUE);
    Profile_SetUnlocked(UNLOCK_TOUR_EASY, TRUE);
    Profile_SetUnlocked(UNLOCK_TOUR_MEDIUM, TRUE);
    Profile_SetUnlocked(UNLOCK_ARCADE_EASY, TRUE);
    Profile_SetUnlocked(UNLOCK_ARCADE_MEDIUM, TRUE);
    Profile_SetUnlocked(UNLOCK_NERD_SMASH, TRUE);
    Profile_SetUnlocked(UNLOCK_NORMAL_TRAINING, TRUE);
    Profile_SetUnlocked(UNLOCK_NORMAL_MOVE, TRUE);
    for (i = 0; i < OPEN_CHARACTERS; i++) {
        Profile_SetUnlocked(UNLOCK_CHARACTERS + i, TRUE);
        Profile_SetUnlocked(UNLOCK_OUTFIT(i, 0), TRUE);
        Profile_SetUnlocked(UNLOCK_OUTFIT(i, 1), TRUE);
    }
    for (; i < NUM_CHARACTERS; i++) {
        Profile_SetUnlocked(UNLOCK_OUTFIT(i, 0), TRUE);
    }
    gUnlockQueueLength = 0;
}

/* Empty. In the April prototype, the empty function that Profile_Create() calls here is VB_DB_ResetCharData
   (invented name). */
static void Profile_ResetCharacters(void) {
}

void Profile_SetSoundMode(u32 soundMode) {
    gCurrentProfile.soundMode = soundMode;
    Sound_SetOutput(soundMode);
}

void Profile_SetEffectsVolume(u8 effectsVolume) {
    gCurrentProfile.effectsVolume = effectsVolume;
    Sound_SetEffectsVolume(effectsVolume);
}

void Profile_SetMusicVolume(u8 musicVolume) {
    gCurrentProfile.musicVolume = musicVolume;
    Sound_SetMusicVolume(musicVolume);
}

void Profile_SetSpeechVolume(u8 speechVolume) {
    gCurrentProfile.speechVolume = speechVolume;
    Sound_SetSpeechVolume(speechVolume);
}

/* Keeps in the profile whether controllers vibrate, and lets all of them do it or none. One that is vibrating
   is not stopped. */
void Profile_SetVibration(u8 vibration) {
    int i;

    gCurrentProfile.vibration = vibration;
    for (i = 0; i < INP_MAX_PADS; i++) {
        g_padVibrations[i].isAllowed = vibration;
    }
}

void Profile_SetLanguage(int language) {
    gCurrentProfile.language = language;
}

int Profile_GetLanguage(void) {
    return gCurrentProfile.language;
}

/* Keeps the choice in the profile, and gives g_setup the points that win a set: 5, 7, 10 or 15, for 0 to
   3. */
void Profile_SetPoints(u32 points) {
    gCurrentProfile.points = points;
    switch (points) {
    case 0:
        g_setup.numPoints = 5;
        break;
    case 1:
        g_setup.numPoints = 7;
        break;
    case 2:
        g_setup.numPoints = 10;
        break;
    default:
        g_setup.numPoints = 15;
        break;
    }
}

/* Keeps the choice in the profile, and gives g_setup the number of sets of a match: 1, 3 or 5, for 0 to 2. */
void Profile_SetSets(u32 sets) {
    gCurrentProfile.sets = sets;
    switch (sets) {
    case 0:
    default:
        g_setup.numRounds = 1;
        break;
    case 1:
        g_setup.numRounds = 3;
        break;
    case 2:
        g_setup.numRounds = 5;
        break;
    }
}

/* Chooses whether the jukebox plays a track in the matches. Nothing calls it. */
void Profile_SetTrack(u8 track, int isOn) {
    u16 bit = 1 << track;
    // BUG: this mask is for 8 tracks, and there are more. One of the first 8 turns off all from track 8 on.
    // One of the others keeps its own bit, but those from track 8 up to it are turned off. So, if it is on
    // and is turned on again, the sum below carries into the next tracks, and it goes off.
    u16 mask = 0xFF - bit;
    u16 tracks = gCurrentProfile.tracks & mask;

    if (isOn) {
        gCurrentProfile.tracks = tracks + bit;
    } else {
        gCurrentProfile.tracks = tracks;
    }
}

void func_0012BA48(void) {
}

/* Copies the tournament in play from g_setup to the profile, for a save. With no tour, or no tournament open,
   it only sets its number to 0, and the old state stays. */
void Profile_KeepTournament(void) {
    if (gCurrentProfile.hasTour && gCurrentProfile.openInTour) {
        memcpy(&gCurrentProfile.tournamentState, &g_setup.tournaments[g_setup.tournament],
               sizeof(sTournament));
        gCurrentProfile.tournament = g_setup.tournament;
    } else {
        gCurrentProfile.tournament = 0;
    }
}

/* Gives the game what gCurrentProfile holds, once it has been loaded or created: the tournament, the unlocks,
   the sound, the vibration, the rules and the place of the picture. */
void Profile_Apply(void) {
    if (gCurrentProfile.hasTour && gCurrentProfile.openInTour) {
        memcpy(&g_setup.tournaments[gCurrentProfile.tournament], &gCurrentProfile.tournamentState,
               sizeof(sTournament));
        g_setup.tournament = gCurrentProfile.tournament;
    } else {
        g_setup.tournament = 0;
    }
    Profile_GetUnlocks(&g_setup);
    Sound_SetOutput(Profile_GetSoundMode());
    Sound_SetEffectsVolume(Profile_GetEffectsVolume());
    Sound_SetMusicVolume(Profile_GetMusicVolume());
    Sound_SetSpeechVolume(Profile_GetSpeechVolume());
    Profile_SetVibration(Profile_GetVibration());
    Profile_SetPoints(Profile_GetPoints());
    Profile_SetSets(Profile_GetSets());
    Screen_SetOffset(gCurrentProfile.screenX, gCurrentProfile.screenY);
}

/* Unlocks the thing with an id, and adds it to gUnlockQueue if it was locked; an id below 0 is ignored. The
   count of that list goes back to 0 at MAX_NEW_UNLOCKS: after 16 new things, or 32..., it says that there are
   none. With `unlock` FALSE nothing is locked again; no caller asks for that. */
void Profile_SetUnlocked(int id, int unlock) {
    if (id >= 0) {
        int index = id / 32;
        u32 bit = 1 << (id % 32);

        if (unlock) {
            if (!(gCurrentProfile.unlocked[index] & bit)) {
                gCurrentProfile.unlocked[index] |= bit;
                gUnlockQueue[gUnlockQueueLength++] = id;
                gUnlockQueueLength &= MAX_NEW_UNLOCKS - 1;
            }
        } else {
            // BUG: the bit stays as it was, and nothing limits the count
            if (!(gCurrentProfile.unlocked[index] & bit)) {
                gUnlockQueue[gUnlockQueueLength++] = -1;
            }
        }
    }
}

u32 Profile_GetSoundMode(void) {
    return gCurrentProfile.soundMode;
}

u8 Profile_GetEffectsVolume(void) {
    return gCurrentProfile.effectsVolume;
}

u8 Profile_GetMusicVolume(void) {
    return gCurrentProfile.musicVolume;
}

u8 Profile_GetSpeechVolume(void) {
    return gCurrentProfile.speechVolume;
}

u8 Profile_GetVibration(void) {
    return gCurrentProfile.vibration;
}

u32 Profile_GetPoints(void) {
    return gCurrentProfile.points;
}

u32 Profile_GetSets(void) {
    return gCurrentProfile.sets;
}

/* Does the jukebox play a track in the matches? Nothing calls it. */
int Profile_HasTrack(u8 track) {
    u8 bit = 1 << track;                    // BUG: from track 8 on it is 0, and the answer is always TRUE

    return (gCurrentProfile.tracks & bit) == bit;
}

/* Returns whether the thing with an id is unlocked, 1 or 0. An id below 0 counts as unlocked. */
int Profile_IsUnlocked(int id) {
    u32 bit;

    if (id < 0) {
        return TRUE;
    }
    bit = 1 << (id % 32);
    return (gCurrentProfile.unlocked[id / 32] & bit) / bit;
}

// The unlocks from an id on: 32, 16 or 8 of them
static u32 *Profile_GetUnlocks32(int id) {
    return &gCurrentProfile.unlocked[id / 32];
}

/* Returns where the 16 unlocks from an id on are kept. Only for a multiple of 16: any other id of the same 32
   gets the upper half. */
static u16 *Profile_GetUnlocks16(int id) {
    u16 *unlocks = (u16 *)&gCurrentProfile.unlocked[id / 32];

    if (id % 32 > 0) {
        return unlocks + 1;
    }
    return unlocks;
}

static u8 *Profile_GetUnlocks8(int id) {
    u8 *unlocks = (u8 *)&gCurrentProfile.unlocked[id / 32];

    return unlocks + ((id % 32) >> 3);
}

/* Tells the menus what may be chosen. */
void Profile_GetUnlocks(sSetup *setup) {
    u32 i;

    setup->locations = *Profile_GetUnlocks32(UNLOCK_LOCATIONS);
    setup->characters = *Profile_GetUnlocks32(UNLOCK_CHARACTERS);
    setup->tourDifficulties = *Profile_GetUnlocks8(UNLOCK_TOUR_DIFFICULTIES);
    setup->arcadeDifficulties = *Profile_GetUnlocks8(UNLOCK_ARCADE_DIFFICULTIES);
    setup->miniGames = *Profile_GetUnlocks8(UNLOCK_MINI_GAMES);
    setup->trainingLevels = *Profile_GetUnlocks8(UNLOCK_TRAINING_LEVELS);
    setup->skills[0] = *Profile_GetUnlocks8(UNLOCK_SKILLS);
    setup->skills[1] = *Profile_GetUnlocks8(UNLOCK_ADVANCED_SKILLS);
    for (i = 0; i < NUM_CHARACTERS; i++) {
        setup->outfits[i] = *Profile_GetUnlocks16(UNLOCK_OUTFIT(i, 0));
        setup->accessories[i] = *Profile_GetUnlocks8(UNLOCK_ACCESSORY(i, 0));
    }
    setup->wonTournaments = gCurrentProfile.wonInTour;
    setup->openTournaments = gCurrentProfile.openInTour;
}

/* Sets the checksum that makes the bytes of a profile add up to 0. Only Profile_Create() and VB_Game_Init()
   call it: a change of the options or a save does not. */
void Profile_SetChecksum(sProfile *profile) {
    u8 sum = 0;
    u32 i;

    profile->checksum = 0;
    for (i = 0; i < sizeof(sProfile); i++) {
        sum += ((u8 *)profile)[i];
    }
    profile->checksum = -sum;
}

/* Nothing calls it. Returns whether the bytes of a profile add up to 0, as Profile_SetChecksum() leaves them;
   one that has changed since then would fail, even if nothing is wrong with it. */
int Profile_Check(const sProfile *profile) {
    u8 sum = 0;
    u32 i;

    for (i = 0; i < sizeof(sProfile); i++) {
        sum += ((const u8 *)profile)[i];
    }
    return sum == 0;
}

/* The id of an outfit, for Profile_IsUnlocked(). Nothing calls it. */
int Profile_GetOutfitId(int character, int outfit) {
    // BUG: each character has OUTFITS_STRIDE ids, not 8, so the result is right for character 0 only.
    return UNLOCK_OUTFITS + character * 8 + outfit;
}

/* The id of an accessory, for Profile_IsUnlocked(). Nothing calls it. */
int Profile_GetAccessoryId(int character, int accessory) {
    return UNLOCK_ACCESSORY(character, accessory);
}
