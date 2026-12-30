// fnt.h -- text in the space of the screen

#ifndef FNT_H
#define FNT_H

#include "common.h"
#include "texture.h"

#define FNT_MAX_TEXTURES    20
#define FNT_NUM_CHARS       65536

typedef struct {
    u8  texture;                            // index in sRdrFnt.textures
    u8  unk1;
    u16 u;                                  // in texels
    u8  row;                                // of the texture, as high as a line
    u8  width;
} sFntGlyph;                                // invented name

// "<name>-dat.dat". Invented name.
typedef struct {
    u32       charCount;                    // guess: of the font. sRdrFnt has a copy that nothing reads
    int       numTextures;                  // "<name>-<n>_tr.tex"
    int       ascent;                       // the sum of both is the height of a line
    int       descent;
    u16       glyphOfChar[FNT_NUM_CHARS];   // index in `glyphs`, or 0
    u32       unk20010[2];
    sFntGlyph glyphs[1];
} sFntData;

// Name from the allocation tag; members are invented
typedef struct {
    int          x;                         // where the next character goes
    int          y;
    int          letterSpacing;
    int          lineSpacing;
    f32          scaleX;
    f32          scaleY;
    int          height;                    // of a line
    u32          color;
    u32          charCount;                 // sFntData.charCount (prototype name)
    u8           wasQuote;                  // the last character was a quote that has not been drawn
    u16          windowX;                   // see Fnt_SetWindow
    u16          windowY;
    u16          windowHeight;
    u16          windowWidth;
    u8           isClipped;                 // to the window
    int          startX;                    // of the lines
    sRdrTexture *textures[FNT_MAX_TEXTURES];
    sFntGlyph   *glyphs;
    u16         *glyphOfChar;
    char         name[32];
} sRdrFnt;

// How the lines stand in the window, for the functions that end in InWindow
#define FNT_LEFT            0x00
#define FNT_CENTER          0x10
#define FNT_RIGHT           0x20
#define FNT_TOP             0x00
#define FNT_MIDDLE          0x01
#define FNT_BOTTOM          0x02
#define FNT_ALIGN_X(align)  ((align) & 0xf0)
#define FNT_ALIGN_Y(align)  ((align) & 0x0f)

// fnt.c: invented names. The wide strings are of 16-bit characters. In them, a quote is written twice. "Now"
// draws at once, between Prim_BeginImmediate and Prim_EndImmediate, instead of with the sprites of the frame.
void     Fnt_Init(void);
void     Rdr_FntUnicodeConstruct(u16 *text);
void     Fnt_Term(void);
void     Fnt_Load(sRdrFnt *font, const char *name);
void     Fnt_Set(sRdrFnt *font);
sRdrFnt *Fnt_Get(void);
void     Fnt_DrawChar(u8 c, int now);
void     Fnt_DrawWideChar(u16 c);
void     Fnt_SetWindow(u16 x, u16 y, u16 width, u16 height, u8 isClipped);
void     Fnt_SetPos(int x, int y);
void     Fnt_SetScale(f32 x, f32 y);
void     Fnt_SetColor(u32 color);
u32      Fnt_GetColor(void);
void     Fnt_SetLetterSpacing(int spacing);
void     Fnt_SetLineSpacing(int spacing);
void     Fnt_DrawStringInPlace(const u8 *string);
int      Fnt_GetWidth(const char *format, ...);
int      Fnt_GetWideWordWidth(const u16 *string);
int      Fnt_GetWideLineWidth(const u16 *string);
int      Fnt_GetLineHeight(void);
void     Fnt_DrawWideWord(const u16 *string);
void     Fnt_DrawWideLine(const u16 *string);
u16     *Fnt_Widen(u16 *wide, const u8 *string);
void     Fnt_DrawLine(const char *string);
void     Fnt_Printf(int x, int y, const char *format, ...);
u16      Fnt_GetWideStringHeight(const u16 *string, u16 width);
void     Fnt_DrawWideStringInWindow(u8 align, const u16 *string);
void     Fnt_DrawStringInWindow(u8 align, const char *string, int now);
void     Fnt_PrintfInWindow(u8 align, const char *format, ...);
int      Rdr_FntPrintf2(f32 scale, int col, int italic, int sx, int sy, const char *format, ...);
int      Rdr_FntPrintf(void *pFntCtrl, int sx, int sy, const char *format, ...);
int      Rdr_DebugFntStrlen(void *pFntCtrl, const char *format, ...);

#endif
