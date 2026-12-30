// cull.h -- what the camera sees

#ifndef CULL_H
#define CULL_H

#include "common.h"
#include "vec.h"

// Invented names. The last two are flags of the models too.
#define CULL_OUTSIDE        0x00
#define CULL_CROSSING       0x08            // has to be clipped
#define CULL_INSIDE         0x10

// cull.c: invented names
u32 Cull_TestSphere(const sVec3 *center, f32 radius);
int Cull_IsPointOutside(const sVec3 *point);

#endif
