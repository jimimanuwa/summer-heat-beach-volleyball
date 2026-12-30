// videodec.h -- video half of the movie player: demultiplexed data in, decoded pictures out

#ifndef VIDEODEC_H
#define VIDEODEC_H

#include "sdk/libmpeg.h"
#include "vibuf.h"

enum {
    VD_STATE_NORMAL,
    VD_STATE_ABORT,
    VD_STATE_FLUSH,
    VD_STATE_END
};

typedef struct {
    sceMpeg mpeg;
    ViBuf   vibuf;
    u32     state;                          // VD_STATE_*
    int     sema;                           // not used
    int     hid_endimage;                   // interrupt handler ids
    int     hid_vblank;
} VideoDec;

int  videoDecCreate(VideoDec *vd, u8 *mpegWork, int mpegWorkSize, u_long128 *data, u_long128 *tag,
                    int tagSize, TimeStamp *pts, int n_pts);
void videoDecSetDecodeMode(VideoDec *vd, int ni, int np, int nb);
int  videoDecSetStream(VideoDec *vd, int strType, int ch, sceMpegCallback cb, void *data);
void videoDecBeginPut(VideoDec *vd, u8 **ptr0, int *len0, u8 **ptr1, int *len1);
void videoDecEndPut(VideoDec *vd, int size);
void videoDecReset(VideoDec *vd);
int  videoDecDelete(VideoDec *vd);
void videoDecAbort(VideoDec *vd);
u32  videoDecGetState(VideoDec *vd);
u32  videoDecSetState(VideoDec *vd, u32 state);
int  videoDecPutTs(VideoDec *vd, s64 pts_val, s64 dts_val, u8 *start, int len);
int  videoDecInputCount(VideoDec *vd);
int  videoDecInputSpaceCount(VideoDec *vd);
int  videoDecFlush(VideoDec *vd);
int  videoDecIsFlushed(VideoDec *vd);
void videoDecMain(VideoDec *vd);

#endif
