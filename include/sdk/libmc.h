// libmc.h -- Sony memory card library (PsIIlibmc 2.4)

#ifndef LIBMC_H
#define LIBMC_H

// sceMcInit() results
#define sceMcIniSucceed     0
#define sceMcIniErrKernel   (-101)
#define sceMcIniOldMcserv   (-120)
#define sceMcIniOldMcman    (-121)

// sceMcGetInfo() results
#define sceMcResSucceed     0
#define sceMcResChangedCard (-1)    // another card, formatted
#define sceMcResNoFormat    (-2)    // another card, not formatted

// sceMcGetInfo() card types
#define sceMcTypeNoCard     0
#define sceMcTypePS1        1
#define sceMcTypePS2        2
#define sceMcTypePDA        3

// sceMcOpen() modes, also found in AttrFile
#define sceMcFileAttrReadable   0x0001
#define sceMcFileAttrWriteable  0x0002
#define sceMcFileCreateFile     0x0200

typedef struct {
    unsigned char  Resv2;
    unsigned char  Sec;
    unsigned char  Min;
    unsigned char  Hour;
    unsigned char  Day;
    unsigned char  Month;
    unsigned short Year;
} sceMcStDateTime;

typedef struct {
    sceMcStDateTime _Create;
    sceMcStDateTime _Modify;
    unsigned int    FileSizeByte;
    unsigned short  AttrFile;
    unsigned short  Reserve1;
    unsigned int    Reserve2;
    unsigned int    PdaAplNo;
    unsigned char   EntryName[32];
} sceMcTblGetDir __attribute__((aligned(64)));

// Contents of icon.sys
typedef struct {
    unsigned char  Head[4];         // "PS2D"
    unsigned short Reserv1;
    unsigned short OffsLF;          // offset of the second line in TitleName
    unsigned int   Reserv2;
    unsigned int   TransRate;
    int            BgColor[4][4];
    float          LightDir[3][4];
    float          LightColor[3][4];
    float          Ambient[4];
    unsigned char  TitleName[68];   // Shift JIS
    unsigned char  FnameView[64];
    unsigned char  FnameCopy[64];
    unsigned char  FnameDel[64];
    unsigned char  Reserve3[512];
} sceMcIconSys;

int sceMcInit(void);
int sceMcOpen(int port, int slot, const char *name, int mode);
int sceMcMkdir(int port, int slot, const char *name);
int sceMcClose(int fd);
int sceMcRead(int fd, void *buffer, int size);
int sceMcWrite(int fd, const void *buffer, int size);
int sceMcSync(int mode, int *command, int *result);     // mode 0 waits; 1 polls, and returns 0 while busy
int sceMcGetInfo(int port, int slot, int *type, int *free, int *format);
int sceMcGetDir(int port, int slot, const char *name, unsigned int mode, int maxEntries,
                sceMcTblGetDir *table);
int sceMcChdir(int port, int slot, const char *path, char *currentPath);
int sceMcFormat(int port, int slot);
int sceMcDelete(int port, int slot, const char *name);
int sceMcUnformat(int port, int slot);

#endif
