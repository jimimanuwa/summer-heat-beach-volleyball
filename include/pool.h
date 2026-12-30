// pool.h -- pools of objects of one size, and the lists that the objects are linked in (invented names, after
// the tags "Menu Pool"...)

#ifndef POOL_H
#define POOL_H

#include "common.h"

struct sPool;

// The head of a list, and the start of every object. A free object is linked through it too.
typedef struct sPoolNode {
    struct sPoolNode *next;
    struct sPoolNode *prev;
    struct sPool     *pool;                 // where the object goes back to
} sPoolNode;

typedef struct sPool {
    void      *elements;
    sPoolNode *free;                        // first free element
    u16        numUsed;
    u16        numFree;
} sPool;

void  Pool_Init(sPool *pool, u16 elementSize, u16 numElements, const char *tag);
void  Pool_Term(sPool *pool);
void *Pool_Alloc(sPool *pool, sPoolNode *after);
void  Pool_Free(sPoolNode *node);
void  Pool_MoveAfter(sPoolNode *node, sPoolNode *after);

#endif
