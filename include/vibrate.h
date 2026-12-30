// vibrate.h -- vibration of the controllers (every name is invented)

#ifndef VIBRATE_H
#define VIBRATE_H

#include "common.h"
#include "inp.h"

// Vibrate_Start(): how strong, and for how long. The strength gets lost on the way: see Inp_SetVibration().
// The first three are the same on the controller
typedef enum {
    VIBRATE_STRONG,
    VIBRATE_MEDIUM,
    VIBRATE_WEAK,
    VIBRATE_LONG,
    VIBRATE_NONE,
    NUM_VIBRATIONS
} eVibration;

typedef struct {
    u8  isAllowed;                          // by the options of the profile
    u8  flags;
    u8  level;
    u32 endTime;
} sPadVibration;

extern sPadVibration g_padVibrations[INP_MAX_PADS];

void Vibrate_Init(void);
void Vibrate_Update(u32 time);
void Vibrate_StopAll(void);
void Vibrate_Start(u8 pad, u32 time, eVibration vibration);
void Vibrate_SetAllowed(u8 pad, int isAllowed);
void Vibrate_Stop(u8 pad);

#endif
