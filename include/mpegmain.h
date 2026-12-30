// mpegmain.h -- movie player entry point, and the objects its units share

#ifndef MPEGMAIN_H
#define MPEGMAIN_H

#include "sdk/libgraph.h"
#include "audiodec.h"
#include "strfile.h"
#include "videodec.h"
#include "vobuf.h"

extern VoBuf        voBuf;
extern StrFile      infile;
extern VideoDec     videoDec;
extern AudioDec     audioDec;
extern sceGsDBuff   db;

extern int          frd;            // fields shown with no picture ready

int  Mpeg_Play(char *name, int playAudio, int minTime, int screenX, int screenY);   // invented name
void switchThread(void);

#endif
