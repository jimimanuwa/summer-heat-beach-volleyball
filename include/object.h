// object.h -- the objects of the menus and of their small games, and the tree they are in (invented names)

#ifndef OBJECT_H
#define OBJECT_H

#include "common.h"
#include "pool.h"

// What every object of a pool starts with
typedef struct sObject {
    sPoolNode       node;                   // in the list that Object_UpdateList() goes through
    void          (*update)(struct sObject *object);        // called once per frame
    struct sObject *parent;
    struct sObject *sibling;                // next child of the same parent
    struct sObject *children;
    s16             life;                   // frames left; OBJECT_FOREVER, or 0 to be deleted
    u16             flags;
    float           x;                      // from the parent's position if OBJECT_RELATIVE is set
    float           y;
    float           z;
} sObject;

#define OBJECT_FOREVER      (-1)

// sObject.flags
#define OBJECT_VISIBLE      0x0001
#define OBJECT_DRAWN        0x0002          // it was on the screen in the last frame
#define OBJECT_RELATIVE     0x0008
#define OBJECT_DYING        0x0010          // it goes away when it has no children left
#define OBJECT_SPRITE       0x0040          // what it is: one of these four
#define OBJECT_TEXT         0x0080
#define OBJECT_MODEL        0x0100
#define OBJECT_SHAPE        0x0200          // the question mark instead of a model
#define OBJECT_KIND         0x03C0

void *Object_Create(sPool *pool, sPoolNode *list);
void *Object_CreateChild(sPool *pool, void *after, void *parentObject);
void  Object_SetParent(sObject *object, sObject *parent);
void  Object_UpdateList(sPoolNode *list);
void  Object_QueueList(sPoolNode *list);
void  Object_DeleteList(sPoolNode *list);

#endif
