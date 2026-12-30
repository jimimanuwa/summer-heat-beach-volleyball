// snd.c -- EE side of the sound module: a queue of commands that PS2VB.IRX carries out once per frame
//
// The functions and commands are named after the function of the module that serves them: Snd_IOPPlay serves
// Snd_Play.

#include "common.h"
#include "libc.h"
#include "mat.h"
#include "snd.h"
#include "vec.h"
#include "sdk/eekernel.h"
#include "sdk/sifrpc.h"

#define SND_RPC_NUMBER          0x12345

// Calls to the module
#define SND_RPC_INIT            0x100
#define SND_RPC_PROCESS         0x800
#define SND_RPC_TERM            0x900
#define SND_RPC_RESET_VOLS      0x1700

#define SND_MAX_COMMANDS        512
#define SND_ARGS_SIZE           0x4000
#define SND_NUM_QUEUES          2
#define SND_NUM_SOURCES         255
#define SND_NUM_MASTER_SOURCES  64
#define SND_NUM_SOUND_LISTS     3
#define SND_CACHE_LINE          64
#define SND_FIXED_POINT_ONE     1000.0f
#define SND_MAX_MISSED_UPDATES  50

// What the module answers: a byte per source and per master source, with bit 0 set once it is free again, and
// one more that is set while it loads
#define SND_STATUS_FREED        0x01
#define SND_STATUS_MASTERS      SND_NUM_SOURCES
#define SND_STATUS_LOADING      (SND_STATUS_MASTERS + SND_NUM_MASTER_SOURCES)
#define SND_STATUS_SIZE         (SND_STATUS_LOADING + 1)

// g_sndLoading
#define SND_LOADING             0x01
#define SND_LOADING_QUEUED      0x02        // not sent yet

// Commands. Those with bit 16 set are for a source that exists.
enum {
    SND_CREATE_SOURCE               = 0x200,
    SND_RELEASE_SOURCE              = 0x300,
    SND_LOAD_BANK                   = 0x400,
    SND_SET_GROUP_VOL               = 0x500,
    SND_UNLOAD_BANK                 = 0xa00,
    SND_SET_LISTENER_POS            = 0xb00,
    SND_SET_LISTENER_VEL            = 0xc00,
    SND_SET_LISTENER_MAT            = 0xd00,
    SND_SET_NUM_LISTENERS           = 0xe00,
    SND_PAUSE_ALL                   = 0xf00,
    SND_UNPAUSE_ALL                 = 0x1000,
    SND_SET_LISTENER_REVERB_LEVEL   = 0x1100,
    SND_FLAG_BANK                   = 0x1200,
    SND_UNLOAD_FLAGGED_BANKS        = 0x1300,
    SND_SET_MODE                    = 0x1400,
    SND_STOP_ALL                    = 0x1500,
    SND_SET_GROUP_PITCH             = 0x1600,
    SND_SET_ROOT                    = 0x1a00,
    SND_SET_BANK_PREFIX             = 0x1b00,
    SND_SET_BASE_STREAM_NUM         = 0x1c00,
    SND_CREATE_MASTER_SOURCE        = 0x1d00,
    SND_RELEASE_MASTER_SOURCE       = 0x1e00,
    SND_PLAY                        = 0x10100,
    SND_STOP                        = 0x10200,
    SND_OVERRIDE_VOL                = 0x10300,
    SND_OVERRIDE_PAN                = 0x10400,
    SND_OVERRIDE_FREQ               = 0x10500,
    SND_SET_PUTT_RATE               = 0x10600,
    SND_PAUSE_SOURCE                = 0x10a00,
    SND_UNPAUSE_SOURCE              = 0x10b00,
    SND_SET_3D_PROPS                = 0x10c00,
    SND_SET_SOURCE_REVERB_LEVEL     = 0x10d00,
    SND_QUEUE_NEXT_SOURCE           = 0x10e00,
    SND_SET_PITCH                   = 0x10f00,
    SND_SET_MASTER_SOURCE_NUM       = 0x11000,
    SND_SET_MASTER_SOURCE_PROPS     = 0x11100,
    SND_OVERRIDE_MAX_DISTANCE       = 0x11200
};

// s_sources: flags, and the address of the variable that holds the number of the source, if there is one. It
// becomes -1 when the source is released.
#define SOURCE_USED             0x10000000
#define SOURCE_RELEASED         0x40000000
#define SOURCE_RELEASED_LATER   0x80000000
#define SOURCE_HANDLE_MASK      0x0fffffff

#define SOURCE_HANDLE(source)   ((int *)((source) & SOURCE_HANDLE_MASK))

// The commands of a frame, and their arguments one after the other
typedef struct {
    int commands[SND_MAX_COMMANDS];         // ends with 0
    int numCommands;
    u8  args[SND_ARGS_SIZE];
    int argsSize;
    u8  unk4808[0x38];                      // up to a whole number of cache lines
} sSndQueue;

// Sounds of a bank that are chosen by their place in a list
typedef struct {
    int        bank;                        // -1 if there is no list
    const s16 *sounds;                      // -1 for none
} sSndList;

// What the call to the module carries. The transfer works in units of 16 bytes.
typedef struct {
    sSndQueue *queue;
    int        unk4[3];
} sSndPacket;

#define QUEUE_IS_FULL()         (s_queues[s_queue].numCommands == SND_MAX_COMMANDS)

static int Snd_Connect(void);
static void Snd_InitQueue(void);
static void Snd_SendQueue(u8 wait);
static void Snd_PushCommand(int command);
static void Snd_PushU32Arg(u32 arg);
static void Snd_PushS32Arg(int arg);
static void Snd_PushU8Arg(u8 arg);
static void Snd_PushF32Arg(f32 arg);

u32      g_sndSources[SND_NUM_SOURCES];
sSndList g_sndLists[SND_NUM_SOUND_LISTS];

u8  g_sndLoading = 0;
int g_sndMissedUpdates = 0;

static sSndQueue         s_queues[SND_NUM_QUEUES] __attribute__((aligned(SND_CACHE_LINE)));
static sSndPacket        s_sndPacket __attribute__((aligned(SND_CACHE_LINE)));
static u8                s_status[SND_STATUS_SIZE] __attribute__((aligned(SND_CACHE_LINE)));
static u8                s_masterUsed[SND_NUM_MASTER_SOURCES] __attribute__((aligned(SND_CACHE_LINE)));
static sceSifClientData  s_sndClient __attribute__((aligned(SND_CACHE_LINE)));
static int               s_queue;

/* Does nothing, and nothing calls it. (prototype name) */
void SndDoWork(void) {
}

/* Starts the module, and empties the queue, the sources and the lists of sounds. Waits until the module is
   there and has answered. */
void Snd_Init(void) {
    int i;

    Snd_Connect();
    Snd_InitQueue();
    s_queue = 0;
    for (i = 0; i < SND_NUM_SOURCES; i++) {
        g_sndSources[i] = 0;
        s_status[i] = 0;
    }
    for (i = SND_STATUS_MASTERS; i < SND_STATUS_LOADING; i++) {
        s_status[i] = 0;
    }
    s_status[SND_STATUS_LOADING] = 0;
    for (i = 0; i < SND_NUM_SOUND_LISTS; i++) {
        g_sndLists[i].bank = -1;
        g_sndLists[i].sounds = NULL;
    }
    sceSifCallRpc(&s_sndClient, SND_RPC_INIT, 0, NULL, 0, NULL, 0, NULL, NULL);
}

void Snd_Term(void) {
    sceSifCallRpc(&s_sndClient, SND_RPC_TERM, 0, NULL, 0, NULL, 0, NULL, NULL);
}

void Snd_ResetVols(void) {
    sceSifCallRpc(&s_sndClient, SND_RPC_RESET_VOLS, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/* Binds the remote calls, and waits for the module to be there (invented name). */
static int Snd_Connect(void) {
    sceSifInitRpc(0);
    while (TRUE) {
        if (sceSifBindRpc(&s_sndClient, SND_RPC_NUMBER, 0) < 0) {
            return -1;
        }
        if (s_sndClient.serve != NULL) {
            break;
        }
    }
    return 0;
}

/* Empties the first queue (invented name). */
static void Snd_InitQueue(void) {
    s_queues[0].numCommands = 0;
    s_queues[0].argsSize = 0;
}

/* Does nothing, and nothing calls it. (prototype name) */
void SndUpdateBegin(void) {
}

/* Sends the commands of the frame to the module, and gives back the sources that it says are free. While it
   still works on the last commands nothing is sent, and the new ones go on adding up. With `wait` it waits
   for the last ones, and then until the new ones are carried out too. (invented name) */
static void Snd_SendQueue(u8 wait) {
    int i;

    if (wait) {
        while (sceSifCheckStatRpc(&s_sndClient.rpcd)) {
        }
    }
    if (!sceSifCheckStatRpc(&s_sndClient.rpcd)) {
        for (i = 0; i < SND_NUM_SOURCES; i++) {
            if (s_status[i] & SND_STATUS_FREED) {
                if (g_sndSources[i] & SOURCE_HANDLE_MASK) {
                    int *handle = SOURCE_HANDLE(g_sndSources[i]);

                    *handle = -1;
                }
                g_sndSources[i] = 0;
                s_status[i] = 0;
            }
        }
        for (i = SND_STATUS_MASTERS; i < SND_STATUS_LOADING; i++) {
            if (s_status[i] & SND_STATUS_FREED) {
                s_masterUsed[i - SND_STATUS_MASTERS] = FALSE;
                s_status[i] = 0;
            }
        }
        if (g_sndLoading & SND_LOADING_QUEUED) {
            g_sndLoading = SND_LOADING;
        } else {
            g_sndLoading = 0;
        }
        g_sndLoading |= s_status[SND_STATUS_LOADING];

        s_queues[s_queue].commands[s_queues[s_queue].numCommands++] = 0;
        FlushCache(WRITEBACK_DCACHE);
        s_sndPacket.queue = &s_queues[s_queue];
        // BUG: this asks for the bytes of the sources only. Those of the master sources and of the loading
        // come after them, so the game does not learn that a master source is free, or that a load goes on.
        sceSifCallRpc(&s_sndClient, SND_RPC_PROCESS, !wait, &s_sndPacket, sizeof(s_sndPacket), s_status,
                      SND_NUM_SOURCES, NULL, NULL);

        s_queue++;
        s_queue &= 1;
        s_queues[s_queue].numCommands = 0;
        s_queues[s_queue].argsSize = 0;
        for (i = 0; i < SND_NUM_SOURCES; i++) {
            if (g_sndSources[i] & SOURCE_RELEASED) {
                if (g_sndSources[i] & SOURCE_HANDLE_MASK) {
                    int *handle = SOURCE_HANDLE(g_sndSources[i]);

                    *handle = -1;
                }
                g_sndSources[i] = 0;
            }
        }
    } else {
        if (g_sndMissedUpdates == SND_MAX_MISSED_UPDATES) {
            // The prototype warns here that the module does not answer
            g_sndMissedUpdates++;
        } else {
            g_sndMissedUpdates++;
        }
    }
}

/* Sends the commands of the frame: see Snd_SendQueue(). With `wait`, comes back when they are carried out.
   (invented name) */
void Snd_Update(u8 wait) {
    Snd_SendQueue(wait);
}

/* TRUE again after two updates since the last Snd_LoadBank() without `wait` (invented name). The bank may
   still be loading: the byte that would tell is not asked for in Snd_SendQueue(). */
int Snd_IsReady(void) {
    return g_sndLoading == 0;
}

/* Loads a bank. With `wait` it sends all the commands of the frame at once, and comes back when the module
   has carried them out. Without it the bank loads bit by bit in the next updates, and Snd_IsReady() does not
   tell when that ends: it is true again after two updates. */
int Snd_LoadBank(u8 bank, u8 wait) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_LOAD_BANK);
    Snd_PushU8Arg(bank);
    Snd_PushU8Arg(wait);
    if (wait) {
        Snd_SendQueue(TRUE);
    } else {
        g_sndLoading |= SND_LOADING_QUEUED;
    }
    return 0;
}

/* Takes a bank out of memory. The module only takes its size off the end of the memory in use, so the last
   bank that was loaded has to be the first to go. */
int Snd_UnloadBank(u8 bank) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_UNLOAD_BANK);
    Snd_PushU8Arg(bank);
    return 0;
}

/* The directory that has the banks. */
int Snd_SetRoot(const char *path) {
    u8 i = 0;

    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_SET_ROOT);
    Snd_PushU8Arg(strlen(path));
    for (i = 0; i < strlen(path); i++) {
        Snd_PushU8Arg(path[i]);
    }
    return 0;
}

int Snd_SetBaseStreamNum(int stream) {
    Snd_PushCommand(SND_SET_BASE_STREAM_NUM);
    Snd_PushS32Arg(stream);
    return 0;
}

/* Ties a source to a master source: its place and velocity are those of the master from then on. A `master`
   of -1 unties it. Nothing calls it. */
int Snd_SetMasterSourceNum(int source, int master) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_SET_MASTER_SOURCE_NUM);
    Snd_PushU8Arg(source);
    Snd_PushS32Arg(master);
    return 0;
}

/* Returns the number of the new master source, or -1. Nothing calls it. */
int Snd_CreateMasterSource(void) {
    int i;

    for (i = 0; i < SND_NUM_MASTER_SOURCES; i++) {
        if (!s_masterUsed[i]) {
            break;
        }
    }
    if (i == SND_NUM_MASTER_SOURCES) {
        return -1;
    }
    s_masterUsed[i] = TRUE;
    Snd_PushCommand(SND_CREATE_MASTER_SOURCE);
    Snd_PushS32Arg(i);
    return i;
}

/* Lets a master source go once no source is tied to it. Its number is never free again: Snd_SendQueue() does
   not ask for that part of the answer. Nothing calls it. */
int Snd_ReleaseMasterSource(int master) {
    Snd_PushCommand(SND_RELEASE_MASTER_SOURCE);
    Snd_PushS32Arg(master);
    return 0;
}

/* Places a master source, and so all the sources that are tied to it. Unlike most, it does not look whether
   the queue is full. Nothing calls it. */
int Snd_SetMasterSourceProps(int master, const sSnd3DProps *props) {
    Snd_PushCommand(SND_SET_MASTER_SOURCE_PROPS);
    Snd_PushS32Arg(master);
    Snd_PushF32Arg(props->position.x);
    Snd_PushF32Arg(props->position.y);
    Snd_PushF32Arg(props->position.z);
    Snd_PushF32Arg(props->velocity.x);
    Snd_PushF32Arg(props->velocity.y);
    Snd_PushF32Arg(props->velocity.z);
    return 0;
}

/* What the names of the files of the banks begin with, before the number. It has to have three characters:
   the module takes that many, whatever the length is. */
int Snd_SetBankPrefix(const char *prefix) {
    u8 i = 0;

    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_SET_BANK_PREFIX);
    Snd_PushU8Arg(strlen(prefix));
    for (i = 0; i < strlen(prefix); i++) {
        Snd_PushU8Arg(prefix[i]);
    }
    return 0;
}

/* Takes every bank that Snd_FlagBank() has marked out of memory, the lowest number first. Nothing calls it.
   */
int Snd_UnloadFlaggedBanks(void) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_UNLOAD_FLAGGED_BANKS);
    return 0;
}

/* Marks a bank for Snd_UnloadFlaggedBanks(). Nothing calls it. */
int Snd_FlagBank(u8 bank) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_FLAG_BANK);
    Snd_PushU8Arg(bank);
    return 0;
}

/* Fills one of the lists with sounds of a bank, for Snd_CreateSourceFromList(). `sounds` is not copied, and
   `numSounds` is not used. Nothing calls it. (invented name) */
int Snd_SetSoundList(int bank, int list, const s16 *sounds, int numSounds) {
    sSndList *entry = &g_sndLists[list];

    entry->bank = bank;
    entry->sounds = sounds;
    return 0;
}

/* Empties one of the lists. Nothing calls it. (invented name) */
int Snd_ClearSoundList(int list) {
    sSndList *entry = &g_sndLists[list];

    entry->bank = -1;
    entry->sounds = NULL;
    return 0;
}

/* Snd_CreateSource() for the sound at a place of a list. Returns -1 also if the list is empty, or has no
   sound there. Nothing calls it. (invented name) */
int Snd_CreateSourceFromList(int list, int index) {
    sSndList *entry = &g_sndLists[list];

    if (entry->bank == -1) {
        return -1;
    }
    if (entry->sounds[index] == -1) {
        return -1;
    }
    return Snd_CreateSource(entry->bank, entry->sounds[index]);
}

/* How many listeners there are. A source with a place is heard by the nearest one. */
int Snd_SetNumListeners(u8 count) {
    if (QUEUE_IS_FULL()) {
        return -1;
    } else {
        Snd_PushCommand(SND_SET_NUM_LISTENERS);
        Snd_PushU8Arg(count);
    }
    return 0;
}

/* Where a listener is, by its number from 0. The game has only one, at the camera. */
int Snd_SetListenerPos(int listener, const sVec3 *position) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_SET_LISTENER_POS);
    Snd_PushS32Arg(listener);
    Snd_PushF32Arg(position->x);
    Snd_PushF32Arg(position->y);
    Snd_PushF32Arg(position->z);
    return 0;
}

/* Turns a listener, by its number from 0: the rows are its axes, as in sCamera.rot. */
int Snd_SetListenerMat(int listener, const sMat33 *matrix) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_SET_LISTENER_MAT);
    Snd_PushS32Arg(listener);
    Snd_PushF32Arg(matrix->m[0][0]);
    Snd_PushF32Arg(matrix->m[0][1]);
    Snd_PushF32Arg(matrix->m[0][2]);
    Snd_PushF32Arg(matrix->m[1][0]);
    Snd_PushF32Arg(matrix->m[1][1]);
    Snd_PushF32Arg(matrix->m[1][2]);
    Snd_PushF32Arg(matrix->m[2][0]);
    Snd_PushF32Arg(matrix->m[2][1]);
    Snd_PushF32Arg(matrix->m[2][2]);
    return 0;
}

/* How fast a listener moves, in metres per second. It only changes the pitch of what he hears (Doppler). */
int Snd_SetListenerVel(int listener, const sVec3 *velocity) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_SET_LISTENER_VEL);
    Snd_PushS32Arg(listener);
    Snd_PushF32Arg(velocity->x);
    Snd_PushF32Arg(velocity->y);
    Snd_PushF32Arg(velocity->z);
    return 0;
}

/* Makes a source that will play a sound of a bank. Returns its number, or -1. */
int Snd_CreateSource(u8 bank, int sound) {
    return Snd_CreateTrackedSource(bank, sound, NULL);
}

/* Makes a source that will play a sound of a bank. Returns its number, or -1. `handle`, unless it is NULL,
   receives the number, and becomes -1 when the source is gone; when the queue is full nothing is written to
   it (invented name). */
int Snd_CreateTrackedSource(u8 bank, int sound, int *handle) {
    if (QUEUE_IS_FULL()) {
        return -1;
    } else {
        int source;

        for (source = 0; source < SND_NUM_SOURCES; source++) {
            if (g_sndSources[source] == 0) {
                break;
            }
        }
        if (source == SND_NUM_SOURCES) {
            source = -1;
        } else {
            Snd_PushCommand(SND_CREATE_SOURCE);
            Snd_PushU8Arg(source);
            Snd_PushU8Arg(bank);
            Snd_PushS32Arg(sound);
            g_sndSources[source] |= SOURCE_USED;
        }
        // With no source left it writes to the word before the array
        if (handle != NULL) {
            g_sndSources[source] |= (u32)handle;
            *handle = source;
        }
        return source;
    }
}

/* Gives back the number of a source: at once, after the next update, or when the sound ends, as `when` says
   (SND_RELEASE_...). The variable that follows the number (Snd_CreateTrackedSource) becomes -1 at that time.
   After SND_RELEASE_WHEN_DONE the other two do not give it back sooner: they only make the variable -1 at
   once. */
int Snd_ReleaseSource(int source, u8 when) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    if (g_sndSources[source] & SOURCE_RELEASED_LATER) {
        if (when < SND_RELEASE_WHEN_DONE) {
            if (g_sndSources[source] & SOURCE_HANDLE_MASK) {
                int *handle = SOURCE_HANDLE(g_sndSources[source]);

                *handle = -1;
            }
            g_sndSources[source] &= ~SOURCE_HANDLE_MASK;
            when = SND_RELEASE_WHEN_DONE;
        }
    }
    if (when == SND_RELEASE_NOW) {
        if (g_sndSources[source] & SOURCE_HANDLE_MASK) {
            int *handle = SOURCE_HANDLE(g_sndSources[source]);

            *handle = -1;
        }
        g_sndSources[source] = 0;
    } else if (when == SND_RELEASE_WHEN_DONE) {
        g_sndSources[source] |= SOURCE_RELEASED_LATER;
    } else {
        g_sndSources[source] |= SOURCE_RELEASED;
    }
    Snd_PushCommand(SND_RELEASE_SOURCE);
    Snd_PushU8Arg(source);
    Snd_PushU8Arg(when);
    return 0;
}

/* `next` starts when `source` is released: at its end, after SND_RELEASE_WHEN_DONE. If `source` is never
   released, `next` never starts. */
int Snd_QueueNextSource(int source, int next) {
    if (QUEUE_IS_FULL() || source == -1 || next == -1) {
        return -1;
    } else {
        Snd_PushCommand(SND_QUEUE_NEXT_SOURCE);
        Snd_PushU8Arg(source);
        Snd_PushU8Arg(next);
        return 0;
    }
}

/* The pitch of all the sounds of a group, in percent of their own. The bank says which group a sound is of.
   Nothing calls it. */
int Snd_SetGroupPitch(int group, u8 pitch) {
    if (QUEUE_IS_FULL()) {
        return -1;
    } else {
        Snd_PushCommand(SND_SET_GROUP_PITCH);
        Snd_PushU8Arg(group);
        Snd_PushU8Arg(pitch);
        return 0;
    }
}

/* The volume of all the sounds of a group, in percent of their own, also of those that play now. The bank
   says which group a sound is of. */
int Snd_SetGroupVol(int group, int volume) {
    if (QUEUE_IS_FULL()) {
        return -1;
    } else {
        Snd_PushCommand(SND_SET_GROUP_VOL);
        Snd_PushU8Arg(group);
        Snd_PushU8Arg(volume);
        return 0;
    }
}

/* How a source with a place goes to the two speakers: SND_MODE_... In SND_MODE_SURROUND the phase of one side
   is turned for what is behind the listener. */
int Snd_SetMode(u8 mode) {
    if (QUEUE_IS_FULL()) {
        return -1;
    } else {
        Snd_PushCommand(SND_SET_MODE);
        Snd_PushU8Arg(mode);
    }
    return 0;
}

/* Does nothing with the banks; fails when the queue is full. Nothing calls it. (prototype name) */
int SndSetBankPriority(u8 numBanks, const u8 *banks) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    return 0;
}

/* Starts a source, or lets it wait until its bank is loaded. The callers give no `flags`: with 2 the module
   would not let the source be stopped or paused, and what 1 does is not known. */
int Snd_Play(int source, u8 flags) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_PLAY);
    Snd_PushU8Arg(source);
    Snd_PushU8Arg(flags);
    return 0;
}

/* Stops a source, but does not release it. If it waits for another one to end (Snd_QueueNextSource), that one
   stops too. */
int Snd_Stop(int source) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_STOP);
    Snd_PushU8Arg(source);
    return 0;
}

/* Stops all the sources, and comes back when the module has done it. Does not release them. */
void Snd_StopAll(void) {
    Snd_PushCommand(SND_STOP_ALL);
    Snd_Update(TRUE);
}

/* Does nothing; fails when the queue is full or there is no source. Nothing calls it. (prototype name) */
int SndRewind(int source) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    return 0;
}

/* Gives a source its place, and its velocity in metres per second. It counts only for the sounds that the
   bank marks as having a place. If the source waits for another one to end, that one is moved too. */
int Snd_Set3DProps(int source, const sSnd3DProps *props) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_SET_3D_PROPS);
    Snd_PushU8Arg(source);
    Snd_PushF32Arg(props->position.x);
    Snd_PushF32Arg(props->position.y);
    Snd_PushF32Arg(props->position.z);
    Snd_PushF32Arg(props->velocity.x);
    Snd_PushF32Arg(props->velocity.y);
    Snd_PushF32Arg(props->velocity.z);
    return 0;
}

/* From how far, in metres, a source with a place is not heard any more. The middle distance of the sound
   changes in the same proportion. The near one, up to which it keeps its full volume, becomes 0: the module
   divides it by the wrong number. */
int Snd_OverrideMaxDistance(int source, int distance) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    if (source == -1) {                     // sic: tested above
        return -1;
    } else {
        Snd_PushCommand(SND_OVERRIDE_MAX_DISTANCE);
        Snd_PushS32Arg(source);             // the module takes a byte
        Snd_PushS32Arg(distance);
        return 0;
    }
}

/* Has no effect: the module reads the two numbers and drops them. Nothing calls it. */
int Snd_SetSourceReverbLevel(int source, int level) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    if (source == -1) {
        return -1;
    } else {
        Snd_PushCommand(SND_SET_SOURCE_REVERB_LEVEL);
        Snd_PushU8Arg(source);
        Snd_PushS32Arg(level);
        return 0;
    }
}

/* The level of the reverb, from 0 to 100. There is one for all: the module does not look at which listener it
   is. */
int Snd_SetListenerReverbLevel(int listener, int level) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    if (listener == -1) {
        return -1;
    } else {
        Snd_PushCommand(SND_SET_LISTENER_REVERB_LEVEL);
        Snd_PushS32Arg(listener);
        Snd_PushS32Arg(level);
        return 0;
    }
}

/* The volume of a source, from 0 to 100. In a sound without a place it replaces the one of the sound; in a
   sound with a place it is a percentage of it. It is lost if the bank is still loading. */
int Snd_OverrideVol(int source, u8 volume) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_OVERRIDE_VOL);
    Snd_PushU8Arg(source);
    Snd_PushU8Arg(volume);
    return 0;
}

/* Puts a source without a place to one side: -100 is only the left, 100 only the right. It is lost if the
   bank is still loading. Nothing calls it. */
int Snd_OverridePan(int source, int pan) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_OVERRIDE_PAN);
    Snd_PushU8Arg(source);
    Snd_PushS32Arg(pan);
    return 0;
}

/* Adds 85 Hz to the frequency of the sound for each step of `rate` above 128, or takes them off below it.
   Also moves the place where the sound repeats, by `rate` / 256 of `silence` bytes. Nothing calls it. */
int Snd_SetPuttRate(int source, u8 rate, u32 silence) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_SET_PUTT_RATE);
    Snd_PushU8Arg(source);
    Snd_PushU8Arg(rate);
    Snd_PushU32Arg(silence);
    return 0;
}

/* The frequency of a source in Hz, instead of that of the sound. The module keeps it from 5000 to 480000. It
   is lost if the bank is still loading. Nothing calls it. */
int Snd_OverrideFreq(int source, u32 frequency) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_OVERRIDE_FREQ);
    Snd_PushU8Arg(source);
    Snd_PushU32Arg(frequency);
    return 0;
}

/* Changes the pitch of a source: 256 leaves it as it is, 512 doubles the frequency. The module refuses
   numbers below 0. */
int Snd_SetPitch(int source, int pitch) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_SET_PITCH);
    Snd_PushU8Arg(source);
    Snd_PushS32Arg(pitch);
    return 0;
}

/* Holds a source where it is, until Snd_UnpauseSource() or Snd_UnpauseAll(). Nothing calls it. */
int Snd_PauseSource(int source) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_PAUSE_SOURCE);
    Snd_PushU8Arg(source);
    return 0;
}

/* Lets a source that Snd_PauseSource() or Snd_PauseAll() has stopped go on. Nothing calls it. */
int Snd_UnpauseSource(int source) {
    if (QUEUE_IS_FULL() || source == -1) {
        return -1;
    }
    Snd_PushCommand(SND_UNPAUSE_SOURCE);
    Snd_PushU8Arg(source);
    return 0;
}

/* Holds all the sources that there are now. One that is created afterwards plays. */
int Snd_PauseAll(void) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_PAUSE_ALL);
    return 0;
}

/* Lets all the sources go on, also those that Snd_PauseSource() has stopped one by one. */
int Snd_UnpauseAll(void) {
    if (QUEUE_IS_FULL()) {
        return -1;
    }
    Snd_PushCommand(SND_UNPAUSE_ALL);
    return 0;
}

/* The inverse of Snd_PopU8Arg and the others of the module (invented names). */
static void Snd_PushCommand(int command) {
    s_queues[s_queue].commands[s_queues[s_queue].numCommands] = command;
    s_queues[s_queue].numCommands++;
}

/* Adds an argument at the next multiple of 4, where the module looks for it. Nothing checks that there is
   room. */
static void Snd_PushU32Arg(u32 arg) {
    if (s_queues[s_queue].argsSize & 3) {
        s_queues[s_queue].argsSize = ((s_queues[s_queue].argsSize >> 2) + 1) << 2;
    }
    *(u32 *)&s_queues[s_queue].args[s_queues[s_queue].argsSize] = arg;
    s_queues[s_queue].argsSize += 4;
}

/* Adds a number with a sign at the next multiple of 4, where the module looks for it. Nothing checks that
   there is room. */
static void Snd_PushS32Arg(int arg) {
    if (s_queues[s_queue].argsSize & 3) {
        s_queues[s_queue].argsSize = ((s_queues[s_queue].argsSize >> 2) + 1) << 2;
    }
    *(int *)&s_queues[s_queue].args[s_queues[s_queue].argsSize] = arg;
    s_queues[s_queue].argsSize += 4;
}

static void Snd_PushU8Arg(u8 arg) {
    s_queues[s_queue].args[s_queues[s_queue].argsSize] = arg;
    s_queues[s_queue].argsSize++;
}

/* The IOP has no floating point. */
static void Snd_PushF32Arg(f32 arg) {
    int fixed = arg * SND_FIXED_POINT_ONE;

    if (s_queues[s_queue].argsSize & 3) {
        s_queues[s_queue].argsSize = ((s_queues[s_queue].argsSize >> 2) + 1) << 2;
    }
    *(int *)&s_queues[s_queue].args[s_queues[s_queue].argsSize] = fixed;
    s_queues[s_queue].argsSize += 4;
}
