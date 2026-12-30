// body.h -- the shapes of a player that the ball may hit (every name is invented)
//
// collision.c has the functions.

#ifndef BODY_H
#define BODY_H

#include "common.h"
#include "court.h"
#include "mat.h"
#include "skel.h"
#include "vec.h"

#define BODY_SPHERES        12
#define BODY_CYLINDERS      8

// The part of a player that a ball hits (sBallHit.part): sBody.spheres, and after them sBody.cylinders. The
// disc says what each one is: the files "player<n>.col" are all alike, and give the bones 0, 3, 7, 9, 13, 15,
// 17, 20, 21, 22, 24 and 27, and then 3, 5, 9, 11, 17, 19, 24 and 26, which "skel_f_body.skl" names
enum {
    BODY_PELVIS,
    BODY_LEFT_HIP,
    BODY_LEFT_TOES,
    BODY_RIGHT_HIP,
    BODY_RIGHT_TOES,
    BODY_CHEST,
    BODY_LEFT_SHOULDER,
    BODY_LEFT_HAND,
    BODY_NECK,
    BODY_HEAD,
    BODY_RIGHT_SHOULDER,
    BODY_RIGHT_HAND,
    BODY_LEFT_THIGH,
    BODY_LEFT_SHIN,
    BODY_RIGHT_THIGH,
    BODY_RIGHT_SHIN,
    BODY_LEFT_UPPER_ARM,
    BODY_LEFT_FOREARM,
    BODY_RIGHT_UPPER_ARM,
    BODY_RIGHT_FOREARM
};

// What is the same in both kinds
typedef struct {
    sVec3 pos;
    sVec3 velocity;                         // per second
    int   bone;                             // that it follows
} sBodyMotion;

// A joint
typedef struct {
    sSphere shape;
    sBodyMotion motion;
} sBodySphere;

// A limb, from a bone to its child
typedef struct {
    sCylinder shape;
    sBodyMotion motion;
} sBodyCylinder;

#define BODY_MAX_NORMALS    4

// The floor that he takes up, and what is in his way
typedef struct {
    sVec3 pos;                              // of the root, on the floor
    u8    unkC[0xC];
    f32   radius;
    u8    numNormals;                       // things that stop him in this step
    sVec3 normals[BODY_MAX_NORMALS];        // of each: it points to the thing. Longer for another player
} sBodyCircle;

typedef struct {
    u32           time;                     // of the last update, in milliseconds
    sBodyCircle   circle;
    sBodySphere   spheres[BODY_SPHERES];
    sBodyCylinder cylinders[BODY_CYLINDERS];
    u32           spheresHit;               // one bit for each
    u32           cylindersHit;             // the same, after 12 bits
} sBody;

typedef struct {
    int bone;
    int unk4;                               // of a cylinder: another bone that it covers, or 0
    f32 radius;
} sBodyShapeDef;

// The file that says what shapes a player has. Offsets from its start.
typedef struct {
    u8  unk0[0xC];
    int spheres;                            // BODY_SPHERES sBodyShapeDef
    int cylinders;                          // BODY_CYLINDERS
} sBodyDef;

void Body_Init(sBodyDef *def, sSkel *skel, sBody *body, int bMale);
void Body_Update(sBody *body, sSkelPose *pose, sSkel *skel, u32 time, int bMale);
void Body_Draw(sBody *body, f32 radius, u32 color);

#endif
