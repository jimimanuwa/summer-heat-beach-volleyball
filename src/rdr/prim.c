// prim.c -- single quads, triangles, lines and points
//
// Function names are invented unless noted; the allocation tags "Rdr Sprite Prims", "Rdr Line Prims", "Rdr
// Point Prims" and "PrimBuff Single Polys" are known.

#include "prim.h"
#include "camera.h"
#include "common.h"
#include "dma.h"
#include "libc.h"
#include "mat.h"
#include "mem.h"
#include "rdr.h"
#include "shape.h"
#include "texture.h"
#include "vec.h"

#define SPRITES_SIZE        0x38000         // bytes of packets of one frame
#define LINES_SIZE          0x1000
#define POINTS_SIZE         0x40

#define MAX_PARTS           128             // of the models that are made of triangles
#define MAX_STRIPS          512
#define MAX_VERTICES        768
#define MAX_COLORS          1280

// What a triangle takes in VU1 memory, and what there is for a part
#define TRIANGLE_QWC        10
#define PART_QWC            303
#define PART_FULL           0x4000          // makes the first triangle start a part

#define NO_GS_STATE         0xffffffff

#define CIRCLE_POINTS       16
#define SECTOR_POINTS       180             // of a whole turn

#define ARROW_POINTS        7
#define ARROW_TRIANGLES     24

#define COLOR_LEFT          0x7f107f10
#define COLOR_RIGHT         0x7f10107f

// The triangles of Prim_AddArrow: the bottom, the top and the sides
u16 g_arrowTriangles[ARROW_TRIANGLES * 3] = {
    0, 6, 1, 1, 6, 2, 2, 4, 3, 2, 6, 4, 4, 6, 5,
    7, 8, 13, 8, 9, 13, 9, 10, 11, 9, 11, 13, 11, 12, 13,
    0, 1, 7, 1, 8, 7, 1, 2, 8, 2, 9, 8, 2, 3, 9, 3, 10, 9, 3, 11, 10,
    3, 4, 11, 4, 12, 11, 4, 5, 12, 5, 6, 12, 6, 13, 12, 0, 7, 13, 0, 13, 6
};

sPrimTriangle gPrimBufTriIdentity;
sPrimQuad     gPrimBufQuadIdentity;
sPrimLine     gPrimBufLineIdentity;
sPrimPoint    gPrimBufPointIdentity;
sPrimQuad     gPrimBufSpriteIdentity;

sPrims        gRdrPrimBufMgr;

sPrimVertex   g_arrowVertices[ARROW_POINTS * 2];    // the bottom, then the top
sPrimVertex   gArrowVBTri[ARROW_TRIANGLES * 3];     // nothing uses it (prototype name)

static f32 s_circleSin[CIRCLE_POINTS];
static f32 s_circleCos[CIRCLE_POINTS];

static void Prim_InitShape(sShape *shape);
static void Prim_BuildSprite(sPrimQuad *quad);

// Sets a tag up to send the GS packet that follows it
#define PRIM_SET_DIRECT(tag, size) { \
    (tag)->id = DMA_ID_CNT; \
    (tag)->qwc = (size); \
    (tag)->mark = 0; \
    (tag)->addr = NULL; \
    (tag)->vif[0].cmd = VIF_NOP; \
    (tag)->vif[1].cmd = VIF_DIRECT; \
    (tag)->vif[1].immediate = (size); \
}

/* Allocates everything and sets the defaults. */
void Prim_Init(void) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 step;
    u32 i;

    prims->spritePackets[0] = Mem_Malloc(SPRITES_SIZE, "Rdr Sprite Prims");
    prims->spritePackets[1] = Mem_Malloc(SPRITES_SIZE, "Rdr Sprite Prims");
    prims->numSpriteQwords[0] = 0;
    prims->numSpriteQwords[1] = 0;
    prims->linePackets[0] = Mem_Malloc(LINES_SIZE, "Rdr Line Prims");
    prims->linePackets[1] = Mem_Malloc(LINES_SIZE, "Rdr Line Prims");
    prims->numLineQwords[0] = 0;
    prims->numLineQwords[1] = 0;
    prims->pointPackets[0] = Mem_Malloc(POINTS_SIZE, "Rdr Point Prims");
    prims->pointPackets[1] = Mem_Malloc(POINTS_SIZE, "Rdr Point Prims");
    prims->numPointQwords[0] = 0;
    prims->numPointQwords[1] = 0;

    memset(&gPrimBufTriIdentity, 0, sizeof(gPrimBufTriIdentity));
    memset(&gPrimBufQuadIdentity, 0, sizeof(gPrimBufQuadIdentity));
    memset(&gPrimBufLineIdentity, 0, sizeof(gPrimBufLineIdentity));
    memset(&gPrimBufPointIdentity, 0, sizeof(gPrimBufPointIdentity));
    memset(&gPrimBufSpriteIdentity, 0, sizeof(gPrimBufSpriteIdentity));
    gPrimBufTriIdentity.gsState = GS_STATE_OPAQUE;
    gPrimBufQuadIdentity.gsState = GS_STATE_OPAQUE;
    gPrimBufLineIdentity.gsState = GS_STATE_OPAQUE;
    gPrimBufPointIdentity.gsState = GS_STATE_OPAQUE;
    gPrimBufSpriteIdentity.gsState = GS_STATE_OPAQUE;
    gPrimBufTriIdentity.texture = gpWhiteTexture;
    gPrimBufQuadIdentity.texture = gpWhiteTexture;
    gPrimBufSpriteIdentity.texture = gpWhiteTexture;
    gPrimBufSpriteIdentity.vertices[0].u = 0.0f;
    gPrimBufSpriteIdentity.vertices[0].v = 0.0f;
    gPrimBufSpriteIdentity.vertices[1].u = 1.0f;
    gPrimBufSpriteIdentity.vertices[1].v = 0.0f;
    gPrimBufSpriteIdentity.vertices[2].u = 1.0f;
    gPrimBufSpriteIdentity.vertices[2].v = 1.0f;
    gPrimBufSpriteIdentity.vertices[3].u = 0.0f;
    gPrimBufSpriteIdentity.vertices[3].v = 1.0f;
    gPrimBufQuadIdentity.vertices[0].u = 0.0f;
    gPrimBufQuadIdentity.vertices[0].v = 0.0f;
    gPrimBufQuadIdentity.vertices[1].u = 1.0f;
    gPrimBufQuadIdentity.vertices[1].v = 0.0f;
    gPrimBufQuadIdentity.vertices[2].u = 1.0f;
    gPrimBufQuadIdentity.vertices[2].v = 1.0f;
    gPrimBufQuadIdentity.vertices[3].u = 0.0f;
    gPrimBufQuadIdentity.vertices[3].v = 1.0f;

    step = 65535 / CIRCLE_POINTS;
    for (i = 0; i < CIRCLE_POINTS; i++) {
        u16 angle = i * step;

        s_circleSin[i] = Angle_Sin(angle);
        s_circleCos[i] = Angle_Cos(angle);
    }
    // BUG: the two for transparent triangles have no memory
    Prim_InitShape(&prims->opaque[0]);
    Prim_InitShape(&prims->opaque[1]);
}

/* Allocates a model for triangles. */
static void Prim_InitShape(sShape *shape) {
    shape->flags = SHAPE_FLAG_READY;
    shape->radius = 1e30f;
    shape->base = (u32)shape;
    shape->numStrips = 0;
    shape->numVertices = 0;
    shape->numColors = 0;
    shape->numTriangles = 0;
    shape->numNormals = 0;
    shape->strips = Mem_Malloc(MAX_STRIPS * sizeof(*shape->strips), "PrimBuff Single Polys");
    shape->texCoords = Mem_Malloc(MAX_VERTICES * sizeof(*shape->texCoords), "PrimBuff Single Polys");
    shape->positions = Mem_Malloc(MAX_VERTICES * sizeof(*shape->positions), "PrimBuff Single Polys");
    shape->normals = NULL;
    shape->colors = Mem_Malloc(MAX_COLORS * sizeof(*shape->colors), "PrimBuff Single Polys");
    shape->numParts = 1;
    shape->numParts1 = 1;
    shape->numParts3 = 0;
    shape->numParts4 = 0;
    shape->parts = Mem_Malloc(MAX_PARTS * sizeof(*shape->parts), "PrimBuff Single Polys");
    shape->numTextures = 0;
    shape->textureNames = NULL;
    shape->textures = Mem_Malloc(MAX_PARTS * sizeof(*shape->textures), "PrimBuff Single Polys");
    shape->textureSize = 0;
}

/* Takes the triangles out of a model. */
void Prim_ResetShape(sShape *shape) {
    shape->flags = SHAPE_FLAG_READY;
    shape->radius = 1e30f;
    shape->base = (u32)shape;
    shape->numStrips = 0;
    shape->numVertices = 0;
    shape->numColors = 0;
    shape->numTriangles = 0;
    shape->numNormals = 0;
    shape->numParts = 0;
    shape->numParts1 = 0;
    shape->numParts3 = 0;
    shape->numParts2 = 0;
    shape->numParts4 = 0;
    shape->numTexGens = 0;
    shape->numTextures = 0;
    shape->textureSize = 0;
    shape->pADC = 0;
    shape->pGifTag = 0;
}

/* Throws away the primitives of the frame before the last. */
void Prim_BeginFrame(void) {
    sRdr *rdr = &g_rdr;
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half = rdr->frame & 1;
    sDmaTag *packet;
    sDmaTag *tag;
    u32 qwc;

    prims->numSprites = 0;
    packet = prims->spritePackets[half];
    prims->numSpriteQwords[half] = 0;
    prims->spriteTexture = NULL;
    prims->spriteGsState = NO_GS_STATE;
    tag = packet;
    packet = tag + 1;
    qwc = Rdr_GifPrim((u64 *)packet, SCE_GS_PRIM_TRISTRIP);
    prims->numSpriteQwords[half] += qwc + 1;
    PRIM_SET_DIRECT(tag, qwc);

    packet = prims->linePackets[half];
    prims->numLineQwords[half] = 0;
    prims->lineGsState = NO_GS_STATE;
    tag = packet;
    packet = tag + 1;
    qwc = Rdr_GifPrim((u64 *)packet, SCE_GS_PRIM_LINE);
    prims->numLineQwords[half] += qwc + 1;
    PRIM_SET_DIRECT(tag, qwc);

    packet = prims->pointPackets[half];
    prims->numPointQwords[half] = 0;
    prims->pointGsState = NO_GS_STATE;
    tag = packet;
    packet = tag + 1;
    qwc = Rdr_GifPrim((u64 *)packet, SCE_GS_PRIM_POINT);
    prims->numPointQwords[half] += qwc + 1;
    PRIM_SET_DIRECT(tag, qwc);

    Prim_ResetShape(&prims->opaque[half]);
    prims->opaqueSize[half] = PART_FULL;
    prims->triangleTexture = NULL;
    Prim_ResetShape(&prims->transparent[half]);
    prims->transparentSize[half] = PART_FULL;
    prims->immediateGsQwords = rdr->numGsQwords[half];
    prims->immediateGsState = NO_GS_STATE;
    prims->immediate = FALSE;
    prims->immediateTexture = NULL;
}

/* Sends the sprites. */
void Prim_DrawSprites(void) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half;
    u32 qwc;
    sDmaTag *tag;
    u32 i;

    for (i = 0; i < prims->numSprites; i++) {
        Prim_BuildSprite(&prims->sprites[i]);
    }

    half = g_rdr.frame & 1;
    qwc = prims->numSpriteQwords[half];
    tag = prims->spritePackets[half];
    tag += qwc;
    DMA_SET_TAG(tag, DMA_ID_RET, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
    prims->numSpriteQwords[half]++;
    Dma_AddCall(&g_rdr.dmaList, prims->spritePackets[half]);
}

/* Sends the lines. */
void Prim_DrawLines(void) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half;
    u32 qwc;
    sDmaTag *tag;

    half = g_rdr.frame & 1;
    qwc = prims->numLineQwords[half];
    tag = prims->linePackets[half];
    tag += qwc;
    DMA_SET_TAG(tag, DMA_ID_RET, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
    prims->numLineQwords[half]++;
    Dma_AddCall(&g_rdr.dmaList, prims->linePackets[half]);
}

/* Sends the points. */
void Prim_DrawPoints(void) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half;
    u32 qwc;
    sDmaTag *tag;

    half = g_rdr.frame & 1;
    qwc = prims->numPointQwords[half];
    tag = prims->pointPackets[half];
    tag += qwc;
    DMA_SET_TAG(tag, DMA_ID_RET, NULL, 0);
    tag->vif[0].cmd = VIF_NOP;
    tag->vif[1].cmd = VIF_NOP;
    prims->numPointQwords[half]++;
    Dma_AddCall(&g_rdr.dmaList, prims->pointPackets[half]);
}

/* Draws the two models that are made of triangles. */
void Prim_DrawTriangles(void) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half = g_rdr.frame & 1;
    sShape *shape = &prims->opaque[half];
    u32 alphaRef = g_rdr.alphaRef;

    g_rdr.alphaRef = 0;
    if (shape->numVertices) {
        Rdr_ShapeRender(shape, &g_mat33Identity, &g_vec3Zero);
    }
    shape = &prims->transparent[half];
    if (shape->numVertices) {
        Rdr_ShapeRender(shape, &g_mat33Identity, &g_vec3Zero);
    }
    g_rdr.alphaRef = alphaRef;
}

/* Adds a quad on the screen, unless it has no texture. Does not check that there is room. */
void Prim_AddSprite(const sPrimQuad *quad) {
    u32 index;
    sPrims *prims = &gRdrPrimBufMgr;

    if (!quad->texture) {
        return;
    }
    index = prims->numSprites;
    prims->sprites[index] = *quad;
    prims->numSprites++;
}

/* Builds the packets of a sprite. */
static void Prim_BuildSprite(sPrimQuad *quad) {
    sPrims *prims = &gRdrPrimBufMgr;
    sTexMan *texMan = &gRdrTexMan;
    u32 half = g_rdr.frame & 1;
    sDmaTag *packet;
    sDmaTag *tag;
    sRdrTexture *texture;
    u32 qwc;

    qwc = prims->numSpriteQwords[half];
    packet = prims->spritePackets[half];
    packet += qwc;
    if (quad->vertices[0].pos.z < g_camera->lens.nearZ) {
        quad->vertices[0].pos.z = g_camera->lens.nearZ;
    }
    if (quad->gsState != prims->spriteGsState) {
        tag = packet;
        packet = tag + 1;
        qwc = Rdr_GifBpt((u64 *)packet, quad->gsState, SCE_GS_PRIM_TRISTRIP);
        packet += qwc;
        prims->numSpriteQwords[half] += qwc + 1;
        PRIM_SET_DIRECT(tag, qwc);
        prims->spriteGsState = quad->gsState;
    }
    // An animated texture stands for the one that it is now, as in Rdr_TexSetCurrent()
    texture = quad->texture;
    if (texture->flags & TEXTURE_FLAG_ANIMATED) {
        const sTexAnim *anim = (const sTexAnim *)texture;
        const sTexFrame *frame = anim->frames;
        u32 time = (g_rdr.textureTime + anim->start) % anim->length;

        while (frame->end < time) {
            frame++;
        }
        texture = frame->texture;
    }
    if (prims->spriteTexture != texture) {
        if (texture->loadCount != texMan->loadCount) {
            if (texMan->address + (texture->size << TEXTURE_SIZE_SHIFT) > texMan->end) {
                texMan->address = texMan->start;
                texMan->loadCount++;
            }
            qwc = Rdr_TexUploadPath2Sprite(texture, packet);
            packet += qwc;
            prims->numSpriteQwords[half] += qwc;
            texture->loadCount = texMan->loadCount;
        }
        tag = packet;
        packet = tag + 1;
        if (texMan->clamp) {
            qwc = Rdr_GifTexClamp((u64 *)packet, texture);
        } else {
            qwc = Rdr_GifTex((u64 *)packet, texture);
        }
        packet += qwc;
        prims->numSpriteQwords[half] += qwc + 1;
        PRIM_SET_DIRECT(tag, qwc);
        prims->spriteTexture = texture;
    }
    tag = packet;
    qwc = Rdr_GifTVertSprite((u64 *)(tag + 1), 1, quad);
    prims->numSpriteQwords[half] += qwc + 1;
    PRIM_SET_DIRECT(tag, qwc);
}

/* Starts a group of quads that are drawn in the order of everything else. */
void Prim_BeginImmediate(void) {
    sRdr *rdr = &g_rdr;
    sPrims *prims = &gRdrPrimBufMgr;

    prims->immediate = TRUE;
    prims->immediateGsQwords = rdr->numGsQwords[rdr->frame & 1];
    prims->immediateGsState = NO_GS_STATE;
    prims->immediateTexture = NULL;
}

/* Ends the group of Prim_BeginImmediate. */
void Prim_EndImmediate(void) {
    sPrims *prims = &gRdrPrimBufMgr;

    prims->immediate = FALSE;
}

/* Draws a quad on the screen in the order of everything else. */
void Prim_DrawSpriteNow(sPrimQuad *quad) {
    sRdr *rdr = &g_rdr;
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half = rdr->frame & 1;
    sRdrTexture *texture;
    sQword *packet;
    u32 qwc;

    if (quad->vertices[0].pos.z < g_camera->lens.nearZ) {
        quad->vertices[0].pos.z = g_camera->lens.nearZ;
    }
    if (quad->gsState != prims->immediateGsState) {
        Dma_AddGsState(quad->gsState, SCE_GS_PRIM_TRISTRIP);
        prims->immediateGsState = quad->gsState;
    }
    texture = quad->texture;
    if (texture != prims->immediateTexture) {
        Rdr_TexSetCurrent(texture);
        prims->immediateTexture = texture;
    }
    packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
    qwc = Rdr_GifTVertSprite(packet->data, 1, quad);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    rdr->numGsQwords[half] += qwc;
    prims->immediateGsQwords = rdr->numGsQwords[half];
}

/* Adds a triangle of the world. */
void Prim_AddTriangle(const sPrimTriangle *triangle) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half = g_rdr.frame & 1;
    sShape *shape;
    sShapePart *part;
    u32 *partSize;
    int newPart;
    int *strip;
    sVec3Quad *position;
    sVec4 *texCoord;
    u32 *color;
    sVec3 normal;
    sVec3 edge1;
    sVec3 edge2;

    if (triangle->gsState == PRIM_STATE_TRANSPARENT) {
        shape = &prims->transparent[half];
        partSize = &prims->transparentSize[half];
    } else {
        shape = &prims->opaque[half];
        partSize = &prims->opaqueSize[half];
    }
    newPart = FALSE;
    if (*partSize + TRIANGLE_QWC > PART_QWC) {
        newPart = TRUE;
    }
    if (prims->triangleTexture != triangle->texture) {
        newPart = TRUE;
        shape->textures[shape->numTextures] = triangle->texture;
        shape->textureSize += triangle->texture->size;
        shape->numTextures++;
        prims->triangleTexture = triangle->texture;
    }
    if (!newPart) {
        part = &shape->parts[shape->numParts - 1];
    } else {
        part = &shape->parts[shape->numParts];
        shape->numParts++;
        if (triangle->gsState == PRIM_STATE_TRANSPARENT) {
            shape->numParts3++;
        } else {
            shape->numParts1++;
        }
        part->gsState = triangle->gsState;
        part->textureIndex = shape->numTextures - 1;
        part->firstStrip = shape->numStrips;
        part->firstVertex = shape->numVertices;
        shape->numColors = ALIGN_COLORS(shape->numColors);
        part->firstColor = shape->numColors;
        part->numStrips = 0;
        part->numVertices = 0;
        part->texGen = NULL;
        *partSize = 0;
    }
    *partSize += TRIANGLE_QWC;

    strip = shape->strips[shape->numStrips];
    position = &shape->positions[shape->numVertices];
    texCoord = &shape->texCoords[shape->numVertices];
    color = &shape->colors[shape->numColors];
    strip[3] = 3;
    Vec3_Subtract(&edge1, &triangle->vertices[2].pos, &triangle->vertices[0].pos);
    Vec3_Subtract(&edge2, &triangle->vertices[1].pos, &triangle->vertices[0].pos);
    Vec3_Cross(&normal, &edge1, &edge2);
    Vec3_Set(&position->xyz, triangle->vertices[0].pos.x, triangle->vertices[0].pos.y,
             triangle->vertices[0].pos.z);
    texCoord->x = triangle->vertices[0].u;
    texCoord->y = triangle->vertices[0].v;
    texCoord->z = normal.x;
    texCoord->w = normal.y;
    position->w = normal.z;
    *color = triangle->vertices[0].color;
    position++;
    texCoord++;
    color++;
    Vec3_Set(&position->xyz, triangle->vertices[1].pos.x, triangle->vertices[1].pos.y,
             triangle->vertices[1].pos.z);
    texCoord->x = triangle->vertices[1].u;
    texCoord->y = triangle->vertices[1].v;
    texCoord->z = normal.x;
    texCoord->w = normal.y;
    position->w = normal.z;
    *color = triangle->vertices[1].color;
    position++;
    texCoord++;
    color++;
    Vec3_Set(&position->xyz, triangle->vertices[2].pos.x, triangle->vertices[2].pos.y,
             triangle->vertices[2].pos.z);
    texCoord->x = triangle->vertices[2].u;
    texCoord->y = triangle->vertices[2].v;
    texCoord->z = normal.x;
    texCoord->w = normal.y;
    position->w = normal.z;
    *color = triangle->vertices[2].color;

    part->numStrips++;
    part->numVertices += 3;
    shape->numTriangles++;
    shape->numVertices += 3;
    shape->numColors += 3;
    shape->numStrips++;
}

/* Adds a quad of the world, as two triangles. */
void Prim_AddQuad(const sPrimQuad *quad) {
    sPrimTriangle triangle;

    triangle.gsState = quad->gsState;
    triangle.texture = quad->texture;
    triangle.vertices[0] = quad->vertices[0];
    triangle.vertices[1] = quad->vertices[1];
    triangle.vertices[2] = quad->vertices[3];
    triangle.vertices[0].u = quad->vertices[0].u;
    triangle.vertices[0].v = quad->vertices[0].v;
    triangle.vertices[1].u = quad->vertices[1].u;
    triangle.vertices[1].v = quad->vertices[1].v;
    triangle.vertices[3].u = quad->vertices[3].u;       // BUG: past the end; 2 was meant
    triangle.vertices[3].v = quad->vertices[3].v;
    Prim_AddTriangle(&triangle);
    triangle.vertices[0] = quad->vertices[1];
    triangle.vertices[1] = quad->vertices[2];
    triangle.vertices[2] = quad->vertices[3];
    triangle.vertices[0].u = quad->vertices[1].u;
    triangle.vertices[0].v = quad->vertices[1].v;
    triangle.vertices[1].u = quad->vertices[2].u;
    triangle.vertices[1].v = quad->vertices[2].v;
    triangle.vertices[2].u = quad->vertices[3].u;
    triangle.vertices[2].v = quad->vertices[3].v;
    Prim_AddTriangle(&triangle);
}

/* Does nothing in the game: what draws with lines, as Prim_AddBox, does not show. */
void Prim_AddLine(const sPrimLine *line) {
}

/* Adds a point of the world. Never called. */
void Prim_AddPoint(const sPrimPoint *point) {
    sRdr *rdr = &g_rdr;
    sCamera *camera = rdr->camera;
    sDmaTag *packet;
    u32 qwc;
    u32 half;
    sDmaTag *tag;
    sPrims *prims = &gRdrPrimBufMgr;
    sVec3 pos;
    sVec3 view;
    f32 x;
    f32 y;
    f32 z;
    f32 w;

    Vec3_Copy(&pos, &point->pos);
    Vec3_OffsetBack(&pos, &camera->pos);
    Vec3_MulMatTransposed(&view, &pos, &camera->rot);
    w = 1.0f / view.z;
    z = w * (4294967296.0f / 100.0f);
    x = 2048.0f + view.x * w * camera->lens.scaleX;
    y = 2048.0f - view.y * w * camera->lens.scaleY;

    half = rdr->frame & 1;
    qwc = prims->numPointQwords[half];
    packet = prims->pointPackets[half];
    packet += qwc;
    if (point->gsState != prims->pointGsState) {
        tag = packet;
        packet = tag + 1;
        qwc = Rdr_GifBpt((u64 *)packet, point->gsState, SCE_GS_PRIM_POINT);
        packet += qwc;
        prims->numPointQwords[half] += qwc + 1;
        PRIM_SET_DIRECT(tag, qwc);
    }
    tag = packet;
    packet = tag + 1;
    qwc = Rdr_GifVertPoint((u64 *)packet, 1, x, y, z, point->color);
    prims->numPointQwords[half] += qwc + 1;
    PRIM_SET_DIRECT(tag, qwc);
}

/* Adds a line from one place of the world to another. */
void Prim_AddLineBetween(const sVec3 *start, const sVec3 *end, u32 color) {
    sPrimLine line = gPrimBufLineIdentity;

    line.vertices[0].color = color;
    line.vertices[1].color = color;
    line.vertices[0].pos.x = start->x;
    line.vertices[0].pos.y = start->y;
    line.vertices[0].pos.z = start->z;
    line.vertices[1].pos.x = end->x;
    line.vertices[1].pos.y = end->y;
    line.vertices[1].pos.z = end->z;
    Prim_AddLine(&line);
}

/* Adds a part of a ring around a place of the world, centered on a direction. Never called. */
void Prim_AddRingTowards(const sVec3 *center, const sVec3 *offset, u16 angle, f32 radius2, u32 color1,
                         u32 color2, u8 flags) {
    f32 radius1 = Vec3_GetLength(offset);
    u16 direction = Angle_Get(offset->x, offset->z);
    u16 start = Angle_FromDegrees(90) - direction - angle / 2;

    Prim_AddSector(center, &g_vec3Zero, angle, start, radius1, radius2, color1, color2, flags);
}

/*
 * Adds a trapezoid on the ground, `distance` around the end of a vector: a band along its outline, with the
 * inner side a unit nearer to `target`, and a fan from there to the target. `flags` is not used. Never
 * called.
 */
void Prim_AddTrapezoid(const sVec3 *center, const sVec3 *vector, f32 distance, f32 width1, f32 width2,
                       const sVec2 *target, u32 color1, u32 color2, u8 flags) {
    sVec2 direction;
    sVec2 side;
    sVec2 inner;
    sPrimQuad quad;
    sPrimTriangle triangle;
    u32 numSteps = 2;
    f32 alpha1;
    f32 alpha2;
    f32 length;
    f32 nearEnd;
    f32 farEnd;
    u32 i;

    alpha1 = (color1 >> 24) * (1.0f / 127.0f);      // sic: nothing uses the two
    alpha2 = (color2 >> 24) * (1.0f / 127.0f);
    if (alpha1 < 0.05f) {
        alpha1 = 0.05f;
    }
    if (alpha2 < 0.05f) {
        alpha2 = 0.05f;
    }
    if (alpha1 > 0.95f) {
        alpha1 = 0.95f;
    }
    if (alpha2 > 0.95f) {
        alpha2 = 0.95f;
    }
    direction.x = vector->x;
    direction.y = vector->z;
    length = Vec2_GetLength(&direction);
    Vec2_NormalizeFast(&direction);
    farEnd = length + distance;
    nearEnd = farEnd - distance * 2.0f;
    side.x = direction.y;
    side.y = -direction.x;

    quad = gPrimBufQuadIdentity;
    quad.texture = gpAlphaTexture;
    quad.gsState = PRIM_STATE_TRANSPARENT;
    triangle = gPrimBufTriIdentity;
    triangle.texture = gpAlphaTexture;
    triangle.gsState = PRIM_STATE_TRANSPARENT;
    triangle.vertices[0].u = 1.0f;
    triangle.vertices[0].v = 1.0f;
    triangle.vertices[1].u = 1.0f;
    triangle.vertices[1].v = 1.0f;
    triangle.vertices[2].u = 1.0f;
    triangle.vertices[2].v = 1.0f;
    quad.vertices[0].u = 1.0f;
    quad.vertices[0].v = 1.0f;
    quad.vertices[1].u = 1.0f;
    quad.vertices[1].v = 1.0f;
    quad.vertices[2].u = 1.0f;
    quad.vertices[2].v = 1.0f;
    quad.vertices[3].u = 1.0f;
    quad.vertices[3].v = 1.0f;
    quad.vertices[0].color = color1;
    quad.vertices[1].color = color1;
    quad.vertices[2].color = color1;
    quad.vertices[3].color = color1;
    triangle.vertices[0].color = color1;
    triangle.vertices[1].color = color1;
    triangle.vertices[2].color = color2;
    quad.vertices[0].pos.y = center->y;
    quad.vertices[1].pos.y = center->y;
    quad.vertices[2].pos.y = center->y;
    quad.vertices[3].pos.y = center->y;
    triangle.vertices[0].pos.y = center->y;
    triangle.vertices[1].pos.y = center->y;
    triangle.vertices[2].pos.y = center->y;

    quad.vertices[0].pos.x = center->x + nearEnd * direction.x - width1 * side.x;
    quad.vertices[0].pos.z = center->z + nearEnd * direction.y - width1 * side.y;
    inner.x = target->x - quad.vertices[0].pos.x;
    inner.y = target->y - quad.vertices[0].pos.z;
    Vec2_NormalizeFast(&inner);
    quad.vertices[3].pos.x = target->x - inner.x;
    quad.vertices[3].pos.z = target->y - inner.y;
    triangle.vertices[2].pos.x = target->x;
    triangle.vertices[2].pos.z = target->y;
    for (i = 1; i <= numSteps; i++) {
        f32 t = (f32)(i * 2) / numSteps - 1.0f;

        quad.vertices[1].pos.x = quad.vertices[0].pos.x;
        quad.vertices[1].pos.z = quad.vertices[0].pos.z;
        quad.vertices[2].pos.x = quad.vertices[3].pos.x;
        quad.vertices[2].pos.z = quad.vertices[3].pos.z;
        quad.vertices[0].pos.x = center->x + nearEnd * direction.x + (t * width1) * side.x;
        quad.vertices[0].pos.z = center->z + nearEnd * direction.y + (t * width1) * side.y;
        inner.x = target->x - quad.vertices[0].pos.x;
        inner.y = target->y - quad.vertices[0].pos.z;
        Vec2_NormalizeFast(&inner);
        quad.vertices[3].pos.x = target->x - inner.x;
        quad.vertices[3].pos.z = target->y - inner.y;
        Prim_AddQuad(&quad);
        triangle.vertices[0].pos.x = quad.vertices[3].pos.x;
        triangle.vertices[0].pos.z = quad.vertices[3].pos.z;
        triangle.vertices[1].pos.x = quad.vertices[2].pos.x;
        triangle.vertices[1].pos.z = quad.vertices[2].pos.z;
        Prim_AddTriangle(&triangle);
    }
    for (i = 1; i <= numSteps; i++) {
        f32 t = (f32)i / numSteps;
        f32 distanceNow = farEnd * t + nearEnd * (1.0f - t);
        f32 width = width2 * t + width1 * (1.0f - t);

        quad.vertices[1].pos.x = quad.vertices[0].pos.x;
        quad.vertices[1].pos.z = quad.vertices[0].pos.z;
        quad.vertices[2].pos.x = quad.vertices[3].pos.x;
        quad.vertices[2].pos.z = quad.vertices[3].pos.z;
        quad.vertices[0].pos.x = center->x + distanceNow * direction.x + width * side.x;
        quad.vertices[0].pos.z = center->z + distanceNow * direction.y + width * side.y;
        inner.x = target->x - quad.vertices[0].pos.x;
        inner.y = target->y - quad.vertices[0].pos.z;
        Vec2_NormalizeFast(&inner);
        quad.vertices[3].pos.x = target->x - inner.x;
        quad.vertices[3].pos.z = target->y - inner.y;
        Prim_AddQuad(&quad);
        triangle.vertices[0].pos.x = quad.vertices[3].pos.x;
        triangle.vertices[0].pos.z = quad.vertices[3].pos.z;
        triangle.vertices[1].pos.x = quad.vertices[2].pos.x;
        triangle.vertices[1].pos.z = quad.vertices[2].pos.z;
        Prim_AddTriangle(&triangle);
    }
    for (i = 1; i <= numSteps; i++) {
        f32 t = (f32)(i * 2) / numSteps - 1.0f;

        quad.vertices[1].pos.x = quad.vertices[0].pos.x;
        quad.vertices[1].pos.z = quad.vertices[0].pos.z;
        quad.vertices[2].pos.x = quad.vertices[3].pos.x;
        quad.vertices[2].pos.z = quad.vertices[3].pos.z;
        quad.vertices[0].pos.x = center->x + farEnd * direction.x - (t * width2) * side.x;
        quad.vertices[0].pos.z = center->z + farEnd * direction.y - (t * width2) * side.y;
        inner.x = target->x - quad.vertices[0].pos.x;
        inner.y = target->y - quad.vertices[0].pos.z;
        Vec2_NormalizeFast(&inner);
        quad.vertices[3].pos.x = target->x - inner.x;
        quad.vertices[3].pos.z = target->y - inner.y;
        Prim_AddQuad(&quad);
        triangle.vertices[0].pos.x = quad.vertices[3].pos.x;
        triangle.vertices[0].pos.z = quad.vertices[3].pos.z;
        triangle.vertices[1].pos.x = quad.vertices[2].pos.x;
        triangle.vertices[1].pos.z = quad.vertices[2].pos.z;
        Prim_AddTriangle(&triangle);
    }
    for (i = 1; i <= numSteps; i++) {
        f32 t = (f32)i / numSteps;
        f32 distanceNow = nearEnd * t + farEnd * (1.0f - t);
        f32 width = width1 * t + width2 * (1.0f - t);

        quad.vertices[1].pos.x = quad.vertices[0].pos.x;
        quad.vertices[1].pos.z = quad.vertices[0].pos.z;
        quad.vertices[2].pos.x = quad.vertices[3].pos.x;
        quad.vertices[2].pos.z = quad.vertices[3].pos.z;
        quad.vertices[0].pos.x = center->x + distanceNow * direction.x - width * side.x;
        quad.vertices[0].pos.z = center->z + distanceNow * direction.y - width * side.y;
        inner.x = target->x - quad.vertices[0].pos.x;
        inner.y = target->y - quad.vertices[0].pos.z;
        Vec2_NormalizeFast(&inner);
        quad.vertices[3].pos.x = target->x - inner.x;
        quad.vertices[3].pos.z = target->y - inner.y;
        Prim_AddQuad(&quad);
        triangle.vertices[0].pos.x = quad.vertices[3].pos.x;
        triangle.vertices[0].pos.z = quad.vertices[3].pos.z;
        triangle.vertices[1].pos.x = quad.vertices[2].pos.x;
        triangle.vertices[1].pos.z = quad.vertices[2].pos.z;
        Prim_AddTriangle(&triangle);
    }
}

/*
 * Adds a sector of a cylinder, from `start` and `angle` wide, around a place of the world: its faces if bit 0
 * of `flags` is set, its edges if not. Without a normal it lies on the ground.
 */
void Prim_AddSector(const sVec3 *center, const sVec3 *normal, u16 angle, u16 start, f32 radius, f32 height,
                    u32 color1, u32 color2, u8 flags) {
    sMat33 mat;
    sVec3 points[SECTOR_POINTS + 1];
    sVec3 up;
    u32 step = 65536 / SECTOR_POINTS;
    u16 numSteps = angle / step;
    f32 alpha1;
    f32 alpha2;
    u16 i;

    alpha1 = (color1 >> 24) * (1.0f / 127.0f);
    alpha2 = (color2 >> 24) * (1.0f / 127.0f);
    if (alpha1 < 0.05f) {
        alpha1 = 0.05f;
    }
    if (alpha2 < 0.05f) {
        alpha2 = 0.05f;
    }
    if (alpha1 > 0.95f) {
        alpha1 = 0.95f;
    }
    if (alpha2 > 0.95f) {
        alpha2 = 0.95f;
    }
    if (numSteps > 0) {
        if (Vec3_IsEqual(normal, &g_vec3Zero)) {
            sVec3 defaultNormal = { 0.0f, 1.0f, 0.0f };

            Mat33_FromDirection(&mat, &defaultNormal);
            Vec3_Copy(&up, &defaultNormal);
        } else {
            Mat33_FromDirection(&mat, normal);
            Vec3_Copy(&up, normal);
        }
        Vec3_NormalizeFast(&up);
        Vec3_ScaleBy(&up, height);
        if (flags & 1) {
            sPrimTriangle triangle;
            sPrimQuad quad;

            quad = gPrimBufQuadIdentity;
            triangle = gPrimBufTriIdentity;
            triangle.texture = gpAlphaTexture;
            triangle.gsState = PRIM_STATE_TRANSPARENT;
            triangle.vertices[0].u = 1.0f;
            triangle.vertices[0].v = alpha2;
            triangle.vertices[1].u = 1.0f;
            triangle.vertices[1].v = alpha2;
            triangle.vertices[2].u = 1.0f;
            triangle.vertices[2].v = alpha1;
            triangle.vertices[0].color = color2;
            triangle.vertices[1].color = color2;
            triangle.vertices[2].color = color1;
            quad.texture = gpAlphaTexture;
            quad.gsState = PRIM_STATE_TRANSPARENT;
            quad.vertices[0].u = 1.0f;
            quad.vertices[1].u = 1.0f;
            quad.vertices[2].u = 1.0f;
            quad.vertices[3].u = 1.0f;
            for (i = 0; i < numSteps + 1; i++) {
                u16 now = start + i * step;
                f32 x = Angle_Cos(now) * radius;
                f32 y = Angle_Sin(now) * radius;

                points[i].x = mat.m[0][0] * x + mat.m[1][0] * y;
                points[i].y = mat.m[0][1] * x + mat.m[1][1] * y;
                points[i].z = mat.m[0][2] * x + mat.m[1][2] * y;
                Vec3_Offset(&points[i], center);
            }
            Vec3_Copy(&triangle.vertices[2].pos, center);

            i = 0;
            quad.vertices[0].color = color1;
            quad.vertices[1].color = color1;
            quad.vertices[2].color = color2;
            quad.vertices[3].color = color2;
            quad.vertices[0].v = alpha1;
            quad.vertices[1].v = alpha1;
            quad.vertices[2].v = alpha2;
            quad.vertices[3].v = alpha2;
            Vec3_Copy(&quad.vertices[0].pos, &triangle.vertices[2].pos);
            Vec3_Add(&quad.vertices[1].pos, &quad.vertices[0].pos, &up);
            Vec3_Add(&quad.vertices[2].pos, &points[0], &up);
            Vec3_Copy(&quad.vertices[3].pos, &points[0]);
            Prim_AddQuad(&quad);

            quad.vertices[0].color = color2;
            quad.vertices[1].color = color2;
            quad.vertices[2].color = color2;
            quad.vertices[3].color = color2;
            quad.vertices[0].v = alpha2;
            quad.vertices[1].v = alpha2;
            quad.vertices[2].v = alpha2;
            quad.vertices[3].v = alpha2;
            for (; i < numSteps; i++) {
                triangle.vertices[0].pos.x = quad.vertices[0].pos.x = points[i].x;
                triangle.vertices[0].pos.y = quad.vertices[0].pos.y = points[i].y;
                triangle.vertices[0].pos.z = quad.vertices[0].pos.z = points[i].z;
                triangle.vertices[1].pos.x = quad.vertices[3].pos.x = points[(i + 1) % SECTOR_POINTS].x;
                triangle.vertices[1].pos.y = quad.vertices[3].pos.y = points[(i + 1) % SECTOR_POINTS].y;
                triangle.vertices[1].pos.z = quad.vertices[3].pos.z = points[(i + 1) % SECTOR_POINTS].z;
                Vec3_Add(&quad.vertices[2].pos, &quad.vertices[3].pos, &up);
                Vec3_Add(&quad.vertices[1].pos, &quad.vertices[0].pos, &up);
                Prim_AddTriangle(&triangle);
                Prim_AddQuad(&quad);
            }

            Vec3_Offset(&triangle.vertices[2].pos, &up);
            for (i = 0; i < numSteps; i++) {
                Vec3_Add(&triangle.vertices[1].pos, &points[i], &up);
                Vec3_Add(&triangle.vertices[0].pos, &points[(i + 1) % SECTOR_POINTS], &up);
                Prim_AddTriangle(&triangle);
            }

            Vec3_Copy(&triangle.vertices[2].pos, center);
            quad.vertices[0].color = color1;
            quad.vertices[1].color = color2;
            quad.vertices[2].color = color2;
            quad.vertices[3].color = color1;
            quad.vertices[0].v = alpha1;
            quad.vertices[1].v = alpha2;
            quad.vertices[2].v = alpha2;
            quad.vertices[3].v = alpha1;
            Vec3_Copy(&quad.vertices[0].pos, &triangle.vertices[2].pos);
            Vec3_Copy(&quad.vertices[1].pos, &points[i]);
            Vec3_Add(&quad.vertices[2].pos, &quad.vertices[1].pos, &up);
            Vec3_Add(&quad.vertices[3].pos, &quad.vertices[0].pos, &up);
            Prim_AddQuad(&quad);
        } else {
            sPrimLine line = gPrimBufLineIdentity;
            u32 numPoints = numSteps + 1;

            line.vertices[0].color = color1;
            line.vertices[1].color = color1;
            for (i = 0; i < numPoints; i++) {
                u16 now = start + i * step;
                f32 x = Angle_Cos(now) * radius;
                f32 y = Angle_Sin(now) * radius;

                points[i].x = mat.m[0][0] * x + mat.m[1][0] * y;
                points[i].y = mat.m[0][1] * x + mat.m[1][1] * y;
                points[i].z = mat.m[0][2] * x + mat.m[1][2] * y;
                Vec3_Offset(&points[i], center);
            }
            Vec3_Add(&line.vertices[1].pos, center, &up);
            Vec3_Copy(&line.vertices[0].pos, center);
            Prim_AddLine(&line);
            Vec3_Add(&line.vertices[0].pos, &points[0], &up);
            Vec3_Add(&line.vertices[1].pos, center, &up);
            Prim_AddLine(&line);
            Vec3_Copy(&line.vertices[0].pos, &points[0]);
            Vec3_Copy(&line.vertices[1].pos, center);
            Prim_AddLine(&line);
            Vec3_Add(&line.vertices[1].pos, &points[0], &up);
            Prim_AddLine(&line);
            for (i = 0; i < numSteps; i++) {
                Vec3_Copy(&line.vertices[0].pos, &points[i]);
                Vec3_Copy(&line.vertices[1].pos, &points[(i + 1) % SECTOR_POINTS]);
                Prim_AddLine(&line);
            }
            for (i = 0; i < numSteps; i++) {
                Vec3_Add(&line.vertices[0].pos, &points[i], &up);
                Vec3_Add(&line.vertices[1].pos, &points[(i + 1) % SECTOR_POINTS], &up);
                Prim_AddLine(&line);
            }
            Vec3_Add(&line.vertices[0].pos, center, &up);
            Prim_AddLine(&line);
            Vec3_Copy(&line.vertices[1].pos, &points[i]);
            Vec3_Copy(&line.vertices[0].pos, center);
            Prim_AddLine(&line);
            Vec3_Add(&line.vertices[0].pos, &points[i], &up);
            Vec3_Copy(&line.vertices[1].pos, &points[i]);
            Prim_AddLine(&line);
        }
    }
}

/* Adds three circles around a place of the world. */
void Prim_AddSphere(const sVec3 *center, f32 radius, u32 color) {
    sPrimLine line;
    u16 i;
    u16 numPoints = CIRCLE_POINTS;

    line = gPrimBufLineIdentity;
    line.vertices[0].color = color;
    line.vertices[1].color = color;
    line.vertices[0].pos.z = center->z;
    line.vertices[1].pos.z = center->z;
    for (i = 0; i < numPoints; i++) {
        line.vertices[0].pos.x = center->x + s_circleCos[i] * radius;
        line.vertices[0].pos.y = center->y + s_circleSin[i] * radius;
        line.vertices[1].pos.x = center->x + s_circleCos[(i + 1) % numPoints] * radius;
        line.vertices[1].pos.y = center->y + s_circleSin[(i + 1) % numPoints] * radius;
        Prim_AddLine(&line);
    }
    line.vertices[0].pos.y = center->y;
    line.vertices[1].pos.y = center->y;
    for (i = 0; i < numPoints; i++) {
        line.vertices[0].pos.x = center->x + s_circleCos[i] * radius;
        line.vertices[0].pos.z = center->z + s_circleSin[i] * radius;
        line.vertices[1].pos.x = center->x + s_circleCos[(i + 1) % numPoints] * radius;
        line.vertices[1].pos.z = center->z + s_circleSin[(i + 1) % numPoints] * radius;
        Prim_AddLine(&line);
    }
    line.vertices[0].pos.x = center->x;
    line.vertices[1].pos.x = center->x;
    for (i = 0; i < numPoints; i++) {
        line.vertices[0].pos.z = center->z + s_circleCos[i] * radius;
        line.vertices[0].pos.y = center->y + s_circleSin[i] * radius;
        line.vertices[1].pos.z = center->z + s_circleCos[(i + 1) % numPoints] * radius;
        line.vertices[1].pos.y = center->y + s_circleSin[(i + 1) % numPoints] * radius;
        Prim_AddLine(&line);
    }
}

/* Adds the edges of a box. */
void Prim_AddBox(const sVec3 *corner, const sVec3 *size, u32 color) {
    sPrimLine line = gPrimBufLineIdentity;

    line.vertices[0].color = color;
    line.vertices[1].color = color;
    line.vertices[0].pos.x = corner->x;
    line.vertices[0].pos.y = corner->y;
    line.vertices[0].pos.z = corner->z;
    line.vertices[1].pos.x = corner->x + size->x;
    line.vertices[1].pos.y = corner->y;
    line.vertices[1].pos.z = corner->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x;
    line.vertices[1].pos.y = corner->y + size->y;
    line.vertices[1].pos.z = corner->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x;
    line.vertices[1].pos.y = corner->y;
    line.vertices[1].pos.z = corner->z + size->z;
    Prim_AddLine(&line);

    line.vertices[0].pos.x = corner->x + size->x;
    line.vertices[0].pos.y = corner->y;
    line.vertices[0].pos.z = corner->z + size->z;
    line.vertices[1].pos.x = corner->x + size->x;
    line.vertices[1].pos.y = corner->y;
    line.vertices[1].pos.z = corner->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x + size->x;
    line.vertices[1].pos.y = corner->y + size->y;
    line.vertices[1].pos.z = corner->z + size->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x;
    line.vertices[1].pos.y = corner->y;
    line.vertices[1].pos.z = corner->z + size->z;
    Prim_AddLine(&line);

    line.vertices[0].pos.x = corner->x + size->x;
    line.vertices[0].pos.y = corner->y + size->y;
    line.vertices[0].pos.z = corner->z;
    line.vertices[1].pos.x = corner->x + size->x;
    line.vertices[1].pos.y = corner->y;
    line.vertices[1].pos.z = corner->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x + size->x;
    line.vertices[1].pos.y = corner->y + size->y;
    line.vertices[1].pos.z = corner->z + size->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x;
    line.vertices[1].pos.y = corner->y + size->y;
    line.vertices[1].pos.z = corner->z;
    Prim_AddLine(&line);

    line.vertices[0].pos.x = corner->x;
    line.vertices[0].pos.y = corner->y + size->y;
    line.vertices[0].pos.z = corner->z + size->z;
    line.vertices[1].pos.x = corner->x;
    line.vertices[1].pos.y = corner->y;
    line.vertices[1].pos.z = corner->z + size->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x + size->x;
    line.vertices[1].pos.y = corner->y + size->y;
    line.vertices[1].pos.z = corner->z + size->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = corner->x;
    line.vertices[1].pos.y = corner->y + size->y;
    line.vertices[1].pos.z = corner->z;
    Prim_AddLine(&line);
}

/* Adds the edges of a cylinder. */
void Prim_AddCylinder(const sVec3 *center, const sVec3 *direction, f32 length, f32 radius, u32 color) {
    sPrimLine line;
    sMat33 mat;
    sVec3 points[CIRCLE_POINTS * 2];
    f32 x;
    f32 y;
    u32 i;

    Mat33_FromDirection(&mat, direction);
    line = gPrimBufLineIdentity;
    line.gsState = GS_STATE_OPAQUE;
    line.vertices[0].color = color;
    line.vertices[1].color = color;
    for (i = 0; i < CIRCLE_POINTS; i++) {
        x = s_circleCos[i] * radius;
        y = s_circleSin[i] * radius;
        points[i].x = mat.m[0][0] * x + mat.m[1][0] * y;
        points[i].y = mat.m[0][1] * x + mat.m[1][1] * y;
        points[i].z = mat.m[0][2] * x + mat.m[1][2] * y;
        Vec3_Offset(&points[i], center);
    }
    for (i = 0; i < CIRCLE_POINTS; i++) {
        x = s_circleCos[i] * radius;
        y = s_circleSin[i] * radius;
        points[i + CIRCLE_POINTS].x = mat.m[0][0] * x + mat.m[1][0] * y + mat.m[2][0] * length;
        points[i + CIRCLE_POINTS].y = mat.m[0][1] * x + mat.m[1][1] * y + mat.m[2][1] * length;
        points[i + CIRCLE_POINTS].z = mat.m[0][2] * x + mat.m[1][2] * y + mat.m[2][2] * length;
        Vec3_Offset(&points[i + CIRCLE_POINTS], center);
    }
    for (i = 0; i < CIRCLE_POINTS - 1; i++) {
        line.vertices[0].pos.x = points[i].x;
        line.vertices[0].pos.y = points[i].y;
        line.vertices[0].pos.z = points[i].z;
        line.vertices[1].pos.x = points[i + 1].x;
        line.vertices[1].pos.y = points[i + 1].y;
        line.vertices[1].pos.z = points[i + 1].z;
        Prim_AddLine(&line);
        line.vertices[1].pos.x = points[i + CIRCLE_POINTS].x;
        line.vertices[1].pos.y = points[i + CIRCLE_POINTS].y;
        line.vertices[1].pos.z = points[i + CIRCLE_POINTS].z;
        Prim_AddLine(&line);
        line.vertices[0].pos.x = points[i + CIRCLE_POINTS + 1].x;
        line.vertices[0].pos.y = points[i + CIRCLE_POINTS + 1].y;
        line.vertices[0].pos.z = points[i + CIRCLE_POINTS + 1].z;
        Prim_AddLine(&line);
    }
    line.vertices[0].pos.x = points[i].x;
    line.vertices[0].pos.y = points[i].y;
    line.vertices[0].pos.z = points[i].z;
    line.vertices[1].pos.x = points[0].x;
    line.vertices[1].pos.y = points[0].y;
    line.vertices[1].pos.z = points[0].z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = points[i + CIRCLE_POINTS].x;
    line.vertices[1].pos.y = points[i + CIRCLE_POINTS].y;
    line.vertices[1].pos.z = points[i + CIRCLE_POINTS].z;
    Prim_AddLine(&line);
    line.vertices[0].pos.x = points[CIRCLE_POINTS].x;
    line.vertices[0].pos.y = points[CIRCLE_POINTS].y;
    line.vertices[0].pos.z = points[CIRCLE_POINTS].z;
    Prim_AddLine(&line);
}

/* Nothing is left of it. Never called. (prototype name) */
void Rdr_ShowDSV(sDsv *dsv, sMat33 *rot, sVec3 *pos, u8 *pMtxPalette) {
}

/* Nothing is left of it. Never called. (prototype name) */
void Rdr_ShowShapeNormals(sShape *shape, sMat33 *rot, sVec3 *pos) {
}

/* Adds an arrow of lines from a place of the world: `vector` is where its point is from there. */
void Prim_AddVector(const sVec3 *start, const sVec3 *vector, u32 color) {
    sPrimLine line;
    sMat33 mat;

    line = gPrimBufLineIdentity;
    line.vertices[0].color = color;
    line.vertices[1].color = color;
    Mat33_FromDirection(&mat, vector);
    line.vertices[1].pos.x = start->x;
    line.vertices[1].pos.y = start->y;
    line.vertices[1].pos.z = start->z;
    line.vertices[0].pos.x = start->x + vector->x;
    line.vertices[0].pos.y = start->y + vector->y;
    line.vertices[0].pos.z = start->z + vector->z;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = line.vertices[0].pos.x - (vector->x - (mat.m[0][0] + mat.m[1][0])) * 0.2f;
    line.vertices[1].pos.y = line.vertices[0].pos.y - (vector->y - (mat.m[0][1] + mat.m[1][1])) * 0.2f;
    line.vertices[1].pos.z = line.vertices[0].pos.z - (vector->z - (mat.m[0][2] + mat.m[1][2])) * 0.2f;
    Prim_AddLine(&line);
    line.vertices[1].pos.x = line.vertices[0].pos.x - (vector->x + (mat.m[0][0] + mat.m[1][0])) * 0.2f;
    line.vertices[1].pos.y = line.vertices[0].pos.y - (vector->y + (mat.m[0][1] + mat.m[1][1])) * 0.2f;
    line.vertices[1].pos.z = line.vertices[0].pos.z - (vector->z + (mat.m[0][2] + mat.m[1][2])) * 0.2f;
    Prim_AddLine(&line);
}

/* Adds the bones of a skeleton: the ones whose parent is on the left or on the right in other colors. */
void Prim_AddSkeleton(const sSkel *skel, const sSkelPose *pose, u32 color) {
    u32 leftColor;
    int i;
    const sVec3 *start;
    u32 boneColor;

    for (i = 0; i < skel->numBones; i++) {
        if (skel->bones[i].parent >= 0) {
            start = &pose->pos[skel->bones[i].parent];
            leftColor = strstr(skel->bones[skel->bones[i].parent].name, "Left") ? COLOR_LEFT : color;
            boneColor = strstr(skel->bones[skel->bones[i].parent].name, "Right") ? COLOR_RIGHT : leftColor;
            Prim_AddBone(start, &pose->pos[i], boneColor);
        }
    }
}

/* Adds a bone: two pyramids that share their base, near its start. */
void Prim_AddBone(const sVec3 *start, const sVec3 *end, u32 color) {
    sPrimLine line = gPrimBufLineIdentity;
    sMat33 mat;
    sVec3 direction;
    sVec3 offset;
    sVec3 points[6];                        // the ends, then the base
    f32 length;
    f32 width;

    line.vertices[0].color = color;
    line.vertices[1].color = color;
    line.gsState = GS_STATE_OPAQUE_ON_TOP;
    Vec3_Copy(&points[0], start);
    Vec3_Copy(&points[1], end);
    Vec3_Subtract(&direction, end, start);
    length = Vec3_GetLength(&direction);
    width = length * 0.25f;
    Vec3_ScaleBy(&direction, 1.0f / length);
    Mat33_FromDirection(&mat, &direction);
    Vec3_Set(&offset, width * 0.75f, 0.0f, width);
    Vec3_MulMat(&points[2], &offset, &mat);
    Vec3_Offset(&points[2], start);
    Vec3_Set(&offset, 0.0f, width * 0.75f, width);
    Vec3_MulMat(&points[3], &offset, &mat);
    Vec3_Offset(&points[3], start);
    Vec3_Set(&offset, -width * 0.75f, 0.0f, width);
    Vec3_MulMat(&points[4], &offset, &mat);
    Vec3_Offset(&points[4], start);
    Vec3_Set(&offset, 0.0f, -width * 0.75f, width);
    Vec3_MulMat(&points[5], &offset, &mat);
    Vec3_Offset(&points[5], start);

    Vec3_Copy(&line.vertices[0].pos, start);
    Vec3_Copy(&line.vertices[1].pos, end);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[1].pos, &points[2]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[1].pos, &points[3]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[1].pos, &points[4]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[1].pos, &points[5]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[2]);
    Vec3_Copy(&line.vertices[1].pos, end);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[3]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[4]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[5]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[2]);
    Vec3_Copy(&line.vertices[1].pos, &points[3]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[3]);
    Vec3_Copy(&line.vertices[1].pos, &points[4]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[4]);
    Vec3_Copy(&line.vertices[1].pos, &points[5]);
    Prim_AddLine(&line);
    Vec3_Copy(&line.vertices[0].pos, &points[5]);
    Vec3_Copy(&line.vertices[1].pos, &points[2]);
    Prim_AddLine(&line);
}

/* Adds an arrow with a thickness, which lies on the ground. Never called. */
void Prim_AddArrow(const sVec3 *start, const sVec3 *end, f32 height, f32 width, f32 headWidth, f32 headLength,
                   u32 color1, u32 color2, int transparent) {
    sMat33 mat;
    sVec3 direction;
    sVec3 back;
    sPrimTriangle triangle;
    u32 i;
    f32 halfWidth = width * 0.5f;
    f32 halfHeadWidth = headWidth * 0.5f;
    f32 alpha1;
    f32 alpha2;

    alpha1 = (color1 >> 24) * (1.0f / 127.0f);      // sic: nothing uses the two
    alpha2 = (color2 >> 24) * (1.0f / 127.0f);
    if (alpha1 < 0.05f) {
        alpha1 = 0.05f;
    }
    if (alpha2 < 0.05f) {
        alpha2 = 0.05f;
    }
    if (alpha1 > 0.95f) {
        alpha1 = 0.95f;
    }
    if (alpha2 > 0.95f) {
        alpha2 = 0.95f;
    }
    triangle = gPrimBufTriIdentity;
    if (transparent) {
        triangle.texture = gpAlphaTexture;
        triangle.gsState = PRIM_STATE_TRANSPARENT;
    } else {
        triangle.texture = gpWhiteTexture;
        triangle.gsState = GS_STATE_OPAQUE;
    }
    Vec3_Subtract(&direction, end, start);
    Vec3_NormalizeFast(&direction);
    Vec3_Copy(&mat.rows[2], &direction);
    Vec3_Set(&mat.rows[1], 0.0f, 1.0f, 0.0f);
    Vec3_Cross(&mat.rows[0], &mat.rows[1], &mat.rows[2]);

    Vec3_Scale(&g_arrowVertices[0].pos, &mat.rows[0], halfWidth);
    Vec3_Scale(&g_arrowVertices[1].pos, &mat.rows[0], -halfWidth);
    Vec3_Copy(&g_arrowVertices[4].pos, end);
    Vec3_Scale(&back, &mat.rows[2], -headLength);
    Vec3_Copy(&g_arrowVertices[2].pos, &g_arrowVertices[1].pos);
    Vec3_Offset(&g_arrowVertices[2].pos, &back);
    Vec3_Copy(&g_arrowVertices[6].pos, &g_arrowVertices[0].pos);
    Vec3_Offset(&g_arrowVertices[6].pos, &back);
    Vec3_Scale(&g_arrowVertices[3].pos, &mat.rows[0], -halfHeadWidth);
    Vec3_Offset(&g_arrowVertices[3].pos, &back);
    Vec3_Scale(&g_arrowVertices[5].pos, &mat.rows[0], halfHeadWidth);
    Vec3_Offset(&g_arrowVertices[5].pos, &back);
    Vec3_Offset(&g_arrowVertices[0].pos, start);
    Vec3_Offset(&g_arrowVertices[1].pos, start);
    Vec3_Offset(&g_arrowVertices[2].pos, end);
    Vec3_Offset(&g_arrowVertices[3].pos, end);
    Vec3_Offset(&g_arrowVertices[5].pos, end);
    Vec3_Offset(&g_arrowVertices[6].pos, end);
    g_arrowVertices[0].color = color1;
    g_arrowVertices[1].color = color1;
    g_arrowVertices[2].color = color2;
    g_arrowVertices[3].color = color2;
    g_arrowVertices[4].color = color2;
    g_arrowVertices[5].color = color2;
    g_arrowVertices[6].color = color2;
    g_arrowVertices[7].color = color2;
    g_arrowVertices[0].u = 1.0f;
    g_arrowVertices[0].v = 1.0f;
    g_arrowVertices[1].u = 1.0f;
    g_arrowVertices[1].v = 1.0f;
    g_arrowVertices[7].u = 1.0f;
    g_arrowVertices[7].v = 1.0f;
    g_arrowVertices[8].u = 1.0f;
    g_arrowVertices[8].v = 1.0f;
    for (i = 2; i < ARROW_POINTS; i++) {
        g_arrowVertices[i].u = 1.0f;
        g_arrowVertices[i].v = 1.0f;
        g_arrowVertices[i + ARROW_POINTS].u = 1.0f;
        g_arrowVertices[i + ARROW_POINTS].v = 1.0f;
    }
    for (i = 0; i < ARROW_POINTS; i++) {
        Vec3_Copy(&g_arrowVertices[i + ARROW_POINTS].pos, &g_arrowVertices[i].pos);
        g_arrowVertices[i + ARROW_POINTS].pos.y += height;
        g_arrowVertices[i + ARROW_POINTS].color = g_arrowVertices[i].color;
    }
    for (i = 0; i < ARROW_TRIANGLES; i++) {
        u32 first = i * 3;

        memcpy(&triangle.vertices[0], &g_arrowVertices[g_arrowTriangles[first]], sizeof(sPrimVertex));
        memcpy(&triangle.vertices[2], &g_arrowVertices[g_arrowTriangles[first + 1]], sizeof(sPrimVertex));
        memcpy(&triangle.vertices[1], &g_arrowVertices[g_arrowTriangles[first + 2]], sizeof(sPrimVertex));
        Prim_AddTriangle(&triangle);
    }
}
