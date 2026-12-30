// gamecam.c -- what the cameras of the game have in common: films, and looking at a point

#include "common.h"
#include "gamecam.h"
#include "mat.h"
#include "path.h"
#include "quat.h"
#include "vec.h"

/* Sets the time that some tracks of a film (GAMECAM_TRACK_...) count from. A track that the film does not
   have is passed over. In the films of the disc all the tracks share one control, that of the cuts too, so
   one track is enough to move them all. */
void GameCamAnim_SetStartTime(const sGameCamAnim *anim, u32 tracks, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    if ((tracks & GAMECAM_TRACK_POS) && pos != NULL) {
        Path_PlayCtrl_SetStartTime(pos->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_ROT) && rot != NULL) {
        Path_PlayCtrl_SetStartTime(rot->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_FOV) && fov != NULL) {
        Path_PlayCtrl_SetStartTime(fov->ctrl, time);
    }
}

/* Sets the speed of some tracks of a film (GAMECAM_TRACK_...), and with it how long they last. A track that
   the film does not have is passed over. Nothing calls it. */
void GameCamAnim_SetFramesPerSecond(const sGameCamAnim *anim, u32 tracks, f32 framesPerSecond) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    if ((tracks & GAMECAM_TRACK_POS) && pos != NULL) {
        Path_PlayCtrl_SetFramesPerSecond(pos->ctrl, framesPerSecond);
    }
    if ((tracks & GAMECAM_TRACK_ROT) && rot != NULL) {
        Path_PlayCtrl_SetFramesPerSecond(rot->ctrl, framesPerSecond);
    }
    if ((tracks & GAMECAM_TRACK_FOV) && fov != NULL) {
        Path_PlayCtrl_SetFramesPerSecond(fov->ctrl, framesPerSecond);
    }
}

/* Stops some tracks of a film (GAMECAM_TRACK_...) where they are at `time`. A track that the film does not
   have is passed over. In the films of the disc all the tracks share one control, that of the cuts too. */
void GameCamAnim_Pause(const sGameCamAnim *anim, u32 tracks, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    if ((tracks & GAMECAM_TRACK_POS) && pos != NULL) {
        Path_PlayCtrl_Pause(pos->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_ROT) && rot != NULL) {
        Path_PlayCtrl_Pause(rot->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_FOV) && fov != NULL) {
        Path_PlayCtrl_Pause(fov->ctrl, time);
    }
}

/* Lets some tracks of a film (GAMECAM_TRACK_...) go on from where GameCamAnim_Pause() stopped them: `time` is
   now. A track that the film does not have is passed over. Nothing calls it. */
void GameCamAnim_Resume(const sGameCamAnim *anim, u32 tracks, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    if ((tracks & GAMECAM_TRACK_POS) && pos != NULL) {
        Path_PlayCtrl_Resume(pos->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_ROT) && rot != NULL) {
        Path_PlayCtrl_Resume(rot->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_FOV) && fov != NULL) {
        Path_PlayCtrl_Resume(fov->ctrl, time);
    }
}

/* Plays some tracks of a film (GAMECAM_TRACK_...) from their start, which is at `time`. A track that the film
   does not have is passed over. Nothing calls it: see GameCam_StartAnim(). */
void GameCamAnim_Start(const sGameCamAnim *anim, u32 tracks, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    if ((tracks & GAMECAM_TRACK_POS) && pos != NULL) {
        Path_PlayCtrl_Start(pos->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_ROT) && rot != NULL) {
        Path_PlayCtrl_Start(rot->ctrl, time);
    }
    if ((tracks & GAMECAM_TRACK_FOV) && fov != NULL) {
        Path_PlayCtrl_Start(fov->ctrl, time);
    }
}

/* Chooses how some tracks of a film (GAMECAM_TRACK_...) play: once, in a loop, backwards. A track that the
   film does not have is passed over. Nothing calls it. */
void GameCamAnim_SetMode(const sGameCamAnim *anim, u32 tracks, ePathMode mode) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    if ((tracks & GAMECAM_TRACK_POS) && pos != NULL) {
        Path_PlayCtrl_SetMode(pos->ctrl, mode);
    }
    if ((tracks & GAMECAM_TRACK_ROT) && rot != NULL) {
        Path_PlayCtrl_SetMode(rot->ctrl, mode);
    }
    if ((tracks & GAMECAM_TRACK_FOV) && fov != NULL) {
        Path_PlayCtrl_SetMode(fov->ctrl, mode);
    }
}

/* sGameCam.start of the cameras that come from a file: plays the film from its start, which is at `time`. The
   film has to have the three tracks. The cuts start too, since they share the control. `cam` is not used. */
void GameCam_StartAnim(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;

    Path_PlayCtrl_Start(pos->ctrl, time);
    Path_PlayCtrl_Start(rot->ctrl, time);
    Path_PlayCtrl_Start(fov->ctrl, time);
}

/* Between the last frame of a shot and the first of the next one, the camera stays where it was. */
void GameCam_UpdateAnim(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;
    sPathFloatTrack *fov = anim->fov;
    sPathEventTrack *cuts = anim->cuts;

    Path_UpdateEventTrack(cuts, time);
    if (!cuts->isHit) {
        Path_UpdatePosTrack(pos, time);
        Vec3_Copy(&cam->eye.pos, &pos->value);
        Path_UpdateRotTrack(rot, time);
        Mat33_FromQuat(&cam->rot, &rot->value);
        Path_UpdateFloatTrack(fov, time);
        cam->fov = fov->value;
    }
}

/* Turns the camera towards its target, with no roll. The second row is turned over, to point up. */
void GameCam_LookAtTarget(sGameCam *cam) {
    sMat33 *mat = &cam->rot;
    sVec3 direction;

    Vec3_Subtract(&direction, &cam->target.pos, &cam->eye.pos);
    Vec3_NormalizeFast(&direction);
    Mat33_FromDirection(mat, &direction);
    mat->m[1][0] = -mat->m[1][0];
    mat->m[1][1] = -mat->m[1][1];
    mat->m[1][2] = -mat->m[1][2];
}
