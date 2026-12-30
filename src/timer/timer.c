// timer.c -- game clock, counted in horizontal blanks by EE timer 1

#include "common.h"
#include "timer.h"
#include "sdk/eeregs.h"
#include "sdk/libgraph.h"

// T1_MODE
#define T_MODE_CLKS_HBLANK  3               // count horizontal blanks
#define T_MODE_CUE          0x80            // count enable

#define MS_PER_LINE(fieldsPerSecond, linesPerField)     (1000.0f / ((fieldsPerSecond) * (linesPerField)))

sTimer g_timer;

/* Starts the clock at zero (invented name). */
void Timer_Init(int videoMode) {
    *T1_MODE = T_MODE_CLKS_HBLANK;
    *T1_COUNT = 0;
    *T1_MODE = T_MODE_CLKS_HBLANK | T_MODE_CUE;

    g_timer.lastCount = 0;
    g_timer.running = TRUE;
    g_timer.numLines = 0;
    g_timer.milliseconds = 0;
    if (videoMode == SCE_GS_NTSC) {
        g_timer.msPerLine = MS_PER_LINE(59.94f, 262.5f);
    } else {
        g_timer.msPerLine = MS_PER_LINE(50.0f, 312.5f);
    }
}

/* Timer_Pause() as a function (invented name). Nothing calls it. */
void Timer_Stop(void) {
    Timer_Pause();
}
