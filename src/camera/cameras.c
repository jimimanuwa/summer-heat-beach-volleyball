// cameras.c -- the cameras of the game, which one is in use, and the wipe from one scene to the next

#include "animobj.h"
#include "camera.h"
#include "cameras.h"
#include "common.h"
#include "court.h"
#include "game.h"
#include "gamecam.h"
#include "house.h"
#include "libc.h"
#include "mat.h"
#include "path.h"
#include "pathdraw.h"
#include "picture.h"
#include "player.h"
#include "prim.h"
#include "res.h"
#include "vec.h"

#define SECONDS_PER_MS          0.001f
#define CAMERA_NEAR             0.01f
#define CAMERA_FAR              1200.0f
#define CAMERA_FOV              0.87266463f         // 50 degrees
#define ANGLE_90                0x4000
#define ANGLE_180               0x8000
#define ANGLE_270               0xc000
#define ANGLE_PER_DEGREE        (65536.0f / 360.0f)
#define VIEW_MARGIN             DEGREES(5)          // guess: kept free at each edge of the picture
#define NUM_FILM_POINTS         10
#define NUM_POINTS              40
#define NUM_NAMES               23
#define NAME_SIZE               32
#define TEXT_CAMERA_NAMES       576

#define TICKS_PER_MS            0.0625f
#define MIN_FOV                 0.4f
#define STICK_CENTER            127.0f
#define TURN_SPEED              5.12f     // of the manual cameras, when the stick is one step from the center
#define ZOOM_SPEED              0.0004f
#define MOVE_SPEED              0.004f
#define FREE_MOVE_SPEED         0.00256f                    // of CAMERA_FREE

// The walk through the beach house. The film counts milliseconds
#define HOUSE_PLAY_SPEED        32.0f                       // twice as fast as it was made
#define HOUSE_SEEK_SPEED        128.0f                      // to the next spot: eight times
#define HOUSE_WIND_SPEED        0.5f                        // for each step of L2 and R2
#define HOUSE_TURN_SPEED        2.56f
#define HOUSE_ZOOM_SPEED        0.004f

// The manual camera around the head of a player, in metres
#define HEAD_MIN_DISTANCE       1.5f
#define HEAD_MAX_DISTANCE       4.5f
#define HEAD_DISTANCE_SPEED     0.008f
#define HEAD_MIN_HEIGHT         0.5f                        // of the camera, over the sand

// The lowest byte is the red
#define COLOR_WHITE             0xffffffff
#define COLOR_BLUE              0xffff0000
#define COLOR_GREEN             0xff00ff00
#define COLOR_RED               0xff0000ff

#define NAME_COLOR              Color_FromBytes(255, 255, 255, 255)
#define NAME_COLOR_MANUAL       Color_FromBytes(255, 255, 0, 0)
#define PICTURE_COLOR           0x327f7f7f

// How the film of the beach house goes
typedef enum {
    HOUSE_BY_HAND,
    HOUSE_PLAYS,
    HOUSE_BACK,                                     // to the next spot
    HOUSE_FORWARD
} eHouseMode;

// Places around the court
enum {
    PLACE_UMPIRE,
    PLACE_NET,
    PLACE_NET_REVERSE,
    PLACE_CORNER_1,
    PLACE_CORNER_2,
    PLACE_CORNER_3,
    PLACE_CORNER_4,
    NUM_PLACES
};

// The cameras that look after themselves
enum {
    AUTO_DYNAMIC,
    AUTO_UMPIRE,
    AUTO_BASELINE,
    AUTO_NET,
    AUTO_CORNER,
    AUTO_PLAYER,
    AUTO_OVER_BALL,
    AUTO_BOWLS_AREA,
    AUTO_ABOVE,
    AUTO_SIDE,
    AUTO_FILM,
    AUTO_FIXED,
    AUTO_BOWL,
    AUTO_POINT,
    AUTO_NERD_SMASH,
    AUTO_HEAD,
    NUM_AUTO_CAMERAS
};

// The ones that the player turns
enum {
    MANUAL_DYNAMIC,
    MANUAL_UMPIRE,
    MANUAL_NET,
    MANUAL_CORNER,
    MANUAL_PLAYER,
    MANUAL_OVER_BALL,
    MANUAL_BOWLS_AREA,
    MANUAL_ABOVE,
    MANUAL_SIDE,
    MANUAL_FREE,
    MANUAL_BOWL,
    NUM_MANUAL_CAMERAS
};

typedef struct {
    int         netIdx;                             // (prototype name)
    int         cornerIdx;                          // (prototype name)
    u8          player;
    // What the film of CAMERA_FILM is made of. guess: the second path was meant for the targets, but
    // Cameras_SetFilm() puts them in the first, and nothing reads the second. The two tracks share one
    // control, and it uses the second frames: nothing uses the first.
    sPathPosTrack filmPosTrack;
    sPathRotTrack filmRotTrack;
    sPathPlayCtrl filmCtrl;
    sPath       filmPaths[2];
    sPathPoint  filmPoints[2][NUM_FILM_POINTS];
    u32         filmFrames[2][NUM_FILM_POINTS];
    f32         distance;                           // of a camera that is turned, to its target
    sVec3      *place;
    sVec3      *pInterestPos;                       // (prototype name)
    u16         pitch;                              // the middle of where a camera may be turned to
    u16         pitchRange;
    u16         yaw;
    u16         yawRange;
    u16         sideYaw;
    f32         inGameBlend;                        // (prototype name)
    int         joint;
    sMat33      filmRot;                            // of CAMERA_FILE, not of CAMERA_FILM: it turns a film
                                                    // about a player with him
    int         bowl;
    int         houseTime;
    f32         houseFov;
    u16         housePitch;
    u16         houseYaw;
    eHouseMode  houseMode;
    int         houseSpot;                          // the one that it goes to
    int         isHouseFollowed;                    // does it look where the film does?
} sCameraState;

typedef struct {
    eWipe kind;
    int   isAsked;
    int   hasCamera;                                // one to select in the middle
    int   isRunning;
    u32   startTime;
    u32   endTime;
    u32   length;
    u32   middleTime;
    int   isPastMiddle;
    eCamera camera;
    int   isFile;
    char  name[32];
    eFilmSubject subject;
    int   joint;
    int   isManual;
    eWipe nextKind;
} sWipe;

// About the axis of the first row
static inline void Mat33_SetRotationX(sMat33 *mat, u16 angle) {
    f32 sine = Angle_Sin(angle);
    f32 cosine = Angle_Cos(angle);

    mat->m[0][0] = 1.0f;
    mat->m[0][1] = 0.0f;
    mat->m[0][2] = 0.0f;
    mat->m[1][0] = 0.0f;
    mat->m[1][1] = cosine;
    mat->m[1][2] = sine;
    mat->m[2][0] = 0.0f;
    mat->m[2][1] = -sine;
    mat->m[2][2] = cosine;
}

// Goes a part of the shortest way to another angle
static inline void Angle_Approach(u16 *angle, u16 to, f32 ticks, f32 part) {
    s16 way = to - *angle;
    s16 step = ticks * (way * part);

    *angle += step;
}

// Or throws, in the beach bowls
static inline int Player_IsServing(sPlayer *player) {
    return g_game.playerMode->getMovement(player) <= MOVEMENT_CPU_CTRL_SERVE;
}

static void Camera_FindAngles(sGameCam *cam);
static void Cameras_FindPlaces(void);
static void Cameras_Use(sGameCam *cam, u16 *name);
static void Cameras_GetBall(sVec3 *position);
static void Cameras_InitAuto(void);
static void Cameras_InitManual(void);
static void Cameras_SetDynamic(u8 idx);
static void Cameras_SetNet(u8 end);
static void Cameras_SetCorner(u8 corner);
static void Cameras_SetPlayer(u8 player);
static void Camera_StartHouse(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateHouse(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateStill(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdatePlayerFilm(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Wipe_Begin(u32 time);
static void Camera_InitDynamic(void);
static void Camera_InitBaseline(void);
static void Camera_InitUmpire(void);
static void Camera_InitNet(void);
static void Camera_InitCorner(void);
static void Camera_InitPlayer(void);
static void Camera_InitOverBall(void);
static void Camera_InitBowlsArea(void);
static void Camera_InitAbove(void);
static void Camera_InitSide(void);
static void Camera_InitFilm(void);
static void Camera_InitFixed(void);
static void Camera_InitBowl(void);
static void Camera_InitPoint(void);
static void Camera_InitNerdSmash(void);
static void Camera_InitHead(void);
static void ManualCamera_InitDynamic(void);
static void ManualCamera_InitUmpire(void);
static void ManualCamera_InitNet(void);
static void ManualCamera_InitCorner(void);
static void ManualCamera_InitPlayer(void);
static void ManualCamera_InitOverBall(void);
static void ManualCamera_InitBowlsArea(void);
static void ManualCamera_InitAbove(void);
static void ManualCamera_InitSide(void);
static void ManualCamera_InitFree(void);
static void ManualCamera_InitBowl(void);
static void Camera_StartDynamic(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartBaseline(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartUmpire(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartNet(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartCorner(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartPlayer(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartOverBall(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartBowlsArea(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartAbove(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartSide(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartFilm(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_StartBowl(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartNerdSmash(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_StartHead(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateDynamic(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateBaseline(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateUmpire(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateNet(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateCorner(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdatePlayer(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateOverBall(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateBowlsArea(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateAbove(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateSide(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateFilm(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateBowl(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateNerdSmash(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_UpdateHead(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateDynamic(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateUmpire(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateNet(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateCorner(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdatePlayer(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateOverBall(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateBowlsArea(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateAbove(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateSide(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateFree(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_UpdateBowl(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void ManualCamera_StartPlayer(sGameCam *cam, sGameCamAnim *anim, u32 time);
static void Camera_PlaceDynamic(sVec3 *pos, sVec3 *target, f32 fov);
static void Camera_PlaceBaseline(sVec3 *pos, sVec3 *target);
static void Camera_PlaceUmpire(sVec3 *pos, sVec3 *target);
static void Camera_PlaceNet(sVec3 *pos, sVec3 *target);
static void Camera_PlaceCorner(sVec3 *pos, sVec3 *target);
static void Camera_PlacePlayer(sVec3 *pos, sVec3 *target);
static void Camera_PlaceOverBall(sVec3 *pos, sVec3 *target);
static void Camera_PlaceBowlsArea(sVec3 *pos, sVec3 *target);
static void Camera_PlaceAbove(sVec3 *pos, sVec3 *target, f32 fov);
static void Camera_PlaceSide(sVec3 *pos, sVec3 *target);
static void ManualCamera_PlaceBowl(sVec3 *pos, sVec3 *target);
static void Camera_PlaceNerdSmash(sVec3 *pos, sVec3 *target);
static void Camera_PlaceHead(sVec3 *pos, sVec3 *target);
static void Wipe_Update(u32 time);
static void Cameras_FindPoints(int allPlayers);
static int  Camera_PlaceBehindServer(sVec3 *pos, sVec3 *target, sPlayer *player);

sGameCam *g_gameCam = NULL;
u16      *g_currentCameraName = NULL;
sGameCam *g_previousCam = NULL;
u16      *g_previousCameraName = NULL;
int       g_isCameraManual = FALSE;
int       g_keepCameraPlace = FALSE;

// The middle of the court, which CAMERA_DYNAMIC_1 always shows (invented name)
sVec3 g_cameraCourtPoints[4] = {
    { -1.5f, 0.0f, -1.5f }, { -1.5f, 0.0f, 1.5f }, { 1.5f, 0.0f, -1.5f }, { 1.5f, 0.0f, 1.5f }
};

// A film as Cameras_SetFilm() takes it: where the camera is and what it looks at, each with its times, in
// milliseconds. Nothing uses it, nor calls that function (prototype names)
u32 routePosTime[] = { 0, 2000, 4000, 6000, 8000, 10000 };
sVec3 routePos[] = {
    { -4.0f, 1.0f, -3.0f }, { -2.0f, 1.0f, 1.0f }, { 0.0f, 1.0f, 1.0f },
    { 1.5f, 1.0f, 4.0f }, { 5.6f, 1.0f, 4.5f }, { 7.0f, 1.0f, 6.7f }
};
u32 routeRotTime[] = { 0, 1000, 5000, 5500, 6000, 10000 };
sVec3 routeRot[] = {
    { -4.0f, 1.0f, 1.0f }, { -2.0f, 2.0f, 5.0f }, { 6.0f, 3.0f, 5.0f },
    { 7.5f, 2.0f, 8.0f }, { 11.6f, 1.0f, 8.5f }, { 13.0f, 1.0f, 10.7f }
};

// The bones that a film from a file may follow, by FILM_JOINT_...: the one of the floor is not read
u32 g_cameraPlayerBones[NUM_FILM_JOINTS] = { 22, 14, 0 };   // (invented name)
u32 gVBCamUmpireBone[NUM_FILM_JOINTS] = { 7, 1 };   // of the umpire: nothing uses it (prototype name)

sGameCam     g_manualCameras[NUM_MANUAL_CAMERAS];
sGameCam     g_autoCameras[NUM_AUTO_CAMERAS];
sCameraState g_cameraState;
sVec3        g_cameraPoints[NUM_POINTS];                  // everything that CAMERA_DYNAMIC_1 has to show
sVec3        g_cameraHighPoints[NUM_POINTS];
sVec3        g_cameraShadowPoints[4][4];
sVec3        g_cameraBallPoints[MAX_BALLS];            // of the balls, the last time they were near the court
sVec3        g_cameraBallPosition;
sVec3        g_cameraPlaces[NUM_PLACES];
u16          g_cameraNames[NUM_NAMES][NAME_SIZE];
sWipe        g_wipe;
eCamera      g_cameraKind;
u32          g_cameraTime;
u32          g_cameraLastTime;
f32          g_cameraElapsed;                             // in seconds
u8           g_numCameraPoints;

/* Sets up all the cameras. The first one in use is CAMERA_FREE. */
void Cameras_Init(void) {
    Camera_Init(&gGameRdrCam);
    Cameras_InitAuto();
    Cameras_InitManual();
    Cameras_LoadNames();
    Cameras_FindPlaces();
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectAfterWipe(CAMERA_FREE);
    g_cameraLastTime = 0;
}

/* Moves the wipe and the camera in use on by one step, in milliseconds. The velocity of the eye is measured
 * afterwards from how far it went, whatever moved it, unless `elapsed` is 0. In the step in which the wipe
 * changes the camera, the angles that are worked out are still those of the old one. */
void Cameras_Update(u32 time, u32 elapsed) {
    sGameCam *cam = g_gameCam;
    sVec3 lastPos;

    g_cameraTime = time;
    g_cameraElapsed = elapsed * SECONDS_PER_MS;
    if (g_wipe.isAsked) {
        Wipe_Begin(time);
    }
    if (g_wipe.isRunning) {
        Wipe_Update(time);
    }
    if (g_gameCam != NULL) {
        Vec3_Copy(&lastPos, &g_gameCam->eye.pos);
        if (g_gameCam->update != NULL) {
            g_gameCam->update(g_gameCam, &g_gameCam->anim, time);
        }
        if (g_cameraElapsed != 0.0f) {
            sVec3 *velocity = &g_gameCam->eye.velocity;

            Vec3_Subtract(velocity, &g_gameCam->eye.pos, &lastPos);
            Vec3_ScaleBy(velocity, 1.0f / g_cameraElapsed);
        }
        if (g_cameraKind != CAMERA_FREE) {
            Camera_FindAngles(cam);
        }
    }
    g_cameraLastTime = g_cameraTime;
}

/* Gives the place, the rotation and the field of view of the camera in use to the one of the renderer. */
void Cameras_Apply(void) {
    sGameCam *cam = g_gameCam;

    Camera_SetTransform(&gGameRdrCam, &cam->rot, &cam->eye.pos);
    Camera_SetLens(&gGameRdrCam, CAMERA_NEAR, CAMERA_FAR, cam->fov, cam->fov);
}

/* Works out the pitch and the yaw from the rotation: a pitch above 0 looks down. If the camera looks straight
 * up or down, both stay as they were. */
static void Camera_FindAngles(sGameCam *cam) {
    const sVec3 *forward = &cam->rot.rows[2];
    f32 length = Float_Sqrt(forward->x * forward->x + forward->z * forward->z);

    if (length > 0.0f) {
        cam->pitch = -Angle_Get(forward->y, length);
        cam->yaw = Angle_Get(forward->x, forward->z);
    }
}

/* Starts the camera in use again: a film that Cameras_SelectFile() selected counts from `time`, and most of
 * the others go at once to where they should be. Does nothing if the camera has no `start`. */
void Cameras_StartAnim(u32 time) {
    if (g_gameCam->start != NULL) {
        g_gameCam->start(g_gameCam, &g_gameCam->anim, time);
    }
}

/* Works out g_cameraPlaces from the size of the court: high up past the ends of the net, and low at the
 * corners. */
static void Cameras_FindPlaces(void) {
    f32 x = g_court.x;
    f32 z = g_court.z;

    Vec3_Set(&g_cameraPlaces[PLACE_UMPIRE], 0.0f, 4.0f, z + 2.0f);
    Vec3_Set(&g_cameraPlaces[PLACE_NET], 0.0f, 2.8f, z + 1.0f);
    Vec3_Set(&g_cameraPlaces[PLACE_NET_REVERSE], 0.0f, 2.8f, -z - 1.0f);
    Vec3_Set(&g_cameraPlaces[PLACE_CORNER_1], -x, 0.6f, z);
    Vec3_Set(&g_cameraPlaces[PLACE_CORNER_2], -x, 0.6f, -z);
    Vec3_Set(&g_cameraPlaces[PLACE_CORNER_3], x, 0.6f, -z);
    Vec3_Set(&g_cameraPlaces[PLACE_CORNER_4], x, 0.6f, z);
}

/* Copies the names of the cameras from the texts of the language. Those of the players become the general
 * ones again, until Cameras_SetPlayer() changes them. */
void Cameras_LoadNames(void) {
    u32 i;

    for (i = 0; i < NUM_NAMES; i++) {
        Text_Copy(g_cameraNames[i], Text_GetString(TEXT_CAMERA_NAMES + i));
    }
}

/*
 * Makes the film of CAMERA_FILM. The second path should be the one of the targets, but it is the first again.
 */
void Cameras_SetFilm(const sVec3 *points, const u32 *times, u32 numPoints, const sVec3 *targets,
                     const u32 *targetTimes, u32 numTargets) {
    sPathPosTrack *pos;
    sPathRotTrack *rot;
    sPathPlayCtrl *ctrl;
    sPath *path;
    sPathPoint *pathPoints;
    u32 *keyFrames;
    u32 i;

    pos = g_autoCameras[AUTO_FILM].anim.pos;
    ctrl = pos->ctrl;
    path = pos->path;
    pathPoints = path->points;
    keyFrames = ctrl->keyFrames;
    path->numPoints = numPoints;
    for (i = 0; i < numPoints; i++) {
        Vec3_Copy(&pathPoints[i].pos, &points[i]);
        keyFrames[i] = times[i];
    }
    ctrl->numKeys = numPoints;
    ctrl->hasKeyFrames = TRUE;
    ctrl->duration = times[numPoints - 1];
    ctrl->mode = PATH_LOOP;
    ctrl->state = PATH_PLAYING;
    Path_Smooth(path);

    rot = g_autoCameras[AUTO_FILM].anim.rot;
    ctrl = rot->ctrl;
    path = &g_cameraState.filmPaths[0];
    pathPoints = path->points;
    keyFrames = ctrl->keyFrames;
    path->numPoints = numTargets;
    for (i = 0; i < numTargets; i++) {
        Vec3_Copy(&pathPoints[i].pos, &targets[i]);
        keyFrames[i] = targetTimes[i];
    }
    ctrl->numKeys = numTargets;
    ctrl->hasKeyFrames = TRUE;
    ctrl->duration = targetTimes[numTargets - 1];
    ctrl->mode = PATH_LOOP;
    ctrl->state = PATH_PLAYING;
    Path_Smooth(path);
}

/* While `keepPlace` is set, a camera that is selected begins where the one before it was, not at a place of
 * its own. Some, such as the one of the net, go back to their own place in the next step. */
void Cameras_SetKeepPlace(int keepPlace) {
    g_keepCameraPlace = keepPlace;
}

/* Copies where a camera is, where it looks and how fast both move. The rotation and the field of view are not
 * copied. */
static void Camera_CopyPlace(sGameCam *to, const sGameCam *from) {
    Vec3_Copy(&to->eye.pos, &from->eye.pos);
    Vec3_Copy(&to->eye.velocity, &from->eye.velocity);
    Vec3_Copy(&to->target.pos, &from->target.pos);
    Vec3_Copy(&to->target.velocity, &from->target.velocity);
}

/* Calls Cameras_SetManual() at once if no wipe runs or the one that does is past its middle, or else keeps
 * `isManual` until a wipe selects a camera. What is done at once is not kept: the next wipe that selects a
 * camera sets what was kept before. */
void Cameras_SetManualAfterWipe(int isManual) {
    if (Wipe_IsOver()) {
        Cameras_SetManual(isManual);
    } else {
        g_wipe.isManual = isManual;
    }
}

/* Changes between the camera that looks after itself and the one that the player turns, by selecting
 * g_cameraKind again; after a film from a file, that is the kind from before the film. The one that the
 * player turns takes its angles, distance and field of view from the other. Does nothing if there is no
 * change. */
void Cameras_SetManual(int isManual) {
    int wasManual;

    if (g_isCameraManual != isManual) {
        wasManual = g_isCameraManual;
        g_isCameraManual = isManual;
        Cameras_Select(g_cameraKind);
        if (!wasManual && isManual == TRUE && g_previousCam != NULL) {
            sVec3 way;
            sGameCam *cam = g_gameCam;

            Vec3_Subtract(&way, &g_previousCam->eye.pos, &g_previousCam->target.pos);
            g_cameraState.distance = Vec3_GetLength(&way);
            cam->pitch = g_previousCam->pitch;
            cam->yaw = g_previousCam->yaw;
            cam->fov = g_previousCam->fov;
        }
    }
}

/* Leaves Cameras_SelectPrevious() nothing to go back to, until another camera is selected: the one in use now
 * becomes the previous one then, and Cameras_SetKeepPlace() still keeps its place. */
void Cameras_ForgetPrevious(void) {
    g_previousCam = NULL;
}

/* Puts a camera in use and starts it; the one before it becomes the previous one. Its name goes to the
 * display, in red if the player turns the cameras. */
static void Cameras_Use(sGameCam *cam, u16 *name) {
    g_previousCam = g_gameCam;
    g_previousCameraName = g_currentCameraName;
    g_gameCam = cam;
    g_currentCameraName = name;
    if (cam->start != NULL) {
        cam->start(cam, &cam->anim, g_cameraTime);
    }
    VB_Hud_SetCamera(g_currentCameraName, 1);
    if (!g_isCameraManual) {
        g_texts[TEXT_CAMERA_NAME].drawnColor = NAME_COLOR;
    } else {
        g_texts[TEXT_CAMERA_NAME].drawnColor = NAME_COLOR_MANUAL;
    }
    if (g_keepCameraPlace && g_previousCam != NULL) {
        Camera_CopyPlace(g_gameCam, g_previousCam);
    }
}

/* Chooses how the next wipe looks. One that runs already goes on as it is. */
void Wipe_SetKind(eWipe kind) {
    if (!g_wipe.isRunning) {
        g_wipe.kind = kind;
    }
    g_wipe.nextKind = kind;
}

/* Starts a wipe that selects no camera. FALSE if one runs already: that one goes on, but it does not select
 * its camera any more either. */
int Wipe_Start(void) {
    g_wipe.hasCamera = FALSE;
    if (!g_wipe.isRunning) {
        g_wipe.isAsked = TRUE;
        g_wipe.isRunning = TRUE;
        g_wipe.isPastMiddle = FALSE;
        return TRUE;
    }
    return FALSE;
}

/* Stops the wipe, but does not hide its picture. CAMERA_POINT is in use from here on, as it is: it is not
 * selected, so g_cameraKind still says the old one. */
void Wipe_Reset(void) {
    g_wipe.isAsked = FALSE;
    g_wipe.isRunning = FALSE;
    g_wipe.kind = WIPE_NONE;
    g_gameCam = &g_autoCameras[AUTO_POINT];
    g_isCameraManual = FALSE;
}

/* TRUE from the middle of a wipe to its end, while its picture goes away. Cameras_Select() makes it TRUE
 * before the middle too. */
int Wipe_IsCovered(void) {
    return g_wipe.isRunning && g_wipe.isPastMiddle;
}

/* Did the last wipe come to its middle? This stays TRUE after its end, and selecting a camera makes it TRUE
 * too. Nothing uses it. */
int Wipe_IsPastMiddle(void) {
    return g_wipe.isPastMiddle;
}

/* A wipe that Cameras_SelectAfterWipe() asked for counts as stopped until Cameras_Update() begins it. */
int Wipe_IsStopped(void) {
    return !g_wipe.isRunning;
}

/* Is there no wipe, or is it past its middle? That does not say that the screen is covered: from the middle
 * to the end the picture goes away. A wipe that Cameras_SelectAfterWipe() asked for counts as none until it
 * begins. */
int Wipe_IsOver(void) {
    return Wipe_IsStopped() || Wipe_IsCovered();
}

/* Starts the picture of the kind that Wipe_SetKind() chose last: 400 milliseconds for WIPE_BALL, 250 for the
 * others. WIPE_NONE has no picture, and takes as long as the last one did. */
static void Wipe_Begin(u32 time) {
    g_wipe.kind = g_wipe.nextKind;
    switch (g_wipe.kind) {
    case WIPE_BALL:
        g_pictures[PICTURE_WIPE_1].isShown = TRUE;
        g_wipe.length = 400;
        Picture_StartMove(PICTURE_WIPE_1, MOVE_SLIDE_IN, g_wipe.length)->data = 1740;
        Picture_StartMove(PICTURE_WIPE_1, MOVE_SPIN, g_wipe.length)->data = 1500;
        break;
    case WIPE_BLACK:
        g_wipe.length = 250;
        g_pictures[PICTURE_WIPE_2].isShown = TRUE;
        Quad_SetColor(&g_pictures[PICTURE_WIPE_2].quad, PICTURE_COLOR);
        Picture_StartMove(PICTURE_WIPE_2, MOVE_FADE_IN_OUT, g_wipe.length)->data = 30;
        break;
    case WIPE_WHITE:
        g_wipe.length = 250;
        g_pictures[PICTURE_WIPE_3].isShown = TRUE;
        Quad_SetColor(&g_pictures[PICTURE_WIPE_3].quad, PICTURE_COLOR);
        Picture_StartMove(PICTURE_WIPE_3, MOVE_FADE_IN_OUT, g_wipe.length)->data = 30;
        break;
    }
    g_wipe.isAsked = FALSE;
    g_wipe.startTime = time;
    g_wipe.endTime = time + g_wipe.length;
    g_wipe.middleTime = time + g_wipe.length / 2;
    g_wipe.isPastMiddle = FALSE;
    g_wipe.isRunning = TRUE;
}

/* Selects the camera of the wipe, if it has one, once the middle is past, and hides the picture at the
 * end. */
static void Wipe_Update(u32 time) {
    if (!g_wipe.isPastMiddle && g_wipe.middleTime < time) {
        g_wipe.isPastMiddle = TRUE;
        if (g_wipe.hasCamera) {
            if (!g_wipe.isFile) {
                Cameras_Select(g_wipe.camera);
                Cameras_SetManual(g_wipe.isManual);
            } else {
                Cameras_SelectFile(g_wipe.name, g_wipe.subject, g_wipe.joint);
                g_isCameraManual = g_wipe.isManual;
            }
        }
    }
    if (g_wipe.endTime < time) {
        g_wipe.isRunning = FALSE;
        switch (g_wipe.kind) {
        case WIPE_BALL:
            g_pictures[PICTURE_WIPE_1].isShown = FALSE;
            break;
        case WIPE_BLACK:
            g_pictures[PICTURE_WIPE_2].isShown = FALSE;
            break;
        case WIPE_WHITE:
            g_pictures[PICTURE_WIPE_3].isShown = FALSE;
            break;
        }
    }
}

/* Selects a camera in the middle of a wipe: the one that runs, or a new one. If the one that runs is past its
 * middle, the camera changes in the next step, and with WIPE_NONE at once. */
void Cameras_SelectAfterWipe(eCamera camera) {
    if (g_wipe.kind == WIPE_NONE) {
        Cameras_Select(camera);
        g_wipe.isAsked = FALSE;
        g_wipe.isRunning = FALSE;
    } else {
        g_wipe.camera = camera;
        g_wipe.isFile = FALSE;
        g_wipe.hasCamera = TRUE;
        if (!g_wipe.isRunning) {
            g_wipe.isAsked = TRUE;
        }
        g_wipe.isPastMiddle = FALSE;
    }
}

/* Selects a film, as Cameras_SelectFile() does, in the middle of a wipe: the one that runs, or a new one. If
 * the one that runs is past its middle, the film begins in the next step, and with WIPE_NONE at once. */
void Cameras_SelectFileAfterWipe(const char *name, eFilmSubject subject, int joint) {
    if (g_wipe.kind == WIPE_NONE) {
        Cameras_SelectFile(name, subject, joint);
        g_wipe.isAsked = FALSE;
        g_wipe.isRunning = FALSE;
    } else {
        g_wipe.isFile = TRUE;
        strcpy(g_wipe.name, name);
        g_wipe.subject = subject;
        g_wipe.joint = joint;
        g_wipe.hasCamera = TRUE;
        if (!g_wipe.isRunning) {
            g_wipe.isAsked = TRUE;
        }
        g_wipe.isPastMiddle = FALSE;
    }
}

/* Selects a camera at once: the one that the player turns, if g_isCameraManual is set and there is one of
 * that kind. A wipe that runs and has not come to its middle does not select its own any more. The kinds from
 * CAMERA_POINT on have no name: what goes to the display is read past the end of g_cameraNames. */
void Cameras_Select(eCamera camera) {
    sGameCam *cam;
    void *phys;

    g_wipe.isPastMiddle = TRUE;
    g_cameraKind = camera;
    switch (camera) {
    case CAMERA_DYNAMIC_2:
        Cameras_SetDynamic(0);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_DYNAMIC] : &g_manualCameras[MANUAL_DYNAMIC];
        break;
    case CAMERA_DYNAMIC_3:
        Cameras_SetDynamic(1);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_DYNAMIC] : &g_manualCameras[MANUAL_DYNAMIC];
        break;
    case CAMERA_DYNAMIC_1:
        Cameras_SetDynamic(2);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_DYNAMIC] : &g_manualCameras[MANUAL_DYNAMIC];
        break;
    case CAMERA_BASELINE:
        cam = &g_autoCameras[AUTO_BASELINE];
        break;
    case CAMERA_UMPIRE:
        Cameras_FindPlaces();
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_UMPIRE] : &g_manualCameras[MANUAL_UMPIRE];
        break;
    case CAMERA_NET:
        Cameras_SetNet(0);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_NET] : &g_manualCameras[MANUAL_NET];
        break;
    case CAMERA_NET_REVERSE:
        Cameras_SetNet(1);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_NET] : &g_manualCameras[MANUAL_NET];
        break;
    case CAMERA_CORNER_1:
        Cameras_SetCorner(0);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_CORNER] : &g_manualCameras[MANUAL_CORNER];
        break;
    case CAMERA_CORNER_2:
        Cameras_SetCorner(1);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_CORNER] : &g_manualCameras[MANUAL_CORNER];
        break;
    case CAMERA_CORNER_3:
        Cameras_SetCorner(2);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_CORNER] : &g_manualCameras[MANUAL_CORNER];
        break;
    case CAMERA_CORNER_4:
        Cameras_SetCorner(3);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_CORNER] : &g_manualCameras[MANUAL_CORNER];
        break;
    case CAMERA_PLAYER_1:
        Cameras_SetPlayer(0);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_PLAYER] : &g_manualCameras[MANUAL_PLAYER];
        break;
    case CAMERA_PLAYER_2:
        Cameras_SetPlayer(1);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_PLAYER] : &g_manualCameras[MANUAL_PLAYER];
        break;
    case CAMERA_PLAYER_3:
        Cameras_SetPlayer(2);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_PLAYER] : &g_manualCameras[MANUAL_PLAYER];
        break;
    case CAMERA_PLAYER_4:
        Cameras_SetPlayer(3);
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_PLAYER] : &g_manualCameras[MANUAL_PLAYER];
        break;
    case CAMERA_OVER_BALL:
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_OVER_BALL] : &g_manualCameras[MANUAL_OVER_BALL];
        break;
    case CAMERA_BOWLS_AREA:
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_BOWLS_AREA] : &g_manualCameras[MANUAL_BOWLS_AREA];
        break;
    case CAMERA_ABOVE:
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_ABOVE] : &g_manualCameras[MANUAL_ABOVE];
        break;
    case CAMERA_SIDE:
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_SIDE] : &g_manualCameras[MANUAL_SIDE];
        break;
    case CAMERA_FILM:
        cam = &g_autoCameras[AUTO_FILM];
        break;
    case CAMERA_FREE:
        cam = &g_manualCameras[MANUAL_FREE];
        break;
    case CAMERA_FIXED:
        cam = &g_autoCameras[AUTO_FIXED];
        break;
    case CAMERA_BOWL:
        cam = !g_isCameraManual ? &g_autoCameras[AUTO_BOWL] : &g_manualCameras[MANUAL_BOWL];
        break;
    case CAMERA_POINT:
        cam = &g_autoCameras[AUTO_POINT];
        break;
    case CAMERA_NERD_SMASH:
        cam = &g_autoCameras[AUTO_NERD_SMASH];
        break;
    case CAMERA_HEAD:
        cam = &g_autoCameras[AUTO_HEAD];
        break;
    case CAMERA_HOUSE:
        cam = Res_Load("cam_unlockables.cam", NULL, 0, &phys, "unlockables.cam");
        cam->start = Camera_StartHouse;
        cam->update = Camera_UpdateHouse;
        break;
    default:
        cam = &g_autoCameras[AUTO_DYNAMIC];
        break;
    }
    Cameras_Use(cam, g_cameraNames[camera]);
}

/* A film from a file, which may be about a player: then it is turned with him and follows one of his joints.
 * The name is the one of CAMERA_FILE, past the end of the names: it is never shown. */
void Cameras_SelectFile(const char *name, eFilmSubject subject, int joint) {
    char file[32];
    void *phys;
    sGameCam *cam;

    g_wipe.isPastMiddle = TRUE;
    strcpy(file, name);
    FileName_SetExtension(file, ".cam");
    cam = Res_Load(file, NULL, 0, &phys, file);
    if (cam != NULL) {
        u8 index = 0;

        g_cameraState.joint = joint;
        switch (subject) {
        case FILM_STILL:
            cam->update = Camera_UpdateStill;
            break;
        case FILM_PLAYER_4:
            index++;
            // fall through
        case FILM_PLAYER_3:
            index++;
            // fall through
        case FILM_PLAYER_2:
            index++;
            // fall through
        case FILM_PLAYER_1:
            Cameras_SetPlayer(index);
            Mat33_SetRotationY(&g_cameraState.filmRot,
                               Angle_Get(g_players[index].facing.x, g_players[index].facing.y) + ANGLE_180);
            cam->update = Camera_UpdatePlayerFilm;
            break;
        case FILM_PLACE:
            cam->update = GameCam_UpdateAnim;
            break;
        }
        Cameras_Use(cam, g_cameraNames[CAMERA_FILE]);
    } else {
        Cameras_Select(CAMERA_DYNAMIC_1);
    }
}

/* Goes back to the camera before this one, if there is one; a second call returns to this one. g_cameraKind
 * does not change. Nothing uses it. */
void Cameras_SelectPrevious(void) {
    if (g_previousCam != NULL) {
        Cameras_Use(g_previousCam, g_previousCameraName);
    }
}

/* Keeps the position of the ball in play in g_cameraBallPosition, or the middle of the court if the ball is
 * not BALL_ENABLED. Nothing reads it. */
static void Cameras_FollowBall(void) {
    if (g_balls[g_ballInPlay].flags & BALL_ENABLED) {
        Cameras_GetBall(&g_cameraBallPosition);
    } else {
        g_cameraBallPosition = g_vec3Zero;
    }
}

/* Copies the position of the ball in play, to g_cameraBallPosition too. */
static void Cameras_GetBall(sVec3 *position) {
    const sVec3 *ball = &g_balls[g_ballInPlay].position;

    g_cameraBallPosition = *ball;
    *position = *ball;
}

/* There is a function like this one for each of g_autoCameras: it says what starts the camera and what moves
 * it, or NULL, and for most of them how the springs go. Some also set a place or a rotation. */
static void Camera_InitDynamic(void) {
    sGameCam *cam = &g_autoCameras[AUTO_DYNAMIC];

    cam->start = Camera_StartDynamic;
    cam->update = Camera_UpdateDynamic;
    cam->eye.inertia = 30.0f;
    cam->eye.drag = 15.0f;
    cam->eye.resist = 0.2f;
    cam->target.inertia = 30.0f;
    cam->target.drag = 20.0f;
    cam->target.resist = 0.5f;
}

static void Camera_InitBaseline(void) {
    sGameCam *cam = &g_autoCameras[AUTO_BASELINE];

    cam->start = Camera_StartBaseline;
    cam->update = Camera_UpdateBaseline;
    cam->eye.inertia = 10.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.2f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.5f;
}

/* The place that is set here does not last: Camera_StartUmpire() sets another. guess: this one is in
 * centimetres, not in metres. */
static void Camera_InitUmpire(void) {
    sGameCam *cam = &g_autoCameras[AUTO_UMPIRE];
    sVec3 *eye = &cam->eye.pos;

    cam->start = Camera_StartUmpire;
    cam->update = Camera_UpdateUmpire;
    Vec3_Set(eye, 0.0f, 400.0f, 800.0f);
    cam->target.inertia = 10.0f;
    cam->target.drag = 6.0f;
    cam->target.resist = 0.03f;
}

static void Camera_InitNet(void) {
    sGameCam *cam = &g_autoCameras[AUTO_NET];

    cam->start = Camera_StartNet;
    cam->update = Camera_UpdateNet;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.03f;
}

static void Camera_InitCorner(void) {
    sGameCam *cam = &g_autoCameras[AUTO_CORNER];

    cam->start = Camera_StartCorner;
    cam->update = Camera_UpdateCorner;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.03f;
}

static void Camera_InitPlayer(void) {
    sGameCam *cam = &g_autoCameras[AUTO_PLAYER];

    cam->start = Camera_StartPlayer;
    cam->update = Camera_UpdatePlayer;
    cam->eye.inertia = 20.0f;
    cam->eye.drag = 20.0f;
    cam->eye.resist = 0.03f;
    cam->target.inertia = 20.0f;
    cam->target.drag = 20.0f;
    cam->target.resist = 0.03f;
}

/* The spring of the target has no inertia and no drag: the target goes to its place in one step. The
 * rotation, straight down, only lasts until Camera_StartOverBall(). */
static void Camera_InitOverBall(void) {
    sGameCam *cam = &g_autoCameras[AUTO_OVER_BALL];

    cam->start = Camera_StartOverBall;
    cam->update = Camera_UpdateOverBall;
    cam->eye.inertia = 10.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.5f;
    cam->target.inertia = 0.0f;
    cam->target.drag = 0.0f;
    cam->target.resist = 0.0f;
    Mat33_SetRotationX(&cam->rot, ANGLE_90);
}

static void Camera_InitBowlsArea(void) {
    sGameCam *cam = &g_autoCameras[AUTO_BOWLS_AREA];

    cam->start = Camera_StartBowlsArea;
    cam->update = Camera_UpdateBowlsArea;
    cam->eye.inertia = 10.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.5f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.03f;
}

static void Camera_InitAbove(void) {
    sGameCam *cam = &g_autoCameras[AUTO_ABOVE];

    cam->start = Camera_StartAbove;
    cam->update = Camera_UpdateAbove;
    cam->eye.inertia = 10.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.5f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.03f;
    Mat33_SetRotationX(&cam->rot, ANGLE_90);
}

/* The springs of this camera have no inertia and no drag: they go to their place in one step. */
static void Camera_InitSide(void) {
    sGameCam *cam = &g_autoCameras[AUTO_SIDE];

    cam->start = Camera_StartSide;
    cam->update = Camera_UpdateSide;
    cam->eye.inertia = 0.0f;
    cam->eye.drag = 0.0f;
    cam->eye.resist = 0.0f;
    cam->target.inertia = 0.0f;
    cam->target.drag = 0.0f;
    cam->target.resist = 0.0f;
}

/* Joins the parts of the film to the camera. The tracks of its position and of its rotation share one
 * control. */
static void Camera_InitFilm(void) {
    sGameCam *cam = &g_autoCameras[AUTO_FILM];

    cam->anim.pos = &g_cameraState.filmPosTrack;
    cam->anim.rot = &g_cameraState.filmRotTrack;
    cam->start = Camera_StartFilm;
    cam->update = Camera_UpdateFilm;
    cam->anim.pos->path = &g_cameraState.filmPaths[0];
    cam->anim.pos->path->points = g_cameraState.filmPoints[0];
    cam->anim.pos->ctrl = &g_cameraState.filmCtrl;
    cam->anim.rot->ctrl = &g_cameraState.filmCtrl;
    g_cameraState.filmPaths[1].points = g_cameraState.filmPoints[1];
    cam->anim.pos->ctrl->keyFrames = g_cameraState.filmFrames[1];
}

/* This camera stays where it is put here: nothing starts it or moves it. */
static void Camera_InitFixed(void) {
    sGameCam *cam = &g_autoCameras[AUTO_FIXED];
    sVec3 *eye;
    sVec3 *target;

    cam->start = NULL;
    cam->update = NULL;
    eye = &cam->eye.pos;
    Vec3_Set(eye, 2.0f, 4.0f, 2.5f);
    target = &cam->target.pos;
    Vec3_Set(target, 0.0f, 2.0f, 6.5f);
    GameCam_LookAtTarget(cam);
}

/* This camera has no start of its own: it goes on from where it was, or from where the last camera was if
 * Cameras_SetKeepPlace() is set. */
static void Camera_InitBowl(void) {
    sGameCam *cam = &g_autoCameras[AUTO_BOWL];

    cam->start = NULL;
    cam->update = Camera_UpdateBowl;
    cam->eye.inertia = 100.0f;
    cam->eye.drag = 40.0f;
    cam->eye.resist = 0.03f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 10.0f;
    cam->target.resist = 0.03f;
}

/* Nothing starts or moves this camera: Cameras_SetPosition() and Cameras_SetTarget() say where it is. */
static void Camera_InitPoint(void) {
    sGameCam *cam = &g_autoCameras[AUTO_POINT];

    cam->start = NULL;
    cam->update = NULL;
}

static void Camera_InitNerdSmash(void) {
    sGameCam *cam = &g_autoCameras[AUTO_NERD_SMASH];

    cam->start = Camera_StartNerdSmash;
    cam->update = Camera_UpdateNerdSmash;
    cam->eye.inertia = 10.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.2f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.5f;
}

static void Camera_InitHead(void) {
    sGameCam *cam = &g_autoCameras[AUTO_HEAD];

    cam->start = Camera_StartHead;
    cam->update = Camera_UpdateHead;
    cam->eye.inertia = 40.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.2f;
    cam->target.inertia = 5.0f;
    cam->target.drag = 5.0f;
    cam->target.resist = 0.5f;
}

static void Cameras_InitAuto(void) {
    u32 i;

    for (i = 0; i < NUM_AUTO_CAMERAS; i++) {
        g_autoCameras[i].fov = CAMERA_FOV;
    }
    Camera_InitDynamic();
    Camera_InitBaseline();
    Camera_InitUmpire();
    Camera_InitNet();
    Camera_InitCorner();
    Camera_InitPlayer();
    Camera_InitOverBall();
    Camera_InitBowlsArea();
    Camera_InitAbove();
    Camera_InitSide();
    Camera_InitFilm();
    Camera_InitFixed();
    Camera_InitBowl();
    Camera_InitPoint();
    Camera_InitNerdSmash();
    Camera_InitHead();
}

/* There is a function like this one for each of g_manualCameras: it says what starts the camera and what
 * moves it. ManualCamera_InitFree() sets a place, and no start. Only this one and ManualCamera_InitBowl() set
 * the springs. */
static void ManualCamera_InitDynamic(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_DYNAMIC];

    cam->start = Camera_StartDynamic;
    cam->update = ManualCamera_UpdateDynamic;
    cam->eye.inertia = 10.0f;
    cam->eye.drag = 7.0f;
    cam->eye.resist = 0.2f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 7.0f;
    cam->target.resist = 0.5f;
}

/* The place that is set here does not last: Camera_StartUmpire() sets another. guess: this one is in
 * centimetres, not in metres. */
static void ManualCamera_InitUmpire(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_UMPIRE];
    sVec3 *eye = &cam->eye.pos;

    cam->start = Camera_StartUmpire;
    cam->update = ManualCamera_UpdateUmpire;
    Vec3_Set(eye, 0.0f, 400.0f, 800.0f);
}

static void ManualCamera_InitNet(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_NET];

    cam->start = Camera_StartNet;
    cam->update = ManualCamera_UpdateNet;
}

static void ManualCamera_InitCorner(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_CORNER];

    cam->start = Camera_StartCorner;
    cam->update = ManualCamera_UpdateCorner;
}

static void ManualCamera_InitPlayer(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_PLAYER];

    cam->start = ManualCamera_StartPlayer;
    cam->update = ManualCamera_UpdatePlayer;
}

static void ManualCamera_InitOverBall(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_OVER_BALL];

    cam->start = Camera_StartOverBall;
    cam->update = ManualCamera_UpdateOverBall;
}

static void ManualCamera_InitBowlsArea(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_BOWLS_AREA];

    cam->start = Camera_StartBowlsArea;
    cam->update = ManualCamera_UpdateBowlsArea;
}

static void ManualCamera_InitAbove(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_ABOVE];

    cam->start = Camera_StartAbove;
    cam->update = ManualCamera_UpdateAbove;
}

static void ManualCamera_InitSide(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_SIDE];

    cam->start = Camera_StartSide;
    cam->update = ManualCamera_UpdateSide;
}

static void ManualCamera_InitFree(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_FREE];
    sVec3 *eye = &cam->eye.pos;

    cam->update = ManualCamera_UpdateFree;
    Vec3_Set(eye, 0.0f, 2.0f, -12.0f);
}

static void ManualCamera_InitBowl(void) {
    sGameCam *cam = &g_manualCameras[MANUAL_BOWL];

    cam->start = ManualCamera_StartBowl;
    cam->update = ManualCamera_UpdateBowl;
    cam->eye.inertia = 20.0f;
    cam->eye.drag = 20.0f;
    cam->eye.resist = 0.03f;
    cam->target.inertia = 20.0f;
    cam->target.drag = 20.0f;
    cam->target.resist = 0.03f;
}

static void Cameras_InitManual(void) {
    u32 i;

    for (i = 0; i < NUM_MANUAL_CAMERAS; i++) {
        g_manualCameras[i].fov = CAMERA_FOV;
    }
    ManualCamera_InitDynamic();
    ManualCamera_InitUmpire();
    ManualCamera_InitNet();
    ManualCamera_InitCorner();
    ManualCamera_InitPlayer();
    ManualCamera_InitOverBall();
    ManualCamera_InitBowlsArea();
    ManualCamera_InitAbove();
    ManualCamera_InitSide();
    ManualCamera_InitFree();
    ManualCamera_InitBowl();
}

/* What happens when this camera is selected: it goes at once to where it should be, with its springs at rest.
 * Most cameras have a function like this one. Few of them set the field of view: the others keep the one that
 * the camera had. */
static void Camera_StartDynamic(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    cam->fov = CAMERA_FOV;
    Camera_PlaceDynamic(&cam->eye.pos, &cam->target.pos, cam->fov);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartBaseline(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    cam->fov = CAMERA_FOV;
    Camera_PlaceBaseline(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartUmpire(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceUmpire(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
    Cameras_FollowBall();
}

static void Camera_StartNet(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceNet(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartCorner(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceCorner(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
    Cameras_FollowBall();
}

static void Camera_StartPlayer(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlacePlayer(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartOverBall(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceOverBall(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartBowlsArea(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceBowlsArea(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartAbove(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceAbove(&cam->eye.pos, &cam->target.pos, cam->fov);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartSide(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    Camera_PlaceSide(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

/* Starts the film of CAMERA_FILM, which the camera does not follow: see Camera_UpdateFilm(). */
static void Camera_StartFilm(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sPathPosTrack *pos = anim->pos;
    sPathRotTrack *rot = anim->rot;

    Path_PlayCtrl_Start(pos->ctrl, time);
    Path_PlayCtrl_Start(rot->ctrl, time);
}

static void ManualCamera_StartBowl(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    ManualCamera_PlaceBowl(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

static void Camera_StartNerdSmash(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    cam->fov = CAMERA_FOV;
    Camera_PlaceNerdSmash(&cam->eye.pos, &cam->target.pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

/* Behind the head of the first player who is a person, or of player 0 if there is none. */
static void Camera_StartHead(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sPathSpring *eye = &cam->eye;
    sPathSpring *target = &cam->target;
    u8 i;

    g_cameraState.player = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (!Player_IsComputer(&g_players[i])) {
            g_cameraState.player = i;
            break;
        }
    }
    Vec3_Copy(&eye->velocity, &g_vec3Zero);
    Vec3_Copy(&target->velocity, &g_vec3Zero);
    Camera_PlaceHead(&eye->pos, &target->pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
}

/* Goes to where the automatic one would be, and keeps the distance from there to its target: the player
 * changes it later. */
static void ManualCamera_StartPlayer(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sPathSpring *target = &cam->target;
    sVec3 way;

    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&target->velocity, &g_vec3Zero);
    Camera_PlacePlayer(&cam->eye.pos, &target->pos);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
    Vec3_Subtract(&way, &cam->eye.pos, &cam->target.pos);
    g_cameraState.distance = Vec3_GetLength(&way);
}

/* Plays the film of the beach house from the start. The camera moves along it, but does not turn with it
 * until the player winds it: until then, only its pitch is kept within 40 degrees of that of the film. */
static void Camera_StartHouse(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 *target = &cam->target.pos;

    cam->eye.inertia = 10.0f;
    cam->eye.drag = 5.0f;
    cam->target.inertia = 10.0f;
    cam->target.drag = 5.0f;
    g_cameraState.houseFov = CAMERA_FOV;
    g_cameraState.isHouseFollowed = TRUE;
    g_cameraState.houseTime = 0;
    GameCam_StartAnim(cam, anim, g_cameraState.houseTime);
    GameCam_UpdateAnim(cam, anim, g_cameraState.houseTime);
    Vec3_Add(target, &cam->eye.pos, &cam->rot.rows[2]);
    Vec3_Copy(&cam->eye.velocity, &g_vec3Zero);
    Vec3_Copy(&cam->target.velocity, &g_vec3Zero);
    GameCam_LookAtTarget(cam);
    Camera_FindAngles(cam);
    g_cameraState.housePitch = cam->pitch;
    g_cameraState.houseYaw = cam->yaw;
    g_cameraState.houseMode = HOUSE_PLAYS;
    g_cameraState.isHouseFollowed = FALSE;
}

/* Sets how a dynamic camera turns: `idx` is 0 for CAMERA_DYNAMIC_2, 1 for CAMERA_DYNAMIC_3 and 2 for
 * CAMERA_DYNAMIC_1. Camera_PlaceDynamic() does the rest by g_cameraKind. Also forgets where the balls were
 * last near the court. */
static void Cameras_SetDynamic(u8 idx) {
    u32 i;

    switch (idx) {
    case 0:
        g_cameraState.yaw = g_cameraState.sideYaw;
        g_cameraState.yawRange = DEGREES(70);
        g_cameraState.pitch = DEGREES(30);
        g_cameraState.inGameBlend = 0.75f;
        break;
    case 1:
        g_cameraState.yaw = ANGLE_90;
        g_cameraState.yawRange = DEGREES(30);
        g_cameraState.pitch = DEGREES(30);
        g_cameraState.inGameBlend = 0.0f;
        break;
    case 2:
        g_cameraState.yaw = g_cameraState.sideYaw;
        g_cameraState.yawRange = DEGREES(70);
        g_cameraState.pitch = DEGREES(30);
        g_cameraState.inGameBlend = 0.0f;
        break;
    }
    for (i = 0; i < MAX_BALLS; i++) {
        Vec3_Copy(&g_cameraBallPoints[i], &g_vec3Zero);
    }
}

/* Chooses the end of the net where the camera is, 0 or 1, and how far the player may turn it from there. */
static void Cameras_SetNet(u8 end) {
    Cameras_FindPlaces();
    switch (end) {
    case 0:
        g_cameraState.place = &g_cameraPlaces[PLACE_NET];
        g_cameraState.yaw = ANGLE_180;
        break;
    case 1:
        g_cameraState.place = &g_cameraPlaces[PLACE_NET_REVERSE];
        g_cameraState.yaw = 0;
        break;
    }
    g_cameraState.pitch = 0;
    g_cameraState.pitchRange = DEGREES(25);
    g_cameraState.yawRange = DEGREES(40);
}

/* Chooses the corner where the camera is, from 0 to 3, and how far up and down the player may turn it. The
 * yaw is set as well, but ManualCamera_UpdateCorner() has no limit for it. */
static void Cameras_SetCorner(u8 corner) {
    Cameras_FindPlaces();
    switch (corner) {
    case 0:
        g_cameraState.place = &g_cameraPlaces[PLACE_CORNER_1];
        g_cameraState.yaw = DEGREES(135);
        break;
    case 1:
        g_cameraState.place = &g_cameraPlaces[PLACE_CORNER_2];
        g_cameraState.yaw = DEGREES(45);
        break;
    case 2:
        g_cameraState.place = &g_cameraPlaces[PLACE_CORNER_3];
        g_cameraState.yaw = DEGREES(315);
        break;
    case 3:
        g_cameraState.place = &g_cameraPlaces[PLACE_CORNER_4];
        g_cameraState.yaw = DEGREES(225);
        break;
    }
    g_cameraState.yawRange = DEGREES(65);
    g_cameraState.pitch = DEGREES(345);                      // 15 up
    g_cameraState.pitchRange = DEGREES(20);
}

/* The camera gets the first name of the player. */
static void Cameras_SetPlayer(u8 player) {
    char name[NAME_SIZE];
    char *space;

    g_cameraState.player = player;
    strcpy(name, g_players[player].character->name);
    space = strstr(name, " ");
    if (space != NULL) {
        *space = '\0';
    }
    Text_Widen(g_cameraNames[CAMERA_PLAYER_1 + player], name);
}

/* Turns the cameras of the match half a turn, or not. (prototype name) */
void VB_Cam_SetInGameSide(u8 isReverse) {
    if (isReverse) {
        g_cameraState.sideYaw = ANGLE_180;
    } else {
        g_cameraState.sideYaw = 0;
    }
}

/* The second point of a triangle, from the other two and its angles. (prototype name) */
static void VB_Cam_GetTriPointB(const sVec3 *from, sVec3 *out, const sVec3 *to, u16 angle1, u16 angle2,
                                u16 angle3) {
    f32 length = (from->z - to->z) * Angle_Sin(angle1) * Angle_Sin(angle3);

    length /= Angle_Sin(angle2);
    Vec3_Set(out, 0.0f, length, length / Angle_Tangent(angle3));
    out->y = to->y + out->y;
    out->z = to->z + out->z;
}

/* The third point of a triangle, from the other two and its angles. (prototype name) */
static void VB_Cam_GetTriPointC(const sVec3 *from, const sVec3 *eye, sVec3 *out, u16 unkArg3, u16 angle1,
                                u16 angle2) {
    f32 y = eye->y - from->y;
    f32 z = eye->z - from->z;
    f32 length = Float_Sqrt(y * y + z * z);

    length *= Angle_Cos(angle2);
    length /= Angle_Cos(angle1);
    out->x = 0.0f;
    out->z = length;
    out->y = from->y;
    out->z = from->z - out->z;
}

/* Where a line that goes from `start` to `end` comes out of a sphere. Returns in how many places it crosses
 * it; when it only touches it, `out` is not written. (guess: made from the sphere_line_intersection() that
 * Paul Bourke published, which has the same steps and gives back both places in an array like `points`) */
static int Line_IntersectSphere(const sVec3 *start, const sVec3 *end, const sVec3 *center, f32 radius,
                                sVec3 *out) {
    f32 x1 = start->x;
    f32 y1 = start->y;
    f32 z1 = start->z;
    f32 x2 = end->x;
    f32 y2 = end->y;
    f32 z2 = end->z;
    f32 x3 = center->x;
    f32 y3 = center->y;
    f32 z3 = center->z;
    f32 a = Float_Square(x2 - x1) + Float_Square(y2 - y1) + Float_Square(z2 - z1);
    f32 b = 2.0f * ((x2 - x1) * (x1 - x3) + (y2 - y1) * (y1 - y3) + (z2 - z1) * (z1 - z3));
    f32 c = Float_Square(x3) + Float_Square(y3) + Float_Square(z3)
            + Float_Square(x1) + Float_Square(y1) + Float_Square(z1)
            - 2.0f * (x3 * x1 + y3 * y1 + z3 * z1) - Float_Square(radius);
    f32 discriminant = b * b - 4.0f * a * c;
    f32 t;
    f32 points[7];                          // the place where it touches, from 1 on. Nothing reads it

    if (discriminant == 0.0f) {
        t = -b / (2.0f * a);
        points[1] = x1 + t * (x2 - x1);
        points[2] = y1 + t * (y2 - y1);
        points[3] = z1 + t * (z2 - z1);
        return 1;
    } else if (discriminant > 0.0f) {
        t = (-b + Float_Sqrt(discriminant)) / (2.0f * a);
        out->x = x1 + t * (x2 - x1);
        out->y = y1 + t * (y2 - y1);
        out->z = z1 + t * (z2 - z1);
        return 2;
    }
    return 0;
}

/* The circle on the sand that has everything in it. Returns its radius. */
static f32 Cameras_GetCircle(sVec3 *center) {
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;
    f32 x;
    f32 z;
    f32 radius;
    f32 lengthSquared;
    sVec3 way;
    u8 i;

    if (g_numCameraPoints == 0) {
        Vec3_Copy(center, &g_vec3Zero);
        return 0.0f;
    }
    maxX = minX = g_cameraPoints[0].x;
    maxZ = minZ = g_cameraPoints[0].z;
    for (i = 1; i < g_numCameraPoints; i++) {
        x = g_cameraPoints[i].x;
        z = g_cameraPoints[i].z;
        if (x > maxX) {
            maxX = x;
        } else if (x < minX) {
            minX = x;
        }
        if (z > maxZ) {
            maxZ = z;
        } else if (z < minZ) {
            minZ = z;
        }
    }
    center->x = (maxX + minX) * 0.5f;
    center->y = 0.0f;
    center->z = (maxZ + minZ) * 0.5f;
    radius = 0.0f;
    for (i = 0; i < g_numCameraPoints; i++) {
        Vec3_Subtract(&way, center, &g_cameraPoints[i]);
        lengthSquared = Vec3_GetLengthSquared(&way);
        if (lengthSquared > radius) {
            radius = lengthSquared;
        }
    }
    radius = Float_Sqrt(radius);
    return radius;
}

/* Collects everything that CAMERA_DYNAMIC_1 has to show: the players, the balls, what g_marks says is
 * coming, and the middle of the court. Without `allPlayers`, the ones of the computer whose team waits are
 * left out. */
static void Cameras_FindPoints(int allPlayers) {
    int i;
    int j;
    sPlayer *player;
    const sSkelPose *pose;

    g_numCameraPoints = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        player = &g_players[i];
        if (Player_IsPresent(player)) {
            if (allPlayers || g_teams[PLAYER_TEAM_INDEX(player)].touches < TEAM_WAITS
                || !Player_IsComputer(player)) {
                Vec3_Copy(&g_cameraPoints[g_numCameraPoints], &player->position);
                pose = player->anim.pose;
                if (pose != NULL) {
                    Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &pose->pos[player->head]);
                } else {
                    Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &g_vec3Zero);
                }
                g_numCameraPoints++;
            }
        }
    }
    for (i = 0; i < MAX_BALLS; i++) {
        const sBall *ball = &g_balls[i];

        if (ball->flags & BALL_ENABLED) {
            f32 x = g_court.x + 2.0f;
            f32 z = g_court.z + 2.0f;

            if (ball->position.x < x && ball->position.x > -x && ball->position.z < z
                && ball->position.z > -z) {
                Vec3_Scale(&g_cameraPoints[g_numCameraPoints], &ball->vel, 0.2f);
                Vec3_Offset(&g_cameraPoints[g_numCameraPoints], &g_balls[i].position);
                Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &g_cameraPoints[g_numCameraPoints]);
                g_numCameraPoints++;
                Vec3_Copy(&g_cameraBallPoints[i], &ball->position);
            }
            Vec3_Copy(&g_cameraPoints[g_numCameraPoints], &g_cameraBallPoints[i]);
            Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &g_cameraBallPoints[i]);
            g_numCameraPoints++;
        }
    }
    for (j = 0; j < 4; j++) {
        if ((g_marks.flags & (MARKS_AIM << j)) && g_marks.aimAlpha[j]) {
            for (i = 0; i < 4; i++) {
                f32 scale = (g_game.time - g_marks.aimStartTime[j]) * 0.01f;

                if (scale < 0.0f) {
                    scale = 0.0f;
                }
                if (scale > 1.0f) {
                    scale = 1.0f;
                }
                g_cameraShadowPoints[j][i].x = g_marks.aimWay[j].x + g_marks.aimFrom[j].x;
                g_cameraShadowPoints[j][i].z = (g_marks.aimWay[j].z + g_marks.aimFrom[j].z) * 0.4f;
                g_cameraShadowPoints[j][i].x += 2.0f - (i & 1) * 4.0f;
                g_cameraShadowPoints[j][i].z += 0.5f - (i & 2);
                Vec3_ScaleBy(&g_cameraShadowPoints[j][i], scale);
                g_cameraShadowPoints[j][i].y = 0.3f;
                Vec3_Copy(&g_cameraPoints[g_numCameraPoints], &g_cameraShadowPoints[j][i]);
                Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &g_cameraShadowPoints[j][i]);
                g_numCameraPoints++;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        Vec3_Copy(&g_cameraPoints[g_numCameraPoints], &g_cameraCourtPoints[i]);
        Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &g_cameraCourtPoints[i]);
        g_numCameraPoints++;
    }
    if (g_game.subGame == SUB_GAME_TUT_MOVE && Tutorial_IsAdvanced()) {
        // BUG: once the player has reached the last place, this one is past the end of g_tutMovePositions. It
        // does not show: what is read there is as good as 0, the middle of the court, which is in view anyway
        Vec3_Copy(&g_cameraPoints[g_numCameraPoints], &g_tutMovePositions[g_tutMove.numReached]);
        Vec3_Copy(&g_cameraHighPoints[g_numCameraPoints], &g_tutMovePositions[g_tutMove.numReached]);
        g_numCameraPoints++;
    }
}

/*
 * A camera that turns around everything that has to be seen, as Camera_PlaceDynamic() does.
 * Nothing calls it. (prototype name)
 */
void VB_Cam_GetInGameAccOLD(sVec3 *pos, sVec3 *target, f32 fov) {
    sVec3 near;
    sVec3 eye;
    sVec3 far;
    sVec3 center;
    sVec3 aim;
    sVec3 ball;
    f32 radius;
    u16 angle;
    u16 rest;
    u16 yaw;
    u16 pitch;
    f32 margin;
    u8 i;

    memset(&center, 0, sizeof(center));
    Cameras_FindPoints(FALSE);
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsServing(player)) {
            sVec3 above;
            sVec3 way;
            const sVec3 *head = &player->anim.pose->pos[player->head];

            Vec3_Copy(&above, head);
            above.y += 1.0f;
            Vec3_Set(&way, player->facing.x, 0.0f, player->facing.y);
            Vec3_NormalizeFast(&way);
            Vec3_ScaleBy(&way, -4.0f);
            Vec3_Add(pos, &above, &way);
            Vec3_Set(target, 0.0f, -1.0f, 0.0f);
            return;
        }
    }
    margin = 2.0f;
    pitch = DEGREES(110);
    angle = (int)(fov * ANGLE_PER_RADIAN);
    radius = Cameras_GetCircle(&center) + 0.5f;
    rest = ANGLE_180 - pitch - angle;
    Vec3_Set(&near, 0.0f, 0.0f, radius);
    Vec3_Set(&far, 0.0f, 0.0f, -(radius + 2.0f * Angle_Sin(ANGLE_90 - rest) / Angle_Sin(rest)));
    VB_Cam_GetTriPointB(&near, &eye, &far, pitch, angle, rest);
    angle /= 2;
    VB_Cam_GetTriPointC(&near, &eye, &aim, pitch, angle, ANGLE_180 - pitch - angle);
    Vec3_Set(&near, 0.0f, 0.0f, 0.0f);
    Line_IntersectSphere(&aim, &eye, &near, radius / Angle_Tangent(angle) + margin, &eye);
    Vec3_Copy(&ball, &g_balls[g_ballInPlay].position);
    Vec3_Subtract(&ball, &ball, &center);
    Vec3_RotateY(&ball, -g_cameraState.yaw);
    yaw = (int)(g_cameraState.yaw + ball.x / radius * g_cameraState.yawRange);
    Vec3_RotateY(&eye, yaw);
    Vec3_RotateY(&aim, yaw);
    Vec3_Add(pos, &eye, &center);
    Vec3_Add(target, &aim, &center);
    Prim_AddSphere(&center, radius, COLOR_BLUE);
}

/* Puts the camera behind a player who serves, or throws in the beach bowls. Does nothing and returns FALSE if
 * he does not. */
static int Camera_PlaceBehindServer(sVec3 *pos, sVec3 *target, sPlayer *player) {
    if (Player_IsPresent(player) && Player_IsServing(player)) {
        sVec3 eye;
        sVec3 way = { 1.0f, 0.0f, 0.0f };

        eye.x = player->position.x;
        if (player->anim.pose != NULL && player->anim.pose->pos[player->head].y >= 2.0f) {
            eye.y = player->anim.pose->pos[player->head].y + 1.0f;
        } else {
            eye.y = 3.0f;
        }
        eye.z = player->position.z;
        if (player->flags & PLAYER_FAR_SIDE) {
            way.x = -way.x;
        }
        Vec3_NormalizeFast(&way);
        Vec3_ScaleBy(&way, -4.0f);
        Vec3_Add(pos, &eye, &way);
        Vec3_Set(target, 0.0f, -1.0f, 0.0f);
        return TRUE;
    }
    return FALSE;
}

/* Where three planes cross, each given by its normal and its distance from the origin. */
static int Planes_GetIntersection(const sVec3 *normal1, const sVec3 *normal2, const sVec3 *normal3,
                                  f32 distance1, f32 distance2, f32 distance3, sVec3 *out) {
    sVec3 part1;
    sVec3 part2;
    sVec3 part3;
    sVec3 cross;
    f32 determinant;

    Vec3_Cross(&cross, normal2, normal3);
    determinant = Vec3_Dot(normal1, &cross);
    if (determinant == 0.0f) {
        return FALSE;
    }
    Vec3_Cross(&part1, normal2, normal3);
    Vec3_ScaleBy(&part1, distance1);
    Vec3_Cross(&part2, normal3, normal1);
    Vec3_ScaleBy(&part2, distance2);
    Vec3_Cross(&part3, normal1, normal2);
    Vec3_ScaleBy(&part3, distance3);
    Vec3_Add(out, &part1, &part2);
    Vec3_Offset(out, &part3);
    Vec3_ScaleBy(out, 1.0f / determinant);
    return TRUE;
}

// For Camera_PlaceDynamic()
f32 g_dynamicCamMinHeight = 2.0f;           // of the high points
f32 g_dynamicCamMaxHeight = 4.5f;
f32 g_dynamicCamPitch = 30.0f;              // in degrees

/* As near as it can be with all the points in sight: each of the four planes that close what the camera
 * sees is pushed until it has every point behind it, and the camera goes to where they meet. */
static void Camera_PlaceDynamic(sVec3 *pos, sVec3 *target, f32 fov) {
    sVec3 forward;
    sVec3 ahead;
    sVec3 way;
    sVec3 front;
    sVec3 side;
    sVec3 left;
    sVec3 right;
    sVec3 bottom;
    sVec3 top;
    sVec3 low;
    sVec3 high;
    sMat33 rot;
    sVec2 flat;
    f32 leftDistance;
    f32 rightDistance;
    f32 bottomDistance;
    f32 topDistance;
    f32 distance;
    f32 nearest;
    u16 angleX;
    u16 angleY;
    u16 halfX;
    u16 halfY;
    u16 yaw;
    u16 pitch;
    u8 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (Camera_PlaceBehindServer(pos, target, &g_players[i])) {
            return;
        }
    }
    if (g_cameraKind == CAMERA_DYNAMIC_1 || g_cameraKind == CAMERA_DYNAMIC_2) {
        Cameras_FindPoints(FALSE);
    } else {
        Cameras_FindPoints(TRUE);
        if (g_players[g_match.servingTeam << 1].flags & PLAYER_FAR_SIDE) {
            g_cameraState.yaw = ANGLE_90;
        } else {
            g_cameraState.yaw = ANGLE_270;
        }
    }
    Vec3_Set(target, 0.0f, 0.0f, 0.0f);
    angleX = (int)(fov * ANGLE_PER_RADIAN);
    angleY = (int)(fov * 0.75f * ANGLE_PER_RADIAN);
    halfX = angleX / 2 - VIEW_MARGIN;
    halfY = angleY / 2 - VIEW_MARGIN;
    Vec3_Set(&ahead, 0.0f, 0.0f, 1.0f);
    Vec3_Copy(&front, &ahead);
    Vec3_RotateY(&front, g_cameraState.yaw);
    Vec3_Copy(&side, &ahead);
    Vec3_RotateY(&side, g_cameraState.yaw + ANGLE_90);
    distance = Vec3_Dot(&side, &g_balls[g_ballInPlay].position);
    distance /= g_court.x;
    if (distance < -1.0f) {
        distance = -1.0f;
    } else if (distance > 1.0f) {
        distance = 1.0f;
    }
    g_cameraState.pitch = (int)(g_dynamicCamPitch * ANGLE_PER_DEGREE);
    yaw = g_cameraState.yaw + (int)(distance * g_cameraState.yawRange) - ANGLE_180;
    Mat33_SetAngles(&rot, g_cameraState.pitch, yaw, 0);
    Vec3_MulMat(&forward, &ahead, &rot);
    Vec3_Copy(&way, &ahead);
    Vec3_RotateY(&way, ANGLE_270 - halfX);
    Vec3_MulMat(&left, &way, &rot);
    Vec3_Copy(&way, &ahead);
    Vec3_RotateY(&way, halfX + ANGLE_90);
    Vec3_MulMat(&right, &way, &rot);
    Vec3_Copy(&way, &ahead);
    Vec3_RotateX(&way, halfY + ANGLE_90);
    Vec3_MulMat(&bottom, &way, &rot);
    Vec3_Copy(&way, &ahead);
    Vec3_RotateX(&way, ANGLE_270 - halfY);
    Vec3_MulMat(&top, &way, &rot);
    leftDistance = rightDistance = bottomDistance = topDistance = -1000.0f;
    for (i = 0; i < g_numCameraPoints; i++) {
        sVec3 *point = &g_cameraPoints[i];
        f32 reach;

        if (point->y > 4.0f) {
            point->y = 4.0f;
        }
        if (point->y < 0.0f) {
            point->y = 0.0f;
        }
        reach = Vec3_Dot(&left, point);
        if (reach > leftDistance) {
            leftDistance = reach;
        }
        reach = Vec3_Dot(&right, point);
        if (reach > rightDistance) {
            rightDistance = reach;
        }
        reach = Vec3_Dot(&bottom, point);
        if (reach > bottomDistance) {
            bottomDistance = reach;
        }
        point = &g_cameraHighPoints[i];
        if (point->y > g_dynamicCamMaxHeight) {
            point->y = g_dynamicCamMaxHeight;
        }
        if (point->y < g_dynamicCamMinHeight) {
            point->y = g_dynamicCamMinHeight;
        }
        reach = Vec3_Dot(&top, point);
        if (reach > topDistance) {
            topDistance = reach;
        }
    }
    Planes_GetIntersection(&left, &right, &bottom, leftDistance, rightDistance, bottomDistance, &low);
    Planes_GetIntersection(&left, &right, &top, leftDistance, rightDistance, topDistance, &high);
    if (low.y < high.y) {
        Planes_GetIntersection(&bottom, &top, &left, bottomDistance, topDistance, leftDistance, &low);
        Planes_GetIntersection(&bottom, &top, &right, bottomDistance, topDistance, rightDistance, &high);
        Vec3_Add(pos, &low, &high);
        Vec3_ScaleBy(pos, 0.5f);
    } else {
        Vec3_Copy(pos, &high);
        nearest = 1000000.0f;
        for (i = 0; i < g_numCameraPoints; i++) {
            f32 distanceSquared;

            flat.x = pos->x - g_cameraPoints[i].x;
            flat.y = pos->z - g_cameraPoints[i].z;
            distanceSquared = Vec2_GetLengthSquared(&flat);
            if (distanceSquared < nearest) {
                nearest = distanceSquared;
            }
        }
        pitch = Angle_Get(pos->y, Float_Sqrt(nearest)) - halfY;
        pitch = (int)((pitch - g_cameraState.pitch) * g_cameraState.inGameBlend);
        pitch += g_cameraState.pitch;
        Mat33_SetAngles(&rot, pitch, yaw, 0);
        Vec3_MulMat(&forward, &ahead, &rot);
    }
    Vec3_ScaleBy(&forward, 20.0f);
    Vec3_Add(target, pos, &forward);
}

/* One step: finds where the camera should be and look, its two springs take it there, and it turns to its
 * target. Most of g_autoCameras have a function like this one. For the umpire, the net, the corners and the
 * bowls area, only the target has a spring. */
static void Camera_UpdateDynamic(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceDynamic(&eye, &target, cam->fov);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Behind the team of the person who plays, or the one that serves: as far as it takes to see the two of
 * them and the ball. */
static void Camera_PlaceBaseline(sVec3 *pos, sVec3 *target) {
    f32 farthest = 0.0f;
    f32 side;
    f32 x;
    f32 z;
    f32 distance;
    u8 player;
    u32 i;
    sMat33 rot;
    u16 pitch;
    u16 yaw;
    const sMatch *match = &g_match;

    switch (match->computerTeams) {
    case COMPUTER_PLAYS_B:
        player = 0;
        break;
    case COMPUTER_PLAYS_A:
        player = 2;
        break;
    case COMPUTER_PLAYS_BOTH:
        player = match->servingTeam * 2;
        break;
    case COMPUTER_PLAYS_NONE:
        player = match->servingTeam * 2;
        break;
    default:
        player = match->servingTeam * 2;
        break;
    }
    side = -1.0f;
    if (g_players[player].flags & PLAYER_FAR_SIDE) {
        side = 1.0f;
    }
    for (i = 0; i < 2; i++) {
        x = Float_Abs(g_players[player++].position.x);
        if (x > farthest) {
            farthest = x;
        }
    }
    x = g_balls[g_ballInPlay].position.x;
    if ((x >= 0.0f) != (side < 0.0f)) {
        x = Float_Abs(x);
        if (x > farthest) {
            if (x < g_court.z) {
                farthest = x;
            } else {
                farthest = g_court.z;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        x = g_marks.aimPlace[i].x;
        if ((g_marks.flags & (MARKS_AIM << i)) && g_marks.aimAlpha[i]) {
            if ((x >= 0.0f) != (side < 0.0f)) {
                x = Float_Abs(x);
                if (x > farthest) {
                    farthest = x;
                }
            }
        }
    }
    distance = farthest / g_ballLimits.x;
    if (distance < 0.0f) {
        distance = 0.0f;
    } else if (distance > 1.0f) {
        distance = 1.0f;
    }
    side *= distance * 15.0f + 6.0f;
    z = g_balls[g_ballInPlay].position.z;
    if (z > g_court.z) {
        z = g_court.z;
    } else if (z < -g_court.z) {
        z = -g_court.z;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        z += g_players[i].position.z;
    }
    z *= 0.2f;
    Vec3_Set(pos, side, 7.0f, z);
    pitch = Angle_Get(7.0f, Float_Abs(side) - farthest) - 3186;
    yaw = Angle_Get(pos->z, pos->x) - ANGLE_90;
    Mat33_SetAngles(&rot, pitch, yaw, 0);
    Vec3_Add(target, pos, &rot.rows[2]);
}

static void Camera_UpdateBaseline(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceBaseline(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* High up past the end of the net, looking at the ball in play, or rather at 0.6 of its height. */
static void Camera_PlaceUmpire(sVec3 *pos, sVec3 *target) {
    Vec3_Copy(pos, &g_cameraPlaces[PLACE_UMPIRE]);
    Cameras_GetBall(target);
    target->y *= 0.6f;
}

/* The camera stays in its place, and only its target has a spring. Camera_UpdateNet(), Camera_UpdateCorner()
 * and Camera_UpdateBowlsArea() work in the same way. */
static void Camera_UpdateUmpire(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 target;

    Camera_PlaceUmpire(&cam->eye.pos, &target);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Past one end of the net, looking level along it. */
static void Camera_PlaceNet(sVec3 *pos, sVec3 *target) {
    Vec3_Copy(pos, g_cameraState.place);
    Vec3_Set(target, 0.0f, pos->y, 0.0f);
}

static void Camera_UpdateNet(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 target;

    Camera_PlaceNet(&cam->eye.pos, &target);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* In the corner that Cameras_SetCorner() chose, looking at the ball in play, or rather at 0.6 of its
 * height. */
static void Camera_PlaceCorner(sVec3 *pos, sVec3 *target) {
    Vec3_Copy(pos, g_cameraState.place);
    Cameras_GetBall(target);
    target->y *= 0.6f;
}

static void Camera_UpdateCorner(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 target;

    Camera_PlaceCorner(&cam->eye.pos, &target);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Behind the head of the player, who is between the camera and the ball. */
static void Camera_PlacePlayer(sVec3 *pos, sVec3 *target) {
    sPlayer *player = &g_players[g_cameraState.player];
    const sVec3 *head;
    sVec2 way;

    if (Camera_PlaceBehindServer(pos, target, player)) {
        return;
    }
    head = &player->anim.pose->pos[player->head];
    way.x = g_balls[g_ballInPlay].position.x - head->x;
    way.y = g_balls[g_ballInPlay].position.z - head->z;
    Vec2_NormalizeFast(&way);
    Vec2_ScaleBy(&way, -4.0f);
    pos->x = head->x + way.x;
    pos->y = head->y + 1.0f;
    pos->z = head->z + way.y;
    Vec3_Copy(target, head);
}

static void Camera_UpdatePlayer(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlacePlayer(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Over the first ball, but it looks at the one in play. */
static void Camera_PlaceOverBall(sVec3 *pos, sVec3 *target) {
    sVec3 offset;

    offset.x = 0.1f;
    offset.y = 3.0f;
    offset.z = 0.0f;
    Vec3_Add(pos, &g_balls[0].position, &offset);
    target->x = g_balls[g_ballInPlay].position.x;
    target->y = g_balls[g_ballInPlay].position.y;
    target->z = g_balls[g_ballInPlay].position.z;
}

static void Camera_UpdateOverBall(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceOverBall(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* At gCrowdCamPosition, looking at the ball in play, or rather at 0.6 of its height. */
static void Camera_PlaceBowlsArea(sVec3 *pos, sVec3 *target) {
    Vec3_Copy(pos, &gCrowdCamPosition);
    target->x = g_balls[g_ballInPlay].position.x;
    target->y = g_balls[g_ballInPlay].position.y * 0.6f;
    target->z = g_balls[g_ballInPlay].position.z;
}

static void Camera_UpdateBowlsArea(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 target;

    Camera_PlaceBowlsArea(&cam->eye.pos, &target);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* As high as it takes to see the circle that has everything in it. */
static void Camera_PlaceAbove(sVec3 *pos, sVec3 *target, f32 fov) {
    f32 margin = 4.0f;
    u16 angle = (int)(fov * ANGLE_PER_RADIAN);
    f32 radius;

    Cameras_FindPoints(TRUE);
    radius = Cameras_GetCircle(pos);
    pos->y = radius / Angle_Tangent(angle / 2) + margin;
    Vec3_Copy(target, pos);
    target->y = 0.0f;
}

/* The camera moves, but it does not turn towards its target: it keeps the rotation that it started with. */
static void Camera_UpdateAbove(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceAbove(&eye, &target, cam->fov);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
}

/* Behind the line that is the nearest to the ball. */
static void Camera_PlaceSide(sVec3 *pos, sVec3 *target) {
    f32 distances[4];
    f32 distance = 2.0f;
    const sVec3 *ball = &g_balls[g_ballInPlay].position;
    int nearest = 0;
    u8 i;

    distances[0] = g_court.x - ball->x;
    distances[1] = g_court.x + ball->x;
    distances[2] = g_court.z - ball->z;
    distances[3] = g_court.z + ball->z;
    for (i = 1; i < 4; i++) {
        if (distances[i] < distances[nearest]) {
            nearest = i;
        }
    }
    switch (nearest) {
    case 0:
        pos->x = g_court.x + distance;
        pos->z = ball->z;
        target->x = pos->x - distance;
        target->z = pos->z;
        break;
    case 1:
        pos->x = -g_court.x - distance;
        pos->z = ball->z;
        target->x = pos->x + distance;
        target->z = pos->z;
        break;
    case 2:
        pos->x = ball->x;
        pos->z = g_court.z + distance;
        target->x = pos->x;
        target->z = pos->z - distance;
        break;
    case 3:
        pos->x = ball->x;
        pos->z = -g_court.z - distance;
        target->x = pos->x;
        target->z = pos->z + distance;
        break;
    }
    pos->y = 0.5f;
    target->y = 0.0f;
}

static void Camera_UpdateSide(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceSide(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Finds the place of the film at `time`, but does not move the camera there: nothing copies
 * `anim->pos->value` to `cam`. The film has a track for the rotation as well, which nothing here follows. */
static void Camera_UpdateFilm(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    Path_UpdatePosTrack(anim->pos, time);
}

/* Goes to 10 metres above the ground, over the ball that Cameras_SetBowl() chose, and looks down at the
 * ground half a metre beside it. */
static void Camera_UpdateBowl(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    const sBall *ball = &g_balls[g_cameraState.bowl];
    sVec3 eye;
    sVec3 target;

    Vec3_Set(&eye, ball->position.x, 10.0f, ball->position.z);
    Vec3_Set(&target, ball->position.x + 0.5f, 0.0f, ball->position.z);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Behind the team that serves. */
static void Camera_PlaceNerdSmash(sVec3 *pos, sVec3 *target) {
    u8 player = g_match.servingTeam * 2;
    f32 farthest = 0.0f;
    f32 side = -1.0f;
    f32 z;
    u32 i;
    u8 numPlayers;

    if (g_players[player].flags & PLAYER_FAR_SIDE) {
        side = 1.0f;
    }
    z = 0.0f;
    for (i = 0; i < 2; i++) {
        f32 x = Float_Abs(g_players[player++].position.x);

        if (x > farthest) {
            farthest = x;
        }
    }
    side *= farthest / g_ballLimits.x * 14.0f + 10.0f;
    numPlayers = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *other = &g_players[i];

        if (Player_IsPresent(other)) {
            z += other->position.z;
            numPlayers++;
        }
    }
    if (numPlayers != 0) {
        z /= numPlayers;
    }
    Vec3_Set(pos, side, 7.0f, z);
    Vec3_Copy(target, &g_vec3Zero);
}

/* Only the eye has a spring: the target stays where Camera_StartNerdSmash() put it. */
static void Camera_UpdateNerdSmash(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceNerdSmash(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* 3 metres behind the head of the player and a little above it, looking at it. */
static void Camera_PlaceHead(sVec3 *pos, sVec3 *target) {
    sPlayer *player = &g_players[g_cameraState.player];

    if (!Camera_PlaceBehindServer(pos, target, player)) {
        const sVec3 *head = &player->anim.pose->pos[player->head];
        sVec2 way;

        if (g_players[g_cameraState.player].flags & PLAYER_FAR_SIDE) {
            Vec2_Set(&way, 3.0f, 0.0f);
        } else {
            Vec2_Set(&way, -3.0f, 0.0f);
        }
        pos->x = head->x + way.x;
        pos->y = head->y + 0.75f;
        pos->z = head->z + way.y;
        Vec3_Copy(target, head);
    }
}

/* This camera has a wider field of view than the others begin with: 1.2 radians, from its first step on. */
static void Camera_UpdateHead(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceHead(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
    cam->fov = 1.2f;
}

/* The left stick turns the camera to the sides, around what it shows, and the right one zooms; not while
 * somebody serves. The pitch never changes, and the yaw does not with CAMERA_DYNAMIC_3: Camera_PlaceDynamic()
 * sets its own. */
static void ManualCamera_UpdateDynamic(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;
    int isServing = FALSE;
    u8 i;
    sVec3 eye;
    sVec3 target;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (Player_IsServing(&g_players[i])) {
            isServing = TRUE;
            break;
        }
    }
    // BUG: the change of the pitch has no effect, as Camera_PlaceDynamic() sets it to 30 degrees again
    if (!isServing) {
        g_cameraState.pitch += (int)(ticks * TURN_SPEED
                                     * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
        g_cameraState.yaw -= (int)(ticks * TURN_SPEED
                                   * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
        cam->fov -= ticks * ZOOM_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    }
    if (cam->fov < MIN_FOV) {
        cam->fov = MIN_FOV;
    } else if (cam->fov > CAMERA_FOV) {
        cam->fov = CAMERA_FOV;
    }
    g_cameraState.pitch = Angle_Clamp(g_cameraState.pitch, DEGREES(45),
                                      DEGREES(45) - DEGREES(5));                // from 5 to 85
    g_cameraState.yaw = g_cameraState.yaw % 0x10000;
    Camera_PlaceDynamic(&eye, &target, CAMERA_FOV);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* The left stick turns the camera, up to 40 degrees from a pitch of 30 and 70 degrees to each side; the right
 * one zooms. */
static void ManualCamera_UpdateUmpire(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    u16 pitch = cam->pitch;
    u16 yaw = cam->yaw;
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;

    pitch -= (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
    yaw += (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
    cam->fov -= ticks * ZOOM_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    if (cam->fov < MIN_FOV) {
        cam->fov = MIN_FOV;
    } else if (cam->fov > CAMERA_FOV) {
        cam->fov = CAMERA_FOV;
    }
    cam->pitch = Angle_Clamp(pitch, DEGREES(30), DEGREES(40));
    cam->yaw = Angle_Clamp(yaw, ANGLE_180, DEGREES(70));
    Vec3_Copy(&cam->eye.pos, &g_cameraPlaces[PLACE_UMPIRE]);
    Mat33_SetAngles(&cam->rot, cam->pitch, cam->yaw, cam->roll);
}

/* The left stick turns the camera, as far as Cameras_SetNet() lets it; the right one zooms. */
static void ManualCamera_UpdateNet(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    u16 pitch = cam->pitch;
    u16 yaw = cam->yaw;
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;

    pitch -= (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
    yaw += (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
    cam->fov -= ticks * ZOOM_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    if (cam->fov < MIN_FOV) {
        cam->fov = MIN_FOV;
    } else if (cam->fov > CAMERA_FOV) {
        cam->fov = CAMERA_FOV;
    }
    cam->pitch = Angle_Clamp(pitch, g_cameraState.pitch, g_cameraState.pitchRange);
    cam->yaw = Angle_Clamp(yaw, g_cameraState.yaw, g_cameraState.yawRange);
    Vec3_Copy(&cam->eye.pos, g_cameraState.place);
    Mat33_SetAngles(&cam->rot, cam->pitch, cam->yaw, cam->roll);
}

/* The left stick turns the camera, all the way around, but only as far up and down as Cameras_SetCorner()
 * lets it; the right one zooms. */
static void ManualCamera_UpdateCorner(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    u16 pitch = cam->pitch;
    u16 yaw = cam->yaw;
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;

    pitch -= (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
    yaw += (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
    cam->fov -= ticks * ZOOM_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    if (cam->fov < MIN_FOV) {
        cam->fov = MIN_FOV;
    } else if (cam->fov > CAMERA_FOV) {
        cam->fov = CAMERA_FOV;
    }
    cam->pitch = Angle_Clamp(pitch, g_cameraState.pitch, g_cameraState.pitchRange);
    cam->yaw = yaw;
    Vec3_Copy(&cam->eye.pos, g_cameraState.place);
    Mat33_SetAngles(&cam->rot, cam->pitch, cam->yaw, cam->roll);
}

/* Around the head of the player, and never under the sand. */
static void ManualCamera_UpdatePlayer(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sPlayer *player = &g_players[g_cameraState.player];
    u16 pitch = (cam->pitch + ANGLE_180) % 0x10000;
    u16 yaw = cam->yaw % 0x10000;
    f32 distance = g_cameraState.distance;
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;
    const sVec3 *head = &player->anim.pose->pos[player->head];
    sVec3 way;

    pitch += (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
    yaw -= (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
    distance -= ticks * HEAD_DISTANCE_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    pitch = Angle_Clamp(pitch, ANGLE_180, DEGREES(60));
    if (distance < HEAD_MIN_DISTANCE) {
        distance = HEAD_MIN_DISTANCE;
    } else if (distance > HEAD_MAX_DISTANCE) {
        distance = HEAD_MAX_DISTANCE;
    }
    Vec3_Set(&way, 0.0f, 0.0f, distance);
    Vec3_RotateX(&way, pitch);
    Vec3_RotateY(&way, yaw);
    if (way.y < HEAD_MIN_HEIGHT - head->y) {
        way.y = HEAD_MIN_HEIGHT - head->y;
    }
    g_cameraState.distance = distance;
    Vec3_Add(&cam->eye.pos, &way, head);
    Vec3_Copy(&cam->target.pos, head);
    GameCam_LookAtTarget(cam);
}

/* Nothing moves this camera, not even the player: it stays where it started. */
static void ManualCamera_UpdateOverBall(sGameCam *cam, sGameCamAnim *anim, u32 time) {
}

/* The left stick turns the camera, up to 10 degrees from level and 30 degrees from a yaw of 145; the right
 * one zooms. */
static void ManualCamera_UpdateBowlsArea(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    u16 pitch = cam->pitch;
    u16 yaw = cam->yaw;
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;

    pitch -= (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
    yaw += (int)(ticks * TURN_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
    cam->fov -= ticks * ZOOM_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    if (cam->fov < MIN_FOV) {
        cam->fov = MIN_FOV;
    } else if (cam->fov > CAMERA_FOV) {
        cam->fov = CAMERA_FOV;
    }
    cam->pitch = Angle_Clamp(pitch, 0, DEGREES(10));
    cam->yaw = Angle_Clamp(yaw, DEGREES(145), DEGREES(30));
    Vec3_Copy(&cam->eye.pos, &gCrowdCamPosition);
    Mat33_SetAngles(&cam->rot, cam->pitch, cam->yaw, cam->roll);
}

/* The left stick moves the camera over the middle of the court, and the right one takes it up and down, from
 * 10 to 25 metres. It does not turn. */
static void ManualCamera_UpdateAbove(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    f32 maxX = g_court.x * 0.5f;
    f32 maxZ = g_court.z * 0.5f;
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    sControls *controls = &g_cameraControls;

    cam->eye.pos.x += ticks * MOVE_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER);
    cam->eye.pos.z += ticks * MOVE_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER);
    cam->eye.pos.y -= ticks * MOVE_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER);
    if (cam->eye.pos.x > maxX) {
        cam->eye.pos.x = maxX;
    } else if (cam->eye.pos.x < -maxX) {
        cam->eye.pos.x = -maxX;
    }
    if (cam->eye.pos.z > maxZ) {
        cam->eye.pos.z = maxZ;
    } else if (cam->eye.pos.z < -maxZ) {
        cam->eye.pos.z = -maxZ;
    }
    if (cam->eye.pos.y > 25.0f) {
        cam->eye.pos.y = 25.0f;
    } else if (cam->eye.pos.y < 10.0f) {
        cam->eye.pos.y = 10.0f;
    }
}

/* The player does not turn this camera: it does the same as the automatic one. */
static void ManualCamera_UpdateSide(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    Camera_PlaceSide(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* Flies with the controller of the first player. It moves twice, and the first time `speed` is still 0. */
static void ManualCamera_UpdateFree(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    f32 ticks = (time - g_cameraLastTime) * TICKS_PER_MS;
    f32 speed = 0.0f;
    sVec3 side;
    sVec3 forward;
    sVec3 move;

    cam->pitch += (int)(ticks * TURN_SPEED * (g_controls.pad[0].analogButtons[AXIS_RIGHT_Y] - STICK_CENTER));
    cam->yaw += (int)(ticks * TURN_SPEED * (g_controls.pad[0].analogButtons[AXIS_RIGHT_X] - STICK_CENTER));
    Mat33_SetAngles(&cam->rot, cam->pitch, cam->yaw, cam->roll);
    Vec3_Set(&move, speed, 0.0f, 0.0f);
    Vec3_MulMat(&side, &move, &cam->rot);
    Vec3_Set(&move, 0.0f, 0.0f, speed);
    Vec3_MulMat(&forward, &move, &cam->rot);
    Vec3_Offset(&cam->eye.pos, &side);
    Vec3_Offset(&cam->eye.pos, &forward);
    speed = ticks * FREE_MOVE_SPEED * (g_controls.pad[0].analogButtons[AXIS_LEFT_X] - STICK_CENTER);
    Vec3_Set(&move, speed, 0.0f, 0.0f);
    Vec3_MulMat(&side, &move, &cam->rot);
    speed = ticks * FREE_MOVE_SPEED * (g_controls.pad[0].analogButtons[AXIS_LEFT_Y] - STICK_CENTER);
    Vec3_Set(&move, 0.0f, 0.0f, speed);
    Vec3_MulMat(&forward, &move, &cam->rot);
    Vec3_Offset(&cam->eye.pos, &side);
    Vec3_Offset(&cam->eye.pos, &forward);
}

/* The player who throws looks around with his own controller: to the sides, and from above the jack. */
static void ManualCamera_PlaceBowl(sVec3 *pos, sVec3 *target) {
    sPlayer *player = &g_players[g_bowls.turn];
    sControls *controls = &g_controls.pad[player->index];

    Camera_PlaceDynamic(pos, target, CAMERA_FOV);
    if (!Player_IsComputer(player)) {
        sVec3 sideEye;
        sVec3 sideTarget;
        sVec3 aboveEye;
        sVec3 aboveTarget;
        sVec3 eyeWay;
        sVec3 targetWay;
        f32 amount;
        int x = controls->analogButtons[AXIS_RIGHT_X] - STICK_CENTER_BYTE;
        int y = controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER_BYTE;

        if (x != 0) {
            f32 side = -1.0f;

            if (x > 0) {
                side = 1.0f;
            }
            Vec3_Copy(&sideEye, &player->position);
            sideEye.x += 1.0f;
            sideEye.y = 1.0f;
            sideEye.z -= side * 7.0f;
            Vec3_Copy(&sideTarget, &sideEye);
            sideTarget.z += side * 9.0f;
            Vec3_Subtract(&eyeWay, &sideEye, pos);
            Vec3_Subtract(&targetWay, &sideTarget, target);
            amount = 1.0f - (STICK_CENTER - side * x) / STICK_CENTER;
            Vec3_ScaleBy(&eyeWay, amount);
            Vec3_ScaleBy(&targetWay, amount);
            Vec3_Offset(pos, &eyeWay);
            Vec3_Offset(target, &targetWay);
        }
        if (y > 0 && g_bowls.ball != 0) {
            Vec3_Set(&aboveEye, g_balls[0].position.x, 10.0f, g_balls[0].position.z);
            Vec3_Set(&aboveTarget, g_balls[0].position.x + 0.5f, 0.0f, g_balls[0].position.z);
            Vec3_Subtract(&eyeWay, &aboveEye, pos);
            Vec3_Subtract(&targetWay, &aboveTarget, target);
            amount = 1.0f - (STICK_CENTER - y) / STICK_CENTER;
            Vec3_ScaleBy(&eyeWay, amount);
            Vec3_ScaleBy(&targetWay, amount);
            Vec3_Offset(pos, &eyeWay);
            Vec3_Offset(target, &targetWay);
        }
    }
}

/* The player looks around in ManualCamera_PlaceBowl(); the two springs take the camera to where that says. */
static void ManualCamera_UpdateBowl(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sVec3 eye;
    sVec3 target;

    ManualCamera_PlaceBowl(&eye, &target);
    Path_MoveSpring(&cam->eye, &eye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &target, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
}

/* The walk through the beach house. The film can be played, or wound by hand or to the next spot; the
 * player may also look around, until the film goes on. */
static void Camera_UpdateHouse(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sControls *controls = &gAllPads;
    f32 ticks = g_cameraElapsed * 1000.0f * TICKS_PER_MS;
    f32 fov = CAMERA_FOV;
    f32 advance = 0.0f;
    f32 zoom;
    int speed;
    int spot;
    u16 pitch;
    u16 yaw;
    sVec3 eye;
    sVec3 target;
    sVec3 nextEye;
    sVec3 nextTarget;

    speed = -(ticks * HOUSE_WIND_SPEED * controls->analogButtons[AXIS_L2]);
    speed += ticks * HOUSE_WIND_SPEED * controls->analogButtons[AXIS_R2];
    pitch = -(int)(ticks * HOUSE_TURN_SPEED * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER));
    yaw = (int)(ticks * HOUSE_TURN_SPEED * (controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER));
    zoom = -(ticks * HOUSE_ZOOM_SPEED * (controls->analogButtons[AXIS_RIGHT_Y] - STICK_CENTER));
    if (g_cameraState.houseMode != HOUSE_BACK && Controls_IsHeld(controls, BUTTON_L1)) {
        g_cameraState.houseMode = HOUSE_BACK;
        g_cameraState.houseSpot = House_GetNextSpot(g_cameraState.houseTime, FALSE);
        g_cameraState.isHouseFollowed = TRUE;
    } else if (g_cameraState.houseMode != HOUSE_FORWARD && Controls_IsHeld(controls, BUTTON_R1)) {
        g_cameraState.houseMode = HOUSE_FORWARD;
        g_cameraState.houseSpot = House_GetNextSpot(g_cameraState.houseTime, TRUE);
        g_cameraState.isHouseFollowed = TRUE;
    } else if (speed != 0 || zoom != 0.0f || pitch != 0 || yaw != 0
               || Controls_WasPressed(&gAllPads, BUTTON_CROSS)
               || Controls_WasPressed(&gAllPads, BUTTON_SQUARE)
               || Controls_WasPressed(&gAllPads, BUTTON_CIRCLE)
               || Controls_WasPressed(&gAllPads, BUTTON_TRIANGLE)) {
        g_cameraState.houseMode = HOUSE_BY_HAND;
        if (zoom != 0.0f || pitch != 0 || yaw != 0) {
            g_cameraState.isHouseFollowed = FALSE;
        }
    }
    if (speed != 0) {
        g_cameraState.isHouseFollowed = TRUE;
    }
    switch (g_cameraState.houseMode) {
    case HOUSE_PLAYS:
        advance += ticks * HOUSE_PLAY_SPEED;
        break;
    case HOUSE_BY_HAND:
        if (Controls_WasPressed(&gAllPads, BUTTON_TRIANGLE)) {
            g_cameraState.houseMode = HOUSE_PLAYS;
        } else {
            g_cameraState.housePitch += pitch;
            g_cameraState.houseYaw += yaw;
            fov += zoom;
            advance += speed;
        }
        break;
    case HOUSE_BACK:
        spot = House_GetNextSpot(g_cameraState.houseTime, FALSE);
        if (spot != -1 && spot != g_cameraState.houseSpot) {
            g_cameraState.houseMode = HOUSE_BY_HAND;
        } else {
            advance -= ticks * HOUSE_SEEK_SPEED;
        }
        break;
    case HOUSE_FORWARD:
        spot = House_GetNextSpot(g_cameraState.houseTime, TRUE);
        if (spot != -1 && spot != g_cameraState.houseSpot) {
            g_cameraState.houseMode = HOUSE_BY_HAND;
        } else {
            advance += ticks * HOUSE_SEEK_SPEED;
        }
        break;
    }
    Vec3_Copy(&eye, &cam->eye.pos);
    Vec3_Copy(&target, &cam->target.pos);
    g_cameraState.houseTime += (int)advance;
    if (g_cameraState.houseTime < 0) {
        g_cameraState.houseTime += anim->pos->ctrl->duration;
    } else {
        g_cameraState.houseTime %= anim->pos->ctrl->duration;
    }
    GameCam_UpdateAnim(cam, anim, g_cameraState.houseTime);
    Vec3_Add(&cam->target.pos, &cam->eye.pos, &cam->rot.rows[2]);
    Camera_FindAngles(cam);
    if (g_cameraState.isHouseFollowed) {
        Angle_Approach(&g_cameraState.housePitch, cam->pitch, ticks, 0.05f);
        Angle_Approach(&g_cameraState.houseYaw, cam->yaw, ticks, 0.05f);
    }
    g_cameraState.housePitch = Angle_Clamp(g_cameraState.housePitch, cam->pitch, DEGREES(40));
    Mat33_SetAngles(&cam->rot, g_cameraState.housePitch, g_cameraState.houseYaw, 0);
    Vec3_Add(&cam->target.pos, &cam->eye.pos, &cam->rot.rows[2]);
    Vec3_Copy(&nextEye, &cam->eye.pos);
    Vec3_Copy(&nextTarget, &cam->target.pos);
    Vec3_Copy(&cam->eye.pos, &eye);
    Vec3_Copy(&cam->target.pos, &target);
    Path_MoveSpring(&cam->eye, &nextEye, g_cameraElapsed);
    Path_MoveSpring(&cam->target, &nextTarget, g_cameraElapsed);
    GameCam_LookAtTarget(cam);
    g_house.fov = cam->fov;
    g_cameraState.houseFov += ticks * 0.1f * (fov - g_cameraState.houseFov);
    cam->fov = g_cameraState.houseFov;
}

/* A film of one frame: Cameras_SelectFile() leaves it where it starts. */
static void Camera_UpdateStill(sGameCam *cam, sGameCamAnim *anim, u32 time) {
}

/* The film is about the place where a player stands: it is turned with him, and follows one of his joints. */
static void Camera_UpdatePlayerFilm(sGameCam *cam, sGameCamAnim *anim, u32 time) {
    sMat33 rot;
    sVec3 place;
    sVec3 eye;
    sVec3 way;
    sPlayer *player = &g_players[g_cameraState.player];
    const sSkelPose *pose = player->anim.pose;

    if (g_cameraState.joint == FILM_JOINT_FLOOR) {
        place.x = player->position.x;
        place.y = 0.0f;
        place.z = player->position.z;
    } else {
        Vec3_Copy(&place, &pose->pos[g_cameraPlayerBones[g_cameraState.joint]]);
        place.y = 0.0f;
    }
    GameCam_UpdateAnim(cam, anim, time);
    Mat33_Copy(&rot, &cam->rot);
    Mat33_Mul(&cam->rot, &rot, &g_cameraState.filmRot);
    Vec3_Copy(&eye, &cam->eye.pos);
    Vec3_MulMat(&cam->eye.pos, &eye, &g_cameraState.filmRot);
    Vec3_Offset(&cam->eye.pos, &place);
    Vec3_Copy(&way, &cam->rot.rows[0]);
    Vec3_ScaleBy(&way, 0.25f);
    way.y = 0.9f;
    Vec3_Add(&cam->target.pos, &place, &way);
    GameCam_LookAtTarget(cam);
}

/* Moves CAMERA_POINT, which goes on looking at its target. The camera is not selected here. */
void Cameras_SetPosition(f32 x, f32 y, f32 z) {
    sGameCam *cam = &g_autoCameras[AUTO_POINT];

    Vec3_Set(&cam->eye.pos, x, y, z);
    GameCam_LookAtTarget(cam);
}

/* Turns CAMERA_POINT to look at a place. The camera is not selected here. */
void Cameras_SetTarget(f32 x, f32 y, f32 z) {
    sGameCam *cam = &g_autoCameras[AUTO_POINT];

    Vec3_Set(&cam->target.pos, x, y, z);
    GameCam_LookAtTarget(cam);
}

/* Keeps an angle within `range` of `middle`. */
u16 Angle_Clamp(u16 angle, u16 middle, u16 range) {
    int result = angle;
    int difference = angle - middle;
    int isAbove;

    if (difference > 0) {
        if (difference < ANGLE_180) {
            isAbove = TRUE;
        } else {
            difference = 0x10000 - difference;
            isAbove = FALSE;
        }
    } else {
        difference = -difference;
        if (difference < ANGLE_180) {
            isAbove = FALSE;
        } else {
            difference = 0x10000 - difference;
            isAbove = TRUE;
        }
    }
    if (difference > range) {
        if (isAbove) {
            result = middle + range;
            result %= 0x10000;
        } else {
            result = middle - range;
            if (result < 0x10000) {                 // always true; it does no harm, as the result is a u16
                result += 0x10000;
            }
        }
    }
    return result;
}

// How long each axis of a camera is drawn, in metres (invented name; the value is deduced). A scale by 1
// leaves no code of its own, only the order of the loads after it. The prototype has the empty block of an
// inline for each of the three axes, and none for the first arrow.
#define AXIS_LENGTH     1.0f

/* Where a camera is and looks, and its film. Nothing calls it. */
void Camera_Draw(const sGameCam *cam) {
    sVec3 vector;
    sVec3 forward;
    sPath *path;

    forward.x = 0.0f;
    forward.y = 0.0f;
    forward.z = 1.0f;
    Vec3_MulMat(&vector, &forward, &cam->rot);
    Prim_AddVector(&cam->eye.pos, &vector, COLOR_WHITE);
    Vec3_Copy(&vector, &cam->rot.rows[0]);
    Vec3_ScaleBy(&vector, AXIS_LENGTH);
    Prim_AddVector(&cam->eye.pos, &vector, COLOR_BLUE);
    Vec3_Copy(&vector, &cam->rot.rows[1]);
    Vec3_ScaleBy(&vector, AXIS_LENGTH);
    Prim_AddVector(&cam->eye.pos, &vector, COLOR_GREEN);
    Vec3_Copy(&vector, &cam->rot.rows[2]);
    Vec3_ScaleBy(&vector, AXIS_LENGTH);
    Prim_AddVector(&cam->eye.pos, &vector, COLOR_RED);
    path = cam->anim.pos->path;
    if (path != NULL) {
        PathDraw_Curve(path, 10, COLOR_BLUE);
        PathDraw_Tangents(path, COLOR_GREEN);
    }
}

/* Chooses the ball that CAMERA_BOWL is over, by its index in g_balls. While the player turns the camera,
 * ManualCamera_PlaceBowl() does not use it. */
void Cameras_SetBowl(int ball) {
    g_cameraState.bowl = ball;
}
