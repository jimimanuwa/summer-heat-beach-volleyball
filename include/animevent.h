// animevent.h -- what happens during some frames of the animations of the players
//
// The names that begin with VB_ are those of the prototype. The others are invented unless noted.

#ifndef ANIMEVENT_H
#define ANIMEVENT_H

#include "common.h"
#include "planim.h"
#include "vec.h"

struct sPlayer;

#define MAX_ANIM_EVENT_KINDS    64

// sAnimEvent.kind: some have a handler (see animevent.c), and all tell something about the animation. The
// VB_TRIG_... names are those that VB_Anim_DisplayTrigInfo() of the prototype prints; where the name is ours,
// the comment begins with that of the prototype.
#define VB_TRIG_THROWUP             10          // the server lets go of the ball
#define VB_TRIG_SERVE               11          // and hits it
#define VB_TRIG_COL_ON              12
#define ANIM_EVENT_HIT              13          // HIT_NO_OFFSET: the bone touches the ball in the first frame
#define ANIM_EVENT_HIT_HELD         14          // HIT_WITH_OFFSET: the point of ANIM_EVENT_HOLD does
#define VB_TRIG_SND                 15
#define VB_TRIG_BLENDIN             16          // its first frame is sAnimEntry.maxBlendIn
#define ANIM_EVENT_HOLD             17          // EXTRABONE: a point of the body that can hold something
#define ANIM_EVENT_EXTRA            18          // SUBSKELANIM: the hands or the face change their animation
#define ANIM_EVENT_JUMP             19          // JUMP: the frames when he is in the air. Only the spikes,
                                                // the pokes, the blocks and what follows a block have it
#define VB_TRIG_FOOT_WALK1          21
#define VB_TRIG_FOOT_WALK2          22
#define VB_TRIG_FOOT_RUN1           23
#define VB_TRIG_FOOT_RUN2           24
#define VB_TRIG_FOOT_JUMPTAKEOFF    25
#define VB_TRIG_FOOT_JUMPLAND       26
#define VB_TRIG_BOWL_WITHOFFSET     29          // as ANIM_EVENT_HIT_HELD, with a handler

// What happens during some frames of an animation
typedef struct {
    int   firstFrame;                           // of an ANIM_EVENT_EXTRA, how many the change takes
    int   lastFrame;
    int   bone;
    int   kind;                                 // index into the table of handlers
    union {
        sVec3 offset;                           // from the bone, in its own space
        u32   sound;                            // index into the sounds of sound.c
        struct {
            int anim;                           // in g_anims[EXTRA_ANIMS]
            int part;                           // 0 to 2
        } extra;
    } u;
} sAnimEvent;

typedef void (*fAnimEventHandler)(void);

// The event that is being handled. Its function takes no arguments; it reads these. gpAnimTriggerList is not
// about it: it has the events of all the animations. (prototype names)
extern struct sPlayer *gpVB_AnimTrigCurPlyr;    // whose animation it is
extern sAnimEvent *gpAnimTriggerList[2];        // of each sex: see sAnimEntry.firstEvent
extern sAnimEvent *gpAnimCurrentTrigger;
extern sAnimEntry *gpAnimCurrentTriggerAnimInfo;    // the animation that it belongs to
extern sAnim *gpAnimCurrentTriggerAnim;         // and its data
extern int gbAnimTriggerRisingEdge;             // is this the first frame of the event?
extern f32 gAnimCurrentTriggerWeight;           // how far from what there was to what the event says, from 0
                                                // to 1

void VB_Anim_SetTriggersFunctionTableInfo(fAnimEventHandler *handlers, int numHandlers);
void VB_AnimTriggerSetup(void);
void VB_Anim_CheckTriggers(const sAnimState *state, sAnimEntry *entry, f32 blend);

// Handlers: those of the serve are in plserve.c, and those of the sand in plstep.c
void Serve_OnToss(void);
void Serve_OnHit(void);
void Serve_OnReach(void);
void PlStep_Puff(void);
void PlStep_PuffLow(void);
void PlStep_Throw(void);
void PlStep_ThrowLow(void);
void PlStep_ThrowHigh(void);
void PlStep_Fall(void);
void VB_PlyrSand_DefFootFlatten(void);
void VB_PlyrSand_DefDiveFlatten(void);
void Serve_OnRelease(void);
void PlStep_DropSand(void);

#endif
