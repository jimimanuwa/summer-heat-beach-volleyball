// libgifpk.h -- GIF packet building, from libpkt (Sony SDK names)

#ifndef SDK_LIBGIFPK_H
#define SDK_LIBGIFPK_H

#include "sdk/eetypes.h"

#define SCE_GIF_PACKED  0
#define SCE_GIF_IMAGE   2

#define SCE_GIF_PACKED_AD   0x0e

#define SCE_GIF_SET_TAG(nloop, eop, pre, prim, flg, nreg) \
    ((u64)(nloop)      | ((u64)(eop) << 15) | ((u64)(pre) << 46) | ((u64)(prim) << 47) | \
    ((u64)(flg) << 58) | ((u64)(nreg) << 60))

typedef struct {
    u32         *pCurrent;
    u_long128   *pBase;
    u32         *pDmaTag;
    u64         *pGifTag;
} sceGifPacket;

void sceGifPkInit(sceGifPacket *packet, u_long128 *base);
void sceGifPkReset(sceGifPacket *packet);
void sceGifPkCnt(sceGifPacket *packet, u32 opt1, u32 opt2, u32 flag);
void sceGifPkRef(sceGifPacket *packet, u_long128 *tag, u32 size, u32 opt1, u32 opt2, u32 flag);
void sceGifPkEnd(sceGifPacket *packet, u32 opt1, u32 opt2, u32 flag);
void sceGifPkOpenGifTag(sceGifPacket *packet, u_long128 tag);
void sceGifPkCloseGifTag(sceGifPacket *packet);
void sceGifPkAddGsData(sceGifPacket *packet, u64 data);
u32  sceGifPkSize(sceGifPacket *packet);
void sceGifPkAddGsAD(sceGifPacket *packet, u32 addr, u64 data);
u32 *sceGifPkReserve(sceGifPacket *packet, u32 count);
u32 *sceGifPkTerminate(sceGifPacket *packet);

#endif
