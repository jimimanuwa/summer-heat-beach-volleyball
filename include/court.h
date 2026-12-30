// court.h -- the net, the limits of the court, the nerds as things to hit, and small things for debugging:
// collision.c has them, but for gCrowdCamPosition, of crowd.c (names are invented unless noted)

#ifndef COURT_H
#define COURT_H

#include "common.h"
#include "geom.h"
#include "mat.h"
#include "vec.h"

// What a ball keeps of its speed when it hits something
typedef struct {
    f32 along;                                  // of the part along the surface
    f32 away;                                   // of the part towards it, which turns back
} sSurface;

#define BLOCKER_SPHERES     2

// What the balls hit of a nerd: a sphere in the air and another on the floor below it
typedef struct {
    u32     time;                               // of the last Blocker_Set(). Nothing reads it
    sSphere spheres[BLOCKER_SPHERES];
    u32     spheresHit;                         // one bit for each
    u32     cylindersHit;                       // always 0: it has none. As in sBody
} sBlocker;

extern sSphere gColChair;                   // the umpire's chair, for the players

// Half of the size of each. They are centred on the origin, and x is the length
extern sVec3   g_court;
extern sVec3   g_ballLimits;                // where the balls may be, up to the walls; y is the height of a
                                            // ball that lies (invented name: the prototype has gCourt, too
                                            // close to g_court)
extern sVec3   gOuterCourt;                 // the area round the court: another size in Beach Bowls
extern sVec3   gCrowdCamPosition;           // where CAMERA_BOWLS_AREA is (a place, not a size)

// The net
extern f32 gNetPos;                         // where it is
extern f32 gNetTop;                         // the top
extern f32 gNetBottom;                      // the bottom
extern f32 gNetPylon;                       // half of its length
extern f32 gNetWidth;                       // its thickness

void VB_Col_ResolvePos(sVec3 *to, const sVec3 *from);
void VB_Col_ResolveVel(sVec3 *velocity, const void *pPos, const sVec3 *normal, const sSurface *surface);
void Court_DrawChair(void);
void Court_DrawBowlsArea(void);
void Court_DrawCourt(void);
void Court_DrawNet(void);
void Blocker_Init(sBlocker *blocker);
void Blocker_Set(sBlocker *blocker, const sVec3 *pos, f32 radius, u32 time);
void Blocker_Draw(sBlocker *blocker, u32 color);

#endif
