// strip.c -- sends strips of vertices to the microprograms of VU1
//
// Function names are invented unless noted. Those of the microprograms are of the prototype.
// The data of a strip goes to the next of three buffers in VU1 while the one before is drawn.

#include "common.h"
#include "dma.h"
#include "rdr.h"
#include "vu.h"

// Masks of the unpacks: two bits for each component, and 3 leaves it alone
#define MASK_XY             0xf0f0f0f0      // z and w have parts of the normals of the model: see sShape
#define MASK_XYZ            0xd0d0d0d0      // 1 in z: the row of the VIF, that Rdr_BeginFrame sets to 1
#define MASK_W              0x3f3f3f3f

/* Finds where the microprograms start. */
void Strip_Init(void) {
    sRdr *rdr = &g_rdr;

    rdr->programs.strips[0][0][0] = VU1_PROGRAM(Rdr_ShapeEntry1);
    rdr->programs.strips[0][0][1] = VU1_PROGRAM(Rdr_ShapeEntry2);
    rdr->programs.strips[0][0][2] = VU1_PROGRAM(Rdr_ShapeEntry3);
    rdr->programs.strips[1][0][0] = VU1_PROGRAM(Rdr_ShapeEntry1Cont);
    rdr->programs.strips[1][0][1] = VU1_PROGRAM(Rdr_ShapeEntry2Cont);
    rdr->programs.strips[1][0][2] = VU1_PROGRAM(Rdr_ShapeEntry3Cont);
    rdr->programs.strips[0][1][0] = VU1_PROGRAM(Rdr_ShapeNBFEntry1);
    rdr->programs.strips[0][1][1] = VU1_PROGRAM(Rdr_ShapeNBFEntry2);
    rdr->programs.strips[0][1][2] = VU1_PROGRAM(Rdr_ShapeNBFEntry3);
    rdr->programs.strips[1][1][0] = VU1_PROGRAM(Rdr_ShapeNBFEntry1Cont);
    rdr->programs.strips[1][1][1] = VU1_PROGRAM(Rdr_ShapeNBFEntry2Cont);
    rdr->programs.strips[1][1][2] = VU1_PROGRAM(Rdr_ShapeNBFEntry3Cont);
    rdr->programs.single[0] = VU1_PROGRAM(Rdr_Shape9CEntry1);
    rdr->programs.single[1] = VU1_PROGRAM(Rdr_Shape9CEntry2);
    rdr->programs.single[2] = VU1_PROGRAM(Rdr_Shape9CEntry3);
    rdr->skinPrograms.strips[0][0][0] = VU1_PROGRAM(Rdr_SkinEntry1);
    rdr->skinPrograms.strips[0][0][1] = VU1_PROGRAM(Rdr_SkinEntry2);
    rdr->skinPrograms.strips[0][0][2] = VU1_PROGRAM(Rdr_SkinEntry3);
    rdr->skinPrograms.strips[1][0][0] = VU1_PROGRAM(Rdr_SkinEntry1Cont);
    rdr->skinPrograms.strips[1][0][1] = VU1_PROGRAM(Rdr_SkinEntry2Cont);
    rdr->skinPrograms.strips[1][0][2] = VU1_PROGRAM(Rdr_SkinEntry3Cont);
    rdr->skinPrograms.strips[0][1][0] = VU1_PROGRAM(Rdr_SkinNBFEntry1);
    rdr->skinPrograms.strips[0][1][1] = VU1_PROGRAM(Rdr_SkinNBFEntry2);
    rdr->skinPrograms.strips[0][1][2] = VU1_PROGRAM(Rdr_SkinNBFEntry3);
    rdr->skinPrograms.strips[1][1][0] = VU1_PROGRAM(Rdr_SkinNBFEntry1Cont);
    rdr->skinPrograms.strips[1][1][1] = VU1_PROGRAM(Rdr_SkinNBFEntry2Cont);
    rdr->skinPrograms.strips[1][1][2] = VU1_PROGRAM(Rdr_SkinNBFEntry3Cont);
    rdr->skinPrograms.single[0] = VU1_PROGRAM(Rdr_Skin9CEntry1);
    rdr->skinPrograms.single[1] = VU1_PROGRAM(Rdr_Skin9CEntry2);
    rdr->skinPrograms.single[2] = VU1_PROGRAM(Rdr_Skin9CEntry3);
    rdr->shadowPrograms[0][0][0] = VU1_PROGRAM(Rdr_ShadowEntry1);
    rdr->shadowPrograms[0][0][1] = VU1_PROGRAM(Rdr_ShadowEntry2);
    rdr->shadowPrograms[0][0][2] = VU1_PROGRAM(Rdr_ShadowEntry3);
    rdr->shadowPrograms[1][0][0] = VU1_PROGRAM(Rdr_ShadowEntry1Cont);
    rdr->shadowPrograms[1][0][1] = VU1_PROGRAM(Rdr_ShadowEntry2Cont);
    rdr->shadowPrograms[1][0][2] = VU1_PROGRAM(Rdr_ShadowEntry3Cont);
}

/* Draws the strips of a part of a model as one: pADC marks the first two vertices of each, which draw
   nothing. For a model that needs no cut. Never called, because sRdr.no9CShp is always set.
   (prototype name) */
void Rdr_UnpkShape9C(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                     const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                     u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program = rdr->programs.single[buffer];

    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, pGifTag, 1, address);
    Dma_AddMask(&rdr->dmaList, MASK_XYZ);
    Dma_AddUnpackV4_32Stride3Masked(&rdr->dmaList, texCoords, numVertices, address + 1);
    Dma_AddUnpackV4_8Stride3(&rdr->dmaList, colors, ALIGN_COLORS(numVertices), address + 2);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, positions, numVertices, address + 3);
    Dma_AddMask(&rdr->dmaList, MASK_W);
    Dma_AddUnpackS_8Stride3Masked(&rdr->dmaList, pADC, numVertices, address + 3);
    if (!again) {
        Dma_AddItopStart(&rdr->dmaList, (numVertices - 1) * 3, program);
    } else {
        Dma_AddItopContinue(&rdr->dmaList, (numVertices - 1) * 3);
    }
}

/* Draws strips of a model without bones, both sides of each triangle. (prototype name) */
void Rdr_UnpkShapeNBF(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                      const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                      u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program;

    if (again) {
        program = rdr->programs.strips[1][1][buffer];
    } else {
        program = rdr->programs.strips[0][1][buffer];
    }
    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, strips, numStrips, address);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, positions, numVertices, address + numStrips + 1);
    Dma_AddUnpackV4_8Stride3(&rdr->dmaList, colors, ALIGN_COLORS(numVertices), address + numStrips + 2);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws the strips of Rdr_UnpkShapeNBF() again with other texture coordinates. (prototype name) */
void Rdr_UnpkShapeNBF_UVs(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                          const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                          u32 again) {
    sRdr *rdr = &g_rdr;
    int buffer = rdr->buffer - 1;
    u32 address;
    u32 program;

    if (buffer < 0) {
        buffer = RDR_BUFFERS - 1;
    }
    address = rdr->bufferAddresses[buffer];
    if (again) {
        program = rdr->programs.strips[1][1][buffer];
    } else {
        program = rdr->programs.strips[0][1][buffer];
    }
    Dma_AddMask(&rdr->dmaList, MASK_XY);
    Dma_AddUnpackV4_32Stride3Masked(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws the strips of Rdr_UnpkShape() again with other texture coordinates. (prototype name) */
void Rdr_UnpkShape_UVs(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                       const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                       u32 again) {
    sRdr *rdr = &g_rdr;
    int buffer = rdr->buffer - 1;
    u32 address;
    u32 program;

    if (buffer < 0) {
        buffer = RDR_BUFFERS - 1;
    }
    address = rdr->bufferAddresses[buffer];
    if (again) {
        program = rdr->programs.strips[1][0][buffer];
    } else {
        program = rdr->programs.strips[0][0][buffer];
    }
    Dma_AddMask(&rdr->dmaList, MASK_XY);
    Dma_AddUnpackV4_32Stride3Masked(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws strips of a model without bones, but not the triangles that the camera sees from behind: it finds
   them by the normals in `texCoords` and `positions`. (prototype name) */
void Rdr_UnpkShape(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                   const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices, u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program;

    if (again) {
        program = rdr->programs.strips[1][0][buffer];
    } else {
        program = rdr->programs.strips[0][0][buffer];
    }
    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, strips, numStrips, address);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, positions, numVertices, address + numStrips + 1);
    Dma_AddUnpackV4_8Stride3(&rdr->dmaList, colors, ALIGN_COLORS(numVertices), address + numStrips + 2);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws the strips of a part of a skin as one: pADC marks the first two vertices of each, which draw nothing.
   For a skin that needs no cut. (prototype name) */
void Rdr_UnpkSkin9C(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                    const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                    u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program = rdr->skinPrograms.single[buffer];

    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, pGifTag, 1, address);
    Dma_AddMask(&rdr->dmaList, MASK_XYZ);
    Dma_AddUnpackV4_32Stride3Masked(&rdr->dmaList, texCoords, numVertices, address + 1);
    Dma_AddUnpackV4_8Stride3(&rdr->dmaList, colors, ALIGN_COLORS(numVertices), address + 2);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, positions, numVertices, address + 3);
    Dma_AddMask(&rdr->dmaList, MASK_W);
    Dma_AddUnpackS_8Stride3Masked(&rdr->dmaList, pADC, numVertices, address + 3);
    if (!again) {
        Dma_AddItopStart(&rdr->dmaList, (numVertices - 1) * 3, program);
    } else {
        Dma_AddItopContinue(&rdr->dmaList, (numVertices - 1) * 3);
    }
}

/* Draws the strips of a skin. (prototype name) */
void Rdr_UnpkSkinNBF(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                     const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                     u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program;

    if (again) {
        program = rdr->skinPrograms.strips[1][1][buffer];
    } else {
        program = rdr->skinPrograms.strips[0][1][buffer];
    }
    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, strips, numStrips, address);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, positions, numVertices, address + numStrips + 1);
    Dma_AddUnpackV4_8Stride3(&rdr->dmaList, colors, ALIGN_COLORS(numVertices), address + numStrips + 2);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws the strips of a skin as Rdr_UnpkSkinNBF, with copies of its microprograms that do the same. Never
   called. (prototype name) */
void Rdr_UnpkSkin(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                  const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices, u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program;

    if (again) {
        program = rdr->skinPrograms.strips[1][0][buffer];
    } else {
        program = rdr->skinPrograms.strips[0][0][buffer];
    }
    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, strips, numStrips, address);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddUnpackV4_32Stride3(&rdr->dmaList, positions, numVertices, address + numStrips + 1);
    Dma_AddUnpackV4_8Stride3(&rdr->dmaList, colors, ALIGN_COLORS(numVertices), address + numStrips + 2);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws the strips of a skin again with other texture coordinates. (prototype name) */
void Rdr_UnpkSkinNBF_UVs(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                         const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                         u32 again) {
    sRdr *rdr = &g_rdr;
    int buffer = rdr->buffer - 1;
    u32 address;
    u32 program;

    if (buffer < 0) {
        buffer = RDR_BUFFERS - 1;
    }
    address = rdr->bufferAddresses[buffer];
    if (again) {
        program = rdr->skinPrograms.strips[1][1][buffer];
    } else {
        program = rdr->skinPrograms.strips[0][1][buffer];
    }
    Dma_AddMask(&rdr->dmaList, MASK_XY);
    Dma_AddUnpackV4_32Stride3Masked(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws the strips of Rdr_UnpkSkin() again with other texture coordinates. Never called. (prototype name) */
void Rdr_UnpkSkin_UVs(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                      const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                      u32 again) {
    sRdr *rdr = &g_rdr;
    int buffer = rdr->buffer - 1;
    u32 address;
    u32 program;

    if (buffer < 0) {
        buffer = RDR_BUFFERS - 1;
    }
    address = rdr->bufferAddresses[buffer];
    if (again) {
        program = rdr->skinPrograms.strips[1][0][buffer];
    } else {
        program = rdr->skinPrograms.strips[0][0][buffer];
    }
    Dma_AddMask(&rdr->dmaList, MASK_XY);
    Dma_AddUnpackV4_32Stride3Masked(&rdr->dmaList, texCoords, numVertices, address + numStrips);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}

/* Draws strips of which only the places are known. (prototype name) */
void Rdr_UnpkShadow(const sVec4 *pGifTag, const void *strips, const sVec4 *texCoords, const u32 *colors,
                    const sVec3Quad *positions, const u8 *pADC, u32 numStrips, u32 numVertices,
                    u32 again) {
    sRdr *rdr = &g_rdr;
    u32 buffer = rdr->buffer;
    u32 address = rdr->bufferAddresses[buffer];
    u32 program;

    if (again) {
        program = rdr->shadowPrograms[1][0][buffer];
    } else {
        program = rdr->shadowPrograms[0][0][buffer];
    }
    rdr->buffer = (buffer + 1) % RDR_BUFFERS;
    Dma_AddUnpackV4_32(&rdr->dmaList, strips, numStrips, address);
    Dma_AddUnpackV4_32(&rdr->dmaList, positions, numVertices, address + numStrips);
    Dma_AddItopStart(&rdr->dmaList, numStrips, program);
}
