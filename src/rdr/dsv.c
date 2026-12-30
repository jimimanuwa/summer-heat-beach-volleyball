// dsv.c -- dynamic shadow volumes, and the models that are drawn after them
//
// Function names are invented unless noted; "DSV Def shapes", "DSV Def skins", "sVUConst" and "sVUSK" are
// known.

#include "dsv.h"
#include "camera.h"
#include "common.h"
#include "dma.h"
#include "libc.h"
#include "mat.h"
#include "mem.h"
#include "origasm.h"
#include "rdr.h"
#include "shape.h"
#include "skel.h"
#include "spr.h"
#include "texture.h"
#include "vu.h"
#include "vu0.h"
#include "vu0asm.h"

// What the two sides of a volume add to the image of the shadows, where 255 goes on from 0: the second takes
// away what the first adds
#define DSV_COLOR_FRONT     8
#define DSV_COLOR_BACK      248

#define VU0_QWC             256             // all its data memory

// The scratchpad while VU0 gets its data
typedef struct {
    sVec3Quad light;
    u8        unk10[0x2FD0];
    sDmaTag   chain[2];
    sMat44    bones[63];
    sMat44    camera;
} sDsvScratch;

#define SCRATCH             ((sDsvScratch *)SCRATCHPAD)

sDsvSystem gRdrDSVMgr;

static void Dsv_InitConst(sVUConst *vuConst, u8 color);

/* Allocates everything but the buffer of the positions, which Rdr_MemReInit does. */
void Dsv_Init(void) {
    sDsvSystem *dsvs = &gRdrDSVMgr;

    g_rdr.dsvs = dsvs;
    memset(dsvs, 0, sizeof(*dsvs));
    dsvs->consts[0] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    dsvs->consts[1] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    dsvs->objects[0] = Mem_Malloc(DSV_MAX_OBJECTS * sizeof(sVUSK), "sVUSK");
    dsvs->objects[1] = Mem_Malloc(DSV_MAX_OBJECTS * sizeof(sVUSK), "sVUSK");
    memset(dsvs->objects[0], 0, DSV_MAX_OBJECTS * sizeof(sVUSK));
    memset(dsvs->objects[1], 0, DSV_MAX_OBJECTS * sizeof(sVUSK));
    Dsv_InitConst(dsvs->consts[0], DSV_COLOR_FRONT);
    Dsv_InitConst(dsvs->consts[1], DSV_COLOR_BACK);
    dsvs->positions[0] = NULL;
    dsvs->positions[1] = NULL;
    dsvs->numPositions[0] = 0;
    dsvs->numPositions[1] = 0;
    dsvs->numShapes = 0;
    dsvs->numSkins = 0;
    dsvs->shapes = Mem_Malloc(DSV_MAX_DEFERRED * sizeof(sDsvShape), "DSV Def shapes");
    dsvs->skins = Mem_Malloc(DSV_MAX_DEFERRED * sizeof(sDsvSkin), "DSV Def skins");
}

/* Fills in the constants of the microprogram. */
static void Dsv_InitConst(sVUConst *vuConst, u8 color) {
    memset(vuConst, 0, sizeof(*vuConst));
    Vec4_Set(&vuConst->swScissor, VU_CLIP_EDGE, VU_CLIP_EDGE, VU_CLIP_NEAR, 0.0f);
    Vec4_Set(&vuConst->screenVec, VU_SCREEN_CENTER, VU_SCREEN_CENTER, 1.0f / DEPTH_MAX, VU_SCREEN_LIMIT);
    vuConst->triangles[0].tag.nloop = 3 | GIF_EOP;
    vuConst->triangles[0].tag.format = GIF_NREG(3);
    vuConst->triangles[0].tag.regs = GIF_ST_RGBAQ_XYZ2;
    vuConst->triangles[0].vertices[0].rgba[0] = color;
    vuConst->triangles[0].vertices[0].rgba[1] = color;
    vuConst->triangles[0].vertices[0].rgba[2] = color;
    vuConst->triangles[0].vertices[0].rgba[3] = 0;
    vuConst->triangles[0].vertices[1].rgba[0] = color;
    vuConst->triangles[0].vertices[1].rgba[1] = color;
    vuConst->triangles[0].vertices[1].rgba[2] = color;
    vuConst->triangles[0].vertices[1].rgba[3] = 0;
    vuConst->triangles[0].vertices[2].rgba[0] = color;
    vuConst->triangles[0].vertices[2].rgba[1] = color;
    vuConst->triangles[0].vertices[2].rgba[2] = color;
    vuConst->triangles[0].vertices[2].rgba[3] = 0;
    vuConst->triangles[1].tag.nloop = 3 | GIF_EOP;
    vuConst->triangles[1].tag.format = GIF_NREG(3);
    vuConst->triangles[1].tag.regs = GIF_ST_RGBAQ_XYZ2;
    vuConst->triangles[1].vertices[0].rgba[0] = color;
    vuConst->triangles[1].vertices[0].rgba[1] = color;
    vuConst->triangles[1].vertices[0].rgba[2] = color;
    vuConst->triangles[1].vertices[0].rgba[3] = 0;
    vuConst->triangles[1].vertices[1].rgba[0] = color;
    vuConst->triangles[1].vertices[1].rgba[1] = color;
    vuConst->triangles[1].vertices[1].rgba[2] = color;
    vuConst->triangles[1].vertices[1].rgba[3] = 0;
    vuConst->triangles[1].vertices[2].rgba[0] = color;
    vuConst->triangles[1].vertices[2].rgba[1] = color;
    vuConst->triangles[1].vertices[2].rgba[2] = color;
    vuConst->triangles[1].vertices[2].rgba[3] = 0;
}

/* Throws away what the frame before the last drew. */
void Dsv_BeginFrame(void) {
    u32 half = g_rdr.frame & 1;
    sDsvSystem *dsvs = &gRdrDSVMgr;

    dsvs->numObjects[half] = 0;
    dsvs->numPositions[half] = 0;
    dsvs->numShapes = 0;
    dsvs->numSkins = 0;
}

/* Sets a .dsv file up after loading: makes pointers of its offsets. */
void Dsv_Setup(sDsv *dsv) {
    if (!(dsv->flags & DSV_FLAG_READY)) {
        dsv->flags |= DSV_FLAG_READY;
        dsv->strips = (sVec4 *)((u32)dsv + ((u32)dsv->strips - dsv->base));
        dsv->vertices = (sDsvVertex *)((u32)dsv + ((u32)dsv->vertices - dsv->base));
        dsv->parts = (sDsvPart *)((u32)dsv + ((u32)dsv->parts - dsv->base));
    }
}

/* Adds what the vertices of a .dsv file need. */
void Dsv_AddSize(const sDsv *dsv, sRdrMemSizes *sizes) {
    sizes->numDsvVertices += dsv->numVertices;
}

/* Sends the transforms of the bones and of the camera to VU0. */
static void Dsv_LoadBones(const sSkelPose *pose, const sSkel *skel) {
    u32 i;
    sRdr *rdr = &g_rdr;
    sCamera *camera = rdr->camera;
    const sMat33 *cameraRot;
    const sMat33 *rot;
    const sVec3 *bonePos;
    sVec3 pos;
    sVec3 offset;
    sMat44 *out;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;

    scaleZ = 1.0f / DEPTH_SCALE;
    scaleX = camera->lens.scaleX * scaleZ;
    scaleY = -camera->lens.scaleY * scaleZ;
    cameraRot = &g_camera->rot;
    for (i = 0; i < pose->numBones; i++) {
        out = SCRATCH->bones;
        out += i;
        rot = &pose->rot[i];
        bonePos = &pose->pos[i];
        Vec3_MulMat(&offset, &skel->bones[i].pos, rot);
        Vec3_Subtract(&pos, bonePos, &offset);
        MAT44_SET_ROW(out, 0, rot->m[0][0], rot->m[0][1], rot->m[0][2], rot->m[0][2]);
        MAT44_SET_ROW(out, 1, rot->m[1][0], rot->m[1][1], rot->m[1][2], rot->m[1][2]);
        MAT44_SET_ROW(out, 2, rot->m[2][0], rot->m[2][1], rot->m[2][2], rot->m[2][2]);
        MAT44_SET_ROW(out, 3, pos.x, pos.y, pos.z, pos.z);
    }

    out = &SCRATCH->camera;
    Vec3_MulMatTransposed(&pos, &g_camera->pos, cameraRot);
    MAT44_SET_ROW(out, 0, cameraRot->m[0][0] * scaleX, cameraRot->m[1][0] * scaleY,
                  cameraRot->m[2][0] * scaleZ, cameraRot->m[2][0] * scaleZ);
    MAT44_SET_ROW(out, 1, cameraRot->m[0][1] * scaleX, cameraRot->m[1][1] * scaleY,
                  cameraRot->m[2][1] * scaleZ, cameraRot->m[2][1] * scaleZ);
    MAT44_SET_ROW(out, 2, cameraRot->m[0][2] * scaleX, cameraRot->m[1][2] * scaleY,
                  cameraRot->m[2][2] * scaleZ, cameraRot->m[2][2] * scaleZ);
    MAT44_SET_ROW(out, 3, -pos.x * scaleX, -pos.y * scaleY, -pos.z * scaleZ, -pos.z * scaleZ);

    Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, VU0_QWC, 0);
    Vu0_SetEnd(&SCRATCH->chain[1]);
    Vu0_SendChain(SCRATCH->chain);
}

// The functions in assembly, as the ones of camera.c: `addi`, copies with `addiu`, and one half of a block
// stored while VU0 works on the other. They turn vertices into positions, eight in each turn.
//
// $4: the vertices, which move on ahead of the stores; $5: how many quadwords are left, two for each vertex;
// $8: where the positions go.

#define LOAD_FIRST_4 \
    "lqc2 vf1,0x00($4)\n" \
    "lqc2 vf2,0x20($4)\n" \
    "lqc2 vf3,0x40($4)\n" \
    "lqc2 vf4,0x60($4)\n" \
    "lqc2 vf9,0x10($4)\n" \
    "lqc2 vf10,0x30($4)\n" \
    "lqc2 vf11,0x50($4)\n" \
    "lqc2 vf12,0x70($4)\n"

#define LOAD_SECOND_4 \
    "lqc2 vf5,0x80($4)\n" \
    "lqc2 vf6,0xA0($4)\n" \
    "lqc2 vf7,0xC0($4)\n" \
    "lqc2 vf8,0xE0($4)\n" \
    "lqc2 vf13,0x90($4)\n" \
    "lqc2 vf14,0xB0($4)\n" \
    "lqc2 vf15,0xD0($4)\n" \
    "lqc2 vf16,0xF0($4)\n"

#define STORE_FIRST_4 \
    "sqc2 vf1,0x00($8)\n" \
    "sqc2 vf2,0x10($8)\n" \
    "sqc2 vf3,0x20($8)\n" \
    "sqc2 vf4,0x30($8)\n"

#define STORE_SECOND_4 \
    "sqc2 vf5,0x40($8)\n" \
    "sqc2 vf6,0x50($8)\n" \
    "sqc2 vf7,0x60($8)\n" \
    "sqc2 vf8,0x70($8)\n"

// A byte of the vertices, the address in VU0 of the matrix of a bone, goes to an integer register
#define LOAD_BONE(offset, reg) \
    "lbu $10," offset "($4)\n" \
    "ctc2 $10," reg "\n"

#define LOAD_FIRST_4_BONES \
    LOAD_BONE("0x1C", "vi1") \
    LOAD_BONE("0x3C", "vi2") \
    LOAD_BONE("0x5C", "vi3") \
    LOAD_BONE("0x7C", "vi4")

#define LOAD_SECOND_4_BONES \
    LOAD_BONE("0x9C", "vi5") \
    LOAD_BONE("0xBC", "vi6") \
    LOAD_BONE("0xDC", "vi7") \
    LOAD_BONE("0xFC", "vi8")

// ORIGINAL-ASM: Rdr_DSVShapeProc
// Runs VU0 over the vertices of a shadow with one matrix, for Dsv_Transform. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_DSVShapeProc")
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    "vcallms 0x0\n"
    "1:\n"
    LOAD_SECOND_4
    "addiu $4,$4,0x100\n"
    "vcallms 0x2E0\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    "vcallms 0x0\n"
    "addi $5,$5,-16\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x80\n"
    "vcallms 0xC00\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

/* Moves the vertices of a shadow to the world, and away from the light. */
sVec3Quad *Dsv_Transform(const sDsvVertex *vertices, u32 num, const sMat33 *rot, const sVec3 *pos,
                         const sVec3 *light) {
    sRdr *rdr = &g_rdr;
    sDsvSystem *dsvs = rdr->dsvs;
    u32 half = rdr->frame & 1;
    sVec3Quad *positions;
    sVec3Quad *quad;
    const sMat33 *cameraRot;
    sVec3 direction;
    sVec3 cameraPos;
    sMat44 *out;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;

    Vu0_LoadMicrocode(Rdr_VU0MpgDSV);
    out = &SCRATCH->bones[0];
    MAT44_SET_ROW(out, 0, rot->m[0][0], rot->m[0][1], rot->m[0][2], 0.0f);
    MAT44_SET_ROW(out, 1, rot->m[1][0], rot->m[1][1], rot->m[1][2], 0.0f);
    MAT44_SET_ROW(out, 2, rot->m[2][0], rot->m[2][1], rot->m[2][2], 0.0f);
    MAT44_SET_ROW(out, 3, pos->x, pos->y, pos->z, 1.0f);

    out = &SCRATCH->bones[1];
    scaleZ = 1.0f / DEPTH_SCALE;
    scaleX = g_camera->lens.scaleX * scaleZ;
    scaleY = -g_camera->lens.scaleY * scaleZ;
    cameraRot = &g_camera->rot;
    Vec3_MulMatTransposed(&cameraPos, &g_camera->pos, cameraRot);
    MAT44_SET_ROW(out, 0, cameraRot->m[0][0] * scaleX, cameraRot->m[1][0] * scaleY,
                  cameraRot->m[2][0] * scaleZ, cameraRot->m[2][0] * scaleZ);
    MAT44_SET_ROW(out, 1, cameraRot->m[0][1] * scaleX, cameraRot->m[1][1] * scaleY,
                  cameraRot->m[2][1] * scaleZ, cameraRot->m[2][1] * scaleZ);
    MAT44_SET_ROW(out, 2, cameraRot->m[0][2] * scaleX, cameraRot->m[1][2] * scaleY,
                  cameraRot->m[2][2] * scaleZ, cameraRot->m[2][2] * scaleZ);
    MAT44_SET_ROW(out, 3, -cameraPos.x * scaleX, -cameraPos.y * scaleY, -cameraPos.z * scaleZ,
                  -cameraPos.z * scaleZ);

    Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 16, 0);
    Vu0_SetEnd(&SCRATCH->chain[1]);
    Vu0_SendChain(SCRATCH->chain);

    positions = dsvs->positions[half] + dsvs->numPositions[half];
    // The place of the light, for VU0, and the height where the vertices stop: vudsv.vsm has both
    quad = &SCRATCH->light;
    Vec3_Copy(&direction, light);
    direction.x *= 0.5f;
    direction.z *= 0.5f;
    Vec3_Copy(&quad->xyz, &direction);
    quad->w = -0.54f;
    VU0_LOAD_VECTOR_AND_PAIR(quad, SCRATCH->bones);
    Vu0_Transform(positions, vertices, num * 2, 1, Rdr_DSVShapeProc);
    dsvs->numPositions[half] += num;
    return positions;
}

/* Draws the shadow of a model that does not bend. */
void Dsv_Draw(const sDsv *dsv, const sMat33 *rot, const sVec3 *pos, const sVec3 *light) {
    sRdr *rdr = &g_rdr;
    sCamera *camera = rdr->camera;
    sDsvSystem *dsvs = rdr->dsvs;
    u32 half = rdr->frame & 1;
    sVec3 toCamera;
    sVUSK *object;
    sVec3Quad *positions;
    u32 i;

    object = &dsvs->objects[half][dsvs->numObjects[half]];
    dsvs->numObjects[half]++;
    Vec3_Subtract(&toCamera, &camera->pos, pos);
    Vec3_MulMatTransposed(&object->eye, &toCamera, rot);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    object->frontColor[0] = DSV_COLOR_FRONT;
    object->backColor[0] = DSV_COLOR_BACK;
    positions = Dsv_Transform(dsv->vertices, dsv->numVertices, rot, pos, light);
    Dma_AddUnpackV4_32(&rdr->dmaList, dsvs->consts[0], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Dma_AddGsState(GS_STATE_ADD_WRAP, SCE_GS_PRIM_TRI);
    for (i = 0; i < dsv->numParts; i++) {
        const sDsvPart *part = &dsv->parts[i];

        Rdr_UnpkShadow(0, &dsv->strips[part->firstStrip], NULL, NULL, &positions[part->firstVertex], 0,
                       part->numStrips, part->numVertices, i);
    }
    Dma_AddFlush(&rdr->dmaList);
}

// ORIGINAL-ASM: Rdr_DSVSkinProc
// Runs VU0 over the vertices of the shadow of a model with bones, for Dsv_TransformSkinned: each vertex has
// the index of one. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_DSVSkinProc")
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x5C0\n"
    "1:\n"
    LOAD_SECOND_4
    LOAD_SECOND_4_BONES
    "addiu $4,$4,0x100\n"
    "vcallms 0x8E0\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x5C0\n"
    "addi $5,$5,-16\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x80\n"
    "vcallms 0xC00\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

/* Moves the vertices of a shadow with the bones, and away from the light. */
sVec3Quad *Dsv_TransformSkinned(const sDsvVertex *vertices, u32 num, const sSkelPose *pose,
                                const sSkel *skel) {
    sRdr *rdr = &g_rdr;
    sDsvSystem *dsvs = rdr->dsvs;
    u32 half = rdr->frame & 1;
    sVec3Quad *positions;

    Vu0_LoadMicrocode(Rdr_VU0MpgDSV);
    Dsv_LoadBones(pose, skel);
    positions = dsvs->positions[half] + dsvs->numPositions[half];
    Vu0_Transform(positions, vertices, num * 2, 1, Rdr_DSVSkinProc);
    dsvs->numPositions[half] += num;
    return positions;
}

/* Draws the shadow of a model with bones. */
void Dsv_DrawSkinned(const sDsv *dsv, const sSkelPose *pose, const sSkel *skel, const sVec3 *light) {
    sRdr *rdr = &g_rdr;
    sCamera *camera = rdr->camera;
    sDsvSystem *dsvs = rdr->dsvs;
    u32 half = rdr->frame & 1;
    sVec3 vector;                           // RULE-EXCEPTION: R30, the prototype has only one too
    sVUSK *object;
    sVec3Quad *quad;
    sVec3Quad *positions;
    u32 i;

    object = &dsvs->objects[half][dsvs->numObjects[half]];
    dsvs->numObjects[half]++;
    Vec3_Subtract(&vector, &camera->pos, &pose->pos[0]);
    Vec3_MulMatTransposed(&object->eye, &vector, &pose->rot[0]);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    object->frontColor[0] = DSV_COLOR_FRONT;
    object->backColor[0] = DSV_COLOR_BACK;
    // The place of the light, for VU0, and the height where the vertices stop: vudsv.vsm has both
    quad = &SCRATCH->light;
    Vec3_Copy(&vector, light);
    vector.x *= 0.5f;
    vector.z *= 0.5f;
    Vec3_Copy(&quad->xyz, &vector);
    quad->w = -0.54f;
    VU0_LOAD_VECTOR(quad);
    positions = Dsv_TransformSkinned(dsv->vertices, dsv->numVertices, pose, skel);
    Dma_AddUnpackV4_32(&rdr->dmaList, dsvs->consts[0], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Dma_AddGsState(GS_STATE_ADD_WRAP, SCE_GS_PRIM_TRI);
    for (i = 0; i < dsv->numParts; i++) {
        const sDsvPart *part = &dsv->parts[i];

        Rdr_UnpkShadow(0, &dsv->strips[part->firstStrip], NULL, NULL, &positions[part->firstVertex], 0,
                       part->numStrips, part->numVertices, i);
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Makes the GS draw to the image of the shadows, and clears it. */
void Dsv_Begin(void) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
    u32 total;
    u32 qwc;

    qwc = Rdr_GifResetFBA(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    total = qwc;
    packet += qwc;
    Dma_AddDirect(&rdr->dmaList, &gRdr_FsAA.shadClrEnv,
                  640 / SCREEN_STRIP_WIDTH * SCREEN_CLEAR_QWC + SCREEN_ENV_QWC);
    qwc = Rdr_GifFlush(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    rdr->numGsQwords[half] += total + qwc;
}

/* Puts the shadows on the screen and the GS back as it was. */
void Dsv_End(void) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
    u32 total;
    u32 qwc;

    Dma_AddDirect(&rdr->dmaList, &gRdr_FsAA.backEnv, SCREEN_ENV_QWC);
    qwc = Rdr_GifFlushTex(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    total = qwc;
    packet += qwc;
    qwc = Rdr_GifModulateShadow(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    packet += qwc;
    total += qwc;
    qwc = Rdr_GifFlush(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    packet += qwc;
    total += qwc;
    qwc = Rdr_GifFlushTex(packet->data);
    Dma_AddDirect(&rdr->dmaList, packet, qwc);
    total += qwc;
    rdr->numGsQwords[half] += total;
    gRdrTexMan.loadCount++;
}

/* Draws the models that were left for after the shadows. */
void Dsv_DrawDeferred(void) {
    sDsvSystem *dsvs = &gRdrDSVMgr;
    u32 i;

    for (i = 0; i < dsvs->numShapes; i++) {
        sDsvShape *entry = &dsvs->shapes[i];

        Rdr_ShapeRenderDef(entry->shape, &entry->rot, &entry->pos, entry->colors);
    }
    for (i = 0; i < dsvs->numSkins; i++) {
        sDsvSkin *entry = &dsvs->skins[i];

        Skin_DrawDeferred(entry->skin, entry->positions, entry->colors, NULL);
    }
}

/* Leaves a shape for after the shadows. */
void Dsv_DeferShape(sShape *shape, const sMat33 *rot, const sVec3 *pos, const u32 *colors) {
    sDsvSystem *dsvs = &gRdrDSVMgr;
    sDsvShape *entry;

    if (dsvs->numShapes >= DSV_MAX_DEFERRED) {
        return;
    }
    entry = &dsvs->shapes[dsvs->numShapes++];
    entry->shape = shape;
    entry->colors = colors;
    Mat33_Copy(&entry->rot, rot);
    Vec3_Copy(&entry->pos, pos);
}

/* Leaves a skin for after the shadows. */
void Dsv_DeferSkin(sSkin *skin, const sVec3Quad *positions, const u32 *colors, const sVec3 *pos) {
    sDsvSystem *dsvs = &gRdrDSVMgr;
    sDsvSkin *entry;

    if (dsvs->numSkins >= DSV_MAX_DEFERRED) {
        return;
    }
    entry = &dsvs->skins[dsvs->numSkins++];
    entry->skin = skin;
    entry->pos = pos;
    entry->positions = positions;
    entry->colors = colors;
}
