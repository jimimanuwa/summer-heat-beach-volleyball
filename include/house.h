// house.h -- the beach house, the credits and the demonstration (every name is invented)

#ifndef HOUSE_H
#define HOUSE_H

#include "common.h"
#include "game.h"
#include "quat.h"
#include "vec.h"

// What one can go to in the house
enum {
    HOUSE_COMPUTER,
    HOUSE_TV,
    HOUSE_CD_PLAYER,
    HOUSE_TROPHIES,
    NUM_HOUSE_SPOTS
};

// Where the camera has to be for a spot to be chosen
typedef struct {
    sVec3 pos;
    f32   width;                            // how far from it the camera may look
    f32   reach;
} sHouseTarget;

typedef struct {
    f32 limit;
    u32 parts;                              // one bit for each
} sHouseView;

#define NUM_HOUSE_VIEWS     7

typedef struct {
    sHouseView   views[NUM_HOUSE_VIEWS];    // what part of the house is seen as the camera goes round
    sVec3        spotPos[NUM_HOUSE_SPOTS];  // of the camera, in front of each spot
    sVec3        spotForward[NUM_HOUSE_SPOTS];
    sVec3        fromPos;                   // the way to a spot
    sVec3        toPos;
    sVec3        beforePos;
    sVec3        afterPos;
    sQuat        fromRot;
    sQuat        toRot;
    sQuat        spotRot[NUM_HOUSE_SPOTS];
    f32          spotFov[NUM_HOUSE_SPOTS];
    sHouseTarget targets[NUM_HOUSE_SPOTS];
    u32          spotParts[NUM_HOUSE_SPOTS];        // a spot can be chosen while one of these is seen
    f32          progress;                  // of the way to the spot, from 0 to 1
    f32          fov;                       // of the film that goes round the house, set by its camera
    u8           markAlpha;
    s8           direction;                 // 1 to the spot, -1 back, 0 when there is no movement
    f32          fromFov;
    f32          toFov;
    u8           spot;                      // HOUSE_...
} sHouse;

void Credits_Draw(u32 time);
void Credits_Update(void);
void Credits_Start(int time);
void Demo_Start(void);
void House_Start(int time);
void House_Update(u32 time);
int  House_GetNextSpot(int time, int isForward);
void House_LeaveSpot(void);

extern sHouse g_house;

#endif
