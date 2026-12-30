// strfile.h -- movie file, streamed from the disc or read from the host

#ifndef STRFILE_H
#define STRFILE_H

#include "common.h"
#include "sdk/libcdvd.h"

typedef struct {
    int         isOnCD;
    int         size;                       // bytes
    sceCdlFILE  fp;                         // isOnCD
    int         iopBuf;                     // isOnCD: streaming buffer on the IOP
    int         fd;                         // !isOnCD
} StrFile;

int strFileOpen(StrFile *file, char *filename);
int strFileClose(StrFile *file);
int strFileRead(StrFile *file, void *buff, int size);

#endif
