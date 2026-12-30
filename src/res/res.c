// res.c -- resource files: loading, the table of loaded files, archives and the background load queue
//
// Every loaded file has a reference in a hash table, so a second load returns the same data. An archive adds
// one reference for each of its files.
//
// Function names are invented unless noted; only "sResFileRef" is known.

#include "common.h"
#include "cr.h"
#include "libc.h"
#include "mem.h"
#include "rdr.h"
#include "res.h"
#include "stream.h"
#include "sdk/sifdev.h"

#define PATH_SIZE           256
#define HOST_ADDRESS        "100.131.0.89"      // development machine that serves the files

#define NUM_REFS            2048
#define NUM_HASHES          67
#define HASH_LENGTH         16                  // characters of the name that count

// Nothing checks that there is room for another request. VB_Res_LoadFiles() asks for the most at a time: 42,
// for four players of Beach Bowls
#define NUM_REQUESTS        64

typedef struct sResFileRef {
    struct sResFileRef *next;
    char                name[RES_NAME_SIZE];
    int                 numLoads;               // nothing reads it
    u32                 size;
    void               *data;
} sResFileRef;

typedef enum {
    REQUEST_QUEUED,
    REQUEST_OPENING,
    REQUEST_READING,
    REQUEST_DONE,
    REQUEST_READING_HEADER,
    REQUEST_CANCELLED
} RequestState;

// sResRequest.flags
#define REQUEST_ARCHIVE     0x01                // add the files of the archive to the table
#define REQUEST_ADD         0x02                // add the file to the table
#define REQUEST_TO_BUFFER   0x04                // `dest` is the buffer
#define REQUEST_ALLOCATE    0x08                // `dest` is where to store the address of the new block
#define REQUEST_COMPRESSED  0x10
#define REQUEST_UNK20       0x20
#define REQUEST_DECOMPRESS  0x40                // decompress it once it is read

typedef struct {
    void        *dest;
    u32         *pAddrPhys;                     // (prototype name)
    void       **data;                          // where to store the address of the decompressed data
    u32         *pAddrFilePhys;                 // (prototype name)
    char         path[RES_NAME_SIZE];
    char         name[32];
    u32          size;                          // the most that the file may take, or 0. The table gets it as
                                                // the size of the file
    u32          maxPhysSz;                     // (prototype name)
    u32          flags;
    u32         *sizeResult;                    // the caller's, may be NULL
    u32         *pLenPhys;                      // (prototype name)
    RequestState state;
} sResRequest;

typedef struct {
    sResRequest requests[NUM_REQUESTS];
    int         read;                           // request being served
    int         write;                          // first free request
    int         anmSz;                          // (prototype name)
    u32         numQueued;
    u32         numDone;
} sResQueue;

#define SERVED_REQUEST      (g_resQueue.requests[g_resQueue.read])

char                g_resPath[RES_NAME_SIZE] = "\\res\\";
sMemHeap           *gpMemHeap = NULL;       // nothing uses it, as in the prototype (prototype name)
sResFileRef        *g_resFreeRefs = NULL;
sResFileRef        *g_resRefs = NULL;

sResFileRef *g_resHashes[NUM_HASHES];
// The data of this unit is aligned to 16, more than its types ask for: the data of the next unit starts
// further on because of that, and in the prototype so does this one.
// guess: the reason is this one, the only one here that the IOP writes, by a DMA in units of 16 bytes
sCrHeader    g_resCrHeader __attribute__((aligned(16)));
sResQueue    g_resQueue;

static void         Res_FinishPath(char *path, const char *name);
static u32          Res_Hash(const char *name);
static void        *Res_FindRef(const char *name, u32 hash, u32 *size);
static void         Res_AddRef(const char *name, u32 size, void *data, u32 hash);
static void         Res_FreeRef(sResFileRef *ref);
static sResFileRef *Res_RemoveRef(u32 hash, const char *name);
static int          Res_IsCompressed(const char *name);
static void        *Res_LoadCompressed(void *buffer, const char *path, u32 *size, const char *tag);

/* Sets the directory that the next loads read from. */
void Res_SetPath(const char *path) {
    strcpy(g_resPath, path);
}

/* Returns the directory of the next loads. */
char *Res_GetPath(void) {
    return g_resPath;
}

/* Empties the reference table and the queue. `refs` is storage for the references, or NULL to allocate it. */
void Res_Init(void *refs) {
    int i;

    if (refs) {
        g_resRefs = refs;
    } else {
        g_resRefs = Mem_Malloc(NUM_REFS * sizeof(sResFileRef), "sResFileRef");
    }

    for (i = 0; i < NUM_REFS - 1; i++) {
        g_resRefs[i].next = &g_resRefs[i + 1];
    }
    g_resRefs[NUM_REFS - 1].next = NULL;
    g_resFreeRefs = g_resRefs;

    for (i = 0; i < NUM_HASHES; i++) {
        g_resHashes[i] = NULL;
    }

    g_resQueue.write = 0;
    g_resQueue.read = 0;
    g_resQueue.numQueued = 0;
    g_resQueue.numDone = 0;
    for (i = 0; i < NUM_REQUESTS; i++) {
        g_resQueue.requests[i].state = REQUEST_DONE;
    }
}

/* Does nothing, and nothing calls it. */
void Res_Term(void) {
}

/* Waits until the stream module is idle, or has an error. Inside a frame it keeps drawing frames
   meanwhile. Returns the last answer of StreamGetState(), which nobody looks at. */
int Res_WaitStream(void) {
    int state;

    if (g_rdr.inFrame == 0) {
        return StreamGetState(0, TRUE, NULL);
    }
    gRdr_FsNoClear = 1;
    while ((state = StreamGetState(0, FALSE, NULL)) > 0) {
        Rdr_EndFrame(0);
        Rdr_BeginFrame();
    }
    gRdr_FsNoClear = 0;
    return state;
}

/* Returns the data of a file, loading it if it is not in the table. `tag` names the memory block. Nothing is
 * written to `pLenPhys` nor to `pPhyMem`: what a caller then passes on as `phys` was never set. What takes it
 * (Rdr_ShapeConstruct(), Skin_Setup(), Bb_Setup(), Rdr_TexConstruct()) does not read it. */
void *Res_Load(const char *name, u32 *size, u32 *pLenPhys, void **pPhyMem, const char *tag) {
    char path[PATH_SIZE];
    u32 fileSize;
    u32 hash;
    void *data;

    hash = Res_Hash(name);
    data = Res_FindRef(name, hash, size);
    if (data) {
        return data;
    }

    Res_FinishRequest();
    Res_FinishPath(path, name);
    if (!Res_IsCompressed(name)) {
        StreamOpenFile(0, path);
        if (StreamGetState(0, TRUE, NULL)) {
            return NULL;
        }
        fileSize = StreamGetFileSize(0);
        data = Mem_Malloc(fileSize, tag);
        StreamReadFile(0, 0, fileSize, data);
        Res_WaitStream();
        StreamCloseFile(0);
    } else {
        data = Res_LoadCompressed(NULL, path, &fileSize, tag);
    }

    if (size) {
        *size = fileSize;
    }
    Res_AddRef(name, fileSize, data, hash);
    return data;
}

/* Res_Load from the development machine. Nothing calls it. */
void *Res_LoadFromHost(const char *name, u32 *size, const char *tag) {
    char path[PATH_SIZE];
    int fileSize;
    int file;
    u32 hash;
    void *data;

    hash = Res_Hash(name);
    data = Res_FindRef(name, hash, size);
    if (data) {
        return data;
    }

    strcpy(path, "atfile:");
    strcat(path, HOST_ADDRESS);
    strcat(path, ",");
    strcat(path, g_resPath);
    strcat(path, name);
    if (!Res_IsCompressed(name)) {
        file = sceOpen(path, SCE_RDONLY);
        if (file < 0) {
            return NULL;
        }
        fileSize = sceLseek(file, 0, SCE_SEEK_END);
        fileSize = ALIGN16(fileSize);
        if (size) {
            *size = fileSize;
        }
        sceLseek(file, 0, SCE_SEEK_SET);
        data = Mem_Malloc(fileSize, tag);
        sceRead(file, data, fileSize);
        sceClose(file);
    } else {
        data = Res_LoadCompressed(NULL, path, &fileSize, tag);
    }

    if (size) {
        *size = fileSize;
    }
    Res_AddRef(name, fileSize, data, hash);
    return data;
}

/* Res_LoadArchive from the development machine. Nothing calls it. */
sResArchive *Res_LoadArchiveFromHost(const char *name, u32 *size) {
    char path[PATH_SIZE];
    int fileSize;
    int file;
    sResArchive *archive;
    char *fileName;
    u32 i;
    u8 *data;
    u32 hash;
    void *loaded;

    strcpy(path, "atfile:");
    strcat(path, HOST_ADDRESS);
    strcat(path, ",");
    strcat(path, g_resPath);
    strcat(path, name);
    if (!Res_IsCompressed(name)) {
        file = sceOpen(path, SCE_RDONLY);
        if (file < 0) {
            return NULL;
        }
        fileSize = sceLseek(file, 0, SCE_SEEK_END);
        fileSize = ALIGN16(fileSize);
        sceLseek(file, 0, SCE_SEEK_SET);
        archive = Mem_Malloc(fileSize, name);
        sceRead(file, archive, fileSize);
        sceClose(file);
    } else {
        archive = Res_LoadCompressed(NULL, path, &fileSize, name);
    }

    if (size) {
        *size = fileSize;
    }

    // Finds the table of the archive and adds its files to the reference table
    archive->entries = (sResArchiveEntry *)(archive + 1);
    data = (u8 *)(archive + 1) + ALIGN16(archive->numEntries * sizeof(sResArchiveEntry));
    for (i = 0; i < archive->numEntries; i++) {
        fileName = archive->entries[i].name;
        hash = Res_Hash(fileName);
        loaded = Res_FindRef(fileName, hash, NULL);
        if (!loaded) {
            Res_AddRef(fileName, archive->entries[i].size, data, hash);
        }
        data += archive->entries[i].size;
    }
    return archive;
}

/* Res_Load into the caller's buffer, for files that are not compressed. A file that is in the table already
   is not copied: what comes back is the place where it is. Nothing calls it. */
void *Res_LoadTo(void *buffer, void *pAddrPhys, const char *name, u32 *size, u32 *pLenPhys) {
    char path[PATH_SIZE];
    u32 fileSize;
    u32 hash;
    void *data;

    hash = Res_Hash(name);
    data = Res_FindRef(name, hash, size);
    if (data) {
        return data;
    }

    Res_FinishRequest();
    Res_FinishPath(path, name);
    StreamOpenFile(0, path);
    if (StreamGetState(0, TRUE, NULL)) {
        return NULL;
    }
    fileSize = StreamGetFileSize(0);
    StreamReadFile(0, 0, fileSize, buffer);
    Res_WaitStream();
    StreamCloseFile(0);

    if (size) {
        *size = fileSize;
    }
    Res_AddRef(name, fileSize, buffer, hash);
    return buffer;
}

/* Frees a loaded file and its reference. */
void Res_Free(const char *name) {
    u32 hash = Res_Hash(name);
    sResFileRef *ref = Res_RemoveRef(hash, name);

    if (ref) {
        Mem_Free(ref->data);
        Res_FreeRef(ref);
    }
}

/* Drops the reference to a file; its data belongs to someone else. */
void Res_Forget(const char *name) {
    u32 hash = Res_Hash(name);
    sResFileRef *ref = Res_RemoveRef(hash, name);

    if (ref) {
        Res_FreeRef(ref);
    }
}

/* Res_LoadArchive with the memory of the main heap; leaves the small heap current. Nothing calls it. */
sResArchive *Res_LoadArchiveInMainHeap(const char *name, u32 *size, u32 *pLenPhys) {
    sResArchive *archive;

    Mem_SetHeap(gMemMainHeap);
    archive = Res_LoadArchive(name, size, pLenPhys);
    Mem_SetHeap(gMemSmallHeap);
    return archive;
}

/* Loads an archive and adds its files to the table; the archive itself gets no reference. */
sResArchive *Res_LoadArchive(const char *name, u32 *size, u32 *pLenPhys) {
    char path[PATH_SIZE];
    u32 fileSize;
    sResArchive *archive;
    char *fileName;
    u32 i;
    u8 *data;
    u32 hash;
    void *loaded;

    Res_FinishRequest();
    Res_FinishPath(path, name);
    if (!Res_IsCompressed(name)) {
        StreamOpenFile(0, path);
        if (StreamGetState(0, TRUE, NULL)) {
            return NULL;
        }
        fileSize = StreamGetFileSize(0);
        archive = Mem_Malloc(fileSize, name);
        StreamReadFile(0, 0, fileSize, archive);
        Res_WaitStream();
        StreamCloseFile(0);
    } else {
        archive = Res_LoadCompressed(NULL, path, &fileSize, name);
    }

    if (size) {
        *size = fileSize;
    }

    // Finds the table of the archive and adds its files to the reference table
    archive->entries = (sResArchiveEntry *)(archive + 1);
    data = (u8 *)(archive + 1) + ALIGN16(archive->numEntries * sizeof(sResArchiveEntry));
    for (i = 0; i < archive->numEntries; i++) {
        fileName = archive->entries[i].name;
        hash = Res_Hash(fileName);
        loaded = Res_FindRef(fileName, hash, NULL);
        if (!loaded) {
            Res_AddRef(fileName, archive->entries[i].size, data, hash);
        }
        data += archive->entries[i].size;
    }
    return archive;
}

/* Starts loading a file that is not compressed, without a reference; does not wait for the data, and leaves
   the stream open. Nothing calls it. */
void *Res_LoadRaw(const char *name, u32 *size) {
    char path[PATH_SIZE];
    u32 fileSize;
    void *data;

    Res_FinishRequest();
    Res_FinishPath(path, name);
    if (!Res_IsCompressed(name)) {
        StreamOpenFile(0, path);
        if (StreamGetState(0, TRUE, NULL)) {
            return NULL;
        }
        fileSize = StreamGetFileSize(0);
        data = Mem_Malloc(fileSize, name);
        StreamReadFile(0, 0, fileSize, data);
        if (size) {
            *size = fileSize;
        }
        return data;
    } else {
        return NULL;
    }
}

/* Adds the files of an archive that is already in memory. */
void Res_AddArchiveFiles(void *file) {
    u32 i;
    u8 *data;
    u32 hash;
    void *loaded;
    sResArchive *archive = file;
    char *fileName;

    archive->entries = (sResArchiveEntry *)(archive + 1);
    data = (u8 *)(archive + 1) + ALIGN16(archive->numEntries * sizeof(sResArchiveEntry));
    for (i = 0; i < archive->numEntries; i++) {
        fileName = archive->entries[i].name;
        hash = Res_Hash(fileName);
        loaded = Res_FindRef(fileName, hash, NULL);
        if (!loaded) {
            Res_AddRef(fileName, archive->entries[i].size, data, hash);
        }
        data += archive->entries[i].size;
    }
}

/* Starts opening the file of a request. */
static void Res_StartOpen(const char *name) {
    char path[PATH_SIZE];

    Res_FinishPath(path, name);
    StreamOpenFile(0, path);
}

/* Starts reading the open file of a request. */
static void *Res_StartRead(void *buffer, u32 *pAddrPhys, const char *name, u32 *size, u32 *pLenPhys) {
    char path[PATH_SIZE];
    u32 fileSize;

    Res_FinishPath(path, name);             // sic: nothing uses the path
    StreamGetState(0, FALSE, NULL);         // guess: the original tests the answer, without a body
    fileSize = StreamGetFileSize(0);
    StreamReadFile(0, 0, fileSize, buffer);
    if (size) {
        *size = fileSize;
    }
    return buffer;
}

/* Cancels a request; one that is already being read is completed first. */
void Res_CancelRequest(u32 requestNum) {
    sResRequest *request;

    if (requestNum < g_resQueue.numDone) {
        return;
    }
    request = &g_resQueue.requests[requestNum % NUM_REQUESTS];
    switch (request->state) {
    case REQUEST_OPENING:
        StreamCloseFile(0);
        // fall through
    case REQUEST_QUEUED:
        request->state = REQUEST_CANCELLED;
        request->dest = NULL;
        request->pAddrPhys = NULL;
        if (request->pLenPhys) {
            *request->pLenPhys = 0;
        }
        if (request->sizeResult) {
            *request->sizeResult = 0;
        }
        break;
    case REQUEST_READING:
    case REQUEST_READING_HEADER:
        Res_WaitStream();
        Res_Update();
        request->state = REQUEST_CANCELLED;
        break;
    case REQUEST_DONE:
    case REQUEST_CANCELLED:
        break;
    }
}

/* Is a file waiting in the queue, or being read? */
int Res_IsQueued(const char *name) {
    u32 i;

    for (i = g_resQueue.read; i != g_resQueue.write; i = (i + 1) % NUM_REQUESTS) {
        if (strcmp(g_resQueue.requests[i].name, name) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Closes the stream that all the loads here use. The prototype proves this inline and the next two, but not
   what they were called. (invented names) */
static inline void Res_CloseStream(void) {
    StreamCloseFile(0);
}

/* Is the stream module at work? An error counts too. */
static inline int Res_IsStreamBusy(void) {
    eStreamState state = StreamGetState(0, FALSE, NULL);

    return state != STREAM_IDLE;
}

/* Did it look for the file, and not find it? */
static inline int Res_IsFileMissing(void) {
    eStreamState state = StreamGetState(0, FALSE, NULL);

    return state == STREAM_ERROR_NO_SUCH_FILE;
}

/* Takes a request one step further; returns TRUE when it has ended. */
static int Res_UpdateRequest(sResRequest *request) {
    u32 fileSize;
    u32 size;

    switch (request->state) {
    case REQUEST_QUEUED:
        if (Res_IsStreamBusy()) {
            return FALSE;
        }
        Res_SetPath(request->path);
        Res_StartOpen(request->name);
        request->state = REQUEST_OPENING;
        // fall through
    case REQUEST_OPENING:
        if (Res_IsFileMissing()) {
            Res_CloseStream();
            request->state = REQUEST_DONE;
            request->dest = NULL;
            request->pAddrPhys = NULL;
            if (request->pLenPhys) {
                *request->pLenPhys = 0;
            }
            if (request->sizeResult) {
                *request->sizeResult = 0;
            }
            return TRUE;
        }
        if (Res_IsStreamBusy()) {
            return FALSE;
        }
        fileSize = StreamGetFileSize(0);
        if (request->size < fileSize && request->size) {
            *(void **)request->dest = NULL;
            Res_CloseStream();
            request->state = REQUEST_CANCELLED;
            request->dest = NULL;
            request->pAddrPhys = NULL;
            if (request->pLenPhys) {
                *request->pLenPhys = 0;
            }
            if (request->sizeResult) {
                *request->sizeResult = 0;
            }
            return TRUE;
        }
        if (request->flags & REQUEST_COMPRESSED) {
            if (request->flags & REQUEST_ALLOCATE) {
                StreamReadFile(0, 0, sizeof(sCrHeader), &g_resCrHeader);
                request->state = REQUEST_READING_HEADER;
                return FALSE;
            }
        } else if (request->flags & REQUEST_ALLOCATE) {
            if (request->size < fileSize && request->size) {
                return FALSE;
            } else {
                u32 heap = g_mem.current;
                void *block;

                // `dest` was where the caller wants the address of the block. From here on it is the block
                Mem_SetHeap(gMemMainHeap);
                block = Mem_Malloc(fileSize + sizeof(sCrFile) + 16, request->name);
                *(void **)request->dest = block;
                request->dest = block;
                Mem_SetHeap(heap);
            }
        }
        Res_StartRead(request->dest, request->pAddrPhys, request->name, request->sizeResult,
                      request->pLenPhys);
        request->state = REQUEST_READING;
        // fall through
    case REQUEST_READING:
        if (Res_IsStreamBusy()) {
            return FALSE;
        }
        Res_CloseStream();
        request->state = REQUEST_DONE;
        return TRUE;
    case REQUEST_READING_HEADER:
        if (Res_IsStreamBusy()) {
            return FALSE;
        }
        size = g_resCrHeader.size;
        if (request->size < size && request->size) {
            return FALSE;
        } else {
            u32 heap = g_mem.current;
            void *block;

            // From here on `dest` is the block, as when the file is not compressed
            Mem_SetHeap(gMemMainHeap);
            block = Mem_Malloc(size + sizeof(sCrFile) + 16, request->name);
            *(void **)request->dest = block;
            request->dest = block;
            Mem_SetHeap(heap);
        }
        Res_StartRead(request->dest, request->pAddrPhys, request->name, request->sizeResult,
                      request->pLenPhys);
        request->state = REQUEST_READING;
        break;
    case REQUEST_DONE:
    case REQUEST_CANCELLED:
        return TRUE;
    }
    return FALSE;
}

/* Queues a load into the caller's buffer; returns the request number. */
u32 Res_QueueLoadTo(void *buffer, u32 *pAddrPhys, const char *name, const char *path, u32 maxSize,
                    u32 maxPhysSz, u32 *size, u32 *pLenPhys, u32 flags) {
    sResRequest *request = &g_resQueue.requests[g_resQueue.write];

    request->dest = buffer;
    request->pAddrPhys = pAddrPhys;
    strcpy(request->name, name);
    strcpy(request->path, path);
    request->size = maxSize;
    request->maxPhysSz = maxPhysSz;
    request->flags = REQUEST_TO_BUFFER;
    if (flags & RES_QUEUE_ADD) {
        request->flags |= REQUEST_ADD;
    }
    if (flags & RES_QUEUE_ARCHIVE) {
        request->flags |= REQUEST_ARCHIVE;
    }
    if (flags & RES_QUEUE_COMPRESSED) {
        request->flags |= REQUEST_COMPRESSED;
    }
    if (flags & RES_QUEUE_UNK8) {
        request->flags |= REQUEST_UNK20;
    }
    request->state = REQUEST_QUEUED;
    request->sizeResult = size;
    request->pLenPhys = pLenPhys;
    g_resQueue.write++;
    g_resQueue.write %= NUM_REQUESTS;
    return g_resQueue.numQueued++;
}

/* Queues a load into a new block; returns the request number. */
u32 Res_QueueLoad(void **data, u32 *pAddrPhys, const char *name, const char *path, u32 maxSize, u32 maxPhysSz,
                  u32 *size, u32 *pLenPhys, u32 flags) {
    sResRequest *request = &g_resQueue.requests[g_resQueue.write];

    request->dest = data;
    request->pAddrPhys = pAddrPhys;
    strcpy(request->name, name);
    strcpy(request->path, path);
    request->size = maxSize;
    request->maxPhysSz = maxPhysSz;
    request->flags = REQUEST_ALLOCATE;
    if (flags & RES_QUEUE_ADD) {
        request->flags |= REQUEST_ADD;
    }
    if (flags & RES_QUEUE_ARCHIVE) {
        request->flags |= REQUEST_ARCHIVE;
    }
    if (flags & RES_QUEUE_COMPRESSED) {
        request->flags |= REQUEST_COMPRESSED;
    }
    if (flags & RES_QUEUE_UNK8) {
        request->flags |= REQUEST_UNK20;
    }
    request->state = REQUEST_QUEUED;
    request->sizeResult = size;
    request->pLenPhys = pLenPhys;
    g_resQueue.write++;
    g_resQueue.write %= NUM_REQUESTS;
    return g_resQueue.numQueued++;
}

/* Queues the load of a .cr file into a new block and its decompression; returns the request number. */
u32 Res_QueueLoadCompressed(void **file, u32 *pAddrPhys, void **data, u32 *pAddrFilePhys, const char *name,
                            const char *path, u32 maxSize, u32 maxPhysSz, u32 *size, u32 *pLenPhys,
                            u32 flags) {
    sResRequest *request = &g_resQueue.requests[g_resQueue.write];

    request->dest = file;
    request->pAddrPhys = pAddrPhys;
    request->data = data;
    request->pAddrFilePhys = pAddrFilePhys;
    strcpy(request->name, name);
    strcpy(request->path, path);
    request->size = maxSize;
    request->maxPhysSz = maxPhysSz;
    request->flags = REQUEST_ALLOCATE;
    if (flags & RES_QUEUE_ADD) {
        request->flags |= REQUEST_ADD;
    }
    if (flags & RES_QUEUE_ARCHIVE) {
        request->flags |= REQUEST_ARCHIVE;
    }
    request->flags |= REQUEST_COMPRESSED | REQUEST_UNK20 | REQUEST_DECOMPRESS;
    request->state = REQUEST_QUEUED;
    request->sizeResult = size;
    request->pLenPhys = pLenPhys;
    g_resQueue.write++;
    g_resQueue.write %= NUM_REQUESTS;
    return g_resQueue.numQueued++;
}

/* Serves the queue: once per frame. Returns TRUE when there is nothing left to do. */
int Res_Update(void) {
    int done = Res_UpdateRequest(&SERVED_REQUEST);
    int empty = Res_IsQueueEmpty();

    if (done && (SERVED_REQUEST.flags & REQUEST_DECOMPRESS) && SERVED_REQUEST.dest) {
        sCrFile *file = SERVED_REQUEST.dest;
        u8 *packed = file->packed;
        u8 *data = file->data;

        // `dest` already holds the file: Res_UpdateRequest() put it there. The original stores it again.
        // The compiler drops the store only after it has given out the registers, and so reads
        // g_resQueue.read again below. It can only be `dest`: no other member has both its address and its
        // value in registers here. How it was spelled is not known
        SERVED_REQUEST.dest = file;
        if (SERVED_REQUEST.data) {
            *SERVED_REQUEST.data = data;
        }
        SERVED_REQUEST.data = (void **)data;
        SERVED_REQUEST.flags &= ~REQUEST_DECOMPRESS;
        if (SERVED_REQUEST.flags & REQUEST_ADD) {
            char *name = SERVED_REQUEST.name;
            u32 hash = Res_Hash(name);

            if (!Res_FindRef(name, hash, NULL)) {
                Res_AddRef(name, SERVED_REQUEST.size, file, hash);
            }
            SERVED_REQUEST.flags &= ~REQUEST_ADD;
        }
        Cr_Queue(&file->header, data, packed);
    } else if (done && (SERVED_REQUEST.flags & REQUEST_ADD) && SERVED_REQUEST.dest) {
        char *name = SERVED_REQUEST.name;
        u32 hash = Res_Hash(name);

        if (!Res_FindRef(name, hash, NULL)) {
            Res_AddRef(name, SERVED_REQUEST.size, SERVED_REQUEST.dest, hash);
        }
        SERVED_REQUEST.flags &= ~REQUEST_ADD;
        if (SERVED_REQUEST.flags & REQUEST_ARCHIVE) {
            SERVED_REQUEST.flags &= ~REQUEST_ARCHIVE;
            Res_AddArchiveFiles(SERVED_REQUEST.dest);
        }
    }

    if (!empty && done) {
        g_resQueue.read++;
        g_resQueue.read %= NUM_REQUESTS;
        g_resQueue.numDone++;
        if (SERVED_REQUEST.state != REQUEST_DONE) {
            Res_UpdateRequest(&SERVED_REQUEST);
        }
        return FALSE;
    }
    return empty;
}

/* Has every request ended? */
int Res_IsQueueEmpty(void) {
    return g_resQueue.write == g_resQueue.read;
}

/* Completes the request being served, so that the stream is free; keeps drawing frames meanwhile. The file
   goes into the table only in the next Res_Update(). */
void Res_FinishRequest(void) {
    sResRequest *request;
    char path[RES_NAME_SIZE];

    strcpy(path, g_resPath);
    request = &SERVED_REQUEST;
    if (request->state != REQUEST_DONE && request->state != REQUEST_QUEUED) {
        gRdr_FsNoClear = 1;
        while (!Res_UpdateRequest(&SERVED_REQUEST)) {
            Rdr_EndFrame(0);
            Rdr_BeginFrame();
        }
        gRdr_FsNoClear = 0;
    }
    strcpy(g_resPath, path);
}

/* Has a request ended? */
int Res_IsRequestDone(u32 requestNum) {
    return requestNum < g_resQueue.numDone;
}

/* Completes the request being served and forgets the others. */
void Res_ResetQueue(void) {
    u32 i;

    Res_FinishRequest();
    g_resQueue.write = 0;
    g_resQueue.read = 0;
    g_resQueue.numQueued = 0;
    g_resQueue.numDone = 0;
    for (i = 0; i < NUM_REQUESTS; i++) {
        g_resQueue.requests[i].state = REQUEST_DONE;
        g_resQueue.requests[i].flags = 0;
    }
}

/* Res_LoadArchive into the caller's buffer. */
sResArchive *Res_LoadArchiveTo(void *buffer, u32 *pAddrPhys, const char *name, u32 *size, u32 *pLenPhys) {
    char path[PATH_SIZE];
    u32 fileSize;
    sResArchive *archive;
    char *fileName;
    u32 i;
    u8 *data;
    u32 hash;
    void *loaded;

    Res_FinishRequest();
    Res_FinishPath(path, name);
    if (!Res_IsCompressed(name)) {
        StreamOpenFile(0, path);
        if (StreamGetState(0, TRUE, NULL)) {
            return NULL;
        }
        fileSize = StreamGetFileSize(0);
        archive = buffer;
        StreamReadFile(0, 0, fileSize, archive);
        Res_WaitStream();
        StreamCloseFile(0);
    } else {
        archive = Res_LoadCompressed(buffer, path, &fileSize, name);
    }

    if (size) {
        *size = fileSize;
    }

    // Finds the table of the archive and adds its files to the reference table
    archive->entries = (sResArchiveEntry *)(archive + 1);
    data = (u8 *)(archive + 1) + ALIGN16(archive->numEntries * sizeof(sResArchiveEntry));
    for (i = 0; i < archive->numEntries; i++) {
        fileName = archive->entries[i].name;
        hash = Res_Hash(fileName);
        loaded = Res_FindRef(fileName, hash, NULL);
        if (!loaded) {
            Res_AddRef(fileName, archive->entries[i].size, data, hash);
        }
        data += archive->entries[i].size;
    }
    return archive;
}

/* Frees an archive and the references to its files. */
void Res_FreeArchive(sResArchive *archive) {
    u32 i;
    sResFileRef *ref;
    char *name;
    u32 hash;

    for (i = 0; i < archive->numEntries; i++) {
        name = archive->entries[i].name;
        hash = Res_Hash(name);
        ref = Res_RemoveRef(hash, name);
        if (ref) {
            Res_FreeRef(ref);
        }
    }
    Mem_Free(archive);
}

/* Drops the references to the files of an archive; its memory belongs to someone else. */
void Res_ForgetArchive(void *file) {
    u32 i;
    sResFileRef *ref;
    u32 hash;
    sResArchive *archive = file;
    char *name;

    for (i = 0; i < archive->numEntries; i++) {
        name = archive->entries[i].name;
        hash = Res_Hash(name);
        ref = Res_RemoveRef(hash, name);
        if (ref) {
            Res_FreeRef(ref);
        }
    }
}

/* Is a file in the table? */
int Res_IsLoaded(const char *name) {
    u32 hash = Res_Hash(name);
    void *data = Res_FindRef(name, hash, NULL);

    return data != NULL;
}

/* Builds the full path of a file; the disc wants upper case and a version number. */
static void Res_FinishPath(char *path, const char *name) {
    strcpy(path, g_resPath);
    strcat(path, name);
    if (strncmp(g_resPath, "cdrom", 5) == 0) {
        strcat(path, ";1");
        strupr(path + 5);
    }
}

/* Turns a name to lower case and returns its slot in the hash table. */
static u32 Res_Hash(const char *name) {
    int length;
    const char *letter = name;
    int sum = 0;

    strlwr((char *)name);
    length = strlen(name);
    if (length > HASH_LENGTH) {
        length = HASH_LENGTH;
    }
    for (; length; length--) {
        sum += *letter++;
    }
    sum %= NUM_HASHES;
    return sum;
}

/* Returns the data of a file in the table and counts the load, or NULL. */
static void *Res_FindRef(const char *name, u32 hash, u32 *size) {
    sResFileRef *ref = g_resHashes[hash];

    while (ref) {
        if (strcmp(name, ref->name) == 0) {
            if (size) {
                *size = ref->size;
            }
            ref->numLoads++;
            return ref->data;
        }
        ref = ref->next;
    }
    return NULL;
}

/* Adds a file to the table, unless the references have run out. */
static void Res_AddRef(const char *name, u32 size, void *data, u32 hash) {
    sResFileRef *ref = g_resFreeRefs;

    if (ref) {
        g_resFreeRefs = ref->next;
        strcpy(ref->name, name);
        ref->size = size;
        ref->data = data;
        ref->numLoads = 1;
        ref->next = g_resHashes[hash];
        g_resHashes[hash] = ref;
    }
}

/* Adds an archive that is already in memory, and its files. */
void Res_AddArchive(const char *name, sResArchive *archive, u32 size) {
    u32 hash = Res_Hash(name);

    if (!Res_FindRef(name, hash, NULL)) {
        Res_AddRef(name, size, archive, hash);
    }
    Res_AddArchiveFiles(archive);
}

/* Adds a file that is already in memory. */
void Res_AddFile(const char *name, void *data, u32 size) {
    u32 hash = Res_Hash(name);

    if (!Res_FindRef(name, hash, NULL)) {
        Res_AddRef(name, size, data, hash);
    }
}

/* Clears a reference and returns it to the free list, after the first one. sic: it does not look whether
   there is a first one. */
static void Res_FreeRef(sResFileRef *ref) {
    ref->name[0] = '\0';
    ref->size = 0;
    ref->data = NULL;
    ref->numLoads = 0;
    ref->next = g_resFreeRefs->next;
    g_resFreeRefs->next = ref;
}

/* Takes a file out of the table; returns its reference or NULL. */
static sResFileRef *Res_RemoveRef(u32 hash, const char *name) {
    sResFileRef *ref = g_resHashes[hash];
    sResFileRef *previous = NULL;

    while (ref) {
        if (strcmp(name, ref->name) == 0) {
            if (previous) {
                previous->next = ref->next;
            } else {
                g_resHashes[hash] = ref->next;
            }
            return ref;
        }
        previous = ref;
        ref = ref->next;
    }
    return NULL;
}

/* Does the name end in .cr? */
static int Res_IsCompressed(const char *name) {
    const char *extension;
    int difference;

    if (strlen(name) < 3) {
        return FALSE;
    }
    extension = &name[strlen(name) - 3];
    difference = strcasecmp(extension, ".cr");
    return difference == 0;
}

/* Loads and decompresses a .cr file into `buffer`, or into a new block if it is NULL. */
static void *Res_LoadCompressed(void *buffer, const char *path, u32 *size, const char *tag) {
    char crPath[1024];
    int error;
    u32 fileSize;
    void *data;

    strcpy(crPath, path);
    // guess: the name is "x.all.cr", and the file on the disc is "x.cr": 6 is the length of "all.cr"
    strcpy(&crPath[strlen(crPath) - 6], "cr");

    Res_FinishRequest();
    StreamOpenFile(0, crPath);
    error = StreamGetState(0, TRUE, NULL);
    if (error) {
        printf("Error = %d\n", error);
        return NULL;
    }

    fileSize = StreamGetFileSize(0);
    StreamReadFile(0, 0, sizeof(sCrHeader), &g_resCrHeader);
    Res_WaitStream();
    if (buffer) {
        data = buffer;
    } else {
        data = Mem_Malloc(g_resCrHeader.size, tag);
    }
    StreamReadFile(0, sizeof(sCrHeader), fileSize - sizeof(sCrHeader), data);
    Res_WaitStream();
    StreamCloseFile(0);

    Cr_DecompressInPlace(&g_resCrHeader, data);
    if (size) {
        *size = g_resCrHeader.size;
    }
    return data;
}
