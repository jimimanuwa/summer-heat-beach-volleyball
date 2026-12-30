// bb.c -- billboards: sprites in the world that face the camera
//
// Function names are invented unless noted; "Billboard", "sVUConst" and "sVUBB" are known.

#include "bb.h"
#include "camera.h"
#include "common.h"
#include "cull.h"
#include "dma.h"
#include "libc.h"
#include "mat.h"
#include "mem.h"
#include "origasm.h"
#include "rdr.h"
#include "rdrmem.h"
#include "res.h"
#include "texture.h"
#include "vu.h"
#include "vu0.h"
#include "vu0asm.h"

// The four corners of a billboard
typedef struct {
    sVec4 corners[4];
} sBbTexCoords;

u32          *g_bbStripCounts = NULL;       // vertices of each strip: always 4
sBbTexCoords *g_bbTexCoords = NULL;         // of each billboard: always the whole texture

sBb gRdrBillboardMgr;

static sMat44 s_basis __attribute__((aligned(16)));
static sMat44 s_cameraBasis __attribute__((aligned(16)));
static sVec3Quad s_cameraPos __attribute__((aligned(16)));

static void Bb_InitConst(sVUConst *vuConst);

/* Allocates everything. */
void Bb_Init(void) {
    sBb *bb = &gRdrBillboardMgr;
    u32 i;

    memset(bb, 0, sizeof(*bb));
    bb->consts[0] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    bb->consts[1] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    bb->objects[0] = Mem_Malloc(BB_MAX_OBJECTS * sizeof(sVUBB), "sVUBB");
    bb->objects[1] = Mem_Malloc(BB_MAX_OBJECTS * sizeof(sVUBB), "sVUBB");
    memset(bb->objects[0], 0, BB_MAX_OBJECTS * sizeof(sVUBB));
    memset(bb->objects[1], 0, BB_MAX_OBJECTS * sizeof(sVUBB));
    Bb_InitConst(bb->consts[0]);
    Bb_InitConst(bb->consts[1]);
    bb->positions[0] = NULL;
    bb->positions[1] = NULL;
    bb->numPositions = 0;
    g_rdr.bb = bb;
    MAT44_SET_ROW(&s_basis, 0, 0.0f, 0.0f, -1.0f, 0.0f);
    MAT44_SET_ROW(&s_basis, 1, 0.0f, 1.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(&s_basis, 2, 1.0f, 0.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(&s_basis, 3, 0.0f, 0.0f, 0.0f, 1.0f);
    g_bbStripCounts = Mem_Malloc(BB_MAX_STRIP * sizeof(u_long128), "Billboard");
    g_bbTexCoords = Mem_Malloc(BB_MAX_STRIP * sizeof(sBbTexCoords), "Billboard");
    // BUG: that is the size of g_bbStripCounts in words. It writes 12 KB past the end of g_bbTexCoords.
    for (i = 0; i < BB_MAX_STRIP * 4; i++) {
        g_bbStripCounts[i] = 4;
        g_bbTexCoords[i].corners[0].x = 0.0f;
        g_bbTexCoords[i].corners[0].y = 1.0f;
        g_bbTexCoords[i].corners[1].x = 0.0f;
        g_bbTexCoords[i].corners[1].y = 0.0f;
        g_bbTexCoords[i].corners[2].x = 1.0f;
        g_bbTexCoords[i].corners[2].y = 1.0f;
        g_bbTexCoords[i].corners[3].x = 1.0f;
        g_bbTexCoords[i].corners[3].y = 0.0f;
    }
}

/* Fills in the constants of the microprogram. */
static void Bb_InitConst(sVUConst *vuConst) {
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
void Bb_BeginFrame(void) {
    u32 half = g_rdr.frame & 1;
    sBb *bb = g_rdr.bb;

    bb->numObjects[half] = 0;
    bb->aNumBBQ[half] = 0;
    bb->numPositions = 0;
}

/* Sets a .spr file up after loading: makes pointers of its offsets and loads its textures. */
void Bb_Setup(sBbSet *set, void *pVB) {
    void *phys;
    char (*names)[RES_NAME_SIZE];
    u32 i;

    if (set->flags & BB_FLAG_READY) {
        return;
    }
    set->flags |= BB_FLAG_READY;
    set->positions = (sVec3Quad *)((u32)set + ((u32)set->positions - set->base));
    set->colors = (u32 *)((u32)set + ((u32)set->colors - set->base));
    set->textureNames = (sTextureNames *)((u32)set + ((u32)set->textureNames - set->base));
    set->textures = (sRdrTexture **)((u32)set + ((u32)set->textures - set->base));
    set->batches = (sBbBatch *)((u32)set + ((u32)set->batches - set->base));
    names = set->textureNames->names;
    for (i = 0; i < set->numTextures; i++) {
        set->textures[i] = Res_Load(names[i], NULL, 0, &phys, "sRdrTexture");
        Rdr_TexConstruct(set->textures[i], 0);
    }
    for (i = 0; i < set->numBatches; i++) {
        set->batches[i].texture = set->textures[set->batches[i].textureIndex];
    }
}

/* Adds what the billboards of a .spr file need. */
void Bb_AddSize(const sBbSet *set, sRdrMemSizes *sizes) {
    sizes->numBillboards += set->numPositions;
}

// The functions in assembly, as the ones of camera.c: `addi`, copies with `addiu`, and one half of a block
// stored while VU0 works on the other. They turn positions into corners, sixteen in each turn.
//
// $4: the positions, which move on ahead of the stores; $5: how many are left; $8: where the results go.

#define LOAD_FIRST_8 \
    "lqc2 vf1,0x00($4)\n" \
    "lqc2 vf2,0x10($4)\n" \
    "lqc2 vf3,0x20($4)\n" \
    "lqc2 vf4,0x30($4)\n" \
    "lqc2 vf5,0x40($4)\n" \
    "lqc2 vf6,0x50($4)\n" \
    "lqc2 vf7,0x60($4)\n" \
    "lqc2 vf8,0x70($4)\n"

#define LOAD_SECOND_8 \
    "lqc2 vf11,0x80($4)\n" \
    "lqc2 vf12,0x90($4)\n" \
    "lqc2 vf13,0xA0($4)\n" \
    "lqc2 vf14,0xB0($4)\n" \
    "lqc2 vf15,0xC0($4)\n" \
    "lqc2 vf16,0xD0($4)\n" \
    "lqc2 vf17,0xE0($4)\n" \
    "lqc2 vf18,0xF0($4)\n"

#define STORE_FIRST_8 \
    "sqc2 vf1,0x00($8)\n" \
    "sqc2 vf2,0x10($8)\n" \
    "sqc2 vf3,0x20($8)\n" \
    "sqc2 vf4,0x30($8)\n" \
    "sqc2 vf5,0x40($8)\n" \
    "sqc2 vf6,0x50($8)\n" \
    "sqc2 vf7,0x60($8)\n" \
    "sqc2 vf8,0x70($8)\n"

#define STORE_SECOND_8 \
    "sqc2 vf11,0x80($8)\n" \
    "sqc2 vf12,0x90($8)\n" \
    "sqc2 vf13,0xA0($8)\n" \
    "sqc2 vf14,0xB0($8)\n" \
    "sqc2 vf15,0xC0($8)\n" \
    "sqc2 vf16,0xD0($8)\n" \
    "sqc2 vf17,0xE0($8)\n" \
    "sqc2 vf18,0xF0($8)\n"

// ORIGINAL-ASM: Rdr_BillboardUPProc
// Runs VU0 over the positions of billboards that turn with s_basis, for Bb_Transform. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_BillboardUPProc")
    "addiu $8,$4,0\n"
    LOAD_FIRST_8
    "vcallms 0x0\n"
    "1:\n"
    LOAD_SECOND_8
    "addiu $4,$4,0x100\n"
    "vcallms 0x150\n"
    STORE_FIRST_8
    "nop\n"
    LOAD_FIRST_8
    "vcallms 0x0\n"
    "addi $5,$5,-16\n"
    STORE_SECOND_8
    "bgtz $5,1b\n"
    "addiu $8,$8,0x100\n"
    "vcallms 0x400\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: Rdr_BillboardSPRITEProc
// Runs VU0 over the positions of billboards that turn with the camera, for Bb_Transform. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_BillboardSPRITEProc")
    "addiu $8,$4,0\n"
    LOAD_FIRST_8
    "vcallms 0x2A0\n"
    "1:\n"
    LOAD_SECOND_8
    "addiu $4,$4,0x100\n"
    "vcallms 0x350\n"
    STORE_FIRST_8
    "nop\n"
    LOAD_FIRST_8
    "vcallms 0x2A0\n"
    "addi $5,$5,-16\n"
    STORE_SECOND_8
    "bgtz $5,1b\n"
    "addiu $8,$8,0x100\n"
    "vcallms 0x400\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

/* Turns billboards to the camera and returns them, in memory that lasts for the frame. */
sVec3Quad *Bb_Transform(const sVec3Quad *positions, const sCamera *pCam, u32 num,
                        void (*transform)(void *positions, int num)) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sVec3Quad *cameraPos = &s_cameraPos;
    sBb *bb = rdr->bb;
    sVec3Quad *out;
    const sMat44 *mat;

    Vec3_Copy(&s_cameraPos.xyz, &g_camera->pos);
    Vu0_LoadMicrocode(Rdr_VU0MpgBillboard);
    out = bb->positions[half] + bb->numPositions;
    bb->numPositions += num;
    if (transform == Rdr_BillboardUPProc) {
        mat = &s_basis;
    } else {
        // BUG: the last of each row goes to the first one
        s_cameraBasis.m[0][0] = g_camera->rot.m[0][0];
        s_cameraBasis.m[0][1] = g_camera->rot.m[0][1];
        s_cameraBasis.m[0][2] = g_camera->rot.m[0][2];
        s_cameraBasis.m[0][3] = 0.0f;
        s_cameraBasis.m[1][0] = g_camera->rot.m[1][0];
        s_cameraBasis.m[1][1] = g_camera->rot.m[1][1];
        s_cameraBasis.m[1][2] = g_camera->rot.m[1][2];
        s_cameraBasis.m[0][3] = 0.0f;
        s_cameraBasis.m[2][0] = g_camera->rot.m[2][0];
        s_cameraBasis.m[2][1] = g_camera->rot.m[2][1];
        s_cameraBasis.m[2][2] = g_camera->rot.m[2][2];
        s_cameraBasis.m[0][3] = 0.0f;
        s_cameraBasis.m[3][0] = 0.0f;
        s_cameraBasis.m[3][1] = 0.0f;
        s_cameraBasis.m[3][2] = 0.0f;
        s_cameraBasis.m[0][3] = 0.0f;
        mat = &s_cameraBasis;
    }
    VU0_LOAD_MATRIX(mat);
    VU0_LOAD_VECTOR(cameraPos);
    Vu0_Transform(out, positions, num, 0, transform);
    return out;
}

/* Draws the billboards of a .spr file, if the camera sees them. */
void Bb_Draw(const sBbSet *set, const sMat33 *rot, const sVec3 *pos) {
    sRdr *rdr = &g_rdr;
    sCamera *camera = rdr->camera;
    sBb *bb = rdr->bb;
    u32 half = rdr->frame & 1;
    sMat33 toCamera;
    sMat44 *transform;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;
    sVec3 point;                            // RULE-EXCEPTION: R30, the prototype has only one too
    sVec3 toOrigin;
    sVUBB *object;
    sVec3Quad *positions;
    u32 lastGsState;
    sRdrTexture *texture;
    const sRdrTexture *lastTexture;
    u32 i;

    // the center of the set in the world
    Vec3_MulMat(&point, &set->center, rot);
    Vec3_Offset(&point, pos);
    if (Cull_TestSphere(&point, set->radius) == CULL_OUTSIDE) {
        return;
    }
    if (set->flags & BB_FLAG_UPRIGHT) {
        positions = Bb_Transform(set->positions, camera, set->numPositions, Rdr_BillboardUPProc);
    } else {
        positions = Bb_Transform(set->positions, camera, set->numPositions, Rdr_BillboardSPRITEProc);
    }

    object = &bb->objects[half][bb->numObjects[half]];
    bb->numObjects[half]++;
    Vec3_MulMatTransposed(&object->eye, &camera->pos, &g_mat33Identity);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    Mat33_MulTransposed(&toCamera, &g_mat33Identity, &camera->rot);
    Vec3_Subtract(&toOrigin, &g_vec3Zero, &camera->pos);
    Vec3_MulMatTransposed(&point, &toOrigin, &camera->rot);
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

    Dma_AddUnpackV4_32(&rdr->dmaList, bb->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);

    lastTexture = NULL;
    Dma_AddGsState(GS_STATE_OPAQUE, SCE_GS_PRIM_TRI);
    lastGsState = GS_STATE_OPAQUE;
    for (i = 0; i < set->numBatches; i++) {
        const sBbBatch *batch = &set->batches[i];

        texture = batch->texture;
        if (texture != lastTexture) {
            Rdr_TexSetCurrent(texture);
            lastTexture = texture;
        }
        if (lastGsState != batch->gsState) {
            Dma_AddGsState(batch->gsState, SCE_GS_PRIM_TRI);
            lastGsState = batch->gsState;
        }
        Rdr_UnpkShapeNBF(0, g_bbStripCounts, g_bbTexCoords->corners, &set->colors[batch->first],
                         &positions[batch->first], 0, batch->numBillboards, batch->numBillboards * 4, i);
    }
    Dma_AddFlush(&rdr->dmaList);
}
