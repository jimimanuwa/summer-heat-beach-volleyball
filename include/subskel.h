// subskel.h -- the parts of a character that the main skeleton does not move: hair, hands, cloth
//
// "Sub Skel Set" is the allocation tag of the file. The other names are invented unless noted.

#ifndef SUBSKEL_H
#define SUBSKEL_H

#include "common.h"
#include "mat.h"
#include "planim.h"
#include "shape.h"
#include "skel.h"
#include "vbpart.h"
#include "vec.h"

#define SUBSKEL_MAX         15              // of a character
#define SUBSKEL_MAX_BONES   32

// Numbers of two that hang almost without weight
#define SUBSKEL_3           3
#define SUBSKEL_4           4

#define FIRST_UNNAMED_SUBSKEL   5           // those before it have a fixed name: see VB_Plyr_GetSubSkelIdx()

typedef struct {
    int particle;
    int next;                               // where the bone points to, or 0: it does not turn
} sSubSkelParticle;

typedef struct {
    int                 firstBone;          // of the whole skeleton
    int                 parentBone;
    sSkel              *skel;               // an offset in the file
    u32                 unkC;
    sPlayerAnim        *anim;               // what poses it when there is no `system`
    sVBParticleSystem  *system;             // what moves it, or NULL: then it has animations. Also an offset
    int                 bones[SUBSKEL_MAX_BONES];   // of the whole skeleton, or above SKEL_MAX_BONES for none
    sVec3               rest[SUBSKEL_MAX_BONES];
    sSubSkelParticle    particles[SUBSKEL_MAX_BONES];       // of each bone
    u32                 systemSize;         // of `system`, in bytes
    sVec3               lastPos;      // of the parent bone, in the last update (these two names are invented)
    sMat33              lastRot;
} sSubSkel;

// A file ".ess"
typedef struct {
    u32       numSubSkels;
    sSubSkel *subSkels;
    u8        flags;                        // 1 when the offsets are pointers
} sSubSkelSet;

// A skin of the level that hangs
typedef struct {
    u8                  unk0[4];
    sSkin              *skin;
    sSkel              *skel;
    sVBParticleSystem  *system;
    sVec3               rest[SKEL_MAX_BONES];
    sSubSkelParticle    particles[SKEL_MAX_BONES];          // of each bone
} sVBSkin;

extern int gVBFreeSubSklSlot;               // the next number for a sub skeleton of an unknown name

void SubSkelSet_Link(sSubSkelSet *set);       // turns the offsets into pointers
int  VB_Plyr_GetSubSkelIdx(const char *name);  // the number of the sub skeleton whose first bone is this one,
                                               // or -1
void VB_Plyr_ShiftPtlSys(sVBParticleSystem *system, f32 scale);
void VB_Plyr_ResetPtlSys(sSubSkel *subSkel, const sVec3 *pos, const sMat33 *rot,
                         u32 time);  // starts it again
void VBSkin_Draw(sVBSkin *skin, int drawBones);
void SubSkel_PoseHead(sSubSkel *subSkel, sSkelPose *pose, int drawBones);
void SubSkel_Pose(sSubSkel *subSkel, sSkelPose *pose, const sMat33 *rot, int drawBones, u8 isHead);

#endif
