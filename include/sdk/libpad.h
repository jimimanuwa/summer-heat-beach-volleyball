// libpad.h -- Sony controller library (PsIIlibpad 2.4)

#ifndef SDK_LIBPAD_H
#define SDK_LIBPAD_H

#include "common.h"

#define scePadDmaBufferMax      16          // quadwords per controller

// scePadGetState() results
#define scePadStateDiscon       0
#define scePadStateFindPad      1
#define scePadStateFindCTP1     2           // ready; a controller without scePadInfoMode data
#define scePadStateExecCmd      5
#define scePadStateStable       6           // ready
#define scePadStateError        7

// scePadGetReqState() results
#define scePadReqStateComplete  0
#define scePadReqStateFaild     1
#define scePadReqStateBusy      2

// scePadInfoMode() terms
#define InfoModeCurID           1
#define InfoModeCurExID         2
#define InfoModeCurExOffs       3
#define InfoModeIdTable         4

int scePadInit(int mode);
int scePadPortOpen(int port, int slot, void *addr);
int scePadRead(int port, int slot, unsigned char *rdata);
int scePadGetState(int port, int slot);
int scePadGetReqState(int port, int slot);
int scePadInfoAct(int port, int slot, int actno, int term);
int scePadInfoMode(int port, int slot, int term, int offs);
int scePadSetMainMode(int port, int slot, int offs, int lock);
int scePadSetActDirect(int port, int slot, const unsigned char *data);
int scePadSetActAlign(int port, int slot, const unsigned char *data);
int scePadInfoPressMode(int port, int slot);
int scePadEnterPressMode(int port, int slot);

#endif
