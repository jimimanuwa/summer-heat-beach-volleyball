// plhold.c -- where the animation of a player holds the ball
//
// The names are invented, but for gVBExtraBoneInfo, which is that of the prototype.

#include "plhold.h"
#include "libc.h"
#include "vec.h"

sHold gVBExtraBoneInfo[MAX_PLAYERS];

/* No player holds the ball, and the places where they held it are cleared too. */
void Hold_Init(void) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        memset(&gVBExtraBoneInfo[i], 0, sizeof(gVBExtraBoneInfo[i]));
    }
}

/* No player holds the ball. */
void Hold_Clear(void) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        gVBExtraBoneInfo[i].flags = 0;
    }
}

/* An event of an animation: the hand has the ball. It goes there little by little if it was elsewhere. */
void Hold_Update(void) {
    sHold *hold = &gVBExtraBoneInfo[gpVB_AnimTrigCurPlyr->index];
    sVec3 offset;

    hold->bone = gpAnimCurrentTrigger->bone;
    Vec3_Copy(&offset, &gpAnimCurrentTrigger->u.offset);
    if (hold->flags & HOLD_ACTIVE) {
        f32 weight;
        f32 oldWeight;
        sVec3 pos;
        sQuat from;
        sQuat to;

        Vec3_Rotate(&pos, &offset, &gpVB_AnimTrigCurPlyr->anim.pose->quat[gpAnimCurrentTrigger->bone]);
        Vec3_Offset(&pos, &gpVB_AnimTrigCurPlyr->anim.pose->pos[gpAnimCurrentTrigger->bone]);
        weight = gAnimCurrentTriggerWeight;
        oldWeight = 1.0f - weight;
        hold->pos.x = oldWeight * hold->pos.x + weight * pos.x;
        hold->pos.y = oldWeight * hold->pos.y + weight * pos.y;
        hold->pos.z = oldWeight * hold->pos.z + weight * pos.z;
        Quat_Copy(&from, &hold->rot);
        Quat_Copy(&to, &gpVB_AnimTrigCurPlyr->anim.pose->quat[gpAnimCurrentTrigger->bone]);
        Quat_Slerp(&hold->rot, &from, &to, gAnimCurrentTriggerWeight);
    } else {
        hold->flags |= HOLD_ACTIVE;
        Vec3_Rotate(&hold->pos, &offset, &gpVB_AnimTrigCurPlyr->anim.pose->quat[gpAnimCurrentTrigger->bone]);
        Vec3_Offset(&hold->pos, &gpVB_AnimTrigCurPlyr->anim.pose->pos[gpAnimCurrentTrigger->bone]);
        Quat_Copy(&hold->rot, &gpVB_AnimTrigCurPlyr->anim.pose->quat[gpAnimCurrentTrigger->bone]);
    }
}
