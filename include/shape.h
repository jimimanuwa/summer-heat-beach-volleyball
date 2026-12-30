// shape.h -- models: shapes (".shp") and skins (".skn")

#ifndef SHAPE_H
#define SHAPE_H

#include "common.h"
#include "mat.h"
#include "rdrmem.h"
#include "skel.h"
#include "texgen.h"
#include "texture.h"
#include "vec.h"
#include "vu.h"

// sShape.flags and sSkin.flags. No function sets _LIT, _DEFERRED, _HIGHLIGHT or _SCREEN: they are for the
// files (invented names)
#define SHAPE_FLAG_READY    0x001           // the offsets are pointers now
#define SHAPE_FLAG_LIT      0x002
#define SHAPE_FLAG_DEFERRED 0x004           // it is drawn after the shadows
#define SHAPE_FLAG_CROSSING 0x008           // these two are CULL_CROSSING and CULL_INSIDE, from when it was
#define SHAPE_FLAG_INSIDE   0x010           // last drawn. Nothing reads the second
#define SHAPE_FLAG_HIGHLIGHT 0x100          // the lights make a highlight on it
#define SHAPE_FLAG_SCREEN   0x200           // as _DEFERRED, and its texture is what is on the screen
#define SHAPE_FLAG_KEPT_COLORS 0x800        // it was lit in turns: its colors were kept. Nothing reads it
#define SHAPE_FLAG_EVEN     0x1000          // lit in even frames, if the models light in turns
#define SHAPE_FLAG_ODD      0x2000

// What is drawn with the same texture. Invented name.
typedef struct {
    u16      textureIndex;
    u16      texGenTextureIndex;
    u16      numStrips;
    u16      numVertices;
    u16      firstStrip;
    u16      firstVertex;
    u16      firstColor;
    u16      unkE;                          // in sShape.pADC
    u16      gsState;                       // for Dma_AddGsState
    u16      unk12;
    u16      firstTexCoord;                 // in texGen->texCoords
    u16      unk16;
    sTexGen *texGen;
} sShapePart;

// A .shp file, or a model built in memory. Invented name.
typedef struct {
    u32           flags;
    u32           base;                     // that the offsets of the file count from
    u32           numStrips;
    u32           numVertices;
    u32           numTriangles;
    u32           numNormals;
    u32           numNormals1;              // of each kind: see Rdr_Light
    u32           numNormals2;
    u32           numColors;                // rounded up for each part: see ALIGN_COLORS
    u32           numADC;                   // (prototype name)
    sVec3         center;
    f32           radius;
    sVec3         boxMin;                   // two corners of a box that holds it
    sVec3         boxMax;
    int         (*strips)[4];
    sVec4        *texCoords;                // z and w: x and y of the normal of the triangle that begins with
                                            // the vertex
    sVec3Quad    *positions;                // w: the z of that normal
    sVec3Quad    *normals;
    u32          *colors;
    u8           *pADC;                     // (prototype name)
    u32           numParts;
    // The parts are in four groups, drawn in this order; the last waits for Alpha_Draw(). Each group starts
    // in the state on its line, and a part with a state of its own changes it
    u32           numParts1;                // GS_STATE_OPAQUE
    u32           numParts2;                // GS_STATE_ADD
    u32           numParts3;                // GS_STATE_BLEND
    u32           numParts4;                // GS_STATE_BLEND
    sShapePart   *parts;
    sVec4        *pGifTag;                  // one for each part (prototype name)
    u32           numTexGens;
    sTexGen      *texGens;
    u32           numTextures;
    sTextureNames *textureNames;
    sRdrTexture **textures;
    u32           textureSize;
} sShape;

// The shapes of the two frames. Invented name.
typedef struct {
    sVUConst *consts[2];
    u32       numObjects[2];
    sVUPL    *objects[2];
} sShapeSystem;

// A .skn file: a model whose vertices follow the bones of a skeleton. The flags are those of sShape.
// Invented name.
typedef struct {
    u32            flags;
    u32            base;                    // that the offsets of the file count from
    u32            numStrips;
    u32            numVertices;
    u32            numRigidVertices;        // these two: that follow one bone, or several
    u32            numBlendedVertices;
    u32            unk18;
    u32            numNormals;
    u32            unk20[2];                // numbers of normals: see Rdr_LightSkin
    u32            unk28[2];
    u32            unk30[2];
    sVec3          center;
    f32            radius;
    int          (*strips)[4];
    sVec4         *texCoords;
    sVec3Quad     *positions;
    sVec3Quad     *normals;
    u32           *colors;
    u8            *pADC;                    // (prototype name)
    sVec4         *pGifTag;                 // one for each part (prototype name)
    u32            numParts;
    u32            numParts1;               // as in sShape, but the last starts in GS_STATE_BLEND_NO_DEPTH
    u32            numParts2;
    u32            numParts3;
    u32            numParts4;
    sShapePart    *parts;
    u32            numTexGens;
    sTexGen       *texGens;
    u32            numTextures;
    sTextureNames *textureNames;
    sRdrTexture  **textures;
    u32            textureSize;
} sSkin;

// The skins of the two frames. Invented name.
typedef struct {
    sVUConst  *consts[2];
    u32        numObjects[2];
    sVUSK     *objects[2];
    u32        numPositions[2];
    sVec3Quad *positions[2];                // see Rdr_MemReInit
} sSkinSystem;

// shape.c: invented names
void Shape_Init(void);
void Shape_BeginFrame(void);
void Rdr_ShapeConstruct(sShape *shape, void *pVB);      // sets a shape up after loading
void Shape_AddSize(const sShape *shape, sRdrMemSizes *sizes);
void Shape_DrawToTexture(sShape *shape, const sMat33 *rot, const sVec3 *pos);
void Shape_Light(sShape *shape, const sMat33 *rot, const sVec3 *pos);

void Rdr_ShapeRender(sShape *shape, const sMat33 *rot, const sVec3 *pos);               // draws a shape
void Rdr_ShapeRenderDefAlpha(sShape *shape, const sMat33 *rot, const sVec3 *pos,
                             const u32 *colors);  // in Alpha_Draw
void Rdr_ShapeRenderDef(sShape *shape, const sMat33 *rot, const sVec3 *pos,
                        const u32 *pRGB);      // after the shadows

// skin.c: invented names
void Skin_Init(void);
void Skin_BeginFrame(void);
void Skin_Setup(sSkin *skin, void *pVB);
void Skin_AddSize(const sSkin *skin, sRdrMemSizes *sizes);
void Skin_AddLargestSize(const sSkin *skin1, const sSkin *skin2, sRdrMemSizes *sizes);
void Rdr_SkinCreateMtxPalette(u8 *pMtxPalette, sSkelPose *pose, sSkel *skel);
void Rdr_Skin1BoneProc(void *vertices, int num);
void Rdr_Skin2BoneProc(void *vertices, int num);
void Skin_Draw(sSkin *skin, const sSkelPose *pose, const sSkel *skel);
// called by Dsv_DrawDeferred and Alpha_Draw
void Skin_DrawDeferred(sSkin *skin, const sVec3Quad *positions, const u32 *colors, const sVec3 *pos);
void Skin_DrawTransparent(sSkin *skin, const sVec3Quad *positions, const u32 *colors);
void Skin_DrawToTexture(sSkin *skin, const sSkelPose *pose, const sSkel *skel);
void Skin_Light(sSkin *skin, const sSkelPose *pose, const sSkel *skel);

#endif
