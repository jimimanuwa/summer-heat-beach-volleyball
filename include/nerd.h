// nerd.h -- what comes out of the sand in Nerd Smash, to be hit with the balls
//
// Names are invented unless noted, but those of the kinds: they are the ones of the files
// ("anim_<kind>_idle_dynlit").

#ifndef NERD_H
#define NERD_H

#include "common.h"
#include "court.h"
#include "resdata.h"
#include "texture.h"
#include "vec.h"

#define NUM_NERDS               14

// sNerd.kind. Hitting one of the first group gives points, and of the second one takes them.
typedef enum {
    NERD_NERD,
    NERD_NERD2,
    NERD_CHEST,
    NERD_BAG,
    NERD_TV,
    NERD_HIFI,
    NERD_VASE,
    NERD_MOBY,
    NERD_CRAB,
    NERD_DRINK,
    NERD_APPLE,
    NERD_CHERRY,
    NERD_SKULL,
    NERD_SKULL2,                                // its name is also "skull"
    NERD_CAT,
    NERD_MOLE,
    NERD_X2,                                    // these three: the next one gives more points
    NERD_X3,
    NERD_X5,
    NERD_BOMB,                                  // hits those around it
    NERD_CLOCK,                                 // more time
    NERD_ANTICLOCK,                             // less time
    NERD_CLOCKICE,                              // stops the time
    NUM_NERD_KINDS
} eNerdKind;

#define NERD_FIRST_BAD          NERD_SKULL
#define NERD_FIRST_SPECIAL      NERD_X2

// sNerd.state
typedef enum {
    NERD_STATE_NONE,
    NERD_STATE_HIDDEN,
    NERD_STATE_RISES,
    NERD_STATE_OUT,
    NERD_STATE_SINKS,
    NERD_STATE_HIT
} eNerdState;

typedef struct {
    u8               unk0[4];
    sVec3            position;
    sBlocker         blocker;                   // what the balls hit
    eNerdState       state;
    eNerdKind        kind;
    u32              stateTime;                 // when `state` began
    u8               index;
    sAnimObject     *object;
    int              priority;                  // for the computer: see Nerds_ChooseTarget()
} sNerd;

typedef struct {
    u32   duration;                             // that it stays out, in milliseconds
    int   points;
    int   picture;                              // that shows when it is hit, in sNerdShared.pictures
    u8    isLooped;                             // its animation
    sVec3 offset;                               // of sNerd.blocker from its position
    f32   radius;
    int   sound;
} sNerdKind;

#define NUM_NERD_PICTURES       22

typedef struct {
    u32          unk0;
    u32          time;                          // of the last update
    u32          firstObject;                   // in sResData.animObjects: one for each kind,
                                                // and one for each when it is hit
    sRdrTexture *pictures[NUM_NERD_PICTURES];
} sNerdShared;

// What the sub game loads, and an empty name at the end of each
extern char        g_nerdNames[NUM_NERD_KINDS + 1][32];
extern char        g_nerdAnimNames[3][32];      // and of each kind, when it is out and when it is hit
extern char        g_nerdShapeNames[3][32];
extern char        g_nerdLevelNames[3][32];     // and the level too, when it is shown without the sub game
extern sNerdKind   g_nerdKinds[NUM_NERD_KINDS];
extern sNerdShared g_nerdShared;
extern sNerd       g_nerds[NUM_NERDS];

void Nerds_Init(u32 time);                    // starts them
void Nerds_Update(u32 time);
void Nerds_PlaceBlockers(u32 time);
void Nerds_ChooseTarget(f32 *x, f32 *z);             // the place of the best one for the computer to aim at
void Nerd_Hit(int index, u8 player);            // the ball of a player has hit it
int  Nerd_IsOut(const sNerd *nerd);             // can a ball hit him?
int  VB_Nerd_AnimSet(sNerd *nerd);
void VB_Nerds_AnimateAll(int time);

// nerdsmash.c
void NerdSmash_Freeze(void);                    // stops the time left for a while

#endif
