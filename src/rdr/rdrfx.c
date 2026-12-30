// rdrfx.c -- flat shapes that move, grow and fade by themselves, and the trails of what moves fast
//
// Names are invented unless noted.

#include "camera.h"
#include "common.h"
#include "dma.h"
#include "rdrfx.h"
#include "libc.h"
#include "mem.h"
#include "rdr.h"
#include "texgen.h"
#include "texture.h"
#include "vu.h"

#define MS                  0.001f
#define GRAVITY             -9.8f
#define MAX_BATCH_QWC       303             // of what VU1 gets at a time
#define NO_SCREEN           0xfffffffe

// By sRdrFxDisc.detail: the step in the table of angles, and the vertices of the strip
static u32 s_discSteps[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
static u32 s_discVertices[8] = { 64, 32, 16, 8 };

sRdrFxSystem gRdrFXMgr;

static void RdrFx_InitConst(sVUConst *vuConst);
static void RdrFx_DrawBatches(void);
void RdrFx_UpdateQuads(int time);
static void RdrFx_UpdateDiscs(int time);
static void RdrFx_UpdateTrails(int time);
static void RdrFx_RemoveQuad(sRdrFxQuad *quad);
static void RdrFx_RemoveDisc(sRdrFxDisc *disc);
static void RdrFx_RemoveTrail(sRdrFxTrail *trail);
static void RdrFx_FreeQuad(sRdrFxQuad *quad);
static void RdrFx_FreeDisc(sRdrFxDisc *disc);
static void RdrFx_UpdateQuad(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors, int time);
static void RdrFx_UpdateDisc(sRdrFxDisc *disc, sVec3Quad *positions, sVec4 *texCoords, u32 *colors, int time);
static void RdrFx_UpdateTrail(sRdrFxTrail *trail, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                              int time);

static inline f32 Angle_ToRadians(u32 angle) {
    f32 radians = angle * (2.0f * 3.14159265f);

    return radians / 65536.0f;
}

/* Allocates everything but the buffers of the vertices and the items, which Rdr_MemReInit does.
   (prototype name) */
void Rdr_FXInit(void) {
    sRdrFxSystem *fx = &gRdrFXMgr;
    u32 step = 65536 / RDRFX_DISC_ANGLES;
    u32 i;

    g_rdr.fx = fx;
    memset(fx, 0, sizeof(*fx));
    fx->enabled = TRUE;
    fx->consts[0] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    fx->consts[1] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    fx->objects[0] = Mem_Malloc(sizeof(sVUPL), "sVUPL");
    fx->objects[1] = Mem_Malloc(sizeof(sVUPL), "sVUPL");
    memset(fx->objects[0], 0, sizeof(sVUPL));
    memset(fx->objects[1], 0, sizeof(sVUPL));
    RdrFx_InitConst(fx->consts[0]);
    RdrFx_InitConst(fx->consts[1]);
    for (i = 0; i < RDRFX_DISC_ANGLES; i++) {
        fx->discs.cosines[i] = cosf(Angle_ToRadians(i * step));
        fx->discs.sines[i] = sinf(Angle_ToRadians(i * step));
    }
}

/* Turns the drawing on or off. (prototype name) */
void Rdr_FXRender(int enabled) {
    gRdrFXMgr.enabled = enabled;
}

/* Fills in the constants of the microprogram. */
static void RdrFx_InitConst(sVUConst *vuConst) {
    memset(vuConst, 0, sizeof(*vuConst));
    Vec4_Set(&vuConst->swScissor, VU_CLIP_EDGE, VU_CLIP_EDGE, VU_CLIP_NEAR, 0.0f);
    Vec4_Set(&vuConst->screenVec, VU_SCREEN_CENTER, VU_SCREEN_CENTER, 1.0f / DEPTH_MAX, VU_SCREEN_LIMIT);
    vuConst->triangles[0].tag.nloop = 3 | GIF_EOP;
    vuConst->triangles[0].tag.format = GIF_NREG(3);
    vuConst->triangles[0].tag.regs = GIF_ST_RGBAQ_XYZ2;
    vuConst->triangles[0].vertices[0].rgba[3] = VU_VERTEX_ALPHA;
    vuConst->triangles[0].vertices[1].rgba[3] = VU_VERTEX_ALPHA;
    vuConst->triangles[0].vertices[2].rgba[3] = VU_VERTEX_ALPHA;
    vuConst->triangles[1].tag.nloop = 3 | GIF_EOP;
    vuConst->triangles[1].tag.format = GIF_NREG(3);
    vuConst->triangles[1].tag.regs = GIF_ST_RGBAQ_XYZ2;
    vuConst->triangles[1].vertices[0].rgba[3] = VU_VERTEX_ALPHA;
    vuConst->triangles[1].vertices[1].rgba[3] = VU_VERTEX_ALPHA;
    vuConst->triangles[1].vertices[2].rgba[3] = VU_VERTEX_ALPHA;
}

/* Takes everything away. (prototype name) */
void Rdr_FXCleanUp(void) {
    sRdrFxSystem *fx = g_rdr.fx;

    if (fx->quads.used) {
        sRdrFxQuad *quad = fx->quads.used;
        sRdrFxQuad *next;

        while (quad) {
            next = quad->next;
            RdrFx_RemoveQuad(quad);
            quad = next;
        }
    }
    if (fx->discs.used) {
        sRdrFxDisc *disc = fx->discs.used;
        sRdrFxDisc *next;

        while (disc) {
            next = disc->next;
            RdrFx_RemoveDisc(disc);
            disc = next;
        }
    }
    if (fx->trails.used) {
        sRdrFxTrail *trail = fx->trails.used;
        sRdrFxTrail *next;

        while (trail) {
            next = trail->next;
            RdrFx_RemoveTrail(trail);
            trail = next;
        }
    }
}

/* Throws away the vertices of the frame before the last. (prototype name) */
void Rdr_FXStartFrame(void) {
    u32 half = g_rdr.frame & 1;
    sRdrFxSystem *fx = &gRdrFXMgr;

    fx->numVertices[half] = 0;
    fx->numStrips[half] = 0;
    fx->numBatches = 0;
}

/* Puts the items that Rdr_MemReInit allocated in the lists of the free ones. (prototype name) */
void Rdr_FXReInit(void) {
    sRdrFxSystem *fx = &gRdrFXMgr;
    u32 i;

    Rdr_FXCleanUp();
    fx->numUsed = 0;
    fx->numBatches = 0;
    fx->quads.numUsed = 0;
    fx->quads.used = NULL;
    fx->quads.free = NULL;
    fx->discs.numUsed = 0;
    fx->discs.used = NULL;
    fx->discs.free = NULL;
    fx->trails.numUsed = 0;
    fx->trails.used = NULL;
    fx->trails.free = NULL;
    if (g_rdr.memSizes->numFXQuadPool) {
        fx->quads.free = fx->quads.items;
        for (i = 0; i < g_rdr.memSizes->numFXQuadPool - 1; i++) {
            sRdrFxQuad *quad = &fx->quads.items[i];

            quad->prev = NULL;
            quad->next = quad + 1;
        }
        fx->quads.items[i].prev = NULL;
        fx->quads.items[i].next = NULL;
        fx->quads.numFree = g_rdr.memSizes->numFXQuadPool;
    }
    if (g_rdr.memSizes->numFXConePool) {
        fx->discs.free = fx->discs.items;
        for (i = 0; i < g_rdr.memSizes->numFXConePool - 1; i++) {
            sRdrFxDisc *disc = &fx->discs.items[i];

            disc->prev = NULL;
            disc->next = disc + 1;
        }
        fx->discs.items[i].prev = NULL;
        fx->discs.items[i].next = NULL;
        fx->discs.numFree = g_rdr.memSizes->numFXConePool;
    }
    if (g_rdr.memSizes->numFXSwipePool) {
        fx->trails.free = fx->trails.items;
        for (i = 0; i < g_rdr.memSizes->numFXSwipePool - 1; i++) {
            sRdrFxTrail *trail = &fx->trails.items[i];

            trail->prev = NULL;
            trail->next = trail + 1;
        }
        fx->trails.items[i].prev = NULL;
        fx->trails.items[i].next = NULL;
        fx->trails.numFree = g_rdr.memSizes->numFXSwipePool;
    }
}

/* Adds what shapes need: how many show at a time, and how many Rdr_FXQuadGetFree and such can give.
   (prototype name) */
void Rdr_FXAddMemData(sRdrMemSizes *sizes, u32 numQuads, u32 numDiscs, u32 numTrails, u32 maxQuads,
                      u32 maxDiscs, u32 maxTrails) {
    sizes->numFXVert += numTrails * 104;
    sizes->numFXVert += numQuads * 4;
    // The 3 * 4: each kind starts at a multiple of four
    sizes->numFXVert += numDiscs * (RDRFX_DISC_ANGLES * 2) + 3 * 4;
    sizes->numFXCount += numTrails + numQuads + numDiscs;
    sizes->numFXQuadPool = maxQuads;
    sizes->numFXConePool = maxDiscs;
    sizes->numFXSwipePool = maxTrails;
}

/* Moves everything to a time and draws it. (prototype name) */
void Rdr_FXUpdate(int time) {
    sRdrFxSystem *fx = &gRdrFXMgr;
    sRdr *rdr = &g_rdr;
    sCamera *camera = g_camera;
    u32 half = rdr->frame & 1;
    sVUPL *object;
    sVec3 viewPos;
    sVec3 toWorld;
    sMat33 toCamera;
    sMat44 *transform;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;

    RdrFx_UpdateQuads(time);
    RdrFx_UpdateDiscs(time);
    RdrFx_UpdateTrails(time);
    if (fx->numBatches == 0) {
        return;
    }

    object = fx->objects[half];
    Vec3_Copy(&object->eye, &camera->pos);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    Mat33_MulTransposed(&toCamera, &g_mat33Identity, &camera->rot);
    Vec3_Subtract(&toWorld, &g_vec3Zero, &camera->pos);
    Vec3_MulMatTransposed(&viewPos, &toWorld, &camera->rot);
    transform = &object->transform;
    scaleZ = 1.0f / DEPTH_SCALE;
    scaleX = camera->lens.scaleX * scaleZ;
    scaleY = -camera->lens.scaleY * scaleZ;
    MAT44_SET_ROW(transform, 0, toCamera.m[0][0] * scaleX, toCamera.m[0][1] * scaleY, 0.0f,
                  toCamera.m[0][2] * scaleZ);
    MAT44_SET_ROW(transform, 1, toCamera.m[1][0] * scaleX, toCamera.m[1][1] * scaleY, 0.0f,
                  toCamera.m[1][2] * scaleZ);
    MAT44_SET_ROW(transform, 2, toCamera.m[2][0] * scaleX, toCamera.m[2][1] * scaleY, 0.0f,
                  toCamera.m[2][2] * scaleZ);
    MAT44_SET_ROW(transform, 3, viewPos.x * scaleX, viewPos.y * scaleY, 1.0f, viewPos.z * scaleZ);
    Dma_AddUnpackV4_32(&rdr->dmaList, fx->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    RdrFx_DrawBatches();
}

/* Draws the strips of the frame. */
static void RdrFx_DrawBatches(void) {
    sRdrFxSystem *fx = &gRdrFXMgr;
    sRdr *rdr;
    u32 half;
    sVec3Quad *positions;
    sVec4 *texCoords;
    sVec4 *strips;
    u32 *colors;
    u32 gsState;
    u32 screen;
    sRdrTexture *texture;
    u32 i;

    if (!fx->enabled) {
        return;
    }
    rdr = &g_rdr;
    half = rdr->frame & 1;
    positions = fx->positions[half];
    texCoords = fx->texCoords[half];
    strips = fx->strips[half];
    colors = fx->colors[half];
    gsState = GS_STATE_ADD;
    screen = NO_SCREEN;
    texture = NULL;
    Dma_AddGsState(gsState, SCE_GS_PRIM_TRI);
    for (i = 0; i < fx->numBatches; i++) {
        sRdrFxBatch *batch = &fx->batches[i];

        if (batch->gsState != gsState) {
            Dma_AddGsState(batch->gsState, SCE_GS_PRIM_TRI);
            gsState = batch->gsState;
        }
        if (batch->texture) {
            if (batch->texture != texture) {
                Rdr_TexSetCurrent(batch->texture);
                texture = batch->texture;
                screen = NO_SCREEN;
            }
        } else {
            Dma_AddFlush(&rdr->dmaList);
            if (batch->screen != screen) {
                sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
                u32 total;
                u32 qwc;

                qwc = Rdr_GifFlushTex(packet->data);
                Dma_AddDirect(&rdr->dmaList, packet, qwc);
                total = qwc;
                packet += qwc;
                qwc = Rdr_GifTexImm(packet->data, batch->screen);
                Dma_AddDirect(&rdr->dmaList, packet, qwc);
                rdr->numGsQwords[half] += total + qwc;
                screen = batch->screen;
            }
            texture = NULL;
        }
        Rdr_UnpkShapeNBF(0, &strips[batch->firstStrip], &texCoords[batch->firstVertex],
                         &colors[batch->firstVertex], &positions[batch->firstVertex], 0, batch->numStrips,
                         batch->numVertices, i);
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Finds where the next vertices go. The numbers of vertices and strips are not used. */
static void RdrFx_GetBuffers(sVec3Quad **positions, sVec4 **texCoords, sVec4 **strips, u32 **colors,
                             u32 numVertices, u32 numStrips, int align) {
    sRdrFxSystem *fx = g_rdr.fx;
    u32 half = g_rdr.frame & 1;
    u32 firstVertex = fx->numVertices[half];
    u32 firstStrip = fx->numStrips[half];
    u32 pad;

    if (align) {
        pad = (4 - (firstVertex & 3)) & 3;
        fx->numVertices[half] += pad;
        firstVertex += pad;
    }
    *positions = &fx->positions[half][firstVertex];
    *texCoords = &fx->texCoords[half][firstVertex];
    *colors = &fx->colors[half][firstVertex];
    *strips = &fx->strips[half][firstStrip];
}

// The bits of an integer variable, as a float: the w of a strip holds its vertex count as an integer
#define RDRFX_AS_FLOAT(count) (*(f32 *)&(count))

// If a strip cannot be drawn with those of a batch
static inline int RdrFx_NeedsBatch(const sRdrFxBatch *batch, u32 numVertices, u32 screen,
                                   const sRdrTexture *texture, u32 gsState) {
    u32 total = batch->numVertices * 3 + batch->numStrips;
    u32 qwc = numVertices * 3 + 1;

    if (batch->numStrips != 0) {
        if (total + qwc >= MAX_BATCH_QWC || batch->texture != texture || batch->gsState != gsState
            || batch->screen != screen) {
            return TRUE;
        }
    }
    return FALSE;
}

// Puts a strip in the last batch, or in a new one if they cannot be drawn together. Returns how many vertices
// it takes from the buffers, with those skipped to start a batch at a multiple of four. With `texture` NULL
// the strip takes the image of `screen`.
static inline u32 RdrFx_AddStrip(sRdr *rdr, sRdrFxBatch **lastBatch, u32 numVertices, u32 screen,
                                 sRdrTexture *texture, u32 gsState) {
    sRdrFxSystem *fx = rdr->fx;
    sRdrFxBatch *batch = *lastBatch;
    u32 pad;
    u32 half = rdr->frame & 1;

    if (batch->numStrips == 0) {
        batch->firstVertex = fx->numVertices[half];
        batch->firstStrip = fx->numStrips[half];
        batch->gsState = gsState;
        batch->screen = screen;
        batch->texture = texture;
    }
    pad = 0;
    if (RdrFx_NeedsBatch(batch, numVertices, screen, texture, gsState)) {
        pad = (4 - (fx->numVertices[half] & 3)) & 3;
        fx->numVertices[half] += pad;
        fx->numBatches++;
        (*lastBatch)++;
        batch = *lastBatch;
        batch->firstVertex = fx->numVertices[half];
        batch->firstStrip = fx->numStrips[half];
        batch->gsState = gsState;
        batch->screen = screen;
        batch->texture = texture;
        batch->numStrips = 0;
        batch->numVertices = 0;
    }
    fx->numVertices[half] += numVertices;
    fx->numStrips[half]++;
    batch->numVertices += numVertices;
    batch->numStrips++;
    return numVertices + pad;
}

/* Moves the squares and gives their vertices to the batches. */
void RdrFx_UpdateQuads(int time) {
    sRdrFxSystem *fx = g_rdr.fx;
    sRdrFxQuads *quads = &fx->quads;
    u32 half = g_rdr.frame & 1;
    sVec3Quad *positions;
    sVec4 *texCoords;
    sVec4 *strips;
    u32 *colors;
    sRdrFxBatch *batch;
    sRdrFxQuad *quad;
    sRdrFxQuad *over;
    u32 numVertices = 4;
    u32 num;

    if (quads->numUsed == 0) {
        return;
    }
    RdrFx_GetBuffers(&positions, &texCoords, &strips, &colors, quads->numUsed * numVertices,
                     quads->numUsed, TRUE);
    batch = &fx->batches[fx->numBatches];
    batch->numStrips = 0;
    batch->numVertices = 0;
    quad = quads->used;
    while (quad) {
        quad->update(quad, positions, texCoords, colors, time);
        if (quad->flags & RDRFX_FLAG_OVER) {
            over = quad;
            quad = quad->next;
            RdrFx_RemoveQuad(over);
            RdrFx_FreeQuad(over);
        } else {
            num = RdrFx_AddStrip(&g_rdr, &batch, numVertices, quad->screen, quad->texture,
                                 quad->flags & RDRFX_FLAG_ADD ? GS_STATE_ADD : GS_STATE_BLEND_NO_DEPTH);
            positions += num;
            texCoords += num;
            colors += num;
            strips->w = RDRFX_AS_FLOAT(numVertices);
            strips++;
            quad = quad->next;
        }
    }
    if (batch->numStrips) {
        u32 pad = -(fx->numVertices[half] & 3) & 3;     // the next batch starts at a multiple of four

        fx->numVertices[half] += pad;
        fx->numBatches++;
    }
}

/* Takes a square from the free ones, for Rdr_FXQuadAdd. NULL if there is none. (prototype name) */
sRdrFxQuad *Rdr_FXQuadGetFree(void) {
    sRdrFxQuads *quads = &gRdrFXMgr.quads;
    sRdrFxQuad *quad;

    if (quads->free) {
        quad = quads->free;
        quads->free = quad->next;
        quad->prev = NULL;
        quad->next = NULL;
        quads->numFree--;
        // The prototype has a test without a body here
        return quad;
    }
    return NULL;
}

/* Puts a square back among the free ones. */
static void RdrFx_FreeQuad(sRdrFxQuad *quad) {
    sRdrFxQuads *quads = &gRdrFXMgr.quads;

    quad->flags = 0;
    if (quads->free) {
        quad->prev = NULL;
        quad->next = quads->free;
        quads->free = quad;
    } else {
        quad->next = NULL;
        quad->prev = NULL;
        quads->free = quad;
    }
    quads->numFree++;
}

#define RDRFX_SET_COLOR(color, red, green, blue, alpha) { \
    (color).a = (alpha); \
    (color).r = (red); \
    (color).g = (green); \
    (color).b = (blue); \
}

/* Shows a square. Its members can be changed after. (prototype name) */
void Rdr_FXQuadAdd(sRdrFxQuad *quad, u32 duration, int startTime) {
    sRdrFxQuads *quads = &gRdrFXMgr.quads;

    if (gRdrFXMgr.numUsed + 1 > g_rdr.memSizes->numFXCount) {
        return;
    }
    if (!quad) {
        return;
    }
    gRdrFXMgr.numUsed++;
    quads->numUsed++;
    quad->prev = NULL;
    quad->next = NULL;
    quad->flags = RDRFX_FLAG_USED;
    if (quads->used) {
        quad->next = quads->used;
        quads->used->prev = quad;
        quads->used = quad;
    } else {
        quads->used = quad;
    }

    quad->duration = duration;
    quad->startTime = startTime;
    RDRFX_SET_COLOR(quad->endColor, 0, 0, 0, 0);
    RDRFX_SET_COLOR(quad->startColor, 128, 128, 128, 128);
    quad->screen = SCREEN_QUARTER;
    quad->texGen = 0;
    quad->update = RdrFx_UpdateQuad;
    quad->texture = gpWhiteTexture;
    Vec2_Set(&quad->startSize, 1.0f, 1.0f);
    Vec2_Set(&quad->endSize, 2.5f, 2.5f);
    Vec3_Set(&quad->pos, 0.0f, 0.0f, 0.0f);
    Vec3_Set(&quad->velocity, 0.0f, 0.0f, 0.0f);
    Mat33_Copy(&quad->rot, &g_mat33Identity);
}

/* Takes a square from the ones that show. */
static void RdrFx_RemoveQuad(sRdrFxQuad *quad) {
    sRdrFxQuads *quads = &gRdrFXMgr.quads;

    quad->flags = 0;
    gRdrFXMgr.numUsed--;
    quads->numUsed--;
    if (quad->prev) {
        quad->prev->next = quad->next;
        if (quad->next) {
            quad->next->prev = quad->prev;
        }
    } else {
        quads->used = quad->next;
        if (quads->used) {
            quads->used->prev = NULL;
        }
    }
    quad->next = NULL;
    quad->prev = NULL;
}

/* Finds the vertices of a square. */
static void RdrFx_UpdateQuad(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                             int time) {
    int elapsed;
    int duration;
    sVec3 right;
    sVec3 up;
    sVec3 pos;
    sVec3 move;
    sVec2 size;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    const sMat33 *rot;
    sRdrFxColor color;
    f32 seconds;
    f32 fraction;

    g_rdr.texGens->screen = quad->screen;
    duration = quad->duration;
    elapsed = time - quad->startTime;
    if (duration < elapsed) {
        quad->flags |= RDRFX_FLAG_OVER;
        return;
    }
    seconds = elapsed * MS;
    fraction = (f32)elapsed / (f32)quad->duration;
    size.x = quad->startSize.x + (quad->endSize.x - quad->startSize.x) * fraction;
    size.y = quad->startSize.y + (quad->endSize.y - quad->startSize.y) * fraction;
    if (quad->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &quad->rot;
    }
    Vec3_Scale(&right, &rot->rows[0], size.x);
    Vec3_Scale(&up, &rot->rows[1], size.y);
    Vec3_Scale(&move, &quad->velocity, seconds);
    Vec3_Add(&pos, &quad->pos, &move);
    if (quad->flags & RDRFX_FLAG_FALL) {
        pos.y += 0.5f * GRAVITY * seconds * seconds;
    }
    // The four corners: `right` and `up` go from the middle to the sides
    Vec4_Set((sVec4 *)&positions[0], pos.x - right.x + up.x, pos.y - right.y + up.y,
             pos.z - right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[1], pos.x + right.x + up.x, pos.y + right.y + up.y,
             pos.z + right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[2], pos.x - right.x - up.x, pos.y - right.y - up.y,
             pos.z - right.z - up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[3], pos.x + right.x - up.x, pos.y + right.y - up.y,
             pos.z + right.z - up.z, 0.0f);
    if (quad->texGen == 0) {
        // All of the texture
        Vec4_Set(&texCoords[0], 0.0f, 0.0f, 1.0f, 0.0f);
        Vec4_Set(&texCoords[1], 1.0f, 0.0f, 1.0f, 0.0f);
        Vec4_Set(&texCoords[2], 0.0f, 1.0f, 1.0f, 0.0f);
        Vec4_Set(&texCoords[3], 1.0f, 1.0f, 1.0f, 0.0f);
    } else if (quad->texGen == TEXGEN_SCREEN) {
        Camera_ProjectToTexture((sVec2 *)&texCoords[0], &positions[0].xyz);
        Camera_ProjectToTexture((sVec2 *)&texCoords[1], &positions[1].xyz);
        Camera_ProjectToTexture((sVec2 *)&texCoords[2], &positions[2].xyz);
        Camera_ProjectToTexture((sVec2 *)&texCoords[3], &positions[3].xyz);
    }
    // The color of now, on the way from `start` to `end`
    start = &quad->startColor;
    end = &quad->endColor;
    color.r = start->r - (start->r - end->r) * elapsed / duration;
    color.g = start->g - (start->g - end->g) * elapsed / duration;
    color.b = start->b - (start->b - end->b) * elapsed / duration;
    color.a = start->a - (start->a - end->a) * elapsed / duration;
    colors[0] = *(u32 *)&color;
    colors[1] = *(u32 *)&color;
    colors[2] = *(u32 *)&color;
    colors[3] = *(u32 *)&color;
}

/* Moves the discs and gives their vertices to the batches. */
static void RdrFx_UpdateDiscs(int time) {
    sRdrFxSystem *fx = g_rdr.fx;
    sRdrFxDiscs *discs = &fx->discs;
    u32 half = g_rdr.frame & 1;
    sVec3Quad *positions;
    sVec4 *texCoords;
    sVec4 *strips;
    u32 *colors;
    sRdrFxBatch *batch;
    sRdrFxDisc *disc;
    sRdrFxDisc *over;
    u32 numVertices;
    u32 num;

    if (discs->numUsed == 0) {
        return;
    }
    RdrFx_GetBuffers(&positions, &texCoords, &strips, &colors, discs->numUsed * (RDRFX_DISC_ANGLES * 2),
                     discs->numUsed, TRUE);
    batch = &fx->batches[fx->numBatches];
    batch->numStrips = 0;
    batch->numVertices = 0;
    disc = discs->used;
    while (disc) {
        disc->update(disc, positions, texCoords, colors, time);
        if (disc->flags & RDRFX_FLAG_OVER) {
            over = disc;
            disc = disc->next;
            RdrFx_RemoveDisc(over);
            RdrFx_FreeDisc(over);
        } else {
            numVertices = s_discVertices[disc->detail];
            num = RdrFx_AddStrip(&g_rdr, &batch, numVertices, disc->screen, disc->texture,
                                 disc->flags & RDRFX_FLAG_ADD ? GS_STATE_ADD : GS_STATE_BLEND_NO_DEPTH);
            positions += num;
            texCoords += num;
            colors += num;
            strips->w = RDRFX_AS_FLOAT(numVertices);
            strips++;
            disc = disc->next;
        }
    }
    if (batch->numStrips) {
        u32 pad = (4 - (fx->numVertices[half] & 3)) & 3;    // the next batch starts at a multiple of four

        fx->numVertices[half] += pad;
        fx->numBatches++;
    }
}

/* Shows a disc. Its members can be changed after. (prototype name) */
void Rdr_FXConeAdd(sRdrFxDisc *disc, u32 duration, int startTime) {
    sRdrFxDiscs *discs = &gRdrFXMgr.discs;

    if (disc->flags & RDRFX_FLAG_USED) {
        return;
    }
    if (gRdrFXMgr.numUsed + 1 > g_rdr.memSizes->numFXCount) {
        return;
    }
    if (!disc) {
        return;
    }
    gRdrFXMgr.numUsed++;
    discs->numUsed++;
    disc->prev = NULL;
    disc->next = NULL;
    disc->flags = RDRFX_FLAG_USED;
    if (discs->used) {
        disc->next = discs->used;
        discs->used->prev = disc;
        discs->used = disc;
    } else {
        discs->used = disc;
    }

    disc->duration = duration;
    disc->startTime = startTime;
    RDRFX_SET_COLOR(disc->endColor, 0, 0, 0, 0);
    RDRFX_SET_COLOR(disc->endRimColor, 0, 0, 0, 0);
    RDRFX_SET_COLOR(disc->startColor, 64, 64, 64, 64);
    RDRFX_SET_COLOR(disc->startRimColor, 128, 128, 128, 128);
    disc->detail = 2;
    disc->screen = SCREEN_QUARTER;
    disc->texGen = 0;
    disc->update = RdrFx_UpdateDisc;
    disc->texture = gpWhiteTexture;
    Vec3_Set(&disc->startSize, 2.0f, 2.0f, 2.0f);
    Vec3_Set(&disc->endSize, 4.0f, 4.0f, 1.0f);
    Vec3_Set(&disc->pos, 0.0f, 0.0f, 0.0f);
    Vec3_Set(&disc->velocity, 0.0f, 0.0f, 0.0f);
    Mat33_SetFlat(&disc->rot);
}

/* Takes a disc from the ones that show. */
static void RdrFx_RemoveDisc(sRdrFxDisc *disc) {
    sRdrFxDiscs *discs = &gRdrFXMgr.discs;

    gRdrFXMgr.numUsed--;
    discs->numUsed--;
    disc->flags &= ~RDRFX_FLAG_USED;
    if (disc->prev) {
        disc->prev->next = disc->next;
        if (disc->next) {
            disc->next->prev = disc->prev;
        }
    } else {
        discs->used = disc->next;
        if (discs->used) {
            discs->used->prev = NULL;
        }
    }
    disc->next = NULL;
    disc->prev = NULL;
}

/* Takes a disc from the free ones, for Rdr_FXConeAdd. NULL if there is none. (prototype name) */
sRdrFxDisc *Rdr_FXConeGetFree(void) {
    sRdrFxDiscs *discs = &gRdrFXMgr.discs;
    sRdrFxDisc *disc;

    if (discs->free) {
        disc = discs->free;
        discs->free = disc->next;
        disc->prev = NULL;
        disc->next = NULL;
        discs->numFree--;
        // The prototype has a test without a body here
        return disc;
    }
    return NULL;
}

/* Puts a disc back among the free ones. */
static void RdrFx_FreeDisc(sRdrFxDisc *disc) {
    sRdrFxDiscs *discs = &gRdrFXMgr.discs;

    if (discs->free) {
        disc->prev = NULL;
        disc->next = discs->free;
        discs->free = disc;
    } else {
        disc->next = NULL;
        disc->prev = NULL;
        discs->free = disc;
    }
    discs->numFree++;
}

static sVec2 s_discCenter = { 0.5f, 0.5f }; // in the texture
static sVec3 s_discPoints[RDRFX_DISC_ANGLES];
static sVec2 s_discTexCoords[RDRFX_DISC_ANGLES];

/* Finds the vertices of a disc: a strip that goes back to the middle in every quad. */
static void RdrFx_UpdateDisc(sRdrFxDisc *disc, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                             int time) {
    const sRdrFxDiscs *discs = &g_rdr.fx->discs;
    int elapsed;
    int duration;
    sVec3 size;
    sVec3 pos;
    sVec3 move;
    sRdrFxColor color;
    sRdrFxColor rimColor;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    const sMat33 *rot;
    f32 seconds;
    f32 fraction;
    u32 step;
    u32 n;              // RULE-EXCEPTION: R30, of points, then of vertices: one in the prototype
    u32 i;
    u32 numPoints;

    g_rdr.texGens->screen = disc->screen;
    duration = disc->duration;
    elapsed = time - disc->startTime;
    if (duration < elapsed) {
        disc->flags |= RDRFX_FLAG_OVER;
        return;
    }
    seconds = elapsed * MS;
    fraction = (f32)elapsed / (f32)disc->duration;
    size.x = disc->startSize.x + (disc->endSize.x - disc->startSize.x) * fraction;
    size.y = disc->startSize.y + (disc->endSize.y - disc->startSize.y) * fraction;
    size.z = disc->startSize.z + (disc->endSize.z - disc->startSize.z) * fraction;
    if (disc->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &disc->rot;
    }
    Vec3_Scale(&move, &disc->velocity, seconds);
    Vec3_Add(&pos, &disc->pos, &move);
    step = s_discSteps[disc->detail];
    n = 0;
    if (disc->flags & RDRFX_FLAG_FALL) {
        pos.y += 0.5f * -10.0f * seconds * seconds;     // sic: not GRAVITY
    }
    for (i = 0; i < RDRFX_DISC_ANGLES; i += step) {
        sVec3 right;
        sVec3 up;
        sVec3 out;
        sVec3 *point = &s_discPoints[n];
        f32 x = size.x * discs->cosines[i];
        f32 y = size.y * discs->sines[i];

        Vec3_Scale(&right, &rot->rows[0], x);
        Vec3_Scale(&up, &rot->rows[1], y);
        Vec3_Scale(&out, &rot->rows[2], size.z);
        Vec3_Copy(point, &right);
        Vec3_Offset(point, &up);
        Vec3_Offset(point, &out);
        Vec3_Offset(point, &pos);
        Vec2_Set(&s_discTexCoords[n], discs->cosines[i] * 0.5f + 0.5f, discs->sines[i] * 0.5f + 0.5f);
        n++;
    }
    // The color of now, on the way from `start` to `end`
    start = &disc->startColor;
    end = &disc->endColor;
    color.r = start->r - (start->r - end->r) * elapsed / duration;
    color.g = start->g - (start->g - end->g) * elapsed / duration;
    color.b = start->b - (start->b - end->b) * elapsed / duration;
    color.a = start->a - (start->a - end->a) * elapsed / duration;
    start = &disc->startRimColor;
    end = &disc->endRimColor;
    rimColor.r = start->r - (start->r - end->r) * elapsed / duration;
    rimColor.g = start->g - (start->g - end->g) * elapsed / duration;
    rimColor.b = start->b - (start->b - end->b) * elapsed / duration;
    rimColor.a = start->a - (start->a - end->a) * elapsed / duration;
    numPoints = n;
    n = 0;
    for (i = 0; i < numPoints; i += 2) {
        u32 next = (i + 1) % numPoints;
        u32 nextButOne = (i + 2) % numPoints;

        Vec3_Copy(&positions[n].xyz, &s_discPoints[i]);
        Vec2_Copy((sVec2 *)&texCoords[n], &s_discTexCoords[i]);
        colors[n++] = *(u32 *)&rimColor;
        Vec3_Copy(&positions[n].xyz, &s_discPoints[next]);
        Vec2_Copy((sVec2 *)&texCoords[n], &s_discTexCoords[next]);
        colors[n++] = *(u32 *)&rimColor;
        // BUG: the middle does not move: it should be `pos`
        Vec3_Copy(&positions[n].xyz, &disc->pos);
        Vec2_Copy((sVec2 *)&texCoords[n], &s_discCenter);
        colors[n++] = *(u32 *)&color;
        Vec3_Copy(&positions[n].xyz, &s_discPoints[nextButOne]);
        Vec2_Copy((sVec2 *)&texCoords[n], &s_discTexCoords[nextButOne]);
        colors[n++] = *(u32 *)&rimColor;
    }
}

/* Moves the trails and gives their vertices to the batches. */
static void RdrFx_UpdateTrails(int time) {
    sRdrFxSystem *fx = g_rdr.fx;
    sRdrFxTrails *trails = &fx->trails;
    u32 half = g_rdr.frame & 1;
    sVec3Quad *positions;
    sVec4 *texCoords;
    sVec4 *strips;
    u32 *colors;
    sRdrFxBatch *batch;
    sRdrFxTrail *trail;
    u32 numVertices;
    u32 num;
    u32 pad;

    if (trails->numUsed == 0) {
        return;
    }
    RdrFx_GetBuffers(&positions, &texCoords, &strips, &colors, trails->numUsed * (RDRFX_TRAIL_POINTS * 2),
                     trails->numUsed, TRUE);
    batch = &fx->batches[fx->numBatches];
    batch->numStrips = 0;
    batch->numVertices = 0;
    trail = trails->used;
    while (trail) {
        trail->update(trail, positions, texCoords, colors, time);
        if (trail->flags & RDRFX_FLAG_OVER) {
            trail = trail->next;
        } else {
            numVertices = trail->count * 2;
            if (numVertices >= 3) {     // enough for a triangle
                num = RdrFx_AddStrip(&g_rdr, &batch, numVertices, trail->screen, trail->texture,
                                     trail->flags & RDRFX_FLAG_ADD ? GS_STATE_ADD : GS_STATE_BLEND_NO_DEPTH);
                positions += num;
                texCoords += num;
                colors += num;
                strips->w = RDRFX_AS_FLOAT(numVertices);
                strips++;
                // Every trail is a batch by itself, and the next one starts at a multiple of four
                fx->numBatches++;
                batch++;
                batch->numStrips = 0;
                batch->numVertices = 0;
                pad = (4 - (fx->numVertices[half] & 3)) & 3;
                fx->numVertices[half] += pad;
                positions += pad;
                texCoords += pad;
                colors += pad;
            }
            trail = trail->next;
        }
    }
}

/* Shows a trail. Its members can be changed after. (prototype name) */
void Rdr_FXSwipeAdd(sRdrFxTrail *trail, u32 duration, int startTime) {
    sRdrFxTrails *trails = &gRdrFXMgr.trails;

    if (trail->flags & RDRFX_FLAG_USED) {
        return;
    }
    if (gRdrFXMgr.numUsed + 1 > g_rdr.memSizes->numFXCount) {
        return;
    }
    if (!trail) {
        return;
    }
    gRdrFXMgr.numUsed++;
    trails->numUsed++;
    trail->prev = NULL;
    trail->next = NULL;
    trail->flags = RDRFX_FLAG_USED;
    if (trails->used) {
        trail->next = trails->used;
        trails->used->prev = trail;
        trails->used = trail;
    } else {
        trails->used = trail;
    }

    trail->startTime = startTime;
    trail->duration = duration;
    trail->tail = 0;
    trail->head = 0;
    RDRFX_SET_COLOR(trail->endColors[0], 128, 128, 128, 0);
    RDRFX_SET_COLOR(trail->endColors[1], 128, 128, 128, 0);
    RDRFX_SET_COLOR(trail->startColors[0], 128, 128, 128, 128);
    RDRFX_SET_COLOR(trail->startColors[1], 128, 128, 128, 128);
    trail->update = RdrFx_UpdateTrail;
    trail->screen = SCREEN_QUARTER;
    trail->texGen = 0;
    trail->texture = gpWhiteTexture;
}

/* Takes a trail from the ones that show. */
static void RdrFx_RemoveTrail(sRdrFxTrail *trail) {
    sRdrFxTrails *trails = &gRdrFXMgr.trails;

    gRdrFXMgr.numUsed--;
    trails->numUsed--;
    trail->flags &= ~RDRFX_FLAG_USED;
    if (trail->prev) {
        trail->prev->next = trail->next;
        if (trail->next) {
            trail->next->prev = trail->prev;
        }
    } else {
        trails->used = trail->next;
        if (trails->used) {
            trails->used->prev = NULL;
        }
    }
    trail->count = 0;
    trail->next = NULL;
    trail->prev = NULL;
}

/* Takes a trail from the free ones, for Rdr_FXSwipeAdd. NULL if there is none. Never called.
   (prototype name) */
sRdrFxTrail *Rdr_FXSwipeGetFree(void) {
    sRdrFxTrails *trails = &gRdrFXMgr.trails;
    sRdrFxTrail *trail;

    if (trails->free) {
        trail = trails->free;
        trails->free = trail->next;
        trail->prev = NULL;
        trail->next = NULL;
        trails->numFree--;
        // The prototype has a test without a body here
        return trail;
    }
    return NULL;
}

/* Puts a trail back among the free ones. Never called. (prototype name) */
void Rdr_FXSwipeAddFree(sRdrFxTrail *trail) {
    sRdrFxTrails *trails = &gRdrFXMgr.trails;

    if (trails->free) {
        trail->prev = NULL;
        trail->next = trails->free;
        trails->free = trail;
    } else {
        trail->next = NULL;
        trail->prev = NULL;
        trails->free = trail;
    }
    trails->numFree++;
}

/* Adds a point to a trail: the edge at a time. If there is no room, the oldest point goes.
   (prototype name) */
void Rdr_FXSwipeAddRod(sRdrFxTrail *trail, const sVec3 *end1, const sVec3 *end2, int time) {
    u32 point = trail->head;

    trail->head = (trail->head + 1) % RDRFX_TRAIL_POINTS;
    trail->count++;
    if (trail->head == trail->tail) {
        trail->tail = (trail->head + 1) % RDRFX_TRAIL_POINTS;
        trail->count--;
    }
    trail->edges[point * 2] = *end1;
    trail->edges[point * 2 + 1] = *end2;
    trail->times[point] = time;
}

/* Takes the points of a trail away. `time` is not used. (prototype name) */
void Rdr_FXSwipeReset(sRdrFxTrail *trail, u32 time) {
    trail->count = 0;
    trail->tail = 0;
    trail->head = 0;
}

/* Finds an edge for a trail: across the way that something moves, on the screen. (prototype name) */
void Rdr_FXSwipeGetRod1(sVec3 *end1, sVec3 *end2, const sVec3 *velocity, const sVec3 *pos, f32 width) {
    sVec3 dir;
    sVec3 offset;
    f32 x;

    Vec3_MulMatTransposed(&dir, velocity, &g_camera->rot);
    Vec3_NormalizeFast(&dir);
    dir.z = 0.0f;
    x = dir.x;
    dir.x = dir.y;
    dir.y = -x;
    Vec3_MulMat(&offset, &dir, &g_camera->rot);
    Vec3_ScaleBy(&offset, width);
    Vec3_Set(end1, pos->x - offset.x, pos->y - offset.y, pos->z - offset.z);
    Vec3_Set(end2, pos->x + offset.x, pos->y + offset.y, pos->z + offset.z);
}

/* Finds the vertices of a trail, and forgets the points that are too old. */
static void RdrFx_UpdateTrail(sRdrFxTrail *trail, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                              int time) {
    const sVec3 *edges;
    int duration;
    u32 numOver;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    sRdrFxColor *out;
    u32 numPoints;
    u32 i;
    u32 point;
    u32 edge;
    u32 vertex;
    int elapsed;
    sVec3 offset;
    sVec3 toEnd2;
    sVec3 view1;
    sVec3 view2;
    sVec3 middle;
    sVec3 across;
    f32 halfWidth;

    g_rdr.texGens->screen = trail->screen;
    edges = trail->edges;
    duration = trail->duration;
    numOver = 0;
    numPoints = 0;
    for (i = 0; i < trail->count; i++) {
        point = (trail->tail + i) % RDRFX_TRAIL_POINTS;
        edge = point * 2;
        vertex = numPoints * 2;
        elapsed = time - trail->times[point];
        if ((int)trail->duration < elapsed) {
            numOver++;
        } else {
            if (trail->flags & RDRFX_FLAG_TURN) {
                Vec3_Subtract(&offset, &edges[edge + 1], &edges[edge]);
                Vec3_Scale(&middle, &offset, 0.5f);
                Vec3_Offset(&middle, &edges[edge]);
                halfWidth = Vec3_GetLength(&offset) * 0.5f;
                Vec3_Subtract(&offset, &edges[edge], &g_camera->pos);
                Vec3_Subtract(&toEnd2, &edges[edge + 1], &g_camera->pos);
                Vec3_MulMatTransposed(&view1, &offset, &g_camera->rot);
                Vec3_MulMatTransposed(&view2, &toEnd2, &g_camera->rot);
                Vec3_Subtract(&across, &view2, &view1);
                across.z = 0.0f;
                Vec3_NormalizeFast(&across);
                Vec3_ScaleBy(&across, halfWidth);
                Vec3_MulMat(&offset, &across, &g_camera->rot);
                Vec3_Add(&positions[vertex].xyz, &middle, &offset);
                Vec3_Subtract(&positions[vertex + 1].xyz, &middle, &offset);
            } else {
                Vec4_Copy((sVec4 *)&positions[vertex], (sVec4 *)&edges[edge]);
                Vec4_Copy((sVec4 *)&positions[vertex + 1], (sVec4 *)&edges[edge + 1]);
            }
            if (trail->texGen == 0) {
                Vec4_Set(&texCoords[vertex], 0.0f, 0.0f, 1.0f, 0.0f);
                Vec4_Set(&texCoords[vertex + 1], 0.0f, 1.0f, 1.0f, 0.0f);
            } else if (trail->texGen == TEXGEN_SCREEN) {
                Camera_ProjectToTexture((sVec2 *)&texCoords[vertex], &positions[vertex].xyz);
                Camera_ProjectToTexture((sVec2 *)&texCoords[vertex + 1], &positions[vertex + 1].xyz);
            }
            // The color of now, on the way from `start` to `end`
            start = &trail->startColors[0];
            end = &trail->endColors[0];
            out = (sRdrFxColor *)&colors[vertex];
            out->r = start->r - (start->r - end->r) * elapsed / duration;
            out->g = start->g - (start->g - end->g) * elapsed / duration;
            out->b = start->b - (start->b - end->b) * elapsed / duration;
            out->a = start->a - (start->a - end->a) * elapsed / duration;
            start = &trail->startColors[1];
            end = &trail->endColors[1];
            out = (sRdrFxColor *)&colors[vertex + 1];
            out->r = start->r - (start->r - end->r) * elapsed / duration;
            out->g = start->g - (start->g - end->g) * elapsed / duration;
            out->b = start->b - (start->b - end->b) * elapsed / duration;
            out->a = start->a - (start->a - end->a) * elapsed / duration;
            numPoints++;
        }
    }
    trail->tail = (trail->tail + numOver) % RDRFX_TRAIL_POINTS;
    trail->count -= numOver;
}
