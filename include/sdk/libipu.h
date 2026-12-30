// libipu.h -- Image Processing Unit (Sony SDK names)

#ifndef SDK_LIBIPU_H
#define SDK_LIBIPU_H

#include "common.h"
#include "sdk/eeregs.h"

// IPU and IPU DMA state saved by a stop and used by the restart
typedef struct {
    u32     d4madr;
    u32     d4tadr;
    u32     d4qwc;
    u32     d4chcr;
    u32     d3madr;
    u32     d3qwc;
    u32     d3chcr;
    u32     ipubp;
    u32     ipuctrl;
} sceIpuDmaEnv;

// The names are those that `mpgst_cd` calls (mpegdefs.h). guess: what they do, from the bytes
#define sceIpuIsBusy()      ((int)*IPU_CTRL < 0)
#define sceIpuBCLR(bp)      (*IPU_CMD = (bp))       // empties the input FIFO, and starts at bit `bp`

#endif
