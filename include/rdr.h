// rdr.h -- renderer

#ifndef RDR_H
#define RDR_H

#include "alpha.h"
#include "bb.h"
#include "camera.h"
#include "texgen.h"
#include "cloth.h"
#include "common.h"
#include "dma.h"
#include "dsv.h"
#include "rdrfx.h"
#include "light.h"
#include "prim.h"
#include "rdrmem.h"
#include "sdk/libgraph.h"

// How the image of the frame is drawn over it again: screen.c
typedef struct {
    int isOff;                              // not done at all
    int isCoarse;                           // sic: in half of the strips, which are as wide: only the left
                                            // half of the screen is covered. Nothing sets it
    f32 strength;                           // from 0 to 1: scales the colors
    int isFromDisplay;                      // from the image that is shown; if not, the one that is drawn
    int isBlurred;                          // also from images 1/2, 1/4 and 1/8 of the size
    int isAdded;                            // adds the colors; if not, mixes them by their alpha
    u32 margin;                             // how many pixels larger it is on every side
    int moveG2A;                            // (prototype name)
    int mipsUseFBA;                         // (prototype name)
    u32 fillColor;                          // over the frame, before the image
    u32 smallColors[4];                     // [0] fills the first smaller image; the others go over it
    u32 imageColor;                         // of the image
    u32 blurColor;                          // of the first smaller image over the frame
    u32 subtractColors[4];                  // taken from each smaller image when it is made
} sRdrFSEffect;                             // prototype name

#define NUM_FLARE_TEXTURES  10

// The packet that starts drawing to a texture
typedef struct {
    sceGifTag     tag;
    u64           fba;
    u64           fbaAddr;
    sceGsDrawEnv1 drawEnv;
    sceGsClear    clear;                    // left out if the texture is not cleared
} sDrawTexPacket;

// Textures that models are drawn to, and those of the lens flare
typedef struct {
    u32          numDrawn;                  // in this frame
    sDrawTexPacket *packet;                 // the next one, in `packets`
    sDrawTexPacket  packets[2][64] __attribute__((aligned(64)));    // for each of the two frames
    sRdrTexture  texture;                   // the last one that was drawn to
    u32          format;                    // of it
    u32          width;
    u32          height;
    u32          depthAddress;              // sRdr_FsAA.zFBP of the screen, while this has its own
    u32          drawing;                   // to a texture. Also for SCE_GS_FBA_1
    sRdrTexture *flareTextures[NUM_FLARE_TEXTURES];
} sRdrRenTexMgr;                            // prototype name

typedef struct {
    u32 x;                                  // (prototype name)
    u32 y;                                  // (prototype name)
    u32 width;                              // of the screen
    u32 height;
    f32 minZ;                               // (prototype name)
    f32 maxZ;                               // (prototype name)
} sRdrViewportMgr;                          // prototype name

#define RDR_BUFFERS         3

// Where the microprograms that draw strips start, in VU1 instructions, for each of the RDR_BUFFERS
typedef struct {
    u32 strips[2][2][RDR_BUFFERS];          // [1]: the constants are in the registers already, from the
                                            // strips before. The second index: 0 leaves out the faces that
                                            // the camera sees from behind, 1 draws both sides. For skins
                                            // both do the same
    u32 single[RDR_BUFFERS];                // only one strip: see Rdr_UnpkShape9C
} sRdrPrograms;

// The state of the renderer. The prefix is from the allocation tag "sRdrTexture"; member names are invented.
typedef struct {
    u8          clearRed;
    u8          clearGreen;
    u8          clearBlue;
    u8          clearAlpha;                 // Rdr_SetClearColor() does not set it
    int         videoMode;                  // SCE_GS_NTSC
    u32         width;
    u32         height;
    u32         drawWd;                     // = width (prototype name)
    u32         drawHt;                     // = height, doubled if bit 0 of fsAA is set (prototype name)
    f32         sX;                         // = drawWd (prototype name)
    f32         sY;                         // = drawHt (prototype name)
    int         bpp;                        // (prototype name)
    f32         sprOffX;                    // GS coordinates of the top left corner of drawWd by drawHt
                                            // pixels (prototype name)
    f32         sprOffY;                    // (prototype name)
    u32         fsAA;                       // (prototype name)
    int         shadowsOn;                  // (prototype name)
    int         showImpostors;              // (prototype name)
    u32         zFBP;                       // width * height * 2 in units of 2 KB (prototype name)
    int         no9CShp;                    // (prototype name)
    int         no9CSkn;                    // (prototype name)
    int         lightInTurns;               // models light in even or in odd frames and keep the colors
    int         clothTexGenOn;              // cloths have second passes: see texgen.h
    int         parallaxOn;                 // TexGen_Make() works out those of TEXGEN_PARALLAX
    int         shapeTexGenOn;              // the same for shapes
    u8          alphaRef;                   // (prototype name)
    int         fogOn;                      // (prototype name)
    f32         fogStart;                   // (prototype name)
    f32         fogEnd;                     // (prototype name)
    u8          fogR;                       // (prototype name)
    u8          fogG;                       // (prototype name)
    u8          fogB;                       // (prototype name)
    u8          fogA;                       // (prototype name)
    u8          unk68[8];
    sceGsDBuff  buffers;
    sCamera    *camera;                     // = g_camera
    u32         frame;                      // frames since the start
    int         textureTime;                // what Rdr_EndFrame() got last, in milliseconds: of the
                                            // animated textures, of texgen.h and of rdrfx.h
    sRdrFSEffect fsEffect;                  // (prototype name)
    sRdrMemSizes *memSizes;                 // see Rdr_MemInit
    sLights      *lights;
    sShapeSystem *shapes;
    sSkinSystem  *skins;
    sDsvSystem   *dsvs;
    sRdrViewportMgr *pViewportMgr;          // (prototype name)
    sAlphaList   *alphaList;
    sClothSystem *cloths;
    sRdrRenTexMgr   *pRenTexMgr;            // (prototype name)
    sTexGens     *texGens;
    sPrims       *pPrimBufMgr;              // (prototype name, by its place among the others)
    sBb          *bb;
    sRdrFxSystem    *fx;
    sDmaList    dmaList;                    // everything the frame draws
    sQword     *pDefRenderState;            // packet that opens the frame (prototype name)
    u32         numGsQwords[2];             // used in gsPackets, for each of the two frames
    sQword     *gsPackets[2];
    const void *vu0Microcode;               // what is in VU0
    const void *microcode;                  // that the list loaded last
    int         inFrame;                    // between Rdr_BeginFrame and Rdr_EndFrame
    u32         sendTime;                   // when the list was sent, in horizontal blanks
    u32         drawTime;                   // from there to the end of the list
    u32         buffer;                     // the next one in the memory of VU1
    u32         bufferAddresses[RDR_BUFFERS];
    sRdrPrograms programs;
    sRdrPrograms skinPrograms;
    u32         shadowPrograms[2][2][RDR_BUFFERS];  // of Rdr_UnpkShadow
} sRdr;

#define SCREEN_STRIP_WIDTH  32              // the screen is cleared and copied in strips

// The packet that makes the GS draw to an image
typedef struct {
    sceGifTag     tag;
    sceGsDrawEnv1 drawEnv;
    sceGsClear    clears[32];               // one for each strip; left out if the image is not cleared
} sScreenPacket __attribute__((aligned(16)));

// Quadwords of a sScreenPacket: of the tag and `drawEnv`, and of each of `clears`
#define SCREEN_ENV_QWC      9
#define SCREEN_CLEAR_QWC    6

// Images in the memory of the GS and the packets that go with them. The names are the prototype's, but for
// the last two.
typedef struct {
    sceGsDispEnv  disp;
    sScreenPacket frontEnv;                 // dispWd
    sScreenPacket backClrEnv;               // drawWd, which is cleared
    sScreenPacket backEnv;                  // drawWd
    sScreenPacket shadClrEnv;               // shadWd, which is cleared
    sScreenPacket shadEnv;                  // shadWd
    sScreenPacket mipEnv[4];                // mipWd
    sScreenPacket mipClrEnv[4];             // mipWd, which are cleared
    u32         mipWd[4];                   // widths, heights, format and addresses of smaller copies
    u32         mipHt[4];
    u32         mipPSM;
    u32         mipFBP[4];
    u32         dispWd;                     // width and height of the image that is shown
    u32         dispHt;
    u32         dispPSM;                    // format, SCE_GS_PSMCT32 or such
    u32         dispFBP;                    // address, in pages of 8 KB
    u32         drawWd;                     // width and height of the screen
    u32         drawHt;
    u32         drawPSM;                    // format and address
    u32         drawFBP;
    u32         shadWd;                     // the same of the image that the shadows are drawn in
    u32         shadHt;
    u32         shadPSM;
    u32         shadFBP;
    u32         zPSM;                       // format of the depth buffer
    u32         zFBP;                       // address of the depth buffer, in pages
    int         zTest;                      // depth test
    u32         zread_x;                    // where the lens flare is on the screen
    u32         zread_y;
    u32         zread_z;                    // the depth of the last frame there
    s16         dispX;                      // these two: where the picture is on the television. Nothing
    s16         dispY;                      // reads them (invented names)
} sRdr_FsAA;

extern sRdr         g_rdr;
extern sRdr_FsAA   gRdr_FsAA;
extern sRdrRenTexMgr   gRdrRenTexMgr;
extern const u8     Rdr_VUStartFrameProg[]; // microcode for VU1, at the start of a frame (prototype name)
extern int          gRdr_FsNoClear;         // set while a load keeps the screen alive

// rdr.c
void Rdr_ResetGraph(u32 width, u32 height, int videoMode, int bpp);
void Rdr_Init(u32 width, u32 height, int videoMode, u32 fsAA, int bpp);
void Rdr_Term(void);
int  Tex_GetLog2(int size);                         // gspacket.c: the power of two for the size of a texture
void Rdr_GifClearVram(void);                        // gspacket.c: sends registers to the GS
void Rdr_ChangeBpp(int bpp);
void Rdr_SetClearColor(u8 red, u8 green, u8 blue, u8 alpha);
void Rdr_BeginFrame(void);
void Rdr_EndFrame(int time);

u32 Rdr_GifBpt(u64 *out, u32 state, u32 primitive);       // builds a packet; returns its size
u32 Rdr_GifResetFBA(u64 *out);                            // the same, as all of these
u32 Rdr_GifFlush(u64 *out);
u32 Rdr_GifUploadTexPath3(u64 *out, u32 last, u32 format, u32 address, u32 width, u32 height,
                          u32 bufferWidth, u32 qwc);
u32 Rdr_GifFlushTex(u64 *out);
u32 Rdr_GifUploadTex(u64 *out, u32 format, u32 address, u32 width, u32 height, u32 bufferWidth, u32 qwc);
u32 Rdr_GifModulateShadow(u64 *out);
u32 Rdr_GifPrim(u64 *out, int primitive);
u32 Rdr_GifTexImm(u64 *out, u32 screen);
u32 Rdr_GifTex(u64 *out, const sRdrTexture *texture);
u32 Rdr_GifTexClamp(u64 *out, const sRdrTexture *texture);
u32 Rdr_GifVertPoint(u64 *out, int last, f32 x, f32 y, f32 z, u32 color);
u32 Rdr_GifTVertSprite(u64 *out, int last, sPrimQuad *quad);
u32 Rdr_GifGenMip(u64 *out, u32 address, u32 format, u32 textureWidth, u32 textureHeight, u32 width,
                  u32 height, u32 color, int add, u32 color2);
u32 Rdr_GifFSWaterRipple(u64 *out, const sRdrTexture *texture, u32 color, f32 top, f32 bottom,
                         f32 z0, f32 z1, f32 amplitude);
u32 Rdr_GifFsModulate(u64 *out, u32 color, u32 width, u32 height);
u32 Rdr_GifFsOverlay(u64 *out, u32 address, u32 format, u32 textureWidth, u32 textureHeight, u32 color,
                     int add, u32 margin);
u32 Rdr_GifMoveG2A(u64 *out);
u32 Rdr_GifFogRGBA(u64 *out, u32 color);
u32 Rdr_TexUploadPath2Sprite(sRdrTexture *texture, sDmaTag *tag);  // sends the texture

// of the other modules of the renderer, those that no other header has, as Rdr_Init calls them
void Screen_Init(void);
void Rdr_MemInit(void);
void Rdr_LightInit(void);
void TexGen_Init(void);
void Rdr_ViewportInit(u32 width, u32 height);
void DrawTex_Init(void);
void Rdr_FXInit(void);
void Strip_Init(void);
// Rdr_BeginFrame
u32  Rdr_GifDefState(u64 *out);       // returns the size in quadwords
void TexGen_BeginFrame(void);
void DrawTex_BeginFrame(void);
// draw to a texture between the two
void DrawTex_Begin(u32 format, u32 width, u32 height, int depthTest, u32 noDepthWrite, int clear, u8 red,
                   u8 green, u8 blue, u8 alpha);
void DrawTex_End(void);
void Flare_Init(void);                                          // and the textures above
void Rdr_RenTexStartAll(int numTextures, int width, int height);  // makes room for them in the GS
void Rdr_RenTexEndAll(void);                                    // gives it back
void Flare_Draw(const sVec3 *pos, f32 radius, f32 scale);       // the sun
void Rdr_FXStartFrame(void);
void Rdr_LightStartFrame(void);
// Rdr_EndFrame
void Screen_DrawShrunk(const sRdrFSEffect *effect);
void Rdr_FXUpdate(int time);
void Screen_DrawOver(const sRdrFSEffect *effect);
void Screen_Swap(void);

#endif
