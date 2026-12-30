// disp.h -- GS set-up and the interrupt handlers that show the decoded pictures

#ifndef DISP_H
#define DISP_H

#include "common.h"

void clearGsMem(int r, int g, int b, int disp_width, int disp_height);
void setImageTag(u32 *tags, void *image, int index, int image_w, int image_h);
int  vblankHandler(int val);
int  handler_endimage(int val);
void startDisplay(int waitEven);
void endDisplay(void);

#endif
