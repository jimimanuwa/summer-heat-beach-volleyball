// rdrmem.h -- the memory that the renderer fills for every frame

#ifndef RDRMEM_H
#define RDRMEM_H

#include "common.h"

// How much the models of a level need: what Rdr_MemReInit shares out. Invented name.
typedef struct {
    u32 numClothPos;                        // positions of cloths (prototype name)
    u32 numClothNorm;                       // normals of cloths (prototype name)
    u32 numSkin;                            // positions of skins (prototype name)
    u32 numTexGen;                          // texture coordinates of texgen.h (prototype name)
    u32 numBillboards;                      // positions of them
    u32 numDsvVertices;
    u32 numColors;
    u32 numFXVert;                          // for rdrfx.c: vertices, strips, quads, discs and trails
                                            // (prototype name)
    u32 numFXCount;                         // (prototype name)
    u32 numFXQuadPool;                      // (prototype name)
    u32 numFXConePool;                      // (prototype name)
    u32 numFXSwipePool;                     // (prototype name)
} sRdrMemSizes;

void Rdr_MemReInit(const sRdrMemSizes *sizes);

#endif
