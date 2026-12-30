// texman.c -- the texture manager: sends textures to the memory of the GS when they are used
//
// The prefix is from the allocation tag "TexMan GifTag Buffers"; the rest of the names is invented unless
// noted.

#include "common.h"
#include "texture.h"
#include "dma.h"
#include "mem.h"
#include "rdr.h"
#include "res.h"
#include "sdk/libgraph.h"

#define TEXMAN_PACKETS_SIZE 192000          // bytes, for one frame

#define TEXTURE_DATA(texture)   ((u8 *)((texture) + 1))

// A tag whose data, GS packets, goes through VIF1; `qwc` and `addr` are left to set
#define TAG_DIRECT(tag, kind, size) { \
    (tag)->id = (kind); \
    (tag)->vif[0].cmd = VIF_NOP; \
    (tag)->vif[1].cmd = VIF_DIRECT; \
    (tag)->vif[1].immediate = (size); \
}

sTexMan gRdrTexMan;

void TexMan_Upload(sDmaList *list, sRdrTexture *texture);

// Prototype name
typedef struct {
    u64         *pFixup;                    // (prototype name)
    u64          tex0;
    sRdrTexture *texture;
} sRdrTexFix;

/* Allocates the packets and gives the manager its part of the memory of the GS. */
void TexMan_Init(void) {
    sTexMan *texMan = &gRdrTexMan;

    texMan->packets[0] = Mem_Malloc(TEXMAN_PACKETS_SIZE, "TexMan GifTag Buffers");
    texMan->packets[1] = Mem_Malloc(TEXMAN_PACKETS_SIZE, "TexMan GifTag Buffers");
    texMan->start = TEXMAN_START;
    texMan->address = TEXMAN_START;
    texMan->end = TEXMAN_END;
    texMan->loadCount = 1;
    texMan->clamp = FALSE;
}

/* Does nothing. */
void TexMan_Term(void) {
}

/* Starts again at the beginning of the memory and of the packets. */
void TexMan_BeginFrame(u32 frame) {
    sTexMan *texMan = &gRdrTexMan;

    texMan->loadCount++;
    texMan->address = texMan->start;
    texMan->packet = texMan->packets[frame & 1];
}

/* Forgets what is in the memory. */
void TexMan_EndFrame(void) {
    sTexMan *texMan = &gRdrTexMan;

    texMan->loadCount++;
}

/* Changes the memory that textures may use. */
void TexMan_SetMemory(u32 start, u32 end) {
    sTexMan *texMan = &gRdrTexMan;

    texMan->loadCount++;
    texMan->start = start;
    texMan->end = end;
    texMan->address = start;
}

void TexMan_SetClamp(int clamp) {
    gRdrTexMan.clamp = clamp;
}

/* Adds the packet that selects a texture. */
static void TexMan_Select(const sRdrTexture *texture) {
    sTexMan *texMan = &gRdrTexMan;
    sRdr *rdr = &g_rdr;
    sDmaList *list = &rdr->dmaList;
    u32 qwc;

    if (texMan->clamp) {
        qwc = Rdr_GifTexClamp(texMan->packet->data, texture);
    } else {
        qwc = Rdr_GifTex(texMan->packet->data, texture);
    }
    Dma_AddFlushDirect(list, texMan->packet, qwc);
    texMan->packet += qwc;
}

/* Selects a texture, after sending it if it is not in the memory of the GS. (prototype name) */
void Rdr_TexSetCurrent(sRdrTexture *texture) {
    sRdr *rdr;
    sTexMan *texMan;

    // An animated texture stands for the one that it is now
    if (texture->flags & TEXTURE_FLAG_ANIMATED) {
        const sTexAnim *anim = (const sTexAnim *)texture;
        const sTexFrame *frame = anim->frames;
        u32 time = (g_rdr.textureTime + anim->start) % anim->length;

        while (frame->end < time) {
            frame++;
        }
        texture = frame->texture;
    }
    texMan = &gRdrTexMan;
    rdr = &g_rdr;
    if (texMan->address + (texture->size << TEXTURE_SIZE_SHIFT) > texMan->end) {
        texMan->address = texMan->start;
        texMan->loadCount++;
    }
    TexMan_Upload(&rdr->dmaList, texture);
    TexMan_Select(texture);
}

/*
 * Builds a chain that sends a texture to the memory of the GS, and returns its size in quadwords. An older
 * version of TexMan_Upload. Never called.
 */
u32 Tex_BuildUpload(sRdrTexture *texture, sDmaTag *tag) {
    u32 format;
    u32 bitsPerPixel;
    u32 pageWidth;
    u32 pageHeight;
    u32 firstBlock;
    u32 pieceSize;
    u32 size;
    u32 column;
    u32 row;
    const u8 *data;
    u32 paletteBlock;
    u32 page;                               // of a piece of the texture
    u32 offset;                             // the quarter of that page it is in, then its first block there
    u32 qwc;
    sDmaTag *start = tag;
    sTexMan *texMan = &gRdrTexMan;

    texture->loadCount = texMan->loadCount;
    format = texture->format;
    switch (format) {
        case SCE_GS_PSMCT32:
            bitsPerPixel = 32;
            pageWidth = 64;
            pageHeight = 32;
            break;
        case SCE_GS_PSMCT16:
            bitsPerPixel = 16;
            pageWidth = 64;
            pageHeight = 64;
            break;
        case SCE_GS_PSMT8:
            bitsPerPixel = 8;
            pageWidth = 128;
            pageHeight = 64;
            break;
        case SCE_GS_PSMT4:
            bitsPerPixel = 4;
            pageWidth = 128;
            pageHeight = 128;
            break;
        default:
            bitsPerPixel = -1;
            pageWidth = 0;
            pageHeight = 0;
            break;
    }
    pieceSize = texture->pieceWidth * texture->pieceHeight * bitsPerPixel >> 3;
    size = texture->size;
    firstBlock = texMan->address >> 8;
    texMan->address += size << TEXTURE_SIZE_SHIFT;

    if (bitsPerPixel <= 8) {
        if (texture->width >= pageWidth && texture->height >= pageHeight) {
            paletteBlock = firstBlock + (size - 1) * 32;
        } else {
            if (bitsPerPixel == 8) {
                paletteBlock = firstBlock + 28;
            } else {
                paletteBlock = firstBlock + 31;
            }
        }
        texture->paletteAddress = paletteBlock << 8;
        if (bitsPerPixel == 8) {
            qwc = Rdr_GifUploadTexPath3((u64 *)(tag + 1), 0, SCE_GS_PSMCT32, texture->paletteAddress,
                                        16, 16, 1, 64);
            tag->id = DMA_ID_CNT;
            tag->qwc = qwc;
            tag += qwc + 1;
            tag->id = DMA_ID_REF;
            tag->addr = texture->palette;
            tag->qwc = 64;
            tag++;
        } else {
            qwc = Rdr_GifUploadTexPath3((u64 *)(tag + 1), 0, SCE_GS_PSMCT32, texture->paletteAddress,
                                        8, 2, 1, 4);
            tag->id = DMA_ID_CNT;
            tag->qwc = qwc;
            tag += qwc + 1;
            tag->id = DMA_ID_REF;
            tag->addr = texture->palette;
            tag->qwc = 4;
            tag++;
        }
    }

    data = texture->data;
    texture->address = firstBlock << 8;
    if (texture->numRows == 1) {
        for (column = 0; column < texture->numColumns; column++) {
            if (format == SCE_GS_PSMT8 || format == SCE_GS_PSMT4) {
                page = (column * texture->pieceWidth / 32) >> 2;
                offset = (column * texture->pieceWidth / 32) & 3;
            } else {
                page = (column * texture->pieceWidth / 16) >> 2;
                offset = (column * texture->pieceWidth / 16) & 3;
            }
            // To the number of the block in its page, whose blocks are not in order
            switch (offset) {
                case 0:
                    offset = 0;
                    break;
                case 1:
                    offset = 4;
                    break;
                case 2:
                    offset = 16;
                    break;
                case 3:
                    offset = 20;
                    break;
            }
            if (format == SCE_GS_PSMCT16 || format == SCE_GS_PSMT4) {      // 0, 2, 8, 10
                offset /= 2;
            }
            qwc = Rdr_GifUploadTexPath3((u64 *)(tag + 1), 0, format, (firstBlock + offset + page * 32) << 8,
                                        texture->pieceWidth, texture->pieceHeight,
                                        MAX(texture->pieceWidth / 64, 1), pieceSize / 16);
            tag->id = DMA_ID_CNT;
            tag->qwc = qwc;
            tag += qwc + 1;
            tag->id = DMA_ID_REF;
            tag->addr = data;
            tag->qwc = pieceSize / 16;
            tag++;
            data += pieceSize;
        }
    } else {
        for (row = 0; row < texture->numRows; row++) {
            if (format == SCE_GS_PSMCT32) {
                page = (row * texture->pieceHeight / 8) >> 2;
                offset = (row * texture->pieceHeight / 8) & 3;
            } else if (format == SCE_GS_PSMCT16 || format == SCE_GS_PSMT8) {
                page = (row * texture->pieceHeight / 16) >> 2;
                offset = (row * texture->pieceHeight / 16) & 3;
            } else {
                page = (row * texture->pieceHeight / 32) >> 2;
                offset = (row * texture->pieceHeight / 32) & 3;
            }
            // To the number of the block in its page, whose blocks are not in order
            switch (offset) {
                case 0:
                    offset = 0;
                    break;
                case 1:
                    offset = 4;
                    break;
                case 2:
                    offset = 16;
                    break;
                case 3:
                    offset = 20;
                    break;
            }
            if (format == SCE_GS_PSMCT32 || format == SCE_GS_PSMT8) {      // 0, 2, 8, 10
                offset /= 2;
            }
            qwc = Rdr_GifUploadTexPath3((u64 *)(tag + 1), 0, format, (firstBlock + offset + page * 32) << 8,
                                        texture->pieceWidth, texture->pieceHeight,
                                        MAX(texture->pieceWidth / 64, 1), pieceSize / 16);
            tag->id = DMA_ID_CNT;
            tag->qwc = qwc;
            tag += qwc + 1;
            tag->id = DMA_ID_REF;
            tag->addr = data;
            tag->qwc = pieceSize / 16;
            tag++;
            data += pieceSize;
        }
    }

    texture->tex0 = SCE_GS_SET_TEX0(texture->address >> 8, MAX(texture->width / 64, pageWidth / 64),
                                    texture->format, Tex_GetLog2(texture->width),
                                    Tex_GetLog2(texture->height), texture->flags & TEXTURE_FLAG_ALPHA ? 1 : 0,
                                    0, texture->paletteAddress >> 8, 0, 0, 0, 1);
    return (u32)((u64 *)tag - (u64 *)start) / 2;
}

/* Copies the registers of textures to what uses them. Never called. (prototype name) */
void Rdr_TexFixup(sRdrTexFix *pFixList, u32 count) {
    sRdrTexture *texture;
    u32 i;

    for (i = 0; i < count; i++) {
        texture = pFixList[i].texture;
        pFixList[i].tex0 = texture->tex0;
    }
}

/* Sets the pointers of a texture. Loads the frames of an animated one. (prototype name) */
void Rdr_TexConstruct(sRdrTexture *texture, void *pPhyMem) {
    u32 bitsPerPixel;

    if (texture->flags & TEXTURE_FLAG_ANIMATED) {
        sTexAnim *anim = (sTexAnim *)texture;
        sTexFrame *frames = anim->frames;
        u32 i;

        for (i = 0; i < anim->numFrames; i++) {
            frames[i].texture = Res_Load(frames[i].name, NULL, 0, NULL, "sRdrTexture");
            Rdr_TexConstruct(frames[i].texture, 0);
        }
    } else {
        texture->data = TEXTURE_DATA(texture);
        switch (texture->format) {
            case SCE_GS_PSMCT32:
                bitsPerPixel = 32;
                break;
            case SCE_GS_PSMCT16:
                bitsPerPixel = 16;
                break;
            case SCE_GS_PSMT8:
                bitsPerPixel = 8;
                break;
            case SCE_GS_PSMT4:
            default:
                bitsPerPixel = 4;
                break;
        }
        if (bitsPerPixel <= 8) {
            texture->palette = TEXTURE_DATA(texture)
                               + (((texture->width * texture->height * bitsPerPixel >> 3) + 15) >> 4 << 4);
        }
    }
}

/* Sends a texture to the memory of the GS, unless it is there since the manager started again. */
void TexMan_Upload(sDmaList *list, sRdrTexture *texture) {
    sTexMan *texMan = &gRdrTexMan;
    u32 format;
    u32 bitsPerPixel;
    u32 pageWidth;
    u32 pageHeight;
    u32 firstBlock;
    u32 pieceSize;
    u32 size;
    u32 column;
    u32 row;
    const u8 *data;
    u32 paletteBlock;
    u32 page;                               // of a piece of the texture
    u32 offset;                             // the quarter of that page it is in, then its first block there
    u32 qwc;

    if (texture->loadCount == texMan->loadCount) {
        return;
    }
    texture->loadCount = texMan->loadCount;
    format = texture->format;
    switch (format) {
        case SCE_GS_PSMCT32:
            bitsPerPixel = 32;
            pageWidth = 64;
            pageHeight = 32;
            break;
        case SCE_GS_PSMCT16:
            bitsPerPixel = 16;
            pageWidth = 64;
            pageHeight = 64;
            break;
        case SCE_GS_PSMT8:
            bitsPerPixel = 8;
            pageWidth = 128;
            pageHeight = 64;
            break;
        case SCE_GS_PSMT4:
            bitsPerPixel = 4;
            pageWidth = 128;
            pageHeight = 128;
            break;
        default:
            bitsPerPixel = -1;
            pageWidth = 0;
            pageHeight = 0;
            break;
    }
    pieceSize = texture->pieceWidth * texture->pieceHeight * bitsPerPixel >> 3;
    size = texture->size;
    firstBlock = texMan->address >> 8;
    texMan->address += size << TEXTURE_SIZE_SHIFT;

    if (bitsPerPixel <= 8) {
        if (texture->width >= pageWidth && texture->height >= pageHeight) {
            paletteBlock = firstBlock + (size - 1) * 32;
        } else {
            if (bitsPerPixel == 8) {
                paletteBlock = firstBlock + 28;
            } else {
                paletteBlock = firstBlock + 31;
            }
        }
        texture->paletteAddress = paletteBlock << 8;
        if (bitsPerPixel == 8) {
            qwc = Rdr_GifUploadTex(texMan->packet->data, SCE_GS_PSMCT32, texture->paletteAddress,
                                   16, 16, 1, 64);
            Dma_AddDirect(list, texMan->packet, qwc);
            Dma_AddDirect(list, texture->palette, 64);
            texMan->packet += qwc;
        } else {
            qwc = Rdr_GifUploadTex(texMan->packet->data, SCE_GS_PSMCT32, texture->paletteAddress, 8, 2, 1, 4);
            Dma_AddDirect(list, texMan->packet, qwc);
            Dma_AddDirect(list, texture->palette, 4);
            texMan->packet += qwc;
        }
    }

    data = texture->data;
    texture->address = firstBlock << 8;
    if (texture->numRows == 1) {
        for (column = 0; column < texture->numColumns; column++) {
            if (format == SCE_GS_PSMT8 || format == SCE_GS_PSMT4) {
                page = (column * texture->pieceWidth / 32) >> 2;
                offset = (column * texture->pieceWidth / 32) & 3;
            } else {
                page = (column * texture->pieceWidth / 16) >> 2;
                offset = (column * texture->pieceWidth / 16) & 3;
            }
            // To the number of the block in its page, whose blocks are not in order
            switch (offset) {
                case 0:
                    offset = 0;
                    break;
                case 1:
                    offset = 4;
                    break;
                case 2:
                    offset = 16;
                    break;
                case 3:
                    offset = 20;
                    break;
            }
            if (format == SCE_GS_PSMCT16 || format == SCE_GS_PSMT4) {      // 0, 2, 8, 10
                offset /= 2;
            }
            qwc = Rdr_GifUploadTex(texMan->packet->data, format, (firstBlock + offset + page * 32) << 8,
                                   texture->pieceWidth, texture->pieceHeight,
                                   MAX(texture->pieceWidth / 64, 1), pieceSize / 16);
            Dma_AddDirect(list, texMan->packet, qwc);
            Dma_AddDirect(list, data, pieceSize / 16);
            texMan->packet += qwc;
            data += pieceSize;
        }
    } else {
        for (row = 0; row < texture->numRows; row++) {
            if (format == SCE_GS_PSMCT32) {
                page = (row * texture->pieceHeight / 8) >> 2;
                offset = (row * texture->pieceHeight / 8) & 3;
            } else if (format == SCE_GS_PSMCT16 || format == SCE_GS_PSMT8) {
                page = (row * texture->pieceHeight / 16) >> 2;
                offset = (row * texture->pieceHeight / 16) & 3;
            } else {
                page = (row * texture->pieceHeight / 32) >> 2;
                offset = (row * texture->pieceHeight / 32) & 3;
            }
            // To the number of the block in its page, whose blocks are not in order
            switch (offset) {
                case 0:
                    offset = 0;
                    break;
                case 1:
                    offset = 4;
                    break;
                case 2:
                    offset = 16;
                    break;
                case 3:
                    offset = 20;
                    break;
            }
            if (format == SCE_GS_PSMCT32 || format == SCE_GS_PSMT8) {      // 0, 2, 8, 10
                offset /= 2;
            }
            qwc = Rdr_GifUploadTex(texMan->packet->data, format, (firstBlock + offset + page * 32) << 8,
                                   texture->pieceWidth, texture->pieceHeight,
                                   MAX(texture->pieceWidth / 64, 1), pieceSize / 16);
            Dma_AddDirect(list, texMan->packet, qwc);
            Dma_AddDirect(list, data, pieceSize / 16);
            texMan->packet += qwc;
            data += pieceSize;
        }
    }

    texture->tex0 = SCE_GS_SET_TEX0(texture->address >> 8, MAX(texture->width / 64, pageWidth / 64),
                                    texture->format, Tex_GetLog2(texture->width),
                                    Tex_GetLog2(texture->height), texture->flags & TEXTURE_FLAG_ALPHA ? 1 : 0,
                                    texture->flags & TEXTURE_FLAG_HIGHLIGHT ? 2 : 0,
                                    texture->paletteAddress >> 8, 0, 0, 0, 1);
    qwc = Rdr_GifFlushTex(texMan->packet->data);
    Dma_AddDirect(list, texMan->packet, qwc);
    texMan->packet += qwc;
}

/*
 * Builds the tags that send a texture to the memory of the GS, for the list of VIF1, and returns their size
 * in quadwords. (prototype name)
 */
u32 Rdr_TexUploadPath2Sprite(sRdrTexture *texture, sDmaTag *tag) {
    u32 format;
    u32 bitsPerPixel;
    u32 pageWidth;
    u32 pageHeight;
    u32 firstBlock;
    u32 pieceSize;
    u32 size;
    u32 column;
    u32 row;
    const u8 *data;
    u32 paletteBlock;
    u32 page;                               // of a piece of the texture
    u32 offset;                             // the quarter of that page it is in, then its first block there
    u32 qwc;
    sDmaTag *start = tag;
    sTexMan *texMan = &gRdrTexMan;

    texture->loadCount = texMan->loadCount;
    format = texture->format;
    switch (format) {
        case SCE_GS_PSMCT32:
            bitsPerPixel = 32;
            pageWidth = 64;
            pageHeight = 32;
            break;
        case SCE_GS_PSMCT16:
            bitsPerPixel = 16;
            pageWidth = 64;
            pageHeight = 64;
            break;
        case SCE_GS_PSMT8:
            bitsPerPixel = 8;
            pageWidth = 128;
            pageHeight = 64;
            break;
        case SCE_GS_PSMT4:
            bitsPerPixel = 4;
            pageWidth = 128;
            pageHeight = 128;
            break;
        default:
            bitsPerPixel = -1;
            pageWidth = 0;
            pageHeight = 0;
            break;
    }
    pieceSize = texture->pieceWidth * texture->pieceHeight * bitsPerPixel >> 3;
    size = texture->size;
    firstBlock = texMan->address >> 8;
    texMan->address += size << TEXTURE_SIZE_SHIFT;

    if (bitsPerPixel <= 8) {
        if (texture->width >= pageWidth && texture->height >= pageHeight) {
            paletteBlock = firstBlock + (size - 1) * 32;
        } else {
            if (bitsPerPixel == 8) {
                paletteBlock = firstBlock + 28;
            } else {
                paletteBlock = firstBlock + 31;
            }
        }
        texture->paletteAddress = paletteBlock << 8;
        if (bitsPerPixel == 8) {
            qwc = Rdr_GifUploadTex((u64 *)(tag + 1), SCE_GS_PSMCT32, texture->paletteAddress, 16, 16, 1, 64);
            TAG_DIRECT(tag, DMA_ID_CNT, qwc);
            tag->qwc = qwc;
            tag += qwc + 1;
            TAG_DIRECT(tag, DMA_ID_REF, 64);
            tag->addr = texture->palette;
            tag->qwc = 64;
            tag++;
        } else {
            qwc = Rdr_GifUploadTex((u64 *)(tag + 1), SCE_GS_PSMCT32, texture->paletteAddress, 8, 2, 1, 4);
            TAG_DIRECT(tag, DMA_ID_CNT, qwc);
            tag->qwc = qwc;
            tag += qwc + 1;
            TAG_DIRECT(tag, DMA_ID_REF, 4);
            tag->addr = texture->palette;
            tag->qwc = 4;
            tag++;
        }
    }

    data = texture->data;
    texture->address = firstBlock << 8;
    if (texture->numRows == 1) {
        for (column = 0; column < texture->numColumns; column++) {
            if (format == SCE_GS_PSMT8 || format == SCE_GS_PSMT4) {
                page = (column * texture->pieceWidth / 32) >> 2;
                offset = (column * texture->pieceWidth / 32) & 3;
            } else {
                page = (column * texture->pieceWidth / 16) >> 2;
                offset = (column * texture->pieceWidth / 16) & 3;
            }
            // To the number of the block in its page, whose blocks are not in order
            switch (offset) {
                case 0:
                    offset = 0;
                    break;
                case 1:
                    offset = 4;
                    break;
                case 2:
                    offset = 16;
                    break;
                case 3:
                    offset = 20;
                    break;
            }
            if (format == SCE_GS_PSMCT16 || format == SCE_GS_PSMT4) {      // 0, 2, 8, 10
                offset /= 2;
            }
            qwc = Rdr_GifUploadTex((u64 *)(tag + 1), format, (firstBlock + offset + page * 32) << 8,
                                   texture->pieceWidth, texture->pieceHeight,
                                   MAX(texture->pieceWidth / 64, 1), pieceSize / 16);
            TAG_DIRECT(tag, DMA_ID_CNT, qwc);
            tag->qwc = qwc;
            tag += qwc + 1;
            TAG_DIRECT(tag, DMA_ID_REF, pieceSize / 16);
            tag->addr = data;
            tag->qwc = pieceSize / 16;
            tag++;
            data += pieceSize;
        }
    } else {
        for (row = 0; row < texture->numRows; row++) {
            if (format == SCE_GS_PSMCT32) {
                page = (row * texture->pieceHeight / 8) >> 2;
                offset = (row * texture->pieceHeight / 8) & 3;
            } else if (format == SCE_GS_PSMCT16 || format == SCE_GS_PSMT8) {
                page = (row * texture->pieceHeight / 16) >> 2;
                offset = (row * texture->pieceHeight / 16) & 3;
            } else {
                page = (row * texture->pieceHeight / 32) >> 2;
                offset = (row * texture->pieceHeight / 32) & 3;
            }
            // To the number of the block in its page, whose blocks are not in order
            switch (offset) {
                case 0:
                    offset = 0;
                    break;
                case 1:
                    offset = 4;
                    break;
                case 2:
                    offset = 16;
                    break;
                case 3:
                    offset = 20;
                    break;
            }
            if (format == SCE_GS_PSMCT32 || format == SCE_GS_PSMT8) {      // 0, 2, 8, 10
                offset /= 2;
            }
            qwc = Rdr_GifUploadTex((u64 *)(tag + 1), format, (firstBlock + offset + page * 32) << 8,
                                   texture->pieceWidth, texture->pieceHeight,
                                   MAX(texture->pieceWidth / 64, 1), pieceSize / 16);
            TAG_DIRECT(tag, DMA_ID_CNT, qwc);
            tag->qwc = qwc;
            tag += qwc + 1;
            TAG_DIRECT(tag, DMA_ID_REF, pieceSize / 16);
            tag->addr = data;
            tag->qwc = pieceSize / 16;
            tag++;
            data += pieceSize;
        }
    }

    texture->tex0 = SCE_GS_SET_TEX0(texture->address >> 8, MAX(texture->width / 64, pageWidth / 64),
                                    texture->format, Tex_GetLog2(texture->width),
                                    Tex_GetLog2(texture->height), texture->flags & TEXTURE_FLAG_ALPHA ? 1 : 0,
                                    0, texture->paletteAddress >> 8, 0, 0, 0, 1);
    qwc = Rdr_GifFlushTex((u64 *)(tag + 1));
    TAG_DIRECT(tag, DMA_ID_CNT, qwc);
    tag->qwc = qwc;
    tag += qwc + 1;
    return (u32)((u64 *)tag - (u64 *)start) / 2;
}

/* Moves an animated texture to another place in its turn. BUG: the time of now should be taken from `time`,
   and not added: it is added again when the texture is drawn. So what shows first is not what it has at
   `time`. */
void Tex_SetTime(sRdrTexture *texture, u32 time) {
    if (texture->flags & TEXTURE_FLAG_ANIMATED) {
        sTexAnim *anim = (sTexAnim *)texture;

        anim->start = (g_rdr.textureTime + time) % anim->length;
    }
}
