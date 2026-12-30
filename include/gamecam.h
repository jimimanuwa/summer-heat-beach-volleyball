// gamecam.h -- what moves the camera of the game (names are invented unless noted)
//
// A sGameCam begins as a file: GameCam_Link() turns its offsets into addresses and gives it
// GameCam_StartAnim() and GameCam_UpdateAnim().

#ifndef GAMECAM_H
#define GAMECAM_H

#include "camera.h"
#include "common.h"
#include "mat.h"
#include "path.h"
#include "vec.h"

// A film: what each thing is at a time
typedef struct {
    sPathPosTrack   *pos;
    sPathRotTrack   *rot;
    sPathFloatTrack *fov;
    sPathEventTrack *cuts;
} sGameCamAnim;

// The tracks that a GameCamAnim_...() is about
#define GAMECAM_TRACK_POS       0x01
#define GAMECAM_TRACK_ROT       0x02
#define GAMECAM_TRACK_FOV       0x04

typedef struct sGameCam {
    sPathSpring  eye;
    sPathSpring  target;                    // what it looks at
    sMat33       rot;
    u16          pitch;                     // the same as `rot`, for the cameras that the player turns
    u16          yaw;
    u16          roll;
    f32          fov;
    u8           unk78[0x14];
    sGameCamAnim anim;
    void       (*start)(struct sGameCam *cam, sGameCamAnim *anim, u32 time);
    void       (*update)(struct sGameCam *cam, sGameCamAnim *anim, u32 time);
    u32          flags;                     // 1: the offsets are addresses already, see GameCam_Link()
} sGameCam;

void GameCamAnim_SetStartTime(const sGameCamAnim *anim, u32 tracks, u32 time);
void GameCamAnim_SetFramesPerSecond(const sGameCamAnim *anim, u32 tracks, f32 framesPerSecond);
void GameCamAnim_Pause(const sGameCamAnim *anim, u32 tracks, u32 time);
void GameCamAnim_Resume(const sGameCamAnim *anim, u32 tracks, u32 time);
void GameCamAnim_Start(const sGameCamAnim *anim, u32 tracks, u32 time);
void GameCamAnim_SetMode(const sGameCamAnim *anim, u32 tracks, ePathMode mode);
void GameCam_StartAnim(sGameCam *cam, sGameCamAnim *anim, u32 time);
void GameCam_UpdateAnim(sGameCam *cam, sGameCamAnim *anim, u32 time);
void GameCam_LookAtTarget(sGameCam *cam);

#endif
