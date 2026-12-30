// alpha.c -- transparent models, which are drawn last and in order
//
// Function names are invented unless noted; only "   Alpha entry buffer" is known.

#include "alpha.h"
#include "common.h"
#include "mem.h"
#include "rdr.h"
#include "shape.h"

sAlphaList  gRdrAlphaBufMgr;
sAlphaList *g_alphaList;

/* Allocates the entries. */
void Alpha_Init(void) {
    g_alphaList = g_rdr.alphaList = &gRdrAlphaBufMgr;
    gRdrAlphaBufMgr.entries = Mem_Malloc(ALPHA_MAX_ENTRIES * sizeof(sAlphaEntry), "   Alpha entry buffer");
    gRdrAlphaBufMgr.root = NULL;
    gRdrAlphaBufMgr.numEntries = 0;
    Alpha_SetLayer(0);
}

/* Empties the list. */
void Alpha_BeginFrame(void) {
    gRdrAlphaBufMgr.root = NULL;
    gRdrAlphaBufMgr.numEntries = 0;
    Alpha_SetLayer(0);
}

/* Nothing is left of it. Never called. (prototype name) */
void Rdr_AlphaTerm(void) {
}

/* Sets the layer of the next models. Higher layers are drawn first. */
void Alpha_SetLayer(u32 layer) {
    gRdrAlphaBufMgr.layer = layer;
}

/* Adds a shape to the list. */
void Alpha_AddShape(sShape *shape, const sMat33 *rot, const sVec3 *pos, const u32 *colors, f32 depth) {
    sAlphaEntry *entry;

    if (g_alphaList->numEntries == ALPHA_MAX_ENTRIES) {
        return;
    }
    entry = &g_alphaList->entries[g_alphaList->numEntries++];
    entry->after = NULL;
    entry->before = NULL;
    entry->unk8 = 0;
    entry->depth = depth;
    entry->layer = g_alphaList->layer;
    entry->shape = shape;
    entry->skin = NULL;
    entry->colors = colors;
    entry->positions = NULL;
    entry->flags = shape->flags;
    Mat33_Copy(&entry->rot, rot);
    Vec3_Copy(&entry->pos, pos);
}

/* Adds a skin to the list. */
void Alpha_AddSkin(sSkin *skin, const u32 *colors, const sVec3Quad *positions, f32 depth) {
    sAlphaEntry *entry;

    if (g_alphaList->numEntries == ALPHA_MAX_ENTRIES) {
        return;
    }
    entry = &g_alphaList->entries[g_alphaList->numEntries++];
    entry->after = NULL;
    entry->before = NULL;
    entry->unk8 = 0;
    entry->depth = depth;
    entry->layer = g_alphaList->layer;
    entry->shape = NULL;
    entry->skin = skin;
    entry->colors = colors;
    entry->positions = positions;
    entry->flags = skin->flags;
}

static void Alpha_Insert(sAlphaEntry *node, sAlphaEntry *entry);

/* Builds the tree; the first entry is its root. */
static void Alpha_Sort(void) {
    sAlphaEntry *entry = gRdrAlphaBufMgr.entries + 1;
    u32 i;

    gRdrAlphaBufMgr.root = gRdrAlphaBufMgr.entries;
    for (i = 1; i < gRdrAlphaBufMgr.numEntries; i++) {
        Alpha_Insert(gRdrAlphaBufMgr.root, entry);
        entry++;
    }
}

/* Puts an entry below a node of the tree. */
static void Alpha_Insert(sAlphaEntry *node, sAlphaEntry *entry) {
    if (entry->layer == node->layer) {
        if (entry->depth < node->depth) {
            if (node->after) {
                Alpha_Insert(node->after, entry);
            } else {
                node->after = entry;
            }
        } else {
            if (node->before) {
                Alpha_Insert(node->before, entry);
            } else {
                node->before = entry;
            }
        }
    } else if (entry->layer < node->layer) {
        if (node->after) {
            Alpha_Insert(node->after, entry);
        } else {
            node->after = entry;
        }
    } else {
        if (node->before) {
            Alpha_Insert(node->before, entry);
        } else {
            node->before = entry;
        }
    }
}

/* Draws a node of the tree and everything below it. */
static void Alpha_DrawEntry(sAlphaEntry *entry) {
    if (entry->before) {
        Alpha_DrawEntry(entry->before);
    }
    if (entry->shape) {
        entry->shape->flags |= entry->flags & (SHAPE_FLAG_CROSSING | SHAPE_FLAG_INSIDE);
        Rdr_ShapeRenderDefAlpha(entry->shape, &entry->rot, &entry->pos, entry->colors);
    } else {
        entry->skin->flags |= entry->flags & (SHAPE_FLAG_CROSSING | SHAPE_FLAG_INSIDE);
        Skin_DrawTransparent(entry->skin, entry->positions, entry->colors);
    }
    if (entry->after) {
        Alpha_DrawEntry(entry->after);
    }
}

/* Draws the list and empties it. */
void Alpha_Draw(void) {
    if (gRdrAlphaBufMgr.numEntries) {
        Alpha_Sort();
        Alpha_DrawEntry(gRdrAlphaBufMgr.root);
        gRdrAlphaBufMgr.numEntries = 0;
    }
}

/* Nothing is left of it. Never called. (prototype name) */
void Rdr_AlphaAdd(void) {
}
