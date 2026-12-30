// collision.c -- what things run into: the shapes of a player that the ball may hit, the net, the limits of
// the court, and the nerds
//
// Names are invented unless noted.

#include "ball.h"
#include "body.h"
#include "court.h"
#include "game.h"
#include "prim.h"

// These two are a little longer than the bones, and the spheres of the hands are at their ends
#define CYLINDER_LEFT_FOREARM   (BODY_LEFT_FOREARM - BODY_SPHERES)
#define CYLINDER_RIGHT_FOREARM  (BODY_RIGHT_FOREARM - BODY_SPHERES)
#define HAND_LENGTH         0.01f
#define LONG_HAND_LENGTH    0.02f
#define LINE_HEIGHT         0.2f

sSphere gColChair = { { 0.0f, 0.0f, 7.4f }, 0.8f };
sVec3   g_court;
sVec3   g_ballLimits;
sVec3   gOuterCourt;

sSurface gColSurfArena = { 0.8f, 0.1f };
sSurface gColSurfArenaFloor_Normal = { 0.55f, 0.4f };
sSurface gColSurfPlyr = { 0.9f, 0.7f };
sSurface gColSurfOther = { 1.0f, 1.0f };        // nothing uses it, as in the prototype (prototype name)
sSurface gColSurfPlyr2Obj = { 1.0f, 0.0f };     // nor does anything use this one (prototype name)
sSurface gColSurfNet = { 0.4f, 0.2f };
sSurface gColSurfNerd = { 0.95f, 0.7f };
sSurface gColSurfBall = { 0.5f, 0.5f };
sSurface gColSurfArenaFloor_Bowls = { 0.5f, 0.5f };
sSurface g_colSurfArenaFloorIce = { 0.1f, 0.2f };

f32 gNetPos = 0.0f;
f32 gNetTop = 2.2f;
f32 gNetBottom = 1.0934f;
f32 gNetPylon = 4.0f;
f32 gNetWidth = 0.0f;

f32 gImpulseVelScale = 5.2f;                   // nothing uses it, as in the prototype (prototype name)
f32 gImpulseDistScale = 26.0f;                 // nor does anything use this one (prototype name)

sSurface *gpColSurfArenaFloor = NULL;

/* Measures the bones of a skeleton, then gives the shapes of a player their bones and sizes from the file
   `def`. Each shape is thicker by the radius of a ball, and the arms are longer by the hands. Without `def`
   it only measures the bones and sets the radius of `body`. */
void Body_Init(sBodyDef *def, sSkel *skel, sBody *body, int bMale) {
    int i;
    sVec3 offset;
    sVec3 *end;
    sBodyShapeDef *shapes;

    // BUG: VB_Res_ConstructLevel() passes NULL for `body`, so for it this writes to the address 0x1c.
    body->circle.radius = 0.4f;
    for (i = 0; i < skel->numBones; i++) {
        if (skel->bones[i].child >= 0) {
            end = &skel->bones[skel->bones[i].child].pos;
            Vec3_Subtract(&offset, end, &skel->bones[i].pos);
            skel->bones[i].length = Vec3_GetLengthExact(&offset);
        } else {
            skel->bones[i].length = 0.0f;
        }
    }

    if (def) {
        shapes = (sBodyShapeDef *)((u32)def + def->spheres);
        for (i = 0; i < BODY_SPHERES; i++) {
            body->spheres[i].motion.bone = shapes[i].bone;
            body->spheres[i].shape.radius = shapes[i].radius + BALL_RADIUS;
        }
        shapes = (sBodyShapeDef *)((u32)def + def->cylinders);
        for (i = 0; i < BODY_CYLINDERS; i++) {
            body->cylinders[i].motion.bone = shapes[i].bone;
            body->cylinders[i].shape.radius = shapes[i].radius + BALL_RADIUS;
            if (shapes[i].unk4) {
                body->cylinders[i].shape.length =
                    skel->bones[shapes[i].bone].length + skel->bones[shapes[i].unk4].length;
            } else {
                body->cylinders[i].shape.length = skel->bones[shapes[i].bone].length;
            }
            if (i == CYLINDER_LEFT_FOREARM || i == CYLINDER_RIGHT_FOREARM) {
                if (bMale) {
                    body->cylinders[i].shape.length += LONG_HAND_LENGTH;
                } else {
                    body->cylinders[i].shape.length += HAND_LENGTH;
                }
            }
        }
        body->spheresHit = 0;
        body->cylindersHit = 0;
    }
}

/* Takes the shapes to where the bones are, and works out their velocities. */
void Body_Update(sBody *body, sSkelPose *pose, sSkel *skel, u32 time, int bMale) {
    u32 i;
    sVec3 direction;
    sVec3 leftHand;
    sVec3 rightHand;
    sVec3 offset;
    sVec3 *from;
    sVec3 *to;
    f32 elapsed = time - body->time;
    f32 handLength;

    if (bMale) {
        handLength = LONG_HAND_LENGTH;
    } else {
        handLength = HAND_LENGTH;
    }
    Vec3_Copy(&body->circle.pos, &pose->pos[0]);
    body->circle.pos.y = 0.0f;

    for (i = 0; i < BODY_CYLINDERS; i++) {
        if (elapsed > 0.0f) {
            Vec3_Subtract(&offset, &pose->pos[body->cylinders[i].motion.bone],
                          &body->cylinders[i].motion.pos);
            Vec3_Scale(&body->cylinders[i].motion.velocity, &offset, 1000.0f / elapsed);
        }
        Vec3_Copy(&body->cylinders[i].motion.pos, &pose->pos[body->cylinders[i].motion.bone]);
        from = &pose->pos[body->cylinders[i].motion.bone];
        to = &pose->pos[skel->bones[body->cylinders[i].motion.bone].child];
        Vec3_Subtract(&direction, to, from);
        Vec3_NormalizeFast(&direction);
        if (i == CYLINDER_LEFT_FOREARM) {
            leftHand.x = direction.x * handLength;
            leftHand.y = direction.y * handLength;
            leftHand.z = direction.z * handLength;
        } else if (i == CYLINDER_RIGHT_FOREARM) {
            rightHand.x = direction.x * handLength;
            rightHand.y = direction.y * handLength;
            rightHand.z = direction.z * handLength;
        }
        Mat33_FromDirection(&body->cylinders[i].shape.rot, &direction);
    }

    for (i = 0; i < BODY_SPHERES; i++) {
        sVec3 pos;

        Vec3_Copy(&pos, &pose->pos[body->spheres[i].motion.bone]);
        if (i == BODY_RIGHT_HAND) {
            Vec3_Offset(&pos, &rightHand);
        } else if (i == BODY_LEFT_HAND) {
            Vec3_Offset(&pos, &leftHand);
        }
        if (elapsed > 0.0f) {
            Vec3_Subtract(&offset, &pos, &body->spheres[i].motion.pos);
            Vec3_Scale(&body->spheres[i].motion.velocity, &offset, 1000.0f / elapsed);
        }
        Vec3_Copy(&body->spheres[i].motion.pos, &pos);
    }
    body->time = time;
    body->cylindersHit = 0;
    body->spheresHit = 0;
}

/* For debugging: shows the shapes in `color`, in blue those that the ball has hit, and a red sphere of
   `radius` about the first of them. */
void Body_Draw(sBody *body, f32 radius, u32 color) {
    int i;

    Prim_AddSphere(&body->spheres[0].motion.pos, radius, Color_Pack(255, 255, 0, 0));
    for (i = 0; i < BODY_SPHERES; i++) {
        sBodySphere *sphere = &body->spheres[i];

        if (body->spheresHit & (1UL << i)) {
            Prim_AddSphere(&body->spheres[i].motion.pos, sphere->shape.radius,
                           Color_Pack(255, 0, 0, 255));
        } else {
            Prim_AddSphere(&body->spheres[i].motion.pos, sphere->shape.radius, color);
        }
    }
    for (i = 0; i < BODY_CYLINDERS; i++) {
        sBodyCylinder *cylinder = &body->cylinders[i];

        if (body->cylindersHit & (1UL << (i + BODY_SPHERES))) {
            Prim_AddCylinder(&body->cylinders[i].motion.pos, &body->cylinders[i].shape.rot.rows[2],
                             cylinder->shape.length, cylinder->shape.radius, Color_Pack(255, 0, 0, 255));
        } else {
            Prim_AddCylinder(&body->cylinders[i].motion.pos, &body->cylinders[i].shape.rot.rows[2],
                             cylinder->shape.length, cylinder->shape.radius, color);
        }
    }
}

/* Copies the place: nothing limits it. (prototype name) */
void VB_Col_ResolvePos(sVec3 *to, const sVec3 *from) {
    Vec3_Copy(to, from);
}

/* Bounces a velocity off a plane: `surface` says how much is kept of the part along the plane, and of the
   part towards it, which turns back. `pPos` is not used. (prototype name) */
void VB_Col_ResolveVel(sVec3 *velocity, const void *pPos, const sVec3 *normal, const sSurface *surface) {
    sVec3 across;
    sVec3 along;

    Vec3_Scale(&across, normal, Vec3_Dot(normal, velocity));
    Vec3_Subtract(&along, velocity, &across);
    Vec3_ScaleBy(&across, -surface->away);
    Vec3_ScaleBy(&along, surface->along);
    Vec3_Add(velocity, &across, &along);
}

/* For debugging: shows the sphere that keeps the players off the umpire's chair. Nothing calls it. */
void Court_DrawChair(void) {
    Prim_AddSphere(&gColChair.center, gColChair.radius, 0xFF00FF00);
}

/* For debugging: shows the limits of the area for Beach Bowls, and the line that parts it in the middle. */
void Court_DrawBowlsArea(void) {
    sVec3 vec;                                  // the size of the area, then a corner of the line
    sVec3 lineSize;

    Vec3_Copy(&vec, &gOuterCourt);
    Vec3_ScaleBy(&vec, -2.0f);
    vec.y = LINE_HEIGHT;
    Prim_AddBox(&gOuterCourt, &vec, 0xFFFF0000);
    Vec3_Set(&vec, 0.0f, 0.0f, gOuterCourt.z);
    Vec3_Set(&lineSize, 0.0f, LINE_HEIGHT, gOuterCourt.z * -2.0f);
    Prim_AddBox(&vec, &lineSize, 0xFFFF0000);
}

/* For debugging: shows the limits of the court. */
void Court_DrawCourt(void) {
    sVec3 size;

    Vec3_Copy(&size, &g_court);
    Vec3_ScaleBy(&size, -2.0f);
    size.y = LINE_HEIGHT;
    Prim_AddBox(&g_court, &size, 0xFFFF0000);
}

/* For debugging: shows the edges of the net as a box. Nothing calls it. */
void Court_DrawNet(void) {
    sVec3 corner;
    sVec3 size;

    Vec3_Set(&corner, gNetPos - gNetWidth * 0.5f, gNetBottom, -gNetPylon);
    Vec3_Set(&size, gNetPos + gNetWidth, gNetTop - gNetBottom, gNetPylon * 2.0);
    Prim_AddBox(&corner, &size, Color_Pack(255, 255, 0, 0));
}

/* Gives the two spheres a first radius. Blocker_Set() gives them their place, and another radius. */
void Blocker_Init(sBlocker *blocker) {
    int i;

    for (i = 0; i < BLOCKER_SPHERES; i++) {
        blocker->spheres[i].radius = 0.35f;
    }
    blocker->spheresHit = 0;
    blocker->cylindersHit = 0;
}

/* Puts one sphere at `pos` and the other on the floor below it, both of this radius, and forgets that a ball
   has hit them. */
void Blocker_Set(sBlocker *blocker, const sVec3 *pos, f32 radius, u32 time) {
    sVec3 floor = *pos;

    floor.y = 0.0f;
    blocker->spheres[0].center = *pos;
    blocker->spheres[1].center = floor;
    blocker->spheres[0].radius = radius;
    blocker->spheres[1].radius = radius;
    blocker->time = time;
    blocker->spheresHit = 0;
}

/* For debugging: shows the two spheres. A hit makes no difference: both branches are the same. Nothing calls
   it. */
void Blocker_Draw(sBlocker *blocker, u32 color) {
    int i;

    for (i = 0; i < BLOCKER_SPHERES; i++) {
        sSphere *sphere = &blocker->spheres[i];

        if (blocker->spheresHit) {
            Prim_AddSphere(&sphere->center, sphere->radius, color);
        } else {
            Prim_AddSphere(&sphere->center, sphere->radius, color);
        }
    }
}
