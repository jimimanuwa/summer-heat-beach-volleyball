// wind.c -- a wind that blows in gusts and turns a little

#include "common.h"
#include "vbpart.h"
#include "vec.h"
#include "wind.h"

#define ANGLE_PER_DEGREE    182
#define FULL_TURN           65536

#define GRAVITY             9.81f

/* Moves the wind on by a frame, and gives its force. At yaw 0 it blows towards x. */
void Wind_Update(sWind *wind, sVec3 *force) {
    f32 strength;
    f32 x;
    f32 y;
    f32 z;
    int yaw;
    int pitch;

    if (wind->gustPeriod == 0 || wind->yawPeriod == 0) {
        wind->yaw = 60;
        wind->gustPeriod = 600;
        wind->maxStrength = 45;
        wind->minStrength = 25;
        wind->yawRange = 7;
        wind->yawPeriod = 450;
        wind->pitch = 3;
    }
    yaw = wind->yaw + Angle_Sin(wind->yawAngle) * wind->yawRange;
    yaw *= ANGLE_PER_DEGREE;
    pitch = wind->pitch * ANGLE_PER_DEGREE;
    wind->gustAngle += FULL_TURN / wind->gustPeriod;
    wind->yawAngle += FULL_TURN / wind->yawPeriod;
    strength = (Angle_Cos(wind->gustAngle) + 1.0f) * (wind->maxStrength - wind->minStrength)
               + wind->minStrength;
    x = Angle_Cos(yaw) * Angle_Cos(pitch) * strength;
    z = Angle_Sin(yaw) * Angle_Cos(pitch) * strength;
    y = Angle_Sin(pitch) * strength;
    Vec3_Set(force, x, y, z);
}

/* Sets what pushes the particles: the wind, and gravity if they are heavy. */
void Wind_PushParticles(const sVec3 *force, sVBParticleSystem *system, int isHeavy) {
    Vec3_Copy(&system->wind.xyz, force);
    if (isHeavy) {
        system->wind.xyz.y -= GRAVITY;
    }
}
