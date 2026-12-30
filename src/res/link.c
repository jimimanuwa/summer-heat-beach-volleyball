// link.c -- turns the offsets of some files into pointers, after they are loaded
//
// Every name is invented. Where the unit begins is not known.

#include "common.h"
#include "gamecam.h"
#include "link.h"
#include "path.h"
#include "pathdraw.h"
#include "resdata.h"
#include "sound.h"
#include "subskel.h"

#define FILE_LINKED         0x1         // the first flag of all these files

#define GAMECAM_TRACKS      (GAMECAM_TRACK_POS | GAMECAM_TRACK_ROT | GAMECAM_TRACK_FOV)

/* Turns the offsets of a file ".ess" into pointers, only the first time. The offsets inside each particle
   system are left: VBPart_Link() is for those. */
void SubSkelSet_Link(sSubSkelSet *set) {
    sSubSkel *subSkel;
    u32 i;

    if (set->flags & FILE_LINKED) {
        return;
    }
    set->flags |= FILE_LINKED;
    set->subSkels = (sSubSkel *)((u32)set->subSkels + (u32)set);
    subSkel = set->subSkels;
    for (i = 0; i < set->numSubSkels; i++) {
        subSkel->skel = (sSkel *)((u32)subSkel->skel + (u32)set);
        if (subSkel->system != NULL) {
            subSkel->system = (sVBParticleSystem *)((u32)subSkel->system + (u32)set);
        }
        subSkel++;
    }
}

/* Turns no offset into a pointer: only makes the first key come after the last one. Only the first time. */
static void PathPlayCtrl_Link(sPathPlayCtrl *ctrl) {
    if (!(ctrl->flags & FILE_LINKED)) {
        ctrl->flags |= FILE_LINKED | PATH_CTRL_CLOSED;
    }
}

/* Links the film of a camera, stops it at its start, and gives the camera what plays it. */
void GameCam_Link(sGameCam *cam) {
    if (cam->flags & FILE_LINKED) {
        return;
    }
    cam->flags |= FILE_LINKED;

    cam->anim.pos = (sPathPosTrack *)((u32)cam + (u32)cam->anim.pos);
    cam->anim.pos->path = (sPath *)((u32)cam + (u32)cam->anim.pos->path);
    cam->anim.pos->ctrl = (sPathPlayCtrl *)((u32)cam + (u32)cam->anim.pos->ctrl);

    cam->anim.rot = (sPathRotTrack *)((u32)cam + (u32)cam->anim.rot);
    cam->anim.rot->keys = (sQuat *)((u32)cam + (u32)cam->anim.rot->keys);
    cam->anim.rot->ctrl = (sPathPlayCtrl *)((u32)cam + (u32)cam->anim.rot->ctrl);

    cam->anim.fov = (sPathFloatTrack *)((u32)cam + (u32)cam->anim.fov);
    cam->anim.fov->keys = (f32 *)((u32)cam + (u32)cam->anim.fov->keys);
    cam->anim.fov->ctrl = (sPathPlayCtrl *)((u32)cam + (u32)cam->anim.fov->ctrl);

    cam->anim.cuts = (sPathEventTrack *)((u32)cam + (u32)cam->anim.cuts);
    cam->anim.cuts->keys = (u32 *)((u32)cam + (u32)cam->anim.cuts->keys);
    cam->anim.cuts->ctrl = (sPathPlayCtrl *)((u32)cam + (u32)cam->anim.cuts->ctrl);

    Path_Link(cam->anim.pos->path);
    PathPlayCtrl_Link(cam->anim.pos->ctrl);
    PathPlayCtrl_Link(cam->anim.rot->ctrl);
    PathPlayCtrl_Link(cam->anim.fov->ctrl);
    PathPlayCtrl_Link(cam->anim.cuts->ctrl);

    cam->start = GameCam_StartAnim;
    cam->update = GameCam_UpdateAnim;
    GameCamAnim_SetStartTime(&cam->anim, GAMECAM_TRACKS, 0);
    GameCamAnim_Pause(&cam->anim, GAMECAM_TRACKS, 0);
}

/* Turns the offsets of an object of the level into pointers, only the first time. The path of a shape counts
   from the time 0. The files that it names are not loaded here: see AnimObject_Load(). */
void AnimObject_Link(sAnimObject *object) {
    if (object->flags & ANIM_OBJECT_LINKED) {
        return;
    }
    object->flags |= ANIM_OBJECT_LINKED;
    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
        sAnimObjectShape *shape;
        sPathPlayCtrl *ctrl;

        object->shape = (sAnimObjectShape *)((u32)object + (u32)object->shape);
        shape = object->shape;
        ctrl = &shape->ctrl;
        shape->position = (sPathPosTrack *)((u32)object + (u32)shape->position);
        shape->position->path = (sPath *)((u32)object + (u32)shape->position->path);
        shape->position->ctrl = ctrl;
        shape->rotation = (sPathPackedRotTrack *)((u32)object + (u32)shape->rotation);
        shape->rotation->keys = (u32 *)((u32)object + (u32)shape->rotation->keys);
        shape->rotation->ctrl = ctrl;
        Path_Link(shape->position->path);
        PathPlayCtrl_Link(ctrl);
        Path_PlayCtrl_SetStartTime(ctrl, 0);
    }
    if (object->flags & ANIM_OBJECT_HAS_SKIN) {
        object->skinned = (sAnimObjectSkinned *)((u32)object + (u32)object->skinned);
    }
}

/* Turns the offset of the emitters of a level into a pointer, only the first time. */
void LevelSounds_Link(sLevelSounds *sounds) {
    if (!(sounds->flags & FILE_LINKED)) {
        sounds->flags |= FILE_LINKED;
        sounds->emitters = (sSoundEmitter *)((u32)sounds->emitters + (u32)sounds);
    }
}
