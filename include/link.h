// link.h -- what turns the offsets of a file into pointers, after it is loaded (every name is invented)
//
// SubSkelSet_Link(), of the same unit, is in subskel.h.

#ifndef LINK_H
#define LINK_H

#include "gamecam.h"
#include "resdata.h"
#include "sound.h"

void GameCam_Link(sGameCam *cam);           // a ".cam"
void AnimObject_Link(sAnimObject *object);  // a ".paf"
void LevelSounds_Link(sLevelSounds *sounds);

#endif
