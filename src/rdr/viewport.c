// viewport.c -- the size of the view, which nothing uses

#include "common.h"
#include "rdr.h"

sRdrViewportMgr gRdrViewportMgr;

static void Rdr_SetViewport(int x, int y, u32 width, u32 height, f32 minZ, f32 maxZ);

/* Sets a structure that nothing else uses. (prototype name) */
void Rdr_ViewportInit(u32 width, u32 height) {
    g_rdr.pViewportMgr = &gRdrViewportMgr;
    Rdr_SetViewport(0, 0, width, height, 0.0f, 1.0f);
}

/* Sets the size of the view; its offset and its other values are fixed. (prototype name) */
static void Rdr_SetViewport(int x, int y, u32 width, u32 height, f32 minZ, f32 maxZ) {
    gRdrViewportMgr.x = 0;
    gRdrViewportMgr.y = 0;
    gRdrViewportMgr.width = width;
    gRdrViewportMgr.height = height;
    gRdrViewportMgr.minZ = 0;
    gRdrViewportMgr.maxZ = 1.0f;
}
