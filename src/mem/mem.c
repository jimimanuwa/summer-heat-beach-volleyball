// mem.c -- tagged heap allocator
//
// A heap is one block of system memory: a table of free blocks, a table of used blocks, then the memory.

#include "common.h"
#include "libc.h"
#include "mem.h"
#include "sdk/eeregs.h"

#define KB(n)               ((n) * 1024)

#define MEM_SIZE            KB(32 * 1024)       // main memory of the console
#define MEM_STACK_SIZE      KB(32)
#define MEM_PROGRAM_GAP     KB(8)               // kept free after the program
#define MEM_MAX_TAGS        1024

#define BGCOLOR_BLUE        0xffff0000

typedef struct {
    const char *name;
    u32         numUsed;
    u32         bytes;
} sMemTag;

static sMemTag s_tags[MEM_MAX_TAGS];
static u32     s_numTags;

sMem g_mem;

int gMemSmallHeap;
int gMemMainHeap;
u32 gMemPtr;
u32 gMemSize;
u32 gMemTop;

static void Mem_PrintHeap(sMemHeap *heap);
static void Mem_GetHeapFree(sMemHeap *heap, u32 *total, u32 *largest);

/* Splits main memory into the small heap and the main heap. The second argument is not used.
   (prototype name) */
void Mem_Init(u32 smallHeapSize, int unkArg1) {
    g_mem.numHeaps = 0;
    g_mem.current = 0;

    gMemTop = MEM_SIZE;
    gMemPtr = (u32)_end;
    gMemPtr += MEM_PROGRAM_GAP;

    gMemMainHeap = Mem_CreateHeap(gMemTop - gMemPtr - smallHeapSize - MEM_STACK_SIZE);
    gMemSmallHeap = Mem_CreateHeap(smallHeapSize);
    Mem_SetHeap(gMemSmallHeap);
}

/* Returns every heap to the system. Nothing calls it. (invented name) */
void Mem_Term(void) {
    sMem *mem = &g_mem;
    sMemHeap *heap;
    u32 i;

    for (i = 0; i < mem->numHeaps; i++) {
        heap = &mem->heaps[i];
        free(heap->free);
        free(heap->used);
        free((void *)heap->memory);
    }
}

/* Creates a heap of at most `size` bytes, tables included; returns its index or -1 (invented name). */
int Mem_CreateHeap(u32 size) {
    sMem *mem = &g_mem;
    u32 index = mem->numHeaps;
    sMemHeap *heap = &mem->heaps[index];
    u32 maxBlocks;

    size = ALIGN16(size);
    maxBlocks = MIN(size / 1024, MEM_MAX_BLOCKS);
    gMemSize = MIN(size, gMemTop - gMemPtr - MEM_STACK_SIZE);
    gMemSize &= ~1023;

    gMemPtr = (u32)malloc(gMemSize);
    if (gMemPtr == 0) {
        printf("ERROR: Not enough memory\n");
        printf("gMemSize %d\n", gMemSize);
    }
    if (gMemPtr == 0) {
        printf("ERROR: Not enough memory - cannot allocate heap of %d bytes (%d K)\n", gMemSize,
               gMemSize / 1024);
        while ((gMemPtr = (u32)malloc(gMemSize)) == 0) {
            gMemSize -= 1024;
        }
        printf("FIXED: Changed memory heap size allocated to %d bytes (%d K)\n", gMemSize, gMemSize / 1024);
        printf("NB. Check C:\\usr\\local\\sce\\ee\\lib\\app.cmd for increased stack size\n");
    }

    heap->free = (sMemFree *)ALIGN16(gMemPtr);
    heap->used = (sMemUsed *)((u32)heap->free + ALIGN16(maxBlocks * sizeof(sMemFree)));
    heap->memory = (u32)heap->used + ALIGN16(maxBlocks * sizeof(sMemUsed));
    // `size` is now what is left for the blocks
    size = gMemSize - ALIGN16(maxBlocks * sizeof(sMemFree)) - ALIGN16(maxBlocks * sizeof(sMemUsed));
    gMemPtr = heap->memory + size;
    heap->size = size;
    heap->maxBlocks = maxBlocks;

    if (!heap->free || !heap->used || !heap->memory) {
        free(heap->free);
        free(heap->used);
        free((void *)heap->memory);
        return -1;
    }

    heap->numUsed = 0;
    heap->numFree = 1;
    heap->free[0].size = heap->size;
    heap->free[0].address = heap->memory;
    mem->numHeaps++;
    return index;
}

/* Selects the heap that Mem_Malloc and Mem_Free work on (invented name). */
void Mem_SetHeap(u32 heap) {
    sMem *mem = &g_mem;

    mem->current = heap;
}

/* Forgets every block of the current heap (invented name). */
void Mem_ResetHeap(void) {
    sMem *mem = &g_mem;
    sMemHeap *heap = &mem->heaps[mem->current];

    heap->numUsed = 0;
    heap->numFree = 1;
    heap->free[0].size = heap->size;
    heap->free[0].address = heap->memory;
}

/* qsort callback: free blocks by address (invented name). */
static int Mem_CompareFree(const void *a, const void *b) {
    const sMemFree *freeA = a;
    const sMemFree *freeB = b;

    return freeA->address - freeB->address;
}

/* Joins the neighbouring free blocks of the current heap (invented name). */
void Mem_MergeFreeBlocks(void) {
    sMem *mem = &g_mem;
    sMemHeap *heap = &mem->heaps[mem->current];
    u32 i;
    sMemFree *block;
    sMemFree *next;

    if (heap->numFree <= 1) {
        return;
    }
    qsort(heap->free, heap->numFree, sizeof(sMemFree), Mem_CompareFree);
    for (i = 0; i < heap->numFree - 1; i++) {
again:
        block = &heap->free[i];
        next = &heap->free[i + 1];
        if (block->address + block->size == next->address) {
            block->size += next->size;
            if (i + 1 != heap->numFree - 1) {
                memcpy(next, next + 1, (heap->numFree - 1 - (i + 1)) * sizeof(sMemFree));
            }
            heap->numFree--;
            if (i < heap->numFree - 1) {
                goto again;                 // the joined block may touch the next one too
            }
        }
    }
}

/* Takes `size` bytes from the first free block that is big enough; `tag` names the owner in the log. */
void *Mem_Malloc(u32 size, const char *tag) {
    sMem *mem = &g_mem;
    sMemHeap *heap = &mem->heaps[mem->current];
    sMemFree *block;
    sMemUsed *used;
    u32 address;
    u32 i;

    size = ALIGN16(size);

    if (heap->numUsed >= heap->maxBlocks) {
        printf("Mem_Malloc failed. No free blocks.\n");
        *GS_BGCOLOR = BGCOLOR_BLUE;
        Mem_PrintLog();
        return NULL;
    }

    for (i = 0; i < heap->numFree; i++) {
        if (heap->free[i].size >= size) {
            goto found;
        }
    }

    printf("Mem_Malloc failed. No free blocks big enough to store %i bytes.\n", size);
    *GS_BGCOLOR = BGCOLOR_BLUE;
    Mem_PrintLog();
    return NULL;

found:
    block = &heap->free[i];
    used = &heap->used[heap->numUsed];

    address = block->address;
    used->size = size;
    used->address = address;
    used->tag = tag;
    if (block->size > size) {
        block->address += size;
        block->size -= size;
    } else {
        heap->numFree--;
        if (i != heap->numFree) {
            *block = heap->free[heap->numFree];
        }
    }
    heap->numUsed++;
    return (void *)address;
}

/* Mem_Malloc from a given heap (invented name). */
void *Mem_MallocFromHeap(u32 size, const char *tag, u32 heap) {
    u32 previous = g_mem.current;
    void *block;

    g_mem.current = heap;
    block = Mem_Malloc(size, tag);
    g_mem.current = previous;
    return block;
}

/* Gives a block of the current heap back; unknown addresses are ignored (invented name). */
void Mem_Free(void *block) {
    sMem *mem = &g_mem;
    sMemHeap *heap = &mem->heaps[mem->current];
    u32 i;

    for (i = 0; i < heap->numUsed; i++) {
        if (heap->used[i].address == (u32)block) {
            break;
        }
    }
    if (i == heap->numUsed) {
        return;
    }
    heap->free[heap->numFree].size = heap->used[i].size;
    heap->free[heap->numFree].address = (u32)block;
    heap->numFree++;
    heap->numUsed--;
    if (i != heap->numUsed) {
        heap->used[i] = heap->used[heap->numUsed];
    }
}

/* Adds up the free memory of every heap and finds the largest free block. Nothing calls it. (invented
   name) */
void Mem_GetFree(u32 *total, u32 *largest) {
    sMem *mem = &g_mem;
    u32 sum = 0;
    u32 max = 0;
    u32 heapTotal;
    u32 heapLargest = 0;
    u32 i;

    for (i = 0; i < mem->numHeaps; i++) {
        Mem_GetHeapFree(&mem->heaps[i], &heapTotal, &heapLargest);
        sum += heapTotal;
        if (heapLargest > max) {
            max = heapLargest;
        }
    }
    if (total) {
        *total = sum;
    }
    if (largest) {
        *largest = max;
    }
}

/* Prints every heap and who owns its blocks (invented name). */
void Mem_PrintLog(void) {
    sMem *mem = &g_mem;
    u32 i;

    printf("\n/*****************************************************************************\n");
    printf(" * Mem Log\n");
    printf(" * -------\n");
    printf(" * No. of heaps : %d\n", mem->numHeaps);
    for (i = 0; i < mem->numHeaps; i++) {
        printf(" * Heap %2d\n", i);
        printf(" * -------\n");
        Mem_PrintHeap(&mem->heaps[i]);
    }
    printf(" *****************************************************************************/\n");
}

/* Returns the log entry of a tag, adding it if it is new (invented name). */
static u32 Mem_FindTag(const char *name) {
    u32 i;

    for (i = 0; i < s_numTags; i++) {
        if (strcmp(name, s_tags[i].name) == 0) {
            break;
        }
    }
    if (i != s_numTags) {
        return i;
    } else {
        s_tags[i].name = name;
        s_tags[i].numUsed = 0;
        s_tags[i].bytes = 0;
        s_numTags++;
        return i;
    }
}

/* Prints one heap: totals, then blocks and bytes per tag (invented name). */
static void Mem_PrintHeap(sMemHeap *heap) {
    u32 freeBytes = 0;
    u32 usedBytes;
    u32 i;
    u32 tag;

    for (i = 0; i < heap->numFree; i++) {
        freeBytes += heap->free[i].size;
    }

    usedBytes = 0;
    s_numTags = 0;
    for (i = 0; i < heap->numUsed; i++) {
        usedBytes += heap->used[i].size;
        tag = Mem_FindTag(heap->used[i].tag);
        s_tags[tag].bytes += heap->used[i].size;
        s_tags[tag].numUsed++;
    }

    printf(" * Heapsize   %10d\n", heap->size);
    printf(" * Used Bytes %10d\n", usedBytes);
    printf(" * Free Bytes %10d in %d Blocks\n", freeBytes, heap->numFree);
    printf(" *\n");
    printf(" * %-32s %10s %10s\n", "TYPE", "No. Used", "Bytes");
    printf(" * %-32s %10s %10s\n", "----", "--------", "-----");
    for (i = 0; i < s_numTags; i++) {
        printf(" * %-32s %10d %10d\n", s_tags[i].name, s_tags[i].numUsed, s_tags[i].bytes);
    }
    printf(" *\n");
}

/* Adds up the free memory of a heap and finds its largest free block (invented name). */
static void Mem_GetHeapFree(sMemHeap *heap, u32 *total, u32 *largest) {
    u32 sum = 0;
    u32 max = 0;
    u32 i;

    for (i = 0; i < heap->numFree; i++) {
        sum += heap->free[i].size;
        if (heap->free[i].size > max) {
            max = heap->free[i].size;
        }
    }
    *total = sum;
    *largest = max;
}
