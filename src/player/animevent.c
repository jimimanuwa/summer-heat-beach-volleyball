// animevent.c -- the handlers of what happens during the animations of the players, and what calls them
//
// Names are invented unless noted.

#include "animevent.h"
#include "anim.h"
#include "common.h"
#include "plhold.h"
#include "player.h"
#include "sound.h"

#define MAX_EVENTS              20              // an animation with so many or more has none

static int s_numEventHandlers = 0;
static fAnimEventHandler *s_eventHandlers;
static sAnim *s_eventAnim;

struct sPlayer *gpVB_AnimTrigCurPlyr;
sAnimEvent *gpAnimTriggerList[2];
sAnimEvent *gpAnimCurrentTrigger;
sAnimEntry *gpAnimCurrentTriggerAnimInfo;
sAnim *gpAnimCurrentTriggerAnim;
int gbAnimTriggerRisingEdge;
f32 gAnimCurrentTriggerWeight;

/* Sets the handlers of the events of animations. (prototype name) */
void VB_Anim_SetTriggersFunctionTableInfo(fAnimEventHandler *handlers, int numHandlers) {
    s_eventHandlers = handlers;
    s_numEventHandlers = numHandlers;
}

/* Calls the handler of gpAnimCurrentTrigger, if its kind has one. `index` is not used. (prototype name) */
static void VB_Anim_SignalWithinTriggerRange(int index, f32 blend) {
    if (s_numEventHandlers != 0) {
        int kind;

        gAnimCurrentTriggerWeight = blend;
        kind = gpAnimCurrentTrigger->kind;
        if (s_eventHandlers[kind] != NULL) {
            s_eventHandlers[kind]();
        }
    }
}

/* Handles the events of the frame that an animation is at. `blend` is how much of the pose is from it.
   (prototype name) */
void VB_Anim_CheckTriggers(const sAnimState *state, sAnimEntry *entry, f32 blend) {
    int previousFrame = 0;
    int numEvents = entry->numEvents;
    int firstEvent = entry->firstEvent;
    int numFrames;

    s_eventAnim = state->anim;
    numFrames = s_eventAnim->numFrames;
    if (numFrames > 1) {
        previousFrame = state->frame % (numFrames - 1) - 1;
    }
    if (numEvents > 0 && numEvents < MAX_EVENTS) {
        int frame = 0;
        int i;

        if (numFrames > 1) {
            frame = state->frame % (numFrames - 1);
        }
        for (i = 0; i < numEvents; i++) {
            gpAnimCurrentTrigger =
                &gpAnimTriggerList[Player_GetSexByIndex(gpVB_AnimTrigCurPlyr->index)][firstEvent + i];
            if (frame >= gpAnimCurrentTrigger->firstFrame && frame <= gpAnimCurrentTrigger->lastFrame) {
                gpAnimCurrentTriggerAnim = s_eventAnim;
                gpAnimCurrentTriggerAnimInfo = entry;
                if (previousFrame < gpAnimCurrentTrigger->firstFrame) {
                    gbAnimTriggerRisingEdge = TRUE;
                } else {
                    gbAnimTriggerRisingEdge = FALSE;
                }
                VB_Anim_SignalWithinTriggerRange(i, blend);
            }
        }
    }
}

// The handler of each kind of event
fAnimEventHandler g_animEventHandlers[MAX_ANIM_EVENT_KINDS] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    Serve_OnToss,                       // VB_TRIG_THROWUP
    Serve_OnHit,                        // VB_TRIG_SERVE
    Serve_OnReach,                      // VB_TRIG_COL_ON
    NULL,                               // ANIM_EVENT_HIT
    NULL,                               // ANIM_EVENT_HIT_HELD
    Sound_PlayAnimEvent,                // VB_TRIG_SND
    NULL,                               // VB_TRIG_BLENDIN
    Hold_Update,                        // ANIM_EVENT_HOLD
    NULL,                               // ANIM_EVENT_EXTRA
    NULL,                               // ANIM_EVENT_JUMP
    NULL,                               // 20
    PlStep_Puff,                        // VB_TRIG_FOOT_WALK1
    PlStep_PuffLow,                     // VB_TRIG_FOOT_WALK2
    PlStep_Throw,                       // VB_TRIG_FOOT_RUN1
    PlStep_ThrowLow,                    // VB_TRIG_FOOT_RUN2
    PlStep_ThrowHigh,                   // VB_TRIG_FOOT_JUMPTAKEOFF
    PlStep_Fall,                        // VB_TRIG_FOOT_JUMPLAND
    VB_PlyrSand_DefFootFlatten,         // 27
    VB_PlyrSand_DefDiveFlatten,         // 28
    Serve_OnRelease,                    // VB_TRIG_BOWL_WITHOFFSET
    PlStep_DropSand                     // 30
};

/* Gives the table of handlers to the animations. (prototype name) */
void VB_AnimTriggerSetup(void) {
    VB_Anim_SetTriggersFunctionTableInfo(g_animEventHandlers, MAX_ANIM_EVENT_KINDS);
}
