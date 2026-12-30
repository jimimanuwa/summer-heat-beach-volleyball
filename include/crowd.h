// crowd.h -- the public: a few animated models are drawn to textures, which all the billboards share
//
// The word "originators" is from an allocation tag. Every other name is invented.

#ifndef CROWD_H
#define CROWD_H

#include "anim.h"
#include "bb.h"
#include "common.h"
#include "rdrmem.h"
#include "shape.h"
#include "skel.h"

void Crowd_Init(u32 numOriginators);
void Crowd_AddSkin(sSkin *skin, char *name);
void Crowd_AddSprite(sBbSet *sprite, char *name);
void Crowd_AddAnim(sAnim *anim);
void Crowd_SetSkel(sSkel *skel);
void Crowd_FinishLoading(void);
void Crowd_AddSizes(sRdrMemSizes *sizes);
void Crowd_Update(int time);
void Crowd_Draw(const sVec3 *unkArg0, const sMat33 *unkArg1);      // it uses neither
void Crowd_ShiftTime(int delta);

#endif
