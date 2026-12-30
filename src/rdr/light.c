// light.c -- the lights of the models, and the colors that they give to the vertices
//
// Names are invented unless noted.

#include "camera.h"
#include "common.h"
#include "light.h"
#include "origasm.h"
#include "rdr.h"
#include "spr.h"
#include "vu.h"
#include "vu0.h"
#include "vu0asm.h"

#define MAX_ALPHA           127.0f

// The scratchpad while VU0 gets the matrices of the bones
typedef struct {
    u8      unk0[0x2FE0];
    sDmaTag chain[2];
    sMat44  bones[SKEL_MAX_BONES];
} sLightScratch;

#define SCRATCH             ((sLightScratch *)SCRATCHPAD)

sLights g_lights;
// The color of the highlight of the normals that have none
sVec4 gZeroSpecColour;
// What vi15 has for the microcode: do the normals have a highlight?
int g_lightPassShiny = 0;
int g_lightPassDull = 1;

// In assembly, below
void Rdr_LightProc(void *normals, int num);
void Rdr_LightProcSkin1Bone(void *normals, int num);
void Rdr_LightProcSkin2Bone(void *normals, int num);

/* Clears the lights, but for the color of the highlight and of what no light reaches. (prototype name) */
void Rdr_LightInit(void) {
    sRdr *rdr = &g_rdr;
    sLights *lights = &g_lights;

    rdr->lights = lights;
    lights->specOn = FALSE;
    memset(lights->colors, 0, sizeof(lights->colors));
    memset(lights->directions, 0, sizeof(lights->directions));
    lights->colors[LIGHT_AMBIENT].x = 38.0f;
    lights->colors[LIGHT_AMBIENT].y = 35.0f;
    lights->colors[LIGHT_AMBIENT].z = 30.0f;
    lights->colors[LIGHT_HALFWAY].x = 128.0f;
    lights->colors[LIGHT_HALFWAY].y = 128.0f;
    lights->colors[LIGHT_HALFWAY].z = 128.0f;
    lights->numColors = 0;
    lights->vertexColors[0] = NULL;
    lights->vertexColors[1] = NULL;
    lights->numKeptColors = 0;
    lights->rgbIdxLast = 0;
    Vec4_Set(&gZeroSpecColour, 0.0f, 0.0f, 0.0f, 0.0f);
}

/* Throws away the colors of the frame before the last. (prototype name) */
void Rdr_LightStartFrame(void) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;

    lights->rgbIdxLast = lights->numKeptColors;
    lights->numColors = 0;
}

/* Sets a light. (prototype name) */
void Rdr_LightSet(int light, const sVec3 *direction, u8 red, u8 green, u8 blue) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;

    Vec3_Copy(&lights->directions[light], direction);
    lights->colors[light].x = red;
    lights->colors[light].y = green;
    lights->colors[light].z = blue;
}

/* Sets the color of what no light reaches. Never called. (prototype name) */
void Rdr_SetGlobalAmbCol(f32 red, f32 green, f32 blue) {
    g_rdr.lights->colors[LIGHT_AMBIENT].x = red;
    g_rdr.lights->colors[LIGHT_AMBIENT].y = green;
    g_rdr.lights->colors[LIGHT_AMBIENT].z = blue;
}

/* Turns the lights to the space of a model, with a highlight or without one. (prototype name) */
void Rdr_LightSetShape(const sMat33 *rot, const sVec3 *pos, int highlight) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;
    sVec3 light0;
    sVec3 light1;
    sVec3 light2;
    sVec3 light3;
    sVec3Quad *matrixColors;

    lights->specOn = highlight;
    matrixColors = lights->matrixColors;
    Vec3_MulMatTransposed(&light0, &lights->directions[0], rot);
    Vec3_MulMatTransposed(&light1, &lights->directions[1], rot);
    if (highlight) {
        sVec3 halfway;
        sVec3 toCamera;

        Vec3_Subtract(&toCamera, &g_camera->pos, pos);
        Vec3_NormalizeFast(&toCamera);
        Vec3_Add(&halfway, &toCamera, &lights->directions[0]);
        Vec3_NormalizeFast(&halfway);
        Rdr_LightSet(LIGHT_HALFWAY, &halfway, lights->colors[LIGHT_HALFWAY].x,
                     lights->colors[LIGHT_HALFWAY].y, lights->colors[LIGHT_HALFWAY].z);
        Vec3_MulMatTransposed(&light2, &lights->directions[LIGHT_HALFWAY], rot);
    } else {
        Rdr_LightSet(LIGHT_HALFWAY, &g_vec3Zero, lights->colors[LIGHT_HALFWAY].x,
                     lights->colors[LIGHT_HALFWAY].y, lights->colors[LIGHT_HALFWAY].z);
    }
    Vec3_MulMatTransposed(&light3, &lights->directions[LIGHT_AMBIENT], rot);
    // BUG: without `highlight`, `light2` has no value here: what the stack holds goes to the matrix.
    MAT44_SET_ROW(&lights->matrix, 0, light0.x, light1.x, light2.x, light3.x);
    MAT44_SET_ROW(&lights->matrix, 1, light0.y, light1.y, light2.y, light3.y);
    MAT44_SET_ROW(&lights->matrix, 2, light0.z, light1.z, light2.z, light3.z);
    Vec3_Copy(&matrixColors[0].xyz, &lights->colors[0]);
    Vec3_Copy(&matrixColors[1].xyz, &lights->colors[1]);
    Vec3_Copy(&matrixColors[2].xyz, &lights->colors[LIGHT_HALFWAY]);
    Vec3_Copy(&matrixColors[3].xyz, &lights->colors[LIGHT_AMBIENT]);
    matrixColors[0].w = 0.0f;
    matrixColors[1].w = 0.0f;
    matrixColors[2].w = 0.0f;
    matrixColors[3].w = MAX_ALPHA;
}

/* Finds the direction of the highlight of a model. (prototype name) */
void Rdr_LightGetShapeSpec(const sMat33 *rot, const sVec3 *pos, sVec3 *out) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;
    sVec3 toCamera;

    Vec3_Subtract(&toCamera, &g_camera->pos, pos);
    Vec3_NormalizeFast(&toCamera);
    Vec3_Add(out, &toCamera, &lights->directions[0]);
    Vec3_NormalizeFast(out);
}

/*
 * Finds the colors of the normals of a model. Those that come first have a highlight, and the others do not.
 * (prototype name)
 */
void Rdr_Light(u32 *colors, const sVec3Quad *normals, u32 numShiny, u32 numDull) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;

    Vu0_LoadMicrocode(Rdr_VU0Mpg);
    VU0_LIGHT_BEGIN(&lights->matrix, lights->matrixColors, g_lightPassShiny);
    if (numShiny) {
        Vu0_Transform(colors, normals, numShiny, 2, Rdr_LightProc);
    }
    VU0_LIGHT_SET_HIGHLIGHT(&gZeroSpecColour, g_lightPassDull);
    if (numDull) {
        Vu0_Transform(colors + numShiny, normals + numShiny, numDull, 2, Rdr_LightProc);
    }
}

// The functions in assembly, as the ones of camera.c: `addi`, copies with `addiu`, and one half of a block
// stored while VU0 works on the other. They turn normals into colors, eight in each turn.
//
// $4: the normals, which move on ahead of the stores; $5: how many are left; $8: where the colors go.

#define LOAD_FIRST_4 \
    "lqc2 vf11,0x00($4)\n" \
    "lqc2 vf12,0x10($4)\n" \
    "lqc2 vf13,0x20($4)\n" \
    "lqc2 vf14,0x30($4)\n"

#define LOAD_SECOND_4 \
    "lqc2 vf21,0x40($4)\n" \
    "lqc2 vf22,0x50($4)\n" \
    "lqc2 vf23,0x60($4)\n" \
    "lqc2 vf24,0x70($4)\n"

// A color: the low byte of each of the four words of a register
#define STORE_COLOR(reg, offset) \
    "qmfc2 $9," reg "\n" \
    "ppacb $9,$0,$9\n" \
    "ppacb $9,$0,$9\n" \
    "sw $9," offset "($8)\n"

#define STORE_FIRST_4 \
    STORE_COLOR("vf11", "0x00") \
    STORE_COLOR("vf12", "0x04") \
    STORE_COLOR("vf13", "0x08") \
    STORE_COLOR("vf14", "0x0C")

#define STORE_SECOND_4 \
    STORE_COLOR("vf21", "0x10") \
    STORE_COLOR("vf22", "0x14") \
    STORE_COLOR("vf23", "0x18") \
    STORE_COLOR("vf24", "0x1C")

// A byte of the normals, the address in VU0 of the matrix of a bone, goes to an integer register
#define LOAD_BONE(offset, reg) \
    "lbu $10," offset "($4)\n" \
    "ctc2 $10," reg "\n"

#define LOAD_FIRST_4_BONES \
    LOAD_BONE("0x00", "vi1") \
    LOAD_BONE("0x10", "vi2") \
    LOAD_BONE("0x20", "vi3") \
    LOAD_BONE("0x30", "vi4")

#define LOAD_SECOND_4_BONES \
    LOAD_BONE("0x40", "vi8") \
    LOAD_BONE("0x50", "vi9") \
    LOAD_BONE("0x60", "vi10") \
    LOAD_BONE("0x70", "vi11")

// With two bones for each normal. The first bone of the first normal goes another way: its matrix is loaded
// from SCRATCH->bones, at $11

#define LOAD_FIRST_4_BONE_PAIRS \
    LOAD_BONE("0x04", "vi1") \
    LOAD_BONE("0x10", "vi2") \
    LOAD_BONE("0x14", "vi3") \
    LOAD_BONE("0x20", "vi4") \
    LOAD_BONE("0x24", "vi5") \
    LOAD_BONE("0x30", "vi6") \
    LOAD_BONE("0x34", "vi7")

#define LOAD_SECOND_4_BONE_PAIRS \
    LOAD_BONE("0x44", "vi8") \
    LOAD_BONE("0x50", "vi9") \
    LOAD_BONE("0x54", "vi10") \
    LOAD_BONE("0x60", "vi11") \
    LOAD_BONE("0x64", "vi12") \
    LOAD_BONE("0x70", "vi13") \
    LOAD_BONE("0x74", "vi14")

#define LOAD_FIRST_MATRIX \
    "lqc2 vf1,0x00($10)\n" \
    "lqc2 vf2,0x10($10)\n" \
    "lqc2 vf3,0x20($10)\n"

#define LOAD_SECOND_MATRIX \
    "lqc2 vf4,0x00($10)\n" \
    "lqc2 vf5,0x10($10)\n" \
    "lqc2 vf6,0x20($10)\n"

// $10: the address of the matrix that a byte of the normals names, in units of 16 bytes. Past 0xFC0 ($12), it
// goes back to the start: what is left of the index after 0xFC0
#define FIND_MATRIX(offset) \
    "lbu $10," offset "($4)\n" \
    "sll $10,$10,4\n" \
    "ble $10,$12,2f\n" \
    "add $10,$10,$11\n" \
    "sub $10,$10,$12\n" \
    "2:\n"

// ORIGINAL-ASM: Rdr_LightProc
// The colors of the normals of a model, for Rdr_Light. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_LightProc")
    "addiu $8,$4,0\n"
    "lqc2 vf10,0x00($4)\n"
    "lqc2 vf11,0x10($4)\n"
    "lqc2 vf12,0x20($4)\n"
    "lqc2 vf13,0x30($4)\n"
    "vcallms 0x20\n"
    "1:\n"
    "lqc2 vf20,0x40($4)\n"
    "lqc2 vf21,0x50($4)\n"
    "lqc2 vf22,0x60($4)\n"
    "lqc2 vf23,0x70($4)\n"
    "addiu $4,$4,0x80\n"
    "vcallms 0x1E0\n"
    STORE_COLOR("vf10", "0x00")
    STORE_COLOR("vf11", "0x04")
    STORE_COLOR("vf12", "0x08")
    STORE_COLOR("vf13", "0x0C")
    "lqc2 vf10,0x00($4)\n"
    "lqc2 vf11,0x10($4)\n"
    "lqc2 vf12,0x20($4)\n"
    "lqc2 vf13,0x30($4)\n"
    "vcallms 0x20\n"
    "addi $5,$5,-8\n"
    STORE_COLOR("vf20", "0x10")
    STORE_COLOR("vf21", "0x14")
    STORE_COLOR("vf22", "0x18")
    STORE_COLOR("vf23", "0x1C")
    "bgtz $5,1b\n"
    "addiu $8,$8,0x20\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

/* As Rdr_LightSetShape, for a model with bones. (prototype name) */
void Rdr_LightSetSkin(const sSkelPose *pose, const sSkel *skel, int highlight) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;
    sVec3 light0;
    sVec3 light1;
    sVec3 light2;
    sVec3 light3;
    sVec3Quad *matrixColors;
    sMat44 *mat;
    const sMat33 *rot;
    u32 i;

    lights->specOn = highlight;
    if (highlight) {
        sVec3 halfway;
        sVec3 toCamera;

        Vec3_Subtract(&toCamera, &g_camera->pos, &pose->pos[0]);
        Vec3_NormalizeFast(&toCamera);
        Vec3_Add(&halfway, &toCamera, &lights->directions[0]);
        Vec3_NormalizeFast(&halfway);
        Rdr_LightSet(LIGHT_HALFWAY, &halfway, lights->colors[LIGHT_HALFWAY].x,
                     lights->colors[LIGHT_HALFWAY].y, lights->colors[LIGHT_HALFWAY].z);
    } else {
        Rdr_LightSet(LIGHT_HALFWAY, &g_vec3Zero, lights->colors[LIGHT_HALFWAY].x,
                     lights->colors[LIGHT_HALFWAY].y, lights->colors[LIGHT_HALFWAY].z);
    }
    for (i = 0; i < pose->numBones; i++) {
        rot = &pose->rot[i];
        Vec3_MulMatTransposed(&light0, &lights->directions[0], rot);
        Vec3_MulMatTransposed(&light1, &lights->directions[1], rot);
        Vec3_MulMatTransposed(&light2, &lights->directions[LIGHT_HALFWAY], rot);
        Vec3_MulMatTransposed(&light3, &lights->directions[LIGHT_AMBIENT], rot);
        mat = &SCRATCH->bones[i];
        MAT44_SET_ROW(mat, 0, light0.x, light1.x, light2.x, light3.x);
        MAT44_SET_ROW(mat, 1, light0.y, light1.y, light2.y, light3.y);
        MAT44_SET_ROW(mat, 2, light0.z, light1.z, light2.z, light3.z);
    }
    if (pose->numBones < 4) {
        Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
    } else {
        Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
    }
    Vu0_SetEnd(&SCRATCH->chain[1]);
    Vu0_SendChain(SCRATCH->chain);
    matrixColors = lights->matrixColors;
    Vec3_Copy(&matrixColors[0].xyz, &lights->colors[0]);
    Vec3_Copy(&matrixColors[1].xyz, &lights->colors[1]);
    Vec3_Copy(&matrixColors[2].xyz, &lights->colors[LIGHT_HALFWAY]);
    Vec3_Copy(&matrixColors[3].xyz, &lights->colors[LIGHT_AMBIENT]);
    matrixColors[0].w = 0.0f;
    matrixColors[1].w = 0.0f;
    matrixColors[2].w = 0.0f;
    matrixColors[3].w = MAX_ALPHA;
}

/* Finds the direction of the highlight of a model with bones. (prototype name) */
void Rdr_LightGetSkinSpec(const sSkelPose *pose, sVec3 *out) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;
    sVec3 toCamera;

    Vec3_Subtract(&toCamera, &g_camera->pos, &pose->pos[0]);
    Vec3_NormalizeFast(&toCamera);
    Vec3_Add(out, &toCamera, &lights->directions[0]);
    Vec3_NormalizeFast(out);
}

/* Finds the colors of the normals of a model with bones: first those with one bone, and then those with two.
   Of each kind, those that come first have a highlight, and the others do not. (prototype name) */
void Rdr_LightSkin(u32 *colors, const sVec3Quad *normals, u32 numShiny, u32 numDull, u32 numShinyPairs,
                   u32 numDullPairs) {
    sRdr *rdr = &g_rdr;
    sLights *lights = rdr->lights;

    Vu0_LoadMicrocode(Rdr_VU0MpgSkinLight);
    VU0_LIGHT_BEGIN_BONES(&lights->matrix, lights->matrixColors, g_lightPassShiny);
    if (numShiny) {
        Vu0_Transform(colors, normals, numShiny, 2, Rdr_LightProcSkin1Bone);
    }
    if (numShinyPairs) {
        Vu0_Transform(colors + numDull + numShiny, normals + numDull + numShiny, numShinyPairs, 2,
                      Rdr_LightProcSkin2Bone);
    }
    VU0_LIGHT_SET_HIGHLIGHT_BONES(&gZeroSpecColour, g_lightPassDull);
    if (numDull) {
        Vu0_Transform(colors + numShiny, normals + numShiny, numDull, 2, Rdr_LightProcSkin1Bone);
    }
    if (numDullPairs) {
        Vu0_Transform(colors + numDull + numShiny + numShinyPairs,
                      normals + numDull + numShiny + numShinyPairs, numDullPairs, 2, Rdr_LightProcSkin2Bone);
    }
}

// ORIGINAL-ASM: Rdr_LightProcSkin1Bone
// The colors of the normals of a model with bones, for Rdr_LightSkin: each normal has the index of one. $11
// and $12 are not used. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_LightProcSkin1Bone")
    "li $12,0xFC0\n"
    "li $11,0x70003000\n"
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x10\n"
    "1:\n"
    LOAD_SECOND_4
    LOAD_SECOND_4_BONES
    "addiu $4,$4,0x80\n"
    "vcallms 0x1F0\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x10\n"
    "addi $5,$5,-8\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x20\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: Rdr_LightProcSkin2Bone
// The colors of the normals of a model with bones, for Rdr_LightSkin: each normal has the indices of two. The
// first matrix of all is found without the test of FIND_MATRIX. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_LightProcSkin2Bone")
    "li $12,0xFC0\n"
    "li $11,0x70003000\n"
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    "lbu $10,0x00($4)\n"
    "sll $10,$10,4\n"
    "add $10,$10,$11\n"
    LOAD_FIRST_MATRIX
    LOAD_FIRST_4_BONE_PAIRS
    "vcallms 0x3D0\n"
    "1:\n"
    LOAD_SECOND_4
    FIND_MATRIX("0x40")
    LOAD_SECOND_MATRIX
    LOAD_SECOND_4_BONE_PAIRS
    "addiu $4,$4,0x80\n"
    "vcallms 0x658\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    FIND_MATRIX("0x00")
    LOAD_FIRST_MATRIX
    LOAD_FIRST_4_BONE_PAIRS
    "vcallms 0x3D0\n"
    "addi $5,$5,-8\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x20\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);
