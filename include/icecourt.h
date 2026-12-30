// icecourt.h -- the ice court, whose ice breaks (names are invented)

#ifndef ICECOURT_H
#define ICECOURT_H

#include "common.h"
#include "game.h"
#include "vec.h"

#define ICE_ZONES           8                   // four on each side of the net
#define ICE_ZONE_PIECES     20

// sIceZone.state. The numbers between these are the stages in which it breaks
#define ICE_ZONE_WHOLE      0
#define ICE_ZONE_BROKEN     4

// A square of ice
typedef struct {
    sVec2 *corner;
    u8     numPieces[3];                        // of each part: "anim_zone%i" and 'a', 'b' or 'c'
    int    pieces[ICE_ZONE_PIECES];             // index in sResData.animObjects, part after part
    u32    state;                               // ICE_ZONE_WHOLE to ICE_ZONE_BROKEN
} sIceZone;

typedef struct {
    int      unk0;
    u32      numPieces;                         // of all the squares. They are
                                                // the last of sResData.animObjects
    sIceZone zones[ICE_ZONES];
    int      helicopter;                        // index in sResData.animObjects, or -1
    int      isBroken;                          // a square has broken: the rally counts
} sIceCourt;

extern sIceCourt g_iceCourt;

void IceCourt_Init(void);
void IceCourt_Reset(u32 time);
void IceCourt_Update(u32 time);
void IceCourt_Draw(void);
void IceCourt_HitByBall(sBall *ball, u32 time);
void IceCourt_StartFall(u32 time, int team);    // the ice of the losers: `team` is the one that won
void IceCourt_Hide(int team);                   // and it is not seen any more

#endif
