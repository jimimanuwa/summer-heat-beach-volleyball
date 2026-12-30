// animobj.c -- the objects of a level that move by themselves
//
// An object is a shape that goes along a path, or a skin that has an animation. Every name is invented.

#include "anim.h"
#include "animobj.h"
#include "common.h"
#include "game.h"
#include "mat.h"
#include "path.h"
#include "res.h"
#include "resdata.h"
#include "vec.h"

#define LAST_FRAMES         5               // an animation that is not looped stops before these

/* Moves an object to where its path or its animation has it at `time`. An animation that is not looped stops
   LAST_FRAMES before its end. */
void AnimObject_Update(sAnimObject *object, u32 time) {
    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
        sPathPosTrack *position = object->shape->position;
        sPathPackedRotTrack *rotation = object->shape->rotation;

        Path_UpdatePosTrack(position, time);
        Path_UpdatePackedRotTrack(rotation, time);
    }
    if (object->flags & ANIM_OBJECT_HAS_SKIN) {
        sAnimObjectSkinned *skinned = object->skinned;

        if (skinned->playState == PATH_PLAYING) {
            Anim_Pose(&skinned->pose, &skinned->state, time, &skinned->position, &skinned->rotation, TRUE);
            if (skinned->mode == PATH_ONCE
                    && skinned->state.frame > skinned->state.anim->numFrames - LAST_FRAMES) {
                skinned->playState = PATH_PAUSED;
            }
        }
    }
}

/* Moves the objects of a list that show. */
void AnimObjects_Update(sAnimObject **objects, u32 count, u32 time) {
    u32 i;

    for (i = 0; i < count; i++) {
        if (objects[i]->flags & ANIM_OBJECT_DRAWN) {
            AnimObject_Update(objects[i], time);
        }
    }
}

/* Puts an object `delta` ms later, for a clock that has jumped. BUG: what is worked out here is where it is
   at the time `delta`. The next AnimObject_Update() puts it right. */
static void AnimObject_Delay(sAnimObject *object, int delta) {
    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
        sPathPosTrack *position = object->shape->position;
        sPathPackedRotTrack *rotation = object->shape->rotation;

        object->shape->ctrl.startTime += delta;
        Path_UpdatePosTrack(position, delta);
        Path_UpdatePackedRotTrack(rotation, delta);
    }
    if (object->flags & ANIM_OBJECT_HAS_SKIN) {
        sAnimObjectSkinned *skinned = object->skinned;

        if (skinned->playState == PATH_PLAYING) {
            skinned->state.blendEndTime += delta;
            skinned->state.endTime += delta;
            skinned->state.startTime += delta;
            skinned->state.blendStartTime += delta;
            Anim_Pose(&skinned->pose, &skinned->state, delta, &g_vec3Zero, (sMat33 *)&g_mat33Identity, TRUE);
            if (skinned->mode == PATH_ONCE
                    && skinned->state.frame > skinned->state.anim->numFrames - LAST_FRAMES) {
                skinned->playState = PATH_PAUSED;
            }
        }
    }
}

/* Puts the objects of a list `delta` ms later, for a clock that has jumped. */
void AnimObjects_Delay(sAnimObject **objects, u32 count, int delta) {
    u32 i;

    for (i = 0; i < count; i++) {
        AnimObject_Delay(objects[i], delta);
    }
}

/* Starts an object from the beginning, at `time`. An animation that has already stopped at its end does not
   move again: only its start changes. */
void AnimObject_Start(sAnimObject *object, u32 time) {
    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
        Path_PlayCtrl_Start(&object->shape->ctrl, time);
        Path_PlayCtrl_Start(object->shape->position->ctrl, time);
        Path_PlayCtrl_Start(object->shape->rotation->ctrl, time);
    }
    if (object->flags & ANIM_OBJECT_HAS_SKIN) {
        object->skinned->state.startTime = time;
    }
}

/* Starts the objects of a list from the beginning, at `time`. */
void AnimObjects_Start(sAnimObject **objects, u32 count, u32 time) {
    u32 i;

    for (i = 0; i < count; i++) {
        AnimObject_Start(objects[i], time);
    }
}

/* Puts `extension`, with its dot, in place of what `name` has from its first dot on. */
void FileName_SetExtension(char *name, const char *extension) {
    while (*name != '\0' && *name != '.') {
        name++;
    }
    do {
        *name++ = *extension++;
    } while (extension[-1] != '\0');
}

/* Loads the files of an object, which go by its name: a shape, or a skin with a skeleton and an animation.
   The name keeps the extension of the last one. */
void AnimObject_Load(sAnimObject *object) {
    void *phys;

    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
        sAnimObjectShape *shape = object->shape;

        FileName_SetExtension(object->name, ".shp");
        shape->shape = Res_Load(object->name, NULL, 0, &phys, object->name);
    }
    if (object->flags & ANIM_OBJECT_HAS_SKIN) {
        sAnimObjectSkinned *skinned = object->skinned;
        sAnim *anim;

        FileName_SetExtension(object->name, ".skn");
        skinned->skin = Res_Load(object->name, NULL, 0, &phys, object->name);
        FileName_SetExtension(object->name, ".skl");
        skinned->skel = Res_Load(object->name, NULL, 0, &phys, object->name);
        FileName_SetExtension(object->name, ".anm");
        anim = Res_Load(object->name, NULL, 0, &phys, object->name);
        AnimState_Init(&skinned->state, anim, skinned->skel);
        AnimState_SetRate(&skinned->state, anim->framesPerSecond);
    }
}
