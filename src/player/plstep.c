// plstep.c -- the sand that the feet of the players move: handlers of the events of their animations
//
// Names are invented unless noted.

#include "common.h"
#include "effect.h"
#include "game.h"
#include "libc.h"
#include "plhold.h"
#include "player.h"
#include "random.h"
#include "replay.h"
#include "sand.h"
#include "skel.h"
#include "sound.h"
#include "vec.h"

// What a step does to the sand, by the event of the animation (see animevent.c)
typedef enum {
    STEP_PUFF,                                  // VB_TRIG_FOOT_WALK1
    STEP_PUFF_LOW,                              // VB_TRIG_FOOT_WALK2
    STEP_THROW,                                 // VB_TRIG_FOOT_RUN1
    STEP_THROW_LOW,                             // VB_TRIG_FOOT_RUN2
    STEP_THROW_HIGH,                            // VB_TRIG_FOOT_JUMPTAKEOFF
    STEP_FALL,                                  // VB_TRIG_FOOT_JUMPLAND
    STEP_FLATTEN,                               // 27
    STEP_FLATTEN_DIVE                           // 28
} eStep;

typedef struct {
    f32 size;
    f32 speed;
} sStepScale;

static sStepScale s_stepScales[] = {
    { 0.15f, 1.0f },                            // STEP_PUFF
    { 0.15f, 1.0f },                            // STEP_PUFF_LOW
    { 0.2f, 2.0f },                             // STEP_THROW
    { 0.2f, 2.0f },                             // STEP_THROW_LOW
    { 0.05f, 0.5f },                            // STEP_THROW_HIGH
    { 0.3f, 2.5f },                             // STEP_FALL
    { 0.3f, 2.5f },                             // STEP_FLATTEN
    { 0.4f, 2.5f }                              // STEP_FLATTEN_DIVE
};

static f32 s_stepScale = 1.0f;

/* Is it a replay, and does somebody move its time with the triggers? The steps leave the sand alone then. */
static int PlStep_IsReplayManual(void) {
    if ((g_game.flags & GAME_REPLAY) && (g_replays.flags & REPLAY_MANUAL)) {
        return TRUE;
    }
    return FALSE;
}

/* Moves the sand where the bone of the event is, with its puff or its spray and the sound of the step: larger
   or smaller by chance, 10% at most. `velocity` is worked out, but nothing uses it. */
static void PlStep_MoveSand(eStep step) {
    const sVec3 *pos;
    sVec3 velocity;
    f32 chance;                             // from 0.9 to 1.1
    f32 size;

    if (gbVisualsOnly) {
        return;
    }
    pos = &gpVB_AnimTrigCurPlyr->anim.pose->pos[gpAnimCurrentTrigger->bone];
    velocity.x = gpVB_AnimTrigCurPlyr->facing.x;
    velocity.y = -1.0f;
    velocity.z = gpVB_AnimTrigCurPlyr->facing.y;
    if (gbAnimTriggerRisingEdge) {
        gpVB_AnimTrigCurPlyr->footprintVel = Random_GetFloat();
        gpVB_AnimTrigCurPlyr->footprintRad = Random_GetFloat();
    }
    chance = (gpVB_AnimTrigCurPlyr->footprintVel - 0.5f) * 0.2f + 1.0f;
    Vec3_ScaleBy(&velocity, s_stepScales[step].speed * chance);
    chance = (gpVB_AnimTrigCurPlyr->footprintRad - 0.5f) * 0.2f + 1.0f;
    size = s_stepScales[step].size * chance * s_stepScale;
    switch (step) {
    case STEP_PUFF_LOW:
        Sand_Press(pos, size);
        Effect_PuffSand(pos, NULL, size, g_game.time, 0.85f);
        Sound_PlayStep(pos, gpVB_AnimTrigCurPlyr);
        break;
    case STEP_PUFF:
        Sand_Press(pos, size);
        Effect_PuffSand(pos, NULL, size, g_game.time, 1.0f);
        Sound_PlayStep(pos, gpVB_AnimTrigCurPlyr);
        break;
    case STEP_FALL:
        Sand_Press(pos, size);
        Effect_PuffSand(pos, NULL, size, g_game.time, 1.0f);
        Sound_PlayFall(pos, 3);
        break;
    case STEP_THROW_LOW:
        Sand_Press(pos, size);
        Effect_ThrowSand(pos, NULL, size, g_game.time, 0.85f);
        Sound_PlayStep(pos, gpVB_AnimTrigCurPlyr);
        break;
    case STEP_THROW:
        Sand_Press(pos, size);
        Effect_ThrowSand(pos, NULL, size, g_game.time, 1.0f);
        Sound_PlayStep(pos, gpVB_AnimTrigCurPlyr);
        break;
    case STEP_THROW_HIGH:
        Sand_Press(pos, size);
        Effect_ThrowSandHigh(pos, NULL, size, g_game.time, 1.0f);
        Sound_PlayStep(pos, gpVB_AnimTrigCurPlyr);
        break;
    case STEP_FLATTEN:
    case STEP_FLATTEN_DIVE:
        Sound_PlayStep(pos, gpVB_AnimTrigCurPlyr);
        Sand_MakeLow(pos, size);
        Effect_PuffSand(pos, NULL, size, g_game.time, 1.0f);
        break;
    default:
        Sand_Press(pos, size);
        break;
    }
}

void PlStep_Puff(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_PUFF);
    }
}

void PlStep_PuffLow(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_PUFF_LOW);
    }
}

void PlStep_Throw(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_THROW);
    }
}

void PlStep_ThrowLow(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_THROW_LOW);
    }
}

void PlStep_ThrowHigh(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_THROW_HIGH);
    }
}

void PlStep_Fall(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_FALL);
    }
}

/* Flattens the sand under a foot, unless a replay is moved with the triggers. (prototype name) */
void VB_PlyrSand_DefFootFlatten(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_FLATTEN);
    }
}

/* Flattens the sand under a dive, unless a replay is moved with the triggers. (prototype name) */
void VB_PlyrSand_DefDiveFlatten(void) {
    if (!PlStep_IsReplayManual()) {
        PlStep_MoveSand(STEP_FLATTEN_DIVE);
    }
}

/* Sand that falls from the bone of the event. The sand of the court does not move, and there is no sound. */
void PlStep_DropSand(void) {
    if (!PlStep_IsReplayManual() && !gbVisualsOnly) {
        Effect_StepOnSand(&gpVB_AnimTrigCurPlyr->anim.pose->pos[gpAnimCurrentTrigger->bone], g_game.time);
    }
}
