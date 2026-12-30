// read.h -- callbacks of the MPEG demultiplexer

#ifndef READ_H
#define READ_H

#include "sdk/libmpeg.h"

int videoCallback(sceMpeg *mp, sceMpegCbDataStr *str, void *data);
int pcmCallback(sceMpeg *mp, sceMpegCbDataStr *str, void *data);

#endif
