// planim.c -- the animations of the players: what plays, how one follows another, and the poses they give
//
// Names are invented unless noted.

#include "planim.h"
#include "animevent.h"
#include "anim.h"
#include "common.h"
#include "fnt.h"
#include "game.h"
#include "libc.h"
#include "mat.h"
#include "player.h"
#include "plhit.h"
#include "prim.h"
#include "quat.h"
#include "res.h"
#include "resdata.h"
#include "skel.h"
#include "vec.h"

#define BLEND_FRAMES            5
#define NUM_EXTRA_PARTS         3

static void VB_Anim_SubAnimOutput(sPlayerAnim *anim, u32 time);
static void VB_Anim_RecurseBlendFromNode(int bone, int parent);
static void VB_Anim_RecurseRemoveParent(int bone, int parent);
static void VB_Anim_RecurseApplyParent(int bone, int parent);
static void VB_Anim_CalcStartPosForBlend(sPlayerAnim *anim, const sVec3 *position, sMat33 *rotation);
static void VB_Anim_OutputFrame(sSkelPose *pose, sAnimLayer *layer, int allBones, int time);
static void VB_Anim_OutputBlend(sSkelPose *pose, sAnimLayer *old, sAnimLayer *layer, int allBones, int time);
static int  VB_Anim_IsSubAnimBlendingStarted(const sAnimLimb *limb, u32 time);
static int  VB_Anim_IsSubAnimBlendingFinished(const sAnimLimb *limb, u32 time);
static void VB_Anim_SubAnimOutputFrame(sSkelPose *pose, sAnimLimb *limb, int bone, const sVec3 *position,
                                       sMat33 *rotation, int time);
static void VB_RecurseFindPosAtFrame(const sSkel *skel, const sAnimRot *rots, int bone, sQuat *quat,
                                     sVec3 *position);
static sAnimFrame *VB_Anim_GetFrame(sPlayerAnim *anim, sAnim *data, int frame, sQuat *quat, sVec3 *position);
static void VB_Anim_CalcTotalNodeDist(sAnim *anim, sVec3 *movement, int nodeIdx);

f32 g_limbBlend = 0.0f;                         // how much of the limb there is, from 0 to 1

// What is being posed
sSkel *gpVBSkel;
sSkelPose *gpVBOutput;
sSkelPose *gpVBOutputTmp;                       // of the limb alone

static inline int PlayerAnim_IsLimbFading(const sPlayerAnim *anim, u32 time) {
    return time >= anim->limb.fadeStartTime && time <= anim->limb.fadeEndTime;
}

static inline f32 Anim_GetFramesInTime(u32 time, f32 framesPerSecond) {
    return time * framesPerSecond * 0.001f;
}

/* Clears everything. (prototype name) */
void VB_Anim_Init(sPlayerAnim *anim, sSkel *skel, sSkelPose *pose) {
    memset(anim, 0, sizeof(*anim));
    anim->skel = skel;
    anim->pose = pose;
    anim->blendFrames = BLEND_FRAMES;
    VB_Anim_SetStartOrientation(&anim->layers[0], &g_vec3Zero, &g_mat33Identity);
}

/* Starts an animation at once. (prototype name) */
void VB_Anim_Construct(sPlayerAnim *anim, sAnimEntry *entry, int time) {
    AnimState_Init(&anim->layers[0].state, entry->data, anim->skel);
    anim->layers[0].state.startTime = time;
    anim->layers[0].anim = entry;
    AnimState_SetRate(&anim->layers[0].state, PLAYER_ANIM_RATE);
}

/* Nothing calls it. (prototype name) */
void VB_Anim_Reconstruct(sPlayerAnim *anim) {
}

/* Ends the blend: nothing is left of the animation before this one. */
void PlayerAnim_EndBlend(sPlayerAnim *anim) {
    anim->layers[1].state.blendStartTime = 0;
    anim->layers[1].state.blendEndTime = 1;
}

/* Works out what is known of an animation that has been loaded. (prototype name) */
void VB_Anim_InitInfo(int sex, sAnimEntry *entry) {
    Hit_FindAnimContact(sex, entry);
    VB_Plyr_CalcMaxBlendInFrame(sex, entry);
    VB_Anim_CalcVelocity(entry);
    VB_Anim_CalcTotalDist(entry);
    VB_Anim_CalcLeaveGndFrame(entry);
}

/* Changes to another animation, over some frames. Returns whether it did: not if it is the same one, nor,
   without `isForced`, while another change lasts. A change forced in the first half of another blends from
   the animation before both. (prototype name) */
int VB_Anim_Set(sPlayerAnim *anim, sAnimEntry *entry, int time, int firstFrame, int blendFrames,
                const sVec3 *position, sMat33 *rotation, u8 isForced, f32 framesPerSecond) {
    int extraAnims[NUM_EXTRA_PARTS];
    int extraBlends[NUM_EXTRA_PARTS];
    int extraLasts[NUM_EXTRA_PARTS];
    sAnimLayer *old = &anim->layers[1];
    int startFrame = firstFrame;
    u32 i;

    if (entry->index == anim->layers[0].anim->index) {
        return FALSE;
    }
    if (PlayerAnim_IsChanging(anim, time)) {
        if (!isForced) {
            return FALSE;
        }
        if ((u32)(time - old->state.blendStartTime)
            > (u32)((old->state.blendEndTime - old->state.blendStartTime) / 2)) {
            *old = anim->layers[0];
        }
    } else {
        *old = anim->layers[0];
    }
    if (!AnimEntry_Loops(anim->layers[1].anim)) {
        f32 framesLeft = Anim_GetFramesInTime(old->state.endTime - time, old->state.framesPerSecond);

        if (framesLeft < 0.0f) {
            framesLeft = 0.0f;
        }
        if (framesLeft < (u32)blendFrames) {
            blendFrames = Float_ToInt(framesLeft);
        }
    }
    VB_Anim_Construct(anim, entry, time);
    VB_Anim_ChangeRate(anim, framesPerSecond, time);
    anim->blendFrames = blendFrames;
    for (i = 0; i < NUM_EXTRA_PARTS; i++) {
        extraAnims[i] = -1;
    }
    for (i = entry->firstEvent; i < entry->firstEvent + entry->numEvents; i++) {
        sAnimEvent *event = &gpAnimTriggerList[Player_GetSex(g_player)][i];

        if (event->kind == ANIM_EVENT_EXTRA) {
            extraAnims[event->u.extra.part] = event->u.extra.anim;
            extraBlends[event->u.extra.part] = event->firstFrame;
            extraLasts[event->u.extra.part] = event->lastFrame;
        }
    }
    for (i = 0; i < NUM_EXTRA_PARTS; i++) {
        if (extraAnims[i] != -1) {
            VB_Plyr_SubSkelAnimStartBlend(g_player, i, extraAnims[i], extraBlends[i], extraLasts[i]);
        }
    }
    PlayerAnim_SetFlag02(anim);
    if (AnimEntry_IsInPlace(entry) && AnimEntry_IsInPlace(old->anim)) {
        int frame = Float_ToInt((time - old->state.startTime) / old->state.msPerFrame);
        // how much of its cycle the old one has done. Sic: a division of integers, so it is always 0
        f32 phase = frame % old->state.anim->numFrames / old->state.anim->numFrames;

        if (AnimEntry_IsHalfCycle(entry) != AnimEntry_IsHalfCycle(old->anim)) {
            phase += 0.5f;
            if (phase >= 1.0f) {
                phase -= 1.0f;
            }
        }
        startFrame = phase * anim->layers[0].state.anim->numFrames;
    }
    AnimState_Replace(&old->state, &anim->layers[0].state, time, startFrame, anim->blendFrames);
    anim->flags |= PLANIM_CHANGING;
    VB_Anim_CalcStartPosForBlend(anim, position, rotation);
    return TRUE;
}

/* Starts to move a part of the body. Returns whether it did. (prototype name) */
int VB_Anim_SubAnimSet(sPlayerAnim *anim, sAnimEntry *entry, u32 time, int firstFrame, u32 fadeFrames,
                       f32 weight, s8 *bones, f32 framesPerSecond) {
    sAnimLimb *limb = &anim->limb;
    u32 i;

    if (PlayerAnim_HasLimb(anim)) {
        if (limb->anim != NULL && entry->index == limb->anim->index) {
            return FALSE;
        }
        if (PlayerAnim_IsLimbComing(anim)) {
            return FALSE;
        }
    }
    AnimState_Init(&limb->state, gVBResMgr.anims[entry->index], anim->skel);
    limb->state.firstFrame = firstFrame;
    limb->anim = entry;
    limb->state.startTime = time;
    AnimState_SetRate(&limb->state, framesPerSecond);
    limb->fadeStartTime = time;
    limb->fadeEndTime = time + limb->state.msPerFrame * fadeFrames;
    limb->weight = weight;
    for (i = 0; i < ANIM_LIMB_BONES; i++) {
        limb->bones[i] = *bones++;
    }
    anim->flags |= PLANIM_LIMB | PLANIM_LIMB_COMES;
    anim->flags &= ~PLANIM_LIMB_GOES;
    return TRUE;
}

/* The number of the animation of the limb. (prototype name) */
u32 VB_SubAnim_Get(sPlayerAnim *anim) {
    if (PlayerAnim_HasLimb(anim) && anim->limb.anim != NULL) {
        return anim->limb.anim->index % NUM_PLAYER_ANIMS;
    }
    return NO_PLAYER_ANIM;
}

/* Lets the limb go, over some frames. (prototype name) */
void VB_Anim_SubAnimStop(sPlayerAnim *anim, u32 time, u32 fadeFrames) {
    sAnimLimb *limb = &anim->limb;

    if (!PlayerAnim_HasLimb(anim)) {
        return;
    }
    if (PlayerAnim_IsLimbGoing(anim)) {
        return;
    }
    if (PlayerAnim_IsLimbComing(anim)) {
        f32 done = (f32)(time - limb->fadeStartTime) / (f32)(limb->fadeEndTime - limb->fadeStartTime);

        limb->fadeEndTime = time + limb->state.msPerFrame * fadeFrames;
        limb->fadeStartTime = limb->fadeEndTime - limb->state.msPerFrame * fadeFrames / done;
    } else {
        limb->fadeStartTime = time;
        limb->fadeEndTime = time + limb->state.msPerFrame * fadeFrames;
    }
    anim->flags |= PLANIM_LIMB_GOES;
    anim->flags &= ~PLANIM_LIMB_COMES;
}

/* Changes the speed of the limb. Nothing calls it. (prototype name) */
void VB_Anim_SubAnimChangeRate(sPlayerAnim *anim, f32 framesPerSecond, u32 time) {
    AnimState_ChangeRate(&anim->limb.state, framesPerSecond, time);
}

/* Changes how much the limb counts, when it is all there. Nothing calls it. (prototype name) */
void VB_Anim_SubAnimChangeMix(sPlayerAnim *anim, f32 weight) {
    anim->limb.weight = weight;
}

/* Puts an animation somewhere. (prototype name) */
void VB_Anim_SetStartOrientation(sAnimLayer *layer, const sVec3 *position, const sMat33 *rotation) {
    Vec3_Copy(&layer->position, position);
    Mat33_Copy(&layer->rotation, rotation);
}

/* Moves the animation that plays and the one that it takes the place of. (prototype name) */
void VB_Anim_ChangePos(sPlayerAnim *anim, const sVec3 *offset) {
    Vec3_Offset(&anim->layers[0].position, offset);
    Vec3_Offset(&anim->layers[1].position, offset);
}

/* Moves the animation that plays, but not the one that it takes the place of. Nothing calls it. */
void PlayerAnim_ChangePlayingPos(sPlayerAnim *anim, const sVec3 *offset) {
    Vec3_Offset(&anim->layers[0].position, offset);
}

/* Turns the animation that plays. (prototype name) */
void VB_Anim_SetRot(sPlayerAnim *anim, const sMat33 *rotation) {
    Mat33_Copy(&anim->layers[0].rotation, rotation);
}

/* Puts the animation where it begins with the player at `position`. (prototype name) */
static void VB_Anim_CalcStartPosForBlend(sPlayerAnim *anim, const sVec3 *position, sMat33 *rotation) {
    sVec3 start;

    VB_Anim_FindPosAtFrame(anim, rotation, anim->layers[0].state.firstFrame, 0, &start, NULL);
    if (anim->flags & PLANIM_KEEPS_HEIGHT) {
        start.y = position->y;
    }
    Vec3_Subtract(&start, position, &start);
    VB_Anim_SetStartOrientation(&anim->layers[0], &start, rotation);
}

/* Notes that a change has ended. (prototype name) */
void VB_Anim_UpdateBlendFlag(sPlayerAnim *anim, u32 time) {
    if (PlayerAnim_IsChanging(anim, time) && VB_Anim_IsBlendingFinished(anim, time)) {
        anim->flags &= ~PLANIM_CHANGING;
    }
}

/* The number of the animation that plays. (prototype name) */
u32 VB_Anim_Get(sPlayerAnim *anim) {
    return anim->layers[0].anim->index % NUM_PLAYER_ANIMS;
}

/* Poses the player. With `isSilent`, the events of the two layers do not happen, and the end of a change is
   not noted; those of the limb always happen. Without `allBones`, the layers only pose the root.
   (prototype name) */
void VB_Anim_Output(sPlayerAnim *anim, int time, int isSilent, int allBones) {
    sAnimLayer *old = &anim->layers[1];
    sSkelPose *pose = anim->pose;
    sAnimEntry *entry = anim->layers[0].anim;

    if (PlayerAnim_FollowsClock(anim)) {
        int startTime = time + anim->clockOffset;
        int delta = startTime - anim->layers[0].state.startTime;

        anim->layers[0].state.startTime = startTime;
        anim->layers[0].state.endTime += delta;
        anim->layers[0].state.blendStartTime += delta;
        anim->layers[0].state.blendEndTime += delta;
    }
    if (isSilent) {
        if (PlayerAnim_IsChanging(anim, time) && !VB_Anim_IsBlendingFinished(anim, time)) {
            VB_Anim_OutputBlend(pose, old, &anim->layers[0], allBones, time);
        } else {
            VB_Anim_OutputFrame(pose, &anim->layers[0], allBones, time);
        }
    } else {
        if (PlayerAnim_IsChanging(anim, time)) {
            if (VB_Anim_IsBlendingFinished(anim, time)) {
                anim->flags &= ~PLANIM_CHANGING;
                VB_Anim_OutputFrame(pose, &anim->layers[0], allBones, time);
                VB_Anim_CheckTriggers(&anim->layers[0].state, entry, 1.0f);
            } else {
                sAnimEntry *oldEntry = old->anim;

                VB_Anim_OutputBlend(pose, old, &anim->layers[0], allBones, time);
                VB_Anim_CheckTriggers(&old->state, oldEntry, 1.0f - g_animBlend);
                VB_Anim_CheckTriggers(&anim->layers[0].state, entry, g_animBlend);
            }
        } else {
            VB_Anim_OutputFrame(pose, &anim->layers[0], allBones, time);
            VB_Anim_CheckTriggers(&anim->layers[0].state, entry, 1.0f);
        }
    }
    if (PlayerAnim_HasLimb(anim)) {
        VB_Anim_SubAnimOutput(anim, time);
        VB_Anim_CheckTriggers(&anim->limb.state, anim->limb.anim, 1.0f);
    }
}

/* Poses one animation. (prototype name) */
static void VB_Anim_OutputFrame(sSkelPose *pose, sAnimLayer *layer, int allBones, int time) {
    Anim_Pose(pose, &layer->state, time, &layer->position, &layer->rotation, allBones);
}

/* Poses a change: `old` gives way to `layer`. (prototype name) */
static void VB_Anim_OutputBlend(sSkelPose *pose, sAnimLayer *old, sAnimLayer *layer, int allBones, int time) {
    Anim_PoseChange(pose, &old->state, &layer->state, time, &old->position, &old->rotation, &layer->position,
                    &layer->rotation, allBones);
}

/* Poses the limb over the rest of the body. (prototype name) */
static void VB_Anim_SubAnimOutput(sPlayerAnim *anim, u32 time) {
    sSkelPose limbPose;
    sAnimLimb *limb = &anim->limb;
    sSkelPose *pose = anim->pose;
    u32 i;

    if (PlayerAnim_IsLimbComing(anim)) {
        if (VB_Anim_IsSubAnimBlendingFinished(limb, time)) {
            anim->flags &= ~PLANIM_LIMB_COMES;
        } else if (!VB_Anim_IsSubAnimBlendingStarted(limb, time)) {
            return;
        }
    }
    if (PlayerAnim_IsLimbGoing(anim)) {
        if (VB_Anim_IsSubAnimBlendingFinished(limb, time)) {
            PlayerAnim_RemoveLimb(anim);
            return;
        }
    }
    gpVBSkel = anim->skel;
    gpVBOutput = pose;
    gpVBOutputTmp = &limbPose;
    if (PlayerAnim_IsLimbFading(anim, time)) {
        g_limbBlend = (f32)(time - limb->fadeStartTime) / (f32)(limb->fadeEndTime - limb->fadeStartTime);
        if (PlayerAnim_IsLimbGoing(anim)) {
            g_limbBlend = 1.0f - g_limbBlend;
        }
        g_limbBlend *= limb->weight;
        for (i = 0; i < ANIM_LIMB_BONES; i++) {
            int bone = limb->bones[i];

            if (bone != -1) {
                VB_Anim_SubAnimOutputFrame(gpVBOutputTmp, limb, bone, &pose->pos[bone], &pose->rot[bone],
                                           time);
                VB_Anim_RecurseBlendFromNode(gpVBSkel->bones[bone].child, bone);
            }
        }
    } else {
        g_limbBlend = limb->weight;
        for (i = 0; i < ANIM_LIMB_BONES; i++) {
            int bone = limb->bones[i];

            if (bone != -1) {
                VB_Anim_SubAnimOutputFrame(gpVBOutputTmp, limb, bone, &pose->pos[bone], &pose->rot[bone],
                                           time);
                VB_Anim_RecurseBlendFromNode(gpVBSkel->bones[bone].child, bone);
            }
        }
    }
}

/* Has the limb started to come or to go? (prototype name) */
static int VB_Anim_IsSubAnimBlendingStarted(const sAnimLimb *limb, u32 time) {
    return time >= limb->fadeStartTime;
}

/* Has the limb come or gone all the way? (prototype name) */
static int VB_Anim_IsSubAnimBlendingFinished(const sAnimLimb *limb, u32 time) {
    return time >= limb->fadeEndTime;
}

/* Poses a bone of the limb and those under it. (prototype name) */
static void VB_Anim_SubAnimOutputFrame(sSkelPose *pose, sAnimLimb *limb, int bone, const sVec3 *position,
                                       sMat33 *rotation, int time) {
    Anim_PoseLimb(pose, &limb->state, time, position, rotation, bone);
}

/* Takes the limb away. */
void PlayerAnim_RemoveLimb(sPlayerAnim *anim) {
    anim->flags &= ~(PLANIM_LIMB | PLANIM_LIMB_COMES | PLANIM_LIMB_GOES);
}

/* Blends a bone of the limb, those under it and those after it into the pose of the body. (prototype name) */
static void VB_Anim_RecurseBlendFromNode(int bone, int parent) {
    sVec3 offset;
    sVec3 position;

    Quat_Slerp(&gpVBOutput->quat[bone], &gpVBOutput->quat[bone], &gpVBOutputTmp->quat[bone], g_limbBlend);
    offset.x = gpVBSkel->bones[bone].pos.x - gpVBSkel->bones[parent].pos.x;
    offset.y = gpVBSkel->bones[bone].pos.y - gpVBSkel->bones[parent].pos.y;
    offset.z = gpVBSkel->bones[bone].pos.z - gpVBSkel->bones[parent].pos.z;
    Vec3_Rotate(&position, &offset, &gpVBOutput->quat[parent]);
    gpVBOutput->pos[bone].x = position.x + gpVBOutput->pos[parent].x;
    gpVBOutput->pos[bone].y = position.y + gpVBOutput->pos[parent].y;
    gpVBOutput->pos[bone].z = position.z + gpVBOutput->pos[parent].z;
    Mat33_FromQuat(&gpVBOutput->rot[bone], &gpVBOutput->quat[bone]);
    if (gpVBSkel->bones[bone].child != -1) {
        VB_Anim_RecurseBlendFromNode(gpVBSkel->bones[bone].child, bone);
    }
    if (gpVBSkel->bones[bone].sibling != -1) {
        VB_Anim_RecurseBlendFromNode(gpVBSkel->bones[bone].sibling, parent);
    }
}

/* Copies a bone of the limb, those under it and those after it. Nothing calls it. (prototype name) */
static void VB_Anim_RecurseCopyFromNode(int bone, int parent) {
    Vec3_Copy(&gpVBOutput->pos[bone], &gpVBOutputTmp->pos[bone]);
    Mat33_Copy(&gpVBOutput->rot[bone], &gpVBOutputTmp->rot[bone]);
    Quat_Copy(&gpVBOutput->quat[bone], &gpVBOutputTmp->quat[bone]);
    if (gpVBSkel->bones[bone].child != -1) {
        VB_Anim_RecurseCopyFromNode(gpVBSkel->bones[bone].child, bone);
    }
    if (gpVBSkel->bones[bone].sibling != -1) {
        VB_Anim_RecurseCopyFromNode(gpVBSkel->bones[bone].sibling, parent);
    }
}

/* Where the root is at a time, in the space that `rotation` turns. Any of the last two may be NULL.
   (prototype name) */
void VB_Anim_FindRootPosAtTime(sPlayerAnim *anim, sMat33 *rotation, int time, sVec3 *position, sQuat *quat) {
    sVec3 root;
    sVec3 from;
    sVec3 to;
    sQuat turn;
    sQuat turned;
    sQuat local;
    sQuat fromQuat;
    sQuat toQuat;
    f32 exactFrame = time - anim->layers[0].state.startTime;
    f32 t;
    f32 fromScale;
    u32 frame;

    exactFrame /= anim->layers[0].state.msPerFrame;
    frame = Float_ToInt(exactFrame);
    t = exactFrame - frame;

    VB_Anim_GetFrame(anim, gVBResMgr.anims[anim->layers[0].anim->index], frame, &fromQuat, &from);
    VB_Anim_GetFrame(anim, gVBResMgr.anims[anim->layers[0].anim->index], frame + 1, &toQuat, &to);
    Quat_Slerp(&local, &fromQuat, &toQuat, t);
    fromScale = 1.0f - t;
    root.x = fromScale * from.x + t * to.x;
    root.y = fromScale * from.y + t * to.y;
    root.z = fromScale * from.z + t * to.z;
    if (rotation != NULL) {
        Quat_FromMat33(&turn, rotation);
        Quat_Mul(&turned, &turn, &local);
        Vec3_Rotate(position, &root, &turn);
    } else {
        Quat_Copy(&turned, &local);
        Vec3_Copy(position, &root);
    }
    if (quat != NULL) {
        Quat_Mul(quat, &turned, &local);                // sic: `turned` has `local` in it
    }
}

/* Where a bone is at a frame, in the space that `rotation` turns. `rotation` and `quat` may be NULL.
   (prototype name) */
void VB_Anim_FindPosAtFrame(sPlayerAnim *anim, sMat33 *rotation, int frame, int bone, sVec3 *position,
                            sQuat *quat) {
    sVec3 offset;
    sVec3 turnedOffset;
    sQuat turn;
    sQuat turned;
    sQuat local;
    sAnimFrame *data = VB_Anim_GetFrame(anim, anim->layers[0].anim->data, frame, &local, &offset);

    if (rotation != NULL) {
        Quat_FromMat33(&turn, rotation);
        Quat_Mul(&turned, &turn, &local);
        Vec3_Rotate(position, &offset, &turn);
    } else {
        Quat_Copy(&turned, &local);
        Vec3_Copy(position, &offset);
    }
    if (anim->skel->bones[0].child != -1 && anim->skel->bones[bone].parent != -1) {
        VB_RecurseFindPosAtFrame(anim->skel, data->rots, bone, &local, &offset);
        Vec3_Rotate(&turnedOffset, &offset, &turned);
        Vec3_Offset(position, &turnedOffset);
    }
    if (quat != NULL) {
        Quat_Mul(quat, &turned, &local);
    }
}

/* Where a bone is from the root. `quat` may be NULL. (prototype name) */
static void VB_RecurseFindPosAtFrame(const sSkel *skel, const sAnimRot *rots, int bone, sQuat *quat,
                                     sVec3 *position) {
    sVec3 offset;
    sQuat turn;
    sQuat turned;
    int parent = skel->bones[bone].parent;

    if (quat != NULL) {
        AnimRot_Unpack(quat, &rots[bone]);
    }
    Vec3_Subtract(position, &skel->bones[bone].pos, &skel->bones[parent].pos);
    while (parent != -1 && skel->bones[parent].parent != -1) {
        bone = parent;
        parent = skel->bones[bone].parent;
        AnimRot_Unpack(&turn, &rots[bone]);
        Vec3_Subtract(&offset, &skel->bones[bone].pos, &skel->bones[parent].pos);
        Vec3_Rotate(position, position, &turn);
        Vec3_Offset(position, &offset);
        if (quat != NULL) {
            Quat_Mul(&turned, &turn, quat);
            Quat_Copy(quat, &turned);
        }
    }
}

/* A frame of an animation, and its root. For each time that the animation has repeated, the root moves by
   sAnimEntry.movement. Sic: that goes from the last frame to the first, the wrong way. `quat` and `position`
   may be NULL. (prototype name) */
static sAnimFrame *VB_Anim_GetFrame(sPlayerAnim *anim, sAnim *data, int frame, sQuat *quat, sVec3 *position) {
    int animFrame;
    sAnimFrame *found = data->frames;
    sAnimEntry *entry = anim->layers[0].anim;

    if (entry->flags & ANIM_LOOPS) {
        animFrame = frame % (data->numFrames - 1);
        found = (sAnimFrame *)((u32)found + animFrame * data->frameSize);
    } else {
        animFrame = MIN(frame, data->numFrames - 1);
        found = (sAnimFrame *)((u32)found + animFrame * data->frameSize);
    }
    if (quat != NULL) {
        sAnimRot *rots = found->rots;

        AnimRot_Unpack(quat, &rots[0]);
    }
    if (position != NULL) {
        f32 numLoops = frame / (data->numFrames - 1);

        Vec3_Copy(position, &found->rootPos);
        if (entry->flags & ANIM_LOOPS) {
            position->x += entry->movement.x * numLoops;
            position->z += entry->movement.z * numLoops;
        }
    }
    return found;
}

/* Works out the velocity of an animation. (prototype name) */
void VB_Anim_CalcVelocity(sAnimEntry *entry) {
    sAnim *anim = gVBResMgr.anims[entry->index];

    if (Vec3_GetLength(&entry->movement) < 0.001) {
        VB_Anim_CalcTotalDist(entry);
    }
    Vec3_Copy(&entry->velocity, &entry->movement);
    Vec3_ScaleBy(&entry->velocity, PLAYER_ANIM_RATE / anim->numFrames);
}

/* Nothing calls it. (prototype name) */
void VB_Anim_GetVelocity(const sAnimEntry *entry, sVec3 *velocity) {
    Vec3_Copy(velocity, &entry->velocity);
}

/* Gives the velocity of the animation on the ground: see sAnimEntry.velocity. (prototype name) */
void VB_Anim_GetVelocityXZ(sAnimEntry *entry, sVec2 *velocity) {
    velocity->x = entry->velocity.x;
    velocity->y = entry->velocity.z;
}

/* Works out the movement of an animation. (prototype name) */
void VB_Anim_CalcTotalDist(sAnimEntry *entry) {
    VB_Anim_CalcTotalNodeDist(gVBResMgr.anims[entry->index], &entry->movement, 0);
}

/* Where the root is in the first frame, from where it is in the last. Sic: always of the root, whatever
   `nodeIdx` says. (prototype name) */
static void VB_Anim_CalcTotalNodeDist(sAnim *anim, sVec3 *movement, int nodeIdx) {
    sAnimFrame *first = anim->frames;
    sAnimFrame *last = (sAnimFrame *)((u32)first + (anim->numFrames - 1) * anim->frameSize);

    movement->x = first->rootPos.x - last->rootPos.x;
    movement->y = first->rootPos.y - last->rootPos.y;
    movement->z = first->rootPos.z - last->rootPos.z;
}

/* Works out `leaveGndFrame`: the time of the hit, or the start of the jump if sooner. (prototype name) */
void VB_Anim_CalcLeaveGndFrame(sAnimEntry *entry) {
    entry->leaveGndFrame = entry->timeToHit;
    if (entry->jumpEndFrame > entry->jumpStartFrame &&
        entry->jumpStartFrame * MS_PER_FRAME < entry->leaveGndFrame) {
        entry->leaveGndFrame = entry->jumpStartFrame * MS_PER_FRAME;
    }
}

/* Did his jump begin `margin` frames ago or more? A margin below 0 looks ahead. FALSE for an animation
   without an ANIM_EVENT_JUMP. (prototype name) */
int VB_Anim_HaveFeetLeftGnd(sPlayerAnim *anim, int margin) {
    return anim->layers[0].state.frame >= anim->layers[0].anim->jumpStartFrame + margin
           && anim->layers[0].anim->jumpEndFrame != 0;
}

/* Did his jump end `margin` frames ago or more? A margin below 0 looks ahead. FALSE for an animation
   without an ANIM_EVENT_JUMP. (prototype name) */
int VB_Anim_HaveFeetReturnedToGnd(sPlayerAnim *anim, int margin) {
    return anim->layers[0].state.frame >= anim->layers[0].anim->jumpEndFrame + margin
           && anim->layers[0].anim->jumpEndFrame != 0;
}

/* Has the last change ended? (prototype name) */
int VB_Anim_IsBlendingFinished(sPlayerAnim *anim, u32 time) {
    return time > anim->layers[1].state.blendEndTime;
}

/* Changes the speed of the animation that plays. (prototype name) */
void VB_Anim_ChangeRate(sPlayerAnim *anim, f32 framesPerSecond, u32 time) {
    AnimState_ChangeRate(&anim->layers[0].state, framesPerSecond, time);
}

/* Which way the player looks on the court. When `bone` is not upright, the direction from it to `otherBone`
   counts too. (prototype name) */
void VB_Anim_Get2DDirn(sPlayerAnim *anim, u8 bone, u8 otherBone, sVec2 *facing) {
    sVec3 forward;
    sVec3 up;
    sVec3 looking;
    sVec3 upward;
    f32 upright;

    Vec3_Set(&forward, 0.0f, 0.0f, -1.0f);
    Vec3_Set(&up, 0.0f, 1.0f, 0.0f);
    Vec3_MulMat(&looking, &forward, &anim->pose->rot[bone]);
    Vec3_MulMat(&upward, &up, &anim->pose->rot[bone]);
    upright = Vec3_Dot(&up, &upward);
    if (upright > 0.5f) {
        facing->x = looking.x;
        facing->y = looking.z;
    } else {
        sVec3 way;
        f32 t = (0.5f - upright) * 2.0f;
        f32 scale;

        Vec3_Subtract(&way, &anim->pose->pos[otherBone], &anim->pose->pos[bone]);
        if (t > 1.0f) {
            t = 1.0f;
        }
        if (t < 0.0f) {
            t = 0.0f;
        }
        scale = 1.0f - t;
        facing->x = t * way.x + scale * looking.x;
        facing->y = t * way.z + scale * looking.z;
    }
    Vec2_NormalizeFast(facing);
}

/* The matrix of a player who looks that way. (prototype name) */
void VB_Anim_2DDirnToMat(const sVec2 *facing, sMat33 *rotation) {
    sVec3 looking;

    looking.x = facing->x;
    looking.y = 0.0f;
    looking.z = facing->y;
    Mat33_FromDirection(rotation, &looking);
    rotation->m[1][0] = -rotation->m[1][0];
    rotation->m[1][1] = -rotation->m[1][1];
    rotation->m[1][2] = -rotation->m[1][2];
    rotation->m[2][0] = -rotation->m[2][0];
    rotation->m[2][1] = -rotation->m[2][1];
    rotation->m[2][2] = -rotation->m[2][2];
    rotation->m[0][0] = -rotation->m[0][0];
    rotation->m[0][1] = -rotation->m[0][1];
    rotation->m[0][2] = -rotation->m[0][2];
}

// Vec3_Rotate() the other way. (invented name)
static inline void Vec3_RotateBack(sVec3 *out, const sVec3 *v, const sQuat *quat) {
    sQuat turned;

    turned.w = quat->x * v->x + quat->y * v->y + quat->z * v->z;
    turned.x = quat->w * v->x - quat->y * v->z + quat->z * v->y;
    turned.y = quat->w * v->y - quat->z * v->x + quat->x * v->z;
    turned.z = quat->w * v->z - quat->x * v->y + quat->y * v->x;
    out->x = turned.x * quat->w + turned.w * quat->x + turned.y * quat->z - turned.z * quat->y;
    out->y = turned.y * quat->w + turned.w * quat->y + turned.z * quat->x - turned.x * quat->z;
    out->z = turned.z * quat->w + turned.w * quat->z + turned.x * quat->y - turned.y * quat->x;
}

// out = a * the conjugate of b. `out` must be neither. (invented name)
static inline void Quat_MulConjugate(sQuat *out, const sQuat *a, const sQuat *b) {
    out->w = a->w * b->w - a->x * -b->x - a->y * -b->y - a->z * -b->z;
    out->x = a->w * -b->x + a->x * b->w + a->y * -b->z - a->z * -b->y;
    out->y = a->w * -b->y + a->y * b->w + a->z * -b->x - a->x * -b->z;
    out->z = a->w * -b->z + a->z * b->w + a->x * -b->y - a->y * -b->x;
}

/* Turns a bone of a pose, with those under it. (prototype name) */
void VB_Anim_ApplyRotNode(sSkel *skel, sSkelPose *pose, int bone, const sQuat *quat) {
    gpVBSkel = skel;
    gpVBOutput = pose;
    if (skel->bones[bone].child != -1) {
        VB_Anim_RecurseRemoveParent(skel->bones[bone].child, bone);
    }
    Quat_Copy(&gpVBOutput->quat[bone], quat);
    Mat33_FromQuat(&gpVBOutput->rot[bone], &gpVBOutput->quat[bone]);
    if (gpVBSkel->bones[bone].child != -1) {
        VB_Anim_RecurseApplyParent(gpVBSkel->bones[bone].child, bone);
    }
}

/* Puts a bone, those under it and those after it in the space of their parents. (prototype name) */
static void VB_Anim_RecurseRemoveParent(int bone, int parent) {
    sQuat quat;

    if (gpVBSkel->bones[bone].child != -1) {
        VB_Anim_RecurseRemoveParent(gpVBSkel->bones[bone].child, bone);
    }
    if (gpVBSkel->bones[bone].sibling != -1) {
        VB_Anim_RecurseRemoveParent(gpVBSkel->bones[bone].sibling, parent);
    }
    Vec3_OffsetBack(&gpVBOutput->pos[bone], &gpVBOutput->pos[parent]);
    Vec3_RotateBack(&gpVBOutput->pos[bone], &gpVBOutput->pos[bone], &gpVBOutput->quat[parent]);
    Quat_Copy(&quat, &gpVBOutput->quat[bone]);
    Quat_MulConjugate(&gpVBOutput->quat[bone], &quat, &gpVBOutput->quat[parent]);
}

/* Puts a bone, those after it and those under it back in the space of the court: undoes
   VB_Anim_RecurseRemoveParent(). (prototype name) */
static void VB_Anim_RecurseApplyParent(int bone, int parent) {
    sQuat quat;

    Vec3_Rotate(&gpVBOutput->pos[bone], &gpVBOutput->pos[bone], &gpVBOutput->quat[parent]);
    Vec3_Offset(&gpVBOutput->pos[bone], &gpVBOutput->pos[parent]);
    Quat_Copy(&quat, &gpVBOutput->quat[bone]);
    Quat_Mul(&gpVBOutput->quat[bone], &quat, &gpVBOutput->quat[parent]);
    Mat33_FromQuat(&gpVBOutput->rot[bone], &gpVBOutput->quat[bone]);
    if (gpVBSkel->bones[bone].sibling != -1) {
        VB_Anim_RecurseApplyParent(gpVBSkel->bones[bone].sibling, parent);
    }
    if (gpVBSkel->bones[bone].child != -1) {
        VB_Anim_RecurseApplyParent(gpVBSkel->bones[bone].child, bone);
    }
}

/* Lifts the pose of a player. (prototype name) */
void VB_Anim_ApplyYOffset(sPlayerAnim *anim, f32 height) {
    sSkelPose *pose = anim->pose;
    u32 i;

    for (i = 0; i < pose->numBones; i++) {
        pose->pos[i].y += height;
    }
}

/* Prints what a player is doing, for debugging: first its shadow, and then the text, which is red while the
   animation changes. (prototype name) */
void VB_Anim_DisplayDbgInfo(sPlayerAnim *anim, f32 x, f32 y, u8 player) {
    Fnt_SetScale(0.5f, 0.5f);
    Fnt_SetColor(0xff000000);
    Fnt_Printf(x + 2.0f, y + 2.0f, "Player %d", player);
    Fnt_Printf(x + 2.0f, y + 22.0f, "Prim %32s %i %1.3f", anim->layers[0].anim->name,
               anim->layers[0].state.frame, gVBPlyrTween[player]);
    if (anim->layers[1].anim != NULL) {
        Fnt_Printf(x + 2.0f, y + 42.0f, "Sec  %32s %i", anim->layers[1].anim->name,
                   anim->layers[1].state.frame);
    }
    if (PlayerAnim_HasLimb(anim)) {
        Fnt_Printf(x + 2.0f, y + 62.0f, "Sub %32s %i %f", anim->limb.anim->name, anim->limb.state.frame,
                   anim->limb.weight);
    }
    if (PlayerAnim_IsChanging(anim, g_game.time)) {
        Fnt_SetColor(Color_FromBytes(255, 255, 0, 0));
    } else {
        Fnt_SetColor(0xffffffff);
    }
    Fnt_Printf(x, y, "Player %d", player);
    Fnt_Printf(x, y + 20.0f, "Prim %32s %i %1.3f", anim->layers[0].anim->name, anim->layers[0].state.frame,
               gVBPlyrTween[player]);
    if (anim->layers[1].anim != NULL) {
        Fnt_Printf(x, y + 40.0f, "Sec  %32s %i", anim->layers[1].anim->name, anim->layers[1].state.frame);
    }
    if (PlayerAnim_HasLimb(anim)) {
        Fnt_Printf(x, y + 60.0f, "Sub %32s %i %f", anim->limb.anim->name, anim->limb.state.frame,
                   anim->limb.weight);
    }
    Fnt_SetScale(1.0f, 1.0f);
}

/* Checks the events of an animation: what printed each of them is gone. Nothing calls it. (prototype name) */
void VB_Anim_DisplayTrigInfo(sAnimEntry *entry, int sex) {
    u32 i;

    if (entry->numEvents != 0) {
        for (i = 0; i < entry->numEvents; i++) {
            sAnimEvent *event = &gpAnimTriggerList[sex][entry->firstEvent + i];

            switch (event->kind) {
            case VB_TRIG_THROWUP:
            case VB_TRIG_SERVE:
            case VB_TRIG_COL_ON:
            case ANIM_EVENT_HIT:
            case ANIM_EVENT_HIT_HELD:
            case VB_TRIG_SND:
            case VB_TRIG_BLENDIN:
            case ANIM_EVENT_HOLD:
            case ANIM_EVENT_EXTRA:
            case ANIM_EVENT_JUMP:
            case VB_TRIG_FOOT_WALK1:
            case VB_TRIG_FOOT_WALK2:
            case VB_TRIG_FOOT_RUN1:
            case VB_TRIG_FOOT_RUN2:
            case VB_TRIG_FOOT_JUMPTAKEOFF:
            case VB_TRIG_FOOT_JUMPLAND:
            case VB_TRIG_BOWL_WITHOFFSET:
                break;
            default:
                printf(" ID:%d INVALID value %d\n", i, event->kind);
                break;
            }
        }
    }
}

int g_nextAnimBuffer = 0;                   // the oldest, which VB_Anim_StreamAdd() loads over

/* Loads an animation that is not kept in memory, over the oldest of those. Returns the request, or -1
   if it is one of the others. (prototype name) */
int VB_Anim_StreamAdd(sAnimEntry *entry, const char *path) {
    int request;

    if (entry->flags & ANIM_ABSENT) {
        entry->data = gVBResMgr.animBuffers[g_nextAnimBuffer];
        request = Res_QueueLoadTo(entry->data, 0, entry->name, path, 0, 0, NULL, NULL, 0);
        g_nextAnimBuffer++;
        g_nextAnimBuffer %= NUM_ANIM_BUFFERS;
        return request;
    }
    return -1;
}
