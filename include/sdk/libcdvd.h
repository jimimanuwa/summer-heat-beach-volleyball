// libcdvd.h -- CD/DVD drive, streaming reads (Sony SDK names)

#ifndef SDK_LIBCDVD_H
#define SDK_LIBCDVD_H

#include "common.h"

#define SCECdSpinStm    0
#define SCECdSecS2048   0

#define SCECdINIT       0       // sceCdInit: wait until the drive can be used
#define SCECdDVD        2       // sceCdMmode

#define STMBLK          1       // sceCdStRead: wait until everything has been read

typedef struct {
    u8      trycount;
    u8      spindlctrl;
    u8      datapattern;
    u8      pad;
} sceCdRMode;

typedef struct {
    u32     lsn;
    u32     size;
    char    name[16];
    u8      date[8];
    u32     flag;
} sceCdlFILE;

int sceCdInit(int mode);
int sceCdMmode(int media);
int sceCdDiskReady(int mode);
int sceCdSearchFile(sceCdlFILE *file, const char *name);
int sceCdStInit(u32 bufmax, u32 bankmax, u32 iopBuf);
int sceCdStStart(u32 lsn, sceCdRMode *mode);
int sceCdStStop(void);
int sceCdStRead(u32 sectors, u32 *buffer, u32 mode, u32 *err);

#endif
