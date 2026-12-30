// sound.c -- the sounds of the game: the ball, the voices, the level and the music
//
// Names are invented.

#include "animevent.h"
#include "cameras.h"
#include "cheat.h"
#include "common.h"
#include "game.h"
#include "libc.h"
#include "mat.h"
#include "player.h"
#include "plhold.h"
#include "profile.h"
#include "random.h"
#include "resdata.h"
#include "setup.h"
#include "skel.h"
#include "snd.h"
#include "sound.h"
#include "stream.h"
#include "timer.h"
#include "vec.h"

// Banks of sounds that are always in memory. The others belong to a level, a character or an umpire
#define BANK_MENUS              0
#define BANK_ANNOUNCER          2
#define BANK_BALL               3
#define BANK_SAND               4
#define BANK_TUTOR              6
#define BANK_MUSIC              7           // streams
#define BANK_VOICES             8           // in g_eventSounds: the player's own bank

// and those of a level that are used by number
#define BANK_PLANE              22
#define BANK_CAR                25
#define BANK_ICE_COURT          32
#define BANK_NERD_SMASH         34
#define NERD_SOUND_FROZEN       13          // of BANK_NERD_SMASH: the clock stands still

#define NUM_LEVELS              13          // sSetup.levelArchive

// Groups of Snd_SetGroupVol()
#define GROUP_EFFECTS_1         0
#define GROUP_SPEECH_1          1
#define GROUP_SPEECH_2          2
#define GROUP_EFFECTS_2         3
#define GROUP_MUSIC             4

#define MAX_VOLUME              100
#define NUM_LISTENERS           1
#define MAX_LISTENERS           2
#define WAVES_PERIOD            10000       // in milliseconds
#define NUM_EVENT_SOUNDS        8
#define NO_SOUND                0xffffffff
#define NO_TIME                 (-1)

// Tracks that are not chosen
#define TRACK_MENUS             11
#define TRACK_LOADING           12
#define TRACK_HOUSE             13
#define TRACK_MATCH_1           14
#define TRACK_MATCH_2           15
#define TRACK_MATCH_3           16
#define TRACK_HOUSE_INTRO       17

#define PLAYER_FOOT             0x00040000  // sPlayer.flags: which one made the last sound

typedef struct {
    int bank;
    int sound;
} sEventSound;

typedef struct {
    int bank;
    int line;                               // of the tutor, who says its name: Sound_PlayLevelName()
    int track;
} sLevelSound;

sEventSound g_eventSounds[NUM_EVENT_SOUNDS] = {
    { BANK_SAND, 4 },
    { BANK_SAND, 5 },
    { BANK_SAND, 2 },
    { BANK_SAND, 3 },
    { BANK_VOICES, VOICE_GRUNT },
    { BANK_BALL, 17 },
    { BANK_BALL, 18 },
    { 0, 0 }
};

int g_characterBanks[NUM_CHARACTERS] = {
    8, 12, 9, 14, 16, 13, 10, 11, 15, 17, 18, 19, 20, 21, -1, -1, -1, -1, -1, -1, -1
};

int g_umpireBanks[NUM_UMPIRES] = { 38, 35, 37, 36 };

static sLevelSound s_levels[NUM_LEVELS] = {
    { 24, 7, 2 },                           // LEVEL_PIER
    { BANK_PLANE, 6, 0 },                   // LEVEL_SILVERSANDS
    { 27, 8, 5 },                           // LEVEL_RESORT
    { BANK_CAR, 9, 3 },                     // LEVEL_MARINA
    { 26, 10, 4 },                          // LEVEL_THEME_PARK
    { 28, 11, 1 },                          // LEVEL_CAMPUS
    { 23, 12, 2 },                          // LEVEL_VENICE_BEACH
    { 29, 13, 1 },                          // LEVEL_HOTEL_PLAZA
    { 31, 0, 3 },                           // LEVEL_CREDITS
    { BANK_ICE_COURT, 1, 10 },              // LEVEL_ICE_COURT
    { BANK_NERD_SMASH, 2, 6 },              // LEVEL_NERD_SMASH
    { 30, 3, 0 },                           // LEVEL_POOL_PARTY
    { 30, 3, 0 }                            // LEVEL_BEACH_HOUSE
};

static int s_houseTracks[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
static int s_matchTracks[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
static int s_bowlsTracks[] = { 8, 3, 0, 6 };
static int s_iceCourtTracks[] = { 10, 9, 0, 1, 2, 7 };
// The last two are not of Nerd Smash: the menus and the loading point at them. They have to be in an array
// this big: on their own they would be in .sdata, and the second one is not at a multiple of 8, as arrays are
static int s_nerdSmashTracks[] = { 2, 1, 9, 6, 0, 7, TRACK_MENUS, TRACK_LOADING };

sTrack g_musicTracks[NUM_MUSIC_TRACKS] = {
    { 11, TRUE }, { 12, TRUE }, { 14, TRUE }, { 10, TRUE }, { 13, TRUE }, { 4, TRUE },
    { 3, TRUE }, { 2, TRUE }, { 6, TRUE }, { 5, TRUE }, { 8, TRUE }, { 0, TRUE },
    { 16, TRUE }, { 7, TRUE }, { 9, TRUE }, { 17, TRUE }, { 15, TRUE }, { 1, TRUE }
};

sSound g_sound;

static void Sound_PlaceVoice(int player);
static void Sound_LoadVoices(void);
static void Sound_UnloadVoices(void);
static void Sound_LoadUmpire(void);
static void Sound_UnloadUmpire(void);
static void Sound_UnloadLevel(void);
static void Sound_UpdateEmitters(void);
static void Sound_ListVoiceBanks(void);

/* Starts everything up, and loads the sounds that stay in memory. */
void Sound_Init(void) {
    sSound *sound = &g_sound;
    sWaves *waves = &sound->waves;
    sQueuedJingle *jingle = &sound->queuedJingle;
    u32 i;

    memset(sound, 0, sizeof(*sound));
    jingle->time = NO_TIME;
    sound->lastQueuedVoice = 0;
    sound->musicSource = -1;
    sound->unk5C = -1;
    sound->speechSource = -1;
    sound->iceSource = -1;
    sound->musicVolume = 60;
    sound->levelSource = -1;
    sound->effectsVolume = MAX_VOLUME;
    sound->speechVolume = MAX_VOLUME;
    sound->levelBank = -1;
    sound->umpireBank = -1;
    sound->level = NULL;
    sound->isPaused = FALSE;
    sound->plane.source = -1;
    sound->isOn = TRUE;
    sound->car.source = -1;
    sound->helicopter.source = -1;
    sound->lastEventTime = 0;
    for (i = 0; i < NUM_QUEUED_VOICES; i++) {
        sound->queuedVoices[i].time = NO_TIME;
    }
    for (i = 0; i < NUM_NERDS; i++) {
        sound->nerdSources[i] = -1;
    }
    sound->nerdSmashSource = -1;
    waves->base = 0.26f;
    waves->range = 0.22f;
    waves->emitter = -1;
    Snd_SetMode(SND_MODE_SURROUND);
    Snd_LoadBank(BANK_MUSIC, TRUE);
    Snd_LoadBank(BANK_MENUS, TRUE);
    Snd_LoadBank(BANK_ANNOUNCER, TRUE);
    Snd_LoadBank(BANK_BALL, TRUE);
    Snd_LoadBank(BANK_SAND, TRUE);
    Snd_LoadBank(BANK_TUTOR, TRUE);
    Snd_SetNumListeners(NUM_LISTENERS);
    for (i = 0; i < MAX_PLAYERS; i++) {
        sound->voiceBanks[i] = sound->voiceBanksToLoad[i] = -1;
    }
    sound->track = -1;
    sound->tracks = g_musicTracks;
    Music_ClearChoices();
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_players[i].speechSoundSource = -1;
    }
}

/* Turns off all but the music and the sounds of the level that nothing has to start. */
void Sound_TurnOff(void) {
    g_sound.isOn = FALSE;
    Sound_StopSpeech();
    Sound_StopVoices();
    Sound_StopEmitters(0);
    Sound_StopUmpire();
}

/* Ends what Sound_TurnOff() began. */
void Sound_TurnOn(void) {
    g_sound.isOn = TRUE;
}

/* The sound of the ball when g_player hits it: it depends on his animation. Returns whether there is one. */
int Sound_PlayHit(sBall *ball) {
    int force = VB_Ball_CalculateHitStrength(ball);
    int sound;
    u32 anim = g_player->pick->index;       // of the left hand, if each has its own: see Pick_GetAnim()

    switch (anim) {
    case ANIM_DIGDIVE_2H_RIGHTMED:
    case ANIM_DIGDIVE_2H_LEFTMED:
    case ANIM_DIGDIVE_2H_CENTREMED:
    case ANIM_DIGDIVE_2H_CENTREFAST:
    case ANIM_DIGDIVE_LH_BACKLEFT:
    case ANIM_DIGDIVE_RH_BACKRIGHT:
        sound = 7;
        break;
    case ANIM_DIGCROUCH_2H_CENTRE:
    case ANIM_DIGCROUCH_2H_LEFT:
    case ANIM_DIGCROUCH_2H_RIGHT:
    case ANIM_DIGKNEEBOTH_2H_CENTRE:
    case ANIM_DIGKNEEBOTH_2H_LEFT:
    case ANIM_DIGKNEEBOTH_2H_RIGHT:
    case ANIM_DIGKNEEBOTH_LH_LEFT:
    case ANIM_DIGKNEEBOTH_RH_RIGHT:
    case ANIM_DIGKNEELEFT_2H_CENTRE:
    case ANIM_DIGKNEERIGHT_2H_CENTRE:
    case ANIM_DIGKNEELEFT_2H_LEFT:
    case ANIM_DIGKNEERIGHT_2H_RIGHT:
    case ANIM_DIGKNEELEFT_LH_LEFT:
    case ANIM_DIGKNEERIGHT_RH_RIGHT:
        sound = 8;
        break;
    case ANIM_FLIPPER_RH_CENTRE:
    case ANIM_FLIPPER_RH_RIGHT:
    case ANIM_FLIPPER_LH_LEFT:
        sound = 9;
        break;
    case ANIM_CHIC_RH_CENTREMED:
    case ANIM_CHIC_LH_CENTREMED:
        sound = 10;
        break;
    case ANIM_POKEYATTACK_LH_CENTRE:
    case ANIM_POKEYATTACK_LH_RIGHT:
    case ANIM_POKEYATTACK_LH_LEFT:
    case ANIM_DIGREFLEX_LH_LEFT:
    case ANIM_DIGREFLEX_RH_RIGHT:
    case ANIM_DIGREFLEX_LH_BACKLEFT:
    case ANIM_DIGREFLEX_RH_BACKRIGHT:
    case ANIM_DIGREFLEXTURN_LH_BACKLEFT:
    case ANIM_DIGREFLEXTURN_RH_BACKRIGHT:
        sound = 11;
        break;
    case ANIM_POKEYPASS_LH_FORWARD:
    case ANIM_POKEYPASS_LH_LEFT:
    case ANIM_POKEYPASS_LH_RIGHT:
        sound = 12;
        break;
    default:
        ball->flags2 |= BALL2_SOUND_OF_FORCE;
        return FALSE;
    }
    Sound_PlayBall(ball, force, sound);
    return TRUE;
}

/* The sound of the ball that g_player serves or sets. */
void Sound_PlayThrow(sBall *ball) {
    int force = VB_Ball_CalculateHitStrength(ball);

    switch (g_player->action) {
    case ACT_SERVE_UNDERARM:
        if (Random_GetBool()) {
            Sound_PlayBall(ball, force, 15);
        } else {
            Sound_PlayBall(ball, force, 16);
        }
        break;
    case ACT_SERVE_SKY:
        Sound_PlayBall(ball, force, 13);
        break;
    case ACT_SERVE_OVERARM:
        Sound_PlayBall(ball, force, 13);
        break;
    case ACT_SERVE_JUMP:
        Sound_PlayBall(ball, force, 14);
        break;
    default:
        Sound_PlayBall(ball, force, 13);
        break;
    }
}

/* Plays one of the sounds of the ball, or one that goes with the force, from 0 to 255. */
void Sound_PlayBall(sBall *ball, int force, int kind) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int index = -1;
    int source;
    int volume = 0;

    if (!sound->isOn) {
        return;
    }
    if (gbVisualsOnly) {
        return;
    }
    if (kind == SOUND_OF_FORCE) {
        if (force < 120) {
            index = (force & 1) ? 5 : 6;
        } else if (force < 200) {
            index = (force & 1) ? 3 : 4;
        } else {
            switch (force % 3) {
            case 0:
                index = 0;
                break;
            case 1:
                index = 1;
                break;
            case 2:
                index = 2;
                break;
            }
        }
    } else {
        index = kind;
    }
    volume = force * 50 / 255 + 50;
    volume = volume * sound->effectsVolume / 100;
    source = Snd_CreateSource(BANK_BALL, index);
    props.position = ball->position;
    props.velocity.x = 0.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    Snd_OverrideVol(source, volume);
    Snd_Play(source, 0);
    Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
}

/* The ball comes down on the sand. */
void Sound_PlayLanding(sBall *ball) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int source;
    int volume;
    int speed;

    if (!sound->isOn) {
        return;
    }
    if (gbVisualsOnly) {
        return;
    }
    speed = ball->vel.y * -50.0f;
    if (speed < 25) {
        return;
    }
    if (speed > 400) {
        speed = 400;
    }
    volume = (f32)((speed - 25) / 375) * 70.0f;     // sic: a division of whole numbers, 0 or 70
    volume = volume * sound->effectsVolume / 100;
    source = Snd_CreateSource(BANK_SAND, Random_GetBool());
    props.position = ball->position;
    props.velocity.x = 0.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    Snd_OverrideVol(source, volume);
    Snd_Play(source, 0);
    Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
}

/* A step of a player: one foot, then the other. */
void Sound_PlayStep(const sVec3 *position, sPlayer *player) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int source;
    int volume;
    int bank;
    int step;

    if (!sound->isOn || gbVisualsOnly || !gbAnimTriggerRisingEdge) {
        return;
    }
    if (g_setup.levelArchive == LEVEL_ICE_COURT) {
        bank = BANK_ICE_COURT;
        step = gpVB_AnimTrigCurPlyr->index * 2 + 7;
    } else {
        bank = BANK_SAND;
        step = gpVB_AnimTrigCurPlyr->index * 2 + 4;
    }
    if (player->flags & PLAYER_FOOT) {
        step++;
    }
    player->flags ^= PLAYER_FOOT;
    volume = sound->effectsVolume;
    source = Snd_CreateSource(bank, step);
    props.position = *position;
    props.velocity.x = 0.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    Snd_OverrideVol(source, volume);
    Snd_Play(source, 0);
    Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
}

/* Somebody falls on the sand. `sound` is one of BANK_SAND. */
void Sound_PlayFall(const sVec3 *position, int sound) {
    sSnd3DProps props;
    int source;
    int volume;

    if (!g_sound.isOn || gbVisualsOnly || !gbAnimTriggerRisingEdge) {
        return;
    }
    volume = g_sound.effectsVolume;
    source = Snd_CreateSource(BANK_SAND, sound);
    props.position = *position;
    props.velocity.x = 0.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    Snd_OverrideVol(source, volume);
    Snd_Play(source, 0);
    Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
}

/* Once per frame. While the game is frozen, nothing starts, moves or changes its volume. */
void Sound_Update(int isFrozen, u32 time) {
    sSound *sound = &g_sound;
    sQueuedJingle *jingle = &sound->queuedJingle;
    const sVec3 *ear = &gGameRdrCam.pos;
    int i;
    int j;

    if (!isFrozen) {
        if (!sound->isPaused && sound->level != NULL) {
            Sound_UpdateEmitters();
        }
        Snd_SetListenerPos(0, ear);
        Snd_SetListenerVel(0, &g_vec3Zero);
        Snd_SetListenerMat(0, &gGameRdrCam.rot);
        Sound_UpdateWaves(time);
        if (sound->isOn) {
            for (i = 0; i < NUM_QUEUED_VOICES; i++) {
                sQueuedVoice *voice = &sound->queuedVoices[i];

                if (voice->time != NO_TIME && time >= voice->time) {
                    Sound_PlayVoice(voice->player, voice->sound, voice->isUrgent, 0);
                    voice->time = NO_TIME;
                }
            }
            if (jingle->time != NO_TIME && time >= jingle->time) {
                Sound_StartJingle(jingle->sound);
                jingle->time = NO_TIME;
            }
            for (j = 0; j < MAX_PLAYERS; j++) {
                Sound_PlaceVoice(j);
            }
        }
        if (sound->musicSource == -1) {
            sound->track = Music_ChooseTrack();
            Music_Start();
        }
        Sound_ApplyVolumes();
    }
    Snd_Update(FALSE);
}

/* The voice of a player comes from his head. */
static void Sound_PlaceVoice(int player) {
    const sVec3 *head;
    sSnd3DProps props;
    sPlayer *speaker = &g_players[player];

    if (Player_IsPresent(speaker) && speaker->speechSoundSource != -1) {
        head = &speaker->anim.pose->pos[speaker->head];
        Vec3_Copy(&props.position, head);
        props.velocity.x = speaker->facing.x;
        props.velocity.y = 0.0f;
        props.velocity.z = speaker->facing.y;
        Snd_Set3DProps(speaker->speechSoundSource, &props);
    }
}

/* Loads the sounds of a level, as SOUND_LOAD_... say. */
void Sound_Load(int levelArchive, int what) {
    if (what & SOUND_LOAD_VOICES) {
        Sound_LoadVoices();
    }
    if (what & SOUND_LOAD_LEVEL) {
        Sound_LoadLevel(levelArchive);
    }
    if (what & SOUND_LOAD_UMPIRE) {
        Sound_LoadUmpire();
    }
}

/* Stops what belongs to the level, and takes it out of memory. */
void Sound_Unload(void) {
    Sound_StopSpeech();
    Sound_StopVoices();
    Sound_StopEmitters(1);
    Sound_StopUmpire();
    Sound_UnloadUmpire();
    Sound_UnloadLevel();
    Sound_UnloadVoices();
}

/* Loads the voices of the characters that play. */
static void Sound_LoadVoices(void) {
    sSound *sound = &g_sound;
    int i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sound->voiceBanks[i] = g_characterBanks[g_setup.players[i].character];
    }
    Sound_ListVoiceBanks();
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (sound->voiceBanksToLoad[i] == -1) {
            return;
        }
        Snd_LoadBank(sound->voiceBanksToLoad[i], FALSE);
    }
}

/* Takes the voices of the characters out of memory, the last bank loaded first: see Snd_UnloadBank(). No
   player has a voice until Sound_LoadVoices(). */
static void Sound_UnloadVoices(void) {
    sSound *sound = &g_sound;
    int i;

    for (i = MAX_PLAYERS - 1; i >= 0; i--) {
        if (sound->voiceBanksToLoad[i] != -1) {
            Snd_UnloadBank(sound->voiceBanksToLoad[i]);
        }
        sound->voiceBanksToLoad[i] = sound->voiceBanks[i] = -1;
    }
}

/* Loads the voice of the umpire that the setup chose. */
static void Sound_LoadUmpire(void) {
    sSound *sound = &g_sound;

    sound->umpireBank = g_umpireBanks[g_setup.umpire];
    Snd_LoadBank(sound->umpireBank, FALSE);
}

/* Takes the voice of the umpire out of memory, if it is there. Does not stop him: see Sound_StopUmpire(). */
static void Sound_UnloadUmpire(void) {
    sSound *sound = &g_sound;

    if (sound->umpireBank != -1) {
        Snd_UnloadBank(sound->umpireBank);
        sound->umpireBank = -1;
    }
}

/* A line of the announcer: after the one that is heard, or at once. */
void Sound_PlayAnnouncer(int line, int isUrgent) {
    sSound *sound = &g_sound;
    int source;

    if (!sound->isOn) {
        return;
    }
    if (line == -1) {
        return;
    }
    source = Snd_CreateSource(BANK_ANNOUNCER, line);
    if (sound->speechSource != -1) {
        Snd_QueueNextSource(sound->speechSource, source);
        if (isUrgent) {
            Snd_Stop(sound->speechSource);
        }
        Snd_ReleaseSource(sound->speechSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->speechVolume);
    sound->speechSource = source;
}

/* The announcer says a number of the count down, from 9 to 0. */
void Sound_CountDown(u32 count, int isUrgent) {
    sSound *sound = &g_sound;
    int source;
    int line;

    if (!sound->isOn) {
        return;
    }
    switch (count) {
    case 9:
        line = 1;
        break;
    case 8:
        line = 2;
        break;
    case 7:
        line = 3;
        break;
    case 6:
        line = 4;
        break;
    case 5:
        line = 5;
        break;
    case 4:
        line = 6;
        break;
    case 3:
        line = 7;
        break;
    case 2:
        line = 8;
        break;
    case 1:
        line = 9;
        break;
    case 0:
        line = 10;
        break;
    default:
        return;
    }
    source = Snd_CreateSource(BANK_ANNOUNCER, line);
    if (sound->speechSource != -1) {
        Snd_QueueNextSource(sound->speechSource, source);
        if (isUrgent) {
            Snd_Stop(sound->speechSource);
        }
        Snd_ReleaseSource(sound->speechSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->speechVolume);
    sound->speechSource = source;
}

/* A nerd of Nerd Smash comes out. */
void Sound_PlayNerd(const sNerd *nerd) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int source;

    if (!sound->isOn) {
        return;
    }
    source = Snd_CreateSource(BANK_NERD_SMASH, g_nerdKinds[nerd->kind].sound);
    props.position = nerd->position;
    props.velocity.x = -1.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    if (sound->nerdSources[nerd->index] != -1) {
        Snd_QueueNextSource(sound->nerdSources[nerd->index], source);
        Snd_Stop(sound->nerdSources[nerd->index]);
        Snd_ReleaseSource(sound->nerdSources[nerd->index], SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->effectsVolume);
    sound->nerdSources[nerd->index] = source;
}

/* The sound of Nerd Smash while its clock is frozen. If it is on already, it starts again.
   Sound_StopNerdSmash() ends it. */
void Sound_PlayNerdSmash(void) {
    sSound *sound = &g_sound;
    int source;

    if (!sound->isOn) {
        return;
    }
    source = Snd_CreateSource(BANK_NERD_SMASH, NERD_SOUND_FROZEN);
    if (sound->nerdSmashSource != -1) {
        Snd_QueueNextSource(sound->nerdSmashSource, source);
        Snd_Stop(sound->nerdSmashSource);
        Snd_ReleaseSource(sound->nerdSmashSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->effectsVolume);
    sound->nerdSmashSource = source;
}

/* Cuts off the sound that Sound_PlayNerdSmash() has started, if there is one. */
void Sound_StopNerdSmash(void) {
    sSound *sound = &g_sound;

    if (sound->nerdSmashSource != -1) {
        Snd_Stop(sound->nerdSmashSource);
        Snd_ReleaseSource(sound->nerdSmashSource, SND_RELEASE_NOW);
        sound->nerdSmashSource = -1;
    }
}

/* The ice cracks: the sound goes by the state of the square, from 1 to 4. */
void Sound_PlayIceCrack(const sVec3 *position, u32 state) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int source;
    int index = -1;

    if (!sound->isOn) {
        return;
    }
    switch (state) {
    case 2:
        index = 3;
        break;
    case 3:
        index = 4;
        break;
    case 1:
    case 4:
        index = 2;
        break;
    }
    if (index == -1) {
        return;
    }
    source = Snd_CreateSource(BANK_ICE_COURT, index);
    props.position = *position;
    props.velocity.x = 0.0f;
    props.velocity.y = 1.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    if (sound->iceSource != -1) {
        Snd_QueueNextSource(sound->iceSource, source);
        Snd_ReleaseSource(sound->iceSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->effectsVolume);
    sound->iceSource = source;
}

/* A sound of the ice, by its number. */
void Sound_PlayIce(int index, sVec3 *position) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int source;

    if (!sound->isOn || index == -1) {
        return;
    }
    source = Snd_CreateSource(BANK_ICE_COURT, index);
    props.position = *position;
    props.velocity.x = 0.0f;
    props.velocity.y = 1.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    if (sound->iceSource != -1) {
        Snd_QueueNextSource(sound->iceSource, source);
        Snd_ReleaseSource(sound->iceSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->effectsVolume);
    sound->iceSource = source;
}

/* From metres per second. Nobody calls it. */
f32 Speed_ToKilometersPerHour(f32 speed) {
    return speed * 3600.0f * 0.001f;
}

/* Places the noise of the helicopter of the ice court. */
void Sound_PlaceHelicopter(const sVec3 *position, u32 time) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    sVec3 velocity;
    int isNew = FALSE;
    f32 seconds = (time - sound->helicopter.time) * 0.001f;

    if (seconds > 0.0f) {
        Vec3_Subtract(&velocity, position, &sound->helicopter.position);
        Vec3_ScaleBy(&velocity, 1.0f / seconds);
    } else {
        Vec3_Set(&velocity, 0.0f, 0.0f, 0.0f);
    }
    if (sound->helicopter.source == -1) {
        isNew = TRUE;
        Snd_CreateTrackedSource(BANK_ICE_COURT, 1, &sound->helicopter.source);
    }
    props.position = *position;
    props.velocity = velocity;
    Snd_Set3DProps(sound->helicopter.source, &props);
    if (isNew) {
        Snd_Play(sound->helicopter.source, 0);
        Snd_ReleaseSource(sound->helicopter.source, SND_RELEASE_WHEN_DONE);
    }
    Snd_OverrideVol(sound->helicopter.source, sound->effectsVolume);
    sound->helicopter.position = *position;
    sound->helicopter.time = time;
}

/* Places the noise of the sea plane. */
void Sound_PlacePlane(const sVec3 *position, u32 time) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    sVec3 velocity;
    int isNew = FALSE;
    f32 seconds = (time - sound->plane.time) * 0.001f;

    if (seconds > 0.0f) {
        Vec3_Subtract(&velocity, position, &sound->plane.position);
        Vec3_ScaleBy(&velocity, 1.0f / seconds);
        Vec3_NormalizeFast(&velocity);
        Vec3_ScaleBy(&velocity, 100.0f);
    } else {
        Vec3_Set(&velocity, 0.0f, 0.0f, 0.0f);
    }
    if (sound->plane.source == -1) {
        isNew = TRUE;
        Snd_CreateTrackedSource(BANK_PLANE, 0, &sound->plane.source);
    }
    props.position = *position;
    props.velocity = velocity;
    Snd_Set3DProps(sound->plane.source, &props);
    if (isNew) {
        Snd_Play(sound->plane.source, 0);
        Snd_ReleaseSource(sound->plane.source, SND_RELEASE_WHEN_DONE);
    }
    Snd_OverrideVol(sound->plane.source, sound->effectsVolume);
    sound->plane.position = *position;
    sound->plane.time = time;
}

/* Cuts off the noise of the sea plane, if it is heard. The next Sound_PlacePlane() starts it again. */
void Sound_StopPlane(void) {
    sSound *sound = &g_sound;

    if (sound->plane.source != -1) {
        Snd_Stop(sound->plane.source);
        Snd_ReleaseSource(sound->plane.source, SND_RELEASE_NOW);
        sound->plane.source = -1;
    }
}

/* Places the noise of the car. */
void Sound_PlaceCar(const sVec3 *position, u32 time) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    sVec3 velocity;
    int isNew = FALSE;
    f32 seconds = (time - sound->car.time) * 0.001f;

    if (seconds > 0.0f) {
        Vec3_Subtract(&velocity, position, &sound->car.position);
        Vec3_ScaleBy(&velocity, 1.0f / seconds);
        Vec3_NormalizeFast(&velocity);
        Vec3_ScaleBy(&velocity, 100.0f);
    } else {
        Vec3_Set(&velocity, 0.0f, 0.0f, 0.0f);
    }
    if (sound->car.source == -1) {
        isNew = TRUE;
        Snd_CreateTrackedSource(BANK_CAR, 4, &sound->car.source);
    }
    props.position = *position;
    props.velocity = velocity;
    Snd_Set3DProps(sound->car.source, &props);
    if (isNew) {
        Snd_Play(sound->car.source, 0);
        Snd_ReleaseSource(sound->car.source, SND_RELEASE_WHEN_DONE);
    }
    Snd_OverrideVol(sound->car.source, sound->effectsVolume);
    sound->car.position = *position;
    sound->car.time = time;
}

/* Cuts off the noise of the car, if it is heard. The next Sound_PlaceCar() starts it again. */
void Sound_StopCar(void) {
    sSound *sound = &g_sound;

    if (sound->car.source != -1) {
        Snd_Stop(sound->car.source);
        Snd_ReleaseSource(sound->car.source, SND_RELEASE_NOW);
        sound->car.source = -1;
    }
}

/* A line of the tutor: after the one that is heard, or at once. He names the levels too. */
void Sound_PlayTutorLine(int line, int isUrgent) {
    sSound *sound = &g_sound;
    int source;

    if (line == -1) {
        return;
    }
    source = Snd_CreateSource(BANK_TUTOR, line);
    if (sound->speechSource != -1) {
        Snd_QueueNextSource(sound->speechSource, source);
        if (isUrgent) {
            Snd_Stop(sound->speechSource);
        }
        Snd_ReleaseSource(sound->speechSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->speechVolume);
    sound->speechSource = source;
}

/* The tutor talks over a replay: how the point was won, and sometimes something more. With one of the last
   two, the crowd cheers too, though the replay has switched the sound off. */
void Sound_PlayTutorIntro(eReplayEvent first, eReplayEvent second) {
    int line;

    if (SubGame_IsTutorial(g_game.subGame)) {
        return;
    }
    switch (first) {
    case REPLAY_EVENT_NONE:
        return;
    case REPLAY_EVENT_SERVE_WON:
        line = TUTOR_SERVE_WON;
        break;
    case REPLAY_EVENT_ATTACK_WON:
        line = TUTOR_ATTACK_WON;
        break;
    case REPLAY_EVENT_BLOCK_WON:
        line = TUTOR_BLOCK_WON;
        break;
    case REPLAY_EVENT_BALL_IN:
        line = TUTOR_BALL_IN;
        break;
    case REPLAY_EVENT_BLOCK_LOST:
        line = TUTOR_BLOCK_LOST;
        break;
    case REPLAY_EVENT_SERVE_LOST:
        line = TUTOR_SERVE_LOST;
        break;
    case REPLAY_EVENT_OTHER:
        line = TUTOR_OTHER;
        break;
    default:
        return;
    }
    Sound_PlayTutorLine(line, FALSE);
    line = -1;
    switch (second) {
    case REPLAY_EVENT_NONE:
        break;
    case REPLAY_EVENT_LONG_RALLY:
        line = TUTOR_LONG_RALLY;
        break;
    case REPLAY_EVENT_9:
        if (Level_IsBeach(g_setup.levelArchive)) {
            g_sound.isOn = TRUE;
            line = 23;
            Sound_PlayCheer(g_setup.levelArchive);
            g_sound.isOn = FALSE;
        }
        break;
    case REPLAY_EVENT_10:
        if (Level_IsBeach(g_setup.levelArchive)) {
            g_sound.isOn = TRUE;
            line = 24;
            Sound_PlayCheer(g_setup.levelArchive);
            g_sound.isOn = FALSE;
        }
        break;
    default:
        return;
    }
    Sound_PlayTutorLine(line, FALSE);
}

/* Says the name of a level. */
void Sound_PlayLevelName(int levelArchive) {
    Sound_PlayTutorLine(s_levels[levelArchive].line, TRUE);
}

/* Stops the announcer and the tutor. */
void Sound_StopSpeech(void) {
    sSound *sound = &g_sound;

    if (sound->speechSource != -1) {
        Snd_Stop(sound->speechSource);
        Snd_ReleaseSource(sound->speechSource, SND_RELEASE_NOW);
        sound->speechSource = -1;
    }
}

/* Cuts off the jingles 7 and 8 of LEVEL_CAMPUS: that of its introduction, and one of those after a rally.
   Does nothing in the other levels. */
void Sound_StopLevelJingles(void) {
    if (g_setup.levelArchive == LEVEL_CAMPUS) {
        Sound_StopJingle(7);
        Sound_StopJingle(8);
    }
}

/* The voice of a player (VOICE_...): after what he is saying, or at once if it is urgent. With a `delay`, all
   that happens so many milliseconds from now. */
void Sound_PlayVoice(u32 player, int line, int isUrgent, int delay) {
    sSound *sound = &g_sound;
    sPlayer *speaker = &g_players[player];
    sSnd3DProps props;
    int source;

    if (!Player_IsPresent(speaker) || !sound->isOn || line == NO_SOUND || sound->voiceBanks[player] == -1) {
        return;
    }
    if (delay) {
        Sound_QueueVoice(player, line, isUrgent, delay);
        return;
    }
    source = Snd_CreateSource(sound->voiceBanks[player], line);
    Sound_SetVoicePitch(source);
    props.position = *SkelPose_GetBone(speaker->anim.pose, speaker->head);
    props.velocity.x = speaker->facing.x;
    props.velocity.y = 0.0f;
    props.velocity.z = speaker->facing.y;
    Snd_Set3DProps(source, &props);
    if (speaker->speechSoundSource != -1) {
        Snd_QueueNextSource(speaker->speechSoundSource, source);
        if (isUrgent) {
            Snd_Stop(speaker->speechSoundSource);
        }
        Snd_ReleaseSource(speaker->speechSoundSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->speechVolume);
    Sound_SetVoiceVolume(source);
    speaker->speechSoundSource = source;
}

/* Stops every voice, and forgets those that were to come. */
void Sound_StopVoices(void) {
    sSound *sound = &g_sound;
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        Sound_StopVoice(i);
    }
    for (i = 0; i < NUM_QUEUED_VOICES; i++) {
        sound->queuedVoices[i].time = NO_TIME;
    }
}

/* Cuts off what a player is saying, and forgets what he was to say later. */
void Sound_StopVoice(u32 player) {
    sSound *sound = &g_sound;
    sPlayer *speaker = &g_players[player];
    u32 i;

    if (speaker->speechSoundSource != -1) {
        Snd_Stop(speaker->speechSoundSource);
        Snd_ReleaseSource(speaker->speechSoundSource, SND_RELEASE_NOW);
        speaker->speechSoundSource = -1;
    }
    for (i = 0; i < NUM_QUEUED_VOICES; i++) {
        sQueuedVoice *voice = &sound->queuedVoices[i];

        if (player == voice->player) {
            voice->time = NO_TIME;
        }
    }
}

void Sound_PlayFirstVoice(int player, int isUrgent) {
    Sound_PlayVoice(player, VOICE_PREMATCH, isUrgent, 0);
}

/* The voice of one of the two of a team, by lot. */
void Sound_PlayTeamVoice(int team, int line, int isUrgent, int delay) {
    Sound_PlayVoice((team << 1) | Random_GetBool(), line, isUrgent, delay);
}

/* A player makes an effort: now and then it is heard. */
void Sound_PlayStrain(u32 player) {
    if (Random_GetUnsignedRange(0, 2) == 1) {
        Sound_PlayVoice(player, VOICE_GRUNT, TRUE, 0);
    }
}

/* Starts the emitters of the level with this number, of those that wait to be told. */
void Sound_StartEmitter(int index) {
    sSound *sound = &g_sound;
    sSoundEmitter *emitter;
    int i;

    if (!sound->isOn) {
        return;
    }
    if (sound->level == NULL) {
        return;
    }
    for (i = 0; i < sound->level->numEmitters; i++) {
        emitter = &sound->level->emitters[i];
        if (emitter->kind == EMITTER_STARTED && index == emitter->sound) {
            emitter->flags |= EMITTER_FLAG_ON;
        }
    }
}

/* Turns off the emitters of the level with this number, of those that Sound_StartEmitter() starts, and cuts
   off their sounds. Nothing calls it. */
void Sound_StopEmitter(int index) {
    sSound *sound = &g_sound;
    sSoundEmitter *emitter;
    int i;

    if (sound->level == NULL) {
        return;
    }
    for (i = 0; i < sound->level->numEmitters; i++) {
        emitter = &sound->level->emitters[i];
        if (emitter->kind == EMITTER_STARTED && index == emitter->sound) {
            if (emitter->source != -1) {
                Snd_Stop(emitter->source);
                Snd_ReleaseSource(emitter->source, SND_RELEASE_NOW);
                emitter->source = -1;
            }
            emitter->flags &= ~EMITTER_FLAG_ON;
        }
    }
}

/* Turns off the emitters of the level that Sound_StartEmitter() starts. What they play goes on to its end,
   unless `isCut` is set: then it stops, and so does the sound of Sound_PlayLevel(). */
void Sound_StopEmitters(int isCut) {
    sSound *sound = &g_sound;
    sSoundEmitter *emitter;
    int i;

    if (sound->level == NULL) {
        return;
    }
    for (i = 0; i < sound->level->numEmitters; i++) {
        emitter = &sound->level->emitters[i];
        if (emitter->kind == EMITTER_STARTED) {
            if (emitter->source != -1 && isCut) {
                Snd_Stop(emitter->source);
                Snd_ReleaseSource(emitter->source, SND_RELEASE_NOW);
                emitter->source = -1;
            }
            emitter->flags &= ~EMITTER_FLAG_ON;
        }
    }
    if (sound->levelSource != -1 && isCut) {
        Snd_Stop(sound->levelSource);
        Snd_ReleaseSource(sound->levelSource, SND_RELEASE_NOW);
        sound->levelSource = -1;
    }
}

/* A sound of the bank of the level that comes from nowhere: the crowd, as a rule. */
void Sound_PlayLevel(int index, int isUrgent) {
    sSound *sound = &g_sound;
    int source;

    if (!sound->isOn) {
        return;
    }
    if (sound->level == NULL) {
        return;
    }
    source = Snd_CreateSource(sound->levelBank, index);
    if (sound->levelSource != -1) {
        Snd_QueueNextSource(sound->levelSource, source);
        if (isUrgent) {
            Snd_Stop(sound->levelSource);
        }
        Snd_ReleaseSource(sound->levelSource, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->effectsVolume);
    sound->levelSource = source;
}

/* What is heard when a level is shown: the crowd in two of them, in the campus with a jingle a second later,
   and in the other six one emitter, at random. */
void Sound_PlayLevelIntro(int levelArchive) {
    int emitter;

    switch (levelArchive) {
    case LEVEL_VENICE_BEACH:
        Sound_PlayLevel(5, TRUE);
        return;
    case LEVEL_CAMPUS:
        Sound_PlayLevel(0, TRUE);
        Sound_QueueJingle(7, 1000);
        return;
    case LEVEL_PIER:
        emitter = Random_GetRange(6, 9);
        break;
    case LEVEL_RESORT:
        emitter = Random_GetRange(8, 11);
        break;
    case LEVEL_MARINA:
        emitter = Random_GetRange(5, 8);
        break;
    case LEVEL_SILVERSANDS:
    case LEVEL_THEME_PARK:
    case LEVEL_HOTEL_PLAZA:
        emitter = Random_GetRange(4, 7);
        break;
    default:
        return;
    }
    Sound_StartEmitter(emitter);
}

/* Before each serve. */
void Sound_PlayBeforeServe(int levelArchive) {
    switch (levelArchive) {
    case LEVEL_VENICE_BEACH:
        if (Random_GetBool()) {
            Sound_PlayLevel(6, TRUE);
        } else {
            Sound_PlayLevel(1, TRUE);
        }
        break;
    case LEVEL_CAMPUS:
        Sound_StartEmitter(3);
        Sound_StartEmitter(4);
        Sound_StartEmitter(5);
        Sound_StartJingle(1);
        break;
    case LEVEL_PIER:
        Sound_StartEmitter(Random_GetUnsignedRange(6, 9));
        break;
    case LEVEL_RESORT:
        Sound_StartEmitter(Random_GetUnsignedRange(8, 11));
        break;
    case LEVEL_MARINA:
        Sound_StartEmitter(Random_GetUnsignedRange(5, 8));
        break;
    case LEVEL_SILVERSANDS:
    case LEVEL_THEME_PARK:
        Sound_StartEmitter(Random_GetUnsignedRange(4, 7));
        break;
    case LEVEL_HOTEL_PLAZA:
        Sound_StartEmitter(Random_GetUnsignedRange(4, 7));
        break;
    }
}

/* A rally is over, or its replay is on: the crowd cheers. */
void Sound_PlayCheer(int levelArchive) {
    int first;

    switch (levelArchive) {
    case LEVEL_VENICE_BEACH:
        if (Random_GetUnsignedRange(0, 10) < 4) {
            Sound_PlayLevel(1, TRUE);
        }
        Sound_PlayLevel(5, TRUE);
        Sound_StartEmitter(2);
        Sound_StartEmitter(3);
        Sound_StartEmitter(4);
        return;
    case LEVEL_CAMPUS: {
        u16 jingle = Random_GetUnsignedRange(0, 2);

        Sound_StartEmitter(3);
        Sound_StartEmitter(4);
        Sound_StartEmitter(5);
        Sound_StartEmitter(6);
        if (jingle == 0) {
            Sound_StartJingle(8);
        }
        if (Random_GetBool()) {
            Sound_StartJingle(1);
        }
        return;
    }
    case LEVEL_PIER:
        first = 6;
        break;
    case LEVEL_RESORT:
        first = 8;
        break;
    case LEVEL_MARINA:
        first = 5;
        break;
    case LEVEL_SILVERSANDS:
    case LEVEL_THEME_PARK:
    case LEVEL_HOTEL_PLAZA:
        first = 4;
        break;
    default:
        return;
    }
    Random_GetUnsignedRange(0, 3);              // its result is not used
    Sound_StartEmitter(first++);
    Sound_StartEmitter(first++);
    Sound_StartEmitter(first++);
    Sound_StartEmitter(first);
}

/* The emitter of the waves of the level, or -1 (invented name). */
int Sound_FindWaves(void) {
    int i;
    sSound *sound = &g_sound;
    sLevelSounds *level = sound->level;

    if (level == NULL) {
        return -1;
    }
    for (i = 0; i < level->numEmitters; i++) {
        if (level->emitters[i].kind == EMITTER_WAVES) {
            return i;
        }
    }
    return -1;
}

/* The waves come and go, every ten seconds. */
void Sound_UpdateWaves(u32 time) {
    sLevelSounds *level = g_sound.level;
    sWaves *waves = &g_sound.waves;
    int index = waves->emitter;
    sSoundEmitter *emitter;
    u32 angle;

    if (level == NULL || index == -1) {
        return;
    }
    emitter = &level->emitters[index];
    emitter->flags |= EMITTER_FLAG_SCALED;
    angle = time % WAVES_PERIOD * 65536 / WAVES_PERIOD;
    if (waves->base < waves->range) {
        waves->range = waves->base;
    }
    emitter->volumeScale = waves->base + Angle_Cos(angle) * waves->range;
    if (emitter->volumeScale < 0.0f) {
        emitter->volumeScale = 0.0f;
    }
}

void Waves_Reset(void) {
    g_sound.waves.base = 0.25f;
    g_sound.waves.range = 0.22f;
}

/* The waves get louder, as a rally goes on. */
void Waves_GetLouder(void) {
    sWaves *waves = &g_sound.waves;

    waves->base += Random_GetFloat() * 0.25f;
    if (waves->base > 2.3f) {
        waves->base = 2.3f;
    }
}

/* The sound that an animation asks for. */
void Sound_PlayAnimEvent(void) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    u32 index;
    int source;

    if (!sound->isOn || !gbAnimTriggerRisingEdge) {
        return;
    }
    index = gpAnimCurrentTrigger->u.sound;
    if (index >= NUM_EVENT_SOUNDS) {
        return;
    }
    if (g_eventSounds[index].bank == BANK_VOICES) {
        Sound_PlayVoice(gpVB_AnimTrigCurPlyr->index, g_eventSounds[index].sound, TRUE, 0);
        return;
    }
    if (g_eventSounds[index].bank == BANK_BALL && g_eventSounds[index].sound == 17
        && !g_game.playerMode->isServing(gpVB_AnimTrigCurPlyr)) {
        return;
    }
    if (g_eventSounds[index].bank == BANK_BALL && g_game.time - sound->lastEventTime < 1000) {
        return;
    }
    sound->lastEventTime = g_game.time;
    source = Snd_CreateSource(g_eventSounds[index].bank, g_eventSounds[index].sound);
    Snd_Play(source, 0);
    Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
    // The place is worked out, but never given to the source
    Vec3_Copy(&props.position, &gpVB_AnimTrigCurPlyr->position);
    props.velocity.x = 0.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
}

/* The voice of the umpire: after what he is saying, or at once. */
void Sound_PlayUmpire(int line, int isUrgent) {
    sSound *sound = &g_sound;
    sSnd3DProps props;
    int source;

    if (!sound->isOn) {
        return;
    }
    if (line == NO_SOUND) {
        return;
    }
    if (sound->umpireBank == -1) {
        return;
    }
    source = Snd_CreateSource(sound->umpireBank, line);
    Vec3_Copy(&props.position, &gUmpire.position);
    props.velocity.x = 0.0f;
    props.velocity.y = 0.0f;
    props.velocity.z = 0.0f;
    Snd_Set3DProps(source, &props);
    if (gUmpire.source != -1) {
        Snd_QueueNextSource(gUmpire.source, source);
        if (isUrgent) {
            Snd_Stop(gUmpire.source);
        }
        Snd_ReleaseSource(gUmpire.source, SND_RELEASE_WHEN_DONE);
    } else {
        Snd_Play(source, 0);
    }
    Snd_OverrideVol(source, sound->speechVolume);
    gUmpire.source = source;
}

/* Cuts off what the umpire is saying, and a line that waits for it to end. Does nothing if he is silent. */
void Sound_StopUmpire(void) {
    if (gUmpire.source != -1) {
        Snd_Stop(gUmpire.source);
        Snd_ReleaseSource(gUmpire.source, SND_RELEASE_NOW);
        gUmpire.source = -1;
    }
}

/* A sound of the menus: SND_MENU_... */
void Sound_PlayMenu(int index) {
    int source = Snd_CreateSource(BANK_MENUS, index);

    Snd_Play(source, 0);
    Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
}

/* Sends the volume of the music again. The other two calls do nothing, because the volumes are the same as
   before. */
void Sound_ApplyVolumes(void) {
    Sound_SetMusicVolume(g_sound.musicVolume);
    Sound_SetEffectsVolume(g_sound.effectsVolume);
    Sound_SetSpeechVolume(g_sound.speechVolume);
}

/* Sets the volume of the music, from 0 to 100, and sends it. It is never as loud as the rest: 100 is sent as
   60. */
void Sound_SetMusicVolume(u8 volume) {
    if (volume > MAX_VOLUME) {
        volume = MAX_VOLUME;
    }
    g_sound.musicVolume = volume;
    Snd_SetGroupVol(GROUP_MUSIC, (u8)(volume / 100.0f * 60.0f));
}

/* Sets the volume of the effects, from 0 to 100. Sends it only if it is another one. */
void Sound_SetEffectsVolume(u8 volume) {
    sSound *sound = &g_sound;

    if (volume == sound->effectsVolume) {
        return;
    }
    if (volume > MAX_VOLUME) {
        volume = MAX_VOLUME;
    }
    Snd_SetGroupVol(GROUP_EFFECTS_1, volume);
    Snd_SetGroupVol(GROUP_EFFECTS_2, volume);
    sound->effectsVolume = volume;
}

/* Sets the volume of the speech, from 0 to 100. Sends it only if it is another one. */
void Sound_SetSpeechVolume(u8 volume) {
    sSound *sound = &g_sound;

    if (volume == sound->speechVolume) {
        return;
    }
    if (volume > MAX_VOLUME) {
        volume = MAX_VOLUME;
    }
    Snd_SetGroupVol(GROUP_SPEECH_1, volume);
    Snd_SetGroupVol(GROUP_SPEECH_2, volume);
    sound->speechVolume = volume;
}

/* Starts the track of music that was chosen. */
void Music_Start(void) {
    sSound *sound = &g_sound;

    if (sound->track == -1) {
        return;
    }
    if (sound->musicSource != -1) {
        Snd_Stop(sound->musicSource);
        Snd_ReleaseSource(sound->musicSource, SND_RELEASE_NOW);
        sound->musicSource = -1;
    }
    sound->musicStartTime = Timer_GetTime();
    Snd_CreateTrackedSource(BANK_MUSIC, sound->tracks[sound->track].track, &sound->musicSource);
    if (sound->musicSource != -1) {
        Snd_Play(sound->musicSource, 0);
        Snd_ReleaseSource(sound->musicSource, SND_RELEASE_WHEN_DONE);
    }
}

/* Starts the sounds of the level that are heard once, with this number. */
void Sound_StartJingle(int index) {
    sSound *sound = &g_sound;
    sSoundEmitter *emitter;
    int i;

    if (!sound->isOn) {
        return;
    }
    if (sound->level == NULL) {
        return;
    }
    for (i = 0; i < sound->level->numEmitters; i++) {
        emitter = &sound->level->emitters[i];
        if (emitter->kind == EMITTER_ONCE && index == emitter->sound) {
            emitter->flags |= EMITTER_FLAG_ON;
            emitter->flags &= ~EMITTER_FLAG_PLAYED;
        }
    }
}

/* Turns off the sounds of the level that are heard once, with this number, and cuts them off. One that
   Sound_QueueJingle() has set for later still starts. */
void Sound_StopJingle(int index) {
    sSound *sound = &g_sound;
    int i;

    if (sound->level == NULL) {
        return;
    }
    for (i = 0; i < sound->level->numEmitters; i++) {
        sSoundEmitter *emitter = &sound->level->emitters[i];

        if (emitter->kind == EMITTER_ONCE && index == emitter->sound) {
            emitter->flags &= ~EMITTER_FLAG_ON;
            emitter->flags |= EMITTER_FLAG_PLAYED;
            if (emitter->source != -1) {
                Snd_Stop(emitter->source);
                Snd_ReleaseSource(emitter->source, SND_RELEASE_NOW);
                emitter->source = -1;
            }
        }
    }
}

/* Takes the file with the sounds of the level. Those that nothing has to start begin at once. */
void Sound_SetLevel(sLevelSounds *sounds) {
    sSound *sound = &g_sound;
    int i;

    sound->level = sounds;
    for (i = 0; i < sound->level->numEmitters; i++) {
        sSoundEmitter *emitter = &sound->level->emitters[i];

        emitter->source = -1;
        if (emitter->kind == EMITTER_STARTED || emitter->kind == EMITTER_ONCE) {
            emitter->flags = 0;
        } else {
            emitter->flags = EMITTER_FLAG_ON;
        }
    }
    sound->waves.emitter = Sound_FindWaves();
}

/* Starts to load the bank of a level, which goes on over the next frames. Where its sounds are heard comes
   from a file, by Sound_SetLevel(). */
void Sound_LoadLevel(int levelArchive) {
    sSound *sound = &g_sound;

    sound->levelBank = s_levels[levelArchive].bank;
    if (sound->levelBank != -1) {
        Snd_LoadBank(sound->levelBank, FALSE);
    }
}

/* Cuts off the emitters of the level, forgets them, and takes the bank of the level out of memory. levelBank
   keeps its number. The sound of Sound_PlayLevel() is not stopped here: Sound_StopEmitters(1) does that. */
static void Sound_UnloadLevel(void) {
    sSound *sound = &g_sound;

    if (sound->level != NULL) {
        int i;

        for (i = 0; i < sound->level->numEmitters; i++) {
            sSoundEmitter *emitter = &sound->level->emitters[i];

            if (emitter->source != -1) {
                Snd_Stop(emitter->source);
                Snd_ReleaseSource(emitter->source, SND_RELEASE_NOW);
                emitter->source = -1;
            }
        }
    }
    if (sound->levelBank != -1) {
        Snd_UnloadBank(sound->levelBank);
    }
    sound->level = NULL;
}

/* The point of a box that is nearest to another point. */
void Box_GetNearestPoint(sVec3 *out, const sVec3 *point, const sSoundRegion *box) {
    sVec3 toPoint;
    sVec3 center;
    f32 x;
    f32 y;
    f32 z;

    center.x = box->mat.pos.x;
    center.y = box->mat.pos.y;
    center.z = box->mat.pos.z;
    Vec3_Subtract(&toPoint, point, &center);
    x = Vec3_Dot(&toPoint, &box->mat.rot.rows[0]);
    y = Vec3_Dot(&toPoint, &box->mat.rot.rows[1]);
    z = Vec3_Dot(&toPoint, &box->mat.rot.rows[2]);
    if (x > box->size.x) {
        x = box->size.x;
    } else if (x < -box->size.x) {
        x = -box->size.x;
    }
    if (y > box->size.y) {
        y = box->size.y;
    } else if (y < -box->size.y) {
        y = -box->size.y;
    }
    if (z > box->size.z) {
        z = box->size.z;
    } else if (z < -box->size.z) {
        z = -box->size.z;
    }
    *out = center;
    // From the center to that point, one axis of the box after the other
    {
        sVec3 step;

        Vec3_Scale(&step, &box->mat.rot.rows[0], x);
        Vec3_Offset(out, &step);
        Vec3_Scale(&step, &box->mat.rot.rows[1], y);
        Vec3_Offset(out, &step);
        Vec3_Scale(&step, &box->mat.rot.rows[2], z);
        Vec3_Offset(out, &step);
    }
}

/* How far a point is from a box, along the axis where it is farthest out. Less than 0 inside. */
f32 Box_GetDistance(const sVec3 *point, const sSoundRegion *box) {
    sVec3 toPoint;
    sVec3 center;
    f32 x;
    f32 y;
    f32 z;

    center.x = box->mat.pos.x;
    center.y = box->mat.pos.y;
    center.z = box->mat.pos.z;
    Vec3_Subtract(&toPoint, point, &center);
    x = Float_Abs(Vec3_Dot(&toPoint, &box->mat.rot.rows[0])) - box->size.x;
    y = Float_Abs(Vec3_Dot(&toPoint, &box->mat.rot.rows[1])) - box->size.y;
    z = Float_Abs(Vec3_Dot(&toPoint, &box->mat.rot.rows[2])) - box->size.z;
    if (x > y) {
        if (x > z) {
            return x;
        } else {
            return z;
        }
    } else {
        if (y > z) {
            return y;
        } else {
            return z;
        }
    }
}

/* How far a point is from a sphere. Less than 0 inside. */
f32 Sphere_GetDistance(const sVec3 *point, const sSoundRegion *sphere) {
    sVec3 toPoint;
    sVec3 center;

    center.x = sphere->mat.pos.x;
    center.y = sphere->mat.pos.y;
    center.z = sphere->mat.pos.z;
    Vec3_Subtract(&toPoint, point, &center);
    return Vec3_GetLength(&toPoint) - sphere->size.x;
}

/* Starts, stops and places the sounds of the level, as the camera moves. */
static void Sound_UpdateEmitters(void) {
    sLevelSounds *level = g_sound.level;
    int reverb[MAX_LISTENERS];
    sVec3 ear;
    sSnd3DProps props;
    sSnd3DProps nearest;
    int i;
    int j;
    int k;

    if (level == NULL) {
        return;
    }
    reverb[0] = 0;
    reverb[1] = 0;
    for (i = 0; i < level->numEmitters; i++) {
        sSoundEmitter *emitter = &level->emitters[i];
        f32 outer = 0.0f;
        f32 inner;

        if (!(emitter->flags & EMITTER_FLAG_ON)) {
            continue;
        }
        if (emitter->isReverb) {
            for (j = 0; j < NUM_LISTENERS; j++) {
                if (reverb[j] != 0) {
                    continue;
                }
                ear = gGameRdrCam.pos;
                switch (emitter->outer.shape) {
                case REGION_BOX:
                    outer = Box_GetDistance(&ear, &emitter->outer);
                    break;
                case REGION_SPHERE:
                    outer = Sphere_GetDistance(&ear, &emitter->outer);
                    break;
                }
                if (outer < 0.0f) {
                    inner = 0.0f;
                    switch (emitter->inner.shape) {
                    case REGION_BOX:
                        inner = Box_GetDistance(&ear, &emitter->inner);
                        break;
                    case REGION_SPHERE:
                        inner = Sphere_GetDistance(&ear, &emitter->inner);
                        break;
                    }
                    if (inner < 0.0f) {
                        reverb[j] = emitter->volume;
                    } else {
                        reverb[j] = emitter->volume * (outer / (outer - inner));
                    }
                }
            }
        } else {
            f32 distance = 0.0f;

            for (k = 0; k < NUM_LISTENERS; k++) {
                ear = gGameRdrCam.pos;
                switch (emitter->outer.shape) {
                case REGION_BOX:
                    distance = Box_GetDistance(&ear, &emitter->outer);
                    break;
                case REGION_SPHERE:
                    distance = Sphere_GetDistance(&ear, &emitter->outer);
                    break;
                }
                if (distance < 0.0f) {
                    int isNew = FALSE;

                    if (emitter->source == -1) {
                        if (emitter->bank == -1 && emitter->sound == -1) {
                            continue;
                        }
                        if (emitter->kind == EMITTER_ONCE && (emitter->flags & EMITTER_FLAG_PLAYED)) {
                            continue;
                        }
                        Snd_CreateTrackedSource(emitter->bank, emitter->sound, &emitter->source);
                        if (emitter->outer.shape == REGION_SPHERE && emitter->isAtCenter) {
                            Snd_OverrideMaxDistance(emitter->source, emitter->outer.size.x);
                        }
                        if (emitter->source == -1) {
                            continue;
                        }
                        isNew = TRUE;
                    }
                    if (emitter->isPlaced) {
                        int volume = emitter->volume;
                        if (isNew && emitter->isAtCenter) {
                            props.position.x = emitter->inner.mat.pos.x;
                            props.position.y = emitter->inner.mat.pos.y;
                            props.position.z = emitter->inner.mat.pos.z;
                            props.velocity.x = 0.0f;
                            props.velocity.y = 0.0f;
                            props.velocity.z = 0.0f;
                            Snd_Set3DProps(emitter->source, &props);
                        }
                        if (emitter->flags & EMITTER_FLAG_SCALED) {
                            volume = volume * emitter->volumeScale;
                        }
                        Snd_OverrideVol(emitter->source, volume);
                        if (!emitter->isAtCenter && emitter->inner.shape == REGION_BOX) {
                            nearest.velocity.x = 0.0f;
                            nearest.velocity.y = 0.0f;
                            nearest.velocity.z = 0.0f;
                            Box_GetNearestPoint(&nearest.position, &ear, &emitter->inner);
                            Snd_Set3DProps(emitter->source, &nearest);
                        }
                    } else {
                        int volume;

                        inner = 0.0f;
                        switch (emitter->inner.shape) {
                        case REGION_BOX:
                            inner = Box_GetDistance(&ear, &emitter->inner);
                            break;
                        case REGION_SPHERE:
                            inner = Sphere_GetDistance(&ear, &emitter->inner);
                            break;
                        }
                        if (inner > 0.0f) {
                            volume = (u8)(emitter->volume * (distance / (distance - inner)));
                        } else {
                            volume = emitter->volume;
                        }
                        if (emitter->flags & EMITTER_FLAG_SCALED) {
                            volume = volume * emitter->volumeScale;
                        }
                        if (volume > MAX_VOLUME) {
                            volume = MAX_VOLUME;
                        }
                        Snd_OverrideVol(emitter->source, volume);
                    }
                    if (isNew) {
                        Snd_Play(emitter->source, 0);
                        Snd_ReleaseSource(emitter->source, SND_RELEASE_WHEN_DONE);
                        emitter->flags |= EMITTER_FLAG_PLAYED;
                    }
                } else if (emitter->source != -1) {
                    Snd_Stop(emitter->source);
                    Snd_ReleaseSource(emitter->source, SND_RELEASE_NOW);
                    emitter->source = -1;
                    if (emitter->kind == EMITTER_ONCE) {
                        emitter->flags &= ~EMITTER_FLAG_ON;
                    }
                }
            }
        }
    }
    Snd_SetListenerReverbLevel(0, reverb[0]);
}

/* Lists the banks of the voices in sSound.voiceBanksToLoad, each one once, for two players may have the same
   character: from the lowest number to the highest, and then -1. */
static void Sound_ListVoiceBanks(void) {
    u32 i;
    u32 j;
    int bank;
    sSound *sound = &g_sound;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sound->voiceBanksToLoad[i] = sound->voiceBanks[i];
    }
    for (i = 0; i < MAX_PLAYERS - 1; i++) {
        for (j = i + 1; j < MAX_PLAYERS; j++) {
            if (sound->voiceBanksToLoad[j] == sound->voiceBanksToLoad[i]) {
                sound->voiceBanksToLoad[j] = -1;
            }
        }
    }
    for (i = 0; i < MAX_PLAYERS - 1; i++) {
        for (j = i + 1; j < MAX_PLAYERS; j++) {
            if ((u32)sound->voiceBanksToLoad[j] < (u32)sound->voiceBanksToLoad[i]) {
                bank = sound->voiceBanksToLoad[i];
                sound->voiceBanksToLoad[i] = sound->voiceBanksToLoad[j];
                sound->voiceBanksToLoad[j] = bank;
            }
        }
    }
}

/* A voice for later. There is room for two: the third takes the place of the first. */
void Sound_QueueVoice(u32 player, int line, int isUrgent, int delay) {
    sSound *sound = &g_sound;
    sQueuedVoice *voice;

    sound->lastQueuedVoice = (sound->lastQueuedVoice + 1) % NUM_QUEUED_VOICES;
    voice = &sound->queuedVoices[sound->lastQueuedVoice];
    voice->isUrgent = isUrgent;
    voice->sound = line;
    voice->player = player;
    voice->time = g_game.time + delay;
}

/* Starts a jingle later, in milliseconds. There is room for one: another call takes its place. */
void Sound_QueueJingle(int index, int delay) {
    sSound *sound = &g_sound;

    sound->queuedJingle.sound = index;
    sound->queuedJingle.time = g_game.time + delay;
}

/* The pitch of a voice: 256 is its own, and it is a little higher or lower each time. Two cheats make it much
   higher, or much lower. */
void Sound_SetVoicePitch(int source) {
    int pitch = Random_GetUnsignedRange(236, 276);

    if (g_cheats & CHEAT_MOUSE) {
        pitch += 120;
    } else if (g_cheats & CHEAT_HORSE) {
        pitch -= 120;
    }
    Snd_SetPitch(source, pitch);
}

/* The volume of a voice: that of the speech, up to 5 more or less, at random. */
void Sound_SetVoiceVolume(int source) {
    sSound *sound = &g_sound;
    s8 volume = sound->speechVolume - (Random_GetUnsignedRange(0, 10) - 5);

    if (volume > MAX_VOLUME) {
        volume = MAX_VOLUME;
    }
    if (volume < 0) {
        volume = 0;
    }
    Snd_OverrideVol(source, volume);
}

/* Draws one of the tracks that the level allows and the player has not turned off: not the one that has
   just played. -1 if there is none. */
int Music_ChooseTrack(void) {
    sSound *sound = &g_sound;
    int track = sound->track;
    u32 numOn;
    int choice;
    u32 i;

    if (sound->numChoices == 0) {
        return -1;
    }
    for (i = 0; i < NUM_MUSIC_TRACKS; i++) {
        g_musicTracks[i].isOn = gCurrentProfile.tracks & (1 << i);
    }
    numOn = Music_CountTracksOn();
    if (numOn == 0) {
        return -1;
    }
    if (numOn == 1) {
        i = 0;
        do {
            choice = sound->choices[i++];
        } while (!sound->tracks[choice].isOn);
        track = choice;
    } else {
        while (sound->track == track) {
            choice = sound->choices[Random_GetUnsignedRange(0, sound->numChoices - 1)];
            if (sound->tracks[choice].isOn) {
                track = choice;
            }
        }
    }
    return track;
}

int Music_GetLevelTrack(int levelArchive) {
    return s_levels[levelArchive].track;
}

/* Takes a track, or another if the player has turned it off. */
static inline void Music_SetTrack(sSound *sound, int track) {
    if (sound->tracks[track].isOn) {
        sound->track = track;
    } else {
        int chosen = Music_ChooseTrack();
        if (chosen == -1) {
            sound->track = -1;
            Snd_Stop(sound->musicSource);
            Snd_ReleaseSource(sound->musicSource, SND_RELEASE_NOW);
        }
        sound->track = chosen;
    }
}

/* Changes the music: MUSIC_... */
void Music_Set(int kind, int levelArchive) {
    sSound *sound = &g_sound;
    int track;

    sound->musicKind = kind;
    switch (kind) {
    case MUSIC_NONE:
        sound->track = -1;
        Snd_Stop(sound->musicSource);
        Snd_ReleaseSource(sound->musicSource, SND_RELEASE_NOW);
        Music_ClearChoices();
        return;
    case MUSIC_MENUS:
        sound->track = TRACK_MENUS;
        sound->choices = &s_nerdSmashTracks[6];
        sound->numChoices = 1;
        sound->choicesKind = 1;
        break;
    case MUSIC_LOADING:
        sound->track = TRACK_LOADING;
        sound->choices = &s_nerdSmashTracks[7];
        sound->numChoices = 1;
        sound->choicesKind = 2;
        break;
    case MUSIC_NEW_CHALLENGER:
        sound->track = TRACK_HOUSE;
        Music_ClearChoices();
        break;
    case MUSIC_WIN:
        sound->track = TRACK_MATCH_1;
        Music_ClearChoices();
        break;
    case MUSIC_LOSE:
        sound->track = TRACK_MATCH_1;
        Music_ClearChoices();
        break;
    case MUSIC_CONTINUE:
        sound->track = TRACK_MATCH_2;
        Music_ClearChoices();
        break;
    case MUSIC_GAME_OVER:
        sound->track = TRACK_MATCH_3;
        Music_ClearChoices();
        break;
    case MUSIC_HOUSE_INTRO:
        sound->track = TRACK_HOUSE_INTRO;
        Music_ClearChoices();
        break;
    case MUSIC_HOUSE:
        track = Music_GetLevelTrack(levelArchive);
        sound->choices = s_houseTracks;
        sound->numChoices = 11;
        sound->choicesKind = 4;
        Music_SetTrack(sound, track);
        break;
    case MUSIC_LEVEL:
        track = Music_GetLevelTrack(levelArchive);
        Music_SetChoices(g_setup.levelArchive);
        Music_SetTrack(sound, track);
        break;
    }
    Music_Start();
}

/* The tracks that may be heard in this kind of game. */
void Music_SetChoices(int levelArchive) {
    sSound *sound = &g_sound;

    if (g_game.subGame != SUB_GAME_NONE) {
        switch (g_game.subGame) {
        case SUB_GAME_BEACH_BOWLS:
            sound->choices = s_bowlsTracks;
            sound->numChoices = 4;
            sound->choicesKind = 5;
            break;
        case SUB_GAME_MATCH:
            sound->choices = s_iceCourtTracks;
            sound->numChoices = 6;
            sound->choicesKind = 6;
            break;
        case SUB_GAME_NERD_SMASH:
            sound->choices = s_nerdSmashTracks;
            sound->numChoices = 6;
            sound->choicesKind = 7;
            break;
        default:
            sound->choices = s_matchTracks;
            sound->numChoices = 9;
            sound->choicesKind = 3;
            break;
        }
    } else {
        sound->choices = s_matchTracks;
        sound->numChoices = 9;
        sound->choicesKind = 3;
    }
}

/* No track is chosen when the one that plays ends. */
void Music_ClearChoices(void) {
    g_sound.numChoices = 0;
    g_sound.choicesKind = 0;
}

/* How many of the tracks that may be chosen now (sSound.choices) the player has left on. sTrack.isOn has to
   be up to date: Music_ChooseTrack() sees to it. */
int Music_CountTracksOn(void) {
    sSound *sound = &g_sound;
    int count = 0;
    u32 i;

    for (i = 0; i < sound->numChoices; i++) {
        if (sound->tracks[sound->choices[i]].isOn) {
            count++;
        }
    }
    return count;
}

/* Chooses SOUND_SURROUND, SOUND_STEREO or SOUND_MONO. */
void Sound_SetOutput(u32 mode) {
    switch (mode) {
    case SOUND_SURROUND:
        Snd_SetMode(SND_MODE_SURROUND);
        break;
    case SOUND_STEREO:
        Snd_SetMode(SND_MODE_STEREO);
        break;
    case SOUND_MONO:
        Snd_SetMode(SND_MODE_MONO);
        break;
    }
}

void Sound_Pause(void) {
    Snd_PauseAll();
    Snd_Update(TRUE);
    g_sound.isPaused = TRUE;
}

void Sound_Unpause(void) {
    Snd_UnpauseAll();
    Snd_Update(TRUE);
    g_sound.isPaused = FALSE;
}
