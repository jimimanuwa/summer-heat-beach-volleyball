// mpegmain.c -- movie player entry point: set-up, the read loop, and clean-up
//
// main.c of the Sony SDK `mpegstr` sample, turned into one call; names are the sample's unless marked.
// Some are not in `mpgst_cd`, and are unchecked: MPEG_WORK_SIZE, FRAME_RATE, CACHE_LINE, `infile`, `db`, and
// those of what readMpeg() does with the controllers.
//
// Two threads of the caller's priority do the work: the decoder (videoDecMain) and one that only yields, so
// that a wait never blocks the others. The caller's own thread reads the file and feeds the demultiplexer.

#include "mpegmain.h"
#include "disp.h"
#include "inp.h"
#include "libc.h"
#include "mem.h"
#include "mpegdefs.h"
#include "read.h"
#include "readbuf.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"
#include "sdk/libdma.h"
#include "sdk/sdrcmd.h"
#include "sdk/sifdev.h"

#define MPEG_WORK_SIZE      SCE_MPEG_BUFFER_SIZE(MAX_WIDTH, MAX_HEIGHT)
#define IOP_BUFF_SIZE       (12288 * 2)
#define DEF_STACK_SIZE      2048
#define STACK_SIZE          (16 * 1024)
#define DEF_PRIORITY        1

#define FRAME_RATE          30

#define CACHE_LINE          64
// Needs CACHE_LINE spare bytes after the object (invented name).
#define ALIGN(p)            (((u32)(p) + CACHE_LINE) & ~(CACHE_LINE - 1))

// Blocks as Mem_Malloc returned them (invented names)
typedef struct {
    void   *voBuf;
    void   *voBufTag;
    void   *mpegWork;
    void   *readBuf;
    void   *viBufData;
    void   *videoDecStack;
} sMpegBlocks;

VoBuf       voBuf = { 0 };
StrFile     infile = { 0 };
VideoDec    videoDec = { { 0 } };
AudioDec    audioDec = { 0 };
sceGsDBuff  db = { { { 0 } } };

static sMpegBlocks mpegBlocks = { 0 };

// The same blocks, aligned to the cache line
static VoData  *voBufData = NULL;
static VoTag   *voBufTag = NULL;
static ReadBuf *readBuf = NULL;
static u_long128 *viBufData = NULL;
static u8      *videoDecStack = NULL;
static u8      *mpegWork;

static int isWithAudio = 1;
char *commandname = NULL;                   // of Sony's sample, whose main() sets it. Nothing uses it here
static int minFrames = 0;                   // frames before a button can end the movie (invented name)
static int isSifInit = 0;                   // invented name
static int videoDecTh = 0;
static int defaultTh = 0;

int frd;
u32 controller_val;                         // the buttons, in Sony's sample. Nothing uses it here

static u_long128 viBufTag[VIBUF_SIZE + 1] __attribute__((aligned(64)));
static u8        defStack[DEF_STACK_SIZE] __attribute__((aligned(64)));
static u8        audioBuff[IOP_BUFF_SIZE * 2] __attribute__((aligned(64)));
static TimeStamp timeStamp[VIBUF_TS_SIZE] __attribute__((aligned(64)));

static void allocBuffers(void);
static void freeBuffers(void);
static int  readMpeg(VideoDec *vd, ReadBuf *rb, StrFile *file);
static int  isAudioOK(void);
static void initAll(char *bsfile);
static void termAll(void);
static void defMain(void *arg);
static void proceedAudio(void);

/* Plays the movie `name` to its end. A button ends it once `minTime` milliseconds have been shown; returns 1
   if that happened, 0 otherwise. `screenX` and `screenY`, where the player moved the picture to, are not
   used. */
int Mpeg_Play(char *name, int playAudio, int minTime, int screenX, int screenY) {
    int ret;

    minFrames = minTime * FRAME_RATE / 1000;

    ChangeThreadPriority(GetThreadId(), DEF_PRIORITY);

    if (!isSifInit) {
        sceSifInitIopHeap();
        isSifInit = 1;
    }

    isWithAudio = playAudio;

    sceGsResetPath();
    sceDmaReset(1);
    sceGsResetGraph(0, SCE_GS_INTERLACE, SCE_GS_NTSC, SCE_GS_FRAME);
    clearGsMem(0, 0, 0, MAX_WIDTH, MAX_HEIGHT);
    sceGsSetDefDBuff(&db, SCE_GS_PSMCT32, MAX_WIDTH, MAX_HEIGHT / 2, 0, 0, 1);
    FlushCache(WRITEBACK_DCACHE);

    allocBuffers();
    initAll(name);

    ret = readMpeg(&videoDec, readBuf, &infile);

    termAll();
    freeBuffers();

    clearGsMem(0, 0, 0, MAX_WIDTH, MAX_HEIGHT);
    sceGsSyncV(0);

    return ret;
}

/* Allocates the large buffers (invented name). */
static void allocBuffers(void) {
    mpegBlocks.voBuf = Mem_Malloc(N_VOBUF * sizeof(VoData) + CACHE_LINE, "Mpeg voBuf");
    mpegBlocks.voBufTag = Mem_Malloc(N_VOBUF * sizeof(VoTag) + CACHE_LINE, "Mpeg voBufTag");
    mpegBlocks.mpegWork = Mem_Malloc(MPEG_WORK_SIZE + CACHE_LINE, "Mpeg mpegWork");
    mpegBlocks.readBuf = Mem_Malloc(sizeof(ReadBuf) + CACHE_LINE, "Mpeg pReadBuf");
    mpegBlocks.viBufData = Mem_Malloc(VIBUF_SIZE * VIBUF_ELM_SIZE + CACHE_LINE, "Mpeg viBufData");
    mpegBlocks.videoDecStack = Mem_Malloc(STACK_SIZE + CACHE_LINE, "Mpeg videoDecStack");

    voBufData = (VoData *)ALIGN(mpegBlocks.voBuf);
    voBufTag = (VoTag *)ALIGN(mpegBlocks.voBufTag);
    mpegWork = (u8 *)ALIGN(mpegBlocks.mpegWork);
    readBuf = (ReadBuf *)ALIGN(mpegBlocks.readBuf);
    viBufData = (u_long128 *)ALIGN(mpegBlocks.viBufData);
    videoDecStack = (u8 *)ALIGN(mpegBlocks.videoDecStack);
}

/* Frees them (invented name). */
static void freeBuffers(void) {
    Mem_Free(mpegBlocks.voBuf);
    Mem_Free(mpegBlocks.voBufTag);
    Mem_Free(mpegBlocks.mpegWork);
    Mem_Free(mpegBlocks.readBuf);
    Mem_Free(mpegBlocks.viBufData);
    Mem_Free(mpegBlocks.videoDecStack);
    Mem_MergeFreeBlocks();

    voBufData = NULL;
    voBufTag = NULL;
    mpegWork = NULL;
    readBuf = NULL;
    viBufData = NULL;
    videoDecStack = NULL;
}

/* Feeds the whole file to the demultiplexer, and waits until what it holds has been shown. Returns 1 if a
   button ended the movie, 0 otherwise. */
static int readMpeg(VideoDec *vd, ReadBuf *rb, StrFile *file) {
    u8 *put_ptr;
    u8 *get_ptr;
    int putsize;
    int getsize;
    int readrest = file->size;
    int writerest = file->size;
    int count;
    int proceed;
    int isStarted = 0;
    int isSkipped = 0;
    int isPressed;
    int i;

    // The last 4 bytes are left out.
    while (writerest > 4 && videoDecGetState(vd) != VD_STATE_END) {
        Inp_Update();
        isPressed = 0;
        for (i = 0; i < INP_MAX_PADS; i++) {
            isPressed |= Inp_WasPressed(i, INP_CROSS);
        }
        if (isPressed && minFrames < vd->mpeg.frameCount) {
            videoDecAbort(&videoDec);
            isSkipped = 1;
        }

        putsize = readBufBeginPut(rb, &put_ptr);
        if (readrest > 0 && putsize >= READ_UNIT_SIZE) {
            count = strFileRead(file, put_ptr, READ_UNIT_SIZE);
            readBufEndPut(rb, count);
            readrest -= count;
        }

        switchThread();

        getsize = readBufBeginGet(rb, &get_ptr);
        if (getsize > 0) {
            proceed = sceMpegDemuxPssRing(&vd->mpeg, get_ptr, getsize, rb->data, rb->size);
            readBufEndGet(rb, proceed);
            writerest -= proceed;
        }

        if (isWithAudio) {
            proceedAudio();
        }

        if (!isStarted && voBufIsFull(&voBuf) && isAudioOK()) {
            startDisplay(1);
            if (isWithAudio) {
                audioDecStart(&audioDec);
            }
            isStarted = 1;
        }
    }

    while (!videoDecFlush(vd)) {
        switchThread();
    }
    while (!videoDecIsFlushed(vd) && videoDecGetState(vd) != VD_STATE_END) {
        switchThread();
    }

    endDisplay();
    if (isWithAudio) {
        audioDecReset(&audioDec);
    }
    clearGsMem(0, 0, 0, MAX_WIDTH, MAX_HEIGHT);

    return isSkipped;
}

/* Lets the other threads of the movie player run. */
void switchThread(void) {
    RotateThreadReadyQueue(DEF_PRIORITY);
}

/* True once there is enough audio to start, or if none is wanted. */
static int isAudioOK(void) {
    return isWithAudio ? audioDecIsPreset(&audioDec) : 1;
}

/* Sets up the decoders, the threads, the file and the interrupt handlers. Tries to open the file for ever. */
static void initAll(char *bsfile) {
    struct ThreadParam th_param;

    *D_CTRL |= 0x3;                         // DMAE, RELE
    *D_STAT = 1 << SCE_DMA_GIF;             // clears the interrupt of the channel

    readBufCreate(readBuf);

    sceMpegInit();
    videoDecCreate(&videoDec, mpegWork, MPEG_WORK_SIZE, viBufData, viBufTag, VIBUF_SIZE, timeStamp,
                   VIBUF_TS_SIZE);

    if (isWithAudio) {
        sceSdRemoteInit();
        sceSdRemote(1, rSdInit, SD_INIT_COLD);
        audioDecCreate(&audioDec, audioBuff, sizeof(audioBuff), IOP_BUFF_SIZE);
    }

    videoDecSetStream(&videoDec, sceMpegStrM2V, 0, (sceMpegCallback)videoCallback, readBuf);
    if (isWithAudio) {
        videoDecSetStream(&videoDec, sceMpegStrPCM, 0, (sceMpegCallback)pcmCallback, readBuf);
    }

    voBufCreate(&voBuf, (VoData *)UncAddr(voBufData), voBufTag, N_VOBUF);

    th_param.entry = defMain;
    th_param.stack = defStack;
    th_param.stackSize = DEF_STACK_SIZE;
    th_param.initPriority = DEF_PRIORITY;
    th_param.gpReg = &_gp;
    th_param.option = 0;
    defaultTh = CreateThread(&th_param);
    StartThread(defaultTh, NULL);

    th_param.entry = (void (*)(void *))videoDecMain;
    th_param.stack = videoDecStack;
    th_param.stackSize = STACK_SIZE;
    th_param.initPriority = DEF_PRIORITY;
    th_param.gpReg = &_gp;
    th_param.option = 0;
    videoDecTh = CreateThread(&th_param);
    StartThread(videoDecTh, &videoDec);

    while (!strFileOpen(&infile, bsfile)) {
        printf("Can't Open file %s\n", bsfile);
    }

    videoDec.hid_vblank = AddIntcHandler(INTC_VBLANK_S, vblankHandler, 0);
    EnableIntc(INTC_VBLANK_S);

    videoDec.hid_endimage = AddDmacHandler(DMAC_GIF, handler_endimage, 0);
    EnableDmac(DMAC_GIF);
}

/* Undoes initAll. */
static void termAll(void) {
    readBufDelete(readBuf);
    voBufDelete(&voBuf);

    TerminateThread(videoDecTh);
    DeleteThread(videoDecTh);
    TerminateThread(defaultTh);
    DeleteThread(defaultTh);

    DisableDmac(DMAC_GIF);
    RemoveDmacHandler(DMAC_GIF, videoDec.hid_endimage);
    DisableIntc(INTC_VBLANK_S);
    RemoveIntcHandler(INTC_VBLANK_S, videoDec.hid_vblank);

    videoDecDelete(&videoDec);
    if (isWithAudio) {
        audioDecDelete(&audioDec);
    }
    strFileClose(&infile);
}

/* The thread that only yields. */
static void defMain(void *arg) {
    while (1) {
        switchThread();
    }
}

static void proceedAudio(void) {
    audioDecSendToIOP(&audioDec);
}
