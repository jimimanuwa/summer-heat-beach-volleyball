// rdr.c -- renderer: its start, its frame loop, and the chains of DMA tags that send data, VIF codes and GS
// packets to VIF1 (dma.h)
//
// Function names are invented unless noted; "sDmaTag" is known. Nothing calls Dma_SendGif(),
// Dma_AddContinue(), the unpacks with Tops, Dma_AddFlushA(), Dma_AddFlushE(), Dma_AddRef(),
// Dma_AddFlushEDirect(), Dma_AddReturn() and Dma_AddRowInt().

#include "common.h"
#include "dma.h"
#include "fnt.h"
#include "libc.h"
#include "mem.h"
#include "rdr.h"
#include "shape.h"
#include "texture.h"
#include "timer.h"
#include "vu.h"
#include "vu0.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"
#include "sdk/libdev.h"
#include "sdk/libdma.h"
#include "sdk/libgraph.h"

#define FBRST_STC           0x8             // lets the VIF go on after an interrupt

#define GS_CENTER           2048            // the middle of the screen in GS coordinates

#define GS_PACKETS_SIZE     0x27000         // bytes for the packets of one frame

// microcode of the renderer, in .vutext: first quadword of each of the two buffers it unpacks to
#define MICROCODE_BASE      256
#define MICROCODE_OFFSET    384

#define GIF_MODE_IMT        0x4             // lets other paths interrupt an image transfer
#define D_STAT_CHANNEL1     0x2

sRdr        g_rdr;
sCamera     gRdrPrevCamera;                 // copy of g_camera, made at both ends of a frame. Nothing reads
                                            // it (prototype name)
u32         g_dmaRowInt[4] __attribute__((aligned(16)));
f32         g_dmaRow[4] __attribute__((aligned(16)));

static void Rdr_InitGsPackets(void);
static int  Rdr_OnListEnd(int cause);

/* Resets the GS and sets up the two frame buffers. */
void Rdr_ResetGraph(u32 width, u32 height, int videoMode, int bpp) {
    sRdr *rdr = &g_rdr;

    sceDevVif0Reset();
    sceDevVif1Reset();
    sceDevVu0Reset();
    sceDevVu1Reset();
    sceDmaReset(1);
    sceGsResetPath();
    if (bpp == 16) {
        sceGsResetGraph(0, SCE_GS_INTERLACE, videoMode, SCE_GS_FIELD);
    } else {
        sceGsResetGraph(0, SCE_GS_INTERLACE, videoMode, SCE_GS_FRAME);
    }
    sceGsSetDefDBuff(&rdr->buffers, SCE_GS_PSMCT32, width, height, SCE_GS_ZGEQUAL, SCE_GS_PSMZ32, 1);
    sceGsSetDefClear(&rdr->buffers.clear0, SCE_GS_ZGEQUAL, GS_CENTER - width / 2, GS_CENTER - height / 2,
                     width, height, rdr->clearRed, rdr->clearGreen, rdr->clearBlue, 128, 0);
    sceGsSetDefClear(&rdr->buffers.clear1, SCE_GS_ZGEQUAL, GS_CENTER - width / 2, GS_CENTER - height / 2,
                     width, height, rdr->clearRed, rdr->clearGreen, rdr->clearBlue, 128, 0);
    rdr->zFBP = width * 2 * height / 2048;
}

/* Starts the renderer. (prototype name) */
void Rdr_Init(u32 width, u32 height, int videoMode, u32 fsAA, int bpp) {
    sRdr *rdr = &g_rdr;

    rdr->fsAA = fsAA;
    rdr->width = width;
    rdr->height = height;
    rdr->drawWd = width;
    rdr->drawHt = height << (fsAA & 1);
    rdr->bpp = bpp;
    rdr->videoMode = videoMode;
    rdr->clearRed = 0;
    rdr->clearGreen = 0;
    rdr->clearBlue = 0;
    rdr->sprOffX = GS_CENTER - rdr->drawWd * 0.5f;
    rdr->sprOffY = GS_CENTER - rdr->drawHt * 0.5f;
    rdr->sX = rdr->drawWd;
    rdr->sY = rdr->drawHt;
    rdr->shadowsOn = FALSE;
    rdr->showImpostors = FALSE;
    rdr->fogOn = FALSE;
    rdr->fogStart = 1.0f;
    rdr->fogEnd = 400.0f;
    rdr->fogR = 0;
    rdr->fogG = 0;
    rdr->fogB = 64;
    rdr->fogA = 128;
    rdr->alphaRef = 64;

    Rdr_ResetGraph(width, height, videoMode, bpp);
    Screen_Init();
    TexMan_Init();
    rdr->frame = 0;
    Dma_Init(&rdr->dmaList, DMA_MAX_TAGS);
    Rdr_MemInit();
    Fnt_Init();
    Shape_Init();
    Skin_Init();
    Rdr_LightInit();
    Vu0_Reset();
    TexGen_Init();
    Prim_Init();
    TexGen_Init();
    Rdr_ViewportInit(g_rdr.drawWd, g_rdr.drawHt);
    Alpha_Init();
    DrawTex_Init();
    Dsv_Init();
    Cloth_Init();
    Rdr_InitGsPackets();
    Bb_Init();
    Rdr_FXInit();
    memset(&g_rdr.fsEffect, 0, sizeof(g_rdr.fsEffect));
    g_rdr.fsEffect.isOff = TRUE;
    g_rdr.fsEffect.strength = 1.0f;
    rdr->pDefRenderState = Mem_Malloc(2048, "u8");
    rdr->microcode = NULL;
    rdr->inFrame = FALSE;
    AddIntcHandler(INTC_VIF1, Rdr_OnListEnd, 0);
    EnableIntc(INTC_VIF1);
    rdr->clothTexGenOn = TRUE;
    rdr->parallaxOn = TRUE;
    rdr->shapeTexGenOn = TRUE;
    rdr->lightInTurns = TRUE;
    rdr->no9CShp = TRUE;
    rdr->no9CSkn = FALSE;
    rdr->buffer = 0;
    rdr->bufferAddresses[0] = MODEL_BASE;
    rdr->bufferAddresses[1] = MODEL_BASE + MODEL_OFFSET;
    rdr->bufferAddresses[2] = MODEL_BASE + 2 * MODEL_OFFSET;
    Strip_Init();
}

/* Ends the renderer. The two that it calls do nothing. (prototype name) */
void Rdr_Term(void) {
    Fnt_Term();
    TexMan_Term();
}

/* Changes the bits per pixel of the picture on the television: 16, or 32 with any other number. Never called.
   (prototype name) */
void Rdr_ChangeBpp(int bpp) {
    sceGsSyncV(0);
    if (bpp == 16) {
        sceGsResetGraph(0, SCE_GS_INTERLACE, g_rdr.videoMode, SCE_GS_FIELD);
    } else {
        sceGsResetGraph(0, SCE_GS_INTERLACE, g_rdr.videoMode, SCE_GS_FRAME);
    }
    g_rdr.bpp = bpp;
    Screen_Init();
}

/* VIF1 interrupt handler: the list has been drawn. */
static int Rdr_OnListEnd(int cause) {
    sRdr *rdr = &g_rdr;

    Timer_CountLines();
    rdr->drawTime = g_timer.numLines - rdr->sendTime;
    *VIF1_FBRST = FBRST_STC;
    ExitHandler();
    return -1;
}

/* Sets the color that the screen is cleared to. `alpha` is not used. */
void Rdr_SetClearColor(u8 red, u8 green, u8 blue, u8 alpha) {
    sRdr *rdr = &g_rdr;
    sRdr_FsAA *screen = &gRdr_FsAA;
    u32 numStrips;
    u32 i;

    rdr->clearRed = red;
    rdr->clearGreen = green;
    rdr->clearBlue = blue;
    sceGsSetDefClear(&rdr->buffers.clear0, SCE_GS_ZGEQUAL, GS_CENTER - rdr->width / 2,
                     GS_CENTER - rdr->height / 2, rdr->width, rdr->height, red, green, blue, 255, 0);
    sceGsSetDefClear(&rdr->buffers.clear1, SCE_GS_ZGEQUAL, GS_CENTER - rdr->width / 2,
                     GS_CENTER - rdr->height / 2, rdr->width, rdr->height, red, green, blue, 255, 0);
    numStrips = screen->drawWd / SCREEN_STRIP_WIDTH;
    for (i = 0; i < numStrips; i++) {
        sceGsSetDefClear(&screen->backClrEnv.clears[i], screen->zTest,
                         GS_CENTER - screen->drawWd / 2 + i * SCREEN_STRIP_WIDTH,
                         GS_CENTER - screen->drawHt / 2, SCREEN_STRIP_WIDTH, screen->drawHt, g_rdr.clearRed,
                         g_rdr.clearGreen, g_rdr.clearBlue, g_rdr.clearAlpha, 0);
    }
}

/* Allocates the GS packets of the two frames. */
static void Rdr_InitGsPackets(void) {
    sRdr *rdr = &g_rdr;

    memset(rdr->numGsQwords, 0, sizeof(rdr->numGsQwords));
    rdr->gsPackets[0] = Mem_Malloc(2 * GS_PACKETS_SIZE, "GP Gif Packets");
    rdr->gsPackets[1] = rdr->gsPackets[0] + GS_PACKETS_SIZE / sizeof(sQword);
}

/* Throws away the GS packets of the frame before the last, to build those of this one in their place. */
static void Rdr_ResetGsPackets(void) {
    static u32 maxGsQwords = 0;             // most quadwords of packets that a frame has used

    if (g_rdr.numGsQwords[g_rdr.frame & 1] > maxGsQwords) {
        maxGsQwords = g_rdr.numGsQwords[g_rdr.frame & 1];
    }
    g_rdr.numGsQwords[g_rdr.frame & 1] = 0;
}

/* Begins a frame: copies g_camera to gRdrPrevCamera, starts the DMA list with the state that every frame
   begins with, and makes each drawing module start over. */
void Rdr_BeginFrame(void) {
    sRdr *rdr = &g_rdr;

    gRdrPrevCamera = *g_camera;
    Dma_Begin(&rdr->dmaList, rdr->frame);
    Dma_AddDirect(&rdr->dmaList, rdr->pDefRenderState, Rdr_GifDefState(rdr->pDefRenderState->data));
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUStartFrameProg, MICROCODE_BASE, MICROCODE_OFFSET);
    Dma_AddRow(&rdr->dmaList, 1.0f, 1.0f, 1.0f, 1.0f);
    TexMan_BeginFrame(rdr->frame);
    Prim_BeginFrame();
    Shape_BeginFrame();
    Skin_BeginFrame();
    Dsv_BeginFrame();
    Rdr_ResetGsPackets();
    Alpha_BeginFrame();
    Cloth_BeginFrame();
    TexGen_BeginFrame();
    DrawTex_BeginFrame();
    Bb_BeginFrame();
    Rdr_FXStartFrame();
    Rdr_LightStartFrame();
    rdr->inFrame = TRUE;
}

/* Ends a frame: waits until the last one has been drawn, then sends this one. `time` goes to
   sRdr.textureTime, for what moves by itself; 0 leaves it as it was. (prototype name) */
void Rdr_EndFrame(int time) {
    sRdr *rdr = &g_rdr;

    gRdrPrevCamera = *g_camera;
    rdr->inFrame = FALSE;
    if (time) {
        rdr->textureTime = time;
    }
    Alpha_Draw();
    Screen_DrawShrunk(&rdr->fsEffect);
    Rdr_FXUpdate(rdr->textureTime);
    Dsv_DrawDeferred();
    Screen_DrawOver(&rdr->fsEffect);
    TexMan_EndFrame();
    Prim_DrawSprites();
    Prim_DrawLines();
    Prim_DrawPoints();
    Dma_AddInterrupt(&rdr->dmaList);
    Dma_End(&rdr->dmaList);
    Screen_Swap();
    sceGsSyncPath(0, 0);
    Dma_SendVif1(&rdr->dmaList);
    Timer_Update();
    rdr->sendTime = g_timer.numLines;
    rdr->frame++;
}

/* Allocates a list. */
void Dma_Init(sDmaList *list, u32 maxTags) {
    list->numTags = 0;
    list->maxTags = maxTags;
    list->tags = Mem_Malloc(maxTags * 2 * sizeof(sDmaTag), "sDmaTag");
    list->chain = list->tags;
}

/* Starts the chain of a frame, in the half that is not being sent. */
void Dma_Begin(sDmaList *list, u32 frame) {
    static int maxUsedTags = 0;             // most tags that a frame has used

    if (frame & 1) {
        if (list->numTags > maxUsedTags) {
            maxUsedTags = list->numTags;
        }
        list->numTags = list->maxTags;
        list->chain = list->tags + list->maxTags;
    } else {
        if (list->numTags - list->maxTags > maxUsedTags) {
            maxUsedTags = list->numTags - list->maxTags;
        }
        list->numTags = 0;
        list->chain = list->tags;
    }
}

/* Sends the chain to VIF1. */
void Dma_SendVif1(sDmaList *list) {
    *D1_QWC = 0;
    *D1_TADR = PHYSICAL(list->chain);
    *D_STAT = D_STAT_CHANNEL1;
    *D1_CHCR = CHCR_FROM_MEMORY | CHCR_CHAIN | CHCR_SEND_TAG | CHCR_START;
}

/* Sends the chain straight to the GIF. BUG: the flag it clears is that of channel 1. Never called. */
void Dma_SendGif(sDmaList *list) {
    *GIF_MODE = GIF_MODE_IMT;
    *D2_QWC = 0;
    *D2_TADR = PHYSICAL(list->chain);
    *D_STAT = D_STAT_CHANNEL1;
    *D2_CHCR = CHCR_FROM_MEMORY | CHCR_CHAIN | CHCR_START;
}

/* Continues with another chain, which ends with Dma_AddReturn. */
void Dma_AddCall(sDmaList *list, const void *chain) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_CALL, chain, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
}

/* Runs the microprogram on from where it stopped. */
void Dma_AddContinue(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_MSCNT;
    tag->vif[1].cmd = VIF_NOP;
}

/* Unpacks quadwords. */
void Dma_AddUnpackV4_32Tops(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(4, 4));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32, num, address | UNPACK_TOPS);
}

/* Unpacks quadwords to one out of every two. */
void Dma_AddUnpackV4_32Stride2Tops(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(2, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32, num, address | UNPACK_TOPS);
}

/* Unpacks quadwords to one out of every three. */
void Dma_AddUnpackV4_32Stride3Tops(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32, num, address | UNPACK_TOPS);
}

/* Unpacks quadwords to one out of every three. */
void Dma_AddUnpackV4_32Stride3(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32, num, address);
}

/* Unpacks quadwords to one out of every three, through the mask. */
void Dma_AddUnpackV4_32Stride3MaskedTops(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32 | VIF_MASKED, num, address | UNPACK_TOPS);
}

/* Unpacks quadwords to one out of every three, through the mask. */
void Dma_AddUnpackV4_32Stride3Masked(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32 | VIF_MASKED, num, address);
}

/* Sets the mask of the masked unpacks: two bits for each component of the four quadwords of a cycle. */
void Dma_AddMask(sDmaList *list, u32 mask) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code = tag->vif;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    VIF_SET_CODE(code, VIF_STMASK, 0, 0);
    code++;
    code->data = mask;
}

/* Unpacks vectors of four bytes to one out of every three quadwords. */
void Dma_AddUnpackV4_8Stride3Tops(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num / 4);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_8, num, address | UNPACK_TOPS);
}

/* Unpacks vectors of four bytes to one out of every three quadwords. */
void Dma_AddUnpackV4_8Stride3(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num / 4);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_8, num, address);
}

/* Unpacks single bytes to one out of every three quadwords, through the mask. */
void Dma_AddUnpackS_8Stride3Masked(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, (num + 23) / 16);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(3, 1));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_S_8 | VIF_MASKED, num, address);
}

/* Sets the parameter of the microprogram and starts it at `program`. */
void Dma_AddItopStart(sDmaList *list, u32 itop, u32 program) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_ITOP;
    tag->vif[0].immediate = itop;
    tag->vif[1].cmd = VIF_MSCAL;
    tag->vif[1].immediate = program;
}

/* Sets the parameter of the microprogram and runs it on from where it stopped. */
void Dma_AddItopContinue(sDmaList *list, u32 itop) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_ITOP;
    tag->vif[0].immediate = itop;
    tag->vif[1].cmd = VIF_MSCNT;
}

/* Waits for the microprogram and for what it draws. */
void Dma_AddFlush(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_FLUSH;
    tag->vif[1].cmd = VIF_NOP;
}

/* Waits for the microprogram and for everything that is drawn. */
void Dma_AddFlushA(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_FLUSHA;
    tag->vif[1].cmd = VIF_NOP;
}

/* Waits for the microprogram. */
void Dma_AddFlushE(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_FLUSHE;
    tag->vif[1].cmd = VIF_NOP;
}

/* Loads microcode, after waiting for what is being drawn, and sets the two buffers that it unpacks to. If it
   was the last to be loaded, does nothing, whatever `base` and `offset` say. */
void Dma_AddMicrocode(sDmaList *list, const void *microcode, u32 base, u32 offset) {
    sRdr *rdr = &g_rdr;
    sDmaTag *tag;

    if (rdr->microcode == microcode) {
        return;
    }
    Dma_AddFlush(list);
    tag = &list->tags[list->numTags];
    rdr->microcode = microcode;
    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_CALL, microcode, 0);
    tag->vif[0].cmd = VIF_BASE;
    tag->vif[0].immediate = base;
    tag->vif[1].cmd = VIF_OFFSET;
    tag->vif[1].immediate = offset;
}

/* Sends data as it is. Returns the tag, so that the caller can put VIF codes in it. */
sDmaTag *Dma_AddRef(sDmaList *list, const void *data, u32 qwc) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, qwc);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
    return tag;
}

/* Unpacks quadwords. */
void Dma_AddUnpackV4_32(sDmaList *list, const void *data, u32 num, u32 address) {
    sDmaTag *tag = &list->tags[list->numTags];
    sVifCode *code;

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, data, num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(4, 4));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32, num, address);
}

/* Waits for the microprogram, then sends a packet to the GS. */
void Dma_AddFlushEDirect(sDmaList *list, const void *packet, u32 qwc) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, packet, qwc);
    tag->vif[0].cmd = VIF_FLUSHE;
    tag->vif[1].cmd = VIF_DIRECT;
    tag->vif[1].immediate = qwc;
}

/* Waits for what the microprogram draws, then sends a packet to the GS. */
void Dma_AddFlushDirect(sDmaList *list, const void *packet, u32 qwc) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, packet, qwc);
    tag->vif[0].cmd = VIF_FLUSH;
    tag->vif[1].cmd = VIF_DIRECT;
    tag->vif[1].immediate = qwc;
}

/* Sends a packet to the GS. */
void Dma_AddDirect(sDmaList *list, const void *packet, u32 qwc) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, packet, qwc);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_DIRECT;
    tag->vif[1].immediate = qwc;
}

/* Ends the chain. Hangs if it has too many tags. */
void Dma_End(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_END, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
    if (tag - list->chain > DMA_MAX_TAGS) {
        while (TRUE) {
            printf("Too many Dma Tags\n");
        }
    }
}

/* Goes back to the chain that called this one. */
void Dma_AddReturn(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_RET, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
}

/*
 * Sets the row register, which the mask can select in place of data. The list only points to the values, so
 * the last call wins.
 */
void Dma_AddRowInt(sDmaList *list, int x, int y, int z, int w) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, g_dmaRowInt, 1);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_STROW;
    g_dmaRowInt[0] = x;
    g_dmaRowInt[1] = y;
    g_dmaRowInt[2] = z;
    g_dmaRowInt[3] = w;
}

/* Dma_AddRowInt with floats, in a place of their own. */
void Dma_AddRow(sDmaList *list, f32 x, f32 y, f32 z, f32 w) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags++;
    DMA_SET_TAG(tag, DMA_ID_REF, g_dmaRow, 1);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_STROW;
    g_dmaRow[0] = x;
    g_dmaRow[1] = y;
    g_dmaRow[2] = z;
    g_dmaRow[3] = w;
}

/* Interrupts the EE when the VIF gets here. */
void Dma_AddInterrupt(sDmaList *list) {
    sDmaTag *tag = &list->tags[list->numTags];

    list->numTags += 3;

    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
    tag++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP | VIF_INTERRUPT;
    tag++;
    DMA_SET_TAG(tag, DMA_ID_REF, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
}

/* Sends the GS packet that Rdr_GifBpt builds. */
void Dma_AddGsState(u32 bpt, u32 primType) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sDmaList *list = &rdr->dmaList;
    sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
    u32 qwc = Rdr_GifBpt(packet->data, bpt, primType);

    Dma_AddDirect(list, packet, qwc);
    rdr->numGsQwords[half] += qwc;
}

/* Does nothing. The game calls it before it unloads a level. (prototype name) */
void Rdr_BlockUntilIdle(void) {
}
