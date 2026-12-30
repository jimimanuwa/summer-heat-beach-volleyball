// texture.h -- textures of the renderer

#ifndef TEXTURE_H
#define TEXTURE_H

#include "common.h"
#include "res.h"

// sRdrTexture.flags (invented names)
#define TEXTURE_FLAG_ALPHA      0x01        // its alpha counts too. Every "..._tr.tex" has it, and others
#define TEXTURE_FLAG_HIGHLIGHT  0x04        // drawn with the function HIGHLIGHT of the GS, and not with
                                            // MODULATE, if TexMan_Upload() sends it. No texture of the disc
                                            // has it
#define TEXTURE_FLAG_ANIMATED   0x80        // it is a sTexAnim

#define TEXTURE_SIZE_SHIFT  13              // sRdrTexture.size is in units of 8 KB

// What is left for textures in the memory of the GS after the screens, in bytes
#define TEXMAN_START        0x320000
#define TEXMAN_END          0x400000

// Name from the allocation tag; members are invented
typedef struct _sRdrTexture {
    u32   format;                           // SCE_GS_PSMCT32...
    u32   flags;                            // TEXTURE_FLAG_...
    u32   loadCount;                        // sTexMan.loadCount when it was last sent to the GS
    u32   mip_levels;                       // (prototype name)
    int   width;
    int   height;
    u32   numChan;                          // (prototype name)
    u32   size;                             // in units of 8 KB
    int   address;                          // in the memory of the GS, when it was last sent
    int   paletteAddress;
    u8   *data;
    u8   *palette;
    u64   tex0;                             // GS register
    u32   pieceWidth;                       // the data is in pieces, in a row or in a column
    u32   pieceHeight;
    u32   numColumns;
    u32   numRows;
    int   kVal;                             // (prototype name)
    u32   lVal;                             // (prototype name)
} sRdrTexture;                              // the data follows

typedef struct {
    sRdrTexture *texture;
    u32          end;                       // time
    char         name[60];
} sTexFrame;                                // invented name

// A texture that changes. Invented name.
typedef struct {
    u32       unk0;
    u32       flags;
    u32       length;                       // in milliseconds, as the other times
    u32       numFrames;
    u32       start;
    sTexFrame frames[1];                    // as many as numFrames says
} sTexAnim;

typedef struct {
    u64 data[2];
} sQword;                                   // invented name

// Name from the allocation tag "TexMan GifTag Buffers"; members are invented.
typedef struct {
    u32     loadCount;                      // goes up when the memory for textures is full, to start again
    sQword *packets[2];                     // for each of the two frames
    sQword *packet;                         // the next one
    u32     address;                        // of the next texture, in the memory of the GS
    u32     start;
    u32     end;
    int     clamp;                          // textures do not repeat: past an edge, its texels go on. While
                                            // Feck_Draw() draws its sprites
} sTexMan;

extern sTexMan      gRdrTexMan;

// Invented name
typedef struct {
    int  numUsed;                           // names in use (prototype name)
    char names[1][RES_NAME_SIZE];           // as many as there are textures
} sTextureNames;

extern sRdrTexture *gpWhiteTexture;     // default texture
extern sRdrTexture *gpAlphaTexture;     // "alpha_tr.tex", the same for transparent things

// The pictures of the start, as files of textures. They are linked after `_end`, where the heap goes, and so
// they last only until it is used. Each name is at a sRdrTexture: the code shows that the symbol was declared
// with 8 bytes or fewer, and not as the whole file. Invented names.
extern u32 g_legalTexture;              // trademarks
extern u32 g_studioTexture;             // logo of Acclaim Studios Cheltenham
extern u32 g_publisherTexture;          // logo of Acclaim Entertainment

// texman.c: invented names
void TexMan_Init(void);
void TexMan_Term(void);
void TexMan_BeginFrame(u32 frame);
void TexMan_EndFrame(void);
void TexMan_SetMemory(u32 start, u32 end);
void TexMan_SetClamp(int clamp);
void Tex_SetTime(sRdrTexture *texture, u32 time);

void Rdr_TexSetCurrent(sRdrTexture *texture);                           // the next primitives use it
void Rdr_TexConstruct(sRdrTexture *texture, void *pPhyMem);                 // sets a texture up after loading

#endif
