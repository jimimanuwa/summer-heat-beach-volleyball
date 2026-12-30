// ballpower.h -- what a ball that was hit hard shows around it: see effect.c
//
// "ballpow" is in the names of the textures. The other names are invented.

#ifndef BALLPOWER_H
#define BALLPOWER_H

#include "common.h"
#include "rdrfx.h"
#include "vec.h"

#define NUM_BALL_POWERS         3               // squares, one over the other

typedef struct {
    sRdrFxQuad  quads[NUM_BALL_POWERS];
    sVec3       position;
    f32         strength;                       // 0 hides them
    f32         startSizes[NUM_BALL_POWERS];
    f32         endSizes[NUM_BALL_POWERS];
    u32         durations[NUM_BALL_POWERS];
    u32         unk1B4[NUM_BALL_POWERS];        // the same as `durations`. Nothing reads it
    sRdrFxColor startColors[NUM_BALL_POWERS];
    sRdrFxColor endColors[NUM_BALL_POWERS];
} sBallPower;

#endif
