// timer.h -- game clock, counted in horizontal blanks

#ifndef TIMER_H
#define TIMER_H

#include "common.h"
#include "sdk/eeregs.h"

typedef struct {
    u32 numLines;                   // horizontal blanks since Timer_Init
    u32 milliseconds;               // the same time, refreshed once per frame
    int running;
    u16 lastCount;                  // T1_COUNT when numLines was last updated
    f32 msPerLine;
} sTimer;

extern sTimer g_timer;

// timer.c: invented names
void Timer_Init(int videoMode);     // SCE_GS_NTSC or SCE_GS_PAL
void Timer_Stop(void);

/* Returns the time, as of the last Timer_Update() (invented name). */
static inline u32 Timer_GetTime(void) {
    return g_timer.milliseconds;
}

/* Freezes the clock: from now on the two below do nothing (invented name). */
static inline void Timer_Pause(void) {
    g_timer.running = FALSE;
}

/* Counts the lines since the last call (invented name). To be called before T1_COUNT wraps around. */
static inline void Timer_Update(void) {
    sTimer *timer = &g_timer;
    u16 count;
    u16 lines;

    if (timer->running) {
        count = *T1_COUNT;
        lines = count - timer->lastCount;
        timer->lastCount = count;
        timer->numLines += lines;
        timer->milliseconds = timer->msPerLine * timer->numLines;
    }
}

/* Counts the lines since the last call, as Timer_Update() does, but leaves the time alone. */
static inline void Timer_CountLines(void) {
    sTimer *timer = &g_timer;
    u16 count;
    u16 lines;

    if (timer->running) {
        count = *T1_COUNT;
        lines = count - timer->lastCount;
        timer->lastCount = count;
        timer->numLines += lines;
    }
}

#endif
