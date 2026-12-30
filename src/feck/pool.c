// pool.c -- pools of objects of one size, and the lists that the objects are linked in
//
// Every name is invented, after the tags of the pools ("Menu Pool"...).

#include "libc.h"
#include "mem.h"
#include "pool.h"

/* Allocates the elements of a pool in the heap in use, and links them as free. They are cleared here only: an
   object that is created again keeps what the last one left. What the pool had before is not freed, and
   `numElements` must not be 0. */
void Pool_Init(sPool *pool, u16 elementSize, u16 numElements, const char *tag) {
    u32 size = numElements * elementSize;
    sPoolNode *node;
    sPoolNode *prev;

    pool->elements = Mem_Malloc(size, tag);
    memset(pool->elements, 0, size);
    pool->numUsed = 0;
    pool->numFree = numElements;
    pool->free = pool->elements;
    prev = NULL;
    node = pool->free;
    do {
        void *next = (u8 *)node + elementSize;

        node->prev = prev;
        node->next = next;
        prev = node;
        node = next;
        numElements--;
    } while (numElements);
    prev->next = NULL;
}

/* Frees the memory of a pool, whether its objects are in use or not; does nothing if it has none. The heap in
   use must be the one that Pool_Init() found, or Mem_Free() ignores the block. */
void Pool_Term(sPool *pool) {
    if (pool->elements) {
        Mem_Free(pool->elements);
        pool->elements = NULL;
        pool->free = NULL;
        pool->numUsed = 0;
        pool->numFree = 0;
    }
}

/* Takes an object out of a pool and links it after another, or at the start of a list. Returns NULL if none
   is free. */
void *Pool_Alloc(sPool *pool, sPoolNode *after) {
    if (pool->free) {
        sPoolNode *node = pool->free;
        sPoolNode *next = node->next;

        if (next) {
            next->prev = NULL;
        }
        pool->free = next;

        next = after->next;
        node->next = next;
        if (next) {
            next->prev = node;
        }
        node->prev = after;
        after->next = node;

        pool->numUsed++;
        pool->numFree--;
        node->pool = pool;
        return node;
    } else {
        return NULL;
    }
}

/* Unlinks an object and puts it back in its pool. It must have a node before it, as the head of the list
   is for the first one. */
void Pool_Free(sPoolNode *node) {
    sPoolNode *prev = node->prev;
    sPoolNode *next = node->next;
    sPool *pool;

    prev->next = next;
    if (next) {
        next->prev = prev;
    }

    pool = node->pool;
    next = pool->free;
    node->next = next;
    if (next) {
        next->prev = node;
    }
    pool->free = node;

    pool->numUsed--;
    pool->numFree++;
}

/* Moves an object in its list, or to another list. */
void Pool_MoveAfter(sPoolNode *node, sPoolNode *after) {
    sPoolNode *prev = node->prev;
    sPoolNode *next = node->next;

    prev->next = next;
    if (next) {
        next->prev = prev;
    }

    next = after->next;
    node->next = next;
    if (next) {
        next->prev = node;
    }
    node->prev = after;
    after->next = node;
}
