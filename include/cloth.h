// cloth.h -- models whose vertices are the particles of a system: the net

#ifndef CLOTH_H
#define CLOTH_H

#include "common.h"
#include "mat.h"
#include "rdrmem.h"
#include "texgen.h"
#include "texture.h"
#include "vbpart.h"
#include "vec.h"
#include "vu.h"

#define CLOTH_MAX_OBJECTS   32              // in one frame
#define CLOTH_MAX_PARTICLES 424             // what fits in the scratchpad
#define CLOTH_MAX_VERTICES  160             // of a part

// sCloth.flags. 8 and 0x10 are the results of Cull_TestSphere. (invented names)
#define CLOTH_FLAG_READY    0x0001          // the offsets are pointers now
#define CLOTH_FLAG_LIT      0x0002
#define CLOTH_FLAG_HIGHLIGHT 0x0100         // the lights make a highlight on it
#define CLOTH_FLAG_KEPT_COLORS 0x0800       // it was lit in turns: its colors were kept. Nothing reads it
#define CLOTH_FLAG_EVEN     0x1000          // lit in even frames, as all those without _ODD. Nothing reads it
#define CLOTH_FLAG_ODD      0x2000          // lit in odd frames, if the models light in turns

typedef struct {
    char         name[40];
    sRdrTexture *texture;
} sClothTexture;                            // invented name

// What is drawn with the same textures. Invented name.
typedef struct {
    u16          unk0;
    u16          firstIndex;
    u16          numVertices;
    u16          numStrips;
    u16          firstStrip;
    u16          firstVertex;               // the next two are set when it is drawn
    u16          firstColor;
    u16          unkE;
    union {
        u32          index;                 // in sCloth.textures; 0 is none, and not the first
        sRdrTexture *texture;
    } textures[2];                          // of the two passes
    u16          gsState;                   // for Dma_AddGsState
    u16          firstTexCoord;             // in texGen
    sTexGen     *texGen;                    // of the second pass
} sClothPart;

// A file: this and what it points to. The pointers are offsets until Cloth_Setup. Invented name.
typedef struct {
    u32                base;                // that some of the offsets count from
    u32                unk4;
    u32                flags;
    u32                unkC;
    u32                numTextures;
    u32                numParts;
    u32                unk18[5];
    sVec3              center;
    f32                radius;
    sClothPart        *parts;
    sVBParticleSystem *particles;
    u16               *indices;             // of the particles that the vertices are
    void              *pTriUVIdx;           // (prototype name)
    void              *pUV;                 // (prototype name)
    u32               *colors;
    sClothTexture     *textures;
    sRdrTexture      **texturePointers;
    u32                textureSize;
    u32                numTexGens;
    sTexGen           *texGens;
    sVec4             *texCoords;
    sVec4             *strips;
} sCloth;

// The cloths of the two frames. Invented name.
typedef struct {
    sVUConst *consts[2];
    sVUPL    *objects[2];
    u32       numObjects[2];
    sVec3Quad *positions[2];
    sVec3Quad *normals[2];
    u32       numPositions[2];
    u32       numNormals[2];
} sClothSystem;

// cloth.c: invented names
void Cloth_Init(void);
void Cloth_BeginFrame(void);
void Cloth_Draw(sCloth *cloth, const sVec3 *pos);
void Cloth_Setup(sCloth *cloth, sVBParticleSystem *particles);
void Cloth_AddSize(const sCloth *cloth, sRdrMemSizes *sizes);

#endif
