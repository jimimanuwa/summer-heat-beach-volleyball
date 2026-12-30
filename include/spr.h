// spr.h -- copies to and from the scratchpad, by its two DMA channels: 9 fills it, 8 empties it

#ifndef SPR_H
#define SPR_H

#include "common.h"
#include "dma.h"
#include "sync.h"
#include "sdk/eeregs.h"

// Start copying `qwc` quadwords. `address` counts from the start of the scratchpad: 0 is SCRATCHPAD
#define SPR_COPY_TO(address, data, qwc) { \
    *D9_MADR = (u32)(data); \
    *D9_SADR = (address); \
    *D9_QWC = (qwc); \
    *D9_CHCR = CHCR_FROM_MEMORY | CHCR_START; \
    SYNC_MEMORY(); \
}

#define SPR_COPY_FROM(address, data, qwc) { \
    *D8_MADR = (u32)(data); \
    *D8_SADR = (address); \
    *D8_QWC = (qwc); \
    *D8_CHCR = CHCR_START; \
    SYNC_MEMORY(); \
}

// Wait until the copies end. BUG: the last one only waits while both channels are busy.
#define SPR_WAIT_TO()       while (*D9_CHCR & CHCR_START)
#define SPR_WAIT_FROM()     while (*D8_CHCR & CHCR_START)
#define SPR_WAIT_ANY()      while ((*D8_CHCR & CHCR_START) && (*D9_CHCR & CHCR_START))

#endif
