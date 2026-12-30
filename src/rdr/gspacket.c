// gspacket.c -- builds the packets that set the state of the GS and draw over the whole screen
//
// Function names are invented unless noted. All but Tex_GetLog2() and Rdr_GifClearVram() return the size of
// the packet in quadwords.

#include "common.h"
#include "dma.h"
#include "rdr.h"
#include "texture.h"
#include "sdk/eekernel.h"
#include "sdk/libdma.h"
#include "sdk/libgifpk.h"
#include "sdk/libgraph.h"

// Adds a register to the packet. `n` is how much of it there is, in halves of quadwords.
#define GS_ADD(out, reg, value) { \
    out[n++] = (value); \
    out[n++] = (reg); \
}

// The tag of a packet of registers, and the number of them, which is added at the end. Leaves the size in
// `n`.
#define GS_BEGIN(out)       GS_ADD(out, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 1))
#define GS_END(out) { \
    n /= 2; \
    out[0] |= n - 1; \
}

#define GS_CENTER           (2048 * 16)     // of the GS space, in 1/16 of a pixel

// A color for SCE_GS_RGBAQ; Q is not used
#define GS_COLOR(r, g, b, a)    ((r) | ((g) << 8) | ((b) << 16) | ((a) << 24))

// SCE_GS_SET_SCISSOR, but x is put together in 32 bits
#define GS_SCISSOR(x0, x1, y0, y1)  ((x0) | ((x1) << 16) | ((u64)(y0) << 32) | ((u64)(y1) << 48))

// SCE_GS_SET_TEX0 for a screen: without a palette, and with the alpha and the color of the texture
#define GS_TEX0(address, width, format, widthLog2, heightLog2) \
    SCE_GS_SET_TEX0(address, (width) & 0x3f, format, widthLog2, heightLog2, 1, 1, 0, 0, 0, 0, 0)

// A float as it is
#define FLOAT_BITS(x)       (*(u32 *)&(x))

// Half of a register in a packed packet: two components of a color
#define GIF_RGBAQ_XY(a, b)  ((u64)((a) & 0xff) | ((u64)((b) & 0xff) << 32))

// Which registers a packed packet has for each vertex, the first one in the lowest digit
#define GIF_REGS_RGBAQ_XYZ2     0x51
#define GIF_REGS_AD_XYZ2        0x5e        // RGBAQ by its address, which lets it have the Q
#define GIF_REGS_ST_RGBAQ_XYZ2  0x512
#define GIF_REGS_ST_AD_XYZ2     0x5e2

// In the second half of a packed XYZ2, with the z: this vertex does not draw yet
#define GIF_XYZ2_NO_DRAW        ((u64)0x8000 << 32)

// Bits of SCE_GS_PRIM, beside the primitive
#define GS_PRIM_GOURAUD         0x08        // each vertex has a color of its own
#define GS_PRIM_TEXTURED        0x10
#define GS_PRIM_BLENDED         0x40        // mixed into the screen, as SCE_GS_ALPHA_1 says

// A vertex of Rdr_GifTVertSprite: its texture coordinates are divided by z here
#define GS_ADD_VERTEX(out, vertex, w, z) { \
    f32 x; \
    f32 y; \
    \
    (vertex).u *= (w); \
    (vertex).v *= (w); \
    x = ((vertex).pos.x + g_rdr.sprOffX) * 16.0f + 0.5f; \
    y = ((vertex).pos.y + g_rdr.sprOffY) * 16.0f + 0.5f; \
    (out)[0] = ((u64)FLOAT_BITS((vertex).v) << 32) | (u64)FLOAT_BITS((vertex).u); \
    (out)[1] = FLOAT_BITS(w); \
    (out)[2] = (u64)(vertex).color | ((u64)FLOAT_BITS(w) << 32); \
    (out)[3] = SCE_GS_RGBAQ; \
    (out)[4] = (u64)((int)x & 0xffff) | ((u64)((int)y & 0xffff) << 32); \
    (out)[5] = (z); \
}

// The corners of the screen
#define GS_LEFT(rdr)        (GS_CENTER - ((rdr)->drawWd << 3))
#define GS_TOP(rdr)         (GS_CENTER - ((rdr)->drawHt << 3))
#define GS_RIGHT(rdr)       (GS_CENTER + ((rdr)->drawWd << 3))
#define GS_BOTTOM(rdr)      (GS_CENTER + ((rdr)->drawHt << 3))

static u32 maxnX = 4;                       // columns and rows of Rdr_GifFSWaterRipple
static u32 maxnY = 256;
f32 gOnef __attribute__((aligned(16))) = 1.0f;  // nothing uses it, as in the prototype (prototype name)

/* The power of two for a size of a texture. Some are not one, and get the next, but for 66, which gets that
   of 64. The rest get 10. */
int Tex_GetLog2(int size) {
    switch (size) {
        case 1:
            return 0;
        case 2:
            return 1;
        case 4:
            return 2;
        case 8:
            return 3;
        case 16:
            return 4;
        case 32:
            return 5;
        case 64:
            return 6;
        case 128:
            return 7;
        case 256:
            return 8;
        case 512:
            return 9;
        case 1024:
            return 10;
        // Those that are not a power of two
        case 30:
            return 5;
        case 40:
        case 60:
        case 66:
            return 6;
        case 80:
        case 112:
        case 120:
            return 7;
        case 160:
        case 224:
        case 240:
            return 8;
        case 320:
        case 480:
            return 9;
        case 640:
            return 10;
        default:
            return 10;
    }
}

/* Sets the state that every frame starts with. (prototype name) */
u32 Rdr_GifDefState(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_SCISSOR_1, GS_SCISSOR(3, g_rdr.drawWd - 3, 3, (u64)g_rdr.drawHt - 3));
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    GS_ADD(out, SCE_GS_FOGCOL, GS_COLOR(g_rdr.fogR, g_rdr.fogG, g_rdr.fogB, 0));
    GS_END(out);
    return n;
}

/* Sets the state for triangles that write the alpha of the screen and leave its color as it is: no texture,
   and the usual depth test. It does not protect the depth. Never called. (prototype name) */
u32 Rdr_GifShadowState(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_SCISSOR_1, GS_SCISSOR(3, g_rdr.drawWd - 3, 3, (u64)g_rdr.drawHt - 3));
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 1, 1, 0, 0, 0, 1, 2));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(2, 2, 2, 1, 0));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_TRI, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_END(out);
    return n;
}

/* Writes 128 in the alpha of the whole screen; its color stays as it is. Never called. (prototype name) */
u32 Rdr_GifDestAlphaFill(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(2, 2, 2, 1, 0));
    GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 0, 0, 128));
    GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr), GS_TOP(&g_rdr), 0));
    GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_RIGHT(&g_rdr), GS_BOTTOM(&g_rdr), 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_END(out);
    return n;
}

/* Darkens the whole screen to half. Never called. (prototype name) */
u32 Rdr_GifFadeScreen(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 2, 0, 2, 0));
    GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(0, 0, 0, 64));
    GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr), GS_TOP(&g_rdr), 0));
    GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_RIGHT(&g_rdr), GS_BOTTOM(&g_rdr), 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_END(out);
    return n;
}

/* Writes 40 in the alpha of the screen where the image of the shadows (shadFBP) has no alpha bit, in strips,
   and leaves its color as it is. Never called. (prototype name) */
u32 Rdr_GifCopyShadow(u64 *out) {
    u32 n = 0;
    u32 i;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(40, 0, 128));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEX0_1,
           GS_TEX0(gRdr_FsAA.shadFBP << 5, gRdr_FsAA.drawWd / 64, SCE_GS_PSMCT16S, 10, 10));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 4, 40, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(2, 2, 2, 1, 0));
    for (i = 0; i < 640 / 64; i++) {
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV((i * 64) << 4, 0));
        GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 128, 128, 128));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + ((i * 64) << 4), GS_TOP(&g_rdr), 0));
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(((i + 1) * 64) << 4, gRdr_FsAA.drawHt << 4));
        GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 128, 128, 128));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + (((i + 1) * 64) << 4), GS_BOTTOM(&g_rdr), 0));
    }
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_END(out);
    return n;
}

/* Puts the shadows on the screen, in strips: takes 50 / 128 of its color away where their image (shadFBP) is
   not 0. (prototype name) */
u32 Rdr_GifModulateShadow(u64 *out) {
    u32 n = 0;
    u32 i;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(50, 1, 50));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEX0_1,
           GS_TEX0(gRdr_FsAA.shadFBP << 5, gRdr_FsAA.drawWd / 64, SCE_GS_PSMCT16S, 10, 10));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1) | (g_rdr.alphaRef << 4));
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(2, 1, 0, 1, 0));
    for (i = 0; i < 640 / 32; i++) {
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV((i * 32) << 4, 0));
        GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 128, 128, 128));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + ((i * 32) << 4), GS_TOP(&g_rdr), 0));
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(((i + 1) * 32) << 4, gRdr_FsAA.drawHt << 4));
        GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 128, 128, 128));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + (((i + 1) * 32) << 4), GS_BOTTOM(&g_rdr), 0));
    }
    GS_END(out);
    return n;
}

/* Multiplies the color of the screen by its own alpha, where 128 is 1, in strips. The texture is the screen
   itself, and only its alpha counts. Never called. (prototype name) */
u32 Rdr_GifDestAlphaOverlay(u64 *out) {
    u32 n = 0;
    u32 i;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEX0_1,
           GS_TEX0(gRdr_FsAA.drawFBP << 5, gRdr_FsAA.drawWd / 64, gRdr_FsAA.drawPSM, 10, 10));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 2, 1, 2, 0));
    for (i = 0; i < 640 / 64; i++) {
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV((i * 64) << 4, 0));
        GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 128, 128, 128));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + ((i * 64) << 4), GS_TOP(&g_rdr), 0));
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(((i + 1) * 64) << 4, gRdr_FsAA.drawHt << 4));
        GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(128, 128, 128, 128));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + (((i + 1) * 64) << 4), GS_BOTTOM(&g_rdr), 0));
    }
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_END(out);
    return n;
}

/* Writes `alpha` in the alpha of the whole screen, in strips, and leaves its color as it is. Never called.
   (prototype name) */
u32 Rdr_GifDestAlphaFillRect(u64 *out, u8 alpha) {
    u32 n = 0;
    u32 i;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(2, 2, 2, 1, 0));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_RGBAQ, GS_COLOR(0, 0, 0, alpha));
    for (i = 0; i < 640 / 64; i++) {
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + ((i * 64) << 4), GS_TOP(&g_rdr), 0));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + (((i + 1) * 64) << 4), GS_BOTTOM(&g_rdr), 0));
    }
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_TRI, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_END(out);
    return n;
}

/* Draws a texture over the screen from `top` to `bottom`, in columns whose rows wave. (prototype name) */
u32 Rdr_GifFSWaterRipple(u64 *out, const sRdrTexture *texture, u32 color, f32 top, f32 bottom,
                         f32 z0, f32 z1, f32 amplitude) {
    const f32 *waves = g_rdr.texGens->waves;
    u32 i;
    u32 j;
    int u1;
    int u2;
    int v1;
    int v2;
    u32 n = 0;
    int phase1;
    int phase2;
    u32 numColumns = maxnX;
    u32 maxRows = maxnY;
    int textureWidth = texture->width / numColumns;
    int width = g_rdr.drawWd / numColumns;
    f32 end = bottom;
    f32 step = (bottom - top) / maxRows;
    f32 vStart = 0.125f;
    f32 vScale = 0.75f / g_rdr.drawHt;
    f32 height;
    u32 numRows;

    if (step < 1.0f) {
        step = 1.0f;
    }
    height = bottom - top;
    numRows = height / step;
    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_TEXFLUSH, 0);
    GS_ADD(out, SCE_GS_TEX0_1, texture->tex0);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_TRISTRIP, 0, 1, 0, 1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, 1) | (g_rdr.alphaRef << 4));
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 0, 2, 0));
    GS_ADD(out, SCE_GS_RGBAQ, (u64)color);
    phase1 = 0;
    phase2 = 9;
    for (i = 0; i < numColumns; i++) {
        u32 y;
        int last = FALSE;
        f32 columnStep = step;

        u1 = (i * textureWidth) << 4;
        u2 = ((i + 1) * textureWidth) << 4;
        for (j = 0; j < numRows + 2; j++) {
            f32 rowY = top + j * step;

            v1 = (int)((vStart + rowY * vScale + waves[(phase1 + j) & 31] * amplitude)
                       * (int)texture->height) << 4;
            v2 = (int)((vStart + rowY * vScale + waves[(phase2 + j) & 31] * amplitude)
                       * (int)texture->height) << 4;
            if (top + j * step < bottom) {
                y = GS_TOP(&g_rdr) + ((int)(top + j * step) << 4);
            } else {
                y = GS_TOP(&g_rdr) + ((int)end << 4);
                last = TRUE;
            }
            if (j == 0) {
                GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(u1, v1));
                GS_ADD(out, SCE_GS_XYZ3, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + ((i * width) << 4), y, 0));
                GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(u2, v2));
                GS_ADD(out, SCE_GS_XYZ3, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + (((i + 1) * width) << 4), y, 0));
            } else {
                GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(u1, v1));
                GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + ((i * width) << 4), y, 0));
                GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(u2, v2));
                GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(GS_LEFT(&g_rdr) + (((i + 1) * width) << 4), y, 0));
            }
            step *= 1.03f;
            if (last) {
                break;
            }
        }
        step = columnStep;
        phase1 = phase2;
        phase2 += 9;
    }
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 64, 0, 0, 0, 1, 2));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_TRI, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_END(out);
    return n;
}

/*
 * Draws an image in the memory of the GS, in pages at `address`, over a part of the screen `width` wide, and
 * a color over it if there is one. (prototype name)
 */
u32 Rdr_GifGenMip(u64 *out, u32 address, u32 format, u32 textureWidth, u32 textureHeight, u32 width,
                  u32 height, u32 color, int add, u32 color2) {
    u32 n = 0;
    u32 imageWidth = (textureWidth + 31) / 32 * 32;
    u32 screenWidth = (width + 31) / 32 * 32;
    u32 numStrips = MAX(imageWidth / 32, screenWidth / 32);
    u32 uStep = (imageWidth << 4) / numStrips;
    u32 xStep = (screenWidth << 4) / numStrips;
    f32 unused = width;                     // stands for something unknown: see below
    u32 i;

    // MATCH-PENDING: the original had one more choice between two ways, somewhere before `if (add)`, and it
    // left no code. `unused` holds its place, because the compiler makes such a choice to turn an unsigned
    // number into a float. Without it the code is three instructions shorter. An `if` with an `else` that
    // sets variables nothing reads gives the same bytes. An `if` alone, an empty one or an assertion that is
    // switched off do not. Nothing says what it was.
    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_TEXFLUSH, 0);
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(128, 0, 128));
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    GS_ADD(out, SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEX0_1,
           SCE_GS_SET_TEX0(address << 5, ((textureWidth + 63) / 64) & 0x3f, format, Tex_GetLog2(textureWidth),
                           Tex_GetLog2(textureHeight), 0, 0, 0, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    if (add) {
        GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, 128));
    } else {
        GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    }
    GS_ADD(out, SCE_GS_RGBAQ, (u64)color);
    for (i = 0; i < numStrips; i++) {
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(i * uStep, 0));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_CENTER - 8 - (width << 3) + i * xStep, GS_CENTER - 8 - (height << 3), 0));
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV((i + 1) * uStep, textureHeight << 4));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_CENTER - 8 - (width << 3) + (i + 1) * xStep,
                              GS_CENTER - 8 + (height << 3), 0));
    }
    if (color2) {
        GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 0, 0, 1, 0, 0, 0, 0));
        GS_ADD(out, SCE_GS_FBA_1, 1);
        GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 0, 2, 2, 128));
        GS_ADD(out, SCE_GS_RGBAQ, (u64)color2);
        for (i = 0; i < numStrips; i++) {
            GS_ADD(out, SCE_GS_XYZ2,
                   SCE_GS_SET_XYZ(GS_CENTER - (width << 3) + i * xStep, GS_CENTER - (height << 3), 0));
            GS_ADD(out, SCE_GS_XYZ2,
                   SCE_GS_SET_XYZ(GS_CENTER - (width << 3) + (i + 1) * xStep, GS_CENTER + (height << 3), 0));
        }
    }
    GS_ADD(out, SCE_GS_CLAMP_1, 0);
    GS_END(out);
    return n;
}

/* Multiplies the color of a part of the screen by the alpha of `color`, where 128 is 1. The rest of `color`
   does not count. Sic: with `isCoarse`, only the left half is covered. (prototype name) */
u32 Rdr_GifFsModulate(u64 *out, u32 color, u32 width, u32 height) {
    u32 n = 0;
    u32 numStrips = width / 32;
    u32 xStep = (width << 4) / numStrips;
    u32 i;

    if (g_rdr.fsEffect.isCoarse && width > 320) {
        numStrips = width / 64;
    }
    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_FBA_1, 1);
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 2, 0, 2, 0));
    GS_ADD(out, SCE_GS_TEXFLUSH, 0);
    GS_ADD(out, SCE_GS_RGBAQ, (u64)color);
    for (i = 0; i < numStrips; i++) {
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_CENTER - (width << 3) + i * xStep, GS_CENTER - (height << 3), 0));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_CENTER - (width << 3) + (i + 1) * xStep, GS_CENTER + (height << 3), 0));
    }
    GS_END(out);
    return n;
}

/* Draws an image in the memory of the GS over the screen, `margin` pixels larger than it on every side.
   Sic: with `isCoarse`, only the left half of it. (prototype name) */
u32 Rdr_GifFsOverlay(u64 *out, u32 address, u32 format, u32 textureWidth, u32 textureHeight, u32 color,
                     int add, u32 margin) {
    u32 n = 0;
    u32 numStrips = 20;
    u32 uStep = (textureWidth << 4) / numStrips;
    u32 left = GS_LEFT(&g_rdr);
    u32 right = GS_RIGHT(&g_rdr);
    u32 top = GS_TOP(&g_rdr);
    u32 bottom = GS_BOTTOM(&g_rdr);
    u32 xStep;
    u32 i;

    if (margin) {
        left -= margin << 4;
        right += margin << 4;
        top -= margin << 4;
        bottom += margin << 4;
    }
    xStep = (right - left) / numStrips;
    if (g_rdr.fsEffect.isCoarse) {
        numStrips = 10;
    }
    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_ADD(out, SCE_GS_TEXFLUSH, 0);
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(128, 0, 128));
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    GS_ADD(out, SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEX0_1,
           SCE_GS_SET_TEX0(address << 5, ((textureWidth + 63) / 64) & 0x3f, format, Tex_GetLog2(textureWidth),
                           Tex_GetLog2(textureHeight), 0, 0, 0, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    if (add) {
        GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, 128));
    } else {
        GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    }
    GS_ADD(out, SCE_GS_RGBAQ, (u64)color);
    for (i = 0; i < numStrips; i++) {
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV(i * uStep, 0));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(left + i * xStep, top, 0));
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV((i + 1) * uStep, textureHeight << 4));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(left + (i + 1) * xStep, bottom, 0));
    }
    GS_ADD(out, SCE_GS_CLAMP_1, 0);
    GS_END(out);
    return n;
}

/* Copies bits 8 to 15 of the depth of each pixel to its alpha, on the screen. Both images are taken as of 16
   bits, where the columns of 8 pixels are in turn the low and the high halves of the pixels.
   (prototype name) */
u32 Rdr_GifMoveG2A(u64 *out) {
    u32 n = 0;
    u32 numStrips = g_rdr.drawWd / 8;
    u32 uStep = (g_rdr.drawWd << 4) / numStrips;
    u32 left = GS_LEFT(&g_rdr);
    u32 right = GS_RIGHT(&g_rdr);
    u32 top = GS_TOP(&g_rdr);
    u32 bottom = GS_CENTER + ((g_rdr.drawHt * 3) << 3);
    u32 xStep = (right - left) / numStrips;
    u32 i;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_FRAME_1,
           (u64)(gRdr_FsAA.drawFBP | ((gRdr_FsAA.drawWd / 64) << 16) | (SCE_GS_PSMCT16 << 24))
           | ((u64)0x3fff << 32));
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    GS_ADD(out, SCE_GS_DTHE, 0);
    GS_ADD(out, SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(3, g_rdr.drawWd - 3, 3, g_rdr.drawHt * 2 - 3));
    GS_ADD(out, SCE_GS_TEXFLUSH, 0);
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
    GS_ADD(out, SCE_GS_TEX1_1, 0);
    GS_ADD(out, SCE_GS_TEX0_1,
           SCE_GS_SET_TEX0(gRdr_FsAA.zFBP << 5, gRdr_FsAA.drawWd / 64, SCE_GS_PSMZ16, 10, 10, 1, 1, 0,
                           0, 0, 0, 0));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(255, 255, 255, 255, 0x3f800000));
    for (i = 0; i < numStrips; i += 2) {
        GS_ADD(out, SCE_GS_UV, (u64)((i * uStep + 8) | (8 << 16)));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(left + 128 + i * xStep, top, 0));
        GS_ADD(out, SCE_GS_UV, SCE_GS_SET_UV((i + 1) * uStep + 8, ((g_rdr.drawHt * 2) << 4) + 8));
        GS_ADD(out, SCE_GS_XYZ2, SCE_GS_SET_XYZ(left + 128 + (i + 1) * xStep, bottom, 0));
    }
    GS_ADD(out, SCE_GS_FRAME_1,
           (u64)(gRdr_FsAA.drawFBP | ((gRdr_FsAA.drawWd / 64) << 16) | (gRdr_FsAA.drawPSM << 24)));
    GS_ADD(out, SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(3, g_rdr.drawWd - 3, 3, g_rdr.drawHt - 3));
    GS_END(out);
    return n;
}

/* Mixes `color` into the screen where what is there is farther than 0x7fff in the depth buffer: all of it
   where the alpha of the screen is 0, and none where it is 128. Called after Rdr_GifMoveG2A(). Sic: with
   `isCoarse`, only the left half is covered. (prototype name) */
u32 Rdr_GifFogRGBA(u64 *out, u32 color) {
    u32 n = 0;
    u32 width = gRdr_FsAA.drawWd;
    u32 height = gRdr_FsAA.drawHt;
    u32 numStrips = width / 32;
    u32 xStep = (width << 4) / numStrips;
    u32 i;

    if (g_rdr.fsEffect.isCoarse && width > 320) {
        numStrips = width / 64;
    }
    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_ADD(out, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 0, 0, 1, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 3));
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 0, 1, 0, 0));
    GS_ADD(out, SCE_GS_RGBAQ, (u64)color | ((u64)0x3f800000 << 32));
    for (i = 0; i < numStrips; i++) {
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_CENTER - (width << 3) + i * xStep, GS_CENTER - (height << 3), 0x7fff));
        GS_ADD(out, SCE_GS_XYZ2,
               SCE_GS_SET_XYZ(GS_CENTER - (width << 3) + (i + 1) * xStep, GS_CENTER + (height << 3), 0x7fff));
    }
    GS_END(out);
    return n;
}

/* Lets the depth buffer be written. Never called. (prototype name) */
u32 Rdr_GifZWriteOn(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
    GS_END(out);
    return n;
}

/* An empty packet. (prototype name) */
u32 Rdr_GifFlush(u64 *out) {
    u32 n = 0;

    GS_ADD(out, 0, SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 0));
    return n / 2;
}

/* Leaves the alpha that is drawn as it is. (prototype name) */
u32 Rdr_GifResetFBA(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_FBA_1, 0);
    GS_END(out);
    return n;
}

/* Protects the depth buffer. Never called. (prototype name) */
u32 Rdr_GifZWriteOff(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
    GS_END(out);
    return n;
}

/* Sets the state for mixing colors by their alpha. Never called. (prototype name) */
u32 Rdr_GifLineState(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_SCISSOR_1, GS_SCISSOR(3, g_rdr.drawWd - 3, 3, (u64)g_rdr.drawHt - 3));
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 1, 0, 0, 0, 1, 2));
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    GS_END(out);
    return n;
}

/* Sets the state for adding colors. Never called. (prototype name) */
u32 Rdr_GifLineStateAdd(u64 *out) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_SCISSOR_1, GS_SCISSOR(3, g_rdr.drawWd - 3, 3, (u64)g_rdr.drawHt - 3));
    GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
    GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 0, 1, 0));
    GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 5, 1, 0, 0, 0, 1, 2));
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    GS_END(out);
    return n;
}

/* Selects a texture that repeats. (prototype name) */
u32 Rdr_GifTex(u64 *out, const sRdrTexture *texture) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_TEX0_1, texture->tex0);
    GS_ADD(out, SCE_GS_CLAMP_1, 0);
    GS_END(out);
    return n;
}

/* Selects a texture that does not repeat: past its edges, the texels of the edge go on. (invented name) */
u32 Rdr_GifTexClamp(u64 *out, const sRdrTexture *texture) {
    u32 n = 0;

    GS_BEGIN(out);
    GS_ADD(out, SCE_GS_TEX0_1, texture->tex0);
    GS_ADD(out, SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0));
    GS_END(out);
    return n;
}

/* Selects one of the images of the screen. (prototype name) */
u32 Rdr_GifTexImm(u64 *out, u32 screen) {
    u32 n = 0;
    u32 address;
    u32 format;
    u32 width;
    u32 height;

    GS_BEGIN(out);
    address = g_rdr.texGens->scrnFBP[screen];
    format = g_rdr.texGens->scrnPSM[screen];
    width = g_rdr.texGens->widths[screen];
    height = g_rdr.texGens->heights[screen];
    GS_ADD(out, SCE_GS_TEX0_1,
           SCE_GS_SET_TEX0(address << 5, ((width + 63) / 64) & 0x3f, format, Tex_GetLog2(width),
                           Tex_GetLog2(height), 0, 0, 0, 0, 0, 0, 0));
    GS_ADD(out, SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0));
    GS_END(out);
    return n;
}

/* Sets the primitive of the vertices that follow: with a texture, mixed by their alpha. (prototype name) */
u32 Rdr_GifPrim(u64 *out, int primitive) {
    out[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    out[1] = SCE_GS_PRIM;
    out[2] = primitive | GS_PRIM_GOURAUD | GS_PRIM_TEXTURED | GS_PRIM_BLENDED;
    out[3] = 0;
    return 2;
}

/* Sets the primitive of the vertices that follow: without a texture, mixed by their alpha. Never called.
   (prototype name) */
u32 Rdr_GifPrimNoTex(u64 *out, int primitive) {
    out[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    out[1] = SCE_GS_PRIM;
    out[2] = primitive | GS_PRIM_GOURAUD | GS_PRIM_BLENDED;
    out[3] = 0;
    return 2;
}

/* Sets the primitive of the vertices that follow: without a texture, and not mixed. Never called. (prototype
   name) */
u32 Rdr_GifPrimNoTexNoAlpha(u64 *out, int primitive) {
    out[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    out[1] = SCE_GS_PRIM;
    out[2] = primitive | GS_PRIM_GOURAUD;
    out[3] = 0;
    return 2;
}

/* A vertex with a color. Never called. (prototype name) */
u32 Rdr_GifVert(u64 *out, int last, f32 x, f32 y, f32 z, u8 red, u8 green, u8 blue, u8 alpha) {
    u16 fixedX;
    u16 fixedY;
    u64 fixedZ;

    out[0] = SCE_GIF_SET_TAG(1, last, 0, 0, 0, 2);
    out[1] = GIF_REGS_RGBAQ_XYZ2;
    out[2] = GIF_RGBAQ_XY(red, green);
    out[3] = GIF_RGBAQ_XY(blue, alpha);
    fixedX = x * 16.0f;
    fixedY = y * 16.0f;
    fixedZ = (int)(z * 16.0f);
    out[4] = fixedX | ((u64)fixedY << 32);
    out[5] = fixedZ;
    return 3;
}

/* Two vertices. BUG: both have the first color, and `color2` is not used. Never called. (prototype name) */
u32 Rdr_GifVertLine(u64 *out, int last, f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2, u32 color1,
                    u32 color2) {
    u16 fixedX1;
    u16 fixedY1;
    u16 fixedX2;
    u16 fixedY2;
    u64 z;
    u64 bitsZ1;
    u64 bitsZ2;

    out[0] = SCE_GIF_SET_TAG(2, last, 0, 0, 0, 2);
    out[1] = GIF_REGS_AD_XYZ2;
    bitsZ1 = FLOAT_BITS(z1);
    out[2] = (u64)color1 | (bitsZ1 << 32);
    out[3] = SCE_GS_RGBAQ;
    fixedX1 = x1 * 16.0f;
    fixedY1 = y1 * 16.0f;
    z = (u32)z1;
    out[4] = fixedX1 | ((u64)fixedY1 << 32);
    out[5] = z;
    bitsZ2 = FLOAT_BITS(z2);
    out[6] = (u64)color1 | (bitsZ2 << 32);
    out[7] = SCE_GS_RGBAQ;
    fixedX2 = x2 * 16.0f;
    fixedY2 = y2 * 16.0f;
    z = (u32)z2;
    out[8] = fixedX2 | ((u64)fixedY2 << 32);
    out[9] = z;
    return 5;
}

/* A vertex with a color. (prototype name) */
u32 Rdr_GifVertPoint(u64 *out, int last, f32 x, f32 y, f32 z, u32 color) {
    u16 fixedX;
    u16 fixedY;
    u64 fixedZ;
    u64 bitsZ;

    out[0] = SCE_GIF_SET_TAG(1, last, 0, 0, 0, 2);
    out[1] = GIF_REGS_AD_XYZ2;
    bitsZ = FLOAT_BITS(z);
    out[2] = (u64)color | (bitsZ << 32);
    out[3] = SCE_GS_RGBAQ;
    fixedX = x * 16.0f;
    fixedY = y * 16.0f;
    fixedZ = (int)z;
    out[4] = fixedX | ((u64)fixedY << 32);
    out[5] = fixedZ;
    return 3;
}

/* A vertex with a color and a texture. Never called. (prototype name) */
u32 Rdr_GifTVert(u64 *out, int last, f32 x, f32 y, f32 z, f32 s, f32 t, f32 q, u8 red, u8 green,
                 u8 blue, u8 alpha) {
    u32 bitsS;
    u32 bitsT;
    u16 fixedX;
    u16 fixedY;
    u64 fixedZ;

    out[0] = SCE_GIF_SET_TAG(1, last, 0, 0, 0, 3);
    out[1] = GIF_REGS_ST_RGBAQ_XYZ2;
    bitsS = FLOAT_BITS(s);
    bitsT = FLOAT_BITS(t);
    out[2] = ((u64)bitsT << 32) | bitsS;
    out[3] = FLOAT_BITS(q);
    out[4] = GIF_RGBAQ_XY(red, green);
    out[5] = GIF_RGBAQ_XY(blue, alpha);
    fixedX = x * 16.0f;
    fixedY = y * 16.0f;
    fixedZ = (int)z;
    out[6] = fixedX | ((u64)fixedY << 32);
    out[7] = fixedZ;
    return 4;
}

/* Draws a quad: places in pixels from the top left corner of the screen, and the textures divided by z here:
   they are changed in `quad` too. (prototype name) */
u32 Rdr_GifTVertSprite(u64 *out, int last, sPrimQuad *quad) {
    f32 w;
    int z;

    out[0] = SCE_GIF_SET_TAG(4, last, 0, 0, 0, 3);
    out[1] = GIF_REGS_ST_AD_XYZ2;
    w = 1.0f / quad->vertices[0].pos.z;
    z = w * (DEPTH_SCALE * 16.0f);
    GS_ADD_VERTEX(&out[2], quad->vertices[0], w, (u64)z | GIF_XYZ2_NO_DRAW);
    GS_ADD_VERTEX(&out[8], quad->vertices[1], w, (u64)z | GIF_XYZ2_NO_DRAW);
    GS_ADD_VERTEX(&out[14], quad->vertices[3], w, z);
    GS_ADD_VERTEX(&out[20], quad->vertices[2], w, z);
    return 13;
}

/* Copies 256 rows of 640 pixels in the memory of the GS, from row 128 of the image at 0xa00 to the image at
   0x3600. Never called. (prototype name) */
u32 Rdr_GifCopyVram(u64 *out) {
    u32 n = 0;

    GS_ADD(out, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1));
    GS_ADD(out, SCE_GS_BITBLTBUF, SCE_GS_SET_BITBLTBUF(0xa00, 10, 0, 0x3600, 10, 0));
    GS_ADD(out, SCE_GS_TRXREG, SCE_GS_SET_TRXREG(640, 256));
    GS_ADD(out, SCE_GS_TRXPOS, SCE_GS_SET_TRXPOS(0, 128, 0, 0, 0));
    GS_ADD(out, SCE_GS_TRXDIR, 2);
    return n / 2;
}

/* Copies 256 rows of 640 pixels in the memory of the GS, from the image at 0x3600 to row 128 of the image at
   0xa00: Rdr_GifCopyVram() the other way. Never called. (prototype name) */
u32 Rdr_GifCopyVramBack(u64 *out) {
    u32 n = 0;

    GS_ADD(out, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1));
    GS_ADD(out, SCE_GS_BITBLTBUF, SCE_GS_SET_BITBLTBUF(0x3600, 10, 0, 0xa00, 10, 0));
    GS_ADD(out, SCE_GS_TRXREG, SCE_GS_SET_TRXREG(640, 256));
    GS_ADD(out, SCE_GS_TRXPOS, SCE_GS_SET_TRXPOS(0, 0, 0, 128, 0));
    GS_ADD(out, SCE_GS_TRXDIR, 2);
    return n / 2;
}

/* Starts sending data to the memory of the GS: `qwc` quadwords that have to follow the packet.
   (prototype name) */
u32 Rdr_GifUploadTex(u64 *out, u32 format, u32 address, u32 width, u32 height, u32 bufferWidth, u32 qwc) {
    out[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    out[1] = SCE_GIF_PACKED_AD;
    out[2] = SCE_GS_SET_BITBLTBUF(0, 0, 0, address >> 8, bufferWidth, format);
    out[3] = SCE_GS_BITBLTBUF;
    out[4] = SCE_GS_SET_TRXREG(width, height);
    out[5] = SCE_GS_TRXREG;
    out[6] = 0;
    out[7] = SCE_GS_TRXPOS;
    out[8] = 0;
    out[9] = SCE_GS_TRXDIR;
    out[10] = (u64)(qwc | 0x8000) | ((u64)2 << 58);
    out[11] = 0;
    return 6;
}

/* Makes the GS see the textures that were sent. (prototype name) */
u32 Rdr_GifFlushTex(u64 *out) {
    out[0] = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
    out[1] = SCE_GIF_PACKED_AD;
    out[2] = 0;
    out[3] = SCE_GS_TEXFLUSH;
    return 2;
}

/* Starts sending data to the memory of the GS: `qwc` quadwords that have to follow the packet. As
   Rdr_GifUploadTex(), which always says that they are the last ones; here `last` says it. (prototype name) */
u32 Rdr_GifUploadTexPath3(u64 *out, u32 last, u32 format, u32 address, u32 width, u32 height,
                          u32 bufferWidth, u32 qwc) {
    out[0] = SCE_GIF_SET_TAG(4, 0, 0, 0, 0, 1);
    out[1] = SCE_GIF_PACKED_AD;
    out[2] = SCE_GS_SET_BITBLTBUF(0, 0, 0, address >> 8, bufferWidth, format);
    out[3] = SCE_GS_BITBLTBUF;
    out[4] = SCE_GS_SET_TRXREG(width, height);
    out[5] = SCE_GS_TRXREG;
    out[6] = 0;
    out[7] = SCE_GS_TRXPOS;
    out[8] = 0;
    out[9] = SCE_GS_TRXDIR;
    out[10] = (u64)qwc | ((u64)last << 15) | ((u64)2 << 58);
    out[11] = 0;
    return 6;
}

/* Sets a GS_STATE_..., and the primitive: with a texture, unless it is a point or a line, or the state is
   GS_STATE_ADD_WRAP. (prototype name) */
u32 Rdr_GifBpt(u64 *out, u32 state, u32 primitive) {
    u32 n = 0;
    u64 prim = primitive | GS_PRIM_GOURAUD;

    GS_BEGIN(out);
    if (primitive > SCE_GS_PRIM_LINE && state != GS_STATE_ADD_WRAP) {
        prim |= GS_PRIM_TEXTURED;
    }
    GS_ADD(out, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    switch (state) {
        case GS_STATE_OPAQUE:
            GS_ADD(out, SCE_GS_PRIM, prim);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, 2) | (g_rdr.alphaRef << 4));
            GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
            GS_ADD(out, SCE_GS_FBA_1, g_rdr.pRenTexMgr->drawing);
            break;
        case GS_STATE_OPAQUE_ON_TOP:
            GS_ADD(out, SCE_GS_PRIM, prim);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 1));
            break;
        case GS_STATE_ALPHA_MASK:
            GS_ADD(out, SCE_GS_PRIM, prim);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 1, 0, 0, 0, 0, 1, 2) | (g_rdr.alphaRef << 4));
            GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
            GS_ADD(out, SCE_GS_FBA_1, 0);
            break;
        case GS_STATE_ALPHA_MASK_ON_TOP:
            GS_ADD(out, SCE_GS_PRIM, prim);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 1, 0, 0, 0, 0, 1, 1) | (g_rdr.alphaRef << 4));
            break;
        case GS_STATE_BLEND:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, 2));
            break;
        case GS_STATE_BLEND_ON_TOP:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 0));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, 1));
            break;
        case GS_STATE_BLEND_NO_DEPTH:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, 2));
            break;
        case GS_STATE_ADD:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, 128));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 1, 0, 0, 0, 0, 1, 2));
            GS_ADD(out, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 128));
            GS_ADD(out, SCE_GS_FBA_1, g_rdr.pRenTexMgr->drawing);
            break;
        case GS_STATE_ADD_MASKED:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 1, 1, 128));
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(1, 1, 0, 1, 0, 0, 1, 2));
            break;
        case GS_STATE_ADD_WRAP:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 2) | (g_rdr.alphaRef << 4));
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, 128));
            GS_ADD(out, SCE_GS_COLCLAMP, 0);
            break;
        case GS_STATE_SUBTRACT_WRAP:
            GS_ADD(out, SCE_GS_PRIM, prim | GS_PRIM_BLENDED);
            GS_ADD(out, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 1, 0, 0, 0, 0, 1, 2) | (g_rdr.alphaRef << 4));
            GS_ADD(out, SCE_GS_ZBUF_1, SCE_GS_SET_ZBUF(gRdr_FsAA.zFBP, 0, 1));
            GS_ADD(out, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 0, 2, 2, 128));
            GS_ADD(out, SCE_GS_COLCLAMP, 0);
            break;
        // Four more of the prototype, from RDR_PRIM_OPAQUESB to RDR_PRIM_NOZNOCOL. They set nothing else
        case 11:
        case 12:
        case 13:
        case 14:
            break;
    }
    GS_END(out);
    return n;
}

/* Clears the memory of the GS, at once. (prototype name) */
void Rdr_GifClearVram(void) {
    sceGifPacket packet;
    sceDmaChan *channel = sceDmaGetChan(DMAC_GIF);

    sceGifPkInit(&packet, (u_long128 *)SCRATCHPAD);
    sceGifPkReset(&packet);
    sceGifPkAddGsData(&packet, SCE_GIF_SET_TAG(8, 1, 0, 0, 0, 1));
    sceGifPkAddGsData(&packet, SCE_GIF_PACKED_AD);
    sceGifPkAddGsData(&packet, SCE_GS_SET_FRAME(0, 16, 0, 0));
    sceGifPkAddGsData(&packet, SCE_GS_FRAME_1);
    sceGifPkAddGsData(&packet, 0);
    sceGifPkAddGsData(&packet, SCE_GS_XYOFFSET_1);
    sceGifPkAddGsData(&packet, SCE_GS_SET_SCISSOR(0, 1023, 0, 1023));
    sceGifPkAddGsData(&packet, SCE_GS_SCISSOR_1);
    sceGifPkAddGsData(&packet, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    sceGifPkAddGsData(&packet, SCE_GS_TEST_1);
    sceGifPkAddGsData(&packet, SCE_GS_PRIM_SPRITE);
    sceGifPkAddGsData(&packet, SCE_GS_PRIM);
    sceGifPkAddGsData(&packet, SCE_GS_SET_RGBAQ(0, 0, 0, 0, 0x3f800000));
    sceGifPkAddGsData(&packet, SCE_GS_RGBAQ);
    sceGifPkAddGsData(&packet, 0);
    sceGifPkAddGsData(&packet, SCE_GS_XYZF2);
    sceGifPkAddGsData(&packet, SCE_GS_SET_XYZ(1023 << 4, 1023 << 4, 0));
    sceGifPkAddGsData(&packet, SCE_GS_XYZF2);
    sceGifPkTerminate(&packet);
    sceDmaSendN(channel, (void *)((u32)packet.pBase | DMA_IN_SCRATCHPAD), sceGifPkSize(&packet));
    sceGsSyncPath(0, 0);
}
