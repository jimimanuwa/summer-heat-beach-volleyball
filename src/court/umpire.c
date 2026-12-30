// umpire.c -- the umpire, who looks at the ball, and how a head turns to look at something

#include "cameras.h"
#include "common.h"
#include "game.h"
#include "head.h"
#include "mat.h"
#include "path.h"
#include "planim.h"
#include "player.h"
#include "quat.h"
#include "setup.h"
#include "skel.h"
#include "vec.h"

#define ANIMS_UMPIRE        3               // in g_anims

#define UMPIRE_HEAD         7               // the bone
#define UMPIRE_LOOK_RANGE   8192            // how far he turns it, to each side
#define BLEND_FRAMES        10              // that the change to his next animation takes

sVBUmpire gUmpire;

/* How fast he turns his head; he says nothing yet. */
void Umpire_Reset(void) {
    gUmpire.look.drag = 6.0f;
    gUmpire.look.inertia = 10.0f;
    gUmpire.source = -1;
}

/* Puts him on his chair, or standing on the ice. `name`, that of his files, is not used. */
void Umpire_Init(const char *name) {
    const sVec3 *position;
    const sMat33 *rotation;

    VB_Anim_Init(&gUmpire.anim, gUmpire.skel, &gUmpire.pose);
    VB_Anim_Construct(&gUmpire.anim, g_anims[ANIMS_UMPIRE], g_game.time);
    if (g_setup.levelArchive == LEVEL_ICE_COURT) {
        Vec3_Set(&gUmpire.position, 0.00013f, 1.0f, 6.5f);
    } else {
        Vec3_Set(&gUmpire.position, 0.00013f, 2.16956f, 5.88746f);
    }
    position = &gUmpire.position;
    rotation = &g_mat33Identity;
    VB_Anim_SetStartOrientation(&gUmpire.anim.layers[0], position, rotation);
    VB_Anim_SetStartOrientation(&gUmpire.anim.layers[1], position, rotation);
    Vec3_Copy(&gUmpire.look.pos, &g_vec3Zero);
    Umpire_Play(UMPIRE_ANIM_IDLE);
}

/* Moves him. While he does nothing else, he follows the ball with his head: that comes and goes with the
   animation. */
void Umpire_Update(u32 time) {
    sPlayerAnim *anim = &gUmpire.anim;
    sAnimLayer *last = &anim->layers[1];
    sAnimEntry *idle = g_anims[ANIMS_UMPIRE];
    f32 seconds;
    int isIdle;
    int wasIdle;

    if (!Umpire_IsPresent()) {
        return;
    }
    seconds = (int)g_game.timeInc * 0.001f;
    if (seconds == 0.0f) {
        return;
    }
    VB_Anim_Output(anim, time, FALSE, TRUE);
    isIdle = anim->layers[0].anim == idle;
    wasIdle = last->anim != NULL && last->anim == idle;
    if ((anim->flags & PLANIM_CHANGING) && (isIdle || wasIdle)) {
        sMat33 *rot = &gUmpire.pose.rot[UMPIRE_HEAD];
        sQuat from;
        sQuat to;
        sQuat quat;
        f32 weight;

        Quat_FromMat33(&from, rot);
        Head_LookAt(&gUmpire.look, &gUmpire.pose, UMPIRE_HEAD, UMPIRE_HEAD,
                    &g_balls[g_ballInPlay].position, UMPIRE_LOOK_RANGE, UMPIRE_LOOK_RANGE, seconds);
        Quat_FromMat33(&to, rot);
        // How far the change to the next animation is, from 0 to 1
        if (time < last->state.blendStartTime) {
            weight = 0.0f;
        } else if (time > last->state.blendEndTime) {
            weight = 1.0f;
        } else {
            weight = (f32)(time - last->state.blendStartTime)
                     / (last->state.blendEndTime - last->state.blendStartTime);
        }
        if (wasIdle) {
            weight = 1.0f - weight;
        }
        Quat_Slerp(&quat, &from, &to, weight);
        Mat33_FromQuat(rot, &quat);
    } else if (isIdle) {
        Head_LookAt(&gUmpire.look, &gUmpire.pose, UMPIRE_HEAD, UMPIRE_HEAD,
                    &g_balls[g_ballInPlay].position, UMPIRE_LOOK_RANGE, UMPIRE_LOOK_RANGE, seconds);
    }
    if (!isIdle && Anim_IsEnding(anim, time, BLEND_FRAMES)) {
        Umpire_Play(UMPIRE_ANIM_IDLE);
    }
}

/* The angles of a direction in the space of the neck. A head looks to the negative z. */
void Head_GetAngles(const sVec3 *way, u16 *pitch, u16 *yaw) {
    f32 length = Float_Sqrt(way->x * way->x + way->z * way->z);

    if (length > 0.0f) {
        *pitch = Angle_Get(way->y, length);
        *yaw = Angle_Get(-way->x, -way->z);
        return;
    }
    *pitch = 0;
    *yaw = 0;
}

/* Turns the head to `target`, but not farther than the two angles to each side of where the neck points. */
void Head_LookAt(sPathSpring *spring, sSkelPose *pose, int head, int neck, const sVec3 *target, u16 yawRange,
                 u16 pitchRange, f32 seconds) {
    const sVec3 *pos = &pose->pos[head];
    sMat33 *headRot = &pose->rot[head];
    const sMat33 *neckRot = &pose->rot[neck];
    sVec3 way;
    sVec3 local;
    sMat33 rot;
    sMat33 turned;
    u16 pitch;
    u16 yaw;

    Vec3_Subtract(&way, target, pos);
    Vec3_MulMatTransposed(&local, &way, neckRot);
    Head_GetAngles(&local, &pitch, &yaw);
    pitch = Angle_Clamp(pitch, 0, pitchRange);
    yaw = Angle_Clamp(yaw, 0, yawRange);
    Mat33_SetIdentity(&rot);
    Mat33_SetAngles(&rot, pitch, yaw, 0);
    if (spring != NULL) {
        Vec3_Set(&way, 0.0f, 0.0f, -1.0f);
        Vec3_MulMat(&local, &way, &rot);
        Path_MoveSpring(spring, &local, seconds);
        Head_GetAngles(&spring->pos, &pitch, &yaw);
        Mat33_SetIdentity(&rot);
        Mat33_SetAngles(&rot, pitch, yaw, 0);
    }
    Mat33_Mul(&turned, &rot, neckRot);
    Mat33_Copy(headRot, &turned);
}

/* Moves the spring to where the animation has the head, for when the head begins to turn. */
void Head_FollowPose(sPathSpring *spring, const sSkelPose *pose, int head, int neck, f32 seconds) {
    const sMat33 *neckRot = &pose->rot[neck];
    const sMat33 *headRot = &pose->rot[head];
    sMat33 rot;
    sVec3 way;
    sVec3 local;

    if (spring == NULL) {
        return;
    }
    Mat33_MulTransposed(&rot, headRot, neckRot);
    Vec3_Set(&way, 0.0f, 0.0f, -1.0f);
    Vec3_MulMat(&local, &way, &rot);
    Path_MoveSpring(spring, &local, seconds);
}

/* Head_LookAt() in part: with a weight of 0 the head stays as the animation has it. */
void Head_Turn(sPathSpring *spring, sSkelPose *pose, int head, int neck, const sVec3 *target, u16 yawRange,
               u16 pitchRange, f32 seconds, f32 weight) {
    if (weight == 0.0f) {
        Head_FollowPose(spring, pose, head, neck, seconds);
        return;
    } else if (weight == 1.0f) {
        Head_LookAt(spring, pose, head, neck, target, yawRange, pitchRange, seconds);
        return;
    } else {
        sMat33 *rot = &pose->rot[head];
        sQuat from;
        sQuat to;
        sQuat quat;

        Head_FollowPose(spring, pose, head, neck, seconds);
        Quat_FromMat33(&from, rot);
        Head_LookAt(spring, pose, head, neck, target, yawRange, pitchRange, seconds);
        Quat_FromMat33(&to, rot);
        Quat_Slerp(&quat, &from, &to, weight);
        Mat33_FromQuat(rot, &quat);
    }
}

/* Changes to one of his animations, UMPIRE_ANIM_... */
void Umpire_Play(eUmpireAnim anim) {
    const sVec3 *position = &gUmpire.position;
    const sMat33 *rotation = &g_mat33Identity;

    VB_Anim_Set(&gUmpire.anim, &g_anims[ANIMS_UMPIRE][anim], g_game.time, 0, BLEND_FRAMES, position,
                (sMat33 *)rotation, TRUE, PLAYER_ANIM_RATE);
}

/* Is he in no animation but the first? */
int Umpire_IsIdle(void) {
    return gUmpire.anim.layers[0].anim == &g_anims[ANIMS_UMPIRE][UMPIRE_ANIM_IDLE];
}
