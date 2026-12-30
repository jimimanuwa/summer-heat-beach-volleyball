// audiodec.h -- audio half of the movie player: PCM data in, sent to the IOP's SPU2 buffer

#ifndef AUDIODEC_H
#define AUDIODEC_H

#include "common.h"

enum {
    AU_STATE_INIT,                          // reading the stream header
    AU_STATE_PRESET,                        // filling the IOP buffer
    AU_STATE_PLAY,
    AU_STATE_PAUSE                          // not in `mpgst_cd`: see audiodec.c
};

#define AU_HDR_SIZE     (sizeof(SpuStreamHeader) + sizeof(SpuStreamBody))

typedef struct {
    char    id[4];                          // "SShd"
    int     size;                           // 24
    int     type;                           // 0: PCM, big endian; 1: PCM, little endian; 2: ADPCM
    int     rate;                           // Hz
    int     ch;                             // channels
    int     interSize;                      // bytes of one channel before those of the next
    int     loopStart;                      // block
    int     loopEnd;                        // block
} SpuStreamHeader;

typedef struct {
    char    id[4];                          // "SSbd"
    int     size;                           // bytes of audio data
} SpuStreamBody;

typedef struct {
    int             state;                  // AU_STATE_*
    SpuStreamHeader sshd;
    SpuStreamBody   ssbd;
    int             hdrCount;               // header bytes read so far
    u8             *data;                   // ring buffer on the EE
    int             put;
    int             count;
    int             size;
    int             totalBytes;
    int             iopBuff;                // ring buffer on the IOP, read by the SPU2
    int             iopBuffSize;
    int             iopLastPos;
    int             iopPausePos;
    int             totalBytesSent;
    int             iopZero;                // silence on the IOP
} AudioDec;

int  audioDecCreate(AudioDec *ad, u8 *buff, int buffSize, int iopBuffSize);
int  audioDecDelete(AudioDec *ad);
void audioDecPause(AudioDec *ad);
void audioDecResume(AudioDec *ad);
void audioDecStart(AudioDec *ad);
void audioDecReset(AudioDec *ad);
void audioDecBeginPut(AudioDec *ad, u8 **ptr0, int *len0, u8 **ptr1, int *len1);
void audioDecEndPut(AudioDec *ad, int size);
int  audioDecIsPreset(AudioDec *ad);
int  audioDecSendToIOP(AudioDec *ad);

#endif
