// vibuf.c -- ring buffer of MPEG video data, fed to the IPU by DMA channel 4
//
// From the Sony SDK `mpegstr` sample; names are the sample's.
//
// The buffer is cut into elements of VIBUF_ELM_SIZE bytes with one DMA tag each. `tag[n]` closes the chain by
// jumping back to `tag[0]`. Elements go from the demultiplexer to the DMA in order: dmaStart, dmaN and
// readBytes say how far each side is.

#include "libc.h"
#include "mpegdefs.h"
#include "vibuf.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"

#define DMA_ID_REFE     0
#define DMA_ID_NEXT     2
#define DMA_ID_REF      3

#define CHCR_STOP       5               // chain mode, from memory, STR clear (invented name)
#define CHCR_STR        0x100           // CHCR_START of dma.h, which has other DMA_ID_... (invented name)
#define CHCR_TAG_SHIFT  28              // the tag id the channel read last (invented name)
#define CHCR_TAG_ID     0xf0000000      // invented name

#define D_ENABLE_SUSPEND    0x10000     // D_ENABLEW.CPND (invented name)

#define IPU_CTRL_OFC    0x000000f0      // quadwords waiting in the output FIFO (invented name)

// Elements that stay free (guess: viBufRestartDMA may take back the one before the DMA's)
#define REST            2

#define TAG_ADDR(i)     ((u32)DmaAddr(f->tag + (i)))
#define DATA_ADDR(i)    ((u32)f->data + VIBUF_ELM_SIZE * (i))
#define WRAP_ADDR(addr) ((u32)f->data + ((u32)(addr) - (u32)f->data) % (VIBUF_ELM_SIZE * f->n))

// True if element `i` is one of the `len` from `start`, in a ring of `n`.
#define IsInRegion(i, start, len, n) \
    (0 <= ((i) + (n) - (start)) % (n) && ((i) + (n) - (start)) % (n) < (len))

// Where the free part of the buffer starts, and its size, before the bytes not handed over yet
#define FS(f)           (((f)->dmaStart + (f)->dmaN) * VIBUF_ELM_SIZE)
#define FN(f)           (((f)->n - REST - (f)->dmaN) * VIBUF_ELM_SIZE)

typedef union {
    u_long128   q;
    u64         l[2];
    u32         i[4];
    u16         s[8];
    u8          c[16];
} QWORD;

/* True if `tgt` is in the `len` bytes from `pos`, in a ring of `size` bytes. */
inline int IsPtsInRegion(int tgt, int pos, int len, int size) {
    int tgt1 = (tgt + size - pos) % size;

    return tgt1 < len;
}

/* Element a channel 4 address is in. On the tag that closes the chain the channel points after that tag;
   element 0 is next. */
static int getFIFOindex(ViBuf *f, void *addr) {
    if (addr == DmaAddr(f->tag + (f->n + 1))) {
        return 0;
    } else {
        return ((u32)addr - (u32)f->data) / VIBUF_ELM_SIZE;
    }
}

/* Writes D3_CHCR with every DMA channel suspended. */
void setD3_CHCR(u32 val) {
    DI();
    *D_ENABLEW = *D_ENABLER | D_ENABLE_SUSPEND;
    *D3_CHCR = val;
    *D_ENABLEW = *D_ENABLER & ~D_ENABLE_SUSPEND;
    EI();
}

/* Writes D4_CHCR with every DMA channel suspended. */
void setD4_CHCR(u32 val) {
    DI();
    *D_ENABLEW = *D_ENABLER | D_ENABLE_SUSPEND;
    *D4_CHCR = val;
    *D_ENABLEW = *D_ENABLER & ~D_ENABLE_SUSPEND;
    EI();
}

/* Writes a source chain DMA tag. */
static void scTag2(QWORD *q, void *addr, u32 id, u32 qwc) {
    q->l[0] = (u64)(u32)addr << 32 | (u64)id << 28 | (u64)qwc;
}

/* Starts an empty buffer of `size` elements on the caller's storage. Always returns TRUE. */
int viBufCreate(ViBuf *f, u_long128 *data, u_long128 *tag, int size, TimeStamp *ts, int n_ts) {
    struct SemaParam param;

    f->data = data;
    f->tag = (u_long128 *)UncAddr(tag);
    f->n = size;
    f->buffSize = size * VIBUF_ELM_SIZE;
    f->ts = ts;
    f->n_ts = n_ts;

    param.initCount = 1;
    param.maxCount = 1;
    f->sema = CreateSema(&param);

    viBufReset(f);

    f->totalBytes = 0;
    return TRUE;
}

/* Empties the buffer and rebuilds the DMA chain. Always returns TRUE. */
int viBufReset(ViBuf *f) {
    int i;

    f->dmaStart = 0;
    f->dmaN = 0;
    f->readBytes = 0;
    f->isActive = TRUE;
    f->count_ts = 0;
    f->wt_ts = 0;

    for (i = 0; i < f->n_ts; i++) {
        f->ts[i].pts = TS_NONE;
        f->ts[i].dts = TS_NONE;
        f->ts[i].pos = 0;
        f->ts[i].len = 0;
    }

    for (i = 0; i < f->n; i++) {
        scTag2((QWORD *)(f->tag + i), DmaAddr((u8 *)f->data + VIBUF_ELM_SIZE * i), DMA_ID_REF,
               VIBUF_ELM_SIZE / 16);
    }
    scTag2((QWORD *)(f->tag + i), DmaAddr(f->tag), DMA_ID_NEXT, 0);

    *D4_QWC = 0;
    *D4_MADR = (u32)DmaAddr(f->data);
    *D4_TADR = (u32)DmaAddr(f->tag);
    setD4_CHCR(CHCR_STOP);

    return TRUE;
}

/* Returns the free part of the buffer, as up to two areas. */
void viBufBeginPut(ViBuf *f, u8 **ptr0, int *len0, u8 **ptr1, int *len1) {
    int es;
    int en;
    int fs;
    int fn;

    WaitSema(f->sema);

    fs = FS(f);
    fn = FN(f);

    es = (fs + f->readBytes) % f->buffSize;
    en = fn - f->readBytes;

    if (f->buffSize - es >= en) {
        *ptr0 = (u8 *)f->data + es;
        *len0 = en;
        *ptr1 = NULL;
        *len1 = 0;
    } else {
        *ptr0 = (u8 *)f->data + es;
        *len0 = f->buffSize - es;
        *ptr1 = (u8 *)f->data;
        *len1 = en - (f->buffSize - es);
    }

    SignalSema(f->sema);
}

/* Commits `size` bytes written to the areas of viBufBeginPut. */
void viBufEndPut(ViBuf *f, int size) {
    WaitSema(f->sema);

    f->readBytes += size;
    f->totalBytes += size;

    SignalSema(f->sema);
}

/* Hands the complete elements over to the DMA. Returns FALSE if the DMA is stopped. */
int viBufAddDMA(ViBuf *f) {
    int i;
    int index;
    int id;
    int last;
    u32 d4chcr;
    int isNewData = 0;
    int consume;
    int read_start;
    int read_n;

    WaitSema(f->sema);

    if (!f->isActive) {
        ErrMessage("DMA ADD not active");
        SignalSema(f->sema);
        return FALSE;
    }

    setD4_CHCR(CHCR_STOP);
    d4chcr = *D4_CHCR;

    // Drop the elements the DMA is done with.
    index = getFIFOindex(f, (void *)*D4_MADR);
    consume = (index + f->n - f->dmaStart) % f->n;
    f->dmaStart = (f->dmaStart + consume) % f->n;
    f->dmaN -= consume;

    read_start = (f->dmaStart + f->dmaN) % f->n;
    read_n = f->readBytes / VIBUF_ELM_SIZE;
    f->readBytes %= VIBUF_ELM_SIZE;

    // The chain no longer ends at the element before the new ones.
    if (read_n > 0) {
        last = (f->dmaStart + f->dmaN - 1 + f->n) % f->n;
        scTag2((QWORD *)(f->tag + last), (u8 *)f->data + VIBUF_ELM_SIZE * last, DMA_ID_REF,
               VIBUF_ELM_SIZE / 16);
        isNewData = 1;
    }

    index = read_start;
    for (i = 0; i < read_n; i++) {
        id = (i == read_n - 1) ? DMA_ID_REFE : DMA_ID_REF;
        scTag2((QWORD *)(f->tag + index), (u8 *)f->data + VIBUF_ELM_SIZE * index, id, VIBUF_ELM_SIZE / 16);
        index = (index + 1) % f->n;
    }
    f->dmaN += read_n;

    if (f->dmaN) {
        if (isNewData) {
            d4chcr = (d4chcr & ~CHCR_TAG_ID) | (DMA_ID_REF << CHCR_TAG_SHIFT);
        }
        setD4_CHCR(d4chcr | CHCR_STR);
    }

    SignalSema(f->sema);
    return TRUE;
}

/* Stops the DMA to and from the IPU and saves its state. Always returns TRUE. */
int viBufStopDMA(ViBuf *f) {
    WaitSema(f->sema);

    f->isActive = FALSE;

    setD4_CHCR(CHCR_STOP);
    f->env.d4madr = *D4_MADR;
    f->env.d4tadr = *D4_TADR;
    f->env.d4qwc = *D4_QWC;
    f->env.d4chcr = *D4_CHCR;

    while (*IPU_CTRL & IPU_CTRL_OFC)
        ;
    setD3_CHCR(0);
    f->env.d3madr = *D3_MADR;
    f->env.d3qwc = *D3_QWC;
    f->env.d3chcr = *D3_CHCR;

    f->env.ipubp = *IPU_BP;
    f->env.ipuctrl = *IPU_CTRL;

    SignalSema(f->sema);
    return TRUE;
}

/* Restarts the DMA to the IPU where viBufStopDMA left it. What the IPU had taken into its FIFO but not read
   yet is sent again: the DMA state is moved back by that much. Always returns TRUE. */
int viBufRestartDMA(ViBuf *f) {
    int bp;
    int fp;
    int ifc;
    u32 d4madr_next;
    u32 d4qwc_next;
    u32 d4tadr_next;
    u32 d4chcr_next;
    int index;
    int index_next;
    int id;

    WaitSema(f->sema);

    bp = f->env.ipubp & 0x7f;
    fp = (f->env.ipubp >> 16) & 0x3;        // quadwords in the IPU itself
    ifc = (f->env.ipubp >> 8) & 0xf;        // quadwords in its input FIFO
    d4madr_next = f->env.d4madr - ((fp + ifc) << 4);
    d4qwc_next = f->env.d4qwc + (fp + ifc);
    d4tadr_next = f->env.d4tadr;
    d4chcr_next = f->env.d4chcr | CHCR_STR;

    if (d4madr_next < (u32)f->data) {
        // Back past the start of the ring: the rest is at the end of the last element.
        d4qwc_next = (DATA_ADDR(0) - d4madr_next) >> 4;
        d4madr_next += f->n * VIBUF_ELM_SIZE;
        d4tadr_next = TAG_ADDR(0);
        // NOTE: the second test never holds: from the end of the ring it does not go back past the start.
        id = (f->env.d4madr == DATA_ADDR(0) || f->env.d4madr == DATA_ADDR(f->n)) ? DMA_ID_REFE : DMA_ID_REF;
        d4chcr_next = (f->env.d4chcr & ~CHCR_TAG_ID) | (id << CHCR_TAG_SHIFT) | CHCR_STR;

        // NOTE: this looks for element 0, and not for the one gone back to, as the other branch does.
        if (!IsInRegion(0, f->dmaStart, f->dmaN, f->n)) {
            f->dmaStart = f->n - 1;
            f->dmaN++;
        }
    } else if ((index = getFIFOindex(f, (void *)f->env.d4madr))
               != (index_next = getFIFOindex(f, (void *)d4madr_next))) {
        // Back into the element before.
        d4tadr_next = TAG_ADDR(index);
        d4qwc_next = (DATA_ADDR(index) - d4madr_next) >> 4;
        id = (WRAP_ADDR(f->env.d4madr) == DATA_ADDR((f->dmaStart + f->dmaN) % f->n))
            ? DMA_ID_REFE : DMA_ID_REF;
        d4chcr_next = (f->env.d4chcr & ~CHCR_TAG_ID) | (id << CHCR_TAG_SHIFT) | CHCR_STR;

        if (!IsInRegion(index_next, f->dmaStart, f->dmaN, f->n)) {
            f->dmaStart = index_next;
            f->dmaN++;
        }
    }

    if (f->env.d3madr && f->env.d3qwc) {
        *D3_MADR = f->env.d3madr;
        *D3_QWC = f->env.d3qwc;
        setD3_CHCR(f->env.d3chcr | CHCR_STR);
    }

    if (f->dmaN) {
        while (sceIpuIsBusy())
            ;
        sceIpuBCLR(bp);
        while (sceIpuIsBusy())
            ;
    }

    *D4_MADR = d4madr_next;
    *D4_TADR = d4tadr_next;
    *D4_QWC = d4qwc_next;
    if (f->dmaN) {
        setD4_CHCR(d4chcr_next);
    }
    *IPU_CTRL = f->env.ipuctrl;

    f->isActive = TRUE;

    SignalSema(f->sema);
    return TRUE;
}

/* Stops the DMA and deletes the semaphore; the storage belongs to the caller. Always returns TRUE. */
int viBufDelete(ViBuf *f) {
    setD4_CHCR(CHCR_STOP);
    *D4_QWC = 0;
    *D4_MADR = 0;
    *D4_TADR = 0;

    DeleteSema(f->sema);
    return TRUE;
}

/* Returns FALSE from viBufStopDMA to viBufRestartDMA, and TRUE otherwise. Nothing calls it. */
int viBufIsActive(ViBuf *f) {
    int ret;

    WaitSema(f->sema);
    ret = f->isActive;
    SignalSema(f->sema);
    return ret;
}

/* Bytes waiting in the buffer. */
int viBufCount(ViBuf *f) {
    int ret;

    WaitSema(f->sema);
    ret = f->dmaN * VIBUF_ELM_SIZE + f->readBytes;
    SignalSema(f->sema);
    return ret;
}

/* Pads the data to a whole element, so that viBufAddDMA sends all of it. */
void viBufFlush(ViBuf *f) {
    WaitSema(f->sema);
    f->readBytes = bound(f->readBytes, VIBUF_ELM_SIZE);
    SignalSema(f->sema);
}


/* Takes the part of the ring `new_ts` covers away from the oldest time stamps, and drops those left with
   nothing. Always returns 0. */
int viBufModifyPts(ViBuf *f, TimeStamp *new_ts) {
    TimeStamp *ts;
    int rd = (f->wt_ts - f->count_ts + f->n_ts) % f->n_ts;
    int datasize = VIBUF_ELM_SIZE * f->n;
    int loop = 1;

    if (f->count_ts > 0) {
        while (loop) {
            ts = f->ts + rd;

            if (ts->len == 0 || new_ts->len == 0) {
                break;
            }

            if (IsPtsInRegion(ts->pos, new_ts->pos, new_ts->len, datasize)) {
                int len = min(new_ts->pos + new_ts->len - ts->pos, ts->len);

                ts->pos = (ts->pos + len) % datasize;
                ts->len -= len;

                if (ts->len == 0) {
                    if (ts->pts >= 0) {
                        ts->pts = TS_NONE;
                        ts->dts = TS_NONE;
                        ts->pos = 0;
                        ts->len = 0;
                    }
                    f->count_ts = max(f->count_ts - 1, 0);
                }
            } else {
                loop = 0;
            }
            rd = (rd + 1) % f->n_ts;
        }
    }
    return 0;
}

/* Queues a time stamp; returns 0 if there is no room. One without a pts or dts is not kept. */
int viBufPutTs(ViBuf *f, TimeStamp *ts) {
    int ret = 0;

    WaitSema(f->sema);

    if (f->count_ts < f->n_ts) {
        viBufModifyPts(f, ts);

        if (ts->pts >= 0 || ts->dts >= 0) {
            f->ts[f->wt_ts].pts = ts->pts;
            f->ts[f->wt_ts].dts = ts->dts;
            f->ts[f->wt_ts].pos = ts->pos;
            f->ts[f->wt_ts].len = ts->len;

            f->count_ts++;
            f->wt_ts = (f->wt_ts + 1) % f->n_ts;
        }
        ret = 1;
    }

    SignalSema(f->sema);
    return ret;
}

/* Finds the time stamp of the data the IPU is reading, and takes it out of the queue. `ts` gets TS_NONE if
   there is none. Always returns 1. */
int viBufGetTs(ViBuf *f, TimeStamp *ts) {
    u32 d4madr = *D4_MADR;
    u32 ipubp = *IPU_BP;
    int bp;
    int fp = (ipubp >> 16) & 0x3;
    int ifc = (ipubp >> 8) & 0xf;
    u32 d4madr_next;
    u32 stop;
    int datasize;
    int isEnd = 0;
    int tscount;
    int wt;
    int i;

    WaitSema(f->sema);

    bp = f->env.ipubp & 0x7f;               // NOTE: as viBufStopDMA left it, and not from `ipubp`
    d4madr_next = d4madr - ((fp + ifc) << 4);           // what is in the FIFO has not been read yet
    datasize = VIBUF_ELM_SIZE * f->n;

    ts->pts = TS_NONE;
    ts->dts = TS_NONE;

    stop = (d4madr_next + (bp >> 3) + datasize - (u32)f->data) % datasize;

    tscount = f->count_ts;
    wt = f->wt_ts;

    for (i = 0; i < tscount && !isEnd; i++) {
        int rd = (wt - tscount + f->n_ts + i) % f->n_ts;

        if (IsPtsInRegion(stop, f->ts[rd].pos, f->ts[rd].len, datasize)) {
            ts->pts = f->ts[rd].pts;
            ts->dts = f->ts[rd].dts;
            f->ts[rd].pts = TS_NONE;
            f->ts[rd].dts = TS_NONE;

            isEnd = 1;
            f->count_ts -= min(1, f->count_ts);
        }
    }

    SignalSema(f->sema);
    return 1;
}
