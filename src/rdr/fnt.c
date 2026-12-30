// fnt.c -- text in the space of the screen
//
// The prefix is from the allocation tag "sRdrFnt"; the rest of the names is invented unless noted.

#include "common.h"
#include "fnt.h"
#include "libc.h"
#include "picture.h"
#include "prim.h"
#include "res.h"

#define TEXT_DEPTH          0.01f
#define PRIM_STATE_TEXT     GS_STATE_BLEND_NO_DEPTH
#define TEXEL               (1.0f / 128.0f) // the textures have 128 in both directions
#define OLD_FONT_CHARS      128             // from the space on
#define MAX_LINES           100             // in the functions that end in InWindow
#define LINES_OVERLAP       10              // texels that the lines of Fnt_DrawStringInWindow share

// A part of a string that fits in a line. Invented name.
typedef struct {
    u16        width;
    u16        numChars;
    const u16 *string;
} sFntWideLine;

// A part of a string of 8-bit characters that fits in a line. Invented name.
typedef struct {
    u16         width;
    u16         numChars;
    const char *string;
} sFntLine;

sRdrFnt  *gpRdrFnt;

// How wide the characters from the space on are, in two fonts that are not sRdrFnt: the prototype calls the
// second one italic. Only Rdr_DebugFntStrlen reads it. (prototype name)
f32 gaPixelSize[2 * OLD_FONT_CHARS] = {
    // font 0
    16.0f,  2.0f,  7.0f,  8.0f,  7.0f,  9.0f,  9.0f,  2.0f,
     6.0f,  6.0f,  6.0f,  7.0f,  3.0f,  6.0f,  3.0f,  8.0f,
     7.0f,  8.0f,  7.0f,  6.0f,  8.0f,  6.0f,  7.0f,  7.0f,
     7.0f,  7.0f,  3.0f,  3.0f,  8.0f,  8.0f,  8.0f,  7.0f,
     8.0f,  9.0f,  7.0f,  8.0f,  8.0f,  7.0f,  7.0f,  8.0f,
     7.0f,  7.0f,  6.0f,  8.0f,  7.0f,  8.0f,  7.0f,  8.0f,
     7.0f, 10.0f,  8.0f,  7.0f,  9.0f,  7.0f,  9.0f,  9.0f,
     9.0f,  9.0f,  9.0f,  5.0f,  8.0f,  5.0f,  8.0f,  9.0f,
     3.0f,  8.0f,  8.0f,  7.0f,  7.0f,  7.0f,  8.0f,  7.0f,
     7.0f,  5.0f,  6.0f,  7.0f,  5.0f,  8.0f,  7.0f,  8.0f,
     7.0f,  7.0f,  6.0f,  7.0f,  7.0f,  7.0f,  8.0f,  8.0f,
     8.0f,  8.0f,  7.0f,  6.0f,  1.0f,  6.0f,  8.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    // font 1
    16.0f,  5.0f,  6.0f,  9.0f,  9.0f,  9.0f,  9.0f,  3.0f,
     5.0f,  5.0f,  7.0f,  8.0f,  6.0f,  7.0f,  4.0f,  7.0f,
     7.0f,  7.0f,  9.0f,  8.0f,  7.0f,  9.0f,  8.0f,  8.0f,
     8.0f,  8.0f,  5.0f,  7.0f,  8.0f,  8.0f,  8.0f,  8.0f,
    10.0f, 10.0f, 10.0f,  8.0f, 10.0f, 10.0f, 10.0f, 10.0f,
    10.0f,  9.0f, 11.0f, 11.0f, 10.0f, 11.0f, 11.0f,  9.0f,
     9.0f,  8.0f, 10.0f,  9.0f,  9.0f, 11.0f, 11.0f, 11.0f,
    10.0f, 10.0f,  9.0f,  6.0f,  5.0f,  6.0f,  7.0f, 10.0f,
     4.0f,  9.0f,  9.0f,  9.0f,  9.0f, 10.0f,  9.0f, 10.0f,
     9.0f,  7.0f,  8.0f,  9.0f,  7.0f, 10.0f, 10.0f, 10.0f,
    10.0f, 10.0f,  9.0f,  8.0f,  7.0f,  9.0f, 11.0f, 11.0f,
    11.0f, 11.0f,  9.0f,  6.0f,  5.0f,  7.0f,  9.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f,
};

// Nothing uses it, as in the prototype. guess: the columns to the left of each character in its cell, in the
// same two fonts (prototype name)
f32 gaPixelOffset[2 * OLD_FONT_CHARS] = {
    // font 0
     0.0f,  8.0f,  6.0f,  5.0f,  6.0f,  4.0f,  5.0f,  8.0f,
     7.0f,  5.0f,  6.0f,  5.0f,  8.0f,  6.0f,  8.0f,  5.0f,
     5.0f,  6.0f,  6.0f,  6.0f,  5.0f,  6.0f,  5.0f,  6.0f,
     5.0f,  5.0f,  8.0f,  8.0f,  5.0f,  5.0f,  5.0f,  6.0f,
     5.0f,  4.0f,  6.0f,  5.0f,  6.0f,  6.0f,  6.0f,  5.0f,
     6.0f,  6.0f,  6.0f,  6.0f,  6.0f,  5.0f,  6.0f,  5.0f,
     6.0f,  5.0f,  6.0f,  6.0f,  4.0f,  6.0f,  4.0f,  4.0f,
     4.0f,  4.0f,  5.0f,  8.0f,  5.0f,  5.0f,  5.0f,  4.0f,
     7.0f,  5.0f,  5.0f,  6.0f,  5.0f,  5.0f,  5.0f,  5.0f,
     6.0f,  6.0f,  5.0f,  6.0f,  6.0f,  5.0f,  6.0f,  5.0f,
     6.0f,  5.0f,  7.0f,  6.0f,  5.0f,  6.0f,  5.0f,  4.0f,
     5.0f,  5.0f,  5.0f,  6.0f,  8.0f,  6.0f,  5.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
    // font 1
     0.0f,  6.0f,  6.0f,  4.0f,  4.0f,  4.0f,  3.0f,  7.0f,
     7.0f,  5.0f,  5.0f,  4.0f,  3.0f,  5.0f,  5.0f,  4.0f,
     4.0f,  4.0f,  3.0f,  4.0f,  4.0f,  3.0f,  4.0f,  4.0f,
     4.0f,  4.0f,  5.0f,  3.0f,  4.0f,  3.0f,  3.0f,  4.0f,
     3.0f,  2.0f,  3.0f,  4.0f,  3.0f,  3.0f,  3.0f,  3.0f,
     3.0f,  4.0f,  2.0f,  2.0f,  2.0f,  2.0f,  2.0f,  3.0f,
     3.0f,  4.0f,  3.0f,  4.0f,  4.0f,  3.0f,  4.0f,  3.0f,
     3.0f,  4.0f,  3.0f,  3.0f,  6.0f,  3.0f,  4.0f,  1.0f,
     6.0f,  3.0f,  3.0f,  3.0f,  3.0f,  3.0f,  4.0f,  3.0f,
     3.0f,  4.0f,  3.0f,  3.0f,  3.0f,  2.0f,  2.0f,  2.0f,
     2.0f,  3.0f,  3.0f,  4.0f,  4.0f,  4.0f,  3.0f,  3.0f,
     2.0f,  2.0f,  3.0f,  5.0f,  5.0f,  3.0f,  3.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,  0.0f,
};

sPrimQuad gRdrFntSprite;                    // the character that is being drawn
static char s_fntBuffer[1024];

/* Prepares the quad that draws characters. */
void Fnt_Init(void) {
    gRdrFntSprite = gPrimBufSpriteIdentity;
    gRdrFntSprite.gsState = PRIM_STATE_TEXT;
}

/* Does nothing. (prototype name) */
void Rdr_FntUnicodeConstruct(u16 *text) {
}

/* Does nothing. */
void Fnt_Term(void) {
}

/* Loads the data and the textures of a font. */
void Fnt_Load(sRdrFnt *font, const char *name) {
    char fileName[32];
    char textureName[32];
    void *phys;
    sFntData *data;
    int numTextures;
    int ascent;
    int descent;
    int height;
    int i;

    strcpy(font->name, name);
    sprintf(fileName, "%s-dat.dat", name);
    data = Res_Load(fileName, NULL, 0, &phys, "sRdrFnt");
    font->charCount = data->charCount;
    numTextures = data->numTextures;
    ascent = data->ascent;
    descent = data->descent;
    font->glyphOfChar = data->glyphOfChar;
    font->glyphs = data->glyphs;
    for (i = 0; i < FNT_MAX_TEXTURES; i++) {
        font->textures[i] = NULL;
    }
    height = ascent + descent;
    for (i = 0; i < numTextures; i++) {
        sRdrTexture *texture;

        sprintf(textureName, "%s-%d_tr.tex", name, i);
        texture = Res_Load(textureName, NULL, 0, &phys, "sRdrTexture");
        font->textures[i] = texture;
        Rdr_TexConstruct(texture, phys);
    }
    font->height = height;
    font->x = 0;
    font->y = 0;
    font->letterSpacing = 1;
    font->lineSpacing = 1;
    font->scaleX = 1.0f;
    font->scaleY = 1.0f;
    font->color = 0xffffffff;
    font->wasQuote = FALSE;
}

/* Chooses the font of the text that follows. */
void Fnt_Set(sRdrFnt *font) {
    gpRdrFnt = font;
}

sRdrFnt *Fnt_Get(void) {
    return gpRdrFnt;
}

/* Places the four corners, clockwise from the top left, at the depth of texts. */
static void Fnt_SetQuadRect(sPrimVertex *vertices, f32 x, f32 y, f32 width, f32 height) {
    vertices[0].pos.x = x;
    vertices[0].pos.y = y;
    vertices[0].pos.z = TEXT_DEPTH;
    vertices[1].pos.x = width + x;
    vertices[1].pos.y = y;
    vertices[1].pos.z = TEXT_DEPTH;
    vertices[2].pos.x = width + x;
    vertices[2].pos.y = height + y;
    vertices[2].pos.z = TEXT_DEPTH;
    vertices[3].pos.x = x;
    vertices[3].pos.y = height + y;
    vertices[3].pos.z = TEXT_DEPTH;
}

/* Chooses the part of the texture for the four corners, clockwise from the top left. The numbers are
 * fractions of the texture, not texels. */
static void Fnt_SetQuadTexture(sPrimVertex *vertices, f32 u, f32 v, f32 width, f32 height) {
    vertices[0].u = u;
    vertices[0].v = v;
    vertices[1].u = width + u;
    vertices[1].v = v;
    vertices[2].u = width + u;
    vertices[2].v = height + v;
    vertices[3].u = u;
    vertices[3].v = height + v;
}

/* Gives the four corners the same color. */
static void Fnt_SetQuadColor(sPrimVertex *vertices, u32 color) {
    vertices[0].color = color;
    vertices[1].color = color;
    vertices[2].color = color;
    vertices[3].color = color;
}

/* Draws a character and moves on. '\n' goes one line down, and back to sRdrFnt.startX; the others below the
 * space do nothing. If isClipped is set, only the part inside the window is drawn, and the font moves even if
 * there is none. With `now` it is drawn at once, and not with the sprites of the frame. */
void Fnt_DrawChar(u8 c, int now) {
    sPrimVertex *vertices = gRdrFntSprite.vertices;
    const sFntGlyph *glyph;
    f32 x;
    f32 y;
    f32 width;
    f32 height;
    f32 left;
    f32 right;
    f32 top;
    f32 bottom;
    int excess;

    if (c == '\n') {
        gpRdrFnt->x = gpRdrFnt->startX;
        gpRdrFnt->y += gpRdrFnt->height * gpRdrFnt->scaleY;
    }
    if (c < ' ') {
        return;
    }
    glyph = &gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[c]];
    if (glyph != NULL) {
        x = gpRdrFnt->x;
        y = gpRdrFnt->y;
        width = glyph->width * gpRdrFnt->scaleX;
        height = gpRdrFnt->height * gpRdrFnt->scaleY;
        left = glyph->u + 1;
        right = glyph->u + glyph->width;
        top = glyph->row * gpRdrFnt->height;
        bottom = (glyph->row + 1) * gpRdrFnt->height;
        gpRdrFnt->x += (int)width + gpRdrFnt->letterSpacing;
        if (gpRdrFnt->isClipped) {
            if (x > gpRdrFnt->windowX + gpRdrFnt->windowWidth || x + width < gpRdrFnt->windowX ||
                y > gpRdrFnt->windowY + gpRdrFnt->windowHeight || y + height < gpRdrFnt->windowY) {
                return;
            }
            excess = gpRdrFnt->windowX - x;
            if (excess > 0) {
                width -= excess;
                left += excess / gpRdrFnt->scaleX;
                x = gpRdrFnt->windowX;
            }
            excess = x + width - (gpRdrFnt->windowX + gpRdrFnt->windowWidth);
            if (excess > 0) {
                width = gpRdrFnt->windowX + gpRdrFnt->windowWidth - x;
                right -= excess / gpRdrFnt->scaleX;
            }
            excess = gpRdrFnt->windowY - y;
            if (excess > 0) {
                height -= excess;
                top += excess / gpRdrFnt->scaleY;
                y = gpRdrFnt->windowY;
            }
            excess = y + height - (gpRdrFnt->windowY + gpRdrFnt->windowHeight);
            if (excess > 0) {
                height = gpRdrFnt->windowY + gpRdrFnt->windowHeight - y;
                bottom -= excess / gpRdrFnt->scaleY;
            }
        }
        left *= TEXEL;
        right *= TEXEL;
        top = 1.0f - top * TEXEL;
        bottom = 1.0f - bottom * TEXEL;
        Fnt_SetQuadColor(vertices, gpRdrFnt->color);
        Fnt_SetQuadRect(vertices, x, y, width, height);
        Fnt_SetQuadTexture(vertices, left, 1.0f - top, right - left, top - bottom);
        gRdrFntSprite.texture = gpRdrFnt->textures[glyph->texture];
        if (!now) {
            Prim_AddSprite(&gRdrFntSprite);
        } else {
            Prim_DrawSpriteNow(&gRdrFntSprite);
        }
    }
}

/* Draws a 16-bit character and moves on. What the font does not have becomes a question mark. It leaves out
 * the first quote of each two, and 0xfeff, the mark at the start of a file of 16-bit characters. */
void Fnt_DrawWideChar(u16 c) {
    sPrimVertex *vertices = gRdrFntSprite.vertices;
    u8 high = c >> 8;
    u8 low = c & 0xff;
    const sFntGlyph *glyph;
    f32 x;
    f32 y;
    f32 width;
    f32 height;
    f32 left;
    f32 right;
    f32 top;
    f32 bottom;
    int excess;

    if (high == 0xfe && low == 0xff) {
        return;
    }
    if (c > ' ' && gpRdrFnt->glyphOfChar[c] == 0) {
        Fnt_DrawChar('?', FALSE);
        return;
    }
    if (high == 0) {
        if (!gpRdrFnt->wasQuote && low == '"') {
            gpRdrFnt->wasQuote = TRUE;
        } else {
            gpRdrFnt->wasQuote = FALSE;
            Fnt_DrawChar(low, FALSE);
        }
        return;
    }
    // From here on this is what Fnt_DrawChar() does, written out again, but for `now`: a change goes in both
    glyph = &gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[c]];
    if (glyph != NULL) {
        x = gpRdrFnt->x;
        y = gpRdrFnt->y;
        width = glyph->width * gpRdrFnt->scaleX;
        height = gpRdrFnt->height * gpRdrFnt->scaleY;
        left = glyph->u + 1;
        right = glyph->u + glyph->width;
        top = glyph->row * gpRdrFnt->height;
        bottom = (glyph->row + 1) * gpRdrFnt->height;
        gpRdrFnt->x += (int)width + gpRdrFnt->letterSpacing;
        if (gpRdrFnt->isClipped) {
            if (x > gpRdrFnt->windowX + gpRdrFnt->windowWidth || x + width < gpRdrFnt->windowX ||
                y > gpRdrFnt->windowY + gpRdrFnt->windowHeight || y + height < gpRdrFnt->windowY) {
                return;
            }
            excess = gpRdrFnt->windowX - x;
            if (excess > 0) {
                width -= excess;
                left += excess / gpRdrFnt->scaleX;
                x = gpRdrFnt->windowX;
            }
            excess = x + width - (gpRdrFnt->windowX + gpRdrFnt->windowWidth);
            if (excess > 0) {
                width = gpRdrFnt->windowX + gpRdrFnt->windowWidth - x;
                right -= excess / gpRdrFnt->scaleX;
            }
            excess = gpRdrFnt->windowY - y;
            if (excess > 0) {
                height -= excess;
                top += excess / gpRdrFnt->scaleY;
                y = gpRdrFnt->windowY;
            }
            excess = y + height - (gpRdrFnt->windowY + gpRdrFnt->windowHeight);
            if (excess > 0) {
                height = gpRdrFnt->windowY + gpRdrFnt->windowHeight - y;
                bottom -= excess / gpRdrFnt->scaleY;
            }
        }
        left *= TEXEL;
        right *= TEXEL;
        top = 1.0f - top * TEXEL;
        bottom = 1.0f - bottom * TEXEL;
        Fnt_SetQuadColor(vertices, gpRdrFnt->color);
        Fnt_SetQuadRect(vertices, x, y, width, height);
        Fnt_SetQuadTexture(vertices, left, 1.0f - top, right - left, top - bottom);
        gRdrFntSprite.texture = gpRdrFnt->textures[glyph->texture];
        Prim_AddSprite(&gRdrFntSprite);
    }
}

/* Chooses where the lines of the functions that end in InWindow go. With `isClipped`, whatever is drawn with
 * this font is clipped there, by the other functions too. */
void Fnt_SetWindow(u16 x, u16 y, u16 width, u16 height, u8 isClipped) {
    gpRdrFnt->windowHeight = height;
    gpRdrFnt->windowWidth = width;
    gpRdrFnt->windowX = x;
    gpRdrFnt->windowY = y;
    gpRdrFnt->isClipped = isClipped;
}

void Fnt_SetPos(int x, int y) {
    gpRdrFnt->x = x;
    gpRdrFnt->y = y;
}

void Fnt_SetScale(f32 x, f32 y) {
    gpRdrFnt->scaleX = x;
    gpRdrFnt->scaleY = y;
}

void Fnt_SetColor(u32 color) {
    gpRdrFnt->color = color;
}

u32 Fnt_GetColor(void) {
    return gpRdrFnt->color;
}

void Fnt_SetLetterSpacing(int spacing) {
    gpRdrFnt->letterSpacing = spacing;
}

void Fnt_SetLineSpacing(int spacing) {
    gpRdrFnt->lineSpacing = spacing;
}

/* Draws a string, and takes x back to where it began. Never called. */
void Fnt_DrawStringInPlace(const u8 *string) {
    int x = gpRdrFnt->x;

    while (*string) {
        Fnt_DrawChar(*string++, FALSE);
    }
    gpRdrFnt->x = x;
}

/* Returns how wide a text is. Never called. */
int Fnt_GetWidth(const char *format, ...) {
    char buffer[1024];
    va_list args;
    int width = 0;
    int i;

    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    for (i = 0; i < (int)strlen(buffer); i++) {
        int charWidth = gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[buffer[i]]].width;

        charWidth *= gpRdrFnt->scaleX;
        width += charWidth + gpRdrFnt->letterSpacing - 1;
    }
    return width;
}

/* Returns how wide the next word is, with the space after it. Never called. */
int Fnt_GetWideWordWidth(const u16 *string) {
    const u16 *next = string;
    int width = 0;
    int charWidth;

    if (next != NULL) {
        while (*next > ' ') {
            if (gpRdrFnt->glyphOfChar[*next] == 0) {
                next++;
                continue;
            }
            // A pair of quotes is drawn as one quote, and a quote alone is not drawn
            if (*next == '"' && next[1] != '"') {
                next++;
                continue;
            } else if (*next == '"' && next[1] == '"') {
                next++;
            }
            charWidth = gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[*next]].width * gpRdrFnt->scaleX;
            next++;
            width += charWidth + gpRdrFnt->letterSpacing;
        }
        if (*next == ' ') {
            charWidth = gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[*next]].width * gpRdrFnt->scaleX;
            width += charWidth + gpRdrFnt->letterSpacing;
        }
    }
    return width;
}

/* Returns how wide a string is, up to its first character below the space. One that the font does not have
 * counts nothing, though Fnt_DrawWideChar() draws a question mark for it. */
int Fnt_GetWideLineWidth(const u16 *string) {
    const u16 *next = string;
    int width = 0;
    int charWidth;

    if (next != NULL) {
        while (*next >= ' ') {
            if (*next != ' ' && gpRdrFnt->glyphOfChar[*next] == 0) {
                next++;
                continue;
            }
            // A pair of quotes is drawn as one quote, and a quote alone is not drawn
            if (*next == '"' && next[1] != '"') {
                next++;
                continue;
            } else if (*next == '"' && next[1] == '"') {
                next++;
            }
            charWidth = gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[*next]].width * gpRdrFnt->scaleX;
            next++;
            width += charWidth + gpRdrFnt->letterSpacing;
        }
    }
    return width;
}

int Fnt_GetLineHeight(void) {
    return gpRdrFnt->scaleY * gpRdrFnt->height;
}

/* Draws a word and the space after it. Never called. */
void Fnt_DrawWideWord(const u16 *string) {
    if (string != NULL) {
        while (*string > ' ') {
            Fnt_DrawWideChar(*string++);
        }
        if (*string == ' ') {
            Fnt_DrawWideChar(*string);
        }
    }
    gpRdrFnt->wasQuote = FALSE;
}

/* Draws a string up to its first character below 26, or to the right edge of the screen, and goes back to
 * where it began. */
void Fnt_DrawWideLine(const u16 *string) {
    gpRdrFnt->startX = gpRdrFnt->x;
    if (string != NULL) {
        while (*string >= 26) {
            if (gpRdrFnt->x < 640) {
                Fnt_DrawWideChar(*string++);
            } else {
                break;
            }
        }
    }
    gpRdrFnt->x = gpRdrFnt->startX;
    gpRdrFnt->wasQuote = FALSE;
}

/* Makes a string of 16-bit characters. */
u16 *Fnt_Widen(u16 *wide, const u8 *string) {
    u16 *start = wide;

    while (*string) {
        *wide++ = *string++;
    }
    *wide = 0;
    return start;
}

/* Draws a string of 8-bit characters up to its first one below 26, or to the right edge of the screen, and
 * goes back to where it began. One above 127 ends it too, because `char` has a sign. */
void Fnt_DrawLine(const char *string) {
    gpRdrFnt->startX = gpRdrFnt->x;
    while (*string >= 26) {
        if (gpRdrFnt->x < 640) {
            Fnt_DrawChar(*string++, FALSE);
        } else {
            break;
        }
    }
    gpRdrFnt->x = gpRdrFnt->startX;
    gpRdrFnt->wasQuote = FALSE;
}

/* Draws a formatted text at a place of the screen. A '\n' goes back to the start, one line down. The font is
 * left at the start of the last line. The text has to fit in s_fntBuffer: nothing checks it. */
void Fnt_Printf(int x, int y, const char *format, ...) {
    va_list args;
    int i;

    va_start(args, format);
    vsprintf(s_fntBuffer, format, args);
    va_end(args);
    gpRdrFnt->x = x;
    gpRdrFnt->y = y;
    gpRdrFnt->startX = x;
    for (i = 0; i < (int)strlen(s_fntBuffer); i++) {
        Fnt_DrawChar(s_fntBuffer[i], FALSE);
    }
    gpRdrFnt->x = gpRdrFnt->startX;
    gpRdrFnt->wasQuote = FALSE;
}

/* Returns how high a string is when it is broken in lines that are not wider than `width`. It may not be what
 * Fnt_DrawWideStringInWindow() takes: that one adds sRdrFnt.letterSpacing to the spaces between words, and
 * this one does not. */
u16 Fnt_GetWideStringHeight(const u16 *string, u16 width) {
    sFntWideLine lines[MAX_LINES];
    u16 line = 0;
    u16 height;
    u16 spaceWidth = gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[' ']].width * gpRdrFnt->scaleX;

    lines[0].width = 0;
    lines[0].numChars = 0;
    lines[0].string = string;
    do {
        const u16 *word;
        u16 numSpaces = 0;
        u16 spacesWidth;
        u16 wordWidth;
        u16 wordLength;

        while ((u8)*string == ' ') {
            string++;
            numSpaces++;
        }
        // BUG: this also skips the 0 of a string that is empty or ends in a space, and reads on after it.
        if ((u8)*string < ' ' && (u8)*string != '\n') {
            string++;
        }
        spacesWidth = spaceWidth * numSpaces;
        wordWidth = 0;
        wordLength = 0;
        word = string;
        while ((u8)*string > ' ') {
            wordWidth += gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[*string]].width * gpRdrFnt->scaleX;
            wordWidth += gpRdrFnt->letterSpacing;
            string++;
            wordLength++;
        }
        if ((u8)*string == '\n') {
            // BUG: a word right before the '\n' is counted in the next line, and not in its own.
            string++;
            numSpaces = 0;
            spacesWidth = 0;
            if (lines[line].numChars == 0) {
                lines[line].string = string;
            } else {
                line++;
                lines[line].width = 0;
                lines[line].numChars = 0;
                lines[line].string = string;
            }
        } else if (lines[line].width + (spacesWidth + wordWidth) > width) {
            numSpaces = 0;
            spacesWidth = 0;
            if (lines[line].numChars == 0) {
                lines[line].string = word;
            } else {
                line++;
                lines[line].width = 0;
                lines[line].numChars = 0;
                lines[line].string = word;
            }
        }
        lines[line].width += spacesWidth + wordWidth;
        lines[line].numChars += numSpaces + wordLength;
    } while (*string & 0xff);
    line++;
    height = line * (gpRdrFnt->height * gpRdrFnt->scaleY + gpRdrFnt->lineSpacing);
    height -= gpRdrFnt->lineSpacing;
    return height;
}

/* Breaks a string between words into lines that fit in the window, and draws them there, aligned by `align`
 * (FNT_...). It also adds the marks of the buttons (ButtonMarks_Add). x stays, and y ends below the last
 * line. It goes wrong if the string is empty, ends in a space or has a word right before a '\n': see the two
 * BUG comments. Nothing checks that there are MAX_LINES at most. */
void Fnt_DrawWideStringInWindow(u8 align, const u16 *string) {
    sFntWideLine lines[MAX_LINES];
    static u8 bUnicodeDbg = FALSE;              // nothing reads it (prototype name)
    u8 alignY;
    u16 line = 0;
    u16 width = gpRdrFnt->windowWidth;
    u16 spaceWidth = gpRdrFnt->letterSpacing +
                     gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[' ']].width * gpRdrFnt->scaleX;
    int i;

    lines[0].width = 0;
    lines[0].numChars = 0;
    lines[0].string = string;
    do {
        const u16 *word;
        u16 numSpaces = 0;
        u16 spacesWidth;
        u16 wordWidth;
        u16 wordLength;

        while ((u8)*string == ' ') {
            string++;
            numSpaces++;
        }
        // BUG: this also skips the 0 of a string that is empty or ends in a space, and reads on after it.
        if ((u8)*string < ' ' && (u8)*string != '\n') {
            string++;
        }
        spacesWidth = spaceWidth * numSpaces;
        wordWidth = 0;
        wordLength = 0;
        word = string;
        while ((u8)*string > ' ') {
            wordWidth += gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[*string]].width * gpRdrFnt->scaleX;
            wordWidth += gpRdrFnt->letterSpacing;
            string++;
            wordLength++;
        }
        if ((u8)*string == '\n') {
            // BUG: a word right before the '\n' is lost: no line has it. Its length goes to the next line,
            // which then draws so many characters after its end.
            string++;
            numSpaces = 0;
            spacesWidth = 0;
            if (lines[line].numChars == 0) {
                lines[line].string = string;
            } else {
                line++;
                lines[line].width = 0;
                lines[line].numChars = 0;
                lines[line].string = string;
            }
        } else if (lines[line].width + (spacesWidth + wordWidth) > width) {
            numSpaces = 0;
            spacesWidth = 0;
            if (lines[line].numChars == 0) {
                lines[line].string = word;
            } else {
                line++;
                lines[line].width = 0;
                lines[line].numChars = 0;
                lines[line].string = word;
            }
        }
        lines[line].width += spacesWidth + wordWidth;
        lines[line].numChars += numSpaces + wordLength;
    } while (*string & 0xff);
    line++;
    gpRdrFnt->startX = gpRdrFnt->x;
    gpRdrFnt->y = gpRdrFnt->windowY;
    alignY = FNT_ALIGN_Y(align);
    if (alignY != FNT_TOP) {
        int height = line * gpRdrFnt->height * gpRdrFnt->scaleY + (line - 1) * gpRdrFnt->lineSpacing;

        if (alignY == FNT_MIDDLE) {
            gpRdrFnt->y += (gpRdrFnt->windowHeight - height) * 0.5;
        } else {
            gpRdrFnt->y += gpRdrFnt->windowHeight - height;
        }
    }
    for (i = 0; i < line; i++) {
        int numChars;

        gpRdrFnt->x = gpRdrFnt->windowX;
        if (FNT_ALIGN_X(align) != FNT_LEFT) {
            if (FNT_ALIGN_X(align) == FNT_CENTER) {
                gpRdrFnt->x += (gpRdrFnt->windowWidth - lines[i].width) * 0.5;
            } else {
                gpRdrFnt->x += gpRdrFnt->windowWidth - lines[i].width;
            }
        }
        string = lines[i].string;
        for (numChars = lines[i].numChars; numChars > 0; numChars--) {
            if (ButtonMarks_IsMark((u8)*string)) {
                ButtonMarks_Add((u8)*string, gpRdrFnt->x, gpRdrFnt->y);
            }
            Fnt_DrawWideChar(*string++);
        }
        gpRdrFnt->y += gpRdrFnt->height * gpRdrFnt->scaleY + gpRdrFnt->lineSpacing;
    }
    gpRdrFnt->x = gpRdrFnt->startX;
    gpRdrFnt->wasQuote = FALSE;
}

/* Breaks a string of 8-bit characters between words into lines that fit in the window, and draws them there,
 * aligned by `align` (FNT_...). The lines are LINES_OVERLAP closer than their height. x stays, and y ends
 * where one more line would go. A character below the space, other than '\n', hangs it: see the BUG comment.
 * Nothing checks that there are MAX_LINES at most. */
void Fnt_DrawStringInWindow(u8 align, const char *string, int now) {
    sFntLine lines[MAX_LINES];
    u8 alignY;
    u16 line = 0;
    u16 width = gpRdrFnt->windowWidth;
    u16 spaceWidth = gpRdrFnt->letterSpacing +
                     gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[' ']].width * gpRdrFnt->scaleX;
    int i;

    lines[0].width = 0;
    lines[0].numChars = 0;
    lines[0].string = string;
    do {
        const char *word;
        int isNewLine;
        u16 numSpaces = 0;
        u16 spacesWidth;
        u16 wordWidth;
        u16 wordLength;

        while (*string == ' ') {
            string++;
            numSpaces++;
        }
        spacesWidth = spaceWidth * numSpaces;
        wordWidth = 0;
        wordLength = 0;
        word = string;
        if (*string == '\n') {
            isNewLine = TRUE;
            string++;
            word++;
        } else {
            isNewLine = FALSE;
            // BUG: a character below the space, other than '\n', is never skipped, and this loops for ever.
            while ((u8)*string > ' ') {
                wordWidth +=
                    gpRdrFnt->glyphs[gpRdrFnt->glyphOfChar[(u8)*string]].width * gpRdrFnt->scaleX;
                wordWidth += gpRdrFnt->letterSpacing;
                string++;
                wordLength++;
            }
        }
        if (lines[line].width + (spacesWidth + wordWidth) > width || isNewLine) {
            numSpaces = 0;
            spacesWidth = 0;
            if (lines[line].numChars == 0 && !isNewLine) {
                lines[line].string = word;
            } else {
                line++;
                lines[line].width = 0;
                lines[line].numChars = 0;
                lines[line].string = word;
            }
        }
        lines[line].width += spacesWidth + wordWidth;
        lines[line].numChars += numSpaces + wordLength;
    } while (*string);
    line++;
    gpRdrFnt->startX = gpRdrFnt->x;
    gpRdrFnt->y = gpRdrFnt->windowY;
    alignY = FNT_ALIGN_Y(align);
    if (alignY != FNT_TOP) {
        int height = line * (gpRdrFnt->height - LINES_OVERLAP) * gpRdrFnt->scaleY +
                     (line - 1) * gpRdrFnt->lineSpacing;

        if (alignY == FNT_MIDDLE) {
            gpRdrFnt->y += (gpRdrFnt->windowHeight - height) * 0.5;
        } else {
            gpRdrFnt->y += gpRdrFnt->windowHeight - height;
        }
    }
    for (i = 0; i < line; i++) {
        int numChars;

        gpRdrFnt->x = gpRdrFnt->windowX;
        if (FNT_ALIGN_X(align) != FNT_LEFT) {
            if (FNT_ALIGN_X(align) == FNT_CENTER) {
                gpRdrFnt->x += (gpRdrFnt->windowWidth - lines[i].width) * 0.5;
            } else {
                gpRdrFnt->x += gpRdrFnt->windowWidth - lines[i].width;
            }
        }
        string = lines[i].string;
        for (numChars = lines[i].numChars; numChars > 0; numChars--) {
            Fnt_DrawChar(*string++, now);
        }
        gpRdrFnt->y += (gpRdrFnt->height - LINES_OVERLAP) * gpRdrFnt->scaleY + gpRdrFnt->lineSpacing;
    }
    gpRdrFnt->x = gpRdrFnt->startX;
    gpRdrFnt->wasQuote = FALSE;
}

/* Draws a formatted text in the window, as Fnt_DrawStringInWindow does. The text has to fit in
 * s_fntBuffer: nothing checks it. Never called. */
void Fnt_PrintfInWindow(u8 align, const char *format, ...) {
    va_list args;

    va_start(args, format);
    vsprintf(s_fntBuffer, format, args);
    va_end(args);
    Fnt_DrawStringInWindow(align, s_fntBuffer, FALSE);
}

/* Does nothing. Never called. (prototype name) */
int Rdr_FntPrintf2(f32 scale, int col, int italic, int sx, int sy, const char *format, ...) {
    return 0;
}

/* Does nothing. Never called. (prototype name) */
int Rdr_FntPrintf(void *pFntCtrl, int sx, int sy, const char *format, ...) {
    return 0;
}

/*
 * Returns how wide a text is in the first font of gaPixelSize. Never called.
 * Bug in the original: the arguments after `format` come in registers, but it looks for them in memory.
 * (prototype name)
 */
int Rdr_DebugFntStrlen(void *pFntCtrl, const char *format, ...) {
    int i;
    f32 scale = 1.0f;
    int isSecondFont = FALSE;
    f32 maxWidth = 0.0f;
    f32 width = 0.0f;
    f32 charWidth;
    f32 size = 16.0f;
    int index;

    vsprintf(s_fntBuffer, format, (char *)(&format + 1));
    for (i = 0; i < (int)strlen(s_fntBuffer); i++) {
        char c = s_fntBuffer[i];

        if (c == ' ') {
            charWidth = size * 0.5f;
        } else if (c == '\n') {
            if (width > maxWidth) {
                maxWidth = width;
            }
            width = 0.0f;
            continue;
        } else {
            index = c - ' ';
            if (isSecondFont) {
                index += OLD_FONT_CHARS;
            }
            charWidth = gaPixelSize[index] + 2.0f;
        }
        width += charWidth * scale;
    }
    if (width > maxWidth) {
        maxWidth = width;
    }
    return maxWidth;
}
