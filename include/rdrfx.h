// rdrfx.h -- flat shapes that move, grow and fade by themselves, and the trails of what moves fast
//
// Names are invented unless noted.

#ifndef RDRFX_H
#define RDRFX_H

#include "common.h"
#include "mat.h"
#include "rdrmem.h"
#include "texture.h"
#include "vec.h"
#include "vu.h"

// flags of every kind
#define RDRFX_FLAG_OVER        0x02            // its time has passed: to be freed
#define RDRFX_FLAG_USED        0x04u           // unsigned: its complement is loaded as a number without sign
#define RDRFX_FLAG_ADD         0x08            // adds its colors to the screen
#define RDRFX_FLAG_FACE        0x10            // turns to the camera
#define RDRFX_FLAG_TURN        0x20            // trails: their width turns to the camera
#define RDRFX_FLAG_FALL        0x80            // the weight pulls it down

typedef struct sRdrFxQuad sRdrFxQuad;
typedef struct sRdrFxDisc sRdrFxDisc;
typedef struct sRdrFxTrail sRdrFxTrail;

// Fill in the vertices for a time
typedef void fnRdrFxQuadUpdate(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                               int time);
typedef void fnRdrFxDiscUpdate(sRdrFxDisc *disc, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                               int time);
typedef void fnRdrFxTrailUpdate(sRdrFxTrail *trail, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                               int time);

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} sRdrFxColor;

// A square: 128 bytes
struct sRdrFxQuad {
    sRdrFxQuad        *next;
    sRdrFxQuad        *prev;
    u32                flags;
    u32                duration;
    int                startTime;
    sVec3              pos;
    sVec3              velocity;
    sVec2              startSize;
    sVec2              endSize;
    sMat33             rot;
    sRdrFxColor        startColor;
    sRdrFxColor        endColor;
    u32                texGen;              // 0 or TEXGEN_SCREEN
    u32                screen;              // sTexGens.screen
    u32                misc;                // for the one that adds it, as the next one (prototype name)
    u32                unk74;
    sRdrTexture       *texture;
    fnRdrFxQuadUpdate *update;
};

// A disc, of one color in the middle and of another at the rim: 144 bytes
struct sRdrFxDisc {
    sRdrFxDisc        *next;
    sRdrFxDisc        *prev;
    u32                flags;
    u32                duration;
    int                startTime;
    u32                detail;              // how round: index of the number of sides
    sVec3              pos;
    sVec3              velocity;
    sVec3              startSize;
    sVec3              endSize;
    sMat33             rot;
    sRdrFxColor        startColor;          // of the middle
    sRdrFxColor        startRimColor;
    sRdrFxColor        endColor;
    sRdrFxColor        endRimColor;
    u32                texGen;
    u32                screen;
    u32                unk84;
    sRdrTexture       *texture;
    fnRdrFxDiscUpdate *update;
};

#define RDRFX_DISC_ANGLES      32
#define RDRFX_TRAIL_POINTS     48

// What an edge that moves leaves behind: 0xE88 bytes
struct sRdrFxTrail {
    sRdrFxTrail        *next;
    sRdrFxTrail        *prev;
    u32                 flags;
    u32                 duration;           // of every point
    int                 startTime;
    sVec3               edges[RDRFX_TRAIL_POINTS * 2];    // the two ends, in a ring
    u8                  unk494[0x900];
    int                 times[RDRFX_TRAIL_POINTS];
    sRdrFxColor         startColors[2];     // of the two ends
    sRdrFxColor         endColors[2];
    u32                 count;              // of points
    u32                 tail;
    u32                 head;               // where the next one goes
    u32                 texGen;
    u32                 screen;
    u32                 unkE78;
    f32                 alpha;              // how much of it shows; only the functions of effect.c use it
    sRdrTexture        *texture;
    fnRdrFxTrailUpdate *update;
};

// Strips that are drawn together
typedef struct {
    sRdrTexture *texture;
    u16          screen;
    u16          gsState;
    u16          numStrips;
    u16          numVertices;
    u16          firstStrip;
    u16          firstVertex;
} sRdrFxBatch;

typedef struct {
    sRdrFxQuad *items;
    sRdrFxQuad *used;
    sRdrFxQuad *free;
    u32         numUsed;
    u32         max;
    u32         numFree;
} sRdrFxQuads;

typedef struct {
    sRdrFxDisc *items;
    sRdrFxDisc *used;
    sRdrFxDisc *free;
    f32         cosines[RDRFX_DISC_ANGLES];
    f32         sines[RDRFX_DISC_ANGLES];
    u32         numUsed;
    u32         max;
    u32         numFree;
} sRdrFxDiscs;

typedef struct {
    sRdrFxTrail *items;
    sRdrFxTrail *used;
    sRdrFxTrail *free;
    u32          numUsed;
    u32          max;
    u32          numFree;
} sRdrFxTrails;

// The buffers of the vertices and the items come from Rdr_MemReInit
typedef struct {
    sVUConst     *consts[2];
    sVUPL        *objects[2];
    sVec3Quad    *positions[2];
    sVec4        *texCoords[2];
    sVec4        *strips[2];                // w: the number of vertices
    u32          *colors[2];
    u32           numVertices[2];
    u32           numStrips[2];
    u32           numUsed;                  // of every kind
    int           enabled;
    u32           numBatches;               // in this frame
    sRdrFxBatch  *batches;
    sRdrFxQuads   quads;
    sRdrFxDiscs   discs;
    sRdrFxTrails  trails;
} sRdrFxSystem;

// rdrfx.c
void        Rdr_FXRender(int enabled);
void        Rdr_FXCleanUp(void);
void        Rdr_FXReInit(void);
void        Rdr_FXAddMemData(sRdrMemSizes *sizes, u32 numQuads, u32 numDiscs, u32 numTrails, u32 maxQuads,
                             u32 maxDiscs, u32 maxTrails);
sRdrFxQuad *Rdr_FXQuadGetFree(void);
void        Rdr_FXQuadAdd(sRdrFxQuad *quad, u32 duration, int startTime);
void        Rdr_FXConeAdd(sRdrFxDisc *disc, u32 duration, int startTime);
sRdrFxDisc *Rdr_FXConeGetFree(void);
void        Rdr_FXSwipeAdd(sRdrFxTrail *trail, u32 duration, int startTime);
void        Rdr_FXSwipeReset(sRdrFxTrail *trail, u32 time);
void        Rdr_FXSwipeAddRod(sRdrFxTrail *trail, const sVec3 *end1, const sVec3 *end2, int time);
void        Rdr_FXSwipeGetRod1(sVec3 *end1, sVec3 *end2, const sVec3 *velocity, const sVec3 *pos, f32 width);

#endif
