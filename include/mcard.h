// mcard.h -- memory card commands: one at a time, issued and then polled

#ifndef MCARD_H
#define MCARD_H

#include "common.h"
#include "sdk/libmc.h"

// Invented names throughout; the prefix is from the allocation tag "MCard Icon" and the archive "MCARD.ALL".

#define MCARD_PORTS         1
#define MCARD_NAME_SIZE     64
#define MCARD_GAME_DIR      "/BASLUS-20634"     // of the saved file and its icons
#define MCARD_CHECKSUM_SIZE 4                   // after the data of a saved file

// What a command came to, and the status of a card; zero until it is known
typedef enum {
    MCARD_OK            = 1,
    MCARD_FAILED        = 2,
    MCARD_UNFORMATTED   = 3,
    MCARD_UNK5          = 5,        // tested for, never set
    MCARD_UNUSABLE      = 7,        // no card, or not a PlayStation 2 one
    MCARD_NO_FILE       = 8,
    MCARD_CORRUPT       = 12,       // wrong length or checksum
    MCARD_UNK14         = 14,       // tested for, never set
    MCARD_NOT_STARTED   = 15,
    MCARD_NO_SPACE      = 19        // set by cardsys.c
} eMCardResult;

// A saved game: one file in a directory of its own, next to the icon files
typedef struct {
    char dir[MCARD_NAME_SIZE];
    char name[MCARD_NAME_SIZE];
    int  port;
    int  dataSize;                  // without the checksum that follows the data
    u8  *data;                      // room for dataSize + 4 bytes
    int  dataOnly;                  // save: the directory must exist, and its icons are kept
} sMCardFile;

typedef struct {
    int            status;          // MCARD_OK, MCARD_FAILED... Nothing reads it, nor the next two
    int            dirStale;        // `dir` is to be read again
    int            freeSpace;       // copy of `free`, taken from PlayStation 2 cards only
    int            type;            // sceMcGetInfo() writes these three
    int            free;
    int            format;
    sceMcTblGetDir dir;
    int            numDirEntries;   // 0 or 1: MCard_ReadDir(). Nothing reads it, nor the next one
    int            swapped;         // not the card of the last MCard_GetInfo()
    int            present;
} sMCard;

typedef struct {
    int    initialised;             // nothing reads it
    sMCard card[MCARD_PORTS];
    int    corruptSaves;            // save a wrong checksum; nothing sets it
} sMCardState;

extern sMCardState g_mcard;

//
// mcard.c
//
int  MCard_Init(void);
void MCard_Shutdown(void);
int  MCard_ResetCommand(void);
int  MCard_CloseCommand(void);
u32  MCard_Checksum(const u32 *data, u32 size);
int  MCard_StartCommand(int command, int arg);
int  MCard_RunCommand(int command, int arg);
int  MCard_GetCommand(int *arg);
int  MCard_Poll(int *result);

// Each of these starts its command and returns nonzero if it could. With `result` it waits for the end, and
// always returns 1: a command that could not start gives MCARD_NOT_STARTED.
int  MCard_GetInfo(int port, int *result);
int  MCard_FindFile(sMCardFile *file, int *result);
int  MCard_ReadDir(int port, int *result);
int  MCard_Format(int port, int *result);
int  MCard_Unformat(int port, int *result);
int  MCard_Delete(sMCardFile *file, int *result);
int  MCard_Save(sMCardFile *file, int *result);
int  MCard_Load(sMCardFile *file, int *result);

int  MCard_FileExistsWait(int port, const char *name);
int  MCard_DeleteFileWait(int port, const char *name);

#endif
