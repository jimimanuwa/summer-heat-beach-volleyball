// mpegdefs.h -- constants shared by the movie player units (defs.h of the Sony SDK sample)
//
// The movie player units keep the names of the `mpegstr` sample. They were checked against `mpgst_cd`, a
// variant of it in SDK 2.4.2 that reads the disc; the game was built from another version. Each unit says
// which names are not in `mpgst_cd`. Functions that are `int` there and return nothing are `void` here.

#ifndef MPEGDEFS_H
#define MPEGDEFS_H

#include "common.h"

#define MAX_WIDTH       640
#define MAX_HEIGHT      480

// Quadwords that send a picture to the GS: 6 per macroblock, plus the fixed part
#define N_LDTAGS        (MAX_WIDTH / 16 * MAX_HEIGHT / 16 * 6 + 10)
#define TS_NONE         (-1)            // no time stamp

#define UNCMASK         0x0fffffff      // strips the segment bits: physical address, as the DMAC wants it
#define UNCBASE         0x20000000      // uncached mirror of main memory

#define bound(val, x)   ((((val) + (x) - 1) / (x)) * (x))   // `val` rounded up to a multiple of `x`
#define min(x, y)       (((x) > (y)) ? (y) : (x))
#define max(x, y)       (((x) < (y)) ? (y) : (x))

// In `mpgst_cd` it is a function, and prints another text.
#define ErrMessage(message)     printf("[MpegStr Error] " message "\n")

// Inline copies; the callable ones are in videodec.c.
extern inline void *DmaAddr(void *val) {
    return (void *)((u32)val & UNCMASK);
}

extern inline void *UncAddr(void *val) {
    return (void *)(((u32)val & UNCMASK) | UNCBASE);
}

#endif
