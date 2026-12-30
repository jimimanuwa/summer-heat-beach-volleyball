// wind.h -- a wind that blows in gusts and turns a little (names are invented unless noted)

#ifndef WIND_H
#define WIND_H

#include "common.h"
#include "vbpart.h"
#include "vec.h"

// The angles are in degrees, and the periods in frames. All zero means the default values.
typedef struct {
    int maxStrength;
    int minStrength;
    int gustPeriod;
    int yaw;
    int yawRange;                           // to each side
    int yawPeriod;
    int Selected;                           // (prototype name)
    int pitch;
    sVec3 Vec;                              // (prototype name)
    f32 gustAngle;                          // these two go on with each update
    f32 yawAngle;
} sWind;

#define NUM_WINDS           6

extern sWind g_winds[NUM_WINDS];               // sway.c has them; "lvl.dat" gives the first five

void Wind_Update(sWind *wind, sVec3 *force);          // updates it, and gives its force
// With gravity, if `isHeavy`
void Wind_PushParticles(const sVec3 *force, sVBParticleSystem *system, int isHeavy);

#endif
