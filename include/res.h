// res.h -- resource files and archives (.all)

#ifndef RES_H
#define RES_H

#include "common.h"

#define RES_NAME_SIZE       64

// One file of an archive. The data of the files follows the table, in the same order.
typedef struct {
    char name[RES_NAME_SIZE];
    u32  size;
} sResArchiveEntry;

typedef struct sResArchive {
    u32               numEntries;
    sResArchiveEntry *entries;      // set on load: the table after this header
    u32               unk8[2];
} sResArchive;

// flags of the Res_Queue functions
#define RES_QUEUE_ADD           0x1     // add the file to the reference table
#define RES_QUEUE_ARCHIVE       0x2     // it is an archive: add its files too
#define RES_QUEUE_COMPRESSED    0x4     // it starts with a sCrHeader
#define RES_QUEUE_UNK8          0x8

// res.c: invented names; the `Res` prefix is from the allocation tag "sResFileRef".
void         Res_SetPath(const char *path);
char        *Res_GetPath(void);
void         Res_Init(void *refs);
void         Res_Term(void);
int          Res_WaitStream(void);
void        *Res_Load(const char *name, u32 *size, u32 *pLenPhys, void **pPhyMem, const char *tag);
void        *Res_LoadFromHost(const char *name, u32 *size, const char *tag);
sResArchive *Res_LoadArchiveFromHost(const char *name, u32 *size);
void        *Res_LoadTo(void *buffer, void *pAddrPhys, const char *name, u32 *size, u32 *pLenPhys);
void         Res_Free(const char *name);
void         Res_Forget(const char *name);
sResArchive *Res_LoadArchiveInMainHeap(const char *name, u32 *size, u32 *pLenPhys);
sResArchive *Res_LoadArchive(const char *name, u32 *size, u32 *pLenPhys);
void        *Res_LoadRaw(const char *name, u32 *size);
void         Res_AddArchiveFiles(void *file);
void         Res_CancelRequest(u32 requestNum);
int          Res_IsQueued(const char *name);
u32          Res_QueueLoadTo(void *buffer, u32 *pAddrPhys, const char *name, const char *path, u32 maxSize,
                             u32 maxPhysSz, u32 *size, u32 *pLenPhys, u32 flags);
u32          Res_QueueLoad(void **data, u32 *pAddrPhys, const char *name, const char *path, u32 maxSize,
                           u32 maxPhysSz, u32 *size, u32 *pLenPhys, u32 flags);
u32          Res_QueueLoadCompressed(void **file, u32 *pAddrPhys, void **data, u32 *pAddrFilePhys,
                                     const char *name, const char *path, u32 maxSize, u32 maxPhysSz,
                                     u32 *size, u32 *pLenPhys, u32 flags);
int          Res_Update(void);
int          Res_IsQueueEmpty(void);
void         Res_FinishRequest(void);
int          Res_IsRequestDone(u32 requestNum);
void         Res_ResetQueue(void);
sResArchive *Res_LoadArchiveTo(void *buffer, u32 *pAddrPhys, const char *name, u32 *size, u32 *pLenPhys);
void         Res_FreeArchive(sResArchive *archive);
void         Res_ForgetArchive(void *file);
int          Res_IsLoaded(const char *name);
void         Res_AddArchive(const char *name, sResArchive *archive, u32 size);
void         Res_AddFile(const char *name, void *data, u32 size);

#endif
