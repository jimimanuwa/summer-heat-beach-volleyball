// disp.c -- GS set-up and the interrupt handlers that show the decoded pictures
//
// From the Sony SDK `mpegstr` sample; names are the sample's. `mpgst_cd` builds its GS packets in another
// way: the names of clearGsMem and setImageTag are not in it, and are unchecked. Neither is `oddeven`,
// `isUp` there.
//
// A picture is sent to the GS once, with its first field, and stays in GS memory as a texture. Each vblank
// draws it on the half-height frame buffer of the field that comes next.

#include "disp.h"
#include "libc.h"
#include "mpegdefs.h"
#include "mpegmain.h"
#include "sdk/eekernel.h"
#include "sdk/eeregs.h"
#include "sdk/libdma.h"
#include "sdk/libgifpk.h"
#include "sdk/libgraph.h"

#define DISP_WIDTH      640
#define GS_CENTER       2048                // middle of the GS drawing coordinates (invented name)
#define TEX_BASE        0x1400              // picture in GS memory, in blocks of 64 words (invented name)
#define TEX_WIDTH       10                  // its buffer width, in units of 64 pixels (invented name)
#define TEX_SIZE_LOG2   10                  // invented name
#define TEX_DECAL       1                   // invented name
#define TEX_LINEAR      1                   // invented name

static volatile int isCountVblank = 0;      // volatile: read by the vblank interrupt; set while displaying
static volatile int vblankCount = 0;        // volatile: counted up by the vblank interrupt
static volatile int isFrameEnd = 0;         // volatile: passed from the vblank interrupt to the DMA interrupt
static volatile int oddeven = 0;            // volatile: field on display, set by the vblank interrupt
static volatile int handler_error = 0;      // volatile: set by the vblank interrupt

typedef struct {
    int     x, y;
    int     w, h;
} Rect;                                     // 12.4 fixed point

/* Fills the frame buffers and the picture with one colour. */
void clearGsMem(int r, int g, int b, int disp_width, int disp_height) {
    u64 giftag[2] = { SCE_GIF_SET_TAG(0, 1, 0, 0, SCE_GIF_PACKED, 1), SCE_GIF_PACKED_AD };
    sceGifPacket packet;
    u_long128 *clearTags;
    sceDmaChan *d2;

    clearTags = (u_long128 *)memalign(16, 6 * sizeof(u_long128));
    d2 = sceDmaGetChan(SCE_DMA_GIF);

    *(u_long128 *)&db.giftag0 = 0;
    db.giftag0.NLOOP = sizeof(sceGsDrawEnv1) / sizeof(u_long128);
    db.giftag0.EOP = 1;
    db.giftag0.NREG = 1;
    db.giftag0.REGS0 = SCE_GIF_PACKED_AD;

    sceGsSetDefDrawEnv(&db.draw01, SCE_GS_PSMCT32, disp_width,
                       ((disp_height / 2 + 31) / 32 + (disp_height + 31) / 32) * 64, 0, 0);
    db.draw01.xyoffset1 = 0;

    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(&db.giftag0);

    sceGifPkInit(&packet, clearTags);
    sceGifPkReset(&packet);
    sceGifPkEnd(&packet, 0, 0, 0);
    sceGifPkOpenGifTag(&packet, *(u_long128 *)giftag);
    sceGifPkAddGsAD(&packet, SCE_GS_PRIM, SCE_GS_PRIM_SPRITE);
    sceGifPkAddGsAD(&packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(r, g, b, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(DISP_WIDTH << 4, 2400 << 4, 0));
    sceGifPkCloseGifTag(&packet);
    sceGifPkTerminate(&packet);

    FlushCache(WRITEBACK_DCACHE);
    sceGsSyncPath(0, 0);
    sceDmaSend(d2, packet.pBase);
    sceGsSyncPath(0, 0);

    free(clearTags);
}

/* Builds at `tags` the packet that draws one field of `image`. The packet of field 0 loads the picture
   first. */
void setImageTag(u32 *tags, void *image, int index, int image_w, int image_h) {
    Rect texture;
    Rect polygon;
    sceGifPacket packet;
    u64 giftag[2] = { SCE_GIF_SET_TAG(0, 0, 0, 0, SCE_GIF_PACKED, 1), SCE_GIF_PACKED_AD };
    u64 giftag_eop[2] = { SCE_GIF_SET_TAG(0, 1, 0, 0, SCE_GIF_PACKED, 1), SCE_GIF_PACKED_AD };
    int mbx = image_w >> 4;
    int mby = image_h >> 4;
    u32 dsax = 0, dsay = 0;                 // where the picture goes in its buffer
    u32 xdir = 0;                           // transfer from the EE to the GS
    int i, j;
    u64 *imageTag;

    sceGifPkInit(&packet, (u_long128 *)UncAddr(tags));
    sceGifPkReset(&packet);

    if (index == 0) {
        sceGifPkCnt(&packet, 0, 0, 0);
        sceGifPkOpenGifTag(&packet, *(u_long128 *)giftag);
        sceGifPkAddGsAD(&packet, SCE_GS_BITBLTBUF,
                        SCE_GS_SET_BITBLTBUF(0, 0, 0, TEX_BASE, TEX_WIDTH, SCE_GS_PSMCT32));
        sceGifPkAddGsAD(&packet, SCE_GS_TRXREG, SCE_GS_SET_TRXREG(16, 16));
        sceGifPkCloseGifTag(&packet);

        for (i = 0; i < mbx; i++) {
            for (j = 0; j < mby; j++) {
                sceGifPkCnt(&packet, 0, 0, 0);
                sceGifPkOpenGifTag(&packet, *(u_long128 *)giftag);
                sceGifPkAddGsAD(&packet, SCE_GS_TRXPOS,
                                SCE_GS_SET_TRXPOS(0, 0, dsax + i * 16, dsay + j * 16, 0));
                sceGifPkAddGsAD(&packet, SCE_GS_TRXDIR, SCE_GS_SET_TRXDIR(xdir));
                sceGifPkCloseGifTag(&packet);

                imageTag = (u64 *)sceGifPkReserve(&packet, 4);
                imageTag[0] = SCE_GIF_SET_TAG(sizeof(sceIpuRGB32) / 16, 0, 0, 0, SCE_GIF_IMAGE, 0);
                imageTag[1] = 0;
                sceGifPkRef(&packet, (u_long128 *)DmaAddr(image), sizeof(sceIpuRGB32) / 16, 0, 0, 0);
                image = (u8 *)image + sizeof(sceIpuRGB32);
            }
        }
    }

    texture.x = 0;
    texture.y = 0;
    texture.w = image_w << 4;
    texture.h = image_h << 4;

    polygon.x = (GS_CENTER - DISP_WIDTH / 2) << 4;
    polygon.y = (GS_CENTER - image_h / 2 / 2) << 4;
    polygon.w = DISP_WIDTH << 4;
    polygon.h = (image_h / 2) << 4;

    sceGifPkEnd(&packet, 0, 0, 0);
    sceGifPkOpenGifTag(&packet, *(u_long128 *)giftag_eop);
    sceGifPkAddGsAD(&packet, SCE_GS_TEXFLUSH, 0);
    sceGifPkAddGsAD(&packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, TEX_LINEAR, TEX_LINEAR, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_TEX0_1,
                    SCE_GS_SET_TEX0(TEX_BASE, TEX_WIDTH, SCE_GS_PSMCT32, TEX_SIZE_LOG2, TEX_SIZE_LOG2, 0,
                                    TEX_DECAL, 0, 0, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 1, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_UV, SCE_GS_SET_UV(texture.x, texture.y));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(polygon.x, polygon.y, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_UV, SCE_GS_SET_UV(texture.x + texture.w, texture.y + texture.h));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(polygon.x + polygon.w, polygon.y + polygon.h, 0));
    sceGifPkCloseGifTag(&packet);
    sceGifPkTerminate(&packet);
}

/* Vblank interrupt: shows the next field of the oldest picture. */
int vblankHandler(int val) {
    VoTag *tag;
    sceDmaChan *d2 = sceDmaGetChan(SCE_DMA_GIF);

    oddeven = (*GS_CSR >> 13) & 1;          // FIELD

    if (isCountVblank) {
        vblankCount++;

        handler_error = sceGsSyncPath(1, 0);
        if (!handler_error) {
            tag = voBufGetTag(&voBuf);
            if (!tag) {
                frd++;
                ExitHandler();
                return 0;
            }

            sceGsSetHalfOffset((oddeven & 1) ? (sceGsDrawEnv1 *)UncAddr(&db.draw11)
                                             : (sceGsDrawEnv1 *)UncAddr(&db.draw01),
                               GS_CENTER, GS_CENTER, oddeven ^ 1);

            if (oddeven == 0 && tag->status == VOBUF_STATUS_FULL) {
                sceGsSwapDBuff(&db, 0);
                sceGsSyncPath(0, 0);
                sceDmaSend(d2, tag->v[0]);
                tag->status = VOBUF_STATUS_TOPDONE;
            } else if (oddeven == 1 && tag->status == VOBUF_STATUS_TOPDONE) {
                sceGsSwapDBuff(&db, 1);
                sceGsSyncPath(0, 0);
                sceDmaSend(d2, tag->v[1]);
                tag->status = VOBUF_STATUS_;
                isFrameEnd = 1;
            }
        }
    }

    ExitHandler();
    return 0;
}

/* GIF DMA interrupt: releases a picture once its second field has been sent. */
int handler_endimage(int val) {
    if (isFrameEnd) {
        voBufDecCount(&voBuf);
        isFrameEnd = 0;
    }

    ExitHandler();
    return 0;
}

/* Waits for a field other than `waitEven` and starts showing pictures. */
void startDisplay(int waitEven) {
    while (sceGsSyncV(0) == waitEven)
        ;

    frd = 0;
    isCountVblank = 1;
    vblankCount = 0;
}

void endDisplay(void) {
    isCountVblank = 0;
    frd = 0;
}
