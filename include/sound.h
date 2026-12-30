// sound.h -- the sounds of the game: the ball, the voices, the level and the music, over snd.h
//
// Names are invented unless noted.

#ifndef SOUND_H
#define SOUND_H

#include "common.h"
#include "court.h"
#include "game.h"
#include "nerd.h"
#include "player.h"
#include "vec.h"

// What a player says, for Sound_PlayVoice(): sounds of his own bank. The names are those of the prototype,
// with VOICE_ for SND_BVB_PLYR_
enum {
    VOICE_PREMATCH,
    VOICE_MINE,
    VOICE_YOURS,
    VOICE_GRUNT,
    VOICE_POINTWIN,
    VOICE_POINTLOSE,
    VOICE_MATCHWIN,
    VOICE_MATCHLOSE,
    VOICE_SCREAM,
    VOICE_SPIKE
};

// What the umpire says, for Sound_PlayUmpire(). The names are those of the prototype, with UMPIRE_SAYS_ for
// SND_BVB_UMP_
enum {
    UMPIRE_SAYS_FOUL,
    UMPIRE_SAYS_MATCHPOINT,
    UMPIRE_SAYS_DEUCE,
    UMPIRE_SAYS_TIMEOUT2,
    UMPIRE_SAYS_MATCHSET,
    UMPIRE_SAYS_BALLOUT,
    UMPIRE_SAYS_NET,
    UMPIRE_SAYS_FAULT,
    UMPIRE_SAYS_COURTCHANGE,
    UMPIRE_SAYS_PYLON,
    UMPIRE_SAYS_TIMEOUT1,
    UMPIRE_SAYS_RESUME,
    UMPIRE_SAYS_SETPOINT,
    UMPIRE_SAYS_BALLIN,
    UMPIRE_SAYS_TOUCHED
};

// What the announcer says, for Sound_PlayAnnouncer(), named after the moment when he is heard. The lines 1 to
// 10 are those of Sound_CountDown(), for 9 down to 0 (invented names)
enum {
    ANNOUNCER_CONTINUE,
    ANNOUNCER_GAME_OVER = 11,
    ANNOUNCER_YOU_WIN,
    ANNOUNCER_YOU_LOSE,
    ANNOUNCER_A_WINS_MATCH,
    ANNOUNCER_B_WINS_MATCH,
    ANNOUNCER_NEW_CHALLENGER_1,             // one after the other
    ANNOUNCER_NEW_CHALLENGER_2,
    ANNOUNCER_UNLOCKED,                     // HUD_UNLOCKED
    ANNOUNCER_BEST_PLAYER                   // Hud_MarkBestPlayer()
};

// Music_Set()
enum {
    MUSIC_NONE,
    MUSIC_MENUS,
    MUSIC_LOADING,
    MUSIC_LEVEL,
    MUSIC_HOUSE,
    MUSIC_WIN,                              // these are for moments of a match
    MUSIC_LOSE,
    MUSIC_CONTINUE,
    MUSIC_GAME_OVER,
    MUSIC_NEW_CHALLENGER,
    MUSIC_HOUSE_INTRO,                      // when the beach house is entered
    NUM_MUSIC_KINDS
};

// Sound_SetOutput(), and sProfile.soundMode
#define SOUND_SURROUND          0           // DOLBY PRO LOGIC II in the menu
#define SOUND_STEREO            1
#define SOUND_MONO              2           // no menu asks for it

// Sound_Load()
#define SOUND_LOAD_LEVEL        0x1
#define SOUND_LOAD_VOICES       0x2
#define SOUND_LOAD_UMPIRE       0x4
#define SOUND_LOAD_ALL          (SOUND_LOAD_LEVEL | SOUND_LOAD_VOICES | SOUND_LOAD_UMPIRE)

// What a replay shows, for what is said over it
typedef enum {
    REPLAY_EVENT_NONE,
    REPLAY_EVENT_SERVE_WON,                 // these seven are the first one: how the point was won or lost
    REPLAY_EVENT_ATTACK_WON,
    REPLAY_EVENT_BLOCK_WON,
    REPLAY_EVENT_BALL_IN,
    REPLAY_EVENT_BLOCK_LOST,
    REPLAY_EVENT_SERVE_LOST,
    REPLAY_EVENT_OTHER,
    REPLAY_EVENT_LONG_RALLY,                // these three can only be the second one
    REPLAY_EVENT_9,                         // by chance, after one of the first four
    REPLAY_EVENT_10                         // by chance, after one of the others
} eReplayEvent;

// What the tutor says over a replay, for Sound_PlayTutorLine(), named after the REPLAY_EVENT_... that he
// speaks of. The names of the levels come before them. 23 and 24 are for REPLAY_EVENT_9 and REPLAY_EVENT_10
// (invented names)
enum {
    TUTOR_SERVE_WON = 14,
    TUTOR_LONG_RALLY,
    TUTOR_BALL_IN,
    TUTOR_ATTACK_WON,
    TUTOR_BLOCK_WON,
    TUTOR_BLOCK_LOST,
    TUTOR_SERVE_LOST = 21,
    TUTOR_OTHER
};

#define SOUND_OF_FORCE          (-1)        // Sound_PlayBall(): it depends on the force

// sSoundEmitter.kind
#define EMITTER_STARTED         2           // started and stopped by the number of its sound
#define EMITTER_WAVES           3           // its volume comes and goes
#define EMITTER_ONCE            4           // it has to be started again after it ends

// sSoundEmitter.flags
#define EMITTER_FLAG_ON         0x1
#define EMITTER_FLAG_SCALED     0x2
#define EMITTER_FLAG_PLAYED     0x4

// sSoundRegion.shape
enum {
    REGION_BOX,
    REGION_SPHERE
};

// What sounds in a level: a file of it for each level, loaded with it
typedef struct {
    sMat43 mat;                             // the axes of a box, and the center
    sVec3  size;                            // from the center to each side. A sphere has its radius in x
    u8     unk3C[4];
    int    shape;                           // REGION_...
} sSoundRegion;

typedef struct {
    int          bank;                      // -1 if there is none
    int          sound;
    int          isPlaced;                  // does it come from a place?
    int          isAtCenter;                // of the inner region, and not from the nearest part of it
    int          isReverb;                  // it makes no sound: it gives the level of the reverb
    int          volume;
    f32          volumeScale;
    int          kind;                      // EMITTER_...
    sSoundRegion inner;                     // it has all of its volume in here
    sSoundRegion outer;                     // and none out of here
    int          source;                    // of the sound that plays, or -1
    u32          flags;                     // EMITTER_FLAG_...
} sSoundEmitter;

typedef struct sLevelSounds {
    u32            flags;                   // 1 when the offsets are pointers
    int            numEmitters;
    sSoundEmitter *emitters;
} sLevelSounds;

#define NUM_QUEUED_VOICES       2
#define NUM_MUSIC_TRACKS        18

// A voice that is to be heard later
typedef struct {
    u32 player;
    int sound;
    int isUrgent;
    int time;                               // or NO_TIME
} sQueuedVoice;

typedef struct {
    int sound;
    int time;                               // or NO_TIME
} sQueuedJingle;

// A vehicle of the level
typedef struct {
    sVec3 position;
    u32   time;
    int   source;
} sVehicleSound;

typedef struct {
    int emitter;                            // index, or -1
    f32 base;
    f32 range;
} sWaves;

typedef struct {
    int track;                              // its sound, in the bank of the music
    int isOn;                               // the player may turn it off in the menus
} sTrack;

typedef struct {
    int           track;                    // of music, the one that plays or will; -1 is none
    int           voiceBanks[MAX_PLAYERS];
    int           voiceBanksToLoad[MAX_PLAYERS];    // in order, without repetitions
    int           levelBank;
    int           umpireBank;
    sQueuedVoice  queuedVoices[NUM_QUEUED_VOICES];
    sQueuedJingle queuedJingle;
    u32           lastQueuedVoice;
    int           musicSource;              // these are -1 when there is none
    int           unk5C;
    int           speechSource;             // of the announcer and of the tutor
    int           levelSource;
    int           nerdSources[NUM_NERDS];
    int           nerdSmashSource;
    int           iceSource;
    sVehicleSound helicopter;
    sVehicleSound plane;
    sVehicleSound car;
    sWaves        waves;
    u8            effectsVolume;
    u8            speechVolume;
    u8            musicVolume;
    u8            isOn;
    sLevelSounds *level;
    int           musicKind;                // MUSIC_...
    const int    *choices;                  // tracks, for Music_ChooseTrack()
    u32           numChoices;
    int           choicesKind;              // nothing reads it
    sTrack       *tracks;
    u32           musicStartTime;
    u8            isPaused;
    u32           lastEventTime;
} sSound;

extern sSound g_sound;
extern sTrack g_musicTracks[NUM_MUSIC_TRACKS];

// ball.c
int  VB_Ball_CalculateHitStrength(sBall *ball);  // how hard it was hit: up to 255

// sound.c
void Sound_Init(void);
void Sound_TurnOff(void);
void Sound_TurnOn(void);
int  Sound_PlayHit(sBall *ball);
void Sound_PlayThrow(sBall *ball);
void Sound_PlayBall(sBall *ball, int force, int kind);
void Sound_PlayLanding(sBall *ball);
void Sound_PlayStep(const sVec3 *position, sPlayer *player);
void Sound_PlayFall(const sVec3 *position, int sound);
void Sound_Update(int isFrozen, u32 time);
void Sound_Load(int levelArchive, int what);
void Sound_Unload(void);
void Sound_PlayAnnouncer(int line, int isUrgent);
void Sound_CountDown(u32 count, int isUrgent);
void Sound_PlayNerd(const sNerd *nerd);
void Sound_PlayNerdSmash(void);
void Sound_StopNerdSmash(void);
void Sound_PlayIceCrack(const sVec3 *position, u32 state);
void Sound_PlayIce(int index, sVec3 *position);
f32  Speed_ToKilometersPerHour(f32 speed);
void Sound_PlaceHelicopter(const sVec3 *position, u32 time);
void Sound_PlacePlane(const sVec3 *position, u32 time);
void Sound_StopPlane(void);
void Sound_PlaceCar(const sVec3 *position, u32 time);
void Sound_StopCar(void);
void Sound_PlayTutorLine(int line, int isUrgent);
void Sound_PlayTutorIntro(eReplayEvent first, eReplayEvent second);
void Sound_PlayLevelName(int levelArchive);
void Sound_StopSpeech(void);
void Sound_StopLevelJingles(void);
void Sound_PlayVoice(u32 player, int line, int isUrgent, int delay);
void Sound_StopVoices(void);
void Sound_StopVoice(u32 player);
void Sound_PlayFirstVoice(int player, int isUrgent);
void Sound_PlayTeamVoice(int team, int line, int isUrgent, int delay);
void Sound_PlayStrain(u32 player);
void Sound_StartEmitter(int index);
void Sound_StopEmitter(int index);
void Sound_StopEmitters(int isCut);
void Sound_PlayLevel(int index, int isUrgent);
void Sound_PlayLevelIntro(int levelArchive);
void Sound_PlayBeforeServe(int levelArchive);
void Sound_PlayCheer(int levelArchive);
int  Sound_FindWaves(void);
void Sound_UpdateWaves(u32 time);
void Waves_Reset(void);
void Waves_GetLouder(void);
void Sound_PlayAnimEvent(void);
void Sound_PlayUmpire(int line, int isUrgent);
void Sound_StopUmpire(void);
void Sound_PlayMenu(int index);
void Sound_ApplyVolumes(void);
void Sound_SetMusicVolume(u8 volume);
void Sound_SetEffectsVolume(u8 volume);
void Sound_SetSpeechVolume(u8 volume);
void Music_Start(void);
void Sound_StartJingle(int index);
void Sound_StopJingle(int index);
void Sound_SetLevel(sLevelSounds *sounds);
void Sound_LoadLevel(int levelArchive);
void Box_GetNearestPoint(sVec3 *out, const sVec3 *point, const sSoundRegion *box);
f32  Box_GetDistance(const sVec3 *point, const sSoundRegion *box);
f32  Sphere_GetDistance(const sVec3 *point, const sSoundRegion *sphere);
void Sound_QueueVoice(u32 player, int line, int isUrgent, int delay);
void Sound_QueueJingle(int index, int delay);
void Sound_SetVoicePitch(int source);
void Sound_SetVoiceVolume(int source);
int  Music_ChooseTrack(void);
int  Music_GetLevelTrack(int levelArchive);
void Music_Set(int kind, int levelArchive);
void Music_SetChoices(int levelArchive);
void Music_ClearChoices(void);
int  Music_CountTracksOn(void);
void Sound_SetOutput(u32 mode);
void Sound_Pause(void);
void Sound_Unpause(void);

#endif
