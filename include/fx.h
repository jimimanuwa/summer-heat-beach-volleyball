// fx.h -- the effects that draw the image of the frame over itself: glow and blur
//
// "fx_" starts the names of the files of a level that describe them. The other names are invented.

#ifndef FX_H
#define FX_H

#include "common.h"

// Each level has a file for each one
typedef enum {
    FX_NONE = -1,
    FX_NORMAL,
    FX_REPLAY,
    FX_FLYBY,
    FX_PAUSE,
    FX_BLURBACK,
    NUM_FX
} eFx;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} sFxColor;

// A file "fx_..."
typedef struct {
    f32      strength;                      // this and what follows is as in sRdrFSEffect
    u8       margin;
    u8       isFromDisplay;
    u8       isBlurred;
    u8       isAdded;
    u8       fillAlpha;                     // of the black that goes over the frame first
    sFxColor smallColors[4];
    sFxColor subtractColors[4];
    sFxColor blurColor;
    sFxColor imageColor;
} sFxFile;

extern eFx g_unpausedFx;                    // the last effect that Fx_Set() was given, but for FX_PAUSE and
                                            // FX_NONE: the end of a pause goes back to it (invented name)

void Fx_AddFile(sFxFile *file, const char *name);
void Fx_Set(eFx fx);
void Fx_Blend(eFx from, eFx to, f32 amount);
void Fx_Reset(void);
void Fx_SetStrength(f32 strength);
void Fx_Hide(void);
void Fx_Show(void);

#endif
