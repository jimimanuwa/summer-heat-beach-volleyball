// shots.h -- what the skill of a player changes in each shot (every name is invented)

#ifndef SHOTS_H
#define SHOTS_H

#include "common.h"

#define NUM_SHOTS               4               // of each kind: the actions from ACT_SERVE_UNDERARM on, and
                                                // those from ACT_ATTACK_POWER on

// What the worst and the best player do, for each shot
#define WORST                   0
#define BEST                    1

typedef struct {
    f32 ends[2][NUM_SHOTS];                     // WORST, BEST
} sShotRange;

// How good a character is. The ones for each shot go from 0 to 1, and say where he is in a sShotRange
typedef struct {
    f32 unk0[7];                                // [6]: how high he jumps for a block (Player_StartAction)
    f32 unk1C[9][NUM_SHOTS];                    // with sAiTable.unk154
    f32 unkAC[NUM_SHOTS];
    f32 unkBC[NUM_SHOTS];
    f32 unkCC[NUM_SHOTS];
    f32 unkDC[NUM_SHOTS];
    f32 unkEC[NUM_SHOTS];
    f32 unkFC[NUM_SHOTS];
    f32 unk10C[NUM_SHOTS];
    f32 unk11C[NUM_SHOTS];
    f32 unk12C[NUM_SHOTS];
    f32 unk13C[NUM_SHOTS];
    f32 unk14C[NUM_SHOTS];
    f32 unk15C[NUM_SHOTS];
    f32 unk16C[NUM_SHOTS];
} sSkills;

#endif
