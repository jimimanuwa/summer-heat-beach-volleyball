// sifdev.h -- EE/IOP interface: files, DMA, IOP heap (Sony SDK names)

#ifndef SIFDEV_H
#define SIFDEV_H

#include "common.h"

#define SCE_RDONLY      0x0001
#define SCE_WRONLY      0x0002
#define SCE_CREAT       0x0200
#define SCE_TRUNC       0x0400

#define SCE_SEEK_SET    0
#define SCE_SEEK_CUR    1
#define SCE_SEEK_END    2

typedef struct {
    u32 data;                           // EE address
    u32 addr;                           // IOP address
    u32 size;
    u32 mode;
} sceSifDmaData;

int sceOpen(const char *filename, int flag, ...);
int sceClose(int fd);
int sceLseek(int fd, int offset, int whence);
int sceRead(int fd, void *buf, int nbyte);
int sceWrite(int fd, const void *buf, int nbyte);
int sceFsReset(void);

int sceSifRebootIop(const char *imgfile);
int sceSifSyncIop(void);
int sceSifLoadModule(const char *filename, int args, const char *argp);

u32 sceSifSetDma(sceSifDmaData *data, int count);
int sceSifDmaStat(u32 id);

int   sceSifInitIopHeap(void);
void *sceSifAllocSysMemory(int type, u32 size, void *addr);
int   sceSifFreeSysMemory(void *addr);

#endif
