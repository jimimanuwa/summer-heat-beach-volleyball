// stream.c -- EE side of the stream module: each function sends PS2VB.IRX a command and waits for it
//
// Commands and arguments: StreamIRXCommand and the StreamIRXFunc functions of the module. The answer comes
// back in the same buffer: `stream` is then negative if the command failed.
//
// The game calls only StreamInit, StreamCreateStream, StreamGetState, StreamOpenFile, StreamCloseFile,
// StreamReadFile and StreamGetFileSize.

#include "common.h"
#include "debug.h"
#include "libc.h"
#include "stream.h"
#include "sdk/sifrpc.h"

#define STREAM_RPC_NUMBER       0x80015689

#define STREAM_PATH_SIZE        64
#define STREAM_NAME_SIZE        32

// microseconds the module sleeps between two looks at a busy stream
#define STREAM_WAIT_DELAY       1000
#define STREAM_WAIT_DELAY_SHORT 100

// Commands, by the name of the function that serves them
enum {
    STREAM_INIT             = 0,
    STREAM_CREATE_STREAM    = 1,
    STREAM_DESTROY_STREAM   = 2,
    STREAM_GET_STATE        = 5,
    STREAM_OPEN_SOURCE      = 10,
    STREAM_CLOSE_SOURCE     = 11,
    STREAM_READ_SOURCE      = 12,
    STREAM_GET_SIZE         = 13,
    STREAM_READ_TOC         = 14,
    STREAM_OPEN_FILE        = 15,
    STREAM_CLOSE_FILE       = 16,
    STREAM_READ_FILE        = 17,
    STREAM_GET_FILE_SIZE    = 18,
    STREAM_READ_MORE        = 19,
    STREAM_OPEN_FROM_BANK   = 22,
    STREAM_PLAY             = 28,
    STREAM_STOP             = 29,
    STREAM_RESET            = 30,
    STREAM_READ_ENTRY       = 52,
    STREAM_GET_ENTRY_SIZE   = 53,
    STREAM_GOBBLE_AUDIO     = 100
};

// Command buffers. The transfer works in units of 16 bytes.
typedef struct {
    int           numStreams;
    int           numSources;
    eStreamSource source;
    int           bufferSize;
} sStreamInit;

typedef struct {
    int         stream;
    int         source;
    eStreamType type;
    int         bufferSize;
} sStreamCreate;

// The commands that only say which stream
typedef struct {
    int stream;
    int unk4[3];                    // fills the 16 bytes; it is not set
} sStreamOnly;                      // invented name

typedef struct {
    int          stream;
    eStreamState state;
    s16          wait;              // answer when the stream is no longer busy
    s16          delay;
    int          percent;
} sStreamState;

typedef struct {
    int  stream;
    char path[STREAM_PATH_SIZE];
    int  unk44[3];
} sStreamPath;

// The answer describes the sound (prototype names from `samples` on)
typedef struct {
    int  stream;
    char name[STREAM_PATH_SIZE];
    u32  samples;
    u16  channels;
    u16  rate;
    u32  interleave;
} sStreamBank;

typedef struct {
    int  stream;
    char name[STREAM_NAME_SIZE];
    int  size;
    int  unk28[2];
} sStreamSize;

typedef struct {
    int   stream;
    char  name[STREAM_NAME_SIZE];   // unused by StreamReadToc
    void *dest;
    int   unk28[2];
} sStreamRead;

typedef struct {
    int   stream;
    u32   entry;
    void *dest;
    int   unkC;
} sStreamReadEntry;

typedef struct {
    int stream;
    u32 entry;
    int size;
    int unkC;
} sStreamEntrySize;

typedef struct {
    int   stream;
    u32   offset;
    u32   size;
    void *dest;
    int   unk10[4];
} sStreamReadFile;

typedef struct {
    int stream;
    int size;
    int uncompressedSize;           // 0 for every file of the disc: the module does not work it out
    int unkC;
} sStreamFileSize;

typedef struct {
    int stream;
    int loop;
    int unk8[2];
} sStreamPlay;

typedef struct {
    int   stream;
    u32   size;
    void *dest;                     // NULL to drop the data
    int   unkC;
} sStreamAudio;

#define STREAM_CALL(command, buffer) \
    sceSifCallRpc(&s_client, command, 0, &buffer, sizeof(buffer), &buffer, sizeof(buffer), NULL, NULL)

static sceSifClientData s_client __attribute__((aligned(64)));

eStreamSource g_streamSource;

/* Turns a path into the form the source wants: capitals, backslashes, and one at the start only on disc
 * (invented name). */
static void StreamFixPath(char *dest, const char *src) {
    char c = *src;

    if (g_streamSource == STREAM_NET) {
        if (c == '/' || c == '\\') {
            src++;
        }
    } else if (g_streamSource == STREAM_CD) {
        if (c != '/' && c != '\\') {
            *dest++ = '\\';
        }
    }

    while ((c = *src++) != '\0') {
        if (c == '/') {
            c = '\\';
        } else if (c >= 'a' && c <= 'z') {
            c -= 'a' - 'A';
        }
        *dest++ = c;
    }
    *dest = '\0';
}

/* Connects to the module and starts it; returns the number of streams or -1. */
int StreamInit(int numStreams, int numSources, eStreamSource source, int bufferSize) {
    sStreamInit call;

    while (TRUE) {
        if (sceSifBindRpc(&s_client, STREAM_RPC_NUMBER, 0) < 0) {
            printf("Could not bind the RPC interface for streaming\n");
            return -1;
        }
        if (s_client.serve) {
            break;
        }
    }

    call.numStreams = numStreams;
    call.numSources = numSources;
    call.source = source;
    call.bufferSize = bufferSize;
    g_streamSource = source;
    STREAM_CALL(STREAM_INIT, call);
    if (call.numStreams != numStreams) {
        return -1;
    }
    return numStreams;
}

/* Creates a stream of the given type, for the source number `source`. */
int StreamCreateStream(int stream, int source, int bufferSize, eStreamType type) {
    sStreamCreate call;

    call.stream = stream;
    call.source = source;
    call.type = type;
    call.bufferSize = bufferSize;
    STREAM_CALL(STREAM_CREATE_STREAM, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Gives a stream back to the module. */
int StreamDestroyStream(int stream) {
    sStreamOnly call;

    call.stream = stream;
    STREAM_CALL(STREAM_DESTROY_STREAM, call);
    if (call.stream < 0) {
        printf("Failed to destroy stream %d\n", stream);
        return -1;
    }
    return call.stream;
}

/* Starts opening a source: a file that holds many named files. */
int StreamOpenSource(int stream, const char *path) {
    sStreamPath call;

    call.stream = stream;
    StreamFixPath(call.path, path);
    STREAM_CALL(STREAM_OPEN_SOURCE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Closes a source. */
int StreamCloseSource(int stream) {
    sStreamOnly call;

    call.stream = stream;
    STREAM_CALL(STREAM_CLOSE_SOURCE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Returns 0 if the stream is idle, its task if it is busy, or an error; `percent` gets how much is done, or
   for an audio stream how full its buffer is. */
eStreamState StreamGetState(int stream, int wait, int *percent) {
    sStreamState call;

    call.stream = stream;
    call.wait = wait;
    call.delay = STREAM_WAIT_DELAY;
    STREAM_CALL(STREAM_GET_STATE, call);
    if (call.stream < 0) {
        return -1;
    }
    if (percent) {
        *percent = call.percent;
    }
    return call.state;
}

/* StreamGetState with a shorter sleep between looks (invented name). */
eStreamState StreamGetStateFast(int stream, int wait, int *percent) {
    sStreamState call;

    call.stream = stream;
    call.wait = wait;
    call.delay = STREAM_WAIT_DELAY_SHORT;
    STREAM_CALL(STREAM_GET_STATE, call);
    if (call.stream < 0) {
        return -1;
    }
    if (percent) {
        *percent = call.percent;
    }
    return call.state;
}

/* Returns the size of a file of the open source. */
int StreamGetSize(int stream, const char *name) {
    sStreamSize call;

    call.stream = stream;
    strcpy(call.name, name);
    STREAM_CALL(STREAM_GET_SIZE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.size;
}

/* Returns the size of a file of the open source, by number. */
int StreamGetEntrySize(int stream, u32 entry) {
    sStreamEntrySize call;

    call.stream = stream;
    call.entry = entry;
    STREAM_CALL(STREAM_GET_ENTRY_SIZE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.size;
}

/* Starts reading a file of the open source. */
int StreamReadSource(int stream, const char *name, void *dest) {
    sStreamRead call;

    FlushCache(WRITEBACK_DCACHE);
    call.stream = stream;
    strcpy(call.name, name);
    call.dest = dest;
    STREAM_CALL(STREAM_READ_SOURCE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Starts reading a file of the open source, by number. */
int StreamReadEntrySource(int stream, u32 entry, void *dest) {
    sStreamReadEntry call;

    FlushCache(WRITEBACK_DCACHE);
    call.stream = stream;
    call.entry = entry;
    call.dest = dest;
    STREAM_CALL(STREAM_READ_ENTRY, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Starts opening a file. */
int StreamOpenFile(int stream, const char *path) {
    sStreamPath call;

    call.stream = stream;
    StreamFixPath(call.path, path);
    STREAM_CALL(STREAM_OPEN_FILE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Waits for the stream and closes its file. */
int StreamCloseFile(int stream) {
    sStreamOnly call;

    call.stream = stream;
    STREAM_CALL(STREAM_CLOSE_FILE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Starts reading a part of the open file. */
int StreamReadFile(int stream, u32 offset, u32 size, void *dest) {
    sStreamReadFile call;

    FlushCache(WRITEBACK_DCACHE);
    call.stream = stream;
    call.offset = offset;
    call.size = size;
    call.dest = dest;
    STREAM_CALL(STREAM_READ_FILE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Starts reading on from where the last StreamReadMore ended; the first one, from the offset of the last
   StreamReadFile, or from the start of the file. */
int StreamReadMore(int stream, u32 size, void *dest) {
    sStreamReadFile call;

    FlushCache(WRITEBACK_DCACHE);
    call.stream = stream;
    call.offset = 0;
    call.size = size;
    call.dest = dest;
    STREAM_CALL(STREAM_READ_MORE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Returns the size of the open file. */
int StreamGetFileSize(int stream) {
    sStreamFileSize call;

    call.stream = stream;
    STREAM_CALL(STREAM_GET_FILE_SIZE, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.size;
}

/* Takes a STREAM_AUDIO back to the start of its sound, with an empty buffer, or has a STREAM_DATA look for
   its source again. Fails for the other types. */
int StreamReset(int stream) {
    sStreamOnly call;

    call.stream = stream;
    STREAM_CALL(STREAM_RESET, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Returns the size of the open file. `uncompressedSize` should get what it takes unpacked, but the module
   answers 0 for a file of the disc. (prototype name) */
int StreamGetFileBothSizes(int stream, int *uncompressedSize) {
    sStreamFileSize call;

    call.stream = stream;
    STREAM_CALL(STREAM_GET_FILE_SIZE, call);
    if (call.stream < 0) {
        return -1;
    }
    *uncompressedSize = call.uncompressedSize;
    return call.size;
}

/* Drops `size` bytes of the audio that a stream has buffered (prototype name). */
int StreamGobbleAudio(int stream, u32 size) {
    sStreamAudio call;

    call.stream = stream;
    call.size = size;
    call.dest = NULL;
    STREAM_CALL(STREAM_GOBBLE_AUDIO, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Takes up to `size` bytes of the audio that a stream has buffered. Returns how many it got, or -1.
   (prototype name) */
int StreamPullAudio(int stream, u32 size, void *dest) {
    sStreamAudio call;

    FlushCache(WRITEBACK_DCACHE);
    call.stream = stream;
    call.size = size;
    call.dest = dest;
    STREAM_CALL(STREAM_GOBBLE_AUDIO, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.size;
}

/* Selects a sound of the open source for StreamPlay. */
int StreamOpenFromBank(int stream, const char *name, u32 *samples, u16 *channels, u16 *rate) {
    sStreamBank call;

    call.stream = stream;
    strcpy(call.name, name);
    STREAM_CALL(STREAM_OPEN_FROM_BANK, call);
    if (call.stream < 0) {
        DEBUG_BREAK();
        return -1;
    }
    if (samples) {
        *samples = call.samples;
    }
    if (channels) {
        *channels = call.channels;
    }
    if (rate) {
        *rate = call.rate;
    }
    return call.stream;
}

/* Starts filling the buffer of a stream with the selected sound, again and again if `loop`. */
int StreamPlay(int stream, int loop) {
    sStreamPlay call;

    call.stream = stream;
    call.loop = loop;
    STREAM_CALL(STREAM_PLAY, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Stops a stream that is playing. */
int StreamStop(int stream) {
    sStreamOnly call;

    call.stream = stream;
    STREAM_CALL(STREAM_STOP, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}

/* Reads the table of contents of the open source; returns the number of files. `dest` takes 0x9000 bytes,
   however many they are. */
int StreamReadToc(int stream, void *dest) {
    sStreamRead call;

    FlushCache(WRITEBACK_DCACHE);
    call.stream = stream;
    call.dest = dest;
    STREAM_CALL(STREAM_READ_TOC, call);
    if (call.stream < 0) {
        return -1;
    }
    return call.stream;
}
