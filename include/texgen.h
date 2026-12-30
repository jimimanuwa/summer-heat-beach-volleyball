// texgen.h -- texture coordinates made out of positions or normals, for a second pass over a model

#ifndef TEXGEN_H
#define TEXGEN_H

#include "common.h"
#include "mat.h"
#include "skel.h"
#include "vec.h"

// sTexGen.flags
#define TEXGEN_STATE        0x007           // index in gRdrTexGenBpt
#define TEXGEN_SOURCE       0xf00           // what the coordinates are made of
#define TEXGEN_NORMALS      0x100
#define TEXGEN_POSITIONS    0x200
#define TEXGEN_TEX_COORDS   0x400           // the coordinates that the model has already

// What sTexGen.flags can be, all together. Invented names.
#define TEXGEN_CAMERA_MAP   0x100           // a sphere map that turns with the camera
#define TEXGEN_LIGHT_MAP    0x108           // the same, with the light
#define TEXGEN_HIGHLIGHT    0x109           // the same, with the middle between the light and the camera
#define TEXGEN_PARALLAX     0x401           // moves with the direction to the model
#define TEXGEN_SCROLL       0x407           // moves with time
#define TEXGEN_SCREEN       0x1206          // what is on the screen behind the model

// Invented name
typedef struct {
    sVec4       *texCoords;                 // of this frame; NULL if there are none
    const void  *source;
    u32          flags;
    u32          first;                     // in source
    u32          count;
    f32          period;                    // of TEXGEN_SCROLL, in seconds
} sTexGen;

#define TEXGEN_SCREENS      6
#define SCREEN_QUARTER      3               // the one of them with a quarter of the width and of the height
#define TEXGEN_WAVES        32

// Invented name. The screens are the images that can be a texture: the one being drawn, smaller copies...
typedef struct {
    sMat44 aTexGenMat[8];                   // (prototype name)
    u32   numTexCoords;                     // used in the buffer of this frame
    sVec4 *texCoords[2];                    // the buffers, for each of the two frames
    int   screen;                           // the one in use
    sVec2 centers[TEXGEN_SCREENS];          // of the screens, in texture coordinates
    u32   scrnFBP[TEXGEN_SCREENS];          // (prototype name)
    u32   scrnPSM[TEXGEN_SCREENS];          // (prototype name)
    u32   widths[TEXGEN_SCREENS];
    u32   heights[TEXGEN_SCREENS];
    f32   waves[TEXGEN_WAVES];              // from -1 to 1
    u16   periods[TEXGEN_WAVES];            // of the waves, in milliseconds
} sTexGens;

// What Dma_AddGsState() takes for a part with a sTexGen, by TEXGEN_STATE (prototype names)
extern u32 gRdrOnePassTexGenBpt[];          // if the part has no other texture. -1: the default of the model
extern u32 gRdrTexGenBpt[];                 // for the second pass, over the texture of the part

// Invented names. They make the coordinates of a model, or of one with bones; `first` is set for the first of
// those that have the same pose.
void TexGen_Make(sTexGen *texGen, const sMat33 *rot, const sVec3 *pos);
void TexGen_MakeSkinned(sTexGen *texGen, const sSkelPose *pose, const sSkel *skel, int first);

// Assembly: they run VU0 over `num` quadwords, in blocks. The first three have one matrix, in vf25 to vf28.
void Rdr_TexGenST(void *vertices, int num);
void func_001B3230(void *vertices, int num);
void Rdr_TexGenSTQ(void *vertices, int num);
void Rdr_TexGenSkinST(void *vertices, int num);
void func_001B35F0(void *vertices, int num);
void Rdr_TexGenSkinSTQ(void *vertices, int num);

#endif
