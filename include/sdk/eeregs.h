// eeregs.h -- memory-mapped EE registers (Sony SDK names)

#ifndef EEREGS_H
#define EEREGS_H

#include "common.h"

// volatile: every object here is a memory-mapped device register.

#define T1_COUNT    ((volatile u32 *)0x10000800)
#define T1_MODE     ((volatile u32 *)0x10000810)

#define IPU_CMD     ((volatile u32 *)0x10002000)
#define IPU_CTRL    ((volatile u32 *)0x10002010)
#define IPU_BP      ((volatile u32 *)0x10002020)

#define GIF_MODE    ((volatile u32 *)0x10003010)
#define VIF1_FBRST  ((volatile u32 *)0x10003c10)

#define D0_CHCR     ((volatile u32 *)0x10008000)    // DMA channel 0: VIF0
#define D0_QWC      ((volatile u32 *)0x10008020)
#define D0_TADR     ((volatile u32 *)0x10008030)
#define D1_CHCR     ((volatile u32 *)0x10009000)    // DMA channel 1: VIF1
#define D1_QWC      ((volatile u32 *)0x10009020)
#define D1_TADR     ((volatile u32 *)0x10009030)
#define D2_CHCR     ((volatile u32 *)0x1000a000)    // DMA channel 2: GIF
#define D2_MADR     ((volatile u32 *)0x1000a010)
#define D2_QWC      ((volatile u32 *)0x1000a020)
#define D2_TADR     ((volatile u32 *)0x1000a030)
#define D3_CHCR     ((volatile u32 *)0x1000b000)    // DMA channel 3: from the IPU
#define D3_MADR     ((volatile u32 *)0x1000b010)
#define D3_QWC      ((volatile u32 *)0x1000b020)
#define D4_CHCR     ((volatile u32 *)0x1000b400)    // DMA channel 4: to the IPU
#define D4_MADR     ((volatile u32 *)0x1000b410)
#define D4_QWC      ((volatile u32 *)0x1000b420)
#define D4_TADR     ((volatile u32 *)0x1000b430)

#define D8_CHCR     ((volatile u32 *)0x1000d000)    // DMA channel 8: from the scratchpad
#define D8_MADR     ((volatile u32 *)0x1000d010)
#define D8_QWC      ((volatile u32 *)0x1000d020)
#define D8_SADR     ((volatile u32 *)0x1000d080)
#define D9_CHCR     ((volatile u32 *)0x1000d400)    // DMA channel 9: to the scratchpad
#define D9_MADR     ((volatile u32 *)0x1000d410)
#define D9_QWC      ((volatile u32 *)0x1000d420)
#define D9_SADR     ((volatile u32 *)0x1000d480)

#define D_CTRL      ((volatile u32 *)0x1000e000)
#define D_STAT      ((volatile u32 *)0x1000e010)
#define D_ENABLER   ((volatile u32 *)0x1000f520)
#define D_ENABLEW   ((volatile u32 *)0x1000f590)

#define GS_BGCOLOR  ((volatile u64 *)0x120000e0)
#define GS_CSR      ((volatile u64 *)0x12001000)

#endif
