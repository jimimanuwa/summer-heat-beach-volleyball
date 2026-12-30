// vu0.c -- VU0 as a coprocessor: its microcode, its data and what runs it over an array
//
// Function names are invented.

#include "common.h"
#include "vu0.h"
#include "libc.h"
#include "rdr.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"
#include "sync.h"

#define D_STAT_CHANNEL0     0x1

#define BLOCK_QWC           256             // of Vu0_Transform

/* Forgets which microcode is in VU0. */
void Vu0_Reset(void) {
    sRdr *rdr = &g_rdr;

    rdr->vu0Microcode = NULL;
}

/* Loads microcode, a chain that ends by itself, unless it is the one of the last call. */
void Vu0_LoadMicrocode(const void *microcode) {
    sRdr *rdr = &g_rdr;

    if (rdr->vu0Microcode == microcode) {
        return;
    }
    rdr->vu0Microcode = microcode;
    *D0_QWC = 0;
    *D0_TADR = PHYSICAL(microcode);
    *D_STAT = D_STAT_CHANNEL0;
    *D0_CHCR = CHCR_FROM_MEMORY | CHCR_CHAIN | CHCR_SEND_TAG | CHCR_START;
    SYNC_MEMORY();
    while (*D0_CHCR & CHCR_START) { }
}

/*
 * Moves quadwords through the scratchpad in blocks. There are three of them in it at a time: one arrives
 * while the function works on the one before it and the one before that leaves.
 */
void Vu0_TransformBlocks(void *dest, const void *source, u32 qwc, u32 shift,
                         void (*transform)(void *data, int num), u32 blockQwc) {
    int numArriving = MIN(blockQwc, qwc);
    int numReady = 0;
    int numDone = 0;
    int arriving = 0;
    int ready = blockQwc * 16;
    int done = blockQwc * 32;
    int freed;

    while ((*D9_CHCR & CHCR_START) || (*D8_CHCR & CHCR_START)) { }
    *D8_MADR = (u32)dest;
    *D9_MADR = (u32)source;
    while (numArriving || numDone || numReady) {
        if (numArriving && numDone) {
            *D9_SADR = arriving;
            *D9_QWC = numArriving;
            *D8_SADR = done;
            *D8_QWC = numDone >> shift;
            *D8_CHCR = CHCR_START;
            *D9_CHCR = CHCR_FROM_MEMORY | CHCR_START;
            SYNC_MEMORY();
        } else if (numArriving) {
            *D9_SADR = arriving;
            *D9_QWC = numArriving;
            *D9_CHCR = CHCR_FROM_MEMORY | CHCR_START;
            SYNC_MEMORY();
        } else if (numDone) {
            *D8_SADR = done;
            *D8_QWC = numDone >> shift;
            *D8_CHCR = CHCR_START;
            SYNC_MEMORY();
        }
        if (numReady) {
            transform((void *)(ready | SCRATCHPAD), numReady);
        }
        while ((*D9_CHCR & CHCR_START) || (*D8_CHCR & CHCR_START)) { }
        qwc -= numArriving;
        freed = done;
        done = ready;
        numDone = numReady;
        ready = arriving;
        numReady = numArriving;
        arriving = freed;
        numArriving = MIN(blockQwc, qwc);
    }
}

/* What Vu0_TransformBlocks() does, in blocks of 4 KB. */
void Vu0_Transform(void *dest, const void *source, u32 qwc, u32 shift,
                   void (*transform)(void *data, int num)) {
    int numArriving = MIN(BLOCK_QWC, qwc);
    int numReady = 0;
    int numDone = 0;
    int arriving = 0;
    int ready = BLOCK_QWC * 16;
    int done = BLOCK_QWC * 32;
    int freed;

    while ((*D9_CHCR & CHCR_START) || (*D8_CHCR & CHCR_START)) { }
    *D8_MADR = (u32)dest;
    *D9_MADR = (u32)source;
    while (numArriving || numDone || numReady) {
        if (numArriving && numDone) {
            *D9_SADR = arriving;
            *D9_QWC = numArriving;
            *D8_SADR = done;
            *D8_QWC = numDone >> shift;
            *D8_CHCR = CHCR_START;
            *D9_CHCR = CHCR_FROM_MEMORY | CHCR_START;
            SYNC_MEMORY();
        } else if (numArriving) {
            *D9_SADR = arriving;
            *D9_QWC = numArriving;
            *D9_CHCR = CHCR_FROM_MEMORY | CHCR_START;
            SYNC_MEMORY();
        } else if (numDone) {
            *D8_SADR = done;
            *D8_QWC = numDone >> shift;
            *D8_CHCR = CHCR_START;
            SYNC_MEMORY();
        }
        if (numReady) {
            transform((void *)(ready | SCRATCHPAD), numReady);
        }
        while ((*D9_CHCR & CHCR_START) || (*D8_CHCR & CHCR_START)) { }
        qwc -= numArriving;
        freed = done;
        done = ready;
        numDone = numReady;
        ready = arriving;
        numReady = numArriving;
        arriving = freed;
        numArriving = MIN(BLOCK_QWC, qwc);
    }
}

/* Makes a tag that unpacks quadwords from the scratchpad. */
void Vu0_SetUnpack(sDmaTag *tag, const void *data, u32 num, u32 address) {
    sVifCode *code;

    DMA_SET_TAG(tag, DMA_ID_REF, (void *)(PHYSICAL(data) | DMA_IN_SCRATCHPAD), num);
    code = tag->vif;
    VIF_SET_CODE(code, VIF_STCYCL, 0, VIF_CYCLE(4, 4));
    code++;
    VIF_SET_CODE(code, VIF_UNPACK_V4_32, num, address);
}

/* Makes the tag that ends a chain. */
void Vu0_SetEnd(sDmaTag *tag) {
    DMA_SET_TAG(tag, DMA_ID_END, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
}

/* Sends a chain that is in the scratchpad, and waits for it. */
void Vu0_SendChain(sDmaTag *tag) {
    *D0_QWC = 0;
    *D0_TADR = PHYSICAL(tag) | DMA_IN_SCRATCHPAD;
    *D_STAT = D_STAT_CHANNEL0;
    FlushCache(WRITEBACK_DCACHE);
    *D0_CHCR = CHCR_FROM_MEMORY | CHCR_CHAIN | CHCR_SEND_TAG | CHCR_START;
    SYNC_MEMORY();
    while (*D0_CHCR & CHCR_START) { }
}
