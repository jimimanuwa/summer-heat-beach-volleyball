// rdrmem.c -- the memory that the renderer fills for every frame
//
// Names are invented unless noted.

#include "common.h"
#include "rdrfx.h"
#include "mem.h"
#include "rdr.h"
#include "rdrmem.h"

// What the level needs, and the buffers. Those that the GS reads are two, one for each of the two frames.
typedef struct {
    sRdrMemSizes sizes;
    sVec3Quad   *fxPositions[2];
    sVec4       *fxTexCoords[2];
    sVec4       *fxStrips[2];
    sRdrFxBatch    *fxBatches;
    sRdrFxQuad     *fxQuads;
    sRdrFxDisc     *fxDiscs;
    sRdrFxTrail    *fxTrails;
    sVec3Quad   *clothPositions[2];
    sVec3Quad   *clothNormals[2];
    sVec3Quad   *skinPositions[2];
    sVec4       *texCoords[2];
    sVec3Quad   *billboardPositions[2];
    sVec3Quad   *dsvPositions[2];
    u32         *colors[2];
    u32         *fxColors[2];
    void        *memory;                    // all of them
    int          allocated;
} sRdrMem;

sRdrMem g_rdrMem;

/* Clears the memory sizes, and lets the renderer see them. (prototype name) */
void Rdr_MemInit(void) {
    sRdrMem *mem = &g_rdrMem;

    g_rdr.memSizes = &mem->sizes;
    memset(mem, 0, sizeof(*mem));
}

/* Allocates the buffers for a level and gives them to the modules. (prototype name) */
void Rdr_MemReInit(const sRdrMemSizes *sizes) {
    sRdrMem *mem = &g_rdrMem;
    u32 i;
    u32 heap = g_mem.current;
    sClothSystem *cloths = g_rdr.cloths;
    sSkinSystem *skins = g_rdr.skins;
    sTexGens *texGens = g_rdr.texGens;
    sBb *bb = g_rdr.bb;
    sDsvSystem *dsvs = g_rdr.dsvs;
    sLights *lights = g_rdr.lights;
    sRdrFxSystem *fx = g_rdr.fx;
    u32 size;
    u8 *memory;

    Mem_SetHeap(gMemMainHeap);
    mem->sizes.numClothPos = sizes->numClothPos;
    mem->sizes.numClothNorm = sizes->numClothNorm;
    mem->sizes.numSkin = sizes->numSkin;
    mem->sizes.numTexGen = sizes->numTexGen;
    mem->sizes.numBillboards = sizes->numBillboards;
    mem->sizes.numDsvVertices = sizes->numDsvVertices;
    mem->sizes.numColors = sizes->numColors;
    mem->sizes.numFXVert = sizes->numFXVert;
    mem->sizes.numFXCount = sizes->numFXCount;
    mem->sizes.numFXQuadPool = sizes->numFXQuadPool;
    mem->sizes.numFXConePool = sizes->numFXConePool;
    mem->sizes.numFXSwipePool = sizes->numFXSwipePool;

    // the items of rdrfx.c are counted twice, although both frames use the same
    size = (mem->sizes.numClothPos * sizeof(sVec3Quad) + mem->sizes.numClothNorm * sizeof(sVec3Quad)
            + mem->sizes.numSkin * sizeof(sVec3Quad) + mem->sizes.numTexGen * sizeof(sVec4)
            + mem->sizes.numBillboards * sizeof(sVec3Quad) + mem->sizes.numDsvVertices * sizeof(sVec3Quad)
            + mem->sizes.numFXVert * sizeof(sVec3Quad) + mem->sizes.numFXVert * sizeof(sVec4)
            + mem->sizes.numFXCount * sizeof(sVec4) + mem->sizes.numFXQuadPool * sizeof(sRdrFxQuad)
            + mem->sizes.numFXConePool * sizeof(sRdrFxDisc) + mem->sizes.numFXSwipePool * sizeof(sRdrFxTrail)
            + mem->sizes.numFXVert * sizeof(u32) + mem->sizes.numColors * sizeof(u32)) * 2
           + mem->sizes.numFXCount * sizeof(sRdrFxBatch);
    mem->memory = Mem_Malloc(size, "Rdr mem mgr");
    memset(mem->memory, 0, size);

    memory = mem->memory;
    mem->fxPositions[0] = (sVec3Quad *)memory;
    memory += mem->sizes.numFXVert * sizeof(sVec3Quad);
    mem->fxPositions[1] = (sVec3Quad *)memory;
    memory += mem->sizes.numFXVert * sizeof(sVec3Quad);
    mem->fxTexCoords[0] = (sVec4 *)memory;
    memory += mem->sizes.numFXVert * sizeof(sVec4);
    mem->fxTexCoords[1] = (sVec4 *)memory;
    memory += mem->sizes.numFXVert * sizeof(sVec4);
    mem->fxStrips[0] = (sVec4 *)memory;
    memory += mem->sizes.numFXCount * sizeof(sVec4);
    mem->fxStrips[1] = (sVec4 *)memory;
    memory += mem->sizes.numFXCount * sizeof(sVec4);
    mem->fxColors[0] = (u32 *)memory;
    memory += mem->sizes.numFXVert * sizeof(u32);
    mem->fxColors[1] = (u32 *)memory;
    memory += mem->sizes.numFXVert * sizeof(u32);
    mem->clothPositions[0] = (sVec3Quad *)memory;
    memory += mem->sizes.numClothPos * sizeof(sVec3Quad);
    mem->clothPositions[1] = (sVec3Quad *)memory;
    memory += mem->sizes.numClothPos * sizeof(sVec3Quad);
    mem->clothNormals[0] = (sVec3Quad *)memory;
    memory += mem->sizes.numClothNorm * sizeof(sVec3Quad);
    mem->clothNormals[1] = (sVec3Quad *)memory;
    memory += mem->sizes.numClothNorm * sizeof(sVec3Quad);
    mem->skinPositions[0] = (sVec3Quad *)memory;
    memory += mem->sizes.numSkin * sizeof(sVec3Quad);
    mem->skinPositions[1] = (sVec3Quad *)memory;
    memory += mem->sizes.numSkin * sizeof(sVec3Quad);
    mem->texCoords[0] = (sVec4 *)memory;
    memory += mem->sizes.numTexGen * sizeof(sVec4);
    mem->texCoords[1] = (sVec4 *)memory;
    memory += mem->sizes.numTexGen * sizeof(sVec4);
    mem->billboardPositions[0] = (sVec3Quad *)memory;
    memory += mem->sizes.numBillboards * sizeof(sVec3Quad);
    mem->billboardPositions[1] = (sVec3Quad *)memory;
    memory += mem->sizes.numBillboards * sizeof(sVec3Quad);
    mem->dsvPositions[0] = (sVec3Quad *)memory;
    memory += mem->sizes.numDsvVertices * sizeof(sVec3Quad);
    mem->dsvPositions[1] = (sVec3Quad *)memory;
    memory += mem->sizes.numDsvVertices * sizeof(sVec3Quad);
    mem->colors[0] = (u32 *)memory;
    memory += mem->sizes.numColors * sizeof(u32);
    mem->colors[1] = (u32 *)memory;
    memory += mem->sizes.numColors * sizeof(u32);
    mem->fxBatches = (sRdrFxBatch *)memory;
    memory += mem->sizes.numFXCount * sizeof(sRdrFxBatch);
    if (mem->sizes.numFXQuadPool) {
        mem->fxQuads = (sRdrFxQuad *)memory;
        memory += mem->sizes.numFXQuadPool * sizeof(sRdrFxQuad);
    } else {
        mem->fxQuads = NULL;
    }
    if (mem->sizes.numFXConePool) {
        mem->fxDiscs = (sRdrFxDisc *)memory;
        memory += mem->sizes.numFXConePool * sizeof(sRdrFxDisc);
    } else {
        mem->fxDiscs = NULL;
    }
    if (mem->sizes.numFXSwipePool) {
        mem->fxTrails = (sRdrFxTrail *)memory;
    } else {
        mem->fxTrails = NULL;
    }

    for (i = 0; i < 2; i++) {
        fx->positions[i] = mem->fxPositions[i];
        fx->texCoords[i] = mem->fxTexCoords[i];
        fx->strips[i] = mem->fxStrips[i];
        fx->colors[i] = mem->fxColors[i];
        cloths->positions[i] = mem->clothPositions[i];
        cloths->normals[i] = mem->clothNormals[i];
        skins->positions[i] = mem->skinPositions[i];
        texGens->texCoords[i] = mem->texCoords[i];
        bb->positions[i] = mem->billboardPositions[i];
        dsvs->positions[i] = mem->dsvPositions[i];
        lights->vertexColors[i] = mem->colors[i];
    }
    fx->batches = mem->fxBatches;
    fx->quads.items = mem->fxQuads;
    fx->quads.max = mem->sizes.numFXQuadPool;
    fx->discs.items = mem->fxDiscs;
    fx->discs.max = mem->sizes.numFXConePool;
    fx->trails.items = mem->fxTrails;
    fx->trails.max = mem->sizes.numFXSwipePool;
    mem->allocated = TRUE;
    Mem_SetHeap(heap);
    Rdr_FXReInit();
}
