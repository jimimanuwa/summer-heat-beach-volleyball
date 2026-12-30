// animobj.h -- the objects of a level that move by themselves (every name is invented)
//
// resdata.h has the sAnimObject.

#ifndef ANIMOBJ_H
#define ANIMOBJ_H

#include "common.h"
#include "resdata.h"

void AnimObject_Update(sAnimObject *object, u32 time);
void AnimObject_Start(sAnimObject *object, u32 time);                   // from the beginning
void AnimObjects_Start(sAnimObject **objects, u32 count, u32 time);
void AnimObjects_Update(sAnimObject **objects, u32 count, u32 time);    // those that show
void AnimObjects_Delay(sAnimObject **objects, u32 count, int delta);    // puts them later
void FileName_SetExtension(char *name, const char *extension);          // `extension` has the dot
void AnimObject_Load(sAnimObject *object);                              // its files

#endif
