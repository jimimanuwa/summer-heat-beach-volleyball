// object.c -- the objects of the menus and of their small games, and the tree they are linked in
//
// Every name is invented.

#include "feck.h"
#include "object.h"
#include "pool.h"

/* Creates an object with no parent, at the start of a list. Returns NULL if the pool is full. */
void *Object_Create(sPool *pool, sPoolNode *list) {
    sObject *object = Pool_Alloc(pool, list);

    if (object) {
        object->parent = NULL;
        object->children = NULL;
        object->sibling = NULL;
    }
    return object;
}

/* Creates an object with a parent, or none. It is updated after `after`. */
void *Object_CreateChild(sPool *pool, void *after, void *parentObject) {
    sObject *parent = parentObject;
    sObject *object = Pool_Alloc(pool, after);

    if (object) {
        object->parent = parent;
        if (parent) {
            object->sibling = parent->children;
            parent->children = object;
        }
        object->children = NULL;
    }
    return object;
}

/* Gives an object another parent, or none. */
void Object_SetParent(sObject *object, sObject *parent) {
    sObject *oldParent = object->parent;

    if (oldParent) {
        sObject *other = oldParent->children;

        if (other == object) {
            oldParent->children = object->sibling;
        } else {
            sObject *previous;

            do {
                previous = other;
                other = other->sibling;
                if (other == object) {
                    previous->sibling = object->sibling;
                    break;
                }
            } while (other);
        }
        object->parent = NULL;
    }
    if (parent) {
        object->parent = parent;
        object->sibling = parent->children;
        parent->children = object;
    }
}

/* Deletes an object. While it has children it only hides, and stops. */
static void Object_Delete(sObject *object) {
    sObject *child = object->children;
    sObject *parent;

    if (child) {
        object->update = NULL;
        object->flags &= ~OBJECT_VISIBLE;
        object->flags |= OBJECT_DYING;
        return;
    }
    parent = object->parent;
    if (parent) {
        if (parent->children == object) {
            parent->children = object->sibling;
        } else {
            sObject *other = parent->children;

            while (other) {
                if (other->sibling == object) {
                    other->sibling = object->sibling;
                    break;
                }
                other = other->sibling;
            }
        }
    }
    Pool_Free(&object->node);
}

/* Updates the objects of a list, deletes those whose life ends, and queues the visible ones to be drawn. */
void Object_UpdateList(sPoolNode *list) {
    sPoolNode *node = list->next;

    while (node) {
        sObject *object = (sObject *)node;

        if (object->update) {
            object->update(object);
        }
        node = node->next;
        if (object->life > 0) {
            object->life--;
        }
        if (object->life) {
            object->flags &= ~OBJECT_DRAWN;
            if (object->flags & OBJECT_VISIBLE) {
                Feck_QueueItem((sFeckItem *)object);
            }
        } else {
            Object_Delete(object);
        }
    }
}

/* Queues the visible objects of a list to be drawn, without updating them. */
void Object_QueueList(sPoolNode *list) {
    sObject *object = (sObject *)list->next;

    while (object) {
        if (object->flags & OBJECT_VISIBLE) {
            Feck_QueueItem((sFeckItem *)object);
        }
        object = (sObject *)object->node.next;
    }
}

/* Deletes every object of a list. Nothing calls it. */
void Object_DeleteList(sPoolNode *list) {
    while (list->next) {
        Pool_Free(list->next);
    }
}
