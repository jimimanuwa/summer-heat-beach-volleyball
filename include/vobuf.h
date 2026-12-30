// vobuf.h -- queue of decoded pictures between the decoder thread and the display interrupts

#ifndef VOBUF_H
#define VOBUF_H

#include "mpegdefs.h"

#define N_VOBUF         2

enum {
    VOBUF_STATUS_,                          // empty
    VOBUF_STATUS_TOPDONE,                   // top field shown, bottom field pending
    VOBUF_STATUS_FULL
};

typedef struct {
    u8      v[MAX_WIDTH * MAX_HEIGHT * 4];  // RGBA32, macroblock by macroblock
} VoData;

typedef struct {
    int     status;                         // VOBUF_STATUS_*
    int     dummy[15];                      // so that `v` starts on a cache line
    u32     v[2][bound((N_LDTAGS + 100) * 4, 64)];      // GIF packets: one per field
} VoTag;

typedef struct {
    VoData         *data;
    VoTag          *tag;
    // `write` is the next picture to decode into; `count` is how many wait to be shown
    volatile int    write;                  // volatile: read by the vblank interrupt
    volatile int    count;                  // volatile: decremented by the end-of-transfer interrupt
    int             size;
} VoBuf;

void    voBufCreate(VoBuf *f, VoData *data, VoTag *tag, int size);
void    voBufDelete(VoBuf *f);
void    voBufReset(VoBuf *f);
int     voBufIsFull(VoBuf *f);
void    voBufIncCount(VoBuf *f);
VoData *voBufGetData(VoBuf *f);
int     voBufIsEmpty(VoBuf *f);
VoTag  *voBufGetTag(VoBuf *f);
void    voBufDecCount(VoBuf *f);

#endif
