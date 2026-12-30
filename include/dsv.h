// dsv.h -- dynamic shadow volumes (".dsv" files), and the models that are drawn after them

#ifndef DSV_H
#define DSV_H

#include "common.h"
#include "mat.h"
#include "rdrmem.h"
#include "shape.h"
#include "skel.h"
#include "vec.h"
#include "vu.h"

#define DSV_MAX_OBJECTS     14              // in one frame
#define DSV_MAX_DEFERRED    4               // models of each kind, in one frame

#define DSV_FLAG_READY      0x1             // the offsets are pointers now

// Invented name
typedef struct {
    sVec3Quad pos;                          // w is 0x80 or 0, an integer: which sign means that the triangle
                                            // is seen from behind (Shadow_DrawTri of vushape.dsm)
    sVec3     normal;                       // facing the light, the vertex stops 0.54 above y = 0, and else
                                            // 0.54 below (vudsv.vsm)
    u8        bone;                         // times 4: where its matrix is in VU0, in quadwords
    u8        unk1D[3];
} sDsvVertex;

// Invented name
typedef struct {
    u32 unk0;
    u16 numStrips;
    u16 numVertices;
    u16 firstStrip;
    u16 firstVertex;
    u32 unkC[4];
} sDsvPart;

// A .dsv file: this and what it points to. The pointers are offsets until Dsv_Setup. Invented name.
typedef struct {
    u32         flags;
    u32         unk4;
    u32         base;                       // that the offsets count from
    u32         unkC;
    u32         numVertices;
    u32         unk14;
    sVec4      *strips;
    sDsvVertex *vertices;
    u32         numParts;
    sDsvPart   *parts;
} sDsv;

// A shape that is drawn after the shadows. Invented name.
typedef struct {
    sShape *shape;
    sMat33  rot;
    sVec3   pos;
    const u32 *colors;
} sDsvShape;

// A skin that is drawn after the shadows. Invented name.
typedef struct {
    sSkin *skin;
    const sVec3     *pos;
    const sVec3Quad *positions;
    const u32       *colors;
} sDsvSkin;

// The shadows of the two frames. Invented name.
typedef struct {
    sVUConst  *consts[2];                   // of two colors, which the microprograms write over; only the
                                            // first is used
    u32        numObjects[2];
    sVUSK     *objects[2];
    u32        numPositions[2];
    sVec3Quad *positions[2];                // see Rdr_MemReInit
    u32        numShapes;
    u32        numSkins;
    sDsvShape *shapes;                      // "DSV Def shapes"
    sDsvSkin  *skins;                       // "DSV Def skins"
} sDsvSystem;

// dsv.c: invented names
//
// Rdr_DSVShapeProc (one bone) and Rdr_DSVSkinProc (the bone of each vertex) are assembly: they run VU0 over
// blocks of 16.
void Dsv_Init(void);
void Dsv_BeginFrame(void);
void Dsv_Setup(sDsv *dsv);
void Dsv_AddSize(const sDsv *dsv, sRdrMemSizes *sizes);
void Rdr_DSVShapeProc(void *vertices, int num);
void Rdr_DSVSkinProc(void *vertices, int num);
sVec3Quad *Dsv_Transform(const sDsvVertex *vertices, u32 num, const sMat33 *rot, const sVec3 *pos,
                         const sVec3 *light);
sVec3Quad *Dsv_TransformSkinned(const sDsvVertex *vertices, u32 num, const sSkelPose *pose,
                                const sSkel *skel);
void Dsv_Draw(const sDsv *dsv, const sMat33 *rot, const sVec3 *pos, const sVec3 *light);
void Dsv_DrawSkinned(const sDsv *dsv, const sSkelPose *pose, const sSkel *skel, const sVec3 *light);
void Dsv_Begin(void);
void Dsv_End(void);
void Dsv_DrawDeferred(void);
void Dsv_DeferShape(sShape *shape, const sMat33 *rot, const sVec3 *pos, const u32 *colors);
void Dsv_DeferSkin(sSkin *skin, const sVec3Quad *positions, const u32 *colors, const sVec3 *pos);

#endif
