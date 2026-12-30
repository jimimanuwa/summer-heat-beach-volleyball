// cameras.h -- the cameras of the game, which one is in use, and the wipe from one scene to the next
//
// "DYNAMIC 1", "BASELINE", "UMPIRE", "NET", "NET REVERSE" and "CORNER 1" are from the texts of the game, and
// "flyby" and "unlockables" from the names of files. The other names are invented unless noted.

#ifndef CAMERAS_H
#define CAMERAS_H

#include "camera.h"
#include "common.h"
#include "game.h"
#include "gamecam.h"
#include "picture.h"
#include "vec.h"

// What Cameras_Select() takes. The first three can be chosen in the menu of the pause.
typedef enum {
    CAMERA_DYNAMIC_1,
    CAMERA_DYNAMIC_2,
    CAMERA_BASELINE,
    CAMERA_DYNAMIC_3,                       // it has no name in the texts
    CAMERA_UMPIRE,
    CAMERA_NET,
    CAMERA_NET_REVERSE,
    CAMERA_CORNER_1,
    CAMERA_CORNER_2,
    CAMERA_CORNER_3,
    CAMERA_CORNER_4,
    CAMERA_PLAYER_1,                        // behind a player
    CAMERA_PLAYER_2,
    CAMERA_PLAYER_3,
    CAMERA_PLAYER_4,
    CAMERA_OVER_BALL,
    CAMERA_BOWLS_AREA,
    CAMERA_ABOVE,                           // everybody is in sight
    CAMERA_SIDE,                            // the side of the court that is the nearest to the ball
    CAMERA_FILM,                            // what Cameras_SetFilm() made
    CAMERA_FREE,
    CAMERA_FIXED,
    CAMERA_BOWL,                            // over one ball
    CAMERA_POINT,                           // where Cameras_SetPosition() and Cameras_SetTarget() say
    CAMERA_NERD_SMASH,
    CAMERA_HOUSE,
    CAMERA_HEAD,                            // behind the head of a player
    CAMERA_FILE
} eCamera;

// What the film of a file is about: a player, whom it follows, or the place
typedef enum {
    FILM_PLAYER_1,
    FILM_PLAYER_2,
    FILM_PLAYER_3,
    FILM_PLAYER_4,
    FILM_STILL = 100,                       // only its first frame: it does not move
    FILM_PLACE = 101
} eFilmSubject;

// What of a player such a film follows. The names are after the prototype's
enum {
    FILM_JOINT_HEAD,
    FILM_JOINT_CHEST,
    FILM_JOINT_ROOT,
    FILM_JOINT_FLOOR,                       // where he stands: not a bone
    NUM_FILM_JOINTS
};

typedef enum {
    WIPE_NONE,                              // the camera changes at once
    WIPE_BALL,
    WIPE_BLACK,
    WIPE_WHITE
} eWipe;

extern sGameCam *g_gameCam;                 // the one in use
extern eCamera   g_cameraKind;               // the same, by its number
extern sCamera   gGameRdrCam;               // of the renderer: what Cameras_Apply() writes

void Cameras_Init(void);
void Cameras_LoadNames(void);
void Cameras_Update(u32 time, u32 elapsed);
void Cameras_Apply(void);
void Cameras_StartAnim(u32 time);
void Cameras_SetFilm(const sVec3 *points, const u32 *times, u32 numPoints, const sVec3 *targets,
                     const u32 *targetTimes, u32 numTargets);
void Cameras_SetKeepPlace(int keepPlace);           // a camera that is selected starts where the last one was
void Cameras_SetManualAfterWipe(int isManual);
void Cameras_SetManual(int isManual);               // does the player turn it?
void Cameras_ForgetPrevious(void);
void Wipe_SetKind(eWipe kind);                      // of the next one
int  Wipe_Start(void);
void Wipe_Reset(void);
int  Wipe_IsPastMiddle(void);
int  Wipe_IsCovered(void);
int  Wipe_IsStopped(void);
int  Wipe_IsOver(void);                             // or past its middle
void Cameras_SelectAfterWipe(eCamera camera);
void Cameras_SelectFileAfterWipe(const char *name, eFilmSubject subject, int joint);
void Cameras_Select(eCamera camera);
void Cameras_SelectFile(const char *name, eFilmSubject subject, int joint);
void Cameras_SelectPrevious(void);
void Cameras_SetPosition(f32 x, f32 y, f32 z);      // of CAMERA_POINT
void Cameras_SetTarget(f32 x, f32 y, f32 z);
void Cameras_SetBowl(int ball);                     // of CAMERA_BOWL
void Camera_Draw(const sGameCam *cam);
u16  Angle_Clamp(u16 angle, u16 middle, u16 range);
void VB_Cam_SetInGameSide(u8 isReverse);

#endif
