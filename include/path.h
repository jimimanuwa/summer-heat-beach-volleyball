// path.h -- curves through points, values that follow time along them, and springs
//
// "Path_PlayCtrl_SetFrame" is from the log. The other names are invented unless noted.

#ifndef PATH_H
#define PATH_H

#include "common.h"
#include "quat.h"
#include "vec.h"

// A point that follows another one, see Path_MoveSpring()
typedef struct {
    sVec3 pos;
    sVec3 velocity;
    f32   inertia;
    f32   drag;
    f32   resist;                           // nothing reads it (prototype name)
} sPathSpring;

typedef struct {
    sVec3 pos;
    sVec3 in;                               // the curve arrives from here
    sVec3 out;                              // and leaves this way
} sPathPoint;

// Offsets in a file that has been loaded become addresses once
#define PATH_FLAG_LINKED        0x00000001

typedef struct {
    u32         flags;
    char        name[64];
    int         closed;                     // the last point is joined to the first
    int         numPoints;
    sPathPoint *points;
} sPath;

typedef struct {
    u32    flags;
    int    numPaths;
    sPath *paths;
} sPathSet;

typedef enum {
    PATH_ONCE,
    PATH_ONCE_BACKWARDS,
    PATH_LOOP,
    PATH_LOOP_BACKWARDS,
    PATH_PING_PONG
} ePathMode;

typedef enum {
    PATH_PAUSED,
    PATH_PLAYING,
    PATH_ENDED
} ePathState;

// sPathPlayCtrl.flags
#define PATH_CTRL_CLOSED        0x02        // after the last key comes the first

// Turns time, in milliseconds, into a place among keys
typedef struct {
    u32       startTime;
    u32       pauseTime;
    u32       lastTime;                     // of the last update
    u32       duration;
    u8        hasKeyFrames;                 // keys are not one per frame
    u32      *keyFrames;
    f32       framesPerSecond;
    f32       msPerFrame;
    int       key;
    int       numKeys;
    f32       position;                     // `key` and the fraction to the next one
    ePathMode mode;
    ePathState state;
    u32       flags;                        // PATH_FLAG_LINKED: nothing reads it, but the other bits are kept
} sPathPlayCtrl;

// What follows the time of a control. The last member is where the result goes.
typedef struct {
    sPathPlayCtrl *ctrl;
    sPath         *path;
    sVec3          value;
} sPathPosTrack;

typedef struct {
    sPathPlayCtrl *ctrl;
    sQuat         *keys;
    sQuat          value;
} sPathRotTrack;

typedef struct {
    sPathPlayCtrl *ctrl;
    u32           *keys;                    // see Quat_Unpack()
    sQuat          value;
} sPathPackedRotTrack;

typedef struct {
    sPathPlayCtrl *ctrl;
    f32           *keys;
    f32            value;
} sPathFloatTrack;

typedef struct {
    sPathPlayCtrl *ctrl;
    u32           *keys;                    // in which something happens
    int            isHit;                   // in one of them now
    u32            numKeys;
    u32            nextKey;
} sPathEventTrack;

void Path_MoveSpring(sPathSpring *spring, const sVec3 *goal, f32 elapsed);
void Path_UpdatePosTrack(sPathPosTrack *track, u32 time);
void Path_UpdateRotTrack(sPathRotTrack *track, u32 time);
void Path_UpdatePackedRotTrack(sPathPackedRotTrack *track, u32 time);
void Path_UpdateFloatTrack(sPathFloatTrack *track, u32 time);
void Path_UpdateEventTrack(sPathEventTrack *track, u32 time);

void Path_PlayCtrl_SetStartTime(sPathPlayCtrl *ctrl, u32 time);
void Path_PlayCtrl_SetFramesPerSecond(sPathPlayCtrl *ctrl, f32 framesPerSecond);
void Path_PlayCtrl_Pause(sPathPlayCtrl *ctrl, u32 time);
void Path_PlayCtrl_Resume(sPathPlayCtrl *ctrl, u32 time);
void Path_PlayCtrl_Start(sPathPlayCtrl *ctrl, u32 time);
void Path_PlayCtrl_SetFrame(sPathPlayCtrl *ctrl, int frame, u32 time);
void Path_PlayCtrl_SetMode(sPathPlayCtrl *ctrl, ePathMode mode);
void Path_PlayCtrl_Update(sPathPlayCtrl *ctrl, u32 time);

int  Path_FindCorners(int *corners, const sPath *path, f32 limit);
void Path_SetCorners(sPath *path, const int *corners, u32 count);

// spline.c
void Path_Smooth(sPath *path);
void Path_GetPoint(const sPath *path, int point, sVec3 *pos);
void Path_GetPosition(const sPath *path, f32 position, sVec3 *pos);
void Path_GetDirection(const sPath *path, f32 position, sVec3 *direction);      // backwards
void Spline_Move(sPath *path, sVec3 *pos);
void Spline_Scale(sPath *path, f32 scale);
void Spline_Rot(sPath *path, u16 x, u16 y, u16 z);
void Path_SetClosed(sPath *path, u8 closed);
f32  Path_GetLength(const sPath *path);

#endif
