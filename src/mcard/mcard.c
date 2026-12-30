// mcard.c -- memory card commands, built on Sony's libmc
//
// One command runs at a time: MCard_StartCommand() issues it, MCard_Poll() advances it until it ends.
// Every function, type and global name here is invented.

#include "common.h"
#include "libc.h"
#include "mcard.h"
#include "res.h"
#include "sjis.h"
#include "sdk/libgraph.h"
#include "sdk/libmc.h"

#define CORRUPTION          0x1234      // added to the checksum by the corruptSaves switch

#define ICON1_SIZE          63928       // of MainIcon.ICN
#define ICON_TITLE          "Summer HeatBeach Volleyball"
#define ICON_TITLE_SIZE     32
#define ICON_LINE_FEED      22          // the 11 letters of "Summer Heat", two bytes each in Shift JIS
#define ICON_TRANSPARENCY   96

// sceMcSync() modes
#define SYNC_WAIT           0
#define SYNC_POLL           1

// sceMcOpen() modes
#define FILE_UPDATE         (sceMcFileAttrReadable | sceMcFileAttrWriteable)
#define FILE_CREATE         (FILE_UPDATE | sceMcFileCreateFile)

enum {
    CMD_NONE = -1,
    CMD_GET_INFO,
    CMD_FIND_FILE,
    CMD_READ_DIR,
    CMD_FORMAT,
    CMD_UNFORMAT,
    CMD_LOAD,
    CMD_SAVE,
    CMD_DELETE
};

// What a load, a save or a delete is doing. The three share the numbering.
typedef enum {
    LOAD_OPEN = 0,
    LOAD_READ,
    LOAD_CLOSE,

    SAVE_ENTER_DIR = 0,
    SAVE_MAKE_DIR,
    SAVE_ENTER_NEW_DIR,
    SAVE_BUILD_ICON_SYS,
    SAVE_WRITE_ICON_SYS,
    SAVE_WRITE_ICON1,
    SAVE_WRITE_ICON2,
    SAVE_WRITE_ICON3,
    SAVE_SEAL_DATA,
    SAVE_WRITE_DATA,

    DELETE_ENTER_DIR = 0,
    DELETE_DONE = 3,

    CLEAN_FIND_ICON_SYS = 10,
    CLEAN_DELETE_ICON_SYS,
    CLEAN_FIND_ICON1,
    CLEAN_DELETE_ICON1,
    CLEAN_FIND_ICON2,
    CLEAN_DELETE_ICON2,
    CLEAN_FIND_ICON3,
    CLEAN_DELETE_ICON3,

    DELETE_FIND_FILE,
    DELETE_FILE,
    DELETE_FIND_DIR,
    DELETE_DIR
} eMCardState;

// g_job.step: where the file operation of the current state is
typedef enum {
    STEP_IDLE,
    STEP_CREATE,
    STEP_CREATE_WAIT,
    STEP_WRITE,
    STEP_WRITE_WAIT,
    STEP_CLOSE,
    STEP_CLOSE_WAIT,
    STEP_FIND,
    STEP_FIND_WAIT,
    STEP_DELETE,
    STEP_DELETE_WAIT,
    STEP_READ_DIR,
    STEP_READ_DIR_WAIT
} eMCardStep;

// g_lastCardType
enum {
    LAST_PS1 = 1,
    LAST_PS2,
    LAST_PS2_UNFORMATTED,
    LAST_PDA,
    LAST_UNKNOWN
};

// Look of the save in the console's browser
typedef struct {
    int   bgColor[4][4];
    float lightDir[3][4];
    float lightColor[3][4];
    float ambient[4];
} sMCardIconLook;

typedef struct {
    int open;                       // nothing reads it
    int unk04[14];
    int command;                    // CMD_NONE when idle
    int arg;                        // the port; for CMD_FIND_FILE, LOAD, SAVE and DELETE, the sMCardFile *
    int unk44;                      // 255. Nothing reads it
} sMCardRequest;

typedef struct {
    sResArchive *archive;
    void        *icon1;
    void        *icon2;             // never loaded
    void        *icon3;             // never loaded
} sMCardIcons;

// The load, save or delete in progress
typedef struct {
    eMCardState state;
    eMCardStep  step;
    int         size;               // checksum included
    u8         *data;
    int         fd;
    int         bytesRead;
    int         bytesWritten;
    int         fileExists;         // save: update the files instead of creating them
} sMCardJob;

static sMCardIconLook g_iconLook = {
    {
        {   0,  96, 128, 0 },
        {   0,  96, 128, 0 },
        { 128, 128,   0, 0 },
        { 128,  80,   0, 0 }
    },
    {
        { 0.5f, -0.5f, 0.5f, 0.0f },
        { 0.0f,  0.0f, 0.0f, 0.0f },
        { 0.0f,  0.0f, 0.0f, 0.0f }
    },
    {
        { 0.9f, 0.8f, 0.6f, 0.0f },
        { 0.4f, 0.2f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.4f, 0.0f }
    },
    { 0.5f, 0.5f, 0.5f, 0.0f }
};

sMCardState g_mcard = { 0 };
static sMCardRequest g_request = { 0 };
static sMCardIcons g_iconFiles = { 0 };
static sMCardJob g_job = { 0 };
static sceMcIconSys g_iconSys = { { 0 } };

static sMCardIcons *g_icons = &g_iconFiles;
static int g_lastCardType = -1;     // read only to report an unknown type once

static int  MCard_StartGetInfo(int port);
static int  MCard_PollGetInfo(int port, int *result);
static int  MCard_StartFindFile(sMCardFile *file);
static int  MCard_PollFindFile(sMCardFile *file, int *result);
static int  MCard_StartFormat(int port);
static int  MCard_PollFormat(int port, int *result);
static int  MCard_StartUnformat(int port);
static int  MCard_PollUnformat(int port, int *result);
static int  MCard_StartSave(sMCardFile *file);
static int  MCard_StartDelete(sMCardFile *file);
static int  MCard_PollSave(sMCardFile *file, int *result);
static int  MCard_PollDelete(sMCardFile *file, int *result);
static int  MCard_StartLoad(sMCardFile *file);
static int  MCard_PollLoad(sMCardFile *file, int *result);
static int  MCard_StartReadDir(int port);
static int  MCard_PollReadDir(int port, int *result);
static int  MCard_PollCommand(int *result);
static void MCard_BuildIconSys(sceMcIconSys *icon, int bgColor[4][4], float lightDir[3][4],
                               float lightColor[3][4], float ambient[4], const char *title, u32 transRate,
                               u16 lineFeed);
static void MCard_ExpireDirs(void);
static int  MCard_MakeDir(int port, const char *dir);
static int  MCard_ChangeDir(int port, const char *dir, char *previous);
static int  MCard_PollOk(int *ok);
static int  MCard_OpenFile(int port, const char *name, int mode);
static int  MCard_PollCreate(int *ok);
static int  MCard_WriteFile(int port, const char *name, int size, const void *data);
static int  MCard_PollWrite(int *ok);
static int  MCard_CloseFile(void);
static int  MCard_OpenExisting(int port, const char *name);
static int  MCard_PollOpen(int *ok);
static int  MCard_DeleteFile(int port, const char *name);
static int  MCard_StepWrite(int port, const char *name, int size, const void *data, int *ok);
static int  MCard_StepFind(int port, const char *name, int *ok, int *exists);
static int  MCard_StepDelete(int port, const char *name, int *ok);
static int  MCard_IssueCommand(void);

/* Starts libmc and loads the icon for saved games; returns nonzero if cards can be used. */
int MCard_Init(void) {
    int ok = FALSE;

    memset(&g_mcard, 0, sizeof(g_mcard));
    MCard_ExpireDirs();

    switch (sceMcInit()) {
    case sceMcIniSucceed:
        g_mcard.initialised = TRUE;
        ok = TRUE;
        break;
    case sceMcIniErrKernel:
        printf("Memory Cards Initialisation Failed\n");
        break;
    case sceMcIniOldMcserv:
        printf("Version of mcserv.irx is old\n");
        break;
    case sceMcIniOldMcman:
        printf("Version of mcman.irx is old\n");
        break;
    }

    if (ok) {
        ok = MCard_ResetCommand();
    }

    g_icons->archive = Res_LoadArchive("MCARD.ALL", NULL, 0);
    g_icons->icon1 = Res_Load("MainIcon.ICN", NULL, 0, 0, "MCard Icon");
    g_icons->icon2 = NULL;
    g_icons->icon3 = NULL;
    g_mcard.corruptSaves = FALSE;

    return ok;
}

/* Releases the icons. Nothing stops a command from starting after it: see MCard_CloseCommand(). */
void MCard_Shutdown(void) {
    if (g_icons->archive) {
        Res_FreeArchive(g_icons->archive);
        g_icons->archive = NULL;
        g_icons->icon1 = NULL;
        g_icons->icon2 = NULL;
        g_icons->icon3 = NULL;
    }
    MCard_CloseCommand();
    g_mcard.initialised = FALSE;
}

/* Forgets any command in progress. Always returns 1. */
int MCard_ResetCommand(void) {
    g_request.unk44 = 255;
    g_request.command = CMD_NONE;
    g_request.arg = -1;
    g_request.open = TRUE;
    return TRUE;
}

/* Should stop taking commands, but nothing reads the flag that it clears. Always returns 1. */
int MCard_CloseCommand(void) {
    g_request.open = FALSE;
    return TRUE;
}

/* Exclusive or of the words in `size` bytes. */
u32 MCard_Checksum(const u32 *data, u32 size) {
    u32 checksum = 0;
    u32 count = size / sizeof(u32);
    u32 i;

    for (i = 0; i < count; i++) {
        checksum ^= *data++;
    }
    return checksum;
}

/* Issues a command; returns nonzero if it was accepted. */
int MCard_StartCommand(int command, int arg) {
    g_request.command = command;
    g_request.arg = arg;
    return MCard_IssueCommand();
}

/* Issues a command, waits for it, and returns its result. */
int MCard_RunCommand(int command, int arg) {
    int result;

    if (!MCard_StartCommand(command, arg)) {
        return MCARD_NOT_STARTED;
    }
    while (1) {
        if (MCard_PollCommand(&result)) {
            return result;
        }
        sceGsSyncV(0);
    }
}

/* Returns the current command and its argument. */
int MCard_GetCommand(int *arg) {
    int command = g_request.command;

    *arg = g_request.arg;
    return command;
}

/* Advances the current command; returns nonzero, with its result, once it has ended. */
int MCard_Poll(int *result) {
    return MCard_PollCommand(result);
}

/* Looks at a card: kind, format, free space, and whether it was swapped. */
int MCard_GetInfo(int port, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_GET_INFO, port);
        return TRUE;
    }
    return MCard_StartCommand(CMD_GET_INFO, port);
}

/* Finds out whether a saved game exists. */
int MCard_FindFile(sMCardFile *file, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_FIND_FILE, (int)file);
        return TRUE;
    }
    return MCard_StartCommand(CMD_FIND_FILE, (int)file);
}

/* Looks for an entry in the current directory of a card: the root, until a save or a delete enters another.
 * It counts one at most, as there is room for one. Nothing calls it. */
int MCard_ReadDir(int port, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_READ_DIR, port);
        return TRUE;
    }
    return MCard_StartCommand(CMD_READ_DIR, port);
}

/* Formats a card. */
int MCard_Format(int port, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_FORMAT, port);
        return TRUE;
    }
    return MCard_StartCommand(CMD_FORMAT, port);
}

/* Removes the format of a card. */
int MCard_Unformat(int port, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_UNFORMAT, port);
        return TRUE;
    }
    return MCard_StartCommand(CMD_UNFORMAT, port);
}

/* Deletes a saved game, with its icons and its directory. */
int MCard_Delete(sMCardFile *file, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_DELETE, (int)file);
        return TRUE;
    }
    return MCard_StartCommand(CMD_DELETE, (int)file);
}

/* Writes a saved game. */
int MCard_Save(sMCardFile *file, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_SAVE, (int)file);
        return TRUE;
    }
    return MCard_StartCommand(CMD_SAVE, (int)file);
}

/* Reads a saved game. */
int MCard_Load(sMCardFile *file, int *result) {
    if (result) {
        *result = MCard_RunCommand(CMD_LOAD, (int)file);
        return TRUE;
    }
    return MCard_StartCommand(CMD_LOAD, (int)file);
}

/* Issues CMD_GET_INFO. */
static int MCard_StartGetInfo(int port) {
    if (sceMcGetInfo(port, 0, &g_mcard.card[port].type, &g_mcard.card[port].free,
                     &g_mcard.card[port].format) != 0) {
        printf("sceMcGetInfo() function failed to register\n");
        return FALSE;
    }
    return TRUE;
}

/* Files what sceMcGetInfo() found. Only a formatted PlayStation 2 card is MCARD_OK. */
static int MCard_PollGetInfo(int port, int *result) {
    sMCardState *mcard = &g_mcard;
    int info;

    if (!sceMcSync(SYNC_POLL, NULL, &info)) {
        return FALSE;
    }

    mcard->card[port].swapped = TRUE;
    switch (info) {
    case sceMcResSucceed:
        mcard->card[port].present = TRUE;
        mcard->card[port].swapped = FALSE;
        break;
    case sceMcResChangedCard:
        mcard->card[port].dirStale = TRUE;
        mcard->card[port].present = TRUE;
        break;
    case sceMcResNoFormat:
        mcard->card[port].dirStale = TRUE;
        mcard->card[port].present = TRUE;
        break;
    default:
        mcard->card[port].status = MCARD_UNUSABLE;
        *result = MCARD_UNUSABLE;
        mcard->card[port].present = FALSE;
        return TRUE;
    }

    switch (g_mcard.card[port].type) {
    case sceMcTypePS1:
        g_lastCardType = LAST_PS1;
        mcard->card[port].status = MCARD_UNUSABLE;
        *result = MCARD_UNUSABLE;
        break;
    case sceMcTypePS2:
        if (g_mcard.card[port].format) {
            g_lastCardType = LAST_PS2;
            mcard->card[port].status = MCARD_OK;
            *result = MCARD_OK;
        } else {
            mcard->card[port].status = MCARD_UNFORMATTED;
            g_lastCardType = LAST_PS2_UNFORMATTED;
            *result = MCARD_UNFORMATTED;
        }
        mcard->card[port].freeSpace = g_mcard.card[port].free;
        break;
    case sceMcTypePDA:
        mcard->card[port].status = MCARD_UNUSABLE;
        g_lastCardType = LAST_PDA;
        *result = MCARD_UNUSABLE;
        break;
    default:
        if (g_lastCardType != LAST_UNKNOWN) {
            printf("Card %d Type - Unknown\n", port);
        }
        g_lastCardType = LAST_UNKNOWN;
        mcard->card[port].status = MCARD_UNUSABLE;
        *result = MCARD_UNUSABLE;
        break;
    }
    return TRUE;
}

/* Issues CMD_FIND_FILE: opens the data file. */
static int MCard_StartFindFile(sMCardFile *file) {
    char path[MCARD_NAME_SIZE];

    strcpy(path, "/");
    strcat(path, file->dir);
    strcat(path, "/");
    strcat(path, file->name);

    if (sceMcOpen(file->port, 0, path, sceMcFileAttrWriteable) != 0) {
        printf("sceMcOpen() failed to register");
        return FALSE;
    }
    return TRUE;
}

/* Closes the data file if it could be opened. */
static int MCard_PollFindFile(sMCardFile *file, int *result) {
    int fd;
    int error;

    if (!sceMcSync(SYNC_POLL, NULL, &fd)) {
        return FALSE;
    }
    if (fd < 0) {
        *result = MCARD_NO_FILE;
    } else {
        sceMcClose(fd);
        sceMcSync(SYNC_WAIT, NULL, &error);
        *result = MCARD_OK;
    }
    return TRUE;
}

/* Issues CMD_FORMAT. */
static int MCard_StartFormat(int port) {
    sMCardState *mcard = &g_mcard;

    if (sceMcFormat(port, 0) != 0) {
        printf("sceMcFormat() function failed to register\n");
        return FALSE;
    }
    mcard->card[port].dirStale = TRUE;
    return TRUE;
}

/* Files the outcome of CMD_FORMAT. */
static int MCard_PollFormat(int port, int *result) {
    sMCardState *mcard = &g_mcard;
    int error;

    if (!sceMcSync(SYNC_POLL, NULL, &error)) {
        return FALSE;
    }
    if (error == 0) {
        mcard->card[port].dirStale = TRUE;
        mcard->card[port].status = MCARD_OK;
        *result = MCARD_OK;
    } else {
        printf("Formatting of Card %d failed\n", port);
        mcard->card[port].dirStale = TRUE;
        *result = MCARD_FAILED;
    }
    return TRUE;
}

/* Issues CMD_UNFORMAT. */
static int MCard_StartUnformat(int port) {
    sMCardState *mcard = &g_mcard;

    if (sceMcUnformat(port, 0) != 0) {
        printf("sceMcUnFormat() function failed to register\n");
        return FALSE;
    }
    mcard->card[port].dirStale = TRUE;
    return TRUE;
}

/* Files the outcome of CMD_UNFORMAT. */
static int MCard_PollUnformat(int port, int *result) {
    sMCardState *mcard = &g_mcard;
    int error;

    if (!sceMcSync(SYNC_POLL, NULL, &error)) {
        return FALSE;
    }
    if (error == 0) {
        mcard->card[port].dirStale = TRUE;
        mcard->card[port].status = MCARD_OK;
        *result = MCARD_OK;
    } else {
        printf("UnFormatting of Card %d failed\n", port);
        mcard->card[port].dirStale = TRUE;
        *result = MCARD_FAILED;
    }
    return TRUE;
}

/* Issues CMD_SAVE: enters the directory of the game. */
static int MCard_StartSave(sMCardFile *file) {
    char path[MCARD_NAME_SIZE];

    strcpy(path, "/");
    strcat(path, file->dir);
    if (!MCard_ChangeDir(file->port, path, NULL)) {
        return FALSE;
    }
    g_job.state = SAVE_ENTER_DIR;
    return TRUE;
}

/* Issues CMD_DELETE: enters the directory of the game. */
static int MCard_StartDelete(sMCardFile *file) {
    char path[MCARD_NAME_SIZE];

    strcpy(path, "/");
    strcat(path, file->dir);
    if (!MCard_ChangeDir(file->port, path, NULL)) {
        return FALSE;
    }
    g_job.state = DELETE_ENTER_DIR;
    return TRUE;
}

/* Writes the icons and the data file. Icons already there are deleted first, unless `dataOnly` keeps them.
 * Only the first icon is written: nothing leads to the states of the other two. */
static int MCard_PollSave(sMCardFile *file, int *result) {
    char path[MCARD_NAME_SIZE];
    int ok;
    int exists;
    u32 checksum;
    sMCardIconLook *look = &g_iconLook;

    switch (g_job.state) {
    case SAVE_ENTER_DIR:
        g_job.fileExists = FALSE;
        if (!MCard_PollOk(&ok)) {
            return FALSE;
        }
        if (!ok) {
            if (file->dataOnly) {
                *result = MCARD_FAILED;
                return TRUE;
            }
            strcpy(path, "/");
            strcat(path, file->dir);
            if (!MCard_MakeDir(file->port, path)) {
                *result = MCARD_FAILED;
                return TRUE;
            }
            g_job.state = SAVE_MAKE_DIR;
            return FALSE;
        }
        if (file->dataOnly) {
            g_job.state = SAVE_SEAL_DATA;
            g_job.fileExists = TRUE;
            return FALSE;
        }
        g_job.step = STEP_FIND;
        g_job.state = CLEAN_FIND_ICON_SYS;
        return FALSE;

    case SAVE_MAKE_DIR:
        if (!MCard_PollOk(&ok)) {
            return FALSE;
        }
        if (!ok) {
            *result = MCARD_FAILED;
            return TRUE;
        }
        strcpy(path, "/");
        strcat(path, file->dir);
        if (!MCard_ChangeDir(file->port, path, NULL)) {
            *result = MCARD_FAILED;
            return TRUE;
        }
        g_job.state = SAVE_ENTER_NEW_DIR;
        return FALSE;

    case SAVE_ENTER_NEW_DIR:
        if (!MCard_PollOk(&ok)) {
            return FALSE;
        }
        if (ok) {
            g_job.state = SAVE_BUILD_ICON_SYS;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case SAVE_BUILD_ICON_SYS:
        MCard_BuildIconSys(&g_iconSys, look->bgColor, look->lightDir, look->lightColor, look->ambient,
                           ICON_TITLE, ICON_TRANSPARENCY, ICON_LINE_FEED);
        g_job.step = STEP_CREATE;
        g_job.state = SAVE_WRITE_ICON_SYS;
        return FALSE;

    case SAVE_WRITE_ICON_SYS:
        if (!MCard_StepWrite(file->port, "icon.sys", sizeof(g_iconSys), &g_iconSys, &ok)) {
            return FALSE;
        }
        if (ok) {
            g_job.step = STEP_CREATE;
            g_job.state = SAVE_WRITE_ICON1;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case SAVE_WRITE_ICON1:
        if (!MCard_StepWrite(file->port, "ICON1.ICO", ICON1_SIZE, g_icons->icon1, &ok)) {
            return FALSE;
        }
        if (ok) {
            g_job.state = SAVE_SEAL_DATA;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case SAVE_WRITE_ICON2:
        if (!MCard_StepWrite(file->port, "ICON2.ICO", 0, g_icons->icon2, &ok)) {
            return FALSE;
        }
        if (ok) {
            g_job.step = STEP_CREATE;
            g_job.state = SAVE_WRITE_ICON3;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case SAVE_WRITE_ICON3:
        if (!MCard_StepWrite(file->port, "ICON3.ICO", 0, g_icons->icon3, &ok)) {
            return FALSE;
        }
        if (ok) {
            g_job.state = SAVE_SEAL_DATA;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case SAVE_SEAL_DATA:
        g_job.size = file->dataSize + MCARD_CHECKSUM_SIZE;
        g_job.data = file->data;
        checksum = MCard_Checksum((u32 *)file->data, file->dataSize);
        if (g_mcard.corruptSaves) {
            checksum += CORRUPTION;
        }
        *(u32 *)(g_job.data + file->dataSize) = checksum;
        g_job.step = STEP_CREATE;
        g_job.state = SAVE_WRITE_DATA;
        return FALSE;

    case SAVE_WRITE_DATA:
        if (!MCard_StepWrite(file->port, file->name, g_job.size, g_job.data, &ok)) {
            return FALSE;
        }
        g_job.data = NULL;
        if (!ok) {
            *result = MCARD_FAILED;
        } else {
            *result = MCARD_OK;
        }
        return TRUE;

    case CLEAN_FIND_ICON_SYS:
        if (!MCard_StepFind(file->port, "icon.sys", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON_SYS;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = CLEAN_FIND_ICON1;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON_SYS:
        if (!MCard_StepDelete(file->port, "icon.sys", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = CLEAN_FIND_ICON1;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON1:
        if (!MCard_StepFind(file->port, "ICON1.ICO", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON1;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = CLEAN_FIND_ICON2;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON1:
        if (!MCard_StepDelete(file->port, "ICON1.ICO", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = CLEAN_FIND_ICON2;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON2:
        if (!MCard_StepFind(file->port, "ICON2.ICO", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON2;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = CLEAN_FIND_ICON3;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON2:
        if (!MCard_StepDelete(file->port, "ICON2.ICO", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = CLEAN_FIND_ICON3;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON3:
        if (!MCard_StepFind(file->port, "ICON3.ICO", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON3;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = SAVE_BUILD_ICON_SYS;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON3:
        if (!MCard_StepDelete(file->port, "ICON3.ICO", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = SAVE_BUILD_ICON_SYS;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    default:
        break;
    }
    return FALSE;
}

/* Deletes the icons, the data file and then their directory. */
static int MCard_PollDelete(sMCardFile *file, int *result) {
    char path[MCARD_NAME_SIZE];             // made below, and never read
    int ok;
    int exists;

    strcpy(path, "../");
    strcat(path, file->dir);

    switch (g_job.state) {
    case DELETE_ENTER_DIR:
        if (!MCard_PollOk(&ok)) {
            return FALSE;
        }
        if (ok) {
            g_job.step = STEP_FIND;
            g_job.state = CLEAN_FIND_ICON_SYS;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON_SYS:
        if (!MCard_StepFind(file->port, "icon.sys", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON_SYS;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = CLEAN_FIND_ICON1;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON_SYS:
        if (!MCard_StepDelete(file->port, "icon.sys", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = CLEAN_FIND_ICON1;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON1:
        if (!MCard_StepFind(file->port, "ICON1.ICO", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON1;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = CLEAN_FIND_ICON2;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON1:
        if (!MCard_StepDelete(file->port, "ICON1.ICO", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = CLEAN_FIND_ICON2;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON2:
        if (!MCard_StepFind(file->port, "ICON2.ICO", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON2;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = CLEAN_FIND_ICON3;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON2:
        if (!MCard_StepDelete(file->port, "ICON2.ICO", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = CLEAN_FIND_ICON3;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_FIND_ICON3:
        if (!MCard_StepFind(file->port, "ICON3.ICO", &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = CLEAN_DELETE_ICON3;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = DELETE_FIND_FILE;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case CLEAN_DELETE_ICON3:
        if (!MCard_StepDelete(file->port, "ICON3.ICO", &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = DELETE_FIND_FILE;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case DELETE_FIND_FILE:
        if (!MCard_StepFind(file->port, file->name, &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = DELETE_FILE;
                g_job.step = STEP_DELETE;
            } else {
                g_job.state = DELETE_FIND_DIR;
                g_job.step = STEP_FIND;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case DELETE_FILE:
        if (!MCard_StepDelete(file->port, file->name, &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            g_job.state = DELETE_FIND_DIR;
            g_job.step = STEP_FIND;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case DELETE_FIND_DIR:
        if (!MCard_StepFind(file->port, file->dir, &ok, &exists)) {
            return FALSE;
        }
        if (ok == 1) {
            if (exists == 1) {
                g_job.state = DELETE_DIR;
                g_job.step = STEP_DELETE;
            } else {
                *result = MCARD_OK;
                g_job.state = DELETE_DONE;
                return TRUE;
            }
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }
        return FALSE;

    case DELETE_DIR:
        if (!MCard_StepDelete(file->port, file->dir, &ok)) {
            return FALSE;
        }
        if (ok == 1) {
            *result = MCARD_OK;
            g_job.state = DELETE_DONE;
            return TRUE;
        } else {
            *result = MCARD_FAILED;
            return TRUE;
        }

    default:
        break;
    }
    return FALSE;
}

/* Issues CMD_LOAD: opens the data file. */
static int MCard_StartLoad(sMCardFile *file) {
    char path[MCARD_NAME_SIZE];

    strcpy(path, "/");
    strcat(path, file->dir);
    strcat(path, "/");
    strcat(path, file->name);

    if (sceMcOpen(file->port, 0, path, sceMcFileAttrReadable) != 0) {
        return FALSE;
    }
    g_job.state = LOAD_OPEN;
    return TRUE;
}

/* Reads the data file and verifies its checksum. */
static int MCard_PollLoad(sMCardFile *file, int *result) {
    int error;
    u32 checksum;

    switch (g_job.state) {
    case LOAD_OPEN:
        if (sceMcSync(SYNC_POLL, NULL, &g_job.fd)) {
            if (g_job.fd < 0) {
                *result = MCARD_FAILED;
                return TRUE;
            }
            g_job.data = file->data;
            g_job.size = file->dataSize + MCARD_CHECKSUM_SIZE;
            memset(g_job.data, 0, g_job.size);
            if (sceMcRead(g_job.fd, g_job.data, file->dataSize + MCARD_CHECKSUM_SIZE) != 0) {
                sceMcClose(g_job.fd);
                g_job.data = NULL;
                *result = MCARD_FAILED;
                return TRUE;
            }
            g_job.state = LOAD_READ;
        }
        break;

    case LOAD_READ:
        if (sceMcSync(SYNC_POLL, NULL, &g_job.bytesRead)) {
            if (sceMcClose(g_job.fd) != 0) {
                *result = MCARD_FAILED;
                g_job.data = NULL;
                return TRUE;
            }
            g_job.state = LOAD_CLOSE;
            return FALSE;
        }
        break;

    case LOAD_CLOSE:
        if (sceMcSync(SYNC_POLL, NULL, &error)) {
            if (error != 0) {
                *result = MCARD_FAILED;
                g_job.data = NULL;
                return TRUE;
            }
            if (g_job.bytesRead != g_job.size) {
                *result = MCARD_CORRUPT;
                return TRUE;
            }
            checksum = MCard_Checksum((u32 *)g_job.data, g_job.bytesRead - MCARD_CHECKSUM_SIZE);
            if (*(u32 *)(g_job.data + g_job.size - MCARD_CHECKSUM_SIZE) == checksum) {
                *result = MCARD_OK;
            } else {
                *result = MCARD_CORRUPT;
            }
            g_job.data = NULL;
            return TRUE;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

/* Issues CMD_READ_DIR. The table holds one entry, whatever the directory has. */
static int MCard_StartReadDir(int port) {
    sMCardState *mcard = &g_mcard;
    char path[32];

    sprintf(path, "*");
    mcard->card[port].numDirEntries = sceMcGetDir(port, 0, path, 0, 1, &mcard->card[port].dir);
    if (mcard->card[port].numDirEntries < 0) {
        printf("Reading Directory Table Function for Card %d failed to register\n", port);
        mcard->card[port].numDirEntries = 0;
        return FALSE;
    }
    return TRUE;
}

/* Files the outcome of CMD_READ_DIR. */
static int MCard_PollReadDir(int port, int *result) {
    sMCardState *mcard = &g_mcard;
    int count;

    if (!sceMcSync(SYNC_POLL, NULL, &count)) {
        return FALSE;
    }
    if (count >= 0) {
        mcard->card[port].numDirEntries = count;
        mcard->card[port].dirStale = FALSE;
        *result = MCARD_OK;
    } else {
        printf("Reading Directory Table for Card %d failed\n", port);
        mcard->card[port].numDirEntries = 0;
        *result = MCARD_FAILED;
    }
    return TRUE;
}

/* Advances the current command; once it has ended, makes room for the next. */
static int MCard_PollCommand(int *result) {
    int arg;
    int command = MCard_GetCommand(&arg);
    int done = FALSE;

    switch (command) {
    case CMD_GET_INFO:
        done = MCard_PollGetInfo(arg, result);
        break;
    case CMD_FIND_FILE:
        done = MCard_PollFindFile((sMCardFile *)arg, result);
        break;
    case CMD_READ_DIR:
        done = MCard_PollReadDir(arg, result);
        break;
    case CMD_FORMAT:
        done = MCard_PollFormat(arg, result);
        break;
    case CMD_UNFORMAT:
        done = MCard_PollUnformat(arg, result);
        break;
    case CMD_LOAD:
        done = MCard_PollLoad((sMCardFile *)arg, result);
        break;
    case CMD_SAVE:
        done = MCard_PollSave((sMCardFile *)arg, result);
        break;
    case CMD_DELETE:
        done = MCard_PollDelete((sMCardFile *)arg, result);
        break;
    }
    if (done) {
        g_request.command = CMD_NONE;
        g_request.arg = -1;
    }
    return done;
}

/* Fills in icon.sys. `lineFeed` is the byte offset in the converted title at which its second line starts. */
static void MCard_BuildIconSys(sceMcIconSys *icon, int bgColor[4][4], float lightDir[3][4],
                               float lightColor[3][4], float ambient[4], const char *title, u32 transRate,
                               u16 lineFeed) {
    memset(icon, 0, sizeof(*icon));
    strcpy(icon->Head, "PS2D");
    strncpy(icon->TitleName, title, ICON_TITLE_SIZE);
    Sjis_FromAscii(title, (u16 *)icon->TitleName, ICON_TITLE_SIZE);
    icon->OffsLF = lineFeed;
    icon->TransRate = transRate;
    memcpy(icon->BgColor, bgColor, sizeof(icon->BgColor));
    memcpy(icon->LightDir, lightDir, sizeof(icon->LightDir));
    memcpy(icon->LightColor, lightColor, sizeof(icon->LightColor));
    memcpy(icon->Ambient, ambient, sizeof(icon->Ambient));
    strcpy(icon->FnameView, "ICON1.ICO");
    strcpy(icon->FnameCopy, "ICON1.ICO");
    strcpy(icon->FnameDel, "ICON1.ICO");
}

/* Waits to find out whether a file can be opened. Nothing calls it. */
int MCard_FileExistsWait(int port, const char *name) {
    int fd;
    int error;

    if (sceMcOpen(port, 0, name, sceMcFileAttrWriteable) != 0) {
        printf("sceMcOpen() failed to register");
        return FALSE;
    }
    sceMcSync(SYNC_WAIT, NULL, &fd);
    if (fd < 0) {
        return FALSE;
    }
    sceMcClose(fd);
    sceMcSync(SYNC_WAIT, NULL, &error);
    return error == 0;
}

/* Deletes a file and waits for the outcome. Nothing calls it. */
int MCard_DeleteFileWait(int port, const char *name) {
    int error;

    if (sceMcDelete(port, 0, name) != 0) {
        printf("sceMcDelete() failed to register");
        return FALSE;
    }
    sceMcSync(SYNC_WAIT, NULL, &error);
    return error == 0;
}

/* Marks the directory of every card as out of date. */
static void MCard_ExpireDirs(void) {
    u32 i;

    for (i = 0; i < MCARD_PORTS; i++) {
        g_mcard.card[i].dirStale = TRUE;
    }
}

/* Starts creating a directory. */
static int MCard_MakeDir(int port, const char *dir) {
    if (sceMcMkdir(port, 0, dir) != 0) {
        printf("sceMcMkdir() failed to register\n");
        return FALSE;
    }
    return TRUE;
}

/* Starts entering a directory. */
static int MCard_ChangeDir(int port, const char *dir, char *previous) {
    if (sceMcChdir(port, 0, dir, previous) != 0) {
        printf("Changing to Directory %s on Card %d failed\n", dir, port);
        return FALSE;
    }
    return TRUE;
}

/* Polls a libmc call that returns zero on success. */
static int MCard_PollOk(int *ok) {
    int error;

    if (!sceMcSync(SYNC_POLL, NULL, &error)) {
        return FALSE;
    }
    *ok = error == 0;
    return TRUE;
}

/* Starts opening a file to write it. */
static int MCard_OpenFile(int port, const char *name, int mode) {
    return sceMcOpen(port, 0, name, mode) == 0;
}

/* Keeps the descriptor of MCard_OpenFile(). */
static int MCard_PollCreate(int *ok) {
    int fd;

    if (!sceMcSync(SYNC_POLL, NULL, &fd)) {
        return FALSE;
    }
    if (fd < 0) {
        *ok = FALSE;
    } else {
        g_job.fd = fd;
        *ok = TRUE;
    }
    return TRUE;
}

/* Starts writing to the open file; `port` and `name` are not needed. */
static int MCard_WriteFile(int port, const char *name, int size, const void *data) {
    return sceMcWrite(g_job.fd, data, size) == 0;
}

/* Keeps the byte count of MCard_WriteFile(). */
static int MCard_PollWrite(int *ok) {
    int count;

    if (!sceMcSync(SYNC_POLL, NULL, &count)) {
        return FALSE;
    }
    if (count < 0) {
        *ok = FALSE;
    } else {
        g_job.bytesWritten = count;
        *ok = TRUE;
    }
    return TRUE;
}

/* Starts closing the open file. */
static int MCard_CloseFile(void) {
    return sceMcClose(g_job.fd) == 0;
}

/* Starts opening a file that should exist. */
static int MCard_OpenExisting(int port, const char *name) {
    return sceMcOpen(port, 0, name, sceMcFileAttrWriteable) == 0;
}

/* Keeps the descriptor of MCard_OpenExisting(). */
static int MCard_PollOpen(int *ok) {
    int fd;

    if (!sceMcSync(SYNC_POLL, NULL, &fd)) {
        return FALSE;
    }
    if (fd < 0) {
        *ok = FALSE;
    } else {
        g_job.fd = fd;
        *ok = TRUE;
    }
    return TRUE;
}

/* Starts deleting a file or an empty directory. */
static int MCard_DeleteFile(int port, const char *name) {
    return sceMcDelete(port, 0, name) == 0;
}

/* Writes a whole file, then reads the directory entry of the game; returns nonzero once it has ended. */
static int MCard_StepWrite(int port, const char *name, int size, const void *data, int *ok) {
    int done = FALSE;
    int count;

    switch (g_job.step) {
    case STEP_CREATE:
        if (!MCard_OpenFile(port, name, !g_job.fileExists ? FILE_CREATE : FILE_UPDATE)) {
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_CREATE_WAIT;
            done = FALSE;
        }
        break;
    case STEP_CREATE_WAIT:
        if (!MCard_PollCreate(ok)) {
            done = FALSE;
        } else if (*ok == 1) {
            g_job.step = STEP_WRITE;
            done = FALSE;
        } else {
            done = TRUE;
        }
        break;
    case STEP_WRITE:
        if (!MCard_WriteFile(port, name, size, data)) {
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_WRITE_WAIT;
            done = FALSE;
        }
        break;
    case STEP_WRITE_WAIT:
        if (!MCard_PollWrite(ok)) {
            done = FALSE;
        } else if (*ok == 1 && g_job.bytesWritten == size) {
            g_job.step = STEP_CLOSE;
            done = FALSE;
        } else {
            *ok = FALSE;
            done = TRUE;
        }
        break;
    case STEP_CLOSE:
        if (!MCard_CloseFile()) {
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_CLOSE_WAIT;
            done = FALSE;
        }
        break;
    case STEP_CLOSE_WAIT:
        if (!MCard_PollOk(ok)) {
            done = FALSE;
        } else {
            g_job.step = STEP_READ_DIR;
            done = FALSE;
        }
        break;
    case STEP_READ_DIR:
        if (sceMcGetDir(port, 0, MCARD_GAME_DIR, 0, 1, &g_mcard.card[port].dir) < 0) {
            memset(&g_mcard.card[port].dir, 0, sizeof(g_mcard.card[port].dir));
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_READ_DIR_WAIT;
            done = FALSE;
        }
        break;
    case STEP_READ_DIR_WAIT:
        if (!sceMcSync(SYNC_POLL, NULL, &count)) {
            done = FALSE;
        } else {
            *ok = count >= 0;
            g_job.step = STEP_IDLE;
            done = TRUE;
        }
        break;
    case STEP_IDLE:
    default:
        break;
    }
    return done;
}

/* Finds out whether a file can be opened; returns nonzero once it has ended. */
static int MCard_StepFind(int port, const char *name, int *ok, int *exists) {
    int done = FALSE;

    switch (g_job.step) {
    case STEP_FIND:
        if (!MCard_OpenExisting(port, name)) {
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_FIND_WAIT;
            done = FALSE;
        }
        break;
    case STEP_FIND_WAIT:
        if (!MCard_PollOpen(ok)) {
            done = FALSE;
        } else if (*ok == 1) {
            g_job.step = STEP_CLOSE;
            done = FALSE;
        } else {
            done = TRUE;
            *ok = TRUE;
            *exists = FALSE;
        }
        break;
    case STEP_CLOSE:
        if (!MCard_CloseFile()) {
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_CLOSE_WAIT;
            done = FALSE;
        }
        break;
    case STEP_CLOSE_WAIT:
        if (!MCard_PollOk(ok)) {
            done = FALSE;
        } else {
            g_job.step = STEP_IDLE;
            *exists = TRUE;
            done = TRUE;
        }
        break;
    case STEP_IDLE:
    default:
        break;
    }
    return done;
}

/* Deletes a file; returns nonzero once it has ended. */
static int MCard_StepDelete(int port, const char *name, int *ok) {
    int done = FALSE;

    switch (g_job.step) {
    case STEP_DELETE:
        if (!MCard_DeleteFile(port, name)) {
            *ok = FALSE;
            done = TRUE;
        } else {
            g_job.step = STEP_DELETE_WAIT;
        }
        break;
    case STEP_DELETE_WAIT:
        if (MCard_PollOk(ok)) {
            g_job.step = STEP_IDLE;
            done = TRUE;
        }
        break;
    case STEP_IDLE:
    default:
        break;
    }
    return done;
}

/* Starts the requested command; returns nonzero if it was accepted. */
static int MCard_IssueCommand(void) {
    int arg;
    int command = MCard_GetCommand(&arg);
    int started = FALSE;

    switch (command) {
    case CMD_GET_INFO:
        started = MCard_StartGetInfo(arg);
        break;
    case CMD_FIND_FILE:
        started = MCard_StartFindFile((sMCardFile *)arg);
        break;
    case CMD_READ_DIR:
        started = MCard_StartReadDir(arg);
        break;
    case CMD_FORMAT:
        started = MCard_StartFormat(arg);
        break;
    case CMD_UNFORMAT:
        started = MCard_StartUnformat(arg);
        break;
    case CMD_LOAD:
        started = MCard_StartLoad((sMCardFile *)arg);
        break;
    case CMD_SAVE:
        started = MCard_StartSave((sMCardFile *)arg);
        break;
    case CMD_DELETE:
        started = MCard_StartDelete((sMCardFile *)arg);
        break;
    }
    return started;
}
