// skin.c -- models that follow the bones of a skeleton: the .skn files
//
// Function names are invented unless noted; "sVUConst" and "sVUSK" are known.
// Rdr_Skin1BoneProc (one bone for each vertex) and Rdr_Skin2BoneProc (several) are assembly: they run VU0
// over blocks of vertices.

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
#include "origasm.h"
#include "rdr.h"
#include "rdrmem.h"
#include "res.h"
#include "shape.h"
#include "skel.h"
#include "spr.h"
#include "texgen.h"
#include "texture.h"
#include "vec.h"
#include "vu.h"
#include "vu0.h"

#define SKIN_MAX_OBJECTS    64              // in one frame

#define FAR_AWAY            100000.0f

// The scratchpad while VU0 gets the matrices
typedef struct {
    u8      unk0[0x2FE0];
    sDmaTag chain[2];
    sMat44  bones[64];
} sSkinScratch;

#define SCRATCH             ((sSkinScratch *)SCRATCHPAD)

sSkinSystem gRdrSknMgr;

static void Skin_InitConst(sVUConst *vuConst);

/* Allocates everything but the buffers of the positions, which Rdr_MemReInit does. */
void Skin_Init(void) {
    sSkinSystem *skins = &gRdrSknMgr;

    g_rdr.skins = skins;
    memset(skins, 0, sizeof(*skins));
    skins->consts[0] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    skins->consts[1] = Mem_Malloc(sizeof(sVUConst), "sVUConst");
    skins->objects[0] = Mem_Malloc(SKIN_MAX_OBJECTS * sizeof(sVUSK), "sVUSK");
    skins->objects[1] = Mem_Malloc(SKIN_MAX_OBJECTS * sizeof(sVUSK), "sVUSK");
    memset(skins->objects[0], 0, SKIN_MAX_OBJECTS * sizeof(sVUSK));
    memset(skins->objects[1], 0, SKIN_MAX_OBJECTS * sizeof(sVUSK));
    Skin_InitConst(skins->consts[0]);
    Skin_InitConst(skins->consts[1]);
    skins->positions[0] = NULL;
    skins->positions[1] = NULL;
    skins->numPositions[0] = 0;
    skins->numPositions[1] = 0;
}

/* Sets the templates of the triangles that the microprogram clips. */
static void Skin_InitConst(sVUConst *vuConst) {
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

/* Forgets what the frame that was drawn in this half used. */
void Skin_BeginFrame(void) {
    u32 half = g_rdr.frame & 1;
    sSkinSystem *skins = g_rdr.skins;

    skins->numObjects[half] = 0;
    skins->numPositions[half] = 0;
}

/* Turns the offsets of a .skn file into pointers and loads its textures. */
void Skin_Setup(sSkin *skin, void *pVB) {
    void *phys;
    char (*names)[RES_NAME_SIZE];
    u32 i;

    if (skin->flags & SHAPE_FLAG_READY) {
        return;
    }
    skin->flags |= SHAPE_FLAG_READY;
    skin->strips = (int (*)[4])((u32)skin + ((u32)skin->strips - skin->base));
    skin->texCoords = (sVec4 *)((u32)skin + ((u32)skin->texCoords - skin->base));
    skin->positions = (sVec3Quad *)((u32)skin + ((u32)skin->positions - skin->base));
    if (skin->normals) {
        skin->normals = (sVec3Quad *)((u32)skin + ((u32)skin->normals - skin->base));
    }
    if (skin->colors) {
        skin->colors = (u32 *)((u32)skin + ((u32)skin->colors - skin->base));
    }
    skin->textureNames = (sTextureNames *)((u32)skin + ((u32)skin->textureNames - skin->base));
    skin->textures = (sRdrTexture **)((u32)skin + ((u32)skin->textures - skin->base));
    skin->parts = (sShapePart *)((u32)skin + ((u32)skin->parts - skin->base));
    skin->texGens = (sTexGen *)((u32)skin + ((u32)skin->texGens - skin->base));
    skin->pADC = (u8 *)((u32)skin + ((u32)skin->pADC - skin->base));
    skin->pGifTag = (sVec4 *)((u32)skin + ((u32)skin->pGifTag - skin->base));
    // The prototype has a test without a body between the normals and this loop
    for (i = 0; i < skin->numParts; i++) {
        sShapePart *part = &skin->parts[i];

        if (part->texGen) {
            part->texGen = (sTexGen *)((u32)skin + ((u32)part->texGen - skin->base));
        }
    }
    for (i = 0; i < skin->numTexGens; i++) {
        sTexGen *texGen = &skin->texGens[i];

        if (texGen->source) {
            texGen->source = (void *)((u32)skin + ((u32)texGen->source - skin->base));
        } else {
            texGen->source = skin->positions;
        }
    }
    names = skin->textureNames->names;
    skin->textureSize = 0;
    for (i = 0; i < skin->numTextures; i++) {
        skin->textures[i] = Res_Load(names[i], NULL, 0, &phys, "sRdrTexture");
        Rdr_TexConstruct(skin->textures[i], 0);
        skin->textureSize += skin->textures[i]->size;
    }
}

/* Adds what a skin needs. */
void Skin_AddSize(const sSkin *skin, sRdrMemSizes *sizes) {
    u32 i;

    if (skin->flags & SHAPE_FLAG_LIT) {
        sizes->numColors += skin->numNormals;
    }
    sizes->numSkin += skin->numVertices;
    for (i = 0; i < skin->numTexGens; i++) {
        sizes->numTexGen += skin->texGens[i].count;
    }
}

/* Adds what one of two skins needs, whichever it is. */
void Skin_AddLargestSize(const sSkin *skin1, const sSkin *skin2, sRdrMemSizes *sizes) {
    u32 numNormals;
    u32 numTexCoords1 = 0;
    u32 numTexCoords2 = 0;
    u32 i;

    if (skin2->flags & SHAPE_FLAG_LIT) {
        if (skin1->flags & SHAPE_FLAG_LIT) {
            numNormals = MAX(skin1->numNormals, skin2->numNormals);
        } else {
            numNormals = skin2->numNormals;
        }
    } else if (skin1->flags & SHAPE_FLAG_LIT) {
        numNormals = skin1->numNormals;
    } else {
        numNormals = 0;
    }
    for (i = 0; i < skin1->numTexGens; i++) {
        numTexCoords1 += skin1->texGens[i].count;
    }
    for (i = 0; i < skin2->numTexGens; i++) {
        numTexCoords2 += skin2->texGens[i].count;
    }
    sizes->numColors += numNormals;
    sizes->numSkin += MAX(skin1->numVertices, skin2->numVertices);
    sizes->numTexGen += MAX(numTexCoords1, numTexCoords2);
}

/* Sends the matrices of the bones to VU0: from the space of the model at rest to that of the GS. */
static void Skin_LoadBones(const sSkelPose *pose, const sSkel *skel) {
    u32 i;
    sRdr *rdr = &g_rdr;
    const sCamera *camera = rdr->camera;
    const sMat33 *rot;
    const sVec3 *pos;
    sMat33 toCamera;
    sVec3 viewPos;
    sVec3 bonePos;
    sVec3 offset;
    sMat44 *out;
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;

    for (i = 0; i < pose->numBones; i++) {
        rot = &pose->rot[i];
        pos = &pose->pos[i];
        Mat33_MulTransposed(&toCamera, rot, &camera->rot);
        Vec3_MulMat(&offset, &skel->bones[i].pos, rot);
        Vec3_Subtract(&bonePos, pos, &offset);
        Vec3_OffsetBack(&bonePos, &camera->pos);
        Vec3_MulMatTransposed(&viewPos, &bonePos, &camera->rot);
        out = SCRATCH->bones;
        out += i;
        scaleZ = 1.0f / DEPTH_SCALE;
        scaleX = camera->lens.scaleX * scaleZ;
        scaleY = -camera->lens.scaleY * scaleZ;
        MAT44_SET_ROW(out, 0, toCamera.m[0][0] * scaleX, toCamera.m[0][1] * scaleY, toCamera.m[0][2] * scaleZ,
                      toCamera.m[0][2] * scaleZ);
        MAT44_SET_ROW(out, 1, toCamera.m[1][0] * scaleX, toCamera.m[1][1] * scaleY, toCamera.m[1][2] * scaleZ,
                      toCamera.m[1][2] * scaleZ);
        MAT44_SET_ROW(out, 2, toCamera.m[2][0] * scaleX, toCamera.m[2][1] * scaleY, toCamera.m[2][2] * scaleZ,
                      toCamera.m[2][2] * scaleZ);
        MAT44_SET_ROW(out, 3, viewPos.x * scaleX, viewPos.y * scaleY, viewPos.z * scaleZ, viewPos.z * scaleZ);
    }
    if (pose->numBones < 4) {
        Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
    } else {
        Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
    }
    Vu0_SetEnd(&SCRATCH->chain[1]);
    Vu0_SendChain(SCRATCH->chain);
}

/* Does nothing. (prototype name) */
void Rdr_SkinCreateMtxPalette(u8 *pMtxPalette, sSkelPose *pose, sSkel *skel) {
}

// The functions in assembly, as the ones of camera.c: `addi`, copies with `addiu`, and one half of a block
// stored while VU0 works on the other.
//
// $4: the vertices, which move on ahead of the stores; $5: how many are left; $8: where the positions go;
// $9: SCRATCH->bones.

#define LOAD_FIRST_4 \
    "lqc2 vf11,0x00($4)\n" \
    "lqc2 vf12,0x10($4)\n" \
    "lqc2 vf13,0x20($4)\n" \
    "lqc2 vf14,0x30($4)\n"

#define LOAD_SECOND_4 \
    "lqc2 vf15,0x40($4)\n" \
    "lqc2 vf16,0x50($4)\n" \
    "lqc2 vf17,0x60($4)\n" \
    "lqc2 vf18,0x70($4)\n"

#define LOAD_FIRST_8 \
    LOAD_FIRST_4 \
    LOAD_SECOND_4

#define LOAD_SECOND_8 \
    "lqc2 vf19,0x80($4)\n" \
    "lqc2 vf20,0x90($4)\n" \
    "lqc2 vf21,0xA0($4)\n" \
    "lqc2 vf22,0xB0($4)\n" \
    "lqc2 vf23,0xC0($4)\n" \
    "lqc2 vf24,0xD0($4)\n" \
    "lqc2 vf25,0xE0($4)\n" \
    "lqc2 vf26,0xF0($4)\n"

#define STORE_FIRST_4 \
    "sqc2 vf11,0x00($8)\n" \
    "sqc2 vf12,0x10($8)\n" \
    "sqc2 vf13,0x20($8)\n" \
    "sqc2 vf14,0x30($8)\n"

#define STORE_SECOND_4 \
    "sqc2 vf15,0x40($8)\n" \
    "sqc2 vf16,0x50($8)\n" \
    "sqc2 vf17,0x60($8)\n" \
    "sqc2 vf18,0x70($8)\n"

#define STORE_FIRST_8 \
    STORE_FIRST_4 \
    STORE_SECOND_4

#define STORE_SECOND_8 \
    "sqc2 vf19,0x80($8)\n" \
    "sqc2 vf20,0x90($8)\n" \
    "sqc2 vf21,0xA0($8)\n" \
    "sqc2 vf22,0xB0($8)\n" \
    "sqc2 vf23,0xC0($8)\n" \
    "sqc2 vf24,0xD0($8)\n" \
    "sqc2 vf25,0xE0($8)\n" \
    "sqc2 vf26,0xF0($8)\n"

// A byte of the vertices, the address in VU0 of the matrix of a bone, goes to an integer register
#define LOAD_BONE(offset, reg) \
    "lbu $10," offset "($4)\n" \
    "ctc2 $10," reg "\n"

// The bone of the first vertex of each half goes another way: its matrix is loaded

#define LOAD_FIRST_8_BONES \
    LOAD_BONE("0x10", "vi1") \
    LOAD_BONE("0x20", "vi2") \
    LOAD_BONE("0x30", "vi3") \
    LOAD_BONE("0x40", "vi4") \
    LOAD_BONE("0x50", "vi5") \
    LOAD_BONE("0x60", "vi6") \
    LOAD_BONE("0x70", "vi7")

#define LOAD_SECOND_8_BONES \
    LOAD_BONE("0x90", "vi8") \
    LOAD_BONE("0xA0", "vi9") \
    LOAD_BONE("0xB0", "vi10") \
    LOAD_BONE("0xC0", "vi11") \
    LOAD_BONE("0xD0", "vi12") \
    LOAD_BONE("0xE0", "vi13") \
    LOAD_BONE("0xF0", "vi14")

#define LOAD_FIRST_4_BONE_PAIRS \
    LOAD_BONE("0x04", "vi4") \
    LOAD_BONE("0x10", "vi1") \
    LOAD_BONE("0x14", "vi5") \
    LOAD_BONE("0x20", "vi2") \
    LOAD_BONE("0x24", "vi6") \
    LOAD_BONE("0x30", "vi3") \
    LOAD_BONE("0x34", "vi7")

#define LOAD_SECOND_4_BONE_PAIRS \
    LOAD_BONE("0x44", "vi11") \
    LOAD_BONE("0x50", "vi8") \
    LOAD_BONE("0x54", "vi12") \
    LOAD_BONE("0x60", "vi9") \
    LOAD_BONE("0x64", "vi13") \
    LOAD_BONE("0x70", "vi10") \
    LOAD_BONE("0x74", "vi14")

#define LOAD_FIRST_MATRIX \
    "lqc2 vf1,0x00($10)\n" \
    "lqc2 vf2,0x10($10)\n" \
    "lqc2 vf3,0x20($10)\n" \
    "lqc2 vf4,0x30($10)\n"

#define LOAD_SECOND_MATRIX \
    "lqc2 vf28,0x00($10)\n" \
    "lqc2 vf29,0x10($10)\n" \
    "lqc2 vf30,0x20($10)\n" \
    "lqc2 vf31,0x30($10)\n"

// $10: the address of the matrix that a byte of the vertices names, in units of 16 bytes. Past 0xFC0 ($11),
// it goes back to the start: what is left of the index after 0xFC0
#define FIND_MATRIX(offset) \
    "lbu $10," offset "($4)\n" \
    "sll $10,$10,4\n" \
    "ble $10,$11,2f\n" \
    "add $10,$10,$9\n" \
    "sub $10,$10,$11\n" \
    "2:\n"

// The very first matrix is found without that test
#define FIND_MATRIX_PLAIN(offset) \
    "lbu $10," offset "($4)\n" \
    "sll $10,$10,4\n" \
    "add $10,$10,$9\n"

// ORIGINAL-ASM: Rdr_Skin1BoneProc
// Runs VU0 over the vertices with one bone, sixteen in each turn, for Skin_Transform. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_Skin1BoneProc")
    "li $11,0xFC0\n"
    "li $9,0x70003000\n"
    "addiu $8,$4,0\n"
    LOAD_FIRST_8
    FIND_MATRIX_PLAIN("0x00")
    LOAD_FIRST_MATRIX
    LOAD_FIRST_8_BONES
    "vcallms 0x4C0\n"
    "1:\n"
    LOAD_SECOND_8
    FIND_MATRIX("0x80")
    LOAD_SECOND_MATRIX
    LOAD_SECOND_8_BONES
    "addiu $4,$4,0x100\n"
    "vcallms 0x5C0\n"
    STORE_FIRST_8
    "nop\n"
    LOAD_FIRST_8
    FIND_MATRIX("0x00")
    LOAD_FIRST_MATRIX
    LOAD_FIRST_8_BONES
    "vcallms 0x4C0\n"
    "addi $5,$5,-16\n"
    STORE_SECOND_8
    "bgtz $5,1b\n"
    "addiu $8,$8,0x100\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: Rdr_Skin2BoneProc
// Runs VU0 over the vertices with two bones, eight in each turn, for Skin_Transform. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_Skin2BoneProc")
    "li $11,0xFC0\n"
    "li $9,0x70003000\n"
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    FIND_MATRIX_PLAIN("0x00")
    LOAD_FIRST_MATRIX
    LOAD_FIRST_4_BONE_PAIRS
    "vcallms 0x6C0\n"
    "1:\n"
    LOAD_SECOND_4
    FIND_MATRIX("0x40")
    LOAD_SECOND_MATRIX
    LOAD_SECOND_4_BONE_PAIRS
    "addiu $4,$4,0x80\n"
    "vcallms 0x820\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    FIND_MATRIX("0x00")
    LOAD_FIRST_MATRIX
    LOAD_FIRST_4_BONE_PAIRS
    "vcallms 0x6C0\n"
    "addi $5,$5,-8\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x80\n"
    "vcallms 0x4B0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

/* Moves vertices to the space of the GS and returns them, in memory that lasts for the frame. */
static sVec3Quad *Skin_Transform(const sVec3Quad *vertices, u32 numRigid, u32 numBlended,
                                 const sSkelPose *pose, const sSkel *skel) {
    sRdr *rdr = &g_rdr;
    sSkinSystem *skins = rdr->skins;
    u32 half = rdr->frame & 1;
    sVec3Quad *positions;

    Vu0_LoadMicrocode(Rdr_VU0MpgSkin);
    Skin_LoadBones(pose, skel);
    positions = skins->positions[half] + skins->numPositions[half];
    if (numRigid) {
        Vu0_Transform(positions, vertices, numRigid, 0, Rdr_Skin1BoneProc);
        skins->numPositions[half] += numRigid;
    }
    if (numBlended) {
        Vu0_Transform(positions + numRigid, vertices + numRigid, numBlended, 0, Rdr_Skin2BoneProc);
        skins->numPositions[half] += numBlended;
    }
    return positions;
}

/* Draws the parts of a skin from `first` to `end`, with the state `gsState` unless they have their own. */
static inline void Skin_DrawParts(sSkin *skin, const sVec3Quad *positions, const sVec4 *texCoords,
                                  const u32 *colors, u32 first, u32 end, u32 gsState) {
    sRdr *rdr = &g_rdr;
    u32 lastTexture = -2;
    u32 lastGsState;
    fnDrawStrips *last;
    u32 prim;
    fnDrawStrips *drawTexGen;               // always the same as `draw`: `last` is compared with this one,
                                            // here and in the prototype
    fnDrawStrips *draw;
    fnDrawStrips *drawAgain;
    u32 i;

    if ((skin->flags & SHAPE_FLAG_CROSSING) || rdr->no9CSkn) {
        prim = SCE_GS_PRIM_TRI;
        drawTexGen = Rdr_UnpkSkinNBF;
        draw = Rdr_UnpkSkinNBF;
        drawAgain = Rdr_UnpkSkinNBF_UVs;
    } else {
        prim = SCE_GS_PRIM_TRISTRIP;
        drawTexGen = Rdr_UnpkSkin9C;
        draw = Rdr_UnpkSkin9C;
        drawAgain = Rdr_UnpkSkin9C;
    }
    Dma_AddGsState(gsState, prim);
    lastGsState = gsState;
    last = NULL;
    for (i = first; i < end; i++) {
        const sShapePart *part = &skin->parts[i];
        u32 texture;
        sRdrTexture *newTexture;
        u32 state;

        if (part->texGen) {
            if (part->textureIndex) {
                texture = part->textureIndex;
                Dma_AddFlush(&rdr->dmaList);
                if (texture != lastTexture) {
                    newTexture = skin->textures[texture];
                    Rdr_TexSetCurrent(newTexture);
                    lastTexture = texture;
                }
                if (part->gsState != lastGsState) {
                    Dma_AddGsState(part->gsState, prim);
                    lastGsState = part->gsState;
                }
                draw(&skin->pGifTag[i], &skin->strips[part->firstStrip], &texCoords[part->firstVertex],
                     &colors[part->firstColor], &positions[part->firstVertex],
                     &skin->pADC[part->unkE], part->numStrips, part->numVertices, last == drawTexGen);
                last = drawTexGen;
                if (rdr->shapeTexGenOn && part->texGen->texCoords) {
                    Dma_AddFlush(&rdr->dmaList);
                    texture = part->texGenTextureIndex;
                    state = gRdrTexGenBpt[part->texGen->flags & TEXGEN_STATE];
                    if (texture != lastTexture) {
                        newTexture = skin->textures[texture];
                        Rdr_TexSetCurrent(newTexture);
                        lastTexture = texture;
                    }
                    if (state != lastGsState) {
                        Dma_AddGsState(state, prim);
                        lastGsState = state;
                    }
                    drawAgain(&skin->pGifTag[i], &skin->strips[part->firstStrip],
                              &part->texGen->texCoords[part->firstTexCoord], &colors[part->firstColor],
                              &positions[part->firstVertex], &skin->pADC[part->unkE],
                              part->numStrips, part->numVertices, 1);
                }
            } else if (rdr->shapeTexGenOn) {
                texture = part->texGenTextureIndex;
                if (texture != lastTexture) {
                    newTexture = skin->textures[texture];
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
                drawTexGen(&skin->pGifTag[i], &skin->strips[part->firstStrip],
                           &part->texGen->texCoords[part->firstTexCoord], &colors[part->firstColor],
                           &positions[part->firstVertex], &skin->pADC[part->unkE],
                           part->numStrips, part->numVertices, last == drawTexGen);
                last = drawTexGen;
            }
        } else {
            texture = part->textureIndex;
            if (texture != lastTexture) {
                newTexture = skin->textures[texture];
                Rdr_TexSetCurrent(newTexture);
                lastTexture = texture;
            }
            if (part->gsState != lastGsState) {
                Dma_AddGsState(part->gsState, prim);
                lastGsState = part->gsState;
            }
            draw(&skin->pGifTag[i], &skin->strips[part->firstStrip], &texCoords[part->firstVertex],
                 &colors[part->firstColor], &positions[part->firstVertex], &skin->pADC[part->unkE],
                 part->numStrips, part->numVertices, last == drawTexGen);
            last = drawTexGen;
        }
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Draws a skin. The parts that need the ones behind them wait for Alpha_Draw, and all for the shadows. */
void Skin_Draw(sSkin *skin, const sSkelPose *pose, const sSkel *skel) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sCamera *camera = rdr->camera;
    sSkinSystem *skins = rdr->skins;
    sVec3 point;                            // RULE-EXCEPTION: R30, the prototype has only one too
    sVec3 viewPos;
    const u32 *colors;
    const sVec3Quad *positions;
    sVUSK *object;
    sMat44 *transform;
    u32 visibility;
    u32 i;

    Vec3_MulMat(&point, &skin->center, &pose->rot[0]);
    Vec3_Offset(&point, &pose->pos[0]);
    skin->flags &= ~(SHAPE_FLAG_CROSSING | SHAPE_FLAG_INSIDE);
    visibility = Cull_TestSphere(&point, skin->radius);
    if (visibility == CULL_OUTSIDE) {
        if (skin->flags & SHAPE_FLAG_LIT) {
            skin->colors = NULL;
        }
        return;
    }
    skin->flags |= visibility;
    Skin_Light(skin, pose, skel);
    colors = skin->colors;
    if (rdr->shapeTexGenOn && skin->numTexGens) {
        for (i = 0; i < skin->numTexGens; i++) {
            TexGen_MakeSkinned(&skin->texGens[i], pose, skel, i == 0);
        }
    }
    positions = Skin_Transform(skin->positions, skin->numRigidVertices, skin->numBlendedVertices, pose,
                               skel);
    if (skin->flags & (SHAPE_FLAG_DEFERRED | SHAPE_FLAG_SCREEN)) {
        Dsv_DeferSkin(skin, positions, colors, &pose->pos[0]);
        return;
    }

    object = &skins->objects[half][skins->numObjects[half]];
    skins->numObjects[half]++;
    Vec3_Subtract(&point, &camera->pos, &pose->pos[0]);
    Vec3_MulMatTransposed(&object->eye, &point, &pose->rot[0]);
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    // VU0 has moved the vertices already: this only leaves their depth for the division
    transform = &object->transform;
    MAT44_SET_ROW(transform, 0, 1.0f, 0.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(transform, 1, 0.0f, 1.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(transform, 2, 0.0f, 0.0f, 0.0f, 1.0f);
    MAT44_SET_ROW(transform, 3, 0.0f, 0.0f, 1.0f, 0.0f);

    Dma_AddUnpackV4_32(&rdr->dmaList, skins->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&rdr->dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&rdr->dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Skin_DrawParts(skin, positions, skin->texCoords, colors, 0, skin->numParts1, GS_STATE_OPAQUE);
    if (skin->numParts2) {
        Skin_DrawParts(skin, positions, skin->texCoords, colors, skin->numParts1,
                       skin->numParts1 + skin->numParts2, GS_STATE_ADD);
    }
    if (skin->numParts3) {
        Skin_DrawParts(skin, positions, skin->texCoords, colors, skin->numParts1 + skin->numParts2,
                       skin->numParts1 + skin->numParts2 + skin->numParts3, GS_STATE_BLEND);
    }
    if (skin->numParts4) {
        Vec3_Subtract(&point, &pose->pos[0], &g_camera->pos);
        Vec3_MulMatTransposed(&viewPos, &point, &g_camera->rot);
        Alpha_AddSkin(skin, colors, positions, viewPos.z);
    }
}

/* Draws all the parts of a skin with the same state. */
static inline void Skin_DrawPartsPlain(sSkin *skin, const sVec3Quad *positions, const sVec4 *texCoords,
                                       const u32 *colors, u32 numParts) {
    sRdr *rdr = &g_rdr;
    u32 count;
    u32 prim;
    u32 i;

    if ((skin->flags & SHAPE_FLAG_CROSSING) || rdr->no9CSkn) {
        prim = SCE_GS_PRIM_TRI;
    } else {
        prim = SCE_GS_PRIM_TRISTRIP;
    }
    Dma_AddGsState(GS_STATE_BLEND, prim);
    count = 0;
    for (i = 0; i < numParts; i++) {
        const sShapePart *part = &skin->parts[i];
        const sVec4 *partTexCoords;

        if (part->texGen && rdr->shapeTexGenOn) {
            partTexCoords = &part->texGen->texCoords[part->firstTexCoord];
        } else {
            partTexCoords = &texCoords[part->firstVertex];
        }
        if (prim == SCE_GS_PRIM_TRISTRIP) {
            Rdr_UnpkSkin9C(&skin->pGifTag[i], NULL, partTexCoords, &colors[part->firstColor],
                           &positions[part->firstVertex], &skin->pADC[part->unkE], part->numStrips,
                           part->numVertices, count);
        } else {
            Rdr_UnpkSkinNBF(&skin->pGifTag[i], &skin->strips[part->firstStrip], partTexCoords,
                            &colors[part->firstColor], &positions[part->firstVertex],
                            &skin->pADC[part->unkE], part->numStrips, part->numVertices, count);
        }
        count++;
    }
    Dma_AddFlush(&rdr->dmaList);
}

/* Draws a skin that waited for the shadows. `pos` is not used. */
void Skin_DrawDeferred(sSkin *skin, const sVec3Quad *positions, const u32 *colors, const sVec3 *pos) {
    sRdr *rdr = &g_rdr;
    sDmaList *list = &rdr->dmaList;
    u32 half = rdr->frame & 1;
    sCamera *camera = rdr->camera;
    sSkinSystem *skins = rdr->skins;
    sVUSK *object;
    sMat44 *transform;

    object = &skins->objects[half][skins->numObjects[half]];
    skins->numObjects[half]++;
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    // VU0 has moved the vertices already: this only leaves their depth for the division
    transform = &object->transform;
    MAT44_SET_ROW(transform, 0, 1.0f, 0.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(transform, 1, 0.0f, 1.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(transform, 2, 0.0f, 0.0f, 0.0f, 1.0f);
    MAT44_SET_ROW(transform, 3, 0.0f, 0.0f, 1.0f, 0.0f);

    Dma_AddUnpackV4_32(list, skins->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(list, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(list, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    if (skin->flags & SHAPE_FLAG_SCREEN) {
        sQword *packet = rdr->gsPackets[half] + rdr->numGsQwords[half];
        u32 qwc = Rdr_GifTexImm(packet->data, rdr->texGens->screen);

        Dma_AddDirect(list, packet, qwc);
        rdr->numGsQwords[half] += qwc;
        Skin_DrawPartsPlain(skin, positions, skin->texCoords, colors, skin->numParts);
    } else {
        Skin_DrawParts(skin, positions, skin->texCoords, colors, 0, skin->numParts1, GS_STATE_OPAQUE);
        if (skin->numParts2) {
            Skin_DrawParts(skin, positions, skin->texCoords, colors, skin->numParts1,
                           skin->numParts1 + skin->numParts2, GS_STATE_ADD);
        }
        if (skin->numParts3) {
            Skin_DrawParts(skin, positions, skin->texCoords, colors, skin->numParts1 + skin->numParts2,
                           skin->numParts1 + skin->numParts2 + skin->numParts3, GS_STATE_BLEND);
        }
    }
}

/* Draws the parts of a skin that need the ones behind them, from Alpha_Draw. */
void Skin_DrawTransparent(sSkin *skin, const sVec3Quad *positions, const u32 *colors) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sSkinSystem *skins = rdr->skins;
    sCamera *camera = rdr->camera;
    sVUSK *object;
    sMat44 *transform;

    object = &skins->objects[half][skins->numObjects[half]];
    skins->numObjects[half]++;
    object->scaleX = camera->lens.scaleX;
    object->scaleY = -camera->lens.scaleY;
    object->scaleZ = DEPTH_SCALE;
    // VU0 has moved the vertices already: this only leaves their depth for the division
    transform = &object->transform;
    MAT44_SET_ROW(transform, 0, 1.0f, 0.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(transform, 1, 0.0f, 1.0f, 0.0f, 0.0f);
    MAT44_SET_ROW(transform, 2, 0.0f, 0.0f, 0.0f, 1.0f);
    MAT44_SET_ROW(transform, 3, 0.0f, 0.0f, 1.0f, 0.0f);

    Dma_AddUnpackV4_32(&g_rdr.dmaList, skins->consts[half], sizeof(sVUConst) / sizeof(sVec4), VU_ADDR_CONST);
    Dma_AddMicrocode(&g_rdr.dmaList, Rdr_VUShapeProg, MODEL_BASE, MODEL_OFFSET);
    Dma_AddUnpackV4_32(&g_rdr.dmaList, object, sizeof(*object) / sizeof(sVec4), VU_ADDR_OBJECT);
    Skin_DrawParts(skin, positions, skin->texCoords, colors,
                   skin->numParts1 + skin->numParts2 + skin->numParts3,
                   skin->numParts1 + skin->numParts2 + skin->numParts3 + skin->numParts4,
                   GS_STATE_BLEND_NO_DEPTH);
}

/* Draws a skin alone, as the camera sees it from where it is, to a square texture that it fills: 64, 128 or
   256 pixels wide, by its size on the screen. */
void Skin_DrawToTexture(sSkin *skin, const sSkelPose *pose, const sSkel *skel) {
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

    Vec3_Copy(&center, &pose->pos[0]);
    Vec3_Subtract(&toCenter, &center, &g_camera->pos);
    distance = Vec3_GetLength(&toCenter);
    Vec3_NormalizeFast(&toCenter);
    Mat33_FromDirection(&cameraRot, &toCenter);
    cameraRot.m[1][0] = -cameraRot.m[1][0];             // up, as in GameCam_LookAtTarget()
    cameraRot.m[1][1] = -cameraRot.m[1][1];
    cameraRot.m[1][2] = -cameraRot.m[1][2];
    Camera_Project(&screenCenter, &center);
    height = screenCenter.y;
    Vec3_Scale(&edge, &cameraRot.rows[1], skin->radius);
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
    fov = 2.0f * atan2f(skin->radius, distance);
    Camera_SetSquareLens(&camera, 0.01f, FAR_AWAY, fov, fov, size);
    Camera_SetTransform(&camera, &cameraRot, &g_camera->pos);
    Camera_Use(&camera);
    Skin_Draw(skin, pose, skel);
    DrawTex_End();
    Camera_Use(previous);
}

/* Works out the colors of the vertices of a skin, if it is lit. With sRdr.lightInTurns the models take
   turns: one with SHAPE_FLAG_ODD is lit only in the odd frames, one with SHAPE_FLAG_EVEN in the even ones,
   and it keeps its colors in between. The body is the same in the three branches, as in the prototype. */
void Skin_Light(sSkin *skin, const sSkelPose *pose, const sSkel *skel) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sLights *lights = rdr->lights;
    u32 *colors;

    if (!(skin->flags & SHAPE_FLAG_LIT)) {
        return;
    }
    if (rdr->lightInTurns) {
        if (skin->flags & SHAPE_FLAG_ODD) {
            if (half || !skin->colors) {
                Rdr_LightSetSkin(pose, skel, skin->flags & SHAPE_FLAG_HIGHLIGHT);
                if (lights->numKeptColors + skin->numNormals > rdr->memSizes->numColors * 2) {
                    lights->numKeptColors = 0;
                }
                colors = &lights->vertexColors[0][lights->numKeptColors];
                Rdr_LightSkin(colors, skin->normals, skin->unk28[0], skin->unk20[0], skin->unk28[1],
                              skin->unk20[1]);
                lights->numKeptColors += skin->numNormals;
                skin->colors = colors;
                skin->flags |= SHAPE_FLAG_KEPT_COLORS;
            }
        } else if (skin->flags & SHAPE_FLAG_EVEN) {
            if (!half || !skin->colors) {
                Rdr_LightSetSkin(pose, skel, skin->flags & SHAPE_FLAG_HIGHLIGHT);
                if (lights->numKeptColors + skin->numNormals > rdr->memSizes->numColors * 2) {
                    lights->numKeptColors = 0;
                }
                colors = &lights->vertexColors[0][lights->numKeptColors];
                Rdr_LightSkin(colors, skin->normals, skin->unk28[0], skin->unk20[0], skin->unk28[1],
                              skin->unk20[1]);
                lights->numKeptColors += skin->numNormals;
                skin->colors = colors;
                skin->flags |= SHAPE_FLAG_KEPT_COLORS;
            }
        } else {
            Rdr_LightSetSkin(pose, skel, skin->flags & SHAPE_FLAG_HIGHLIGHT);
            if (lights->numKeptColors + skin->numNormals > rdr->memSizes->numColors * 2) {
                lights->numKeptColors = 0;
            }
            colors = &lights->vertexColors[0][lights->numKeptColors];
            Rdr_LightSkin(colors, skin->normals, skin->unk28[0], skin->unk20[0], skin->unk28[1],
                          skin->unk20[1]);
            lights->numKeptColors += skin->numNormals;
            skin->colors = colors;
            skin->flags |= SHAPE_FLAG_KEPT_COLORS;
        }
    } else {
        Rdr_LightSetSkin(pose, skel, skin->flags & SHAPE_FLAG_HIGHLIGHT);
        colors = &lights->vertexColors[half][lights->numColors];
        Rdr_LightSkin(colors, skin->normals, skin->unk28[0], skin->unk20[0], skin->unk28[1], skin->unk20[1]);
        lights->numColors += skin->numNormals;
        skin->colors = colors;
    }
}
