// flare.c -- drawing to a texture, and the flare of the sun on the lens
//
// Names are invented unless noted.

#include "common.h"
#include "camera.h"
#include "dma.h"
#include "mat.h"
#include "prim.h"
#include "rdr.h"
#include "res.h"
#include "texture.h"
#include "vec.h"
#include "sdk/eetypes.h"
#include "sdk/libgifpk.h"
#include "sdk/libgraph.h"

#define TARGET_PAGE         400             // what the models are drawn to
#define TARGET_ADDRESS      (TARGET_PAGE * 32)

#define FLARE_WIDE          3               // the texture of a part that goes from side to side of the screen
#define FLARE_GS_STATE      GS_STATE_ADD
#define FLARE_FAR           1500.0f         // pixels: nothing is drawn out of this
#define FLARE_MIN           0.001f          // too dark to see
#define GLARE_RADIUS        70.0f           // pixels from the center where the glare ends

// A part of the flare
typedef struct {
    u32 texture;                            // in sRdrRenTexMgr.flareTextures
    u8  alpha;                              // not used
    u8  red;
    u8  green;
    u8  blue;
    f32 size;                               // half of the side, in pixels
    f32 distance;                           // from the center of the screen: 1 is where the sun is
    u32 unk10;
} sFlarePart;

static char gLFTexNames[NUM_FLARE_TEXTURES][30] = {
    "Lensflare1_sp.tex", "Lensflare2_sp.tex", "Lensflare3_sp.tex", "Lensflare4_sp.tex",
    "Lensflare6_sp.tex", "Lensflare6_sp.tex", "Lensflare7_sp.tex", "Lensflare8_sp.tex"
};

// The parts of the flare, on the line from the sun through the center of the screen (prototype name)
sFlarePart gLFElements[] = {
    { 0, 255, 80, 70, 20, 65.0f, 1.0f },
    { 0, 255, 50, 60, 40, 80.0f, 1.0f },
    { 0, 255, 50, 50, 150, 140.0f, 0.5f },
    { 1, 255, 20, 10, 0, 60.0f, 1.0f },
    { 2, 255, 6, 5, 0, 60.0f, 1.5f },
    { 2, 255, 15, 7, 2, 170.0f, -2.5f },
    { 5, 255, 0, 20, 0, 32.0f, 0.7f },
    { 5, 255, 40, 0, 0, 48.0f, -0.5f },
    { 5, 255, 0, 100, 255, 3.0f, 0.1f },
    { 7, 255, 0, 30, 0, 25.0f, 0.55f },
    { 7, 255, 50, 0, 0, 18.0f, -0.2f }
};

// What is at the sun when it is near the center of the screen (prototype name)
sFlarePart gLFElements2[] = {
    { 0, 255, 250, 190, 110, 500.0f, 1.0f },
    { 1, 255, 70, 50, 10, 450.0f, 1.0f },
    { 6, 255, 40, 30, 10, 300.0f, 1.0f },
    { 3, 255, 250, 150, 0, 20.0f, 1.0f }
};

u32 gNumLF = sizeof(gLFElements) / sizeof(sFlarePart);          // (prototype name)
u32 gNumLF2 = sizeof(gLFElements2) / sizeof(sFlarePart);        // (prototype name)

sRdrRenTexMgr gRdrRenTexMgr;

static sPrimQuad s_quad;

/* Sets up what models are drawn to. */
void DrawTex_Init(void) {
    sRdrRenTexMgr *targets = &gRdrRenTexMgr;

    g_rdr.pRenTexMgr = targets;
    targets->drawing = FALSE;
}

/* Starts building packets in the place of those of the frame before the last. */
void DrawTex_BeginFrame(void) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sRdrRenTexMgr *targets = &gRdrRenTexMgr;

    targets->numDrawn = 0;
    targets->packet = targets->packets[half];
}

/* Makes room in the memory of the GS for textures that will be drawn to. (prototype name) */
void Rdr_RenTexStartAll(int numTextures, int width, int height) {
    int used = width * height * numTextures;

    used += width * height * 4;
    TexMan_SetMemory(TEXMAN_START + used, TEXMAN_END);
}

/* Gives back the room that Rdr_RenTexStartAll() makes. (prototype name) */
void Rdr_RenTexEndAll(void) {
    TexMan_SetMemory(TEXMAN_START, TEXMAN_END);
}

// A GS packet that a function builds
#define ADD_PACKET(build) { \
    qwc = build(gsPacket->data); \
    Dma_AddDirect(&g_rdr.dmaList, gsPacket, qwc); \
    gsPacket += qwc; \
    numQwords += qwc; \
}

/* Makes what follows be drawn to a texture, with a depth buffer after it. */
void DrawTex_Begin(u32 format, u32 width, u32 height, int depthTest, u32 noDepthWrite, int clear, u8 red,
                   u8 green, u8 blue, u8 alpha) {
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sDrawTexPacket *packet;
    sQword *gsPacket;
    u32 pixelSize;
    u32 depthAddress;
    u32 numQwords;
    u32 qwc;

    gRdrRenTexMgr.texture.width = width;
    gRdrRenTexMgr.texture.height = height;
    packet = gRdrRenTexMgr.packet;
    gRdrRenTexMgr.format = format;
    gRdrRenTexMgr.width = width;
    gRdrRenTexMgr.height = height;

    pixelSize = format == SCE_GS_PSMCT32 ? 4 : 2;
    depthAddress = width * height * pixelSize / 8192 + TARGET_PAGE;
    gRdrRenTexMgr.depthAddress = gRdr_FsAA.zFBP;
    rdr->zFBP = depthAddress;
    gRdr_FsAA.zFBP = depthAddress;

    packet->fba = 0;
    packet->fbaAddr = SCE_GS_FBA_1;
    sceGsSetDefDrawEnv(&packet->drawEnv, format, width, height, depthTest, SCE_GS_PSMZ32);
    packet->drawEnv.frame1.FBP = TARGET_PAGE;
    packet->drawEnv.zbuf1 = (u64)depthAddress | ((u64)noDepthWrite << 32);
    *(u_long128 *)&packet->tag = 0;
    packet->tag.NLOOP = clear ? 15 : 9;
    packet->tag.EOP = 1;
    packet->tag.NREG = 1;
    packet->tag.REGS0 = SCE_GIF_PACKED_AD;
    sceGsSetDefClear(&packet->clear, depthTest, 2048 - width / 2, 2048 - height / 2, width, height, red,
                     green, blue, alpha, 0);
    packet->drawEnv.scissor1 = SCE_GS_SET_SCISSOR(0, width, 0, height);
    packet->drawEnv.dthe.DTHE = 1;

    gsPacket = rdr->gsPackets[half] + rdr->numGsQwords[half];
    numQwords = 0;
    ADD_PACKET(Rdr_GifFlush);
    ADD_PACKET(Rdr_GifFlushTex);
    // BUG: with its tag and with `clear`, the packet has 16 quadwords. The last one, where sceGsSetDefClear()
    // puts the test back, is not sent.
    Dma_AddDirect(&g_rdr.dmaList, packet, 15);
    ADD_PACKET(Rdr_GifFlush);
    ADD_PACKET(Rdr_GifFlushTex);
    rdr->numGsQwords[half] += numQwords;
    gRdrRenTexMgr.drawing = TRUE;
}

/* Goes back to the screen, and makes a texture out of what was drawn. */
void DrawTex_End(void) {
    sRdrTexture *texture;
    u32 qwc;
    u32 numQwords;
    sRdr *rdr;
    sQword *gsPacket;
    u32 half;
    sRdrRenTexMgr *targets;
    sTexMan *texMan = &gRdrTexMan;          // the bytes need its address made here, before the calls

    // MATCH-PENDING: the original had a statement here that did nothing (line 325 of Rdr_RenTexEnd in the
    // prototype, which is the same code). It read `texture`, or a member after it: the bytes keep the base of
    // that address, `li 0x8000; addu`, and nothing else. The empty `if` below holds its place. Which member,
    // and what was done with it, is not known: any test of it gives these bytes, but for a comparison with 1,
    // and so does turning it into a float that nothing uses. An assertion that is switched off does not, if
    // it leaves only an expression
    rdr = &g_rdr;
    half = rdr->frame & 1;
    targets = &gRdrRenTexMgr;
    if (!targets->drawing) {
        // stands for that statement: see above
    }
    gsPacket = rdr->gsPackets[half] + rdr->numGsQwords[half];
    numQwords = 0;
    ADD_PACKET(Rdr_GifFlush);
    ADD_PACKET(Rdr_GifFlushTex);
    Dma_AddDirect(&g_rdr.dmaList, &gRdr_FsAA.backEnv, SCREEN_ENV_QWC);
    ADD_PACKET(Rdr_GifFlush);
    ADD_PACKET(Rdr_GifFlushTex);
    rdr->numGsQwords[half] += numQwords;
    texture = &targets->texture;
    texture->tex0 = SCE_GS_SET_TEX0(TARGET_ADDRESS, MAX(targets->width / 64, 1), targets->format,
                                    Tex_GetLog2(targets->width), Tex_GetLog2(targets->height),
                                    1, 0, 0, 0, 0, 0, 1);
    texture->loadCount = texMan->loadCount;
    rdr->zFBP = targets->depthAddress;
    gRdr_FsAA.zFBP = targets->depthAddress;
    targets->packet++;
    targets->numDrawn++;
    targets->drawing = FALSE;
}

/* Loads the textures of the flare. */
void Flare_Init(void) {
    u32 i;

    for (i = 0; i < 8; i++) {
        void *phys;

        gRdrRenTexMgr.flareTextures[i] = Res_Load(gLFTexNames[i], NULL, 0, &phys, gLFTexNames[i]);
        Rdr_TexConstruct(gRdrRenTexMgr.flareTextures[i], phys);
        // The prototype has a test without a body here
    }
    s_quad = gPrimBufSpriteIdentity;
    s_quad.gsState = FLARE_GS_STATE;
}

/* Draws the sun, which is `radius` pixels large, and its flare. It comes and goes little by little. */
void Flare_Draw(const sVec3 *pos, f32 radius, f32 scale) {
    static u32 resPending = 0;              // never read (prototype name)
    static u32 offScreen = 0;               // never read (prototype name)
    static u32 isVisible = 0;               // on the screen, and nothing is in front of it (invented name:
                                            // `res` in the prototype)
    static f32 lastIntensity = 0.0f;        // what `brightness` was the last time (prototype name)
    sPrimQuad *quad = &s_quad;
    f32 centerX = g_rdr.sX * 0.5f;
    f32 centerY = g_rdr.sY * 0.5f;
    sVec3 screen;
    sVec3 view;
    f32 brightness;
    f32 distanceSquared;
    u32 color;
    u32 i;

    Camera_Project(&screen, pos);
    Camera_ToView(&view, pos);
    if (view.z < 0.0f || screen.x + radius < 0.0f || screen.x - radius > g_rdr.sX
        || screen.y - radius > g_rdr.sY || screen.y + radius < 0.0f) {
        isVisible = FALSE;
        offScreen = TRUE;
    } else {
        isVisible = TRUE;
        offScreen = FALSE;
        if (screen.x > 0.0f && screen.x < g_rdr.sX && screen.y > 0.0f && screen.y < g_rdr.sY) {
            if (gRdr_FsAA.zread_z > (u32)screen.z) {
                isVisible = FALSE;
            }
        }
    }
    gRdr_FsAA.zread_x = screen.x;
    gRdr_FsAA.zread_y = screen.y;
    gRdr_FsAA.zread_x = MIN(gRdr_FsAA.zread_x, 640);
    gRdr_FsAA.zread_y = MIN(gRdr_FsAA.zread_y, 480);
    resPending = 0;

    brightness = isVisible;
    distanceSquared = (screen.x - centerX) * (screen.x - centerX)
                      + (screen.y - centerY) * (screen.y - centerY);
    brightness *= 1.0f - distanceSquared / (centerX * centerX + centerY * centerY);
    if (brightness > lastIntensity + 0.07f) {
        brightness = lastIntensity + 0.07f;
    } else if (brightness < lastIntensity - 0.07f) {
        brightness = lastIntensity - 0.07f;
    }
    brightness = MIN(brightness, 1.0f);
    lastIntensity = brightness;

    if (screen.x < FLARE_FAR && screen.x > -FLARE_FAR && screen.y < FLARE_FAR && screen.y > -FLARE_FAR
        && screen.z > -1.0f) {
        sVec3 toPoint;
        sVec3 viewPos;
        f32 x = screen.x;
        f32 y = screen.y;

        quad->texture = g_rdr.pRenTexMgr->flareTextures[0];
        color = Color_FromBytes(255, 112, 96, 0);
        quad->vertices[0].color = color;
        quad->vertices[1].color = color;
        quad->vertices[2].color = color;
        quad->vertices[3].color = color;
        Vec3_Subtract(&toPoint, pos, &g_camera->pos);
        Vec3_MulMatTransposed(&viewPos, &toPoint, &g_camera->rot);
        quad->vertices[0].pos.z = viewPos.z;
        // Each square goes around the point, and all its corners are as deep as the first one
        quad->vertices[0].pos.x = x - scale * 22.4f;
        quad->vertices[0].pos.y = y - scale * 22.4f;
        quad->vertices[1].pos.x = x + scale * 22.4f;
        quad->vertices[1].pos.y = y - scale * 22.4f;
        quad->vertices[2].pos.x = x + scale * 22.4f;
        quad->vertices[2].pos.y = y + scale * 22.4f;
        quad->vertices[3].pos.x = x - scale * 22.4f;
        quad->vertices[3].pos.y = y + scale * 22.4f;
        Prim_AddSprite(quad);
        quad->vertices[0].pos.x = x - scale * 28.8f;
        quad->vertices[0].pos.y = y - scale * 28.8f;
        quad->vertices[1].pos.x = x + scale * 28.8f;
        quad->vertices[1].pos.y = y - scale * 28.8f;
        quad->vertices[2].pos.x = x + scale * 28.8f;
        quad->vertices[2].pos.y = y + scale * 28.8f;
        quad->vertices[3].pos.x = x - scale * 28.8f;
        quad->vertices[3].pos.y = y + scale * 28.8f;
        Prim_AddSprite(quad);
        if (scale < 0.9f) {
            color = Color_FromBytes(255, 128, 128, 112);
            quad->vertices[0].color = color;
            quad->vertices[1].color = color;
            quad->vertices[2].color = color;
            quad->vertices[3].color = color;
            quad->vertices[0].pos.x = x - scale * 33.6f;
            quad->vertices[0].pos.y = y - scale * 33.6f;
            quad->vertices[1].pos.x = x + scale * 33.6f;
            quad->vertices[1].pos.y = y - scale * 33.6f;
            quad->vertices[2].pos.x = x + scale * 33.6f;
            quad->vertices[2].pos.y = y + scale * 33.6f;
            quad->vertices[3].pos.x = x - scale * 33.6f;
            quad->vertices[3].pos.y = y + scale * 33.6f;
            Prim_AddSprite(quad);
            quad->vertices[0].pos.x = x - scale * 30.4f;
            quad->vertices[0].pos.y = y - scale * 30.4f;
            quad->vertices[1].pos.x = x + scale * 30.4f;
            quad->vertices[1].pos.y = y - scale * 30.4f;
            quad->vertices[2].pos.x = x + scale * 30.4f;
            quad->vertices[2].pos.y = y + scale * 30.4f;
            quad->vertices[3].pos.x = x - scale * 30.4f;
            quad->vertices[3].pos.y = y + scale * 30.4f;
            Prim_AddSprite(quad);
        } else {
            f32 darkness = 1.0f - brightness;

            color = Color_FromBytes(255, darkness * 180.0f, darkness * 150.0f, darkness * 30.0f);
            quad->vertices[0].color = color;
            quad->vertices[1].color = color;
            quad->vertices[2].color = color;
            quad->vertices[3].color = color;
            quad->vertices[0].pos.x = x - scale * 44.8f;
            quad->vertices[0].pos.y = y - scale * 44.8f;
            quad->vertices[1].pos.x = x + scale * 44.8f;
            quad->vertices[1].pos.y = y - scale * 44.8f;
            quad->vertices[2].pos.x = x + scale * 44.8f;
            quad->vertices[2].pos.y = y + scale * 44.8f;
            quad->vertices[3].pos.x = x - scale * 44.8f;
            quad->vertices[3].pos.y = y + scale * 44.8f;
            Prim_AddSprite(quad);
            quad->vertices[0].pos.x = x - scale * 35.2f;
            quad->vertices[0].pos.y = y - scale * 35.2f;
            quad->vertices[1].pos.x = x + scale * 35.2f;
            quad->vertices[1].pos.y = y - scale * 35.2f;
            quad->vertices[2].pos.x = x + scale * 35.2f;
            quad->vertices[2].pos.y = y + scale * 35.2f;
            quad->vertices[3].pos.x = x - scale * 35.2f;
            quad->vertices[3].pos.y = y + scale * 35.2f;
            Prim_AddSprite(quad);
            color = Color_FromBytes(255, 222, 192, 0);
            quad->vertices[0].color = color;
            quad->vertices[1].color = color;
            quad->vertices[2].color = color;
            quad->vertices[3].color = color;
            quad->texture = g_rdr.pRenTexMgr->flareTextures[5];
            quad->vertices[0].pos.x = x - scale * 16.0f;
            quad->vertices[0].pos.y = y - scale * 16.0f;
            quad->vertices[1].pos.x = x + scale * 16.0f;
            quad->vertices[1].pos.y = y - scale * 16.0f;
            quad->vertices[2].pos.x = x + scale * 16.0f;
            quad->vertices[2].pos.y = y + scale * 16.0f;
            quad->vertices[3].pos.x = x - scale * 16.0f;
            quad->vertices[3].pos.y = y + scale * 16.0f;
            Prim_AddSprite(quad);
        }
    }

    if (brightness <= FLARE_MIN) {
        return;
    }
    quad->vertices[0].pos.z = g_camera->lens.nearZ;
    for (i = 0; i < gNumLF; i++) {
        const sFlarePart *part = &gLFElements[i];
        sVec2 center;

        quad->texture = g_rdr.pRenTexMgr->flareTextures[part->texture];
        center.x = centerX + (screen.x - centerX) * part->distance;
        center.y = centerY + (screen.y - centerY) * part->distance;
        color = Color_FromBytes(255, part->red * brightness, part->green * brightness,
                                part->blue * brightness);
        quad->vertices[0].color = color;
        quad->vertices[1].color = color;
        quad->vertices[2].color = color;
        quad->vertices[3].color = color;
        if (part->texture != FLARE_WIDE) {
            quad->vertices[0].pos.x = center.x - part->size;
            quad->vertices[0].pos.y = center.y - part->size;
            quad->vertices[1].pos.x = center.x + part->size;
            quad->vertices[1].pos.y = center.y - part->size;
            quad->vertices[2].pos.x = center.x + part->size;
            quad->vertices[2].pos.y = center.y + part->size;
            quad->vertices[3].pos.x = center.x - part->size;
            quad->vertices[3].pos.y = center.y + part->size;
        } else {
            // On its side, and as wide as the screen
            quad->vertices[0].pos.x = center.x + g_rdr.sX;
            quad->vertices[0].pos.y = center.y - part->size;
            quad->vertices[1].pos.x = center.x + g_rdr.sX;
            quad->vertices[1].pos.y = center.y + part->size;
            quad->vertices[2].pos.x = center.x - g_rdr.sX;
            quad->vertices[2].pos.y = center.y + part->size;
            quad->vertices[3].pos.x = center.x - g_rdr.sX;
            quad->vertices[3].pos.y = center.y - part->size;
        }
        Prim_AddSprite(quad);
    }
    if (distanceSquared < GLARE_RADIUS * GLARE_RADIUS) {
        brightness *= 1.0f - distanceSquared / (GLARE_RADIUS * GLARE_RADIUS);
    } else {
        brightness = 0.0f;
    }
    if (brightness <= FLARE_MIN) {
        return;
    }
    for (i = 0; i < gNumLF2; i++) {
        const sFlarePart *part = &gLFElements2[i];
        sVec2 center;

        quad->texture = g_rdr.pRenTexMgr->flareTextures[part->texture];
        center.x = screen.x;
        center.y = screen.y;
        color = Color_FromBytes(255, part->red * brightness, part->green * brightness,
                                part->blue * brightness);
        quad->vertices[0].color = color;
        quad->vertices[1].color = color;
        quad->vertices[2].color = color;
        quad->vertices[3].color = color;
        if (part->texture != FLARE_WIDE) {
            quad->vertices[0].pos.x = center.x - part->size;
            quad->vertices[0].pos.y = center.y - part->size;
            quad->vertices[1].pos.x = center.x + part->size;
            quad->vertices[1].pos.y = center.y - part->size;
            quad->vertices[2].pos.x = center.x + part->size;
            quad->vertices[2].pos.y = center.y + part->size;
            quad->vertices[3].pos.x = center.x - part->size;
            quad->vertices[3].pos.y = center.y + part->size;
        } else {
            quad->vertices[0].pos.x = center.x + g_rdr.sX;
            quad->vertices[0].pos.y = center.y - part->size;
            quad->vertices[1].pos.x = center.x + g_rdr.sX;
            quad->vertices[1].pos.y = center.y + part->size;
            quad->vertices[2].pos.x = center.x - g_rdr.sX;
            quad->vertices[2].pos.y = center.y + part->size;
            quad->vertices[3].pos.x = center.x - g_rdr.sX;
            quad->vertices[3].pos.y = center.y - part->size;
        }
        Prim_AddSprite(quad);
    }
}
