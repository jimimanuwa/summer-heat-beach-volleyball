// anim.c -- animations of skeletons: their clocks, and the poses they give

#include "anim.h"
#include "common.h"
#include "quat.h"
#include "skel.h"
#include "vec.h"

#define MS_PER_SECOND       1000.0f

// What is being posed
static sSkelPose *s_pose;
static sSkel *s_skel;
static sAnimState *s_state;
static sAnimState *s_newState;              // that replaces `s_state`, during the change
static sAnim *s_anim;
static sAnim *s_newAnim;

f32 g_animBlend;                            // how much of the change is done, 0 to 1

static void Anim_PoseBone(int bone, int parent);
static void Anim_PoseLimbBone(int bone, int parent);
static void Anim_BlendBone(int bone, int parent);
static void Anim_BlendBoneToo(int bone, int parent);

/* Plays an animation from its first frame. (invented name) */
void AnimState_Init(sAnimState *state, sAnim *anim, sSkel *skel) {
    state->anim = anim;
    state->frames = (u8 *)anim->frames;
    state->skel = skel;
    state->firstFrame = 0;
}

// How long an animation lasts from `firstFrame` on, in milliseconds. (invented name)
#define ANIM_DURATION(state) \
    ((int)(((state)->anim->numFrames - (state)->firstFrame - 1) * (state)->msPerFrame))

/* The animation must not have started: see AnimState_ChangeRate(). (invented name) */
void AnimState_SetRate(sAnimState *state, f32 framesPerSecond) {
    state->framesPerSecond = framesPerSecond;
    state->msPerFrame = MS_PER_SECOND / framesPerSecond;
    state->endTime = state->startTime + ANIM_DURATION(state);
}

/* Poses a skeleton at a time of an animation that starts at `pos`, turned by `rot`. Without `allBones`, only
   the root. If the root has no child, the matrices are left as they were. (invented name) */
void Anim_Pose(sSkelPose *pose, sAnimState *state, int time, const sVec3 *pos, sMat33 *rot, int allBones) {
    sQuat from;
    sQuat to;
    sQuat quat;
    sQuat local;
    sVec3 root;
    sVec3 offset;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;
    f32 frame;
    f32 t;
    f32 fromScale;
    int i;

    s_pose = pose;
    s_state = state;
    s_skel = state->skel;
    s_anim = state->anim;
    pose->time = time;
    pose->numBones = s_skel->numBones;
    Quat_FromMat33(&quat, rot);
    frame = time - state->startTime;
    frame /= state->msPerFrame;
    frame += state->firstFrame;
    state->frame = Float_ToInt(frame);
    state->fraction = frame - state->frame;
    state->nextFrame = state->frame + 1;
    state->frame %= s_anim->numFrames;
    state->nextFrame %= s_anim->numFrames;
    fromFrame = ANIM_GET_FRAME(state, s_anim, state->frame);
    toFrame = ANIM_GET_FRAME(state, s_anim, state->nextFrame);
    state->from = fromFrame;
    state->to = toFrame;
    fromRots = fromFrame->rots;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[0]);
    AnimRot_Unpack(&to, &toRots[0]);
    Quat_Slerp(&local, &from, &to, state->fraction);
    t = state->fraction;
    fromScale = 1.0f - t;
    root.x = fromScale * fromFrame->rootPos.x + t * toFrame->rootPos.x;
    root.y = fromScale * fromFrame->rootPos.y + t * toFrame->rootPos.y;
    root.z = fromScale * fromFrame->rootPos.z + t * toFrame->rootPos.z;
    Quat_Mul(&pose->quat[0], &quat, &local);
    Vec3_Subtract(&offset, &root, &ANIM_GET_FRAME(state, s_anim, 0)->rootPos);
    Vec3_Rotate(&pose->pos[0], &offset, &quat);
    pose->pos[0].x += ANIM_GET_FRAME(state, s_anim, 0)->rootPos.x + pos->x;
    pose->pos[0].y += ANIM_GET_FRAME(state, s_anim, 0)->rootPos.y + pos->y;
    pose->pos[0].z += ANIM_GET_FRAME(state, s_anim, 0)->rootPos.z + pos->z;
    if (s_skel->bones[0].child == -1) {
        return;
    }
    if (allBones) {
        Anim_PoseBone(s_skel->bones[0].child, 0);
        for (i = 0; i < pose->numBones; i++) {
            Mat33_FromQuat(&pose->rot[i], &pose->quat[i]);
        }
    } else {
        Mat33_FromQuat(&pose->rot[0], &pose->quat[0]);
    }
}

/* Poses a bone, those under it and those after it, which hang from the same `parent`: how each is turned, and
   where it is. The matrices are left to the caller. (invented name) */
static void Anim_PoseBone(int bone, int parent) {
    sQuat from;
    sQuat to;
    sQuat local;
    sVec3 offset;
    sVec3 pos;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;

    fromFrame = s_state->from;
    fromRots = fromFrame->rots;
    toFrame = s_state->to;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&local, &from, &to, s_state->fraction);
    Quat_Mul(&s_pose->quat[bone], &s_pose->quat[parent], &local);
    offset.x = s_skel->bones[bone].pos.x - s_skel->bones[parent].pos.x;
    offset.y = s_skel->bones[bone].pos.y - s_skel->bones[parent].pos.y;
    offset.z = s_skel->bones[bone].pos.z - s_skel->bones[parent].pos.z;
    Vec3_Rotate(&pos, &offset, &s_pose->quat[parent]);
    s_pose->pos[bone].x = pos.x + s_pose->pos[parent].x;
    s_pose->pos[bone].y = pos.y + s_pose->pos[parent].y;
    s_pose->pos[bone].z = pos.z + s_pose->pos[parent].z;
    if (s_skel->bones[bone].child != -1) {
        Anim_PoseBone(s_skel->bones[bone].child, bone);
    }
    if (s_skel->bones[bone].sibling != -1) {
        Anim_PoseBone(s_skel->bones[bone].sibling, parent);
    }
}

/* Has `state` take over from `old`, which repeats, the next time that `old` comes to a frame: `leaveFrame`,
   below 0, counted back from its end. (invented name) */
void AnimState_ReplaceAtFrame(sAnimState *old, sAnimState *state, int leaveFrame, int firstFrame,
                              int blendFrames, int time) {
    int frame = Float_ToInt((time - old->startTime) / old->msPerFrame);
    int numFrames = old->anim->numFrames;
    int leave;

    leave = numFrames + leaveFrame;
    leave += frame - frame % numFrames;

    if (leave < frame) {
        leave += (frame - leave) / numFrames * numFrames + numFrames;
    }
    old->blendFrames = blendFrames;
    state->blendFrames = blendFrames;
    old->blendStartTime = old->startTime + Float_ToInt(leave * old->msPerFrame);
    if (old->blendStartTime < time) {
        old->blendStartTime += (time - old->blendStartTime) / old->msPerFrame * old->msPerFrame
                               + old->msPerFrame;
    }
    old->blendEndTime = old->blendStartTime + Float_ToInt(blendFrames * old->msPerFrame);
    old->endTime = old->blendEndTime;
    state->startTime = old->blendStartTime;
    state->firstFrame = firstFrame;
    state->endTime = state->startTime + ANIM_DURATION(state);
    if (state->endTime < old->blendEndTime) {
        state->endTime = old->blendEndTime;
    }
    state->frame = 0;
}

/* Anim_Pose() while one animation gives way to another: `old` leaves, and `state` comes. Before and after the
   change only one of them counts. (invented name) */
void Anim_PoseChange(sSkelPose *pose, sAnimState *old, sAnimState *state, int time, const sVec3 *oldPos,
                     sMat33 *oldRot, const sVec3 *pos, sMat33 *rot, int allBones) {
    sQuat from;
    sQuat to;
    sQuat blendFrom;
    sQuat blendTo;
    sVec3 blendFromPos;
    sVec3 blendToPos;
    sQuat oldQuat;
    sQuat newQuat;
    sQuat local;
    sVec3 root;
    sVec3 offset;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;
    f32 frame;
    f32 t;
    f32 fromScale;
    int i;
    int isBlending;

    s_pose = pose;
    s_skel = old->skel;
    pose->time = time;
    pose->numBones = s_skel->numBones;
    Quat_FromMat33(&oldQuat, oldRot);
    Quat_FromMat33(&newQuat, rot);
    isBlending = FALSE;
    if (time >= old->blendStartTime && time < old->blendEndTime) {
        isBlending = TRUE;
    }
    if (!isBlending) {
        sAnimState *current;
        const sVec3 *origin;
        sQuat *quat;

        if (time >= old->blendEndTime) {
            current = state;
            origin = pos;
            quat = &newQuat;
        } else {
            current = old;
            origin = oldPos;
            quat = &oldQuat;
        }
        s_state = current;
        s_anim = current->anim;
        frame = time - current->startTime;
        frame /= current->msPerFrame;
        frame += current->firstFrame;
        current->frame = Float_ToInt(frame);
        current->fraction = frame - current->frame;
        current->nextFrame = current->frame + 1;
        current->frame %= s_anim->numFrames;
        current->nextFrame %= s_anim->numFrames;
        fromFrame = ANIM_GET_FRAME(current, s_anim, current->frame);
        toFrame = ANIM_GET_FRAME(current, s_anim, current->nextFrame);
        current->from = fromFrame;
        current->to = toFrame;
        fromRots = fromFrame->rots;
        toRots = toFrame->rots;
        AnimRot_Unpack(&from, &fromRots[0]);
        AnimRot_Unpack(&to, &toRots[0]);
        Quat_Slerp(&local, &from, &to, current->fraction);
        t = current->fraction;
        fromScale = 1.0f - t;
        root.x = fromScale * fromFrame->rootPos.x + t * toFrame->rootPos.x;
        root.y = fromScale * fromFrame->rootPos.y + t * toFrame->rootPos.y;
        root.z = fromScale * fromFrame->rootPos.z + t * toFrame->rootPos.z;
        Quat_Mul(&pose->quat[0], quat, &local);
        Vec3_Subtract(&offset, &root, &ANIM_GET_FRAME(current, s_anim, 0)->rootPos);
        Vec3_Rotate(&pose->pos[0], &offset, quat);
        pose->pos[0].x += ANIM_GET_FRAME(current, s_anim, 0)->rootPos.x + origin->x;
        pose->pos[0].y += ANIM_GET_FRAME(current, s_anim, 0)->rootPos.y + origin->y;
        pose->pos[0].z += ANIM_GET_FRAME(current, s_anim, 0)->rootPos.z + origin->z;
        if (s_skel->bones[0].child == -1) {
            return;
        }
        if (allBones) {
            Anim_PoseBone(s_skel->bones[0].child, 0);
            for (i = 0; i < pose->numBones; i++) {
                Mat33_FromQuat(&pose->rot[i], &pose->quat[i]);
            }
        } else {
            Mat33_FromQuat(&pose->rot[0], &pose->quat[0]);
        }
        return;
    }
    s_state = old;
    s_anim = old->anim;
    s_newState = state;
    s_newAnim = state->anim;
    frame = time - old->startTime;
    frame /= old->msPerFrame;
    frame += old->firstFrame;
    old->frame = Float_ToInt(frame);
    old->fraction = frame - old->frame;
    old->nextFrame = old->frame + 1;
    old->frame %= s_anim->numFrames;
    old->nextFrame %= s_anim->numFrames;
    frame = time - state->startTime;
    frame /= state->msPerFrame;
    frame += state->firstFrame;
    state->frame = Float_ToInt(frame);
    state->fraction = frame - state->frame;
    state->nextFrame = state->frame + 1;
    state->frame %= s_newAnim->numFrames;
    state->nextFrame %= s_newAnim->numFrames;
    fromFrame = ANIM_GET_FRAME(old, s_anim, old->frame);
    toFrame = ANIM_GET_FRAME(old, s_anim, old->nextFrame);
    old->from = fromFrame;
    old->to = toFrame;
    fromRots = fromFrame->rots;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[0]);
    AnimRot_Unpack(&to, &toRots[0]);
    Quat_Slerp(&local, &from, &to, old->fraction);
    t = old->fraction;
    fromScale = 1.0f - t;
    root.x = fromScale * fromFrame->rootPos.x + t * toFrame->rootPos.x;
    root.y = fromScale * fromFrame->rootPos.y + t * toFrame->rootPos.y;
    root.z = fromScale * fromFrame->rootPos.z + t * toFrame->rootPos.z;
    Quat_Mul(&blendFrom, &oldQuat, &local);
    Vec3_Subtract(&offset, &root, &ANIM_GET_FRAME(old, s_anim, 0)->rootPos);
    Vec3_Rotate(&blendFromPos, &offset, &oldQuat);
    blendFromPos.x += ANIM_GET_FRAME(old, s_anim, 0)->rootPos.x + oldPos->x;
    blendFromPos.y += ANIM_GET_FRAME(old, s_anim, 0)->rootPos.y + oldPos->y;
    blendFromPos.z += ANIM_GET_FRAME(old, s_anim, 0)->rootPos.z + oldPos->z;
    fromFrame = ANIM_GET_FRAME(state, s_newAnim, state->frame);
    toFrame = ANIM_GET_FRAME(state, s_newAnim, state->nextFrame);
    state->from = fromFrame;
    state->to = toFrame;
    fromRots = fromFrame->rots;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[0]);
    AnimRot_Unpack(&to, &toRots[0]);
    Quat_Slerp(&local, &from, &to, state->fraction);
    t = state->fraction;
    fromScale = 1.0f - t;
    root.x = fromScale * fromFrame->rootPos.x + t * toFrame->rootPos.x;
    root.y = fromScale * fromFrame->rootPos.y + t * toFrame->rootPos.y;
    root.z = fromScale * fromFrame->rootPos.z + t * toFrame->rootPos.z;
    Quat_Mul(&blendTo, &newQuat, &local);
    Vec3_Subtract(&offset, &root, &ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos);
    Vec3_Rotate(&blendToPos, &offset, &newQuat);
    blendToPos.x += ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos.x + pos->x;
    blendToPos.y += ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos.y + pos->y;
    blendToPos.z += ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos.z + pos->z;
    g_animBlend = (f32)(time - old->blendStartTime) / (old->blendEndTime - old->blendStartTime);
    Quat_Slerp(&pose->quat[0], &blendFrom, &blendTo, g_animBlend);
    t = g_animBlend;
    fromScale = 1.0f - t;
    pose->pos[0].x = fromScale * blendFromPos.x + t * blendToPos.x;
    pose->pos[0].y = fromScale * blendFromPos.y + t * blendToPos.y;
    pose->pos[0].z = fromScale * blendFromPos.z + t * blendToPos.z;
    if (s_skel->bones[0].child == -1) {
        return;
    }
    if (allBones) {
        Anim_BlendBone(s_skel->bones[0].child, 0);
        for (i = 0; i < pose->numBones; i++) {
            Mat33_FromQuat(&pose->rot[i], &pose->quat[i]);
        }
    } else {
        Mat33_FromQuat(&pose->rot[0], &pose->quat[0]);
    }
}

/* Anim_PoseBone() for two animations. (invented name) */
static void Anim_BlendBone(int bone, int parent) {
    sQuat from;
    sQuat to;
    sQuat blendFrom;
    sQuat blendTo;
    sQuat local;
    sVec3 offset;
    sVec3 pos;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;

    fromFrame = s_state->from;
    fromRots = fromFrame->rots;
    toFrame = s_state->to;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&blendFrom, &from, &to, s_state->fraction);
    fromFrame = s_newState->from;
    fromRots = fromFrame->rots;
    toFrame = s_newState->to;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&blendTo, &from, &to, s_newState->fraction);
    Quat_Slerp(&local, &blendFrom, &blendTo, g_animBlend);
    Quat_Mul(&s_pose->quat[bone], &s_pose->quat[parent], &local);
    offset.x = s_skel->bones[bone].pos.x - s_skel->bones[parent].pos.x;
    offset.y = s_skel->bones[bone].pos.y - s_skel->bones[parent].pos.y;
    offset.z = s_skel->bones[bone].pos.z - s_skel->bones[parent].pos.z;
    Vec3_Rotate(&pos, &offset, &s_pose->quat[parent]);
    s_pose->pos[bone].x = pos.x + s_pose->pos[parent].x;
    s_pose->pos[bone].y = pos.y + s_pose->pos[parent].y;
    s_pose->pos[bone].z = pos.z + s_pose->pos[parent].z;
    if (s_skel->bones[bone].child != -1) {
        Anim_BlendBone(s_skel->bones[bone].child, bone);
    }
    if (s_skel->bones[bone].sibling != -1) {
        Anim_BlendBone(s_skel->bones[bone].sibling, parent);
    }
}

/* Blends two animations by a given amount, from 0 to 1. If the root has no child, the matrices are left as
   they were. Nothing calls it. (invented name) */
void Anim_PoseBlend(sSkelPose *pose, sAnimState *old, sAnimState *state, int time, f32 blend,
                    const sVec3 *pos, sMat33 *rot) {
    sQuat from;
    sQuat to;
    sQuat blendFrom;
    sQuat blendTo;
    sVec3 blendFromPos;
    sVec3 blendToPos;
    sQuat quat;
    sQuat local;
    sVec3 root;
    sVec3 offset;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;
    f32 frame;
    f32 t;
    f32 fromScale;
    int i;

    s_pose = pose;
    s_skel = old->skel;
    s_state = old;
    s_anim = old->anim;
    s_newState = state;
    s_newAnim = state->anim;
    pose->time = time;
    pose->numBones = s_skel->numBones;
    Quat_FromMat33(&quat, rot);
    frame = time - old->startTime;
    frame /= old->msPerFrame;
    frame += old->firstFrame;
    old->frame = Float_ToInt(frame);
    old->fraction = frame - old->frame;
    old->nextFrame = old->frame + 1;
    old->frame %= s_anim->numFrames;
    old->nextFrame %= s_anim->numFrames;
    frame = time - state->startTime;
    frame /= state->msPerFrame;
    frame += state->firstFrame;
    state->frame = Float_ToInt(frame);
    state->fraction = frame - state->frame;
    state->nextFrame = state->frame + 1;
    state->frame %= s_newAnim->numFrames;
    state->nextFrame %= s_newAnim->numFrames;
    fromFrame = ANIM_GET_FRAME(old, s_anim, old->frame);
    toFrame = ANIM_GET_FRAME(old, s_anim, old->nextFrame);
    old->from = fromFrame;
    old->to = toFrame;
    fromRots = fromFrame->rots;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[0]);
    AnimRot_Unpack(&to, &toRots[0]);
    Quat_Slerp(&local, &from, &to, old->fraction);
    t = old->fraction;
    fromScale = 1.0f - t;
    root.x = fromScale * fromFrame->rootPos.x + t * toFrame->rootPos.x;
    root.y = fromScale * fromFrame->rootPos.y + t * toFrame->rootPos.y;
    root.z = fromScale * fromFrame->rootPos.z + t * toFrame->rootPos.z;
    Quat_Mul(&blendFrom, &quat, &local);
    Vec3_Subtract(&offset, &root, &ANIM_GET_FRAME(old, s_anim, 0)->rootPos);
    Vec3_Rotate(&blendFromPos, &offset, &quat);
    blendFromPos.x += ANIM_GET_FRAME(old, s_anim, 0)->rootPos.x + pos->x;
    blendFromPos.y += ANIM_GET_FRAME(old, s_anim, 0)->rootPos.y + pos->y;
    blendFromPos.z += ANIM_GET_FRAME(old, s_anim, 0)->rootPos.z + pos->z;
    fromFrame = ANIM_GET_FRAME(state, s_newAnim, state->frame);
    toFrame = ANIM_GET_FRAME(state, s_newAnim, state->nextFrame);
    state->from = fromFrame;
    state->to = toFrame;
    fromRots = fromFrame->rots;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[0]);
    AnimRot_Unpack(&to, &toRots[0]);
    Quat_Slerp(&local, &from, &to, state->fraction);
    t = state->fraction;
    fromScale = 1.0f - t;
    root.x = fromScale * fromFrame->rootPos.x + t * toFrame->rootPos.x;
    root.y = fromScale * fromFrame->rootPos.y + t * toFrame->rootPos.y;
    root.z = fromScale * fromFrame->rootPos.z + t * toFrame->rootPos.z;
    Quat_Mul(&blendTo, &quat, &local);
    Vec3_Subtract(&offset, &root, &ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos);
    Vec3_Rotate(&blendToPos, &offset, &quat);
    blendToPos.x += ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos.x + pos->x;
    blendToPos.y += ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos.y + pos->y;
    blendToPos.z += ANIM_GET_FRAME(state, s_newAnim, 0)->rootPos.z + pos->z;
    g_animBlend = blend;
    Quat_Slerp(&pose->quat[0], &blendFrom, &blendTo, g_animBlend);
    t = g_animBlend;
    fromScale = 1.0f - t;
    pose->pos[0].x = fromScale * blendFromPos.x + t * blendToPos.x;
    pose->pos[0].y = fromScale * blendFromPos.y + t * blendToPos.y;
    pose->pos[0].z = fromScale * blendFromPos.z + t * blendToPos.z;
    if (s_skel->bones[0].child == -1) {
        return;
    }
    Anim_BlendBoneToo(s_skel->bones[0].child, 0);
    for (i = 0; i < pose->numBones; i++) {
        Mat33_FromQuat(&pose->rot[i], &pose->quat[i]);
    }
}

/* The same as Anim_BlendBone(), which it calls for the bones under this one. (invented name) */
static void Anim_BlendBoneToo(int bone, int parent) {
    sQuat from;
    sQuat to;
    sQuat blendFrom;
    sQuat blendTo;
    sQuat local;
    sVec3 offset;
    sVec3 pos;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;

    fromFrame = s_state->from;
    fromRots = fromFrame->rots;
    toFrame = s_state->to;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&blendFrom, &from, &to, s_state->fraction);
    fromFrame = s_newState->from;
    fromRots = fromFrame->rots;
    toFrame = s_newState->to;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&blendTo, &from, &to, s_newState->fraction);
    Quat_Slerp(&local, &blendFrom, &blendTo, g_animBlend);
    Quat_Mul(&s_pose->quat[bone], &s_pose->quat[parent], &local);
    offset.x = s_skel->bones[bone].pos.x - s_skel->bones[parent].pos.x;
    offset.y = s_skel->bones[bone].pos.y - s_skel->bones[parent].pos.y;
    offset.z = s_skel->bones[bone].pos.z - s_skel->bones[parent].pos.z;
    Vec3_Rotate(&pos, &offset, &s_pose->quat[parent]);
    s_pose->pos[bone].x = pos.x + s_pose->pos[parent].x;
    s_pose->pos[bone].y = pos.y + s_pose->pos[parent].y;
    s_pose->pos[bone].z = pos.z + s_pose->pos[parent].z;
    if (s_skel->bones[bone].child != -1) {
        Anim_BlendBone(s_skel->bones[bone].child, bone);
    }
    if (s_skel->bones[bone].sibling != -1) {
        Anim_BlendBone(s_skel->bones[bone].sibling, parent);
    }
}

/* Moves an animation sideways, to where the root starts above the origin. (invented name) */
void Anim_MoveToOrigin(sAnim *anim) {
    sAnimState state;
    sVec3 offset;
    sAnimFrame *frame;
    int i;

    AnimState_Init(&state, anim, NULL);
    frame = ANIM_GET_FRAME(&state, anim, 0);
    Vec3_Copy(&offset, &frame->rootPos);
    Vec3_ScaleBy(&offset, -1.0f);
    offset.y = 0.0f;
    for (i = 0; i < anim->numFrames; i++) {
        frame = ANIM_GET_FRAME(&state, anim, i);
        Vec3_Offset(&frame->rootPos, &offset);
    }
}

/* Gives every frame of an animation the same root. (invented name) */
void Anim_SetRoot(sAnim *anim, const sVec3 *pos, sMat33 *rot) {
    sAnimState state;
    sAnimFrame *frame;
    int i;
    sQuat quat;

    Quat_FromMat33(&quat, rot);
    AnimState_Init(&state, anim, NULL);
    for (i = 0; i < anim->numFrames; i++) {
        frame = ANIM_GET_FRAME(&state, anim, i);
        Vec3_Copy(&frame->rootPos, pos);
        AnimRot_Pack(&frame->rots[0], &quat);
    }
}

/* Changes the speed of an animation and keeps its place in it. (invented name) */
void AnimState_ChangeRate(sAnimState *state, f32 framesPerSecond, int time) {
    f32 scale = state->framesPerSecond / framesPerSecond;

    state->framesPerSecond = framesPerSecond;
    state->msPerFrame = MS_PER_SECOND / framesPerSecond;
    state->startTime = time - (int)((time - state->startTime) * scale);
    state->endTime = state->startTime + ANIM_DURATION(state);
}

/* Takes the horizontal movement out of an animation. (invented name) */
void Anim_StayInPlace(sAnim *anim) {
    sAnimState state;
    sAnimFrame *frame;
    int i;

    AnimState_Init(&state, anim, NULL);
    for (i = 0; i < anim->numFrames; i++) {
        frame = ANIM_GET_FRAME(&state, anim, i);
        frame->rootPos.x = 0.0f;
        frame->rootPos.z = 0.0f;
    }
}

/* Makes `old` give way to `state` from now on, over `blendFrames` frames. (invented name) */
void AnimState_Replace(sAnimState *old, sAnimState *state, int time, int firstFrame, int blendFrames) {
    state->blendFrames = blendFrames;
    old->blendFrames = blendFrames;
    old->blendStartTime = time;
    old->blendEndTime = old->blendStartTime + Float_ToInt(blendFrames * old->msPerFrame);
    state->startTime = old->blendStartTime;
    state->firstFrame = firstFrame;
    state->endTime = state->startTime + ANIM_DURATION(state);
    if (state->endTime < old->blendEndTime) {
        state->endTime = old->blendEndTime;
    }
    state->frame = 0;
}

/* Poses a bone, whose position and the rotation of its parent are given, and those under it.
   (invented name) */
void Anim_PoseLimb(sSkelPose *pose, sAnimState *state, int time, const sVec3 *pos, sMat33 *rot, int bone) {
    sQuat from;
    sQuat to;
    sQuat quat;
    sQuat local;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;
    f32 frame;

    s_pose = pose;
    s_state = state;
    s_skel = state->skel;
    s_anim = state->anim;
    pose->time = time;
    pose->numBones = s_skel->numBones;
    Quat_FromMat33(&quat, rot);
    frame = time - state->startTime;
    frame /= state->msPerFrame;
    frame += state->firstFrame;
    state->frame = Float_ToInt(frame);
    state->fraction = frame - state->frame;
    state->nextFrame = state->frame + 1;
    state->frame %= s_anim->numFrames;
    state->nextFrame %= s_anim->numFrames;
    fromFrame = ANIM_GET_FRAME(state, s_anim, state->frame);
    toFrame = ANIM_GET_FRAME(state, s_anim, state->nextFrame);
    state->from = fromFrame;
    state->to = toFrame;
    fromRots = fromFrame->rots;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&local, &from, &to, state->fraction);
    Quat_Mul(&pose->quat[bone], &quat, &local);
    Vec3_Copy(&pose->pos[bone], pos);
    Mat33_FromQuat(&pose->rot[bone], &pose->quat[bone]);
    if (s_skel->bones[bone].child == -1) {
        return;
    }
    Anim_PoseLimbBone(s_skel->bones[bone].child, bone);
}

/* Poses a bone, those under it and those after it, as Anim_PoseBone() does, and works out their matrices too:
   the rest of the skeleton keeps the ones that it has. (invented name) */
static void Anim_PoseLimbBone(int bone, int parent) {
    sQuat from;
    sQuat to;
    sQuat local;
    sVec3 offset;
    sVec3 pos;
    sAnimFrame *fromFrame;
    sAnimFrame *toFrame;
    const sAnimRot *fromRots;
    const sAnimRot *toRots;

    fromFrame = s_state->from;
    fromRots = fromFrame->rots;
    toFrame = s_state->to;
    toRots = toFrame->rots;
    AnimRot_Unpack(&from, &fromRots[bone]);
    AnimRot_Unpack(&to, &toRots[bone]);
    Quat_Slerp(&local, &from, &to, s_state->fraction);
    Quat_Mul(&s_pose->quat[bone], &s_pose->quat[parent], &local);
    offset.x = s_skel->bones[bone].pos.x - s_skel->bones[parent].pos.x;
    offset.y = s_skel->bones[bone].pos.y - s_skel->bones[parent].pos.y;
    offset.z = s_skel->bones[bone].pos.z - s_skel->bones[parent].pos.z;
    Vec3_Rotate(&pos, &offset, &s_pose->quat[parent]);
    s_pose->pos[bone].x = pos.x + s_pose->pos[parent].x;
    s_pose->pos[bone].y = pos.y + s_pose->pos[parent].y;
    s_pose->pos[bone].z = pos.z + s_pose->pos[parent].z;
    Mat33_FromQuat(&s_pose->rot[bone], &s_pose->quat[bone]);
    if (s_skel->bones[bone].child != -1) {
        Anim_PoseLimbBone(s_skel->bones[bone].child, bone);
    }
    if (s_skel->bones[bone].sibling != -1) {
        Anim_PoseLimbBone(s_skel->bones[bone].sibling, parent);
    }
}
