// shape.c -- models without bones: the .shp files
//
// Function names are invented unless noted; "sVUConst" and "sVUPL" are known.

#include "common.h"
#include "alpha.h"
#include "camera.h"
#include "cull.h"
#include "dma.h"
#include "dsv.h"
#include "libc.h"
#include "light.h"
#include "mat.h"
#include "mem.h"
#include "rdr.h"
#include "rdrmem.h"
#include "res.h"
#include "shape.h"
#include "texgen.h"
#include "texture.h"
#include "vec.h"
#include "vu.h"

#define SHAPE_MAX_OBJECTS   512             // in one frame

#define FAR_AWAY            100000.0f

sShapeSystem gRdrShpMgr;

static void Shape_InitConst(sVUConst *vuConst);

/* Allocates what the shapes of a frame need. */
void Shape_Init(void) {
    sShapeSystem *shapes = &gRdrShpMgr;

    g_rdr.shapes = shapes;
    memset(shapes, 0, sizeof(*shapes));
    shapes->consts[0] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    shapes->consts[1] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    shapes->objects[0] = Mem_Malloc(SHAPE_MAX_OBJECTS * sizeof(sVUPL), "sVUPL");
    shapes->objects[1] = Mem_Malloc(SHAPE_MAX_OBJECTS * sizeof(sVUPL), "sVUPL");
    memset(shapes->objects[0], 0, SHAPE_MAX_OBJECTS * sizeof(sVUPL));
    memset(shapes->objects[1], 0, SHAPE_MAX_OBJECTS * sizeof(sVUPL));
    Shape_InitConst(shapes->consts[0]);
    Shape_InitConst(shapes->consts[1]);
}

/* Sets the templates of the triangles that the microprogram clips. */
static void Shape_InitConst(sVUConst *vuConst) {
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

/* Forgets the objects of the frame that was drawn in this half. */
void Shape_BeginFrame(void) {
    u32 half = g_rdr.frame & 1;
    sShapeSystem *shapes = g_rdr.shapes;

    shapes->numObjects[half] = 0;
}

/* Turns the offsets of a .shp file into pointers and loads its textures. (prototype name) */
void Rdr_ShapeConstruct(sShape *shape, void *pVB) {
    void *phys;
    char (*names)[RES_NAME_SIZE];
    u32 i;

    if (shape->flags & SHAPE_FLAG_READY) {
        return;
    }
    shape->flags |= SHAPE_FLAG_READY;
    shape->strips = (int (*)[4])((u32)shape + ((u32)shape->strips - shape->base));
    shape->texCoords = (sVec4 *)((u32)shape + ((u32)shape->texCoords - shape->base));
    shape->positions = (sVec3Quad *)((u32)shape + ((u32)shape->positions - shape->base));
    shape->normals = (sVec3Quad *)((u32)shape + ((u32)shape->normals - shape->base));
    shape->colors = (u32 *)((u32)shape + ((u32)shape->colors - shape->base));
    shape->textureNames = (sTextureNames *)((u32)shape + ((u32)shape->textureNames - shape->base));
    shape->textures = (sRdrTexture **)((u32)shape + ((u32)shape->textures - shape->base));
    shape->parts = (sShapePart *)((u32)shape + ((u32)shape->parts - shape->base));
    shape->texGens = (sTexGen *)((u32)shape + ((u32)shape->texGens - shape->base));
    shape->pADC = (u8 *)((u32)shape + ((u32)shape->pADC - shape->base));
    shape->pGifTag = (sVec4 *)((u32)shape + ((u32)shape->pGifTag - shape->base));
    for (i = 0; i < shape->numParts; i++) {
        sShapePart *part = &shape->parts[i];

        if (part->texGen) {
            part->texGen = (sTexGen *)((u32)shape + ((u32)part->texGen - shape->base));
        }
    }
    for (i = 0; i < shape->numTexGens; i++) {
        sTexGen *texGen = &shape->texGens[i];

        if (texGen->source) {
            texGen->source = (void *)((u32)shape + ((u32)texGen->source - shape->base));
        } else {
            texGen->source = shape->positions;
        }
    }
    names = shape->textureNames->names;
    shape->textureSize = 0;
    for (i = 0; i < shape->numTextures; i++) {
        shape->textures[i] = Res_Load(names[i], NULL, 0, &phys, "sRdrTexture");
        if (!shape->textures[i]) {
            shape->textures[i] = gpWhiteTexture;
        }
        Rdr_TexConstruct(shape->textures[i], 0);
        shape->textureSize += shape->textures[i]->size;
    }
}

/* Adds what a shape needs. */
void Shape_AddSize(const sShape *shape, sRdrMemSizes *sizes) {
    u32 i;

    if (shape->flags & SHAPE_FLAG_LIT) {
        sizes->numColors += shape->numNormals;
    }
    for (i = 0; i < shape->numTexGens; i++) {
        sizes->numTexGen += shape->texGens[i].count;
    }
}

/* Draws the parts of a shape from `first` to `end`, with the state `gsState` unless they have their own. */
static inline void Shape_DrawParts(sShape *shape, const sVec4 *texCoords, const u32 *colors, u32 first,
                                   u32 end, u32 gsState) {
    sRdr *rdr = &g_rdr;
    u32 lastTexture = -2;
    u32 lastGsState;
    fnDrawStrips *last;
    u32 prim;
    fnDrawStrips *drawTexGen;
    fnDrawStrips *draw;
    fnDrawStrips *drawAgain;
    u32 i;

    if ((shape->flags & SHAPE_FLAG_CROSSING) || !shape->pADC || rdr->no9CShp) {
        prim = SCE_GS_PRIM_TRI;
        drawTexGen = Rdr_UnpkShapeNBF;
        draw = Rdr_UnpkShape;
        drawAgain = Rdr_UnpkShape_UVs;
    } else {
        prim = SCE_GS_PRIM_TRISTRIP;
        drawTexGen = Rdr_UnpkShape9C;
        draw = Rdr_UnpkShape9C;
        drawAgain = Rdr_UnpkShape9C;
    }
    Dma_AddGsState(gsState, prim);
    lastGsState = gsState;
    last = NULL;
    for (i = first; i < end; i++) {
        const sShapePart *part = &shape->parts[i];
        u32 texture;
        sRdrTexture *newTexture;
        u32 state;

        if (part->texGen) {
            if (part->textureIndex) {
                texture = part->textureIndex;
                if (texture != lastTexture) {
                    newTexture = shape->textures[texture];
                    Rdr_TexSetCurrent(newTexture);
                    lastTexture = texture;
                }
                if (part->gsState != lastGsState) {
                    Dma_AddGsState(part->gsState, prim);
                    lastGsState = part->gsState;
                }
                draw(&shape->pGifTag[i], &shape->strips[part->firstStrip], &texCoords[part->firstVertex],
                     &colors[part->firstColor], &shape->positions[part->firstVertex],
                     &shape->pADC[part->unkE], part->numStrips, part->numVertices, last == draw);
                last = draw;
                if (rdr->shapeTexGenOn && part->texGen->texCoords) {
                    Dma_AddFlush(&rdr->dmaList);
                    texture = part->texGenTextureIndex;
                    state = gRdrTexGenBpt[part->texGen->flags & TEXGEN_STATE];
                    if (texture != lastTexture) {
                        newTexture = shape->textures[texture];
                        Rdr_TexSetCurrent(newTexture);
                        lastTexture = texture;
                    }
                    if (state != lastGsState) {
                        Dma_AddGsState(state, prim);
                        lastGsState = state;
                    }
                    if (part->texGen->texCoords) {
                        drawAgain(&shape->pGifTag[i], &shape->strips[part->firstStrip],
                                  &part->texGen->texCoords[part->firstTexCoord], &colors[part->firstColor],
                                  &shape->positions[part->firstVertex], &shape->pADC[part->unkE],
                                  part->numStrips, part->numVertices, 1);
                    } else {
                        drawAgain(&shape->pGifTag[i], &shape->strips[part->firstStrip],
                                  &texCoords[part->firstVertex], &colors[part->firstColor],
                                  &shape->positions[part->firstVertex], &shape->pADC[part->unkE],
                                  part->numStrips, part->numVertices, 1);
                    }
                }
            } else if (rdr->shapeTexGenOn) {
                texture = part->texGenTextureIndex;
                if (texture != lastTexture) {
                    newTexture = shape->textures[texture];
                    Rdr_TexSetCurrent(newTexture);
                    lastTexture = texture;
                }
                state = gRdrOnePassTexGenBpt[part->texGen->flags & TEXGEN_STATE];
                if (state == -1) {
                    state = gsState;
                }
                if (state != lastGsState) {
                    Dma_AddGsState(state, prim);
                    lastGsState = state;
                }
                if (part->texGen->texCoords) {
                    drawTexGen(&shape->pGifTag[i], &shape->strips[part->firstStrip],
                               &part->texGen->texCoords[part->firstTexCoord], &colors[part->firstColor],
                               &shape->positions[part->firstVertex], &shape->pADC[part->unkE],
                               part->numStrips, part->numVertices, last == drawTexGen);
                } else {
                    drawTexGen(&shape->pGifTag[i], &shape->strips[part->firstStrip],
                               &texCoords[part->firstVertex], &colors[part->firstColor],
                               &shape->positions[part->firstVertex], &shape->pADC[part->unkE],
                               part->numStrips, part->numVertices, last == drawTexGen);
                }
                last = drawTexGen;
            }
        } else {
            texture = part->textureIndex;
            if (texture != lastTexture) {
                newTexture = shape->textures[texture];
                Rdr_TexSetCurrent(newTexture);
                lastTexture = texture;
            }
            if (part->gsState != lastGsState) {
                Dma_AddGsState(part->gsState, prim);
                lastGsState = part->gsState;
            }
            draw(&shape->pGifTag[i], &shape->strips[part->firstStrip], &texCoords[part->firstVertex],
                 &colors[part->firstColor], &shape->positions[part->firstVertex], &shape->pADC[part->unkE],
                 part->numStrips, part->numVertices, last == draw);
            last = draw;
        }
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Draws a shape. The parts that need the ones behind them wait for Alpha_Draw, and all for the shadows.
   (prototype name) */
void Rdr_ShapeRender(sShape *shape, const sMat33 *rot, const sVec3 *pos) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sCamera *camera = rdr->camera;
    sShapeSystem *shapes = rdr->shapes;
    sVec3 point;                            // RULE-EXCEPTION: R30, the prototype has only one too
    // RULE-EXCEPTION: R30, at the end it is where g_camera sees `pos`: the prototype has only these two
    sVec3 toModel;
    sMat33 toCamera;
    sMat44 *transform;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;
    const u32 *colors;
    sVUPL *object;
    u32 visibility;
    u32 i;

    Vec3_MulMat(&point, &shape->center, rot);
    Vec3_Offset(&point, pos);
    shape->flags &= ~(SHAPE_FLAG_CROSSING | SHAPE_FLAG_INSIDE);
    visibility = Cull_TestSphere(&point, shape->radius);
    if (visibility == CULL_OUTSIDE) {
        if (shape->flags & SHAPE_FLAG_LIT) {
            shape->colors = NULL;
        }
        return;
    }
    shape->flags |= visibility;
    Shape_Light(shape, rot, pos);
    colors = shape->colors;
    if (rdr->shapeTexGenOn) {
        for (i = 0; i < shape->numTexGens; i++) {
            TexGen_Make(&shape->texGens[i], rot, pos);
        }
    }
    if (shape->flags & (SHAPE_FLAG_DEFERRED | SHAPE_FLAG_SCREEN)) {
        Dsv_DeferShape(shape, rot, pos, colors);
        return;
    }

    object = &shapes->objects[half][shapes->numObjects[half]];
    shapes->numObjects[half]++;
    Vec3_Subtract(&point, &camera->pos, pos);
    Vec3_MulMatTransposed(&object->eye, &point, rot);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    Mat33_MulTransposed(&toCamera, rot, &camera->rot);
    Vec3_Subtract(&toModel, pos, &camera->pos);
    Vec3_MulMatTransposed(&point, &toModel, &camera->rot);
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
    MAT44_SET_ROW(transform, 3, point.x * scaleX, point.y * scaleY, 1.0f, point.z * scaleZ);

    Dma_AddUnpackV4_32(&rdr->dmaList, shapes->consts[half], sizeof(sVUConst) / sizeof(sVec4),
                       VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Shape_DrawParts(shape, shape->texCoords, colors, 0, shape->numParts1, GS_STATE_OPAQUE);
    if (shape->numParts2) {
        Shape_DrawParts(shape, shape->texCoords, colors, shape->numParts1,
                        shape->numParts1 + shape->numParts2, GS_STATE_ADD);
    }
    if (shape->numParts3) {
        Shape_DrawParts(shape, shape->texCoords, colors, shape->numParts1 + shape->numParts2,
                        shape->numParts1 + shape->numParts2 + shape->numParts3, GS_STATE_BLEND);
    }
    if (shape->numParts4) {
        Vec3_Subtract(&point, pos, &g_camera->pos);
        Vec3_MulMatTransposed(&toModel, &point, &g_camera->rot);
        Alpha_AddShape(shape, rot, pos, colors, toModel.z);
    }
}

/* Draws all the parts of a shape with the same state. */
static inline void Shape_DrawPartsPlain(sShape *shape, const sVec4 *texCoords, const u32 *colors,
                                        u32 numParts) {
    sRdr *rdr = &g_rdr;
    u32 count;
    u32 prim;
    u32 i;

    if ((shape->flags & SHAPE_FLAG_CROSSING) || !shape->pADC || rdr->no9CShp) {
        prim = SCE_GS_PRIM_TRI;
    } else {
        prim = SCE_GS_PRIM_TRISTRIP;
    }
    Dma_AddGsState(GS_STATE_BLEND, prim);
    count = 0;
    for (i = 0; i < numParts; i++) {
        const sShapePart *part = &shape->parts[i];
        const sVec4 *partTexCoords;

        if (part->texGen && rdr->shapeTexGenOn) {
            partTexCoords = &part->texGen->texCoords[part->firstTexCoord];
        } else {
            partTexCoords = &texCoords[part->firstVertex];
        }
        if (prim == SCE_GS_PRIM_TRISTRIP) {
            Rdr_UnpkShape9C(&shape->pGifTag[i], NULL, partTexCoords, &colors[part->firstColor],
                            &shape->positions[part->firstVertex], &shape->pADC[part->unkE], part->numStrips,
                            part->numVertices, count);
        } else {
            Rdr_UnpkShapeNBF(&shape->pGifTag[i], &shape->strips[part->firstStrip], partTexCoords,
                             &colors[part->firstColor], &shape->positions[part->firstVertex],
                             &shape->pADC[part->unkE], part->numStrips, part->numVertices, count);
        }
        count++;
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Draws a shape that waited for the shadows. (prototype name) */
void Rdr_ShapeRenderDef(sShape *shape, const sMat33 *rot, const sVec3 *pos, const u32 *pRGB) {
    sRdr *rdr = &g_rdr;
    sDmaList *list = &rdr->dmaList;
    u32 half = rdr->frame & 1;
    sCamera *camera = rdr->camera;
    sShapeSystem *shapes = rdr->shapes;
    sVec3 point;                            // RULE-EXCEPTION: R30, the prototype has only one too
    sVec3 toModel;
    sMat33 toCamera;
    sMat44 *transform;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;
    const u32 *colors = pRGB;
    sVUPL *object;

    object = &shapes->objects[half][shapes->numObjects[half]];
    shapes->numObjects[half]++;
    Vec3_Subtract(&point, &camera->pos, pos);
    Vec3_MulMatTransposed(&object->eye, &point, rot);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    Mat33_MulTransposed(&toCamera, rot, &camera->rot);
    Vec3_Subtract(&toModel, pos, &camera->pos);
    Vec3_MulMatTransposed(&point, &toModel, &camera->rot);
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
    MAT44_SET_ROW(transform, 3, point.x * scaleX, point.y * scaleY, 1.0f, point.z * scaleZ);

    Dma_AddUnpackV4_32(list, shapes->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(list, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(list, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    if (!(shape->flags & SHAPE_FLAG_LIT)) {
        colors = shape->colors;
    }
    if (shape->flags & SHAPE_FLAG_SCREEN) {
        sQword *packet = rdr->gsPackets[half] + rdr->numGsQwords[half];
        u32 qwc = Rdr_GifTexImm(packet->data, rdr->texGens->screen);

        Dma_AddDirect(list, packet, qwc);
        rdr->numGsQwords[half] += qwc;
        Shape_DrawPartsPlain(shape, shape->texCoords, pRGB, shape->numParts);
    } else {
        Shape_DrawParts(shape, shape->texCoords, colors, 0, shape->numParts1, GS_STATE_OPAQUE);
        if (shape->numParts2) {
            Shape_DrawParts(shape, shape->texCoords, colors, shape->numParts1,
                            shape->numParts1 + shape->numParts2, GS_STATE_ADD);
        }
        if (shape->numParts3) {
            Shape_DrawParts(shape, shape->texCoords, colors, shape->numParts1 + shape->numParts2,
                            shape->numParts1 + shape->numParts2 + shape->numParts3, GS_STATE_BLEND);
        }
    }
}

/* Draws the parts of a shape that need the ones behind them, from Alpha_Draw. (prototype name) */
void Rdr_ShapeRenderDefAlpha(sShape *shape, const sMat33 *rot, const sVec3 *pos, const u32 *colors) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sShapeSystem *shapes = rdr->shapes;
    sCamera *camera = rdr->camera;
    sVec3 point;                            // RULE-EXCEPTION: R30, the prototype has only one too
    sVec3 toModel;
    sMat33 toCamera;
    sMat44 *transform;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;
    sVUPL *object;

    object = &shapes->objects[half][shapes->numObjects[half]];
    shapes->numObjects[half]++;
    Vec3_Subtract(&point, &camera->pos, pos);
    Vec3_MulMatTransposed(&object->eye, &point, rot);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    Mat33_MulTransposed(&toCamera, rot, &camera->rot);
    Vec3_Subtract(&toModel, pos, &camera->pos);
    Vec3_MulMatTransposed(&point, &toModel, &camera->rot);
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
    MAT44_SET_ROW(transform, 3, point.x * scaleX, point.y * scaleY, 1.0f, point.z * scaleZ);

    Dma_AddUnpackV4_32(&g_rdr.dmaList, shapes->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&g_rdr.dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&g_rdr.dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Shape_DrawParts(shape, shape->texCoords, colors, shape->numParts1 + shape->numParts2 + shape->numParts3,
                    shape->numParts1 + shape->numParts2 + shape->numParts3 + shape->numParts4,
                    GS_STATE_BLEND);
}

/* Draws a shape alone, as the camera sees it from where it is, to a square texture that it fills: 64, 128 or
   256 pixels wide, by its size on the screen. Never called. */
void Shape_DrawToTexture(sShape *shape, const sMat33 *rot, const sVec3 *pos) {
    sCamera camera;
    sMat33 cameraRot;
    sVec3 center;
    sVec3 toCenter;
    sVec3 screenCenter;
    sVec3 edge;
    sCamera *previous = g_camera;
    f32 distance;
    f32 height;
    f32 fov;
    u32 size;

    Vec3_Add(&center, pos, &shape->center);
    Vec3_Subtract(&toCenter, &center, &g_camera->pos);
    distance = Vec3_GetLength(&toCenter);
    Vec3_NormalizeFast(&toCenter);
    Mat33_FromDirection(&cameraRot, &toCenter);
    cameraRot.m[1][0] = -cameraRot.m[1][0];             // up, as in GameCam_LookAtTarget()
    cameraRot.m[1][1] = -cameraRot.m[1][1];
    cameraRot.m[1][2] = -cameraRot.m[1][2];
    Camera_Project(&screenCenter, &center);
    height = screenCenter.y;
    Vec3_Scale(&edge, &cameraRot.rows[1], shape->radius);
    Vec3_Offset(&edge, &center);
    Camera_Project(&screenCenter, &edge);
    height -= screenCenter.y;           // of its upper half, in pixels
    size = height;
    if (size > 128) {
        size = 256;
    } else if (size > 64) {
        size = 128;
    } else {
        size = 64;
    }
    if (g_rdr.showImpostors) {
        DrawTex_Begin(SCE_GS_PSMCT16S, size, size, SCE_GS_ZGEQUAL, 0, TRUE, 255, 255, 255, 255);
    } else {
        DrawTex_Begin(SCE_GS_PSMCT16S, size, size, SCE_GS_ZGEQUAL, 0, TRUE, 0, 0, 0, 0);
    }
    fov = 2.0f * atan2f(shape->radius, distance);
    Camera_SetSquareLens(&camera, 0.01f, FAR_AWAY, fov, fov, size);
    Camera_SetTransform(&camera, &cameraRot, &g_camera->pos);
    Camera_Use(&camera);
    Rdr_ShapeRender(shape, rot, pos);
    DrawTex_End();
    Camera_Use(previous);
}

/* Works out the colors of the vertices of a shape, if it is lit. With sRdr.lightInTurns the models take
   turns: one with SHAPE_FLAG_ODD is lit only in the odd frames, one with SHAPE_FLAG_EVEN in the even ones,
   and it keeps its colors in between. The body is the same in the three branches, as in the prototype. */
void Shape_Light(sShape *shape, const sMat33 *rot, const sVec3 *pos) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sLights *lights = rdr->lights;
    u32 *colors;

    if (!(shape->flags & SHAPE_FLAG_LIT)) {
        return;
    }
    if (rdr->lightInTurns) {
        if (shape->flags & SHAPE_FLAG_ODD) {
            if (half || !shape->colors) {
                Rdr_LightSetShape(rot, pos, shape->flags & SHAPE_FLAG_HIGHLIGHT);
                if (lights->numKeptColors + shape->numNormals > rdr->memSizes->numColors * 2) {
                    lights->numKeptColors = 0;
                }
                colors = &lights->vertexColors[0][lights->numKeptColors];
                Rdr_Light(colors, shape->normals, shape->numNormals1, shape->numNormals2);
                lights->numKeptColors += shape->numNormals;
                shape->colors = colors;
                shape->flags |= SHAPE_FLAG_KEPT_COLORS;
            }
        } else if (shape->flags & SHAPE_FLAG_EVEN) {
            if (!half || !shape->colors) {
                Rdr_LightSetShape(rot, pos, shape->flags & SHAPE_FLAG_HIGHLIGHT);
                if (lights->numKeptColors + shape->numNormals > rdr->memSizes->numColors * 2) {
                    lights->numKeptColors = 0;
                }
                colors = &lights->vertexColors[0][lights->numKeptColors];
                Rdr_Light(colors, shape->normals, shape->numNormals1, shape->numNormals2);
                lights->numKeptColors += shape->numNormals;
                shape->colors = colors;
                shape->flags |= SHAPE_FLAG_KEPT_COLORS;
            }
        } else {
            Rdr_LightSetShape(rot, pos, shape->flags & SHAPE_FLAG_HIGHLIGHT);
            if (lights->numKeptColors + shape->numNormals > rdr->memSizes->numColors * 2) {
                lights->numKeptColors = 0;
            }
            colors = &lights->vertexColors[0][lights->numKeptColors];
            Rdr_Light(colors, shape->normals, shape->numNormals1, shape->numNormals2);
            lights->numKeptColors += shape->numNormals;
            shape->colors = colors;
            shape->flags |= SHAPE_FLAG_KEPT_COLORS;
        }
    } else {
        Rdr_LightSetShape(rot, pos, shape->flags & SHAPE_FLAG_HIGHLIGHT);
        colors = &lights->vertexColors[half][lights->numColors];
        Rdr_Light(colors, shape->normals, shape->numNormals1, shape->numNormals2);
        lights->numColors += shape->numNormals;
        shape->colors = colors;
    }
}
