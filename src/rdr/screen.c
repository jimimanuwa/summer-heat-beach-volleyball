// screen.c -- the images in the memory of the GS that a frame is drawn to, shown from and copied through
//
// Names are invented unless noted.

#include "common.h"
#include "dma.h"
#include "rdr.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"
#include "sdk/libdma.h"
#include "sdk/libgifpk.h"
#include "sdk/libgraph.h"

#define GS_CENTER           2048            // the middle of the screen in GS coordinates
#define NUM_SHRUNK          4
#define MAX_Z               10000

#define GS_PAGE_SIZE        8192

// Adds a packet that one of the functions of gspacket.c builds at `gsPacket` to the list of the frame
#define ADD_PACKET(build) { \
    qwc = build; \
    Dma_AddDirect(&rdr->dmaList, gsPacket, qwc); \
    gsPacket += qwc; \
    numQwords += qwc; \
}

// One quadword of a packet in the A+D format. Aligned like the quadwords: a member of an element of an array
// of these is then addressed by the index first (Screen_SendCopyPacket).
typedef struct {
    u64 data;
    u64 address;
} __attribute__((aligned(16))) sGsRegister;

#define NUM_STRIPS          (640 / SCREEN_STRIP_WIDTH)

// The packet that copies the image that is drawn to the one that is shown: a tag, the state of the GS,
// NUM_STRIPS sprites, and the state after them
typedef struct {
    sceGifTag tag;
    sGsRegister test;
    sGsRegister tex1;
    sGsRegister tex0;
    sGsRegister prim;
    sGsRegister rgbaq;
    struct {
        sGsRegister uv0;
        sGsRegister xyz0;
        sGsRegister uv1;
        sGsRegister xyz1;
    } strips[NUM_STRIPS];
    sGsRegister testEnd;
    sGsRegister dthe;           // the dither: these two are sent only with 16 bits per pixel
    sGsRegister dimx;
} sScreenCopyPacket;

#define COPY_NUM_REGS       (sizeof(sScreenCopyPacket) / sizeof(sGsRegister) - 1)  // after the tag

sRdr_FsAA  gRdr_FsAA;
sScreenCopyPacket gRdr_FsSprite __attribute__((aligned(64)));
static int gGenOrig = FALSE;                // each smaller copy is made out of the image, not out of the last
int gRdr_FsNoClear;                         // set while a load keeps the screen alive
static u8 s_depth[0x4000] __attribute__((aligned(64)));     // under the lens flare. Only 8 by 4 pixels of 32
                                            // bits are read

/* Fills in the packet that makes the GS draw to an image, and clears it. */
void Screen_InitPacket(sScreenPacket *packet, u32 address, u32 format, u32 width, u32 height,
                       u32 depthAddress, u32 depthFormat, u32 depthTest, u32 noDepthWrite, int clear, u8 red,
                       u8 green, u8 blue, u8 alpha) {
    u32 numStrips = width / SCREEN_STRIP_WIDTH;
    u32 i;

    sceGsSetDefDrawEnv(&packet->drawEnv, format, width, height, depthTest, depthFormat);
    packet->drawEnv.frame1.FBP = address;
    packet->drawEnv.zbuf1 = SCE_GS_SET_ZBUF(depthAddress, depthFormat & 0xf, noDepthWrite);
    *(u_long128 *)&packet->tag = 0;
    packet->tag.NLOOP = clear ? numStrips * SCREEN_CLEAR_QWC + SCREEN_ENV_QWC - 1 : SCREEN_ENV_QWC - 1;
    packet->tag.EOP = 1;
    packet->tag.NREG = 1;
    packet->tag.REGS0 = SCE_GIF_PACKED_AD;
    for (i = 0; i < numStrips; i++) {
        sceGsSetDefClear(&packet->clears[i], depthTest, GS_CENTER - width / 2 + i * SCREEN_STRIP_WIDTH,
                         GS_CENTER - height / 2, SCREEN_STRIP_WIDTH, height, red, green, blue, alpha, 0);
    }
}

void Screen_InitCopyPacket(sScreenCopyPacket *packet);

/* Lays out the memory of the GS, and builds the packets that make it draw to each image. */
void Screen_Init(void) {
    sRdr_FsAA *screen = &gRdr_FsAA;
    u32 i;

    if (g_rdr.bpp == 16) {
        screen->dispHt = g_rdr.height * 2;
        screen->dispPSM = SCE_GS_PSMCT16S;
    } else {
        screen->dispHt = g_rdr.height;
        screen->dispPSM = SCE_GS_PSMCT32;
    }
    screen->dispWd = 640;
    screen->dispFBP = 0;
    screen->drawWd = 640;
    screen->drawHt = g_rdr.height * 2;
    screen->drawPSM = SCE_GS_PSMCT32;
    screen->drawFBP = 80;
    screen->zPSM = SCE_GS_PSMZ32;
    screen->zFBP = 240;
    screen->zTest = SCE_GS_ZGEQUAL;
    screen->shadWd = 640;
    screen->shadHt = g_rdr.height * 2;
    screen->shadPSM = SCE_GS_PSMCT16S;
    screen->shadFBP = 400;
    screen->mipWd[0] = 320;
    screen->mipWd[1] = 160;
    screen->mipWd[2] = 64;
    screen->mipWd[3] = 32;
    screen->mipHt[0] = g_rdr.height;
    screen->mipHt[1] = g_rdr.height / 2;
    screen->mipHt[2] = g_rdr.height / 4;
    screen->mipHt[3] = g_rdr.height / 8;
    screen->mipPSM = SCE_GS_PSMCT32;
    screen->mipFBP[0] = 400;
    screen->mipFBP[1] = 440;
    screen->mipFBP[2] = 456;
    screen->mipFBP[3] = 460;

    sceGsSetDefDispEnv(&screen->disp, screen->dispPSM, screen->dispWd, screen->dispHt, 0, 0);
    screen->disp.dispfb.FBP = screen->dispFBP;
    Screen_InitPacket(&screen->frontEnv, screen->dispFBP, screen->dispPSM, screen->dispWd, screen->dispHt,
                      screen->zFBP, screen->zPSM, 0, 1, FALSE, 0, 0, 0, 0);
    screen->frontEnv.drawEnv.scissor1 = SCE_GS_SET_SCISSOR(1, g_rdr.drawWd - 1, 1, g_rdr.drawHt - 1);
    Screen_InitPacket(&screen->backClrEnv, screen->drawFBP, screen->drawPSM, screen->drawWd, screen->drawHt,
                      screen->zFBP, screen->zPSM, screen->zTest, 0, TRUE, g_rdr.clearRed,
                      g_rdr.clearGreen, g_rdr.clearBlue, g_rdr.clearAlpha);
    screen->backClrEnv.drawEnv.scissor1 = SCE_GS_SET_SCISSOR(1, g_rdr.drawWd - 1, 1, g_rdr.drawHt - 1);
    Screen_InitPacket(&screen->backEnv, screen->drawFBP, screen->drawPSM, screen->drawWd, screen->drawHt,
                      screen->zFBP, screen->zPSM, screen->zTest, 0, FALSE, 0, 0, 0, 0);
    screen->backEnv.drawEnv.scissor1 = SCE_GS_SET_SCISSOR(1, g_rdr.drawWd - 1, 1, g_rdr.drawHt - 1);
    Screen_InitPacket(&screen->shadClrEnv, screen->shadFBP, screen->shadPSM, screen->shadWd, screen->shadHt,
                      screen->zFBP, screen->zPSM, 0, 1, TRUE, 0, 0, 0, 0);
    screen->shadClrEnv.drawEnv.scissor1 = SCE_GS_SET_SCISSOR(1, g_rdr.drawWd - 1, 1, g_rdr.drawHt - 1);
    Screen_InitPacket(&screen->shadEnv, screen->shadFBP, screen->shadPSM, screen->shadWd, screen->shadHt,
                      screen->zFBP, screen->zPSM, 0, 1, FALSE, 0, 0, 0, 0);
    screen->shadClrEnv.drawEnv.dthe.DTHE = 0;
    screen->shadEnv.drawEnv.dthe.DTHE = 0;
    for (i = 0; i < NUM_SHRUNK; i++) {
        Screen_InitPacket(&screen->mipClrEnv[i], screen->mipFBP[i], screen->mipPSM, screen->mipWd[i],
                          screen->mipHt[i], screen->zFBP, screen->zPSM, 0, 1, TRUE, 0, 0, 0, 128);
        Screen_InitPacket(&screen->mipEnv[i], screen->mipFBP[i], screen->mipPSM, screen->mipWd[i],
                          screen->mipHt[i], screen->zFBP, screen->zPSM, 0, 1, FALSE, 0, 0, 0, 0);
        screen->mipClrEnv[i].drawEnv.dthe.DTHE = 0;
        screen->mipEnv[i].drawEnv.dthe.DTHE = 0;
        screen->mipClrEnv[i].drawEnv.scissor1 =
            SCE_GS_SET_SCISSOR(0, screen->mipWd[i], 0, screen->mipHt[i]);
        screen->mipEnv[i].drawEnv.scissor1 =
            SCE_GS_SET_SCISSOR(0, screen->mipWd[i], 0, screen->mipHt[i]);
    }
    Screen_InitCopyPacket(&gRdr_FsSprite);
    g_rdr.zFBP = screen->zFBP;
    gRdr_FsNoClear = FALSE;
}

/* Moves the picture on the television. With 0 and 0 it is in the middle. */
void Screen_SetOffset(s16 x, s16 y) {
    sRdr_FsAA *screen = &gRdr_FsAA;

    screen->dispX = x;
    screen->dispY = y;
    sceGsSetDefDispEnv(&screen->disp, screen->dispPSM, screen->dispWd, screen->dispHt, x, y);
}

/* Fills in what does not change in the packet that Screen_SendCopyPacket sends. */
void Screen_InitCopyPacket(sScreenCopyPacket *packet) {
    sceGifTag *tag = &packet->tag;
    u32 i;

    *(u_long128 *)tag = 0;
    tag->NLOOP = COPY_NUM_REGS - 2;
    tag->EOP = 1;
    tag->PRIM = 0;
    tag->PRE = 0;
    tag->NREG = 1;
    tag->FLG = SCE_GIF_PACKED;
    tag->REGS0 = SCE_GIF_PACKED_AD;
    packet->test.address = SCE_GS_TEST_1;
    packet->tex1.address = SCE_GS_TEX1_1;
    packet->tex0.address = SCE_GS_TEX0_1;
    packet->prim.address = SCE_GS_PRIM;
    packet->rgbaq.address = SCE_GS_RGBAQ;
    packet->testEnd.address = SCE_GS_TEST_1;
    packet->test.data = SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 0, 0);
    packet->testEnd.data = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 3);
    packet->tex0.data = SCE_GS_SET_TEX0(gRdr_FsAA.drawFBP << 5, (gRdr_FsAA.drawWd / 64) & 0x3f,
                                        gRdr_FsAA.drawPSM, 10, 10, 1, 1, 0, 0, 0, 0, 0);
    packet->tex1.data = SCE_GS_SET_TEX1(1, 0, 1, 1, 1, 0, 1);
    packet->prim.data = SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 1, 0, 0);
    packet->rgbaq.data = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 0x3f800000);      // Q is 1.0f
    for (i = 0; i < NUM_STRIPS; i++) {
        packet->strips[i].xyz0.data =
            SCE_GS_SET_XYZ((GS_CENTER - gRdr_FsAA.dispWd / 2 + i * SCREEN_STRIP_WIDTH) << 4,
                           (GS_CENTER - gRdr_FsAA.dispHt / 2) << 4, MAX_Z);
        packet->strips[i].xyz1.data =
            SCE_GS_SET_XYZ((GS_CENTER - gRdr_FsAA.dispWd / 2 + (i + 1) * SCREEN_STRIP_WIDTH) << 4,
                           (GS_CENTER + gRdr_FsAA.dispHt / 2) << 4, MAX_Z);
        packet->strips[i].uv0.address = SCE_GS_UV;
        packet->strips[i].xyz0.address = SCE_GS_XYZ2;
        packet->strips[i].uv1.address = SCE_GS_UV;
        packet->strips[i].xyz1.address = SCE_GS_XYZ2;
    }
    packet->dthe.address = SCE_GS_DTHE;
    packet->dthe.data = 1;
    packet->dimx.address = SCE_GS_DIMX;
    // The matrix of the dither, numbers of 3 bits with a sign from the lowest digit on: -4 2 -3 3, 0 -2 1 -1,
    // -3 3 -4 2, 1 -1 0 -2
    packet->dimx.data = 0x6071243571603524;
}

static void Screen_SendCopyPacket(sScreenCopyPacket *packet, u32 field);
static void Screen_ReadPixels(u_long128 *pixels, s16 address, s16 format, s16 x, s16 y, s16 width,
                              s16 height, s16 imageWidth);

/* Shows the frame that is done and makes the GS draw to the next one. */
void Screen_Swap(void) {
    sRdr *rdr = &g_rdr;
    int field;

    if (rdr->fsAA) {
        sceGsSyncPath(0, 0);
        field = sceGsSyncV(0);
        field &= 1;
        sceGsPutDrawEnv(&gRdr_FsAA.frontEnv.tag);
        sceGsSyncPath(0, 0);
        Screen_SendCopyPacket(&gRdr_FsSprite, field);
        sceGsSyncPath(0, 0);
        Screen_ReadPixels((u_long128 *)s_depth, gRdr_FsAA.zFBP << 5, SCE_GS_PSMZ32, gRdr_FsAA.zread_x,
                          gRdr_FsAA.zread_y, 8, 4, 640);
        gRdr_FsAA.zread_z = *(u32 *)s_depth;
        if (!gRdr_FsNoClear) {
            sceGsPutDrawEnv(&gRdr_FsAA.backClrEnv.tag);
            sceGsSyncPath(0, 0);
            sceGsPutDispEnv(&gRdr_FsAA.disp);
            sceGsSyncPath(0, 0);
        } else {
            sceGsPutDrawEnv(&gRdr_FsAA.backEnv.tag);
            sceGsSyncPath(0, 0);
            sceGsPutDispEnv(&gRdr_FsAA.disp);
            sceGsSyncPath(0, 0);
        }
    } else {
        if (rdr->frame & 1) {
            sceGsSetHalfOffset(&rdr->buffers.draw11, GS_CENTER, GS_CENTER, sceGsSyncV(0) ^ 1);
        } else {
            sceGsSetHalfOffset(&rdr->buffers.draw01, GS_CENTER, GS_CENTER, sceGsSyncV(0) ^ 1);
        }
        sceGsSwapDBuff(&rdr->buffers, rdr->frame);
    }
}

/* Sets what res.c sets while a load keeps the screen alive, between two frames. Never called.
   (prototype name) */
void Rdr_AANoClearEnable(int enable) {
    gRdr_FsNoClear = enable;
    if (g_rdr.inFrame) {
        Rdr_EndFrame(0);
        Rdr_BeginFrame();
    }
}

/* Copies the image that is drawn to the one that is shown: half a pixel lower in one of the fields. With 16
   bits per pixel there is no such shift, and the last two registers of the packet, the dither, go too. */
static void Screen_SendCopyPacket(sScreenCopyPacket *packet, u32 field) {
    sceGifTag *tag = &packet->tag;
    u32 v = field ? 16 : 0;
    u32 i;

    tag->NLOOP = COPY_NUM_REGS - 2;
    if (g_rdr.bpp == 16) {
        v = 0;
        tag->NLOOP = COPY_NUM_REGS;
    }
    for (i = 0; i < NUM_STRIPS; i++) {
        packet->strips[i].uv0.data = SCE_GS_SET_UV((i * SCREEN_STRIP_WIDTH) << 4, v);
        packet->strips[i].uv1.data =
            SCE_GS_SET_UV(((i + 1) * SCREEN_STRIP_WIDTH) << 4, (gRdr_FsAA.drawHt << 4) + v);
    }
    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);
    *D2_QWC = tag->NLOOP + 1;
    if (((u32)packet & SCRATCHPAD) == SCRATCHPAD) {
        *D2_MADR = PHYSICAL(packet) | DMA_IN_SCRATCHPAD;
    } else {
        *D2_MADR = PHYSICAL(packet);
    }
    *D2_CHCR = CHCR_FROM_MEMORY | CHCR_START;
}

/* Puts black over what is far: the depth goes to the alpha of the screen, and Rdr_GifFogRGBA() mixes the
   color by it. Never called. (prototype name) */
void Rdr_MoveG2A(void) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
    u32 total;
    u32 qwc;

    qwc = Rdr_GifMoveG2A(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    total = qwc;
    packet += qwc;
    qwc = Rdr_GifFogRGBA(packet->data, 0x80000000);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    rdr->numGsQwords[half] += total + qwc;
}

/* Makes the smaller copies of an image, each half of the last. (prototype name) */
static void Rdr_GenMips(int mipFlags, u32 address, u32 format, u32 width, u32 height, const u32 *colors,
                        int add) {
    sRdr *rdr = &g_rdr;
    sDmaList *list = &rdr->dmaList;
    u32 half = rdr->frame & 1;
    sQword *gsPacket = rdr->gsPackets[half] + rdr->numGsQwords[half];
    u32 numQwords = 0;
    u32 qwc;
    u32 envQwc;
    u32 i;

    ADD_PACKET(Rdr_GifFlush(gsPacket->data));
    ADD_PACKET(Rdr_GifFlushTex(gsPacket->data));
    for (i = 0; i < NUM_SHRUNK; i++) {
        envQwc = gRdr_FsAA.mipWd[i] / SCREEN_STRIP_WIDTH * SCREEN_CLEAR_QWC + SCREEN_ENV_QWC;
        Dma_AddDirect(&rdr->dmaList, &gRdr_FsAA.mipClrEnv[i], envQwc);
        if (i == 0) {
            qwc = Rdr_GifGenMip(gsPacket->data, address, format, width, height, gRdr_FsAA.mipWd[0],
                                gRdr_FsAA.mipHt[0], 0x80808080, add, colors[0]);
        } else if (gGenOrig) {
            qwc = Rdr_GifGenMip(gsPacket->data, address, format, width, height, gRdr_FsAA.mipWd[i],
                                gRdr_FsAA.mipHt[i], 0x80808080, add, colors[i]);
        } else {
            qwc = Rdr_GifGenMip(gsPacket->data, gRdr_FsAA.mipFBP[i - 1], gRdr_FsAA.mipPSM,
                                gRdr_FsAA.mipWd[i - 1], gRdr_FsAA.mipHt[i - 1], gRdr_FsAA.mipWd[i],
                                gRdr_FsAA.mipHt[i], 0x40808080, add, colors[i]);
        }
        Dma_AddDirect(list, gsPacket, qwc);
        gsPacket += qwc;
        numQwords += qwc;
    }
    Dma_AddDirect(list, &gRdr_FsAA.backEnv, SCREEN_ENV_QWC);
    ADD_PACKET(Rdr_GifFlush(gsPacket->data));
    ADD_PACKET(Rdr_GifFlushTex(gsPacket->data));
    rdr->numGsQwords[half] += numQwords;
}

/* Draws the smaller copies over the first of them. `mipFlags` is not used. (prototype name) */
static void Rdr_CombineMips(int mipFlags, const u32 *colors, int add) {
    sRdr *rdr = &g_rdr;
    sDmaList *list = &rdr->dmaList;
    u32 half = rdr->frame & 1;
    sQword *gsPacket = rdr->gsPackets[half] + rdr->numGsQwords[half];
    u32 numQwords = 0;
    u32 qwc;
    u32 i;

    ADD_PACKET(Rdr_GifFlush(gsPacket->data));
    ADD_PACKET(Rdr_GifFlushTex(gsPacket->data));
    Dma_AddDirect(list, &gRdr_FsAA.mipEnv[0], SCREEN_ENV_QWC);
    ADD_PACKET(Rdr_GifFsModulate(gsPacket->data, colors[0], gRdr_FsAA.mipWd[0], gRdr_FsAA.mipHt[0]));
    for (i = 1; i < NUM_SHRUNK; i++) {
        qwc = Rdr_GifGenMip(gsPacket->data, gRdr_FsAA.mipFBP[i], gRdr_FsAA.mipPSM, gRdr_FsAA.mipWd[i],
                            gRdr_FsAA.mipHt[i], gRdr_FsAA.mipWd[0], gRdr_FsAA.mipHt[0], colors[i],
                            add, 0);
        Dma_AddDirect(list, gsPacket, qwc);
        gsPacket += qwc;
        numQwords += qwc;
    }
    Dma_AddDirect(&rdr->dmaList, &gRdr_FsAA.backEnv, SCREEN_ENV_QWC);
    ADD_PACKET(Rdr_GifFlush(gsPacket->data));
    ADD_PACKET(Rdr_GifFlushTex(gsPacket->data));
    rdr->numGsQwords[half] += numQwords;
}

/* Draws the first of the smaller copies over the screen. (prototype name) */
static void Rdr_DrawMips(u32 color, int add, int fba, u32 margin) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
    u32 qwc = Rdr_GifFsOverlay(packet->data, gRdr_FsAA.mipFBP[0], gRdr_FsAA.mipPSM, gRdr_FsAA.mipWd[0],
                               gRdr_FsAA.mipHt[0], color, add, margin);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    rdr->numGsQwords[half] += qwc;
}

/* Makes the smaller copies of the frame that Screen_DrawOver needs, before anything is drawn over it. */
void Screen_DrawShrunk(const sRdrFSEffect *effect) {
    u32 colors[NUM_SHRUNK];
    u32 address;
    u32 format;
    u32 width;
    u32 height;
    u32 i;

    TexMan_SetMemory(gRdr_FsAA.mipFBP[3] * GS_PAGE_SIZE + 32 * 32 * 4, TEXMAN_END);
    if (!effect->isBlurred) {
        return;
    }
    if (effect->isFromDisplay) {
        address = gRdr_FsAA.dispFBP;
        format = gRdr_FsAA.dispPSM;
        width = gRdr_FsAA.dispWd;
        height = gRdr_FsAA.dispHt;
    } else {
        address = gRdr_FsAA.drawFBP;
        format = gRdr_FsAA.drawPSM;
        width = gRdr_FsAA.drawWd;
        height = gRdr_FsAA.drawHt;
    }
    if (effect->isAdded) {                  // sic: the two are the same
        for (i = 0; i < NUM_SHRUNK; i++) {
            colors[i] = effect->subtractColors[i];
        }
    } else {
        for (i = 0; i < NUM_SHRUNK; i++) {
            colors[i] = effect->subtractColors[i];
        }
    }
    Rdr_GenMips(effect->isBlurred, address, format, width, height, colors, effect->isAdded);
}

/* Draws the image of the frame over it, and the smaller copies of it. */
void Screen_DrawOver(const sRdrFSEffect *effect) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    u32 shrunkColors[NUM_SHRUNK];              // filled in but not used
    u32 colors[NUM_SHRUNK];
    u32 clearColor;
    u32 color;
    u32 shrunkColor;
    u32 address;
    u32 format;
    u32 width;
    u32 height;
    sQword *packet;
    u32 qwc;
    u32 i;

    TexMan_SetMemory(TEXMAN_START, TEXMAN_END);
    if (effect->isOff) {
        return;
    }
    clearColor = effect->fillColor;
    ((u8 *)&clearColor)[3] = (((u8 *)&clearColor)[3] - 128) * effect->strength + 128.0f;
    if (effect->isAdded) {
        color = Color_Scale(effect->imageColor, effect->strength);
        shrunkColor = Color_Scale(effect->blurColor, effect->strength);
        for (i = 0; i < NUM_SHRUNK; i++) {
            shrunkColors[i] = effect->subtractColors[i];
            colors[i] = Color_Scale(effect->smallColors[i], effect->strength);
        }
    } else {
        color = Color_ScaleAlpha(effect->imageColor, effect->strength);
        shrunkColor = Color_ScaleAlpha(effect->blurColor, effect->strength);
        for (i = 0; i < NUM_SHRUNK; i++) {
            shrunkColors[i] = effect->subtractColors[i];
            colors[i] = Color_ScaleAlpha(effect->smallColors[i], effect->strength);
        }
    }
    if (effect->isFromDisplay) {
        if (g_rdr.bpp == 16) {
            gRdr_FsAA.mipEnv[0].drawEnv.dthe.DTHE = 0;        // the original tests this for nothing
        } else {
            gRdr_FsAA.mipEnv[0].drawEnv.dthe.DTHE = 0;
        }
        address = gRdr_FsAA.dispFBP;
        format = gRdr_FsAA.dispPSM;
        width = gRdr_FsAA.dispWd;
        height = gRdr_FsAA.dispHt;
    } else {
        gRdr_FsAA.mipEnv[0].drawEnv.dthe.DTHE = 0;
        address = gRdr_FsAA.drawFBP;
        format = gRdr_FsAA.drawPSM;
        width = gRdr_FsAA.drawWd;
        height = gRdr_FsAA.drawHt;
    }
    if (effect->isBlurred) {
        Rdr_CombineMips(effect->isBlurred, colors, effect->isAdded);
    }
    if (clearColor) {
        packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
        qwc = Rdr_GifFsModulate(packet->data, clearColor, g_rdr.drawWd, g_rdr.drawHt);
        Dma_AddDirect(&rdr->dmaList, packet, qwc);
        rdr->numGsQwords[half] += qwc;
    }
    if (color) {
        packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
        qwc = Rdr_GifFsOverlay(packet->data, address, format, width, height, color, effect->isAdded,
                               effect->margin);
        Dma_AddDirect(&rdr->dmaList, packet, qwc);
        rdr->numGsQwords[half] += qwc;
    }
    if (effect->isBlurred) {
        Rdr_DrawMips(shrunkColor, effect->isAdded, effect->mipsUseFBA, effect->margin);
    }
}

/* Reads a part of an image in the memory of the GS. The address is in units of 64 words. */
static void Screen_ReadPixels(u_long128 *pixels, s16 address, s16 format, s16 x, s16 y, s16 width,
                              s16 height, s16 imageWidth) {
    sceGsStoreImage image;

    sceGsSetDefStoreImage(&image, address, imageWidth / 64, format, x, y, width, height);
    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);
    sceGsExecStoreImage(&image, pixels);
    sceGsSyncPath(0, 0);
    InvalidDCache(pixels, pixels + width * height);
}
