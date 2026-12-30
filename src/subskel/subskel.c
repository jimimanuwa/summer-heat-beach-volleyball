// subskel.c -- skeletons that particles move: hair and cloth of the characters, and what hangs in the level
//
// A bone goes with two particles: it is at the first one and points to the second. The names are invented,
// but for what subskel.h says.

#include "common.h"
#include "libc.h"
#include "mat.h"
#include "prim.h"
#include "quat.h"
#include "shape.h"
#include "skel.h"
#include "subskel.h"
#include "vbpart.h"
#include "vec.h"

#define COLOR_LEVEL_BONES   0xff00ff00
#define COLOR_SUB_BONES     0x7f007f00

sVBParticlePool gVBParticleMgr;             // nothing uses it: vbsystem.c has another (prototype name)

static sSkelPose s_hangingPose;

/* Draws a skin of the level. Its bones have no parents here. (invented name) */
void VBSkin_Draw(sVBSkin *skin, int drawBones) {
    u32 i;
    sSkin *model = skin->skin;
    sSkel *skel = skin->skel;
    sVBParticle *particles = skin->system->particles;
    u32 current = skin->system->current;

    s_hangingPose.numBones = skel->numBones;
    for (i = 0; i < skin->skel->numBones; i++) {
        sVec3 way;
        sVec3 axis;
        sQuat turn;
        u16 angle;

        Vec3_Subtract(&way, &particles[skin->particles[i].next].pos[current].xyz,
                      &particles[skin->particles[i].particle].pos[current].xyz);
        Vec3_NormalizeFast(&way);
        angle = Angle_FromCosine(Vec3_Dot(&skin->rest[i], &way));
        Vec3_Cross(&axis, &way, &skin->rest[i]);
        if (Float_Abs(axis.x) > VEC_EPSILON || Float_Abs(axis.y) > VEC_EPSILON
                || Float_Abs(axis.z) > VEC_EPSILON) {
            Vec3_NormalizeFast(&axis);
            Quat_SetAxisAngle(&turn, &axis, angle);
            Mat33_FromQuat(&s_hangingPose.rot[i], &turn);
        } else {
            Mat33_Copy(&s_hangingPose.rot[i], &g_mat33Identity);
        }
        Vec3_Copy(&s_hangingPose.pos[i], &particles[skin->particles[i].particle].pos[current].xyz);
    }
    Skin_Draw(model, &s_hangingPose, skel);
    if (drawBones) {
        Prim_AddSkeleton(skel, &s_hangingPose, COLOR_LEVEL_BONES);
    }
}

/* SubSkel_Pose() for hair: the pose of the head does not turn it. */
void SubSkel_PoseHead(sSubSkel *subSkel, sSkelPose *pose, int drawBones) {
    u32 i;
    sSkel *skel = subSkel->skel;
    sVBParticle *particles = subSkel->system->particles;
    u32 current = subSkel->system->current;

    for (i = 1; i < skel->numBones; i++) {
        u32 bone = subSkel->bones[i];

        if (bone < SKEL_MAX_BONES) {
            u32 from = subSkel->particles[i].particle;
            u32 to = subSkel->particles[i].next;

            if (to != 0) {
                sVec3 way;
                sVec3 axis;
                sQuat turn;
                u16 angle;

                Vec3_Subtract(&way, &particles[to].pos[current].xyz, &particles[from].pos[current].xyz);
                Vec3_NormalizeFast(&way);
                angle = Angle_FromCosine(Vec3_Dot(&subSkel->rest[i], &way));
                Vec3_Cross(&axis, &way, &subSkel->rest[i]);
                if (Float_Abs(axis.x) > VEC_EPSILON || Float_Abs(axis.y) > VEC_EPSILON
                        || Float_Abs(axis.z) > VEC_EPSILON) {
                    Vec3_NormalizeFast(&axis);
                    Quat_SetAxisAngle(&turn, &axis, angle);
                    Mat33_FromQuat(&pose->rot[bone], &turn);
                } else {
                    Mat33_Copy(&pose->rot[bone], &g_mat33Identity);
                }
            }
            Vec3_Copy(&pose->pos[bone], &particles[from].pos[current].xyz);
        }
    }
    if (drawBones) {
        Prim_AddSkeleton(skel, pose, COLOR_SUB_BONES);
    }
}

/* Poses the bones of a sub skeleton. `rot` is of the bone that carries it, and turns its directions at rest;
 * the hair goes without. (invented name) */
void SubSkel_Pose(sSubSkel *subSkel, sSkelPose *pose, const sMat33 *rot, int drawBones, u8 isHead) {
    u32 i;
    sSkel *skel = subSkel->skel;
    sVBParticle *particles = subSkel->system->particles;
    u32 current = subSkel->system->current;

    if (isHead) {
        SubSkel_PoseHead(subSkel, pose, drawBones);
    } else {
        sVec3 way;
        sVec3 axis;
        sQuat turn;
        sVec3 turnedRest[SKEL_MAX_BONES];
        sMat33 mat;
        u16 angle;

        for (i = 0; i < skel->numBones; i++) {
            Vec3_MulMat(&turnedRest[i], &subSkel->rest[i], rot);
        }
        for (i = 1; i < skel->numBones; i++) {
            u32 bone = subSkel->bones[i];

            if (bone < SKEL_MAX_BONES) {
                u32 from = subSkel->particles[i].particle;
                u32 to = subSkel->particles[i].next;

                if (to != 0) {
                    Vec3_Subtract(&way, &particles[to].pos[current].xyz, &particles[from].pos[current].xyz);
                    Vec3_NormalizeFast(&way);
                    angle = Angle_FromCosine(Vec3_Dot(&turnedRest[i], &way));
                    Vec3_Cross(&axis, &way, &turnedRest[i]);
                    if (Float_Abs(axis.x) > VEC_EPSILON || Float_Abs(axis.y) > VEC_EPSILON
                            || Float_Abs(axis.z) > VEC_EPSILON) {
                        Vec3_NormalizeFast(&axis);
                        Quat_SetAxisAngle(&turn, &axis, angle);
                        Mat33_FromQuat(&mat, &turn);
                        Mat33_Mul(&pose->rot[bone], &mat, rot);
                    } else {
                        Mat33_Mul(&pose->rot[bone], &g_mat33Identity, rot);
                    }
                }
                Vec3_Copy(&pose->pos[bone], &particles[from].pos[current].xyz);
            }
        }
        if (drawBones) {
            Prim_AddSkeleton(skel, pose, COLOR_SUB_BONES);
        }
    }
}
