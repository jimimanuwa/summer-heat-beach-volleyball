// prim.h -- single quads, triangles, lines and points

#ifndef PRIM_H
#define PRIM_H

#include "common.h"
#include "dma.h"
#include "dsv.h"
#include "shape.h"
#include "skel.h"
#include "texture.h"
#include "vec.h"

// The screen, in the units of what Prim_AddSprite() gets: sRdr.drawWd and drawHt
#define PRIM_SCREEN_WIDTH   640.0f
#define PRIM_SCREEN_HEIGHT  448.0f

#define PRIM_MAX_SPRITES    1360            // in one frame
#define PRIM_STATE_TRANSPARENT  GS_STATE_BLEND      // of triangles: they are in a model of their own

typedef struct {
    sVec3 pos;
    u32   color;
    f32   u;
    f32   v;
} sPrimVertex;                              // invented name

typedef struct {
    sPrimVertex  vertices[3];
    sRdrTexture *texture;
    u32          gsState;                   // see PRIM_STATE_TRANSPARENT
} sPrimTriangle;                            // invented name

typedef struct {
    sPrimVertex  vertices[4];               // around it, not in a strip
    sRdrTexture *texture;
    u32          gsState;
} sPrimQuad;                                // invented name

typedef struct {
    sPrimVertex vertices[2];
    u32         gsState;
} sPrimLine;                                // invented name

typedef struct {
    sVec3 pos;
    u32   color;
    f32   u;
    f32   v;
    sRdrTexture *pTex;                      // (prototype name)
    u32   gsState;
    f32   size;                             // (prototype name)
} sPrimPoint;                               // invented name

// The primitives of the two frames. Invented name.
typedef struct {
    sRdrTexture *spriteTexture;             // of the last sprite, as the next one
    u32          spriteGsState;
    u32          numSpriteQwords[2];
    sDmaTag     *spritePackets[2];
    u32          numSprites;
    sPrimQuad    sprites[PRIM_MAX_SPRITES]; // in the space of the screen
    int          immediate;                 // between Prim_BeginImmediate and Prim_EndImmediate. Nothing
                                            // reads it, nor the next one
    u32          immediateGsQwords;         // where the GS packets were after the last quad
    u32          immediateGsState;
    sRdrTexture *immediateTexture;
    u32          lineGsState;
    u32          numLineQwords[2];
    sDmaTag     *linePackets[2];
    u32          pointGsState;
    u32          numPointQwords[2];
    sDmaTag     *pointPackets[2];
    sShape       opaque[2];                 // triangles in the world, as a model for each frame
    sShape       transparent[2];
    u32          opaqueSize[2];             // of their last parts, in quadwords of VU1 memory
    u32          transparentSize[2];
    sRdrTexture *triangleTexture;
} sPrims;

extern sPrimTriangle gPrimBufTriIdentity;   // what the fields that are not set should be
extern sPrimQuad     gPrimBufQuadIdentity;
extern sPrimLine     gPrimBufLineIdentity;
extern sPrimPoint    gPrimBufPointIdentity;
extern sPrimQuad     gPrimBufSpriteIdentity;

extern sPrims        gRdrPrimBufMgr;

/* The next four are in rdr_primbuffer.h in the prototype. This one takes an alpha and colors from 0 to 255,
   and halves them all: the GS takes 128 for 1, in an alpha and in a color over a texture. (invented name) */
static inline u32 Color_FromBytes(u8 alpha, u8 red, u8 green, u8 blue) {
    return (alpha >> 1) << 24 | (blue >> 1) << 16 | (green >> 1) << 8 | red >> 1;
}

/* A color from its components, as they are. (invented name) */
static inline u32 Color_Pack(u8 alpha, u8 red, u8 green, u8 blue) {
    return (alpha << 24) | (blue << 16) | (green << 8) | red;
}

/* A color with every component multiplied. (invented name) */
static inline u32 Color_Scale(u32 color, f32 scale) {
    u32 scaled;
    const u8 *in = (const u8 *)&color;
    u8 *out = (u8 *)&scaled;

    out[0] = in[0] * scale;
    out[1] = in[1] * scale;
    out[2] = in[2] * scale;
    out[3] = in[3] * scale;
    return scaled;
}

/* A color with only its alpha multiplied. (invented name) */
static inline u32 Color_ScaleAlpha(u32 color, f32 scale) {
    u32 scaled;
    const u8 *in = (const u8 *)&color;
    u8 *out = (u8 *)&scaled;

    out[3] = in[3] * scale;
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2];
    return scaled;
}

// prim.c: invented names
void Prim_Init(void);
void Prim_ResetShape(sShape *shape);
void Prim_BeginFrame(void);
void Prim_DrawSprites(void);
void Prim_DrawLines(void);
void Prim_DrawPoints(void);
void Prim_DrawTriangles(void);
void Prim_AddSprite(const sPrimQuad *quad);
void Prim_BeginImmediate(void);
void Prim_EndImmediate(void);
void Prim_DrawSpriteNow(sPrimQuad *quad);
void Prim_AddTriangle(const sPrimTriangle *triangle);
void Prim_AddQuad(const sPrimQuad *quad);
void Prim_AddLine(const sPrimLine *line);
void Prim_AddPoint(const sPrimPoint *point);
void Prim_AddLineBetween(const sVec3 *start, const sVec3 *end, u32 color);
void Prim_AddRingTowards(const sVec3 *center, const sVec3 *offset, u16 angle, f32 radius2, u32 color1,
                         u32 color2, u8 flags);
void Prim_AddTrapezoid(const sVec3 *center, const sVec3 *vector, f32 distance, f32 width1, f32 width2,
                       const sVec2 *target, u32 color1, u32 color2, u8 flags);
void Prim_AddSector(const sVec3 *center, const sVec3 *normal, u16 angle, u16 start, f32 radius, f32 height,
                    u32 color1, u32 color2, u8 flags);
void Prim_AddSphere(const sVec3 *center, f32 radius, u32 color);
void Prim_AddBox(const sVec3 *corner, const sVec3 *size, u32 color);
void Prim_AddCylinder(const sVec3 *center, const sVec3 *direction, f32 length, f32 radius, u32 color);
void Rdr_ShowDSV(sDsv *dsv, sMat33 *rot, sVec3 *pos, u8 *pMtxPalette);
void Rdr_ShowShapeNormals(sShape *shape, sMat33 *rot, sVec3 *pos);
void Prim_AddVector(const sVec3 *start, const sVec3 *vector, u32 color);
void Prim_AddSkeleton(const sSkel *skel, const sSkelPose *pose, u32 color);
void Prim_AddArrow(const sVec3 *start, const sVec3 *end, f32 height, f32 width, f32 headWidth, f32 headLength,
                   u32 color1, u32 color2, int transparent);
void Prim_AddBone(const sVec3 *start, const sVec3 *end, u32 color);

#endif
