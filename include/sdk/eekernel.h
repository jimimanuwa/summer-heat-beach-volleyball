// eekernel.h -- EE kernel: threads, semaphores, interrupts, cache (Sony SDK names)

#ifndef SDK_EEKERNEL_H
#define SDK_EEKERNEL_H

#include "common.h"

#define INTC_VBLANK_S   2
#define INTC_VIF1       5
#define DMAC_GIF        2

#define WRITEBACK_DCACHE    0

// Ends an interrupt handler: flush the write buffer and enable interrupts again. Assembly in the SDK header
// too: no C construct gives `sync` or `ei`. SDK code of this game ends its handlers with the same pair
// (0x1fa620).
#define ExitHandler()   asm("sync.l; ei")

struct ThreadParam {
    int     status;
    void  (*entry)(void *);
    void   *stack;
    int     stackSize;
    void   *gpReg;
    int     initPriority;
    int     currentPriority;
    u32     attr;
    u32     option;
    int     waitType;
    int     waitId;
    int     wakeupCount;
};

struct SemaParam {
    int     currentCount;
    int     maxCount;
    int     initCount;
    int     numWaitThreads;
    u32     attr;
    u32     option;
};

extern void *_gp;       // linker symbol: value of $gp

int  CreateThread(struct ThreadParam *param);
int  DeleteThread(int tid);
int  StartThread(int tid, void *arg);
int  TerminateThread(int tid);
int  ChangeThreadPriority(int tid, int priority);
int  RotateThreadReadyQueue(int priority);
int  GetThreadId(void);

int  CreateSema(struct SemaParam *param);
int  DeleteSema(int sid);
int  SignalSema(int sid);
int  WaitSema(int sid);

int  AddIntcHandler(int cause, int (*handler)(int), int next);
int  RemoveIntcHandler(int cause, int hid);
int  EnableIntc(int cause);
int  DisableIntc(int cause);
int  AddDmacHandler(int channel, int (*handler)(int), int next);
int  RemoveDmacHandler(int channel, int hid);
int  EnableDmac(int channel);
int  DisableDmac(int channel);

int  DI(void);
int  EI(void);
void FlushCache(int mode);
void SyncDCache(void *begin, void *end);
void InvalidDCache(void *begin, void *end);

#endif
