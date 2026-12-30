// spline.c -- smooth curves through points

#include "common.h"
#include "mat.h"
#include "path.h"
#include "vec.h"

#define DIRECTION_STEP          0.1f

static f32 Path_GetSegmentLength(const sPath *path, u32 segment);

/* Works out `in` and `out` of every point: a quarter of the way from the one before to the one after, to each
   side of it. Past the ends of an open path there is one more point, as far as the last but one and straight
   ahead. Does nothing with fewer than two points. */
void Path_Smooth(sPath *path) {
    int numPoints = path->numPoints;
    const sPathPoint *prev;
    sPathPoint *point;
    sPathPoint *next;
    sPathPoint end;
    sVec3 fromPrev;
    sVec3 toNext;
    sVec3 tangent;
    int i;

    if (numPoints < 2) {
        return;
    }
    point = &path->points[0];
    next = &path->points[1];
    if (path->closed) {
        prev = &path->points[numPoints - 1];
    } else {
        Vec3_Subtract(&fromPrev, &point->pos, &next->pos);
        Vec3_Add(&end.pos, &fromPrev, &point->pos);
        prev = &end;
    }
    Vec3_Subtract(&fromPrev, &point->pos, &prev->pos);
    Vec3_ScaleBy(&fromPrev, 0.25f);
    Vec3_Subtract(&toNext, &next->pos, &point->pos);
    Vec3_ScaleBy(&toNext, 0.25f);
    Vec3_Add(&tangent, &fromPrev, &toNext);
    Vec3_Add(&point->out, &point->pos, &tangent);
    Vec3_Subtract(&point->in, &point->pos, &tangent);
    for (i = 2; i < numPoints; i++) {
        prev = point;
        point = next;
        next = &path->points[i];
        Vec3_Subtract(&fromPrev, &point->pos, &prev->pos);
        Vec3_ScaleBy(&fromPrev, 0.25f);
        Vec3_Subtract(&toNext, &next->pos, &point->pos);
        Vec3_ScaleBy(&toNext, 0.25f);
        Vec3_Add(&tangent, &fromPrev, &toNext);
        Vec3_Add(&point->out, &point->pos, &tangent);
        Vec3_Subtract(&point->in, &point->pos, &tangent);
    }
    prev = point;
    point = next;
    if (path->closed) {
        next = &path->points[0];
    } else {
        Vec3_Subtract(&fromPrev, &point->pos, &prev->pos);
        Vec3_Add(&end.pos, &fromPrev, &point->pos);
        next = &end;
    }
    Vec3_Subtract(&fromPrev, &point->pos, &prev->pos);
    Vec3_ScaleBy(&fromPrev, 0.25f);
    Vec3_Subtract(&toNext, &next->pos, &point->pos);
    Vec3_ScaleBy(&toNext, 0.25f);
    Vec3_Add(&tangent, &fromPrev, &toNext);
    Vec3_Add(&point->out, &point->pos, &tangent);
    Vec3_Subtract(&point->in, &point->pos, &tangent);
}

/* Copies the position of a point. The number of the point is not checked. Nothing uses this. */
void Path_GetPoint(const sPath *path, int point, sVec3 *pos) {
    const sPathPoint *from = &path->points[point];

    Vec3_Copy(pos, &from->pos);
}

/* Finds the point of the curve at `position`: the number of a point, and the fraction of the way to the next.
   It is a cubic Hermite curve, whose tangents are twice the way from `in` to the point, and from the point to
   `out`. */
void Path_GetPosition(const sPath *path, f32 position, sVec3 *pos) {
    const sVec3 *point;
    u32 i;
    f32 t;
    f32 fromScale;
    f32 toScale;
    f32 leaveScale;
    f32 arriveScale;
    const sPathPoint *from;
    const sPathPoint *to;
    sVec3 leave;
    sVec3 arrive;

    if (path->closed) {
        if (position >= path->numPoints) {
            position -= path->numPoints;
        }
        if (position < 0.0f) {
            position += path->numPoints;
        }
    } else {
        if (position > path->numPoints - 1) {
            position = path->numPoints - 1;
        }
        if (position < 0.0f) {
            position = 0.0f;
        }
    }
    i = position;
    t = position - i;
    from = &path->points[i];
    if (i == path->numPoints - 1) {
        to = &path->points[0];
    } else {
        to = &path->points[i + 1];
    }
    if (t == 0.0f) {
        point = &path->points[i].pos;
        Vec3_Copy(pos, point);
        return;
    } else if (t == 1.0f) {                       // sic: `t` is below 1
        point = &path->points[i + 1].pos;
        Vec3_Copy(pos, point);
        return;
    } else {
        fromScale = 2.0f * t * t * t - 3.0f * t * t + 1.0f;
        toScale = 3.0f * t * t - 2.0f * t * t * t;
        leaveScale = t * t * t - 2.0f * t * t + t;
        arriveScale = t * t * t - t * t;
        Vec3_Subtract(&leave, &from->out, &from->pos);
        Vec3_Subtract(&arrive, &to->in, &to->pos);
        Vec3_ScaleBy(&leave, 2.0f);
        Vec3_ScaleBy(&arrive, 2.0f);

        pos->x = from->pos.x * fromScale + to->pos.x * toScale + leave.x * leaveScale
                 - arrive.x * arriveScale;
        pos->y = from->pos.y * fromScale + to->pos.y * toScale + leave.y * leaveScale
                 - arrive.y * arriveScale;
        pos->z = from->pos.z * fromScale + to->pos.z * toScale + leave.z * leaveScale
                 - arrive.z * arriveScale;
    }
}

/* The direction of the curve at `position`, backwards: a unit vector from what is ahead to what is behind,
   measured a tenth of a segment to each side. Nothing uses it. */
void Path_GetDirection(const sPath *path, f32 position, sVec3 *direction) {
    sVec3 here;
    sVec3 ahead;
    sVec3 behind;
    sVec3 arrive;
    sVec3 leave;
    f32 step = DIRECTION_STEP;

    Path_GetPosition(path, position - step, &behind);
    Path_GetPosition(path, position, &here);
    Path_GetPosition(path, position + step, &ahead);
    Vec3_Subtract(&arrive, &here, &behind);
    Vec3_ScaleBy(&arrive, 0.5f);
    Vec3_Subtract(&leave, &ahead, &here);
    Vec3_ScaleBy(&leave, 0.5f);
    Vec3_Add(direction, &arrive, &leave);
    Vec3_NormalizeFast(direction);
    direction->x = -direction->x;
    direction->y = -direction->y;
    direction->z = -direction->z;
}

// Nothing uses these three, and they do nothing (prototype names)
void Spline_Move(sPath *path, sVec3 *pos) {
}

void Spline_Scale(sPath *path, f32 scale) {
}

void Spline_Rot(sPath *path, u16 x, u16 y, u16 z) {
}

/* Nothing uses it. */
void Path_SetClosed(sPath *path, u8 closed) {
    path->closed = closed;
}

/* Adds up the estimates of Path_GetSegmentLength(): it is not the exact length. Nothing uses it. */
f32 Path_GetLength(const sPath *path) {
    f32 length = 0.0f;
    u32 numPoints = path->numPoints;
    u32 i;

    for (i = 0; i < numPoints - 1; i++) {
        length += Path_GetSegmentLength(path, i);
    }
    if (path->closed) {
        length += Path_GetSegmentLength(path, numPoints - 1);
    }
    return length;
}

/* Roughly: through the middle of the segment. For the one that closes the path it reads past the last point,
 * as the test should be for numPoints - 1. */
static f32 Path_GetSegmentLength(const sPath *path, u32 segment) {
    sVec3 v[4];
    const sPathPoint *ends[2];
    f32 length;

    ends[0] = &path->points[segment];
    if (segment != path->numPoints) {
        ends[1] = ends[0] + 1;
    } else {
        ends[1] = &path->points[0];
    }
    Vec3_Copy(&v[0], &ends[0]->pos);
    Vec3_Copy(&v[1], &ends[0]->out);
    Vec3_Copy(&v[2], &ends[1]->pos);
    Vec3_ScaleBy(&v[0], 0.25f);
    Vec3_ScaleBy(&v[1], 0.5f);
    Vec3_ScaleBy(&v[2], 0.25f);
    Vec3_Add(&v[3], &v[0], &v[1]);
    Vec3_Add(&v[1], &v[3], &v[2]);
    Vec3_Subtract(&v[0], &v[1], &ends[0]->pos);
    Vec3_Subtract(&v[2], &v[1], &ends[1]->pos);
    length = Vec3_GetLength(&v[0]);
    return length + Vec3_GetLength(&v[2]);
}
