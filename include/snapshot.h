// snapshot.h -- a copy of what changes in a match: everything that the next frame depends on
//
// Names are invented unless noted. Unknown ranges are named by their offset.

#ifndef SNAPSHOT_H
#define SNAPSHOT_H

#include "common.h"
#include "game.h"
#include "player.h"

// What a snapshot keeps of a sPlayer: its beginning. Only the two members that the menus write have names
typedef struct {
    u8  unk0[0x46];
    s8  padNum;
    u8  unk47[0x41];
    u32 flags;                                  // PLAYER_...
    u32 unk8C[456];
} sSnapshotPlayer;

// Each array of u32 is the beginning of a larger struct too, up to its first pointer or so
typedef struct {
    u32         time;
    u32         stepCount;                      // of sGame (invented name)
    u32         unk8;                           // not used
    u32         matchRandomSeed;
    u32         randomSeed;
    sSnapshotPlayer players[MAX_PLAYERS];
    u32         balls[MAX_BALLS][79];           // of sBall
    sTeam       teams[2];
    sServe      serve;                          // g_serve, and so on (prototype name)
    sVBPlyrHit  hit[MAX_PLAYERS];               // (prototype name)
    sVBPlyrSpike  spike[MAX_PLAYERS];           // (prototype name)
    sFrameInput controls;                       // gStepInput
    sScript     script;                         // g_sceneScript
    sMatchLevels matchLevels;
    u32         umpire[89];                     // of sVBUmpire.anim
    sTutServe   tutServe;
    sTutMove    tutMove;
    sTutPass    tutPass;
    sTutSet     tutSet;
    sTutAttack  tutAttack;
    sTutBlock   tutBlock;
    sTutSpike   tutSpike;
} sSnapshot;

extern sSnapshot g_snapshot;

void VB_Game_StoreState(sSnapshot *snapshot);   // fills it
void VB_Game_RestoreState(sSnapshot *snapshot);  // gives back what it holds

#endif
