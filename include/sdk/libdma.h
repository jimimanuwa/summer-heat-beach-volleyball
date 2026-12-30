// libdma.h -- DMA channels (Sony SDK names)

#ifndef SDK_LIBDMA_H
#define SDK_LIBDMA_H

#include "common.h"

#define SCE_DMA_GIF     2

typedef struct sceDmaChan sceDmaChan;

int         sceDmaReset(int mode);
sceDmaChan *sceDmaGetChan(int channel);
void        sceDmaSend(sceDmaChan *channel, void *tag);
void        sceDmaSendN(sceDmaChan *channel, void *data, int size);

#endif
