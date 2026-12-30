// sdrcmd.h -- libsdr: remote calls to the IOP sound library (Sony SDK names)

#ifndef SDK_SDRCMD_H
#define SDK_SDRCMD_H

#include "common.h"

// Remote commands
#define rSdInit                 0x8000
#define rSdSetParam             0x8010
#define rSdVoiceTrans           0x80d0
#define rSdBlockTrans           0x80e0
#define rSdBlockTransStatus     0x8100

#define SD_INIT_COLD            0

#define SD_CORE_0               0
#define SD_CORE_1               1

// Core parameters
#define SD_P_MVOLL              ((0x09 << 8) + (0x01 << 7))
#define SD_P_MVOLR              ((0x0a << 8) + (0x01 << 7))
#define SD_P_BVOLL              ((0x0f << 8) + (0x01 << 7))
#define SD_P_BVOLR              ((0x10 << 8) + (0x01 << 7))

#define SD_TRANS_MODE_WRITE         0
#define SD_TRANS_MODE_READ          1
#define SD_TRANS_MODE_STOP          2
#define SD_TRANS_MODE_WRITE_FROM    3
#define SD_TRANS_BY_DMA             (0x0 << 3)
#define SD_BLOCK_LOOP               (0x1 << 4)

int sceSdRemoteInit(void);
int sceSdRemote(int wait, int command, ...);

#endif
