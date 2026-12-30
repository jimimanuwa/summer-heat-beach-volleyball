// strfile.c -- movie file, streamed from the disc or read from the host
//
// From the Sony SDK `mpegstr` sample, as remembered: `mpgst_cd` does not have this unit, and its names are
// unchecked.

#include "libc.h"
#include "mpegdefs.h"
#include "strfile.h"
#include "sdk/sifdev.h"

#define RING_BUFFER_SECTORS     80          // invented name
#define RING_BUFFER_BANKS       5           // invented name
#define SECTOR_SIZE             2048

/* Opens `filename`, "device:path". "cdrom0" streams from the disc, and has its path changed in place, to
   capitals and backslashes; no device means "host0". Returns 0 if it cannot. */
int strFileOpen(StrFile *file, char *filename) {
    char fullname[256];
    char devname[64];
    char *body;
    char *tail;
    sceCdRMode mode;

    body = index(filename, ':');
    if (body) {
        int devlen = body - filename;

        strncpy(devname, filename, devlen);
        devname[devlen] = 0;
        body++;

        if (!strcmp(devname, "cdrom0")) {
            int i;
            int len = strlen(body);

            file->isOnCD = 1;
            for (i = 0; i < len; i++) {
                if (body[i] == '/') {
                    body[i] = '\\';
                }
                body[i] = toupper(body[i]);
            }
            tail = index(filename, ';') ? "" : ";1";
            sprintf(fullname, "%s%s", body, tail);
        } else {
            file->isOnCD = 0;
            sprintf(fullname, "%s:%s", devname, body);
        }
    } else {
        strcpy(devname, "host0");
        file->isOnCD = 0;
        sprintf(fullname, "%s:%s", devname, filename);
    }

    if (file->isOnCD) {
        sceCdDiskReady(0);

        file->iopBuf = (int)sceSifAllocSysMemory(0, RING_BUFFER_SECTORS * SECTOR_SIZE + 16, NULL);
        sceCdStInit(RING_BUFFER_SECTORS, RING_BUFFER_BANKS, bound((u32)file->iopBuf, 16));

        if (!sceCdSearchFile(&file->fp, fullname)) {
            printf("Cannot open '%s'(sceCdSearchFile)\n", fullname);
            return 0;                       // NOTE: file->iopBuf stays allocated
        }
        file->size = file->fp.size;

        mode.trycount = 0;
        mode.spindlctrl = SCECdSpinStm;
        mode.datapattern = SCECdSecS2048;
        sceCdStStart(file->fp.lsn, &mode);
    } else {
        file->fd = sceOpen(fullname, SCE_RDONLY);
        if (file->fd < 0) {
            printf("Cannot open '%s'(sceOpen)\n", fullname);
            return 0;
        }
        file->size = sceLseek(file->fd, 0, SCE_SEEK_END);
        if (file->size < 0) {
            printf("sceLseek() fails (%s): %d\n", fullname, file->size);
            sceClose(file->fd);
            return 0;
        }
        if (sceLseek(file->fd, 0, SCE_SEEK_SET) < 0) {
            printf("sceLseek() fails (%s)\n", fullname);
            sceClose(file->fd);
            return 0;
        }
    }
    return 1;
}

/* Closes the file. Always returns 1. */
int strFileClose(StrFile *file) {
    if (file->isOnCD) {
        sceCdStStop();
        sceSifFreeSysMemory((void *)file->iopBuf);
    } else {
        sceClose(file->fd);
    }
    return 1;
}

/* Reads up to `size` bytes; returns how many were read. From the disc it reads whole sectors. */
int strFileRead(StrFile *file, void *buff, int size) {
    int count;

    if (file->isOnCD) {
        u32 err;

        count = sceCdStRead(size >> 11, (u32 *)buff, STMBLK, &err);
        count <<= 11;
    } else {
        count = sceRead(file->fd, buff, size);
    }
    return count;
}
