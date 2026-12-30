// vu.h -- what the renderer unpacks for its microprograms, and the calls that start them

#ifndef VU_H
#define VU_H

#include "common.h"
#include "mat.h"
#include "sdk/libgifpk.h"

// The GS wants a depth of 28 bits, and the microprograms a fixed point one.
#define DEPTH_MAX           268435456.0f
#define DEPTH_SCALE         (DEPTH_MAX / 100.0f)

// sVUConst, as the code of Rdr_VUShapeProg uses it. It adds the middle of the GS space to x and y; the next
// two are pixels from that middle, on the four sides
#define VU_SCREEN_CENTER    2048.0f
#define VU_SCREEN_LIMIT     2046.0f         // each vertex is tested against it
#define VU_CLIP_EDGE        2000.0f         // where a triangle is cut
#define VU_CLIP_NEAR        0.01f           // where it is cut in front, by its depth

// Where the data goes in VU1 memory, in quadwords
#define VU_ADDR_CONST       0
#define VU_ADDR_OBJECT      80

// Colors are four bytes, so the numbers of them are rounded up to whole quadwords
#define ALIGN_COLORS(n)     (((n) + 3) & 0xfffffffc)

// The names of the microcodes below are of the prototype.

// The microcode that draws models. The strips go to three buffers in turns: MODEL_BASE is the first quadword
// of the first one, and MODEL_OFFSET goes from each to the next
extern const u8 Rdr_VUShapeProg[];

// The microcode that moves the vertices of shadows, for VU0
extern const u8 Rdr_VU0MpgDSV[];

// The microcode that makes texture coordinates and lights models, for VU0
extern const u8 Rdr_VU0Mpg[];

// The microcode that lights models with bones, for VU0. The one above lights those without
extern const u8 Rdr_VU0MpgSkinLight[];

// The microcode that moves the vertices of skins, for VU0
extern const u8 Rdr_VU0MpgSkin[];

// The microcode that turns billboards to the camera, for VU0
extern const u8 Rdr_VU0MpgBillboard[];

#define MODEL_BASE          86
#define MODEL_OFFSET        312

// sVUGifTag
#define GIF_EOP             0x8000          // in nloop: the last tag of the packet
#define GIF_NREG(n)         ((n) << 28)     // in format: registers for each vertex
#define GIF_ST_RGBAQ_XYZ2   0x512           // in regs: which ones

#define VU_VERTEX_ALPHA     127             // of sVUConst.triangles; the microprograms write over it

// Invented name: a GIF tag without bit fields
typedef struct {
    u16 nloop;                              // vertices
    u16 unk2;
    u32 format;
    u64 regs;
} sVUGifTag;

// Invented name: what the GIF tag says that each vertex is
typedef struct {
    f32 st[4];
    int rgba[4];
    int xyz[4];
} sVUVertex;

// Invented name
typedef struct {
    sVUGifTag tag;
    sVUVertex vertices[4];
} sVUTriangle;

// Name from the allocation tag. Read by all the microprograms; members are invented.
typedef struct {
    sVUTriangle triangles[2];
    u8          clipWork[0x340];            // for the cuts: two polygons of up to seven vertices, a triangle,
                                            // and a quadword of registers
    sVec4       swScissor;                  // (prototype name)
    sVec4       screenVec;                  // VU_SCREEN_CENTER, and in w VU_SCREEN_LIMIT (prototype name)
} sVUConst;

// Name from the allocation tag, for cloths and shapes; members are invented.
typedef struct {
    sVec3  eye;                             // the camera in the space of the model
    f32    unkC;
    f32    scaleX;
    f32    scaleY;
    f32    scaleZ;
    f32    unk1C;
    sMat44 transform;                       // from the space of the model to that of the GS
} sVUPL;

// Name from the allocation tag, for shadows and skins; members are invented.
typedef struct {
    sVec3 eye;                              // the camera in the space of the model
    f32   unkC;
    f32   scaleX;
    f32   scaleY;
    f32   scaleZ;
    f32   unk1C;
    union {
        sMat44 transform;                   // takes the depth from z to w, and puts 1 in z: the vertices are
                                            // in the space of the GS already
        struct {
            int frontColor[4];              // of the volumes of shadows
            int backColor[4];
        };
    };
} sVUSK;

// The labels of the microprograms are addresses in the memory of VU1, in bytes
#define VU1_PROGRAM(label)  ((u32)(label) / sizeof(u64))

// Where the microprograms of Rdr_VUShapeProg that draw strips start: vushape.dsm says what each one is for. A
// `Cont` is for more strips of the same model: the constants are in the registers already. (prototype names)
extern const u64 Rdr_ShapeEntry1[];
extern const u64 Rdr_ShapeEntry1Cont[];
extern const u64 Rdr_ShapeEntry2[];
extern const u64 Rdr_ShapeEntry2Cont[];
extern const u64 Rdr_ShapeEntry3[];
extern const u64 Rdr_ShapeEntry3Cont[];
extern const u64 Rdr_ShapeNBFEntry1[];
extern const u64 Rdr_ShapeNBFEntry1Cont[];
extern const u64 Rdr_ShapeNBFEntry2[];
extern const u64 Rdr_ShapeNBFEntry2Cont[];
extern const u64 Rdr_ShapeNBFEntry3[];
extern const u64 Rdr_ShapeNBFEntry3Cont[];
extern const u64 Rdr_SkinEntry1[];
extern const u64 Rdr_SkinEntry1Cont[];
extern const u64 Rdr_SkinEntry2[];
extern const u64 Rdr_SkinEntry2Cont[];
extern const u64 Rdr_SkinEntry3[];
extern const u64 Rdr_SkinEntry3Cont[];
extern const u64 Rdr_SkinNBFEntry1[];
extern const u64 Rdr_SkinNBFEntry1Cont[];
extern const u64 Rdr_SkinNBFEntry2[];
extern const u64 Rdr_SkinNBFEntry2Cont[];
extern const u64 Rdr_SkinNBFEntry3[];
extern const u64 Rdr_SkinNBFEntry3Cont[];
extern const u64 Rdr_ShadowEntry1[];
extern const u64 Rdr_ShadowEntry1Cont[];
extern const u64 Rdr_ShadowEntry2[];
extern const u64 Rdr_ShadowEntry2Cont[];
extern const u64 Rdr_ShadowEntry3[];
extern const u64 Rdr_ShadowEntry3Cont[];
extern const u64 Rdr_Shape9CEntry1[];
extern const u64 Rdr_Shape9CEntry2[];
extern const u64 Rdr_Shape9CEntry3[];
extern const u64 Rdr_Skin9CEntry1[];
extern const u64 Rdr_Skin9CEntry2[];
extern const u64 Rdr_Skin9CEntry3[];

// Functions that draw strips of vertices
typedef void fnDrawStrips(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                          const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                          u32 again);

fnDrawStrips Rdr_UnpkShape9C;
fnDrawStrips Rdr_UnpkShapeNBF;
fnDrawStrips Rdr_UnpkShapeNBF_UVs;          // again, with other texture coordinates
fnDrawStrips Rdr_UnpkShape_UVs;
fnDrawStrips Rdr_UnpkShape;
fnDrawStrips Rdr_UnpkSkin9C;
fnDrawStrips Rdr_UnpkSkinNBF;
fnDrawStrips Rdr_UnpkSkin;
fnDrawStrips Rdr_UnpkSkinNBF_UVs;
fnDrawStrips Rdr_UnpkSkin_UVs;
fnDrawStrips Rdr_UnpkShadow;

#endif
