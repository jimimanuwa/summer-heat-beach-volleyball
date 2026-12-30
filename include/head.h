// head.h -- how a head turns to look at something (every name is invented)
// The functions are in umpire.c.

#ifndef HEAD_H
#define HEAD_H

#include "common.h"
#include "path.h"
#include "skel.h"
#include "vec.h"

void Head_GetAngles(const sVec3 *way, u16 *pitch, u16 *yaw);
// `spring` makes it turn little by little. NULL for none
void Head_LookAt(sPathSpring *spring, sSkelPose *pose, int head, int neck, const sVec3 *target, u16 yawRange,
                 u16 pitchRange, f32 seconds);
void Head_FollowPose(sPathSpring *spring, const sSkelPose *pose, int head, int neck, f32 seconds);
void Head_Turn(sPathSpring *spring, sSkelPose *pose, int head, int neck, const sVec3 *target, u16 yawRange,
               u16 pitchRange, f32 seconds, f32 weight);

#endif
