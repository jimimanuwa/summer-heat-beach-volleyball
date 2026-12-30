// stream.h -- EE side of the stream module: files read by the I/O processor (PS2VB.IRX)
//
// Function names: the module calls its own copies of these StreamOpenFile, StreamGetState... and answers each
// call sent here in StreamIRXFuncOpenFile, StreamIRXFuncGetState... (config/ps2vb_symbols.txt).

#ifndef STREAM_H
#define STREAM_H

#include "common.h"
#include "libc.h"

// The next three enums have the names of the prototype

// What a stream is doing, or the error it stopped at
typedef enum {
    STREAM_ERROR_BAD_STREAM = -8,
    STREAM_ERROR_DMA = -7,
    STREAM_ERROR_READING = -6,
    STREAM_ERROR_NOT_IDLE = -5,
    STREAM_ERROR_NO_SUCH_FILE = -4,
    STREAM_ERROR_BAD_SOURCE = -3,
    STREAM_ERROR_READ_FAIL = -2,
    STREAM_ERROR_SOURCE_NOT_FOUND = -1,
    STREAM_IDLE = 0,
    STREAM_FINDING_SOURCE = 1,
    STREAM_OPENING_SOURCE = 2,
    STREAM_READING_SOURCE = 3,
    STREAM_FINDING_FILE = 4,
    STREAM_READING_FILE = 5,
    STREAM_CONTINUE_FILE = 6,
    STREAM_PLAY_AUDIO_FILE = 7,
    STREAM_PLAY_AUDIO_BANK = 8
} eStreamState;

// Only STREAM_AUDIO has a buffer of its own; the others share the one from StreamInit
typedef enum {
    STREAM_DATA,                            // the files of a source, by name or by number
    STREAM_FILE,                            // plain files: the only type that the game creates
    STREAM_AUDIO,                           // a source that is one sound
    STREAM_AUDIO_BANK                       // the sounds of a source, by name
} eStreamType;

typedef enum {
    STREAM_CD,
    STREAM_NET,
    STREAM_MAX_SOURCE
} eStreamSource;

/* Never finished. Its message is in every unit that includes this header, here and in the I/O module. */
static inline void StreamGetSource(void) {
    printf("StreamGetSource will appear here soon! - We apologise for any delay\n");
}

// stream.c
int StreamInit(int numStreams, int numSources, eStreamSource source, int bufferSize);
int StreamCreateStream(int stream, int source, int bufferSize, eStreamType type);
int StreamDestroyStream(int stream);
int StreamOpenSource(int stream, const char *path);
int StreamCloseSource(int stream);
eStreamState StreamGetState(int stream, int wait, int *percent);
eStreamState StreamGetStateFast(int stream, int wait, int *percent);
int StreamGetSize(int stream, const char *name);
int StreamGetEntrySize(int stream, u32 entry);
int StreamReadSource(int stream, const char *name, void *dest);
int StreamReadEntrySource(int stream, u32 entry, void *dest);
int StreamOpenFile(int stream, const char *path);
int StreamCloseFile(int stream);
int StreamReadFile(int stream, u32 offset, u32 size, void *dest);
int StreamReadMore(int stream, u32 size, void *dest);
int StreamGetFileSize(int stream);
int StreamReset(int stream);
int StreamGetFileBothSizes(int stream, int *uncompressedSize);
int StreamGobbleAudio(int stream, u32 size);
int StreamPullAudio(int stream, u32 size, void *dest);
int StreamOpenFromBank(int stream, const char *name, u32 *samples, u16 *channels, u16 *rate);
int StreamPlay(int stream, int loop);
int StreamStop(int stream);
int StreamReadToc(int stream, void *dest);

#endif
