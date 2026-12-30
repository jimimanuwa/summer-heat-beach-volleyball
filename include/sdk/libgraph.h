// libgraph.h -- Graphics Synthesizer set-up (Sony SDK names)

#ifndef SDK_LIBGRAPH_H
#define SDK_LIBGRAPH_H

#include "common.h"
#include "sdk/eetypes.h"

#define SCE_GS_INTERLACE    1
#define SCE_GS_NTSC         2
#define SCE_GS_FIELD        0
#define SCE_GS_FRAME        1

// A depth test, as sceGsSetDefDrawEnv() and such take it. Its name, and that of SCE_GS_FIELD, are from memory
#define SCE_GS_ZGEQUAL      2

#define SCE_GS_PSMCT32      0
#define SCE_GS_PSMCT16      2
#define SCE_GS_PSMCT16S     10
#define SCE_GS_PSMT8        19
#define SCE_GS_PSMT4        20
#define SCE_GS_PSMZ32       0x30
#define SCE_GS_PSMZ16       0x32

// GS register addresses, for A+D data
#define SCE_GS_PRIM         0x00
#define SCE_GS_RGBAQ        0x01
#define SCE_GS_UV           0x03
#define SCE_GS_XYZF2        0x04
#define SCE_GS_XYZ2         0x05
#define SCE_GS_TEX0_1       0x06
#define SCE_GS_CLAMP_1      0x08
#define SCE_GS_XYZ3         0x0d
#define SCE_GS_TEX1_1       0x14
#define SCE_GS_XYOFFSET_1   0x18
#define SCE_GS_TEXA         0x3b
#define SCE_GS_FOGCOL       0x3d
#define SCE_GS_TEXFLUSH     0x3f
#define SCE_GS_SCISSOR_1    0x40
#define SCE_GS_ALPHA_1      0x42
#define SCE_GS_DIMX         0x44
#define SCE_GS_DTHE         0x45
#define SCE_GS_COLCLAMP     0x46
#define SCE_GS_TEST_1       0x47
#define SCE_GS_FBA_1        0x4a
#define SCE_GS_FRAME_1      0x4c
#define SCE_GS_ZBUF_1       0x4e
#define SCE_GS_BITBLTBUF    0x50
#define SCE_GS_TRXPOS       0x51
#define SCE_GS_TRXREG       0x52
#define SCE_GS_TRXDIR       0x53

#define SCE_GS_PRIM_POINT       0
#define SCE_GS_PRIM_LINE        1
#define SCE_GS_PRIM_TRI         3
#define SCE_GS_PRIM_TRISTRIP    4
#define SCE_GS_PRIM_SPRITE      6

#define SCE_GS_SET_PRIM(prim, iip, tme, fge, abe, aa1, fst, ctxt, fix) \
    ((u64)(prim)      | ((u64)(iip) << 3) | ((u64)(tme) << 4)  | ((u64)(fge) << 5) | ((u64)(abe) << 6) | \
    ((u64)(aa1) << 7) | ((u64)(fst) << 8) | ((u64)(ctxt) << 9) | ((u64)(fix) << 10))

#define SCE_GS_SET_RGBAQ(r, g, b, a, q) \
    ((u64)(r) | ((u64)(g) << 8) | ((u64)(b) << 16) | ((u64)(a) << 24) | ((u64)(q) << 32))

#define SCE_GS_SET_UV(u, v)         ((u64)(u) | ((u64)(v) << 16))

#define SCE_GS_SET_XYZ(x, y, z)     ((u64)(x) | ((u64)(y) << 16) | ((u64)(z) << 32))

#define SCE_GS_SET_TEX0(tbp, tbw, psm, tw, th, tcc, tfx, cbp, cpsm, csm, csa, cld) \
    ((u64)(tbp)         | ((u64)(tbw) << 14)  | ((u64)(psm) << 20) | ((u64)(tw) << 26)  | \
    ((u64)(th) << 30)   | ((u64)(tcc) << 34)  | ((u64)(tfx) << 35) | ((u64)(cbp) << 37) | \
    ((u64)(cpsm) << 51) | ((u64)(csm) << 55)  | ((u64)(csa) << 56) | ((u64)(cld) << 61))

#define SCE_GS_SET_TEX1(lcm, mxl, mmag, mmin, mtba, l, k) \
    ((u64)(lcm)        | ((u64)(mxl) << 2) | ((u64)(mmag) << 5) | ((u64)(mmin) << 6) | \
    ((u64)(mtba) << 9) | ((u64)(l) << 19)  | ((u64)(k) << 32))

#define SCE_GS_SET_CLAMP(wms, wmt, minu, maxu, minv, maxv) \
    ((u64)(wms)         | ((u64)(wmt) << 2)   | ((u64)(minu) << 4) | ((u64)(maxu) << 14) | \
    ((u64)(minv) << 24) | ((u64)(maxv) << 34))

#define SCE_GS_SET_TEXA(ta0, aem, ta1) ((u64)(ta0) | ((u64)(aem) << 15) | ((u64)(ta1) << 32))

#define SCE_GS_SET_SCISSOR(scax0, scax1, scay0, scay1) \
    ((u64)(scax0) | ((u64)(scax1) << 16) | ((u64)(scay0) << 32) | ((u64)(scay1) << 48))

#define SCE_GS_SET_ALPHA(a, b, c, d, fix) \
    ((u64)(a) | ((u64)(b) << 2) | ((u64)(c) << 4) | ((u64)(d) << 6) | ((u64)(fix) << 32))

#define SCE_GS_SET_TEST(ate, atst, aref, afail, date, datm, zte, ztst) \
    ((u64)(ate)         | ((u64)(atst) << 1)  | ((u64)(aref) << 4) | ((u64)(afail) << 12) | \
    ((u64)(date) << 14) | ((u64)(datm) << 15) | ((u64)(zte) << 16) | ((u64)(ztst) << 17))

#define SCE_GS_SET_FRAME(fbp, fbw, psm, fbmask) \
    ((u64)(fbp) | ((u64)(fbw) << 16) | ((u64)(psm) << 24) | ((u64)(fbmask) << 32))

#define SCE_GS_SET_ZBUF(zbp, psm, zmsk) ((u64)(zbp) | ((u64)(psm) << 24) | ((u64)(zmsk) << 32))

#define SCE_GS_SET_BITBLTBUF(sbp, sbw, spsm, dbp, dbw, dpsm) \
    ((u64)(sbp)        | ((u64)(sbw) << 16) | ((u64)(spsm) << 24) | \
    ((u64)(dbp) << 32) | ((u64)(dbw) << 48) | ((u64)(dpsm) << 56))

#define SCE_GS_SET_TRXPOS(ssax, ssay, dsax, dsay, dir) \
    ((u64)(ssax) | ((u64)(ssay) << 16) | ((u64)(dsax) << 32) | ((u64)(dsay) << 48) | ((u64)(dir) << 59))

#define SCE_GS_SET_TRXREG(rrw, rrh) ((u64)(rrw) | ((u64)(rrh) << 32))

#define SCE_GS_SET_TRXDIR(xdr)      ((u64)(xdr))

typedef struct {
    u64     NLOOP:15;
    u64     EOP:1;
    u64     pad16:16;       // official name: reserved bits
    u64     id:14;
    u64     PRE:1;
    u64     PRIM:11;
    u64     FLG:2;
    u64     NREG:4;
    u64     REGS0:4;
    u64     REGS1:4;
    u64     REGS2:4;
    u64     REGS3:4;
    u64     REGS4:4;
    u64     REGS5:4;
    u64     REGS6:4;
    u64     REGS7:4;
    u64     REGS8:4;
    u64     REGS9:4;
    u64     REGS10:4;
    u64     REGS11:4;
    u64     REGS12:4;
    u64     REGS13:4;
    u64     REGS14:4;
    u64     REGS15:4;
} sceGifTag;

// GS register images; the fields are bit-fields in the SDK and only whole registers are used here.
typedef struct {
    u64     FBP:9;
    u64     FBW:6;
    u64     PSM:5;
    u64     pad0:12;
    u64     DBX:11;
    u64     DBY:11;
    u64     pad1:10;
} tGS_DISPFB2;

typedef struct {
    u64     pmode;
    u64     smode2;
    tGS_DISPFB2 dispfb;
    u64     display;
    u64     bgcolor;
} sceGsDispEnv;

typedef struct {
    u64     FBP:9;
    u64     pad09:7;
    u64     FBW:6;
    u64     pad22:2;
    u64     PSM:6;
    u64     pad30:2;
    u64     FBMSK:32;
} sceGsFrame;

typedef struct {
    u64     DTHE:1;
    u64     pad01:63;
} sceGsDthe;

typedef struct {
    sceGsFrame  frame1;
    u64     frame1addr;
    u64     zbuf1;
    s64     zbuf1addr;
    u64     xyoffset1;
    s64     xyoffset1addr;
    u64     scissor1;
    s64     scissor1addr;
    u64     prmodecont;
    s64     prmodecontaddr;
    u64     colclamp;
    s64     colclampaddr;
    sceGsDthe   dthe;
    s64     dtheaddr;
    u64     test1;
    s64     test1addr;
} sceGsDrawEnv1;

typedef struct {
    u64     testa;
    s64     testaaddr;
    u64     prim;
    s64     primaddr;
    u64     rgbaq;
    s64     rgbaqaddr;
    u64     xyz2a;
    s64     xyz2aaddr;
    u64     xyz2b;
    s64     xyz2baddr;
    u64     testb;
    s64     testbaddr;
} sceGsClear;

typedef struct {
    sceGsDispEnv    disp[2];
    sceGifTag       giftag0;
    sceGsDrawEnv1   draw01;
    sceGsClear      clear0;
    sceGifTag       giftag1;
    sceGsDrawEnv1   draw11;
    sceGsClear      clear1;
} sceGsDBuff __attribute__((aligned(16)));

typedef struct {
    u_long128   vifcode;
    sceGifTag   giftag;
    u64         bitbltbuf;
    s64         bitbltbufaddr;
    u64         trxpos;
    s64         trxposaddr;
    u64         trxreg;
    s64         trxregaddr;
    u64         finish;
    s64         finishaddr;
    u64         trxdir;
    s64         trxdiraddr;
} sceGsStoreImage;

void sceGsResetPath(void);
void sceGsResetGraph(short mode, short inter, short omode, short ffmode);
int  sceGsSetDefDrawEnv(sceGsDrawEnv1 *draw, short psm, short w, short h, short ztest, short zpsm);
void sceGsPutDrawEnv(sceGifTag *giftag);
void sceGsSetDefDBuff(sceGsDBuff *db, short psm, short w, short h, short ztest, short zpsm, short clear);
void sceGsSetDefDispEnv(sceGsDispEnv *disp, short psm, short w, short h, short dx, short dy);
int  sceGsPutDispEnv(sceGsDispEnv *disp);
int  sceGsSetDefStoreImage(sceGsStoreImage *image, short sbp, short sbw, short spsm, short x, short y,
                           short w, short h);
int  sceGsExecStoreImage(sceGsStoreImage *image, u_long128 *address);
int  sceGsSwapDBuff(sceGsDBuff *db, int id);
void sceGsSetHalfOffset(sceGsDrawEnv1 *draw, short centerx, short centery, short halfoff);
int  sceGsSetDefClear(sceGsClear *clear, short ztest, short x, short y, short w, short h, unsigned char r,
                      unsigned char g, unsigned char b, unsigned char a, unsigned int z);
int  sceGsSyncV(int mode);
int  sceGsSyncPath(int mode, u16 timeout);

#endif
