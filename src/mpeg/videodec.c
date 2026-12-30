// videodec.c -- video half of the movie player: demultiplexed data in, decoded pictures out
//
// From the Sony SDK `mpegstr` sample; names are the sample's.

#include "videodec.h"
#include "disp.h"
#include "libc.h"
#include "mpegdefs.h"
#include "mpegmain.h"
#include "vobuf.h"

#define SEQ_END_SIZE    4               // bytes of a sequence_end_code (invented name)

static int  decBs0(VideoDec *vd);
static int  mpegError(sceMpeg *mp, sceMpegCbDataError *cberror, void *anyData);
static int  mpegNodata(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData);
static int  mpegStopDMA(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData);
static int  mpegRestartDMA(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData);
static int  mpegTS(sceMpeg *mp, sceMpegCbDataTimeStamp *cbts, void *anyData);
static int  cpy2area(u8 *pd0, int d0, u8 *pd1, int d1, u8 *ps0, int s0, u8 *ps1, int s1);

/* Physical address of `val`, as the DMAC wants it. */
inline void *DmaAddr(void *val) {
    return (void *)((u32)val & UNCMASK);
}

/* Address of `val` in the uncached mirror of main memory. */
inline void *UncAddr(void *val) {
    return (void *)(((u32)val & UNCMASK) | UNCBASE);
}

/* Sets up the decoder and its input buffer on the caller's storage. Always returns 1. */
int videoDecCreate(VideoDec *vd, u8 *mpegWork, int mpegWorkSize, u_long128 *data, u_long128 *tag,
                   int tagSize, TimeStamp *pts, int n_pts) {
    sceMpegCreate(&vd->mpeg, mpegWork, mpegWorkSize);

    sceMpegAddCallback(&vd->mpeg, sceMpegCbError, (sceMpegCallback)mpegError, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbNodata, mpegNodata, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbStopDMA, mpegStopDMA, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbRestartDMA, mpegRestartDMA, NULL);
    sceMpegAddCallback(&vd->mpeg, sceMpegCbTimeStamp, (sceMpegCallback)mpegTS, NULL);

    videoDecReset(vd);

    viBufCreate(&vd->vibuf, data, tag, tagSize, pts, n_pts);
    return 1;
}

/* Frames of each kind (I, P, B) to decode. Nothing calls it. */
void videoDecSetDecodeMode(VideoDec *vd, int ni, int np, int nb) {
    sceMpegSetDecodeMode(&vd->mpeg, ni, np, nb);
}

/* Sets the callback that takes one elementary stream from the demultiplexer. Always returns 1. */
int videoDecSetStream(VideoDec *vd, int strType, int ch, sceMpegCallback cb, void *data) {
    sceMpegAddStrCallback(&vd->mpeg, strType, ch, cb, data);
    return 1;
}

void videoDecBeginPut(VideoDec *vd, u8 **ptr0, int *len0, u8 **ptr1, int *len1) {
    viBufBeginPut(&vd->vibuf, ptr0, len0, ptr1, len1);
}

void videoDecEndPut(VideoDec *vd, int size) {
    viBufEndPut(&vd->vibuf, size);
}

void videoDecReset(VideoDec *vd) {
    vd->state = VD_STATE_NORMAL;
}

/* Always returns 1. */
int videoDecDelete(VideoDec *vd) {
    viBufDelete(&vd->vibuf);
    sceMpegDelete(&vd->mpeg);
    return 1;
}

/* Tells the decoder thread to stop at the next picture. */
void videoDecAbort(VideoDec *vd) {
    vd->state = VD_STATE_ABORT;
}

u32 videoDecGetState(VideoDec *vd) {
    return vd->state;
}

/* Returns the old state. */
u32 videoDecSetState(VideoDec *vd, u32 state) {
    u32 old = vd->state;

    vd->state = state;
    return old;
}

/* Queues the time stamps of the `len` bytes at `start`; returns 0 if there is no room. NOTE: always in the
   buffer of videoDec, whatever `vd` is. */
int videoDecPutTs(VideoDec *vd, s64 pts_val, s64 dts_val, u8 *start, int len) {
    TimeStamp ts;

    ts.pts = pts_val;
    ts.dts = dts_val;
    ts.pos = start - (u8 *)vd->vibuf.data;
    ts.len = len;

    return viBufPutTs(&videoDec.vibuf, &ts);
}

/* Bytes waiting to be decoded. */
int videoDecInputCount(VideoDec *vd) {
    return viBufCount(&vd->vibuf);
}

/* Free bytes in the input buffer. Nothing calls it. */
int videoDecInputSpaceCount(VideoDec *vd) {
    u8 *ptr0;
    u8 *ptr1;
    int len0, len1;

    videoDecBeginPut(vd, &ptr0, &len0, &ptr1, &len1);
    return len0 + len1;
}

/* Closes the stream with a sequence end code; returns 0 if there is no room for it yet. */
int videoDecFlush(VideoDec *vd) {
    u8 *pd0;
    u8 *pd1;
    u8 *pd0Unc;
    u8 *pd1Unc;
    u8 seq_end_code[SEQ_END_SIZE] = { 0x00, 0x00, 0x01, 0xb7 };
    int d0, d1;
    int len;

    videoDecBeginPut(vd, &pd0, &d0, &pd1, &d1);

    if (d0 + d1 < SEQ_END_SIZE) {
        return 0;
    }

    pd0Unc = (u8 *)UncAddr(pd0);
    pd1Unc = (u8 *)UncAddr(pd1);

    len = cpy2area(pd0Unc, d0, pd1Unc, d1, seq_end_code, SEQ_END_SIZE, NULL, 0);

    videoDecEndPut(&videoDec, len);         // NOTE: not vd

    viBufFlush(&vd->vibuf);

    if (vd->state == VD_STATE_NORMAL) {
        vd->state = VD_STATE_FLUSH;
    }
    return 1;
}

/* True once everything has been decoded: no data left, and no picture that the decoder still holds. The last
   ones may not have been shown yet. */
int videoDecIsFlushed(VideoDec *vd) {
    return videoDecInputCount(vd) == 0 && sceMpegIsRefBuffEmpty(&vd->mpeg);
}

/* Decoder thread: decodes the stream, waits for the last pictures to be shown, and reports the end. */
void videoDecMain(VideoDec *vd) {
    viBufReset(&vd->vibuf);
    voBufReset(&voBuf);

    decBs0(vd);

    while (voBuf.count)
        ;

    videoDecSetState(vd, VD_STATE_END);
}

/* Decodes the stream into the picture queue; returns -1 if the decoder was told to stop, 1 otherwise. */
static int decBs0(VideoDec *vd) {
    VoData *voData;
    sceIpuRGB32 *rgb32;
    int ret;
    int status = 1;
    sceMpeg *mp = &vd->mpeg;

    while (!sceMpegIsEnd(&vd->mpeg)) {
        if (videoDecGetState(vd) == VD_STATE_ABORT) {
            status = -1;
            break;
        }

        while (!(voData = voBufGetData(&voBuf))) {
            switchThread();
        }
        rgb32 = (sceIpuRGB32 *)voData->v;

        ret = sceMpegGetPicture(mp, rgb32, MAX_WIDTH / 16 * MAX_HEIGHT / 16);
        if (ret < 0) {
            ErrMessage("sceMpegGetPicture() decode error");
        }

        if (mp->frameCount == 0) {
            // The size is known now: build the packets that send each picture to the GS.
            int i;
            int image_w, image_h;

            image_w = mp->width;
            image_h = mp->height;

            for (i = 0; i < voBuf.size; i++) {
                setImageTag(voBuf.tag[i].v[0], voBuf.data[i].v, 0, image_w, image_h);
                setImageTag(voBuf.tag[i].v[1], voBuf.data[i].v, 1, image_w, image_h);
            }
        }

        voBufIncCount(&voBuf);

        switchThread();
    }

    sceMpegReset(mp);

    return status;
}

/* Callback: the decoder found an error in the stream. */
static int mpegError(sceMpeg *mp, sceMpegCbDataError *cberror, void *anyData) {
    printf("%s\n", cberror->errMessage);
    return 1;
}

/* Callback: the IPU has run out of data. */
static int mpegNodata(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData) {
    switchThread();
    viBufAddDMA(&videoDec.vibuf);
    return 1;
}

/* Callback: the decoder needs the IPU DMA stopped. */
static int mpegStopDMA(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData) {
    viBufStopDMA(&videoDec.vibuf);
    return 1;
}

/* Callback: the IPU DMA can go on. */
static int mpegRestartDMA(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData) {
    viBufRestartDMA(&videoDec.vibuf);
    return 1;
}

/* Callback: the decoder wants the time stamps of the picture it starts. */
static int mpegTS(sceMpeg *mp, sceMpegCbDataTimeStamp *cbts, void *anyData) {
    TimeStamp ts;

    viBufGetTs(&videoDec.vibuf, &ts);
    cbts->pts = ts.pts;
    cbts->dts = ts.dts;
    return 1;
}

/* Copies two source areas to two destination areas; returns the byte count, or 0 if it does not fit. */
static int cpy2area(u8 *pd0, int d0, u8 *pd1, int d1, u8 *ps0, int s0, u8 *ps1, int s1) {
    if (d0 + d1 < s0 + s1) {
        return 0;
    }

    if (s0 >= d0) {
        memcpy(pd0, ps0, d0);
        memcpy(pd1, ps0 + d0, s0 - d0);
        memcpy(pd1 + s0 - d0, ps1, s1);
    } else {
        if (s1 >= d0 - s0) {
            memcpy(pd0, ps0, s0);
            memcpy(pd0 + s0, ps1, d0 - s0);
            memcpy(pd1, ps1 + d0 - s0, s1 - (d0 - s0));
        } else {
            memcpy(pd0, ps0, s0);
            memcpy(pd0 + s0, ps1, s1);
        }
    }
    return s0 + s1;
}
