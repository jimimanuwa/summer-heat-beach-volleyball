// skel.h -- skeletons of skinned models (every name here is invented)

#ifndef SKEL_H
#define SKEL_H

#include "common.h"
#include "mat.h"
#include "quat.h"
#include "vec.h"

#define SKEL_MAX_BONES      64

// Where the bones are, in the world
typedef struct {
    int    time;                            // that it was worked out for
    int    numBones;
    sVec3  pos[SKEL_MAX_BONES];
    sMat33 rot[SKEL_MAX_BONES];
    sQuat  quat[SKEL_MAX_BONES];            // the same rotations
} sSkelPose;

typedef struct {
    char  name[64];                         // the size is a guess
    u8    unk40[0x24];
    sVec3 pos;                              // in the space of the model, at rest
    f32   length;                           // to the child; Body_Init() works it out
    int   parent;                           // -1 is none, here and below
    int   sibling;
    int   child;                            // the first one
} sSkelBone;

typedef struct {
    int       numBones;
    sSkelBone bones[SKEL_MAX_BONES];
} sSkel;

// Where a bone is, in the world
static inline const sVec3 *SkelPose_GetBone(const sSkelPose *pose, int bone) {
    return &pose->pos[bone];
}

#endif
