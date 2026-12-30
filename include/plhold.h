// plhold.h -- where the animation of a player holds the ball (names are invented)

#ifndef PLHOLD_H
#define PLHOLD_H

#include "animevent.h"
#include "common.h"
#include "player.h"
#include "quat.h"

#define HOLD_ACTIVE     1                   // sHold.flags

typedef struct {
    u32   flags;
    sVec3 pos;                              // in the world
    u8    bone;
    sQuat rot;
} sHold;

extern sHold gVBExtraBoneInfo[MAX_PLAYERS];     // (prototype name)

void Hold_Init(void);
void Hold_Clear(void);
void Hold_Update(void);

#endif
