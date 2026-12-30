// audiodec.c -- audio half of the movie player: PCM data in, sent to the IOP's SPU2 buffer
//
// From the Sony SDK `mpegstr` sample; names are the sample's. `mpgst_cd` drives the sound with an older
// library: AU_CH, the pause, the silence (zeroBuff, iopZero) and the volumes are not in it, and their names
// are unchecked.

#include "audiodec.h"
#include "libc.h"
#include "mpegdefs.h"
#include "sdk/eekernel.h"
#include "sdk/sdrcmd.h"
#include "sdk/sifdev.h"

#define AU_CH               SD_CORE_0
#define UNIT_SIZE           1024                // unit the IOP buffer is filled in
#define PRESET_VALUE(count) (count)             // bytes on the IOP before playback starts

#define ZERO_BUFF_SIZE      2048
#define ZERO_SPU_ADDR       0x4000              // where the silence goes in sound memory (invented name)

#define VOLUME_MAX          0x3fff              // master (invented name)
#define INPUT_VOLUME_MAX    0x7fff              // invented name

#define IOP_ADDR_MASK       0x00ffffff          // position in a block transfer status (invented name)

static void iopGetArea(int *pd0, int *d0, int *pd1, int *d1, AudioDec *ad, int pos);
static int  sendToIOP2area(int pd0, int d0, int pd1, int d1, u8 *ps0, int s0, u8 *ps1, int s1);
static int  sendToIOP(int dst, u8 *src, int size);
static void changeMasterVolume(u32 val);
static void changeInputVolume(u32 val);

static u8 zeroBuff[ZERO_BUFF_SIZE] __attribute__((aligned(64)));

/* Sets up the decoder on the caller's buffer and allocates its IOP buffers. Returns 0 if there is no IOP
   memory for them. */
int audioDecCreate(AudioDec *ad, u8 *buff, int buffSize, int iopBuffSize) {
    ad->state = AU_STATE_INIT;
    ad->hdrCount = 0;
    ad->data = buff;
    ad->put = 0;
    ad->count = 0;
    ad->size = buffSize;
    ad->totalBytes = 0;
    ad->totalBytesSent = 0;
    ad->iopBuffSize = iopBuffSize;
    ad->iopLastPos = 0;
    ad->iopPausePos = 0;

    ad->iopBuff = (int)sceSifAllocSysMemory(0, iopBuffSize, NULL);
    if (!ad->iopBuff) {
        printf("Cannot allocate IOP memory\n");
        return 0;
    }
    ad->iopZero = (int)sceSifAllocSysMemory(0, ZERO_BUFF_SIZE, NULL);
    if (!ad->iopZero) {
        printf("Cannot allocate IOP memory\n");
        return 0;
    }

    memset(zeroBuff, 0, ZERO_BUFF_SIZE);
    sendToIOP(ad->iopZero, zeroBuff, ZERO_BUFF_SIZE);

    changeMasterVolume(VOLUME_MAX);
    return 1;
}

/* Frees the IOP buffers and stops the sound. Always returns 1. */
int audioDecDelete(AudioDec *ad) {
    sceSifFreeSysMemory((void *)ad->iopBuff);
    sceSifFreeSysMemory((void *)ad->iopZero);
    sceSdRemote(1, rSdBlockTrans, AU_CH, SD_TRANS_MODE_STOP, 0, 0);
    changeMasterVolume(0);
    return 1;
}

/* Stops the sound and remembers where it was; clears what the SPU2 is still playing. */
void audioDecPause(AudioDec *ad) {
    int ret;

    ad->state = AU_STATE_PAUSE;
    changeInputVolume(0);

    ret = sceSdRemote(1, rSdBlockTrans, AU_CH, SD_TRANS_MODE_STOP, 0, 0);
    ad->iopPausePos = (ret & IOP_ADDR_MASK) - ad->iopBuff;

    sceSdRemote(1, rSdVoiceTrans, AU_CH, SD_TRANS_MODE_WRITE | SD_TRANS_BY_DMA, ad->iopZero, ZERO_SPU_ADDR,
                ZERO_BUFF_SIZE);
}

/* Plays from where audioDecPause stopped. */
void audioDecResume(AudioDec *ad) {
    changeInputVolume(INPUT_VOLUME_MAX);
    sceSdRemote(1, rSdBlockTrans, AU_CH, SD_TRANS_MODE_WRITE_FROM | SD_BLOCK_LOOP, ad->iopBuff,
                ad->iopBuffSize / UNIT_SIZE * UNIT_SIZE, ad->iopBuff + ad->iopPausePos);
    ad->state = AU_STATE_PLAY;
}

void audioDecStart(AudioDec *ad) {
    audioDecResume(ad);
}

/* Stops the sound and empties the buffers. */
void audioDecReset(AudioDec *ad) {
    audioDecPause(ad);

    ad->state = AU_STATE_INIT;
    ad->hdrCount = 0;
    ad->put = 0;
    ad->count = 0;
    ad->totalBytes = 0;
    ad->totalBytesSent = 0;
    ad->iopLastPos = 0;
    ad->iopPausePos = 0;
}

/* Returns the areas to write to: the stream header first, then the free part of the ring buffer. */
void audioDecBeginPut(AudioDec *ad, u8 **ptr0, int *len0, u8 **ptr1, int *len1) {
    int len;

    if (ad->state == AU_STATE_INIT) {
        *ptr0 = (u8 *)&ad->sshd + ad->hdrCount;
        *len0 = AU_HDR_SIZE - ad->hdrCount;
        *ptr1 = ad->data;
        *len1 = ad->size;
        return;
    }

    len = ad->size - ad->count;

    if (ad->size - ad->put >= len) {
        *ptr0 = ad->data + ad->put;
        *len0 = len;
        *ptr1 = NULL;
        *len1 = 0;
    } else {
        *ptr0 = ad->data + ad->put;
        *len0 = ad->size - ad->put;
        *ptr1 = ad->data;
        *len1 = len - (ad->size - ad->put);
    }
}

/* Commits `size` bytes written to the areas of audioDecBeginPut. */
void audioDecEndPut(AudioDec *ad, int size) {
    if (ad->state == AU_STATE_INIT) {
        int hdr_add = min(size, AU_HDR_SIZE - ad->hdrCount);

        ad->hdrCount += hdr_add;
        if (ad->hdrCount >= AU_HDR_SIZE) {
            ad->state = AU_STATE_PRESET;
        }
        size -= hdr_add;
    }
    ad->put = (ad->put + size) % ad->size;
    ad->count += size;
    ad->totalBytes += size;
}

/* True once the IOP buffer has been filled: playback can start. */
int audioDecIsPreset(AudioDec *ad) {
    return ad->totalBytesSent >= PRESET_VALUE(ad->iopBuffSize);
}

/* Moves whole blocks from the ring buffer to the IOP; returns how many bytes went. */
int audioDecSendToIOP(AudioDec *ad) {
    int pd0, pd1, d0, d1;
    u8 *ps0, *ps1;
    int s0, s1;
    int count_sent = 0;
    int countAdj;
    int pos;

    switch (ad->state) {
    case AU_STATE_INIT:
        return 0;

    case AU_STATE_PRESET:
        pd0 = ad->iopBuff + ad->totalBytesSent % ad->iopBuffSize;
        d0 = ad->iopBuffSize - ad->totalBytesSent;
        pd1 = 0;
        d1 = 0;
        break;

    case AU_STATE_PLAY:
        pos = (sceSdRemote(1, rSdBlockTransStatus, AU_CH) & IOP_ADDR_MASK) - ad->iopBuff;
        iopGetArea(&pd0, &d0, &pd1, &d1, ad, pos);
        break;

    case AU_STATE_PAUSE:
        return 0;
    }

    ps0 = ad->data + (ad->put - ad->count + ad->size) % ad->size;
    ps1 = ad->data;

    countAdj = ad->count / UNIT_SIZE * UNIT_SIZE;

    s0 = min(ad->data + ad->size - ps0, countAdj);
    s1 = countAdj - s0;

    if (d0 + d1 >= UNIT_SIZE && s0 + s1 >= UNIT_SIZE) {
        count_sent = sendToIOP2area(pd0, d0, pd1, d1, ps0, s0, ps1, s1);
    }

    ad->count -= count_sent;
    ad->totalBytesSent += count_sent;
    ad->iopLastPos = (ad->iopLastPos + count_sent) % ad->iopBuffSize;

    return count_sent;
}

/* Finds the part of the IOP buffer that can be written while the SPU2 reads at `pos`: whole blocks, and one
   block short of the read position. */
static void iopGetArea(int *pd0, int *d0, int *pd1, int *d1, AudioDec *ad, int pos) {
    int len = (pos + ad->iopBuffSize - ad->iopLastPos - UNIT_SIZE) % ad->iopBuffSize;

    len = len / UNIT_SIZE * UNIT_SIZE;

    if (ad->iopBuffSize - ad->iopLastPos >= len) {
        *pd0 = ad->iopBuff + ad->iopLastPos;
        *d0 = len;
        *pd1 = 0;
        *d1 = 0;
    } else {
        *pd0 = ad->iopBuff + ad->iopLastPos;
        *d0 = ad->iopBuffSize - ad->iopLastPos;
        *pd1 = ad->iopBuff;
        *d1 = len - (ad->iopBuffSize - ad->iopLastPos);
    }
}

/* Sends as much of two source areas as fits in two IOP areas; returns how many bytes went. */
static int sendToIOP2area(int pd0, int d0, int pd1, int d1, u8 *ps0, int s0, u8 *ps1, int s1) {
    if (d0 + d1 < s0 + s1) {
        int diff = (s0 + s1) - (d0 + d1);

        if (diff >= s1) {
            s0 -= diff - s1;
            s1 = 0;
        } else {
            s1 -= diff;
        }
    }

    if (s0 >= d0) {
        sendToIOP(pd0, ps0, d0);
        sendToIOP(pd1, ps0 + d0, s0 - d0);
        sendToIOP(pd1 + s0 - d0, ps1, s1);
    } else {
        if (s1 >= d0 - s0) {
            sendToIOP(pd0, ps0, s0);
            sendToIOP(pd0 + s0, ps1, d0 - s0);
            sendToIOP(pd1, ps1 + d0 - s0, s1 - (d0 - s0));
        } else {
            sendToIOP(pd0, ps0, s0);
            sendToIOP(pd0 + s0, ps1, s1);
        }
    }
    return s0 + s1;
}

/* Copies `size` bytes to IOP memory and waits for the transfer to end. */
static int sendToIOP(int dst, u8 *src, int size) {
    sceSifDmaData transData;
    int did;

    if (size <= 0) {
        return 0;
    }
    transData.data = (u32)src;
    transData.addr = (u32)dst;
    transData.size = size;
    transData.mode = 0;

    FlushCache(WRITEBACK_DCACHE);

    did = sceSifSetDma(&transData, 1);
    while (sceSifDmaStat(did) >= 0)
        ;
    return size;
}

/* Sets the volume of the whole SPU2, both cores and both sides: that of the other sounds of the game too. */
static void changeMasterVolume(u32 val) {
    int i;

    for (i = 0; i < 2; i++) {
        sceSdRemote(1, rSdSetParam, i | SD_P_MVOLL, val);
        sceSdRemote(1, rSdSetParam, i | SD_P_MVOLR, val);
    }
}

static void changeInputVolume(u32 val) {
    sceSdRemote(1, rSdSetParam, AU_CH | SD_P_BVOLL, val);
    sceSdRemote(1, rSdSetParam, AU_CH | SD_P_BVOLR, val);
}
