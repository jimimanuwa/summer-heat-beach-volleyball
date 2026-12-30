// sway.h -- what sways in a level: the cloths and the trees (every name is invented)

#ifndef SWAY_H
#define SWAY_H

#include "common.h"
#include "vbpart.h"

// net.c
void Net_SetBall(sVBParticleSystem *net);             // gives the net the ball that pushes it
void Net_PushWithBall(sVBParticleSystem *net, u32 time);

// sway.c
// Updates them. The times are sGame.fwdTime and sGame.time.
void Sway_Update(u32 time, u32 ballTime);
void Sway_SetTime(u32 time);                           // sets the time of all of them

#endif
