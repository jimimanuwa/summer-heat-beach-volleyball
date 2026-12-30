// cloth.c -- models whose vertices are the particles of a system: the net
//
// Function names are invented; "sVUConst" and "sVUPL" are known.

#include "cloth.h"
#include "camera.h"
#include "common.h"
#include "cull.h"
#include "dma.h"
#include "libc.h"
#include "light.h"
#include "mat.h"
#include "mem.h"
#include "rdr.h"
#include "res.h"
#include "spr.h"
#include "texgen.h"
#include "texture.h"
#include "vbpart.h"
#include "vu.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"

// The scratchpad while the vertices of a cloth are gathered
typedef struct {
    union {
        sVBParticle particles[CLOTH_MAX_PARTICLES + 1];
        sVec3Quad   normals[(CLOTH_MAX_PARTICLES + 1) * 2];     // copied here, but not read from here
    };
    u16       indices[CLOTH_MAX_VERTICES];  // of the vertices of a part
    sVec3Quad vertices[CLOTH_MAX_VERTICES];
} sClothScratch;

#define SCRATCH             ((sClothScratch *)SCRATCHPAD)

sClothSystem gRdrClothMgr;

static void Cloth_InitConst(sVUConst *vuConst);
static void Cloth_DrawParticles(sCloth *cloth, const sVec3 *pos);
static void Cloth_DrawParts(sCloth *cloth, const sVec3Quad *positions, const sVec3Quad *normals,
                            u32 numNormals, u32 numPositions, const sMat33 *rot, const sVec3 *pos);
static void Cloth_Light(sCloth *cloth, const sMat33 *rot, const sVec3 *pos, const sVec3Quad *normals,
                        u32 numNormals);

/* Allocates everything but the buffers of the vertices, which Rdr_MemReInit does. */
void Cloth_Init(void) {
    sClothSystem *cloths = &gRdrClothMgr;

    g_rdr.cloths = cloths;
    cloths->positions[0] = NULL;
    cloths->positions[1] = NULL;
    cloths->normals[0] = NULL;
    cloths->normals[1] = NULL;
    cloths->numPositions[0] = 0;
    cloths->numPositions[1] = 0;
    cloths->numNormals[0] = 0;
    cloths->numNormals[1] = 0;
    cloths->numObjects[0] = 0;
    cloths->numObjects[1] = 0;
    cloths->consts[0] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    cloths->consts[1] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    cloths->objects[0] = Mem_Malloc(CLOTH_MAX_OBJECTS * sizeof(sVUPL), "sVUPL");
    cloths->objects[1] = Mem_Malloc(CLOTH_MAX_OBJECTS * sizeof(sVUPL), "sVUPL");
    memset(cloths->objects[0], 0, CLOTH_MAX_OBJECTS * sizeof(sVUPL));
    memset(cloths->objects[1], 0, CLOTH_MAX_OBJECTS * sizeof(sVUPL));
    Cloth_InitConst(cloths->consts[0]);
    Cloth_InitConst(cloths->consts[1]);
}

/* Fills in the constants of the microprogram. */
static void Cloth_InitConst(sVUConst *vuConst) {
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

/* Throws away what the frame before the last drew. */
void Cloth_BeginFrame(void) {
    sClothSystem *cloths = &gRdrClothMgr;
    u32 half = g_rdr.frame & 1;

    cloths->numObjects[half] = 0;
    cloths->numPositions[half] = 0;
    cloths->numNormals[half] = 0;
}

/* Draws a cloth, if the camera sees it. */
void Cloth_Draw(sCloth *cloth, const sVec3 *pos) {
    sVec3 center;
    u32 visibility;

    Vec3_Add(&center, pos, &cloth->center);
    visibility = Cull_TestSphere(&center, cloth->radius);
    if (visibility == CULL_OUTSIDE) {
        return;
    }
    cloth->flags |= visibility;
    if (cloth->particles->numParticles > CLOTH_MAX_PARTICLES) {
        return;
    }
    Cloth_DrawParticles(cloth, pos);
}

/*
 * Gathers the vertices of a cloth out of its particles, through the scratchpad, and draws them.
 */
static void Cloth_DrawParticles(sCloth *cloth, const sVec3 *pos) {
    u32 i;
    u32 j;
    const u16 *index;
    const u16 *copiedIndex;                 // in the scratchpad
    u32 numPositions;
    u32 numNormals;
    sClothSystem *cloths = &gRdrClothMgr;
    u32 half = g_rdr.frame & 1;
    sVec3Quad *nextPosition = cloths->positions[half] + cloths->numPositions[half];
    sVec3Quad *nextNormal = cloths->normals[half] + cloths->numNormals[half];
    sVec3Quad *positions = nextPosition;
    sVec3Quad *normals = nextNormal;
    sVBParticleSystem *particles = cloth->particles;
    // From the places of now on, so that they are pos[0] in the copy
    const sVBParticle *source = (const sVBParticle *)&particles->particles->pos[particles->current];
    const sVec3Quad *particleNormals = particles->normals;

    // MATCH-PENDING: the original had one value more, which nothing read. Without it three values of the
    // stack change places. One or two instructions of that kind give the right bytes, which do not say where
    // they were. Here it is `copiedIndex` in the first loop: a guess, because it would explain why the
    // indices are copied and then read from where they were. But the prototype also has a test near the end
    // that left no code (line 490 of Rdr_ClothBuildRenderData, which is the same code), and a value lost in
    // one of its two ways gives these bytes too, and all the labels of the prototype.
    numPositions = 0;
    numNormals = 0;
    SPR_WAIT_ANY();
    SPR_COPY_TO(0, source, particles->numParticles * 2);
    SPR_WAIT_TO();
    source = SCRATCH->particles;
    for (i = 0; i < cloth->numParts; i++) {
        sClothPart *part = &cloth->parts[i];
        sVec3Quad *out = SCRATCH->vertices;
        u32 numIndices = part->numVertices;
        u32 numVertices;

        index = &cloth->indices[part->firstIndex];
        SPR_WAIT_ANY();
        SPR_COPY_TO(offsetof(sClothScratch, indices), index, sizeof(SCRATCH->indices) / sizeof(sQword));
        numVertices = part->numVertices;
        part->firstVertex = numPositions;
        numPositions += numVertices;
        SPR_WAIT_TO();
        copiedIndex = SCRATCH->indices;     // guess: see above. Nothing reads it here
        // NOTE: the indices are read from where they were, and the copy that it has just waited for is wasted
        for (j = 0; j < numIndices; j++) {
            const sVec3 *from = &source[*index++].pos[0].xyz;
            sVec3 *to = &out++->xyz;

            *to = *from;
        }
        InvalidDCache(nextPosition, nextPosition + numVertices);
        SPR_WAIT_FROM();
        SPR_COPY_FROM(offsetof(sClothScratch, vertices), nextPosition, numVertices);
        nextPosition += numVertices;
    }

    SPR_WAIT_FROM();
    if (cloth->flags & CLOTH_FLAG_LIT) {
        SPR_WAIT_TO();
        SPR_COPY_TO(0, particleNormals, particles->numParticles);
        SPR_WAIT_TO();
        // NOTE: here the normals are read from where they were, and their copy is wasted
        for (i = 0; i < cloth->numParts; i++) {
            sClothPart *part = &cloth->parts[i];
            sVec3Quad *out = SCRATCH->vertices;
            u32 numIndices = part->numVertices;
            u32 numColors;

            index = &cloth->indices[part->firstIndex];
            SPR_WAIT_ANY();
            SPR_COPY_TO(offsetof(sClothScratch, indices), index, sizeof(SCRATCH->indices) / sizeof(sQword));
            SPR_WAIT_TO();
            copiedIndex = SCRATCH->indices;
            for (j = 0; j < numIndices; j++) {
                const sVec3 *from = &particleNormals[*copiedIndex++].xyz;
                sVec3 *to = &out++->xyz;

                *to = *from;
            }
            numColors = part->numVertices;
            numColors = ALIGN_COLORS(numColors);
            part->firstColor = numNormals;
            numNormals += numColors;
            InvalidDCache(nextNormal, nextNormal + numColors);
            SPR_WAIT_FROM();
            SPR_COPY_FROM(offsetof(sClothScratch, vertices), nextNormal, numColors);
            nextNormal += numColors;
        }
        SPR_WAIT_ANY();
        cloths->numNormals[half] += numNormals;
    } else {
        for (i = 0; i < cloth->numParts; i++) {
            sClothPart *part = &cloth->parts[i];
            u32 numColors = part->numVertices;

            numColors = ALIGN_COLORS(numColors);
            part->firstColor = numNormals;
            numNormals += numColors;
        }
    }
    // The prototype has a test without a body here, of cloths->numPositions[half]
    cloths->numPositions[half] += numPositions;
    Cloth_DrawParts(cloth, positions, normals, numNormals, numPositions, &g_mat33Identity, &g_vec3Zero);
}

/* Draws the strips of a cloth. */
static inline void Cloth_DrawStrips(const sCloth *cloth, const u32 *colors, const sVec4 *texCoords,
                                    const sVec3Quad *positions, u32 numParts) {
    sRdr *rdr = &g_rdr;
    u32 numDrawn = 0;
    sRdrTexture *lastTexture = NULL;
    u32 lastGsState = GS_STATE_OPAQUE;
    u32 i;

    Dma_AddGsState(GS_STATE_OPAQUE, SCE_GS_PRIM_TRI);
    for (i = 0; i < numParts; i++) {
        const sClothPart *part = &cloth->parts[i];
        sRdrTexture *texture = part->textures[0].texture;

        if (texture != lastTexture) {
            Rdr_TexSetCurrent(texture);
            lastTexture = texture;
        }
        if (part->gsState != lastGsState) {
            Dma_AddGsState(part->gsState, SCE_GS_PRIM_TRI);
            lastGsState = part->gsState;
        }
        Rdr_UnpkShapeNBF(0, &cloth->strips[part->firstStrip], &texCoords[part->firstVertex],
                         &colors[part->firstColor], &positions[part->firstVertex], 0, part->numStrips,
                         part->numVertices, numDrawn);
        numDrawn++;
        if (rdr->clothTexGenOn && part->texGen && part->texGen->texCoords) {
            u32 gsState;

            Dma_AddFlush(&rdr->dmaList);
            gsState = gRdrTexGenBpt[part->texGen->flags & TEXGEN_STATE];
            texture = part->textures[1].texture;
            if (texture != lastTexture) {
                Rdr_TexSetCurrent(texture);
                lastTexture = texture;
            }
            if (gsState != lastGsState) {
                Dma_AddGsState(gsState, SCE_GS_PRIM_TRI);
                lastGsState = gsState;
            }
            Rdr_UnpkShapeNBF_UVs(0, NULL, &part->texGen->texCoords[part->firstTexCoord], NULL, NULL, 0,
                                 part->numStrips, part->numVertices, numDrawn);
        }
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Draws the parts of a cloth. */
static void Cloth_DrawParts(sCloth *cloth, const sVec3Quad *positions, const sVec3Quad *normals,
                            u32 numNormals, u32 numPositions, const sMat33 *rot, const sVec3 *pos) {
    sRdr *rdr = &g_rdr;
    sClothSystem *cloths = &gRdrClothMgr;
    sCamera *camera = rdr->camera;
    u32 half = rdr->frame & 1;
    sVec3 point;                            // RULE-EXCEPTION: R30, the prototype has only one too
    sVec3 toModel;
    sMat33 toCamera;
    sMat44 *transform;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;
    const u32 *colors;
    sVUPL *object;
    u32 i;

    Cloth_Light(cloth, rot, pos, normals, numNormals);
    colors = cloth->colors;
    if (rdr->clothTexGenOn) {
        for (i = 0; i < cloth->numTexGens; i++) {
            sTexGen *texGen = &cloth->texGens[i];

            switch (texGen->flags & TEXGEN_SOURCE) {
                case TEXGEN_NORMALS:
                    texGen->source = normals;
                    break;
                case TEXGEN_POSITIONS:
                    texGen->source = positions;
                    break;
                case TEXGEN_TEX_COORDS:
                    texGen->source = cloth->texCoords;
                    break;
                default:
                    texGen->source = positions;
                    break;
            }
            TexGen_Make(texGen, rot, pos);
        }
    }

    object = &cloths->objects[half][cloths->numObjects[half]];
    cloths->numObjects[half]++;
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

    Dma_AddUnpackV4_32(&rdr->dmaList, cloths->consts[half], sizeof(sVUConst) / sizeof(sVec4),
                       VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Cloth_DrawStrips(cloth, colors, cloth->texCoords, positions, cloth->numParts);
}

/* Sets a file up after loading: makes pointers of its offsets and loads its textures. */
void Cloth_Setup(sCloth *cloth, sVBParticleSystem *particles) {
    u32 i;

    if (cloth->flags & CLOTH_FLAG_READY) {
        return;
    }
    cloth->flags |= CLOTH_FLAG_READY;
    cloth->indices = (u16 *)((u32)cloth + (u32)cloth->indices);
    cloth->pTriUVIdx = (void *)((u32)cloth + (u32)cloth->pTriUVIdx);
    cloth->pUV = (void *)((u32)cloth + (u32)cloth->pUV);
    cloth->textures = (sClothTexture *)((u32)cloth + (u32)cloth->textures);
    cloth->texturePointers = (sRdrTexture **)((u32)cloth + (u32)cloth->texturePointers);
    cloth->particles = particles;
    cloth->parts = (sClothPart *)((u32)cloth + (u32)cloth->parts);
    cloth->texCoords = (sVec4 *)((u32)cloth + (u32)cloth->texCoords);
    cloth->strips = (sVec4 *)((u32)cloth + (u32)cloth->strips);
    if (cloth->colors) {
        cloth->colors = (u32 *)((u32)cloth + ((u32)cloth->colors - cloth->base));
    }
    cloth->texGens = (sTexGen *)((u32)cloth + ((u32)cloth->texGens - cloth->base));
    for (i = 0; i < cloth->numParts; i++) {
        sClothPart *part = &cloth->parts[i];

        if (part->texGen) {
            part->texGen = (sTexGen *)((u32)cloth + ((u32)part->texGen - cloth->base));
        }
    }
    for (i = 0; i < cloth->numTexGens; i++) {
        sTexGen *texGen = &cloth->texGens[i];

        if (texGen->source) {
            texGen->source = (void *)((u32)cloth + ((u32)texGen->source - cloth->base));
        } else {
            texGen->source = NULL;
        }
    }
    cloth->textureSize = 0;
    for (i = 0; i < cloth->numTextures; i++) {
        sRdrTexture *texture = Res_Load(cloth->textures[i].name, NULL, 0, 0, cloth->textures[i].name);

        // The prototype has a test without a body here
        Rdr_TexConstruct(texture, 0);
        cloth->textures[i].texture = texture;
        cloth->texturePointers[i] = texture;
        cloth->textureSize += texture->size;
    }
    for (i = 0; i < cloth->numParts; i++) {
        sClothPart *part = &cloth->parts[i];
        u32 j;

        for (j = 0; j < 2; j++) {
            if (part->textures[j].index) {
                u32 index = part->textures[j].index;

                part->textures[j].texture = cloth->textures[index].texture;
            }
        }
    }
}

/* Adds what the vertices of a cloth need. */
void Cloth_AddSize(const sCloth *cloth, sRdrMemSizes *sizes) {
    u32 numNormals = 0;
    u32 numPositions = 0;
    u32 i;
    u32 j;

    if (cloth->flags & CLOTH_FLAG_LIT) {
        for (i = 0; i < cloth->numParts; i++) {
            u32 numVertices = cloth->parts[i].numVertices;

            numNormals += ALIGN_COLORS(numVertices);
        }
        sizes->numColors += numNormals;
        sizes->numClothNorm += numNormals;
    }
    for (i = 0; i < cloth->numParts; i++) {
        u32 numVertices = cloth->parts[i].numVertices;

        numPositions += numVertices;
    }
    sizes->numClothPos += numPositions;
    for (j = 0; j < cloth->numTexGens; j++) {
        sizes->numTexGen += cloth->texGens[j].count;
    }
}

/* Lights the vertices of a cloth. Can make them keep their colors for two frames. */
static void Cloth_Light(sCloth *cloth, const sMat33 *rot, const sVec3 *pos, const sVec3Quad *normals,
                        u32 numNormals) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sLights *lights = rdr->lights;
    u32 *colors;

    if (!(cloth->flags & CLOTH_FLAG_LIT)) {
        return;
    }
    if (rdr->lightInTurns) {
        if (cloth->flags & CLOTH_FLAG_ODD) {
            if (half || !cloth->colors) {
                Rdr_LightSetShape(rot, pos, cloth->flags & CLOTH_FLAG_HIGHLIGHT);
                if (lights->numKeptColors + numNormals > rdr->memSizes->numColors * 2) {
                    lights->numKeptColors = 0;
                }
                colors = &lights->vertexColors[0][lights->numKeptColors];
                if (cloth->flags & CLOTH_FLAG_HIGHLIGHT) {
                    Rdr_Light(colors, normals, numNormals, 0);
                } else {
                    Rdr_Light(colors, normals, 0, numNormals);
                }
                lights->numKeptColors += numNormals;
                cloth->colors = colors;
                cloth->flags |= CLOTH_FLAG_KEPT_COLORS;
            }
        } else {
            if (!half || !cloth->colors) {
                Rdr_LightSetShape(rot, pos, cloth->flags & CLOTH_FLAG_HIGHLIGHT);
                if (lights->numKeptColors + numNormals > rdr->memSizes->numColors * 2) {
                    lights->numKeptColors = 0;
                }
                colors = &lights->vertexColors[0][lights->numKeptColors];
                if (cloth->flags & CLOTH_FLAG_HIGHLIGHT) {
                    Rdr_Light(colors, normals, numNormals, 0);
                } else {
                    Rdr_Light(colors, normals, 0, numNormals);
                }
                lights->numKeptColors += numNormals;
                cloth->colors = colors;
                cloth->flags |= CLOTH_FLAG_KEPT_COLORS;
            }
        }
    } else {
        Rdr_LightSetShape(rot, pos, cloth->flags & CLOTH_FLAG_HIGHLIGHT);
        colors = &lights->vertexColors[half][lights->numColors];
        if (cloth->flags & CLOTH_FLAG_HIGHLIGHT) {
            Rdr_Light(colors, normals, numNormals, 0);
        } else {
            Rdr_Light(colors, normals, 0, numNormals);
        }
        lights->numColors += numNormals;
        cloth->colors = colors;
    }
}
