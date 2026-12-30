// path.c -- springs, values that follow time from key to key, and the corners of a curve

#include "common.h"
#include "libc.h"
#include "mat.h"
#include "path.h"
#include "quat.h"
#include "quatpack.h"
#include "vec.h"

#define MS_PER_SECOND           1000.0f

static void Path_GetRot(const sQuat *keys, u32 numKeys, f32 position, sQuat *rot, u8 closed);
static void Path_GetPackedRot(const u32 *keys, u32 numKeys, f32 position, sQuat *rot, u8 closed);
static void Path_GetFloat(const f32 *keys, u32 numKeys, f32 position, f32 *value);

/* The velocity after a step, out of the one before it and the one that is wanted: `inertia` holds on to the
   first, `drag` slows it down, and `resist` does so by the square of the speed. Path_MoveSpring() works
   out the same, without `resist`. Nothing calls it. (prototype name) */
void Path_GetNewVel(const sVec3 *velocity, const sVec3 *wanted, sVec3 *out, f32 inertia, f32 drag,
                    f32 resist) {
    sVec3 sum;
    f32 speedSquared;
    f32 divisor;

    sum.x = inertia * velocity->x + wanted->x;
    sum.y = inertia * velocity->y + wanted->y;
    sum.z = inertia * velocity->z + wanted->z;
    speedSquared = velocity->x * velocity->x + velocity->y * velocity->y + velocity->z * velocity->z;
    divisor = inertia + 1.0f + drag + resist * speedSquared;
    out->x = sum.x / divisor;
    out->y = sum.y / divisor;
    out->z = sum.z / divisor;
}

/* Goes towards a point: keeps some of the velocity it had, and loses some to the drag. */
void Path_MoveSpring(sPathSpring *spring, const sVec3 *goal, f32 elapsed) {
    sVec3 step;
    sVec3 velocity;
    sVec3 move;
    f32 divisor;

    if (elapsed == 0.0f) {
        return;
    }
    Vec3_Subtract(&step, goal, &spring->pos);
    Vec3_ScaleBy(&step, 1.0f / elapsed);
    Vec3_Scale(&velocity, &spring->velocity, spring->inertia);
    Vec3_Offset(&velocity, &step);
    divisor = spring->inertia + 1.0f + spring->drag;
    Vec3_Scale(&spring->velocity, &velocity, 1.0f / divisor);
    Vec3_Scale(&move, &spring->velocity, elapsed);
    Vec3_Offset(&spring->pos, &move);
}

/* Moves the control to `time`, and puts the point of the curve that is there in `track->value`. */
void Path_UpdatePosTrack(sPathPosTrack *track, u32 time) {
    sPathPlayCtrl *ctrl = track->ctrl;

    Path_PlayCtrl_Update(ctrl, time);
    Path_GetPosition(track->path, ctrl->position, &track->value);
}

/* Moves the control to `time`, and puts the rotation between the two keys around it in `track->value`. */
void Path_UpdateRotTrack(sPathRotTrack *track, u32 time) {
    sPathPlayCtrl *ctrl = track->ctrl;
    u8 closed = ctrl->flags & PATH_CTRL_CLOSED;

    Path_PlayCtrl_Update(ctrl, time);
    Path_GetRot(track->keys, ctrl->numKeys, ctrl->position, &track->value, closed);
}

/* Moves the control to `time`, unpacks the two keys around it and puts the rotation between them in
   `track->value`. */
void Path_UpdatePackedRotTrack(sPathPackedRotTrack *track, u32 time) {
    sPathPlayCtrl *ctrl = track->ctrl;
    u8 closed = ctrl->flags & PATH_CTRL_CLOSED;

    Path_PlayCtrl_Update(ctrl, time);
    Path_GetPackedRot(track->keys, ctrl->numKeys, ctrl->position, &track->value, closed);
}

/* Moves the control to `time`, and puts what Path_GetFloat() makes of the two keys around it in
   `track->value`. */
void Path_UpdateFloatTrack(sPathFloatTrack *track, u32 time) {
    sPathPlayCtrl *ctrl = track->ctrl;

    Path_PlayCtrl_Update(ctrl, time);
    Path_GetFloat(track->keys, ctrl->numKeys, ctrl->position, &track->value);
}

/* Says in `track->isHit` whether the frame of `time` is one of the keys. A key between the frames of two
   calls is passed over. The search only goes forwards, until a call finds the control in frame 0 again; after
   the last key it reads beyond the array. */
void Path_UpdateEventTrack(sPathEventTrack *track, u32 time) {
    sPathPlayCtrl *ctrl = track->ctrl;
    u32 frame;
    u32 key;

    if (track->numKeys != 0) {
        Path_PlayCtrl_Update(ctrl, time);
        frame = ctrl->position;
        if (frame == 0) {
            track->nextKey = 0;
            key = track->keys[track->nextKey];
        } else {
            for (key = track->keys[track->nextKey]; key < frame && track->nextKey < track->numKeys;
                 key = track->keys[++track->nextKey]) {
            }
        }
        track->isHit = frame == key;
    } else {
        track->isHit = FALSE;
    }
}

/* The rotation at `position`: a key, and the fraction of the way to the next one. Past the last key of an
   open path, that one is mixed with what lies beyond the array. */
static void Path_GetRot(const sQuat *keys, u32 numKeys, f32 position, sQuat *rot, u8 closed) {
    u32 key = position;
    f32 t = position - key;
    const sQuat *from = &keys[key];
    const sQuat *to;

    if (closed) {
        if (key == numKeys - 1) {
            to = &keys[0];
        } else {
            to = &keys[key + 1];
        }
    } else {
        if (key < numKeys - 1) {
            to = &keys[key + 1];
        } else {
            to = &keys[numKeys - 1];
        }
    }
    // Then it does the same again without the end of an open path, where `to` is past the last key
    if (closed && key == numKeys - 1) {
        to = &keys[0];
    } else {
        to = &keys[key + 1];
    }
    if (t == 0.0f) {
        Quat_Copy(rot, from);
    } else if (t == 1.0f) {
        Quat_Copy(rot, to);
    } else {
        Quat_Slerp(rot, from, to, t);
    }
}

/* The rotation at `position`: a key, and the fraction of the way to the next one. Past the last key of an
   open path, it stays the one of that key. */
static void Path_GetPackedRot(const u32 *keys, u32 numKeys, f32 position, sQuat *rot, u8 closed) {
    u32 key = position;
    f32 t = position - key;
    sQuat from;
    sQuat to;

    Quat_Unpack(&from, keys[key]);
    if (closed) {
        if (key == numKeys - 1) {
            Quat_Unpack(&to, keys[0]);
        } else {
            Quat_Unpack(&to, keys[key + 1]);
        }
    } else {
        if (key >= numKeys - 1) {
            Quat_Unpack(&to, keys[numKeys - 1]);
        } else {
            Quat_Unpack(&to, keys[key + 1]);
        }
    }
    if (t == 0.0f) {
        Quat_Copy(rot, &from);
    } else if (t == 1.0f) {
        Quat_Copy(rot, &to);
    } else {
        Quat_Slerp(rot, &from, &to, t);
    }
}

/* The two keys are mixed the wrong way round: the value goes from the second one to the first. */
static void Path_GetFloat(const f32 *keys, u32 numKeys, f32 position, f32 *value) {
    u32 key = position;
    f32 t = position - key;
    f32 from = keys[key];
    f32 to;

    if (key == numKeys - 1) {
        to = keys[0];
    } else {
        to = keys[key + 1];
    }
    if (t == 0.0f) {
        *value = from;
        return;
    } else if (t == 1.0f) {
        *value = to;
        return;
    } else {
        *value = t * from + (1.0f - t) * to;
    }
}

/* Changes the time that the position is counted from, and not the state: a control that has ended moves
   again, but is still PATH_ENDED. */
void Path_PlayCtrl_SetStartTime(sPathPlayCtrl *ctrl, u32 time) {
    ctrl->startTime = time;
}

/* Works out the duration too, as if there were one key per frame: `numKeys` has to be there before. */
void Path_PlayCtrl_SetFramesPerSecond(sPathPlayCtrl *ctrl, f32 framesPerSecond) {
    ctrl->framesPerSecond = framesPerSecond;
    ctrl->msPerFrame = MS_PER_SECOND / framesPerSecond;
    ctrl->duration = ctrl->numKeys * MS_PER_SECOND / framesPerSecond;
}

/* The position stays the one of `time`, until the control plays again. */
void Path_PlayCtrl_Pause(sPathPlayCtrl *ctrl, u32 time) {
    ctrl->state = PATH_PAUSED;
    ctrl->pauseTime = time;
}

/* Goes on from where it was paused: the start moves by as long as the pause was. Nothing checks that there
   was one. */
void Path_PlayCtrl_Resume(sPathPlayCtrl *ctrl, u32 time) {
    ctrl->state = PATH_PLAYING;
    ctrl->startTime += time - ctrl->pauseTime;
}

/* Plays from the start, also if it was paused or had ended: `time` is the new start. */
void Path_PlayCtrl_Start(sPathPlayCtrl *ctrl, u32 time) {
    ctrl->state = PATH_PLAYING;
    ctrl->startTime = time;
}

/* Moves the start, so that `time` is the time of `frame`. The length of a frame is cut to whole milliseconds
   here: at 30 per second, the position falls a little before `frame`. */
void Path_PlayCtrl_SetFrame(sPathPlayCtrl *ctrl, int frame, u32 time) {
    u32 elapsed = (u32)ctrl->msPerFrame * frame;

    if (time < elapsed) {
        printf("Path_PlayCtrl_SetFrame failed - can't make start time negative.\n");
        return;
    }
    ctrl->startTime = time - elapsed;
    if (ctrl->state == PATH_PAUSED) {
        ctrl->pauseTime = time;
    }
}

void Path_PlayCtrl_SetMode(sPathPlayCtrl *ctrl, ePathMode mode) {
    ctrl->mode = mode;
}

/* Works out `key` and `position` for `time`, or for the time of the pause, and ends the control if it plays
   once and its time is over. Backwards, it can give `numKeys`, one past the last key. Does nothing without a
   duration, or when `time` is that of the last call, even if the control changed since. */
void Path_PlayCtrl_Update(sPathPlayCtrl *ctrl, u32 time) {
    u32 elapsed;
    f32 t;

    if (time == ctrl->lastTime) {
        return;
    }
    ctrl->lastTime = time;
    if (ctrl->duration == 0) {
        return;
    }
    if (ctrl->state == PATH_PAUSED) {
        time = ctrl->pauseTime;
    }
    elapsed = time - ctrl->startTime;
    switch (ctrl->mode) {
    case PATH_LOOP:
        elapsed = elapsed % ctrl->duration;
        break;
    case PATH_LOOP_BACKWARDS:
        elapsed = ctrl->duration - elapsed % ctrl->duration;
        break;
    case PATH_PING_PONG: {
        u32 rest = elapsed % ctrl->duration;

        if ((elapsed / ctrl->duration) & 1) {
            elapsed = ctrl->duration - rest;
        } else {
            elapsed = rest;
        }
        break;
    }
    case PATH_ONCE:
        if (elapsed >= ctrl->duration) {
            elapsed = ctrl->duration - 1;
            ctrl->state = PATH_ENDED;
        }
        break;
    case PATH_ONCE_BACKWARDS:
        if (elapsed >= ctrl->duration) {
            elapsed = 0;
            ctrl->state = PATH_ENDED;
        } else {
            elapsed = ctrl->duration - elapsed;
        }
        break;
    default:
        elapsed = elapsed % ctrl->duration;
        break;
    }
    if (ctrl->hasKeyFrames) {
        u32 *keyFrames = ctrl->keyFrames;
        int key;

        for (key = 0; elapsed >= keyFrames[key]; key++) {
        }
        key--;
        t = (f32)(elapsed - keyFrames[key]) / (keyFrames[key + 1] - keyFrames[key]);
        ctrl->key = key;
        ctrl->position = key + t;
    } else {
        f32 position = elapsed / ctrl->msPerFrame;

        ctrl->key = Float_ToInt(position);
        t = position - ctrl->key;
        ctrl->position = ctrl->key + t;
    }
}

/* Lists the points where the curve turns by more than `limit`, never two in a row. Returns how many. Nothing
   uses it. */
int Path_FindCorners(int *corners, const sPath *path, f32 limit) {
    const sPathPoint *points = path->points;
    f32 limitSquared = limit * limit;
    sVec3 before;
    sVec3 after;
    sVec3 turn;
    int i;
    int count = 0;
    int next;

    for (i = 1; i < path->numPoints; i++) {
        next = i == path->numPoints - 1 ? 0 : i + 1;
        Vec3_Subtract(&before, &points[i].pos, &points[i - 1].pos);
        Vec3_Subtract(&after, &points[next].pos, &points[i].pos);
        Vec3_Subtract(&turn, &before, &after);
        if (Vec3_GetLengthSquared(&turn) > limitSquared) {
            corners[count++] = i++;
        }
    }
    return count;
}

/* Makes straight the segment that leaves each of these points. Both its ends lose both tangents, so the
   segments on either side change too. Never called. */
void Path_SetCorners(sPath *path, const int *corners, u32 count) {
    sPathPoint *point;
    u32 i;
    u32 corner;

    for (i = 0; i < count; i++) {
        corner = corners[i];
        point = &path->points[corner];
        Vec3_Copy(&point->in, &point->pos);
        Vec3_Copy(&point->out, &point->pos);
        if (corner + 1 < path->numPoints) {
            point = &path->points[corner + 1];
            Vec3_Copy(&point->in, &point->pos);
            Vec3_Copy(&point->out, &point->pos);
        }
    }
}
