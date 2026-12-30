// planim.h -- the animations of the players (names are invented unless noted)
//
// A player has an animation, the one before it while they change, and one more that moves only a part of the
// body.

#ifndef PLANIM_H
#define PLANIM_H

#include "anim.h"
#include "animlist.h"
#include "common.h"
#include "mat.h"
#include "skel.h"
#include "vec.h"

#define MS_PER_FRAME            (1000.0f / 30.0f)
#define PLAYER_ANIM_RATE        30.0f           // frames per second, unless the caller says another

// sAnimEntry.flags, as the ".eab" files have them (invented names)
#define ANIM_LOOPS              0x01
#define ANIM_IN_PLACE           0x02            // its movement is taken out of it
#define ANIM_MUST_END           0x04            // he can do nothing else until near its end (VB_Anim_Blocks)
#define ANIM_NET_BLOCK          0x08            // a block at the net. It needs no ANIM_EVENT_HIT
#define ANIM_HALF_CYCLE         0x10            // it begins half a cycle away from those without this
#define ANIM_ABSENT             0x20            // not loaded with the others: see VB_Anim_StreamAdd()

// What is known of an animation; its file is of "\res\players\anims"
typedef struct sAnimEntry {
    u32    index;                               // in sResData.anims
    char   name[48];
    u8     flags;                               // ANIM_...
    u8     unk35[3];
    sVec3  jumpStartPos;                        // the root in the frames that follow (prototype name)
    sVec3  jumpEndPos;                          // (prototype name)
    u16    jumpStartFrame;                      // two frames: from one to the other he is in the air, as the
                                                // ANIM_EVENT_JUMP says (prototype name)
    u16    jumpEndFrame;                        // 0 if there is no such event (prototype name)
    sVec3  hitPos;                              // where the ball is when he hits it, from `position`
                                                // (prototype name)
    u32    timeToHit;                           // a time from the start, in milliseconds (prototype name)
    u32    leaveGndFrame;                       // the same, but not after `jumpStartFrame` (prototype name)
    sVec3  movement;                            // of the root, from the last frame to the first
    sVec3  velocity;                            // in metres per second, and backwards too: only its length is
                                                // used
    u32    maxBlendIn;                          // the first frame of its event of kind 16 (prototype name)
    u16    hit_in_angle;                        // (prototype name)
    u16    hit_in_range;                        // (prototype name)
    u16    hit_out_angle;                       // (prototype name)
    u16    hit_out_range;                       // (prototype name)
    u16    firstEvent;                          // see animevent.h
    u16    numEvents;
    sAnim *data;
} sAnimEntry;

// A ".eab" file. The offsets count from its start
typedef struct {
    u32 entries;
    u32 events;                                 // see animevent.h
} sAnimFile;

static inline int AnimEntry_Loops(const sAnimEntry *entry) {
    return entry->flags & ANIM_LOOPS;
}

static inline int AnimEntry_IsInPlace(const sAnimEntry *entry) {
    return entry->flags & ANIM_IN_PLACE;
}

static inline int AnimEntry_IsHalfCycle(const sAnimEntry *entry) {
    return entry->flags & ANIM_HALF_CYCLE;
}

typedef struct {
    sAnimState  state;
    sAnimEntry *anim;
    sVec3       position;
    sMat33      rotation;
} sAnimLayer;

#define ANIM_LIMB_BONES         2

// Moves a limb or two, over what the layers do
typedef struct {
    sAnimState  state;
    sAnimEntry *anim;
    u32         fadeStartTime;                  // it comes and goes little by little
    u32         fadeEndTime;
    f32         weight;                         // of it, when it is all there
    s8          bones[ANIM_LIMB_BONES];         // that it moves, with those under them; -1 is none
} sAnimLimb;

// sPlayerAnim.flags
#define PLANIM_CHANGING         0x001           // from layers[1] to layers[0]
#define PLANIM_FLAG_02          0x002           // set by VB_Anim_Set(), cleared as he moves. Nothing reads it
#define PLANIM_LIMB             0x020           // `limb` is in use
#define PLANIM_LIMB_COMES       0x040
#define PLANIM_LIMB_GOES        0x080
#define PLANIM_FOLLOWS_CLOCK    0x100           // always as far in it as `clockOffset` says
#define PLANIM_KEEPS_HEIGHT     0x200

typedef struct {
    sAnimLayer layers[2];                       // the one that plays, and the one that it takes the place of
    sAnimLimb  limb;
    u32        flags;                           // PLANIM_...
    int        blendFrames;                     // that the last change takes
    int        clockOffset;
    sSkel     *skel;
    sSkelPose *pose;
} sPlayerAnim;

static inline int PlayerAnim_FollowsClock(const sPlayerAnim *anim) {
    return anim->flags & PLANIM_FOLLOWS_CLOCK;
}

// The animation is always as far in it as the clock says
static inline void PlayerAnim_FollowClock(sPlayerAnim *anim, int offset) {
    anim->flags |= PLANIM_FOLLOWS_CLOCK;
    anim->clockOffset = offset;
}

// The animation goes on by itself
static inline void PlayerAnim_FreeClock(sPlayerAnim *anim) {
    anim->flags &= ~PLANIM_FOLLOWS_CLOCK;
}

static inline int PlayerAnim_IsLimbComing(const sPlayerAnim *anim) {
    return anim->flags & PLANIM_LIMB_COMES;
}

static inline int PlayerAnim_IsLimbGoing(const sPlayerAnim *anim) {
    return anim->flags & PLANIM_LIMB_GOES;
}

static inline int PlayerAnim_HasLimb(const sPlayerAnim *anim) {
    return anim->flags & PLANIM_LIMB;
}

static inline void PlayerAnim_ClearFlag02(sPlayerAnim *anim) {
    anim->flags &= ~PLANIM_FLAG_02;
}

static inline void PlayerAnim_SetFlag02(sPlayerAnim *anim) {
    anim->flags |= PLANIM_FLAG_02;
}

// Is `time` within the change from layers[1] to layers[0]? Both ends count
static inline int PlayerAnim_IsChanging(const sPlayerAnim *anim, int time) {
    return time >= anim->layers[1].state.blendStartTime && time <= anim->layers[1].state.blendEndTime;
}

// Does it keep the player from anything else? It is no question of a block at the net: that is
// ANIM_NET_BLOCK. Its body has to stay below PlayerAnim_Blocks(): there the compiler has not seen it yet, and
// calls a function. That is why player.c has a copy, at its end. (prototype name)
static inline int VB_Anim_Blocks(const sAnimEntry *entry);

// The same, of the animation that plays
static inline int PlayerAnim_Blocks(sPlayerAnim *anim) {
    return VB_Anim_Blocks(anim->layers[0].anim);
}

// Is it in its last frames?
static inline int Anim_IsEnding(sPlayerAnim *anim, u32 time, int numFrames) {
    return time >= (u32)anim->layers[0].state.endTime - numFrames * anim->layers[0].state.msPerFrame;
}

static inline int VB_Anim_Blocks(const sAnimEntry *entry) {
    return entry->flags & ANIM_MUST_END;
}

void  VB_Anim_Init(sPlayerAnim *anim, sSkel *skel, sSkelPose *pose);        // nothing plays
void  VB_Anim_Construct(sPlayerAnim *anim, sAnimEntry *entry, int time);
void  VB_Anim_Reconstruct(sPlayerAnim *anim);
void  PlayerAnim_EndBlend(sPlayerAnim *anim);
void  VB_Anim_InitInfo(int sex, sAnimEntry *entry);
int   VB_Anim_Set(sPlayerAnim *anim, sAnimEntry *entry, int time, int firstFrame, int blendFrames,
                  const sVec3 *position, sMat33 *rotation, u8 isForced, f32 framesPerSecond);
int   VB_Anim_SubAnimSet(sPlayerAnim *anim, sAnimEntry *entry, u32 time, int firstFrame, u32 fadeFrames,
                         f32 weight, s8 *bones, f32 framesPerSecond);       // moves a part of the body
u32   VB_SubAnim_Get(sPlayerAnim *anim);
void  VB_Anim_SubAnimStop(sPlayerAnim *anim, u32 time, u32 fadeFrames);
void  VB_Anim_SubAnimChangeRate(sPlayerAnim *anim, f32 framesPerSecond, u32 time);
void  VB_Anim_SubAnimChangeMix(sPlayerAnim *anim, f32 weight);
void  VB_Anim_SetStartOrientation(sAnimLayer *layer, const sVec3 *position, const sMat33 *rotation);
void  VB_Anim_ChangePos(sPlayerAnim *anim, const sVec3 *offset);
void  PlayerAnim_ChangePlayingPos(sPlayerAnim *anim, const sVec3 *offset);
void  VB_Anim_SetRot(sPlayerAnim *anim, const sMat33 *rotation);
void  VB_Anim_UpdateBlendFlag(sPlayerAnim *anim, u32 time);
u32   VB_Anim_Get(sPlayerAnim *anim);
void  VB_Anim_Output(sPlayerAnim *anim, int time, int isSilent, int allBones);
void  PlayerAnim_RemoveLimb(sPlayerAnim *anim);
void  VB_Anim_FindRootPosAtTime(sPlayerAnim *anim, sMat33 *rotation, int time, sVec3 *position, sQuat *quat);
void  VB_Anim_FindPosAtFrame(sPlayerAnim *anim, sMat33 *rotation, int frame, int bone, sVec3 *position,
                             sQuat *quat);
void  VB_Anim_CalcVelocity(sAnimEntry *entry);
void  VB_Anim_GetVelocity(const sAnimEntry *entry, sVec3 *velocity);
void  VB_Anim_GetVelocityXZ(sAnimEntry *entry, sVec2 *velocity);
void  VB_Anim_CalcTotalDist(sAnimEntry *entry);
void  VB_Anim_CalcLeaveGndFrame(sAnimEntry *entry);
int   VB_Anim_HaveFeetLeftGnd(sPlayerAnim *anim, int margin);
int   VB_Anim_HaveFeetReturnedToGnd(sPlayerAnim *anim, int margin);
int   VB_Anim_IsBlendingFinished(sPlayerAnim *anim, u32 time);
void  VB_Anim_ChangeRate(sPlayerAnim *anim, f32 framesPerSecond, u32 time);
void  VB_Anim_Get2DDirn(sPlayerAnim *anim, u8 bone, u8 otherBone, sVec2 *facing);
void  VB_Anim_2DDirnToMat(const sVec2 *facing, sMat33 *rotation);
void  VB_Anim_ApplyRotNode(sSkel *skel, sSkelPose *pose, int bone, const sQuat *quat);
void  VB_Anim_ApplyYOffset(sPlayerAnim *anim, f32 height);
void  VB_Anim_DisplayDbgInfo(sPlayerAnim *anim, f32 x, f32 y, u8 player);
void  VB_Anim_DisplayTrigInfo(sAnimEntry *entry, int sex);
int   VB_Anim_StreamAdd(sAnimEntry *entry, const char *path);  // loads it; returns the request

#endif
