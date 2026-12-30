// pathdraw.c -- paths as they come from a file, and lines that show them

#include "common.h"
#include "path.h"
#include "pathdraw.h"
#include "prim.h"
#include "vec.h"

#define DEFAULT_COLOR   0xff9f0000

static sPrimLine s_pathLine;

/* Prepares the line that the PathDraw_...() functions draw with. Each of them sets its own color. */
void PathDraw_Init(void) {
    s_pathLine = gPrimBufLineIdentity;
    s_pathLine.gsState = GS_STATE_OPAQUE;
    s_pathLine.vertices[0].color = DEFAULT_COLOR;
    s_pathLine.vertices[1].color = DEFAULT_COLOR;
}

/* Does nothing, and nothing calls it. (prototype name) */
void Spline_Term(void) {
}

/* Turns the offset of the points, from the start of the path, into an address. Only the first time. */
void Path_Link(sPath *path) {
    if (!(path->flags & PATH_FLAG_LINKED)) {
        path->flags |= PATH_FLAG_LINKED;
        path->points = (sPathPoint *)((u32)path + (u32)path->points);
    }
}

/* Makes addresses of the offsets of a file with several paths, and links each path. Only the first time. */
void Path_LinkSet(sPathSet *set) {
    int i;

    if (set->flags & PATH_FLAG_LINKED) {
        return;
    }
    set->flags |= PATH_FLAG_LINKED;
    set->paths = (sPath *)((u32)set + (u32)set->paths);
    for (i = 0; i < set->numPaths; i++) {
        Path_Link(&set->paths[i]);
    }
}

/* For debugging: a line from each point to its `in`, and another to its `out`. Shows nothing if the path has
   fewer than two points. */
void PathDraw_Tangents(const sPath *path, u32 color) {
    int numPoints = path->numPoints;
    int i;

    if (numPoints < 2) {
        return;
    }
    s_pathLine.vertices[0].color = color;
    s_pathLine.vertices[1].color = color;
    for (i = 0; i < numPoints; i++) {
        s_pathLine.vertices[0].pos.x = path->points[i].pos.x;
        s_pathLine.vertices[0].pos.y = path->points[i].pos.y;
        s_pathLine.vertices[0].pos.z = path->points[i].pos.z;
        s_pathLine.vertices[1].pos.x = path->points[i].in.x;
        s_pathLine.vertices[1].pos.y = path->points[i].in.y;
        s_pathLine.vertices[1].pos.z = path->points[i].in.z;
        Prim_AddLine(&s_pathLine);
        s_pathLine.vertices[1].pos.x = path->points[i].out.x;
        s_pathLine.vertices[1].pos.y = path->points[i].out.y;
        s_pathLine.vertices[1].pos.z = path->points[i].out.z;
        Prim_AddLine(&s_pathLine);
    }
}

/* For debugging: joins the points with straight lines, but not the last with the first of a closed path.
   Nothing calls it. */
void PathDraw_Points(const sPath *path, u32 color) {
    const sVec3 *from;
    const sVec3 *to;
    int i;
    int numPoints = path->numPoints;

    if (numPoints < 2) {
        return;
    }
    s_pathLine.vertices[0].color = color;
    s_pathLine.vertices[1].color = color;
    for (i = 0; i < numPoints - 1; i++) {
        from = &path->points[i].pos;
        to = &path->points[i + 1].pos;
        s_pathLine.vertices[0].pos.x = from->x;
        s_pathLine.vertices[0].pos.y = from->y;
        s_pathLine.vertices[0].pos.z = from->z;
        s_pathLine.vertices[1].pos.x = to->x;
        s_pathLine.vertices[1].pos.y = to->y;
        s_pathLine.vertices[1].pos.z = to->z;
        Prim_AddLine(&s_pathLine);
    }
}

/* For debugging: shows the curve, as `numSteps` straight lines from each point to the next. After the last
   point it goes on to the first if the path is closed; if not, those lines have no length. */
void PathDraw_Curve(const sPath *path, u32 numSteps, u32 color) {
    int numPoints = path->numPoints;
    sVec3 from;
    sVec3 to;
    f32 step;
    f32 t;
    int i;
    u32 j;

    if (numPoints < 2) {
        return;
    }
    step = 1.0f / numSteps;
    s_pathLine.vertices[0].color = color;
    s_pathLine.vertices[1].color = color;
    for (i = 0; i < numPoints; i++) {
        Path_GetPosition(path, i, &from);
        for (j = 1; j <= numSteps; j++) {
            s_pathLine.vertices[0].pos.x = from.x;
            s_pathLine.vertices[0].pos.y = from.y;
            s_pathLine.vertices[0].pos.z = from.z;
            t = step * j;
            if (t > 1.0f) {
                t = 1.0f;
            }
            Path_GetPosition(path, i + t, &to);
            s_pathLine.vertices[1].pos.x = to.x;
            s_pathLine.vertices[1].pos.y = to.y;
            s_pathLine.vertices[1].pos.z = to.z;
            Prim_AddLine(&s_pathLine);
            Vec3_Copy(&from, &to);
        }
    }
}
