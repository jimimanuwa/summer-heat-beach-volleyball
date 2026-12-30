// dma.h -- chains of DMA tags that send data, VIF codes and GS packets to VIF1

#ifndef DMA_H
#define DMA_H

#include "common.h"

#define DMA_MAX_TAGS        28000           // in one frame

// An address for the DMA: of the memory, or with DMA_IN_SCRATCHPAD of the scratchpad
#define PHYSICAL(address)   ((u32)(address) & 0x0fffffff)
#define SCRATCHPAD          0x70000000      // where the program sees it
#define DMA_IN_SCRATCHPAD   0x80000000

// The register CHCR of a channel
#define CHCR_FROM_MEMORY    0x001
#define CHCR_CHAIN          0x004
#define CHCR_SEND_TAG       0x040           // the VIF codes in the tag are data too
#define CHCR_START          0x100           // the DMA clears it when it ends

// What Rdr_GifBpt() sets: for Dma_AddGsState(), and in the gsState members. RDR_PRIM_... are names of the
// prototype
#define GS_STATE_OPAQUE             0       // with the test of the alpha
#define GS_STATE_OPAQUE_ON_TOP      1       // over all that was drawn, without that test
#define GS_STATE_ALPHA_MASK         2       // opaque, without that test: its alpha is left on the screen
                                            // for GS_STATE_ADD_MASKED (RDR_PRIM_ALPHAMK)
#define GS_STATE_ALPHA_MASK_ON_TOP  3       // over all that was drawn (RDR_PRIM_ALPHAMKNOZ). No model of
                                            // the disc has it
#define GS_STATE_BLEND              4       // mixed by its alpha
#define GS_STATE_BLEND_ON_TOP       5       // over all that was drawn
#define GS_STATE_BLEND_NO_DEPTH     6       // it does not write its depth, but it tests it
#define GS_STATE_ADD                7       // added to the screen; it does not write its depth
#define GS_STATE_ADD_MASKED         8       // added, scaled by the alpha on the screen; it does not write
                                            // its depth. For the second pass over a model (RDR_PRIM_SV)
#define GS_STATE_ADD_WRAP           9       // added, without a texture. The colors are not clamped: past 255
                                            // they go on from 0. It does not write its depth (RDR_PRIM_SB)
#define GS_STATE_SUBTRACT_WRAP      10      // taken from the screen; below 0 they go on from 255. It does not
                                            // write its depth (RDR_PRIM_SB2)

typedef union {
    struct {
        u16 immediate;
        u8  num;
        u8  cmd;
    };
    u32 data;                               // of the code before it
} sVifCode;                                 // invented name

// Name from the allocation tag "sDmaTag"; member names follow the SDK's sceDmaTag.
typedef struct {
    u16         qwc;                        // quadwords of data
    u8          mark;
    u8          id;                         // where the data and the next tag are
    const void *addr;
    sVifCode    vif[2];                     // read by the VIF before the data
} sDmaTag;

// sDmaTag.id
#define DMA_ID_CNT          0x10            // after the tag; the next tag follows the data
#define DMA_ID_REF          0x30            // at `addr`; the next tag follows this one
#define DMA_ID_CALL         0x50            // the next tag is at `addr`
#define DMA_ID_RET          0x60            // the next tag follows the last call
#define DMA_ID_END          0x70

// sVifCode.cmd
#define VIF_NOP             0x00
#define VIF_STCYCL          0x01
#define VIF_OFFSET          0x02
#define VIF_BASE            0x03
#define VIF_ITOP            0x04
#define VIF_FLUSHE          0x10            // waits for the VU
#define VIF_FLUSH           0x11            // and for the GS packets of the VU and of VIF_DIRECT
#define VIF_FLUSHA          0x13            // and for those of the GIF channel
#define VIF_MSCAL           0x14
#define VIF_MSCNT           0x17
#define VIF_STMASK          0x20
#define VIF_STROW           0x30
#define VIF_DIRECT          0x50
#define VIF_UNPACK_V4_32    0x6c
#define VIF_UNPACK_V4_8     0x6e
#define VIF_UNPACK_S_8      0x62

#define VIF_MASKED          0x10            // flag of the unpack commands
#define VIF_INTERRUPT       0x80            // flag of any command

#define UNPACK_TOPS         0x8000          // in the immediate: the address counts from the buffer in use

// immediate of VIF_STCYCL: writes `length` quadwords, then skips to the next multiple of `cycle`
#define VIF_CYCLE(cycle, length)    ((cycle) | ((length) << 8))

// everything in a tag but its VIF codes
#define DMA_SET_TAG(tag, kind, address, size) { \
    (tag)->id = (kind); \
    (tag)->mark = 0; \
    (tag)->addr = (address); \
    (tag)->qwc = (size); \
}

#define VIF_SET_CODE(code, command, count, value) { \
    (code)->immediate = (value); \
    (code)->num = (count); \
    (code)->cmd = (command); \
}

// Invented name. The tags are in two halves: one frame is built in the first while the other is being sent.
typedef struct {
    u32      maxTags;                       // of each half
    int      numTags;                       // index in `tags` of the next one
    sDmaTag *tags;
    sDmaTag *chain;                         // first tag of this frame
} sDmaList;

// rdr.c: invented names
//
// Unpack functions: `address` is in VU1 data memory, in quadwords; with Tops it counts from the buffer in
// use. Stride3 writes to one quadword out of every three. Masked obeys the mask set by Dma_AddMask.
void     Dma_Init(sDmaList *list, u32 maxTags);
void     Dma_Begin(sDmaList *list, u32 frame);
void     Dma_SendVif1(sDmaList *list);
void     Dma_SendGif(sDmaList *list);
void     Dma_AddCall(sDmaList *list, const void *chain);
void     Dma_AddContinue(sDmaList *list);
void     Dma_AddUnpackV4_32Tops(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackV4_32Stride2Tops(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackV4_32Stride3Tops(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackV4_32Stride3(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackV4_32Stride3MaskedTops(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackV4_32Stride3Masked(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddMask(sDmaList *list, u32 mask);
void     Dma_AddUnpackV4_8Stride3Tops(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackV4_8Stride3(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddUnpackS_8Stride3Masked(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddItopStart(sDmaList *list, u32 itop, u32 program);
void     Dma_AddItopContinue(sDmaList *list, u32 itop);
void     Dma_AddFlush(sDmaList *list);
void     Dma_AddFlushA(sDmaList *list);
void     Dma_AddFlushE(sDmaList *list);
void     Dma_AddMicrocode(sDmaList *list, const void *microcode, u32 base, u32 offset);
sDmaTag *Dma_AddRef(sDmaList *list, const void *data, u32 qwc);
void     Dma_AddUnpackV4_32(sDmaList *list, const void *data, u32 num, u32 address);
void     Dma_AddFlushEDirect(sDmaList *list, const void *packet, u32 qwc);
void     Dma_AddFlushDirect(sDmaList *list, const void *packet, u32 qwc);
void     Dma_AddDirect(sDmaList *list, const void *packet, u32 qwc);
void     Dma_End(sDmaList *list);
void     Dma_AddReturn(sDmaList *list);
void     Dma_AddRowInt(sDmaList *list, int x, int y, int z, int w);
void     Dma_AddRow(sDmaList *list, f32 x, f32 y, f32 z, f32 w);
void     Dma_AddInterrupt(sDmaList *list);
void     Dma_AddGsState(u32 bpt, u32 primType);
void     Rdr_BlockUntilIdle(void);

#endif
