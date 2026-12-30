// replay.h -- the replays: the last seconds of the game, and the rallies that were kept
//
// "Replay State Frames", "Replay Pad Data", "Replay Highlights Data" and "Replay Collision Data" are tags of
// allocations. The other names are invented unless noted. Unknown ranges are named by their offset.

#ifndef REPLAY_H
#define REPLAY_H

#include "common.h"
#include "game.h"
#include "player.h"
#include "script.h"
#include "setup.h"

#define REPLAY_STATES       500                 // of the game, the last ones: one for each step
#define REPLAY_PADS         900                 // the same, of the controllers
#define REPLAY_CLIPS        10
#define REPLAY_POSES        30                  // the last ones that the collisions need

// Each array of u32 here is the beginning of a larger struct, up to its first pointer or so
typedef struct {
    int player[72];                             // of sPlayer. See REPLAY_PLAYER_POSE
    u32 anim[89];                               // of sPlayerAnim
} sReplayPlayer;

// What the game needs to go on from one step
typedef struct {
    u32           time;                         // sGame.nextSetTime
    u32           stepCount;                    // of sGame (invented name)
    u32           aiSkill;
    u32           matchRandomSeed;
    sReplayPlayer players[MAX_PLAYERS];
    u32           ball[79];                     // of sBall: the one in play
    sTeam         teams[2];
    sServe        serve;                        // g_serve (prototype name)
    sVBPlyrHit    hits[MAX_PLAYERS];            // gVBPlyrHit
    sVBPlyrSpike  spikes[MAX_PLAYERS];          // gVBPlyrSpike
    sFrameInput   controls;                     // gStepInput
    sScript       script;                       // g_sceneScript
    sMatchLevels  matchLevels;
    u32           umpire[89];                   // of sVBUmpire.anim, up to its pose
} sReplayState;

// What the players do in one step: the beginning of each sControls
typedef struct {
    u16 held;
    u8  unk2[2];
} sReplayPad;

typedef struct {
    sReplayPad pads[MAX_PLAYERS];
} sReplayPads;

// sClip.flags: what decided the rally (invented names)
#define CLIP_SERVE_LOST         0x001
#define CLIP_SERVE_WON          0x002
#define CLIP_ATTACK_WON         0x004
#define CLIP_BLOCK_WON          0x008
#define CLIP_BLOCK_LOST         0x010
#define CLIP_BALL_OUT           0x100           // these two by sBall.hitResult, but it is that of the bounce
#define CLIP_BALL_IN            0x200           // by then: see Match_EndRally(). Nothing reads the first
#define CLIP_FEW_TOUCHES        0x400           // the ball was on the side of the loser, who had touched it
                                                // once at most
#define CLIP_LONG_RALLY         0x800

// The settings of the game that a clip is from
typedef struct {
    u8           levelArchive;
    u8           ball;
    u8           unk2[10];
    u8           umpire;
    u8           superSpike;                    // of sSetup (`bSuperSpike` in the prototype)
    u8           unkE[2];
    sSetupPlayer players[SETUP_MAX_PLAYERS];
} sClipSetup;

// A rally that the replays may show
typedef struct {
    u32          length;                        // in steps
    sReplayState state;                         // at the start
    sReplayPads  pads[REPLAY_STATES - 1];
    int          interest;                      // how long the rally was, or -1 for no clip
    int          time;                          // since the start of the match
    u32          sound;                         // (prototype name)
    f32          speed;                         // 1 or 0.5, by chance
    u32          flags;                         // CLIP_...
    u32          firstEvent;                    // REPLAY_EVENT_..., by the flags: what the tutor says over it
    u32          secondEvent;                   // and what more: REPLAY_EVENT_NONE, or one of the last three
    u32          eventTime;                     // when he says it: at the last touch of a player
                                                // (sBall.playerHitTime). -1 once it is said
    sClipSetup   setup;
} sClip;

// sReplays.flags. Unsigned: the compiler loads their complements as unsigned numbers (invented names)
#define REPLAY_STATES_FULL      0x01u           // there are REPLAY_STATES states: the next replaces the first
#define REPLAY_PADS_FULL        0x02u           // and REPLAY_PADS of the controllers. Nothing reads it
#define REPLAY_MANUAL           0x04u           // after SQUARE: the triggers move the time on or back
#define REPLAY_START_RECORDING  0x10u           // these three ask for the function of that name between two
#define REPLAY_STOP_RECORDING   0x20u           // steps. Nothing asks for the first two
#define REPLAY_SHOW_TUTORIAL    0x40u
#define REPLAY_RECORDS_TUTORIAL 0x80u           // the demonstration of a tutorial is recorded, as a clip

// `states`, `pads` and `poses` are used in turn: each one takes the place of the oldest
typedef struct {
    u32              nextState;
    u32              nextPads;
    u32              curOff;                    // (prototype name)
    u32              nextPose;
    int              clip;                      // the one that is shown
    u32              curHighLightLength;        // (prototype name)
    u32              flags;                     // REPLAY_STATES_FULL and so on
    u32              frame;                     // of the clip
    int              step;                      // 1, or -1 when the time goes back
    u32              nextFrame;                 // the first one that has not been played yet
    u32              numRecorded;               // frames of the clip that are in `states` now
    u32              highlightGrabStartTime;    // (prototype name)
    sReplayState    *states;                    // the front end borrows this memory
    sReplayPads     *pads;
    sClip           *clips;                     // REPLAY_CLIPS of them
    sReplayPose     *poses;                     // REPLAY_POSES for each player, then REPLAY_POSE_...
} sReplays;

#define REPLAY_POSE_LAST    REPLAY_POSES        // of the last state
#define REPLAY_POSE_NOW     (REPLAY_POSES + 1)

// Index into sReplayPlayer.player
#define REPLAY_PLAYER_POSE  (offsetof(sPlayer, replayPose) / sizeof(u32))

extern sReplays g_replays;

void Replay_Init(void);
void Replay_ForgetClips(void);
void func_00169A18(void);
int  Replay_GetWorstClip(void);
int  Replay_FindClip(int isAfter, int time);
u32  Clip_GetLength(u32 clip);
void Replay_EndClip(int isNext);
int  Replay_KeepRally(u32 length, u32 rallyLength, u32 sound);
void Replay_Reset(void);
void Replay_Record(void);
int  Replay_PlayFrame(u32 frame);
int  Clip_LoadFile(u32 number);
void Replay_UpdateHud(int framesBefore, int framesAfter);
void Replay_Stop(void);
void Replay_Show(int isEveryClip);
void Replay_StartRecording(void);
void Replay_StopRecording(u32 tutorial);
void Replay_ShowTutorial(u32 tutorial);

// Whether the demonstration of a tutorial is being recorded (invented names)
static inline void Replay_SetRecording(sReplays *replays) {
    replays->flags |= REPLAY_RECORDS_TUTORIAL;
}

static inline void Replay_ClearRecording(sReplays *replays) {
    replays->flags &= ~REPLAY_RECORDS_TUTORIAL;
}

static inline int Replay_IsRecording(const sReplays *replays) {
    return replays->flags & REPLAY_RECORDS_TUTORIAL;
}

#endif
