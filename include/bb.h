// bb.h -- billboards: sprites in the world that face the camera (".spr" files)

#ifndef BB_H
#define BB_H

#include "common.h"
#include "camera.h"
#include "mat.h"
#include "rdrmem.h"
#include "res.h"
#include "texture.h"
#include "vec.h"
#include "vu.h"

#define BB_MAX_OBJECTS      64              // in one frame
#define BB_MAX_STRIP        64              // billboards in one batch

#define BB_FLAG_READY       0x001           // the offsets are pointers now
#define BB_FLAG_UPRIGHT     0x400           // they turn to the camera about the y axis alone: see
                                            // Rdr_BillboardUPProc (invented name)

// Billboards with the same texture. Invented name.
typedef struct {
    u16          numBillboards;
    u16          gsState;                   // for Dma_AddGsState
    u32          first;
    u32          textureIndex;
    sRdrTexture *texture;
} sBbBatch;

// A .spr file: this and what it points to. The pointers are offsets until Bb_Setup. Invented name.
typedef struct {
    u32              flags;
    u32              base;                  // that the offsets count from
    u32              unk8;
    f32              radius;
    u32              unk10;
    u32              numPositions;          // four times the number of billboards
    u32              numBatches;
    u32              unk1C;
    sVec3            center;
    sVec3Quad       *positions;             // four for each billboard: its place, and three offsets from
                                            // there to corners. See vubillboardup.vsm
    u32             *colors;
    sBbBatch        *batches;
    u32              numTextures;
    sTextureNames *textureNames;
    sRdrTexture    **textures;
} sBbSet;

// Name from the allocation tag; members are invented.
typedef struct {
    sVec3  eye;                             // the camera in the space of the model
    f32    unkC;
    f32    scaleX;
    f32    scaleY;
    f32    scaleZ;
    f32    unk1C;
    sMat44 transform;                       // from the space of the model to that of the GS
} sVUBB;

// The billboards of the two frames. Invented name.
typedef struct {
    sVUConst *consts[2];
    u32       aNumBBQ[2];                   // (prototype name)
    u32       numObjects[2];
    sVUBB    *objects[2];
    u32       numPositions;
    sVec3Quad *positions[2];                 // see Rdr_MemReInit
} sBb;

// bb.c: invented names
//
// Rdr_BillboardUPProc and Rdr_BillboardSPRITEProc are assembly: they run VU0 over blocks of 16.
void   Bb_Init(void);
void   Bb_BeginFrame(void);
void   Bb_Setup(sBbSet *set, void *pVB);
void   Bb_AddSize(const sBbSet *set, sRdrMemSizes *sizes);
void   Rdr_BillboardUPProc(void *positions, int num);
void   Rdr_BillboardSPRITEProc(void *positions, int num);
sVec3Quad *Bb_Transform(const sVec3Quad *positions, const sCamera *pCam, u32 num,
                    void (*transform)(void *positions, int num));
void   Bb_Draw(const sBbSet *set, const sMat33 *rot, const sVec3 *pos);

#endif
