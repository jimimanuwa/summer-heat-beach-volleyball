// libmpeg.h -- MPEG-2 decoder (Sony SDK names)

#ifndef SDK_LIBMPEG_H
#define SDK_LIBMPEG_H

#include "sdk/eetypes.h"

// Work area of sceMpegCreate. The official expression is not at hand; this one gives the game's 0x152f68.
#define SCE_MPEG_BUFFER_SIZE(w, h)  ((w) * (h) * 9 / 2 + 5992)

typedef enum {
    sceMpegCbError,
    sceMpegCbNodata,
    sceMpegCbStopDMA,
    sceMpegCbRestartDMA,
    sceMpegCbBackground,
    sceMpegCbTimeStamp,
    sceMpegCbStr
} sceMpegCbType;

typedef enum {
    sceMpegStrM2V,
    sceMpegStrIPU,
    sceMpegStrPCM,
    sceMpegStrADPCM,
    sceMpegStrDATA
} sceMpegStrType;

typedef struct {
    int     width;
    int     height;
    int     frameCount;
    s64     pts;
    s64     dts;
    u64     flags;
    s64     pts2nd;
    s64     dts2nd;
    u64     flags2nd;
    void   *sys;
} sceMpeg;

typedef struct {
    sceMpegCbType   type;
    char           *errMessage;
} sceMpegCbDataError;

typedef struct {
    sceMpegCbType   type;
    s64             pts;
    s64             dts;
} sceMpegCbDataTimeStamp;

typedef struct {
    sceMpegCbType   type;
    u8             *header;
    u8             *data;
    u32             len;
    s64             pts;
    s64             dts;
} sceMpegCbDataStr;

typedef union {
    sceMpegCbType           type;
    sceMpegCbDataError      error;
    sceMpegCbDataTimeStamp  ts;
    sceMpegCbDataStr        str;
} sceMpegCbData;

typedef struct {
    u8      c[16 * 16 * 4];
} sceIpuRGB32;                  // one decoded macroblock

typedef int (*sceMpegCallback)(sceMpeg *mp, sceMpegCbData *cbdata, void *anyData);

int sceMpegInit(void);
int sceMpegCreate(sceMpeg *mp, u8 *workArea, int workAreaSize);
int sceMpegDelete(sceMpeg *mp);
int sceMpegReset(sceMpeg *mp);
int sceMpegAddCallback(sceMpeg *mp, sceMpegCbType type, sceMpegCallback callback, void *anyData);
int sceMpegAddStrCallback(sceMpeg *mp, sceMpegStrType type, int channel, sceMpegCallback callback,
                          void *anyData);
int sceMpegGetPicture(sceMpeg *mp, sceIpuRGB32 *rgb32, int mbCount);
int sceMpegDemuxPssRing(sceMpeg *mp, u8 *pss, int size, u8 *bufTop, int bufSize);
int sceMpegIsEnd(sceMpeg *mp);
int sceMpegIsRefBuffEmpty(sceMpeg *mp);
int sceMpegSetDecodeMode(sceMpeg *mp, int ni, int np, int nb);

#endif
