// anim.h -- animations of skeletons (names are invented unless noted)
//
// A frame holds where the root is, and how each bone is turned from its parent. How far it is from it is in
// the skeleton.

#ifndef ANIM_H
#define ANIM_H

#include "common.h"
#include "mat.h"
#include "quatpack.h"
#include "skel.h"
#include "vec.h"

// How a bone is turned in a frame (prototype name)
typedef struct {
    u32 packed;                             // see quatpack.h (prototype name)
} sAnimRot;

// One frame of an animation: what follows depends on the number of bones
typedef struct {
    sVec3    rootPos;
    sAnimRot rots[1];                       // one per bone
} sAnimFrame;

static inline void AnimRot_Unpack(sQuat *quat, const sAnimRot *rot) {
    Quat_Unpack(quat, rot->packed);
}

static inline void AnimRot_Pack(sAnimRot *rot, const sQuat *quat) {
    rot->packed = Quat_Pack(quat);
}

// A ".anm" file
typedef struct {
    int        numFrames;
    int        numNodes;                    // (prototype name)
    f32        framesPerSecond;
    int        frameSize;                   // in bytes
    int        animsz;                      // (prototype name)
    u8         compressed;                  // (prototype name)
    sAnimFrame frames[1];
} sAnim;

// An animation that is playing
typedef struct {
    int    startTime;                       // in milliseconds
    int    endTime;
    f32    framesPerSecond;
    int    frame;
    int    nextFrame;
    u8     blendFrames;                     // that the change takes
    int    firstFrame;
    int    blendStartTime;
    int    blendEndTime;
    sAnimFrame *from;                       // at `frame`
    sAnimFrame *to;                         // at `nextFrame`
    sAnim *anim;                            // NULL if there is none
    int    numFrames;                       // (prototype name)
    int    numNodes;                        // (prototype name)
    u8    *frames;                          // of `anim`, which says how many bytes each takes
    sSkel *skel;
    f32    msPerFrame;
    f32    fraction;                        // of the way from `frame` to `nextFrame`
} sAnimState;

// `state` has to be playing `anim`. A macro, as in the prototype. (invented name)
#define ANIM_GET_FRAME(state, anim, frame) \
    ((sAnimFrame *)((state)->frames + (frame) * (anim)->frameSize))

void AnimState_Init(sAnimState *state, sAnim *anim, sSkel *skel);
void AnimState_SetRate(sAnimState *state, f32 framesPerSecond);
void AnimState_ChangeRate(sAnimState *state, f32 framesPerSecond, int time);
void AnimState_Replace(sAnimState *old, sAnimState *state, int time, int firstFrame, int blendFrames);
void AnimState_ReplaceAtFrame(sAnimState *old, sAnimState *state, int leaveFrame, int firstFrame,
                              int blendFrames, int time);
void Anim_Pose(sSkelPose *pose, sAnimState *state, int time, const sVec3 *pos, sMat33 *rot, int allBones);
void Anim_PoseChange(sSkelPose *pose, sAnimState *old, sAnimState *state, int time, const sVec3 *oldPos,
                     sMat33 *oldRot, const sVec3 *pos, sMat33 *rot, int allBones);
void Anim_PoseBlend(sSkelPose *pose, sAnimState *old, sAnimState *state, int time, f32 blend,
                    const sVec3 *pos, sMat33 *rot);
void Anim_PoseLimb(sSkelPose *pose, sAnimState *state, int time, const sVec3 *pos, sMat33 *rot, int bone);
void Anim_MoveToOrigin(sAnim *anim);
void Anim_SetRoot(sAnim *anim, const sVec3 *pos, sMat33 *rot);
void Anim_StayInPlace(sAnim *anim);

extern f32 g_animBlend;                     // how much of the last change is done, 0 to 1

#endif
