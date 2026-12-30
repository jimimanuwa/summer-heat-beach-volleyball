// mem.h -- tagged heap allocator

#ifndef MEM_H
#define MEM_H

#include "common.h"

#define MEM_MAX_HEAPS       16
#define MEM_MAX_BLOCKS      512             // per heap, for each of the two tables

#define ALIGN16(n)          (((n) + 15) / 16 * 16)      // the next multiple of 16, or `n` if it is one

typedef struct {
    u32 address;
    u32 size;
} sMemFree;

typedef struct {
    u32         address;
    u32         size;
    const char *tag;
} sMemUsed;

typedef struct {
    u32       size;                         // bytes left for blocks after the two tables
    u32       maxBlocks;                    // capacity of each table
    u32       numUsed;
    u32       numFree;
    sMemUsed *used;
    sMemFree *free;                         // start of the system allocation: the tables come first
    u32       memory;                       // first byte handed out
} sMemHeap;

typedef struct {
    u32      numHeaps;
    u32      current;                       // heap that Mem_Malloc and Mem_Free work on
    sMemHeap heaps[MEM_MAX_HEAPS];
} sMem;

extern char _end[];                         // end of the program, from the linker

extern sMem g_mem;

extern int gMemSmallHeap;                   // the heap current by default; its size is Mem_Init's argument
extern int gMemMainHeap;                    // everything else
extern u32 gMemPtr;                         // next free system address
extern u32 gMemSize;                        // name from the log string "gMemSize %d"
extern u32 gMemTop;                         // end of main memory

// mem.c: names are invented, after Mem_Malloc
void  Mem_Init(u32 smallHeapSize, int unkArg1);
void  Mem_Term(void);
int   Mem_CreateHeap(u32 size);
void  Mem_SetHeap(u32 heap);
void  Mem_ResetHeap(void);
void  Mem_MergeFreeBlocks(void);
void *Mem_Malloc(u32 size, const char *tag);                    // name from its own error string
void *Mem_MallocFromHeap(u32 size, const char *tag, u32 heap);
void  Mem_Free(void *block);
void  Mem_GetFree(u32 *total, u32 *largest);
void  Mem_PrintLog(void);

#endif
