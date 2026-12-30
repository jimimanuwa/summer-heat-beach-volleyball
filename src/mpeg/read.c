// read.c -- callbacks of the MPEG demultiplexer
//
// From the Sony SDK `mpegstr` sample; names are the sample's.

#include "read.h"
#include "libc.h"
#include "mpegdefs.h"
#include "mpegmain.h"
#include "readbuf.h"

#define PCM_HEADER_SIZE     4           // private stream header ahead of the audio data (invented name)

static int copy2area(u8 *pd0, int d0, u8 *pd1, int d1, u8 *ps0, int s0, u8 *ps1, int s1);

/* Takes video data out of the read buffer `data`. Returns 0 if the decoder has no room: the demultiplexer
   will offer the same data again. */
int videoCallback(sceMpeg *mp, sceMpegCbDataStr *str, void *data) {
    ReadBuf *rb = (ReadBuf *)data;
    u8 *ps0 = str->data;
    u8 *ps1 = rb->data;
    int s0 = min(rb->data + rb->size - str->data, str->len);
    int s1 = str->len - s0;
    u8 *pd0;
    u8 *pd1;
    u8 *pd0Unc;
    u8 *pd1Unc;
    int d0, d1;
    int len;

    videoDecBeginPut(&videoDec, &pd0, &d0, &pd1, &d1);
    pd0Unc = (u8 *)UncAddr(pd0);
    pd1Unc = (u8 *)UncAddr(pd1);

    len = copy2area(pd0Unc, d0, pd1Unc, d1, ps0, s0, ps1, s1);

    if (len > 0) {
        if (!videoDecPutTs(&videoDec, str->pts, str->dts, pd0, len)) {
            ErrMessage("pts buffer overflow");
        }
    }

    videoDecEndPut(&videoDec, len);

    return (len > 0) ? 1 : 0;
}

/* Takes PCM audio data out of the read buffer `data`, without its header. Returns 0 if the decoder has no
   room: the demultiplexer will offer the same data again. */
int pcmCallback(sceMpeg *mp, sceMpegCbDataStr *str, void *data) {
    ReadBuf *rb = (ReadBuf *)data;
    u8 *ps0 = str->data;
    u8 *ps1 = rb->data;
    int s0;
    int s1;
    u8 *pd0;
    u8 *pd1;
    int d0, d1;
    int len;
    int ret;

    ps0 = str->data + PCM_HEADER_SIZE;
    if (ps0 >= rb->data + rb->size) {
        ps0 -= rb->size;
    }
    len = str->len - PCM_HEADER_SIZE;

    ps1 = rb->data;
    s0 = min(rb->data + rb->size - ps0, len);
    s1 = len - s0;

    audioDecBeginPut(&audioDec, &pd0, &d0, &pd1, &d1);
    ret = copy2area(pd0, d0, pd1, d1, ps0, s0, ps1, s1);

    audioDecEndPut(&audioDec, ret);

    return (ret > 0) ? 1 : 0;
}

/* Copies two source areas to two destination areas; returns the byte count, or 0 if it does not fit. */
static int copy2area(u8 *pd0, int d0, u8 *pd1, int d1, u8 *ps0, int s0, u8 *ps1, int s1) {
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
