// alpha.h -- transparent models, which are drawn last and in order

#ifndef ALPHA_H
#define ALPHA_H

#include "common.h"
#include "mat.h"
#include "shape.h"
#include "vec.h"

#define ALPHA_MAX_ENTRIES   200             // in one frame

// A node of a binary tree that sorts by layer, then by depth. Invented names.
typedef struct _sAlphaEntry {
    struct _sAlphaEntry *after;             // drawn after this one: lower layers, nearer
    struct _sAlphaEntry *before;            // drawn before this one: higher layers, farther
    int         unk8;
    f32         depth;
    u32         layer;
    u32         flags;                      // of the model when it was added
    sShape     *shape;                      // either this
    sSkin      *skin;                       // or this
    sMat33      rot;                        // the next two are only for shapes
    sVec3       pos;
    const u32  *colors;
    const sVec3Quad *positions;             // only for skins
} sAlphaEntry;

// Invented name
typedef struct {
    sAlphaEntry *entries;
    sAlphaEntry *root;
    u32          numEntries;
    u32          layer;                     // of the next entries
} sAlphaList;

// alpha.c
void Alpha_Init(void);
void Alpha_BeginFrame(void);
void Rdr_AlphaTerm(void);
void Alpha_SetLayer(u32 layer);
void Alpha_AddShape(sShape *shape, const sMat33 *rot, const sVec3 *pos, const u32 *colors, f32 depth);
void Alpha_AddSkin(sSkin *skin, const u32 *colors, const sVec3Quad *positions, f32 depth);
void Alpha_Draw(void);

#endif
