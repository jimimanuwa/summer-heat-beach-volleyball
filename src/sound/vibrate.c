// vibrate.c -- vibration of the controllers
//
// Names are invented.

#include "common.h"
#include "inp.h"
#include "libc.h"
#include "vibrate.h"

#define PAD_VIBRATES    0x01                // sPadVibration.flags

typedef struct {
    u8  level;                              // above 0 is all that counts: see Inp_SetVibration()
    u32 duration;                           // in milliseconds
} sVibration;

sVibration g_vibrations[NUM_VIBRATIONS] = {
    { 255, 80 },
    { 150, 80 },
    { 50, 80 },
    { 255, 500 },
    { 0, 0 }
};

sPadVibration g_padVibrations[INP_MAX_PADS];

static void Vibrate_Set(u8 pad, u32 time, u8 level, u32 duration);

/* Every controller is still, and may vibrate. */
void Vibrate_Init(void) {
    u32 i;

    for (i = 0; i < INP_MAX_PADS; i++) {
        memset(&g_padVibrations[i], 0, sizeof(g_padVibrations[i]));
        g_padVibrations[i].isAllowed = TRUE;
    }
}

/* Sends the vibration of each controller, or stops it if its time is over. */
void Vibrate_Update(u32 time) {
    u32 i;

    for (i = 0; i < INP_MAX_PADS; i++) {
        if (g_padVibrations[i].isAllowed && Inp_IsConnected(i) && (g_padVibrations[i].flags & PAD_VIBRATES)) {
            if (time > g_padVibrations[i].endTime) {
                Vibrate_Stop(i);
            } else {
                Inp_SetVibration(i, g_padVibrations[i].level);
            }
        }
    }
}

/* Starts one of the vibrations of the game (invented name). */
void Vibrate_Start(u8 pad, u32 time, eVibration vibration) {
    Vibrate_Set(pad, time, g_vibrations[vibration].level, g_vibrations[vibration].duration);
}

/* Lets a controller vibrate, or not. Nobody calls it: the profile writes the array itself (invented name). */
void Vibrate_SetAllowed(u8 pad, int isAllowed) {
    g_padVibrations[pad].isAllowed = isAllowed;
    if (!isAllowed) {
        Vibrate_Stop(pad);
    }
}

/* Starts a vibration (invented name). */
static void Vibrate_Set(u8 pad, u32 time, u8 level, u32 duration) {
    g_padVibrations[pad].flags |= PAD_VIBRATES;
    g_padVibrations[pad].level = level;
    g_padVibrations[pad].endTime = time + duration;
}

/* Stops every controller. */
void Vibrate_StopAll(void) {
    u32 i;

    for (i = 0; i < INP_MAX_PADS; i++) {
        Vibrate_Stop(i);
    }
}

/* Stops one controller (invented name). */
void Vibrate_Stop(u8 pad) {
    if (Inp_IsConnected(pad)) {
        Inp_SetVibration(pad, 0);
    }
    g_padVibrations[pad].flags &= ~PAD_VIBRATES;
}
