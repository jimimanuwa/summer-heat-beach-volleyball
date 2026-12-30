// vibuf.h -- ring buffer of MPEG video data, fed to the IPU by DMA channel 4

#ifndef VIBUF_H
#define VIBUF_H

#include "sdk/eetypes.h"
#include "sdk/libipu.h"

#define VIBUF_ELM_SIZE  2048                // bytes per DMA tag
#define VIBUF_SIZE      256                 // elements
#define VIBUF_TS_SIZE   (VIBUF_SIZE * 2)    // time stamps

typedef struct {
    s64     pts;                            // < 0: none
    s64     dts;                            // < 0: none
    int     pos;                            // offset in the ring of the data it belongs to
    int     len;                            // bytes not consumed yet
} TimeStamp;

typedef struct {
    u_long128      *data;
    u_long128      *tag;                    // uncached; one more than `n`, to close the chain
    int             n;                      // elements in the ring
    int             dmaStart;               // first element the DMA still owns
    int             dmaN;                   // elements the DMA owns
    int             readBytes;              // bytes put after them, not handed over yet
    int             buffSize;
    sceIpuDmaEnv    env;
    int             sema;
    int             isActive;               // FALSE between viBufStopDMA and viBufRestartDMA
    s64             totalBytes;
    TimeStamp      *ts;
    int             n_ts;
    int             count_ts;
    int             wt_ts;                  // next time stamp to write
} ViBuf;

int  viBufCreate(ViBuf *f, u_long128 *data, u_long128 *tag, int size, TimeStamp *ts, int n_ts);
int  viBufReset(ViBuf *f);
void viBufBeginPut(ViBuf *f, u8 **ptr0, int *len0, u8 **ptr1, int *len1);
void viBufEndPut(ViBuf *f, int size);
int  viBufAddDMA(ViBuf *f);
int  viBufStopDMA(ViBuf *f);
int  viBufRestartDMA(ViBuf *f);
int  viBufDelete(ViBuf *f);
int  viBufIsActive(ViBuf *f);
int  viBufCount(ViBuf *f);
void viBufFlush(ViBuf *f);
int  viBufModifyPts(ViBuf *f, TimeStamp *new_ts);
int  viBufPutTs(ViBuf *f, TimeStamp *ts);
int  viBufGetTs(ViBuf *f, TimeStamp *ts);

void setD3_CHCR(u32 val);
void setD4_CHCR(u32 val);

#endif
