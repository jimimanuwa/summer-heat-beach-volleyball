// geom.c -- which shapes touch one another, and where a ray meets them
//
// The game uses three of these, all in ball.c: Geom_IsInSphere(), Geom_CastAtSphere() and
// Geom_CastAtCylinder(). Nothing outside this unit calls the others.

#include "common.h"
#include "geom.h"
#include "mat.h"
#include "vec.h"

#define GEOM_EPSILON        0.001f

#define FLT_MAX             3.40282347e+38f
#define FLT_MIN             1.17549435e-38f          // the least above 0
#define FLT_EPSILON         1.19209290e-07f

// The two axes to keep, to see along the one that is the nearest to `normal`
static inline void Geom_ChooseAxes(const sVec3 *normal, int *u, int *v) {
    sVec3 size;

    size.x = Float_Abs(normal->x);
    size.y = Float_Abs(normal->y);
    size.z = Float_Abs(normal->z);
    if (size.x > size.y) {
        if (size.x > size.z) {
            *u = 1;
            *v = 2;
        } else {
            *u = 0;
            *v = 1;
        }
    } else {
        if (size.y > size.z) {
            *u = 0;
            *v = 2;
        } else {
            *u = 0;
            *v = 1;
        }
    }
}

// Leaves out one coordinate of each point of a triangle: members `u` and `v` (0 is x, 1 is y and 2 is z)
// become x and y. `to` and `from` are the first of the points
static inline void Geom_FlattenTriangle(sVec2 *to, const sVec3 *from, int u, int v) {
    const f32 *members = &from->x;

    to->x = members[u];
    to->y = members[v];
    to++;
    members += 3;
    to->x = members[u];
    to->y = members[v];
    to++;
    members += 3;
    to->x = members[u];
    to->y = members[v];
}

// The range that a triangle covers along an axis, in dot products with it: lengths, if the axis has length 1
static inline void Triangle_GetRange(const sTriangle *triangle, const sVec3 *axis, f32 *low, f32 *high) {
    f32 along;

    *high = *low = Vec3_Dot(axis, &triangle->points[0]);
    along = Vec3_Dot(axis, &triangle->points[1]);
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
    along = Vec3_Dot(axis, &triangle->points[2]);
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
}

// The range that a triangle covers along x, y or z of the world (`member`: 0 to 2)
static inline void Triangle_GetRangeOfMember(const sTriangle *triangle, int member, f32 *low, f32 *high) {
    f32 along;

    *high = *low = (&triangle->points[0].x)[member];
    along = (&triangle->points[1].x)[member];
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
    along = (&triangle->points[2].x)[member];
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
}

// Leaves out one coordinate of each point of a quad: members `u` and `v` (0 is x, 1 is y and 2 is z) become x
// and y. `to` and `from` are the first of the points
static inline void Geom_FlattenQuad(sVec2 *to, const sVec3 *from, int u, int v) {
    const f32 *members = &from->x;

    to->x = members[u];
    to->y = members[v];
    to++;
    members += 3;
    to->x = members[u];
    to->y = members[v];
    to++;
    members += 3;
    to->x = members[u];
    to->y = members[v];
    to++;
    members += 3;
    to->x = members[u];
    to->y = members[v];
}

// The range that a quad covers along an axis, in dot products with it: lengths, if the axis has length 1
static inline void Quad_GetRange(const sQuad *quad, const sVec3 *axis, f32 *low, f32 *high) {
    f32 along;

    *high = *low = Vec3_Dot(axis, &quad->points[0]);
    along = Vec3_Dot(axis, &quad->points[1]);
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
    along = Vec3_Dot(axis, &quad->points[2]);
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
    along = Vec3_Dot(axis, &quad->points[3]);
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
}

// The range that a quad covers along x, y or z of the world (`member`: 0 to 2)
static inline void Quad_GetRangeOfMember(const sQuad *quad, int member, f32 *low, f32 *high) {
    f32 along;

    *high = *low = (&quad->points[0].x)[member];
    along = (&quad->points[1].x)[member];
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
    along = (&quad->points[2].x)[member];
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
    along = (&quad->points[3].x)[member];
    if (along < *low) {
        *low = along;
    } else if (along > *high) {
        *high = along;
    }
}

// The range that a box covers along an axis, in dot products with it: lengths, if the axis has length 1
static inline void Box_GetRange(const sBox *box, const sVec3 *axis, f32 *low, f32 *high) {
    f32 middle = Vec3_Dot(axis, &box->center);
    f32 reach = box->half.x * Float_Abs(axis->x) + box->half.y * Float_Abs(axis->y)
                + box->half.z * Float_Abs(axis->z);

    *low = middle - reach;
    *high = middle + reach;
}

// The range that a turned box covers along an axis, in dot products with it: lengths, if the axis has
// length 1
static inline void TurnedBox_GetRange(const sTurnedBox *box, const sVec3 *axis, f32 *low, f32 *high) {
    f32 middle = Vec3_Dot(axis, &box->center);
    f32 reach = box->half.x * Float_Abs(Vec3_Dot(axis, &box->rot.rows[0]))
                + box->half.y * Float_Abs(Vec3_Dot(axis, &box->rot.rows[1]))
                + box->half.z * Float_Abs(Vec3_Dot(axis, &box->rot.rows[2]));

    *low = middle - reach;
    *high = middle + reach;
}

// Where an edge crosses the line of the two planes: its ends are at along[i] and along[j], and at sides[i]
// and sides[j] from the plane
#define CUT(along, sides, i, j)                                                                              \
    ((along[i] * sides[j] - along[j] * sides[i]) / (sides[j] - sides[i]))

// Of the line of the two planes, the range that a triangle covers. The point that is alone on its side of
// the plane has the two edges. side01 and side02 are products: above 0 if the two points are on the same
// side. The range is left as it was if the triangle is on the plane.
static inline void Geom_GetCutRange(f32 *low, f32 *high, const f32 *along, const f32 *sides, f32 side01,
                                    f32 side02) {
    f32 other;

    if (side01 > 0.0f) {
        *low = CUT(along, sides, 0, 2);
        other = CUT(along, sides, 1, 2);
    } else if (side02 > 0.0f) {
        *low = CUT(along, sides, 0, 1);
        other = CUT(along, sides, 1, 2);
    } else if (sides[1] * sides[2] > 0.0f || sides[0] != 0.0f) {
        *low = CUT(along, sides, 0, 1);
        other = CUT(along, sides, 0, 2);
    } else if (sides[1] != 0.0f) {
        *low = CUT(along, sides, 0, 1);
        other = CUT(along, sides, 1, 2);
    } else if (sides[2] != 0.0f) {
        *low = CUT(along, sides, 0, 2);
        other = CUT(along, sides, 1, 2);
    } else {
        return;
    }
    if (*low < other) {
        *high = other;
    } else {
        *high = *low;
        *low = other;
    }
}

/* Do two segments of the plane cross? `a` is the way along the first, `b` the way back along the second,
   and `between` goes from the start of the second to the start of the first. */
int Geom_DoWaysCross(const sVec2 *a, const sVec2 *b, const sVec2 *between) {
    f32 cross = a->y * b->x - a->x * b->y;
    f32 part;

    if (cross > 0.0f) {
        part = b->y * between->x - b->x * between->y;
        if (part < 0.0f || part > cross) {
            return FALSE;
        }
        part = a->x * between->y - a->y * between->x;
        if (part < 0.0f || part > cross) {
            return FALSE;
        }
    } else {
        part = b->y * between->x - b->x * between->y;
        if (part > 0.0f || part < cross) {
            return FALSE;
        }
        part = a->x * between->y - a->y * between->x;
        if (part > 0.0f || part < cross) {
            return FALSE;
        }
    }
    return TRUE;
}

/* Is the point in the triangle, or on its edge? The points of the triangle have to go round clockwise, with y
   up. */
int Geom_IsInTriangle2(const sVec2 *point, const sTriangle2 *triangle) {
    sVec2 toPoint;

    toPoint.x = point->x - triangle->points[0].x;
    toPoint.y = point->y - triangle->points[0].y;
    if (toPoint.x * (triangle->points[1].y - triangle->points[0].y)
        - (triangle->points[1].x - triangle->points[0].x) * toPoint.y < 0.0f) {
        return FALSE;
    }
    if (toPoint.x * (triangle->points[2].y - triangle->points[0].y)
        - (triangle->points[2].x - triangle->points[0].x) * toPoint.y > 0.0f) {
        return FALSE;
    }
    if ((point->x - triangle->points[1].x) * (triangle->points[2].y - triangle->points[1].y)
        - (triangle->points[2].x - triangle->points[1].x) * (point->y - triangle->points[1].y) < 0.0f) {
        return FALSE;
    }
    return TRUE;
}

/* Is the point in the quad, or on its edge? The quad has to be convex, and its points have to go round
   clockwise, with y up. */
int Geom_IsInQuad2(const sVec2 *point, const sQuad2 *quad) {
    sVec2 toPoint;

    toPoint.x = point->x - quad->points[0].x;
    toPoint.y = point->y - quad->points[0].y;
    if (toPoint.x * (quad->points[1].y - quad->points[0].y)
        - (quad->points[1].x - quad->points[0].x) * toPoint.y < 0.0f) {
        return FALSE;
    }
    if (toPoint.x * (quad->points[3].y - quad->points[0].y)
        - (quad->points[3].x - quad->points[0].x) * toPoint.y > 0.0f) {
        return FALSE;
    }
    toPoint.x = point->x - quad->points[2].x;
    toPoint.y = point->y - quad->points[2].y;
    if (toPoint.x * (quad->points[1].y - quad->points[2].y)
        - (quad->points[1].x - quad->points[2].x) * toPoint.y > 0.0f) {
        return FALSE;
    }
    if (toPoint.x * (quad->points[3].y - quad->points[2].y)
        - (quad->points[3].x - quad->points[2].x) * toPoint.y < 0.0f) {
        return FALSE;
    }
    return TRUE;
}

/* Do the segment and the triangle touch? They do too if the segment is all inside. */
int Geom_DoSegmentTriangleTouch2(const sSegment2 *segment, const sTriangle2 *triangle) {
    sVec2 way;
    sVec2 edge;
    sVec2 between;
    u32 i;
    u32 j;

    Vec2_Subtract(&way, &segment->to, &segment->from);
    j = TRIANGLE_POINTS - 1;
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        Vec2_Subtract(&edge, &triangle->points[j], &triangle->points[i]);
        Vec2_Subtract(&between, &segment->from, &triangle->points[j]);
        if (Geom_DoWaysCross(&way, &edge, &between)) {
            return TRUE;
        }
        j = i;
    }
    if (Geom_IsInTriangle2(&segment->from, triangle)) {
        return TRUE;
    }
    return FALSE;
}

/* Do the segment and the quad touch? They do too if the segment is all inside. */
int Geom_DoSegmentQuadTouch2(const sSegment2 *segment, const sQuad2 *quad) {
    sVec2 way;
    sVec2 edge;
    sVec2 between;
    u32 i;
    u32 j;

    Vec2_Subtract(&way, &segment->to, &segment->from);
    j = QUAD_POINTS - 1;
    for (i = 0; i < QUAD_POINTS; i++) {
        Vec2_Subtract(&edge, &quad->points[j], &quad->points[i]);
        Vec2_Subtract(&between, &segment->from, &quad->points[j]);
        if (Geom_DoWaysCross(&way, &edge, &between)) {
            return TRUE;
        }
        j = i;
    }
    if (Geom_IsInQuad2(&segment->from, quad)) {
        return TRUE;
    }
    return FALSE;
}

/* Is a point in the triangle, seen along the axis that is the nearest to its normal? Its plane is not
   checked. */
int Geom_IsOverTriangle(const sVec3 *point, const sTriangle *triangle) {
    sVec2 flatPoint;
    sTriangle2 flat;
    int u;
    int v;

    Geom_ChooseAxes(&triangle->normal, &u, &v);
    Geom_FlattenTriangle(flat.points, triangle->points, u, v);
    flatPoint.x = (&point->x)[u];
    flatPoint.y = (&point->x)[v];
    return Geom_IsInTriangle2(&flatPoint, &flat);
}

/* Is a point in the triangle, seen along the axis that is the nearest to its normal? A point in front of its
   plane is not; one behind it counts, however far. */
int Geom_IsInTriangle(const sVec3 *point, const sTriangle *triangle) {
    if (Vec3_Dot(point, &triangle->normal) + triangle->distance > GEOM_EPSILON) {
        return FALSE;
    }
    return Geom_IsOverTriangle(point, triangle);
}

/* Is a point in the quad, seen along the axis that is the nearest to its normal? Its plane is not checked. */
int Geom_IsOverQuad(const sVec3 *point, const sQuad *quad) {
    sVec2 flatPoint;
    sQuad2 flat;
    int u;
    int v;

    Geom_ChooseAxes(&quad->normal, &u, &v);
    Geom_FlattenQuad(flat.points, quad->points, u, v);
    flatPoint.x = (&point->x)[u];
    flatPoint.y = (&point->x)[v];
    return Geom_IsInQuad2(&flatPoint, &flat);
}

/* Is a point in the quad, seen along the axis that is the nearest to its normal? A point in front of its
   plane is not; one behind it counts, however far. */
int Geom_IsInQuad(const sVec3 *point, const sQuad *quad) {
    if (Vec3_Dot(point, &quad->normal) + quad->distance > GEOM_EPSILON) {
        return FALSE;
    }
    return Geom_IsOverQuad(point, quad);
}

/* Is a point in a box, or on its faces? */
int Geom_IsInBox(const sVec3 *point, const sBox *box) {
    sVec3 toPoint;

    Vec3_Subtract(&toPoint, point, &box->center);
    return Float_Abs(toPoint.x) <= box->half.x && Float_Abs(toPoint.y) <= box->half.y
           && Float_Abs(toPoint.z) <= box->half.z;
}

/* Is a point in a turned box, or on its faces? */
int Geom_IsInTurnedBox(const sVec3 *point, const sTurnedBox *box) {
    sVec3 toPoint;

    Vec3_Subtract(&toPoint, point, &box->center);
    return Float_Abs(Vec3_Dot(&toPoint, &box->rot.rows[0])) <= box->half.x
        && Float_Abs(Vec3_Dot(&toPoint, &box->rot.rows[1])) <= box->half.y
        && Float_Abs(Vec3_Dot(&toPoint, &box->rot.rows[2])) <= box->half.z;
}

/* Is a point in a sphere, or on it? */
int Geom_IsInSphere(const sVec3 *point, const sSphere *sphere) {
    sVec3 toPoint;

    Vec3_Subtract(&toPoint, point, &sphere->center);
    return Vec3_Dot(&toPoint, &toPoint) <= sphere->radius * sphere->radius;
}

/* Is a point in a cylinder, or on it? */
int Geom_IsInCylinder(const sVec3 *point, const sCylinder *cylinder) {
    sVec3 toPoint;
    f32 x;
    // RULE-EXCEPTION: R30, along the third row, and then along the second: one register, in the prototype too
    f32 part;

    Vec3_Subtract(&toPoint, point, &cylinder->center);
    part = Vec3_Dot(&toPoint, &cylinder->rot.rows[2]);
    if (part < 0.0f || part > cylinder->length) {
        return FALSE;
    }
    x = Vec3_Dot(&toPoint, &cylinder->rot.rows[0]);
    part = Vec3_Dot(&toPoint, &cylinder->rot.rows[1]);
    return x * x + part * part <= cylinder->radius * cylinder->radius;
}

/* Two triangles of the plane touch if two edges cross, or if one is in the other. */
int Geom_DoTrianglesTouch2(const sTriangle2 *a, const sTriangle2 *b) {
    sVec2 way;
    sVec2 edges[TRIANGLE_POINTS];
    sVec2 between;
    u32 i;
    u32 j;
    u32 k;
    u32 l;

    j = TRIANGLE_POINTS - 1;
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        Vec2_Subtract(&edges[i], &b->points[j], &b->points[i]);
        j = i;
    }
    l = TRIANGLE_POINTS - 1;
    for (k = 0; k < TRIANGLE_POINTS; k++) {
        Vec2_Subtract(&way, &a->points[k], &a->points[l]);
        j = TRIANGLE_POINTS - 1;
        for (i = 0; i < TRIANGLE_POINTS; i++) {
            Vec2_Subtract(&between, &a->points[l], &b->points[j]);
            if (Geom_DoWaysCross(&way, &edges[i], &between)) {
                return TRUE;
            }
            j = i;
        }
        l = k;
    }
    if (Geom_IsInTriangle2(&a->points[0], b)) {
        return TRUE;
    }
    if (Geom_IsInTriangle2(&b->points[0], a)) {
        return TRUE;
    }
    return FALSE;
}

/* Each triangle has to cross the plane of the other, and the two pieces of the line of both planes have to
   meet. Two triangles on the same plane are tested there. */
int Geom_DoTrianglesTouch(const sTriangle *a, const sTriangle *b) {
    f32 sidesA[TRIANGLE_POINTS];
    f32 sidesB[TRIANGLE_POINTS];
    f32 along[TRIANGLE_POINTS];
    sVec3 line;                             // the way of the line of the two planes, without its signs
    f32 lowA;
    f32 highA;
    f32 lowB;
    f32 highB;
    f32 sideA01;
    f32 sideA02;
    f32 sideB01;
    f32 sideB02;
    int axis;                               // the longest of `line`: 0 for x, 1 for y, 2 for z
    u32 i;

    for (i = 0; i < TRIANGLE_POINTS; i++) {
        sidesA[i] = Vec3_Dot(&b->normal, &a->points[i]) + b->distance;
        if (Float_Abs(sidesA[i]) <= GEOM_EPSILON) {
            sidesA[i] = 0.0f;
        }
    }
    sideA01 = sidesA[0] * sidesA[1];
    sideA02 = sidesA[0] * sidesA[2];
    if (sideA01 > 0.0f && sideA02 > 0.0f) {
        return FALSE;
    }
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        sidesB[i] = Vec3_Dot(&a->normal, &b->points[i]) + a->distance;
        if (Float_Abs(sidesB[i]) <= GEOM_EPSILON) {
            sidesB[i] = 0.0f;
        }
    }
    sideB01 = sidesB[0] * sidesB[1];
    sideB02 = sidesB[0] * sidesB[2];
    if (sideB01 > 0.0f && sideB02 > 0.0f) {
        return FALSE;
    }
    if (Vec3_Dot((sVec3 *)sidesA, (sVec3 *)sidesA) <= GEOM_EPSILON) {
        sTriangle2 flatA;
        sTriangle2 flatB;
        int u;
        int v;

        Geom_ChooseAxes(&a->normal, &u, &v);
        Geom_FlattenTriangle(flatA.points, a->points, u, v);
        Geom_FlattenTriangle(flatB.points, b->points, u, v);
        return Geom_DoTrianglesTouch2(&flatA, &flatB);
    }
    Vec3_Cross(&line, &a->normal, &b->normal);
    line.x = Float_Abs(line.x);
    line.y = Float_Abs(line.y);
    line.z = Float_Abs(line.z);
    if (line.x > line.y) {
        if (line.x > line.z) {
            axis = 0;
        } else {
            axis = 2;
        }
    } else {
        if (line.y > line.z) {
            axis = 1;
        } else {
            axis = 2;
        }
    }
    along[0] = (&a->points[0].x)[axis];
    along[1] = (&a->points[1].x)[axis];
    along[2] = (&a->points[2].x)[axis];
    Geom_GetCutRange(&lowA, &highA, along, sidesA, sideA01, sideA02);
    along[0] = (&b->points[0].x)[axis];
    along[1] = (&b->points[1].x)[axis];
    along[2] = (&b->points[2].x)[axis];
    Geom_GetCutRange(&lowB, &highB, along, sidesB, sideB01, sideB02);
    return lowA <= highB && highA >= lowB;
}

/* A triangle and a quad of the plane touch if two edges cross, or if one is in the other. */
int Geom_DoTriangleQuadTouch2(const sTriangle2 *triangle, const sQuad2 *quad) {
    sVec2 way;
    sVec2 edges[TRIANGLE_POINTS];
    sVec2 between;
    u32 i;
    u32 j;
    u32 k;
    u32 l;

    j = TRIANGLE_POINTS - 1;
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        Vec2_Subtract(&edges[i], &triangle->points[j], &triangle->points[i]);
        j = i;
    }
    l = QUAD_POINTS - 1;
    for (k = 0; k < QUAD_POINTS; k++) {
        Vec2_Subtract(&way, &quad->points[k], &quad->points[l]);
        j = TRIANGLE_POINTS - 1;
        for (i = 0; i < TRIANGLE_POINTS; i++) {
            Vec2_Subtract(&between, &quad->points[l], &triangle->points[j]);
            if (Geom_DoWaysCross(&way, &edges[i], &between)) {
                return TRUE;
            }
            j = i;
        }
        l = k;
    }
    if (Geom_IsInTriangle2(&quad->points[0], triangle)) {
        return TRUE;
    }
    if (Geom_IsInQuad2(&triangle->points[0], quad)) {
        return TRUE;
    }
    return FALSE;
}

/* Cuts the triangle with the plane of the quad, and tests the segment that it leaves there. `cut` goes from
   where one of its edges crosses the plane to where another does. */
int Geom_DoTriangleQuadTouch(const sTriangle *triangle, const sQuad *quad) {
    f32 sidesA[TRIANGLE_POINTS];
    f32 sidesB[QUAD_POINTS];
    sSegment cut;
    sVec3 way;
    sTriangle2 flatTriangle;
    sSegment2 flatCut;
    sQuad2 flatQuad;
    f32 sideA01;
    f32 sideA02;
    f32 sideB01;
    f32 sideB02;
    f32 sideB03;
    int u;
    int v;
    u32 i;

    for (i = 0; i < TRIANGLE_POINTS; i++) {
        sidesA[i] = Vec3_Dot(&quad->normal, &triangle->points[i]) + quad->distance;
        if (Float_Abs(sidesA[i]) <= GEOM_EPSILON) {
            sidesA[i] = 0.0f;
        }
    }
    sideA01 = sidesA[0] * sidesA[1];
    sideA02 = sidesA[0] * sidesA[2];
    if (sideA01 > 0.0f && sideA02 > 0.0f) {
        return FALSE;
    }
    for (i = 0; i < QUAD_POINTS; i++) {
        sidesB[i] = Vec3_Dot(&triangle->normal, &quad->points[i]) + triangle->distance;
        if (Float_Abs(sidesB[i]) <= GEOM_EPSILON) {
            sidesB[i] = 0.0f;
        }
    }
    sideB01 = sidesB[0] * sidesB[1];
    sideB02 = sidesB[0] * sidesB[2];
    sideB03 = sidesB[0] * sidesB[3];
    if (sideB01 > 0.0f && sideB02 > 0.0f && sideB03 > 0.0f) {
        return FALSE;
    }
    if (Vec3_Dot((sVec3 *)sidesA, (sVec3 *)sidesA) <= GEOM_EPSILON) {
        Geom_ChooseAxes(&triangle->normal, &u, &v);
        Geom_FlattenTriangle(flatTriangle.points, triangle->points, u, v);
        Geom_FlattenQuad(flatQuad.points, quad->points, u, v);
        return Geom_DoTriangleQuadTouch2(&flatTriangle, &flatQuad);
    }
    // Two edges cross the plane: those of the point that is alone on its side, or that is off the plane when
    // the other two are on it. `way` goes from the other end of the edge to where it crosses
    if (sideA01 > 0.0f) {
        Vec3_Subtract(&way, &triangle->points[2], &triangle->points[0]);
        Vec3_ScaleBy(&way, sidesA[0] / (sidesA[0] - sidesA[2]));
        Vec3_Add(&cut.from, &triangle->points[0], &way);
        Vec3_Subtract(&way, &triangle->points[2], &triangle->points[1]);
        Vec3_ScaleBy(&way, sidesA[1] / (sidesA[1] - sidesA[2]));
        Vec3_Add(&cut.to, &triangle->points[1], &way);
    } else if (sideA02 > 0.0f) {
        Vec3_Subtract(&way, &triangle->points[1], &triangle->points[0]);
        Vec3_ScaleBy(&way, sidesA[0] / (sidesA[0] - sidesA[1]));
        Vec3_Add(&cut.from, &triangle->points[0], &way);
        Vec3_Subtract(&way, &triangle->points[1], &triangle->points[2]);
        Vec3_ScaleBy(&way, sidesA[2] / (sidesA[2] - sidesA[1]));
        Vec3_Add(&cut.to, &triangle->points[2], &way);
    } else if (sidesA[1] * sidesA[2] > 0.0f || sidesA[0] != 0.0f) {
        Vec3_Subtract(&way, &triangle->points[0], &triangle->points[1]);
        Vec3_ScaleBy(&way, sidesA[1] / (sidesA[1] - sidesA[0]));
        Vec3_Add(&cut.from, &triangle->points[1], &way);
        Vec3_Subtract(&way, &triangle->points[0], &triangle->points[2]);
        Vec3_ScaleBy(&way, sidesA[2] / (sidesA[2] - sidesA[0]));
        Vec3_Add(&cut.to, &triangle->points[2], &way);
    } else if (sidesA[1] != 0.0f) {
        Vec3_Subtract(&way, &triangle->points[1], &triangle->points[0]);
        Vec3_ScaleBy(&way, sidesA[0] / (sidesA[0] - sidesA[1]));
        Vec3_Add(&cut.from, &triangle->points[0], &way);
        Vec3_Subtract(&way, &triangle->points[1], &triangle->points[2]);
        Vec3_ScaleBy(&way, sidesA[2] / (sidesA[2] - sidesA[1]));
        Vec3_Add(&cut.to, &triangle->points[2], &way);
    } else if (sidesA[2] != 0.0f) {
        Vec3_Subtract(&way, &triangle->points[2], &triangle->points[0]);
        Vec3_ScaleBy(&way, sidesA[0] / (sidesA[0] - sidesA[2]));
        Vec3_Add(&cut.from, &triangle->points[0], &way);
        Vec3_Subtract(&way, &triangle->points[2], &triangle->points[1]);
        Vec3_ScaleBy(&way, sidesA[1] / (sidesA[1] - sidesA[2]));
        Vec3_Add(&cut.to, &triangle->points[1], &way);
    }
    Geom_ChooseAxes(&quad->normal, &u, &v);
    Geom_FlattenQuad(flatQuad.points, quad->points, u, v);
    flatCut.from.x = (&cut.from.x)[u];
    flatCut.from.y = (&cut.from.x)[v];
    flatCut.to.x = (&cut.to.x)[u];
    flatCut.to.y = (&cut.to.x)[v];
    return Geom_DoSegmentQuadTouch2(&flatCut, &flatQuad);
}

/* Looks for a line along which the two are apart: the normal, the axes of the box, and the 9 at a right
   angle to an edge and to an axis. */
int Geom_DoTriangleBoxTouch(const sTriangle *triangle, const sBox *box) {
    sVec3 axis;
    sMat33 axes = { { {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f} } };
    f32 low;
    f32 high;
    f32 boxLow;
    f32 boxHigh;
    f32 middle;
    f32 reach;
    u32 i;
    u32 j;

    high = low = Vec3_Dot(&triangle->normal, &triangle->points[0]);
    Box_GetRange(box, &triangle->normal, &boxLow, &boxHigh);
    if (boxHigh < low || boxLow > high) {
        return FALSE;
    }
    for (i = 0; i < 3; i++) {
        Triangle_GetRangeOfMember(triangle, i, &low, &high);
        reach = (&box->half.x)[i];
        middle = (&box->center.x)[i];
        boxLow = middle - reach;
        boxHigh = middle + reach;
        if (boxHigh < low || boxLow > high) {
            return FALSE;
        }
    }
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        for (j = 0; j < 3; j++) {
            Vec3_Cross(&axis, &triangle->edges[i], &axes.rows[j]);
            Triangle_GetRange(triangle, &axis, &low, &high);
            Box_GetRange(box, &axis, &boxLow, &boxHigh);
            if (boxHigh < low || boxLow > high) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* Looks for a line along which the two are apart: the normal, the axes of the box, and the 9 at a right
   angle to an edge and to an axis. */
int Geom_DoTriangleTurnedBoxTouch(const sTriangle *triangle, const sTurnedBox *box) {
    sVec3 axis;
    f32 low;
    f32 high;
    f32 boxLow;
    f32 boxHigh;
    f32 middle;
    f32 reach;
    u32 i;
    u32 j;

    high = low = Vec3_Dot(&triangle->normal, &triangle->points[0]);
    TurnedBox_GetRange(box, &triangle->normal, &boxLow, &boxHigh);
    if (boxHigh < low || boxLow > high) {
        return FALSE;
    }
    for (i = 0; i < 3; i++) {
        Triangle_GetRange(triangle, &box->rot.rows[i], &low, &high);
        middle = Vec3_Dot(&box->rot.rows[i], &box->center);
        reach = (&box->half.x)[i];
        boxLow = middle - reach;
        boxHigh = middle + reach;
        if (boxHigh < low || boxLow > high) {
            return FALSE;
        }
    }
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        for (j = 0; j < 3; j++) {
            Vec3_Cross(&axis, &triangle->edges[i], &box->rot.rows[j]);
            Triangle_GetRange(triangle, &axis, &low, &high);
            TurnedBox_GetRange(box, &axis, &boxLow, &boxHigh);
            if (boxHigh < low || boxLow > high) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* The sphere has to reach the plane of the triangle, and its center has to be near a corner, near an edge, or
   over the triangle. */
int Geom_DoTriangleSphereTouch(const sTriangle *triangle, const sSphere *sphere) {
    sVec3 toCenter[TRIANGLE_POINTS];
    f32 distances[TRIANGLE_POINTS];         // squared
    f32 radiusSquared = sphere->radius * sphere->radius;
    f32 along = Vec3_Dot(&triangle->normal, &sphere->center) + triangle->distance;
    u32 i;

    if (along * along > radiusSquared) {
        return FALSE;
    }
    for (i = 0; i < TRIANGLE_POINTS; i++) {
        Vec3_Subtract(&toCenter[i], &sphere->center, &triangle->points[i]);
        distances[i] = Vec3_Dot(&toCenter[i], &toCenter[i]);
        if (distances[i] <= radiusSquared) {
            return TRUE;
        }
    }
    along = Vec3_Dot(&toCenter[0], &triangle->edges[0]);
    if (along > 0.0f && along <= triangle->edgeLengths[0] && distances[0] - along * along <= radiusSquared) {
        return TRUE;
    }
    along = Vec3_Dot(&toCenter[0], &triangle->edges[1]);
    if (along > 0.0f && along <= triangle->edgeLengths[1] && distances[0] - along * along <= radiusSquared) {
        return TRUE;
    }
    along = Vec3_Dot(&toCenter[1], &triangle->edges[2]);
    if (along > 0.0f && along <= triangle->edgeLengths[2] && distances[1] - along * along <= radiusSquared) {
        return TRUE;
    }
    if (Geom_IsOverTriangle(&sphere->center, triangle)) {
        return TRUE;
    }
    return FALSE;
}

/* Looks for a line along which the two are apart: the normal, the axes of the box, and the 12 at a right
   angle to an edge and to an axis. */
int Geom_DoQuadBoxTouch(const sQuad *quad, const sBox *box) {
    sVec3 axis;
    sMat33 axes = { { {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f} } };
    f32 low;
    f32 high;
    f32 boxLow;
    f32 boxHigh;
    f32 middle;
    f32 reach;
    u32 i;
    u32 j;

    high = low = Vec3_Dot(&quad->normal, &quad->points[0]);
    Box_GetRange(box, &quad->normal, &boxLow, &boxHigh);
    if (boxHigh < low || boxLow > high) {
        return FALSE;
    }
    for (i = 0; i < 3; i++) {
        Quad_GetRangeOfMember(quad, i, &low, &high);
        reach = (&box->half.x)[i];
        middle = (&box->center.x)[i];
        boxLow = middle - reach;
        boxHigh = middle + reach;
        if (boxHigh < low || boxLow > high) {
            return FALSE;
        }
    }
    for (i = 0; i < QUAD_POINTS; i++) {
        for (j = 0; j < 3; j++) {
            Vec3_Cross(&axis, &quad->edges[i], &axes.rows[j]);
            Quad_GetRange(quad, &axis, &low, &high);
            Box_GetRange(box, &axis, &boxLow, &boxHigh);
            if (boxHigh < low || boxLow > high) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* Looks for a line along which the two are apart: the normal, the axes of the box, and the 12 at a right
   angle to an edge and to an axis. */
int Geom_DoQuadTurnedBoxTouch(const sQuad *quad, const sTurnedBox *box) {
    sVec3 axis;
    f32 low;
    f32 high;
    f32 boxLow;
    f32 boxHigh;
    f32 middle;
    f32 reach;
    u32 i;
    u32 j;

    high = low = Vec3_Dot(&quad->normal, &quad->points[0]);
    TurnedBox_GetRange(box, &quad->normal, &boxLow, &boxHigh);
    if (boxHigh < low || boxLow > high) {
        return FALSE;
    }
    for (i = 0; i < 3; i++) {
        Quad_GetRange(quad, &box->rot.rows[i], &low, &high);
        middle = Vec3_Dot(&box->rot.rows[i], &box->center);
        reach = (&box->half.x)[i];
        boxLow = middle - reach;
        boxHigh = middle + reach;
        if (boxHigh < low || boxLow > high) {
            return FALSE;
        }
    }
    for (i = 0; i < QUAD_POINTS; i++) {
        for (j = 0; j < 3; j++) {
            Vec3_Cross(&axis, &quad->edges[i], &box->rot.rows[j]);
            Quad_GetRange(quad, &axis, &low, &high);
            TurnedBox_GetRange(box, &axis, &boxLow, &boxHigh);
            if (boxHigh < low || boxLow > high) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* The sphere has to reach the plane of the quad, and its center has to be near a corner, near an edge, or
   over the quad. */
int Geom_DoQuadSphereTouch(const sQuad *quad, const sSphere *sphere) {
    sVec3 toCenter[QUAD_POINTS];
    f32 distances[QUAD_POINTS];             // squared
    f32 radiusSquared = sphere->radius * sphere->radius;
    f32 along = Vec3_Dot(&quad->normal, &sphere->center) + quad->distance;
    u32 i;

    if (along * along > radiusSquared) {
        return FALSE;
    }
    for (i = 0; i < QUAD_POINTS; i++) {
        Vec3_Subtract(&toCenter[i], &sphere->center, &quad->points[i]);
        distances[i] = Vec3_Dot(&toCenter[i], &toCenter[i]);
        if (distances[i] <= radiusSquared) {
            return TRUE;
        }
    }
    along = Vec3_Dot(&toCenter[0], &quad->edges[0]);
    if (along > 0.0f && along <= quad->edgeLengths[0] && distances[0] - along * along <= radiusSquared) {
        return TRUE;
    }
    along = Vec3_Dot(&toCenter[0], &quad->edges[3]);
    if (along > 0.0f && along <= quad->edgeLengths[3] && distances[0] - along * along <= radiusSquared) {
        return TRUE;
    }
    along = Vec3_Dot(&toCenter[1], &quad->edges[1]);
    if (along > 0.0f && along <= quad->edgeLengths[1] && distances[1] - along * along <= radiusSquared) {
        return TRUE;
    }
    along = Vec3_Dot(&toCenter[2], &quad->edges[2]);
    if (along > 0.0f && along <= quad->edgeLengths[2] && distances[2] - along * along <= radiusSquared) {
        return TRUE;
    }
    if (Geom_IsOverQuad(&sphere->center, quad)) {
        return TRUE;
    }
    return FALSE;
}

/* Do two boxes overlap? If only their faces touch, they do not. */
int Geom_DoBoxesTouch(const sBox *a, const sBox *b) {
    if (Float_Abs(a->center.x - b->center.x) >= a->half.x + b->half.x) {
        return FALSE;
    }
    if (Float_Abs(a->center.y - b->center.y) >= a->half.y + b->half.y) {
        return FALSE;
    }
    if (Float_Abs(a->center.z - b->center.z) >= a->half.z + b->half.z) {
        return FALSE;
    }
    return TRUE;
}

/* Looks for a line along which the two are apart: the axes of the first box, those of the turned one, and
   the 9 at a right angle to one of each. `size` is the rotation of the turned box, without the signs. */
int Geom_DoBoxTurnedBoxTouch(const sBox *box, const sTurnedBox *turnedBox) {
    sVec3 way;
    sMat33 size;

    Vec3_Subtract(&way, &turnedBox->center, &box->center);
    size.m[0][0] = Float_Abs(turnedBox->rot.m[0][0]);
    size.m[0][1] = Float_Abs(turnedBox->rot.m[0][1]);
    size.m[0][2] = Float_Abs(turnedBox->rot.m[0][2]);
    size.m[1][0] = Float_Abs(turnedBox->rot.m[1][0]);
    size.m[1][1] = Float_Abs(turnedBox->rot.m[1][1]);
    size.m[1][2] = Float_Abs(turnedBox->rot.m[1][2]);
    size.m[2][0] = Float_Abs(turnedBox->rot.m[2][0]);
    size.m[2][1] = Float_Abs(turnedBox->rot.m[2][1]);
    size.m[2][2] = Float_Abs(turnedBox->rot.m[2][2]);
    if (Float_Abs(way.x)
        > box->half.x + turnedBox->half.x * size.m[0][0]
          + turnedBox->half.y * size.m[1][0] + turnedBox->half.z * size.m[2][0]) {
        return FALSE;
    }
    if (Float_Abs(way.y)
        > box->half.y + turnedBox->half.x * size.m[0][1]
          + turnedBox->half.y * size.m[1][1] + turnedBox->half.z * size.m[2][1]) {
        return FALSE;
    }
    if (Float_Abs(way.z)
        > box->half.z + turnedBox->half.x * size.m[0][2]
          + turnedBox->half.y * size.m[1][2] + turnedBox->half.z * size.m[2][2]) {
        return FALSE;
    }
    if (Float_Abs(way.x * turnedBox->rot.m[0][0] + way.y * turnedBox->rot.m[0][1]
                  + way.z * turnedBox->rot.m[0][2])
        > turnedBox->half.x + box->half.x * size.m[0][0]
          + box->half.y * size.m[0][1] + box->half.z * size.m[0][2]) {
        return FALSE;
    }
    if (Float_Abs(way.x * turnedBox->rot.m[1][0] + way.y * turnedBox->rot.m[1][1]
                  + way.z * turnedBox->rot.m[1][2])
        > turnedBox->half.y + box->half.x * size.m[1][0]
          + box->half.y * size.m[1][1] + box->half.z * size.m[1][2]) {
        return FALSE;
    }
    if (Float_Abs(way.x * turnedBox->rot.m[2][0] + way.y * turnedBox->rot.m[2][1]
                  + way.z * turnedBox->rot.m[2][2])
        > turnedBox->half.z + box->half.x * size.m[2][0]
          + box->half.y * size.m[2][1] + box->half.z * size.m[2][2]) {
        return FALSE;
    }
    if (Float_Abs(way.z * turnedBox->rot.m[0][1] - way.y * turnedBox->rot.m[0][2])
        > box->half.y * size.m[0][2] + box->half.z * size.m[0][1]
          + turnedBox->half.y * size.m[2][0] + turnedBox->half.z * size.m[1][0]) {
        return FALSE;
    }
    if (Float_Abs(way.z * turnedBox->rot.m[1][1] - way.y * turnedBox->rot.m[1][2])
        > box->half.y * size.m[1][2] + box->half.z * size.m[1][1]
          + turnedBox->half.x * size.m[2][0] + turnedBox->half.z * size.m[0][0]) {
        return FALSE;
    }
    if (Float_Abs(way.z * turnedBox->rot.m[2][1] - way.y * turnedBox->rot.m[2][2])
        > box->half.y * size.m[2][2] + box->half.z * size.m[2][1]
          + turnedBox->half.x * size.m[1][0] + turnedBox->half.y * size.m[0][0]) {
        return FALSE;
    }
    if (Float_Abs(way.x * turnedBox->rot.m[0][2] - way.z * turnedBox->rot.m[0][0])
        > box->half.x * size.m[0][2] + box->half.z * size.m[0][0]
          + turnedBox->half.y * size.m[2][1] + turnedBox->half.z * size.m[1][1]) {
        return FALSE;
    }
    if (Float_Abs(way.x * turnedBox->rot.m[1][2] - way.z * turnedBox->rot.m[1][0])
        > box->half.x * size.m[1][2] + box->half.z * size.m[1][0]
          + turnedBox->half.x * size.m[2][1] + turnedBox->half.z * size.m[0][1]) {
        return FALSE;
    }
    if (Float_Abs(way.x * turnedBox->rot.m[2][2] - way.z * turnedBox->rot.m[2][0])
        > box->half.x * size.m[2][2] + box->half.z * size.m[2][0]
          + turnedBox->half.x * size.m[1][1] + turnedBox->half.y * size.m[0][1]) {
        return FALSE;
    }
    if (Float_Abs(way.y * turnedBox->rot.m[0][0] - way.x * turnedBox->rot.m[0][1])
        > box->half.x * size.m[0][1] + box->half.y * size.m[0][0]
          + turnedBox->half.y * size.m[2][2] + turnedBox->half.z * size.m[1][2]) {
        return FALSE;
    }
    if (Float_Abs(way.y * turnedBox->rot.m[1][0] - way.x * turnedBox->rot.m[1][1])
        > box->half.x * size.m[1][1] + box->half.y * size.m[1][0]
          + turnedBox->half.x * size.m[2][2] + turnedBox->half.z * size.m[0][2]) {
        return FALSE;
    }
    if (Float_Abs(way.y * turnedBox->rot.m[2][0] - way.x * turnedBox->rot.m[2][1])
        > box->half.x * size.m[2][1] + box->half.y * size.m[2][0]
          + turnedBox->half.x * size.m[1][2] + turnedBox->half.y * size.m[0][2]) {
        return FALSE;
    }
    return TRUE;
}

/* Is the center of the sphere in the box, or no farther from it than the radius? */
int Geom_DoBoxSphereTouch(const sBox *box, const sSphere *sphere) {
    u32 i;
    f32 distance = 0.0f;
    f32 along;
    f32 low;
    f32 high;
    f32 outside;
    sVec3 way;

    way.x = sphere->center.x - box->center.x;
    way.y = sphere->center.y - box->center.y;
    way.z = sphere->center.z - box->center.z;
    for (i = 0; i < 3; i++) {
        high = (&box->half.x)[i];
        low = -high;
        along = (&way.x)[i];
        if (along < low) {
            outside = along - low;
            distance += outside * outside;
        } else if (along > high) {
            outside = along - high;
            distance += outside * outside;
        }
    }
    return distance <= sphere->radius * sphere->radius;
}

/* Puts the second box in the space of the first, and then looks for a line along which the two are apart: the
   axes of the first, those of the second, and the 9 at a right angle to one of each. `size` is the rotation
   of the second there, without the signs. */
int Geom_DoTurnedBoxesTouch(const sTurnedBox *a, const sTurnedBox *b) {
    sTurnedBox relative;
    sVec3 way;
    sMat33 size;

    relative.half = b->half;
    Mat33_MulTransposed(&relative.rot, &b->rot, &a->rot);
    Vec3_Subtract(&way, &b->center, &a->center);
    relative.center.x = Vec3_Dot(&way, &a->rot.rows[0]);
    relative.center.y = Vec3_Dot(&way, &a->rot.rows[1]);
    relative.center.z = Vec3_Dot(&way, &a->rot.rows[2]);
    size.m[0][0] = Float_Abs(relative.rot.m[0][0]);
    size.m[0][1] = Float_Abs(relative.rot.m[0][1]);
    size.m[0][2] = Float_Abs(relative.rot.m[0][2]);
    size.m[1][0] = Float_Abs(relative.rot.m[1][0]);
    size.m[1][1] = Float_Abs(relative.rot.m[1][1]);
    size.m[1][2] = Float_Abs(relative.rot.m[1][2]);
    size.m[2][0] = Float_Abs(relative.rot.m[2][0]);
    size.m[2][1] = Float_Abs(relative.rot.m[2][1]);
    size.m[2][2] = Float_Abs(relative.rot.m[2][2]);
    if (Float_Abs(relative.center.x)
        > a->half.x + relative.half.x * size.m[0][0]
          + relative.half.y * size.m[1][0] + relative.half.z * size.m[2][0]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.y)
        > a->half.y + relative.half.x * size.m[0][1]
          + relative.half.y * size.m[1][1] + relative.half.z * size.m[2][1]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.z)
        > a->half.z + relative.half.x * size.m[0][2]
          + relative.half.y * size.m[1][2] + relative.half.z * size.m[2][2]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.x * relative.rot.m[0][0] + relative.center.y * relative.rot.m[0][1]
                  + relative.center.z * relative.rot.m[0][2])
        > relative.half.x + a->half.x * size.m[0][0]
          + a->half.y * size.m[0][1] + a->half.z * size.m[0][2]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.x * relative.rot.m[1][0] + relative.center.y * relative.rot.m[1][1]
                  + relative.center.z * relative.rot.m[1][2])
        > relative.half.y + a->half.x * size.m[1][0]
          + a->half.y * size.m[1][1] + a->half.z * size.m[1][2]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.x * relative.rot.m[2][0] + relative.center.y * relative.rot.m[2][1]
                  + relative.center.z * relative.rot.m[2][2])
        > relative.half.z + a->half.x * size.m[2][0]
          + a->half.y * size.m[2][1] + a->half.z * size.m[2][2]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.z * relative.rot.m[0][1] - relative.center.y * relative.rot.m[0][2])
        > a->half.y * size.m[0][2] + a->half.z * size.m[0][1]
          + relative.half.y * size.m[2][0] + relative.half.z * size.m[1][0]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.z * relative.rot.m[1][1] - relative.center.y * relative.rot.m[1][2])
        > a->half.y * size.m[1][2] + a->half.z * size.m[1][1]
          + relative.half.x * size.m[2][0] + relative.half.z * size.m[0][0]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.z * relative.rot.m[2][1] - relative.center.y * relative.rot.m[2][2])
        > a->half.y * size.m[2][2] + a->half.z * size.m[2][1]
          + relative.half.x * size.m[1][0] + relative.half.y * size.m[0][0]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.x * relative.rot.m[0][2] - relative.center.z * relative.rot.m[0][0])
        > a->half.x * size.m[0][2] + a->half.z * size.m[0][0]
          + relative.half.y * size.m[2][1] + relative.half.z * size.m[1][1]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.x * relative.rot.m[1][2] - relative.center.z * relative.rot.m[1][0])
        > a->half.x * size.m[1][2] + a->half.z * size.m[1][0]
          + relative.half.x * size.m[2][1] + relative.half.z * size.m[0][1]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.x * relative.rot.m[2][2] - relative.center.z * relative.rot.m[2][0])
        > a->half.x * size.m[2][2] + a->half.z * size.m[2][0]
          + relative.half.x * size.m[1][1] + relative.half.y * size.m[0][1]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.y * relative.rot.m[0][0] - relative.center.x * relative.rot.m[0][1])
        > a->half.x * size.m[0][1] + a->half.y * size.m[0][0]
          + relative.half.y * size.m[2][2] + relative.half.z * size.m[1][2]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.y * relative.rot.m[1][0] - relative.center.x * relative.rot.m[1][1])
        > a->half.x * size.m[1][1] + a->half.y * size.m[1][0]
          + relative.half.x * size.m[2][2] + relative.half.z * size.m[0][2]) {
        return FALSE;
    }
    if (Float_Abs(relative.center.y * relative.rot.m[2][0] - relative.center.x * relative.rot.m[2][1])
        > a->half.x * size.m[2][1] + a->half.y * size.m[2][0]
          + relative.half.x * size.m[1][2] + relative.half.y * size.m[0][2]) {
        return FALSE;
    }
    return TRUE;
}

/* Is the center of the sphere in the turned box, or no farther from it than the radius? */
int Geom_DoTurnedBoxSphereTouch(const sTurnedBox *box, const sSphere *sphere) {
    u32 i;
    f32 distance = 0.0f;
    f32 along;
    f32 low;
    f32 high;
    f32 outside;
    sVec3 wayOfWorld;
    sVec3 way;

    wayOfWorld.x = sphere->center.x - box->center.x;
    wayOfWorld.y = sphere->center.y - box->center.y;
    wayOfWorld.z = sphere->center.z - box->center.z;
    Vec3_MulMatTransposed(&way, &wayOfWorld, &box->rot);
    for (i = 0; i < 3; i++) {
        high = (&box->half.x)[i];
        low = -high;
        along = (&way.x)[i];
        if (along < low) {
            outside = along - low;
            distance += outside * outside;
        } else if (along > high) {
            outside = along - high;
            distance += outside * outside;
        }
    }
    return distance <= sphere->radius * sphere->radius;
}

/* How far along each of two lines are they the nearest to each other? FALSE if they are parallel. A
   distance is in lengths of its way. */
int Geom_FindNearestOfRays(const sRay *a, const sRay *b, f32 *distanceA, f32 *distanceB) {
    sVec3 turned;
    sVec3 normal;
    sVec3 way;
    f32 lengthSquared;
    f32 scale;

    Vec3_Cross(&normal, &a->way, &b->way);
    lengthSquared = Vec3_Dot(&normal, &normal);
    if (lengthSquared <= GEOM_EPSILON) {
        return FALSE;
    }
    Vec3_Subtract(&way, &b->from, &a->from);
    scale = 1.0f / lengthSquared;
    Vec3_Cross(&turned, &way, &b->way);
    *distanceA = Vec3_Dot(&turned, &normal) * scale;
    Vec3_Cross(&turned, &way, &a->way);
    *distanceB = Vec3_Dot(&turned, &normal) * scale;
    return TRUE;
}

/* How far along the ray does it enter the box? FALSE if it misses. If it starts inside, this was meant to be
   how far it leaves the box, but it is FLT_MIN, next to nothing: see the bug at the end. */
int Geom_CastAtBox(const sRay *ray, const sBox *box, f32 *distance) {
    f32 first = FLT_MIN;
    f32 last = FLT_MAX;
    f32 along;
    f32 way;
    const f32 *ways;
    const f32 *centers;
    const f32 *halves;
    sVec3 toCenter;
    u32 i;

    Vec3_Subtract(&toCenter, &box->center, &ray->from);
    ways = &ray->way.x;
    centers = &toCenter.x;
    halves = &box->half.x;
    for (i = 0; i < 3; i++, ways++, centers++, halves++) {
        along = *centers;
        way = *ways;
        if (Float_Abs(way) > FLT_EPSILON) {
            f32 in;
            f32 out;

            way = 1.0f / way;               // its inverse, from here on
            out = (along + *halves) * way;
            in = (along - *halves) * way;
            if (in < out) {
                if (in > first) {
                    first = in;
                }
                if (out < last) {
                    last = out;
                }
            } else {                        // it goes the other way: `out` is where it enters
                if (out > first) {
                    first = out;
                }
                if (in < last) {
                    last = in;
                }
            }
            if (first > last || last < 0.0f) {
                return FALSE;
            }
        } else {
            if (-along - *halves > 0.0f || -along + *halves < 0.0f) {
                return FALSE;
            }
        }
    }
    // BUG: always true, as `first` starts at FLT_MIN, which is above 0. -FLT_MAX was probably meant
    if (first > 0.0f) {
        *distance = first;
    } else {
        *distance = last;
    }
    return TRUE;
}

/* How far along the ray does it enter the turned box? FALSE if it misses. If it starts inside, this was meant
   to be how far it leaves the box, but it is FLT_MIN, next to nothing: see the bug at the end. */
int Geom_CastAtTurnedBox(const sRay *ray, const sTurnedBox *box, f32 *distance) {
    f32 first = FLT_MIN;
    f32 last = FLT_MAX;
    f32 along;
    f32 way;
    sVec3 toCenter;
    u32 i;

    Vec3_Subtract(&toCenter, &box->center, &ray->from);
    for (i = 0; i < 3; i++) {
        along = Vec3_Dot(&box->rot.rows[i], &toCenter);
        way = Vec3_Dot(&box->rot.rows[i], &ray->way);
        if (Float_Abs(way) > FLT_EPSILON) {
            f32 in;
            f32 out;

            way = 1.0f / way;               // its inverse, from here on
            out = (along + (&box->half.x)[i]) * way;
            in = (along - (&box->half.x)[i]) * way;
            if (in < out) {
                if (in > first) {
                    first = in;
                }
                if (out < last) {
                    last = out;
                }
            } else {                        // it goes the other way: `out` is where it enters
                if (out > first) {
                    first = out;
                }
                if (in < last) {
                    last = in;
                }
            }
            if (first > last || last < 0.0f) {
                return FALSE;
            }
        } else {
            if (-along - (&box->half.x)[i] > 0.0f || -along + (&box->half.x)[i] < 0.0f) {
                return FALSE;
            }
        }
    }
    // BUG: always true, as `first` starts at FLT_MIN, which is above 0. -FLT_MAX was probably meant
    if (first > 0.0f) {
        *distance = first;
    } else {
        *distance = last;
    }
    return TRUE;
}

/* How far along the ray is the triangle? A distance below 0 counts too. */
int Geom_CastAtTriangle(const sRay *ray, const sTriangle *triangle, f32 *distance) {
    sVec3 point;
    f32 along = -(triangle->distance + Vec3_Dot(&triangle->normal, &ray->from))
                / Vec3_Dot(&triangle->normal, &ray->way);

    point.x = ray->from.x + along * ray->way.x;
    point.y = ray->from.y + along * ray->way.y;
    point.z = ray->from.z + along * ray->way.z;
    if (Geom_IsOverTriangle(&point, triangle)) {
        *distance = along;
        return TRUE;
    }
    return FALSE;
}

/* How far along the ray is the quad? A distance below 0 counts too. */
int Geom_CastAtQuad(const sRay *ray, const sQuad *quad, f32 *distance) {
    sVec3 point;
    f32 along = -(quad->distance + Vec3_Dot(&quad->normal, &ray->from)) / Vec3_Dot(&quad->normal, &ray->way);

    point.x = ray->from.x + along * ray->way.x;
    point.y = ray->from.y + along * ray->way.y;
    point.z = ray->from.z + along * ray->way.z;
    if (Geom_IsInQuad(&point, quad)) {
        *distance = along;
        return TRUE;
    }
    return FALSE;
}

/* How far along the ray does it enter the sphere? It is below 0 if the ray starts inside. Its way has to
   be of length 1. */
int Geom_CastAtSphere(const sRay *ray, const sSphere *sphere, f32 *distance) {
    sVec3 toCenter;
    f32 awaySquared;
    f32 radiusSquared;
    f32 along;
    f32 left;                               // of the squared radius, at the point nearest to the center

    Vec3_Subtract(&toCenter, &sphere->center, &ray->from);
    awaySquared = Vec3_Dot(&toCenter, &toCenter);
    radiusSquared = sphere->radius * sphere->radius;
    along = Vec3_Dot(&toCenter, &ray->way);
    if (awaySquared <= radiusSquared) {
        left = radiusSquared - (awaySquared - along * along);
    } else {
        if (along < 0.0f) {
            return FALSE;
        }
        left = radiusSquared - (awaySquared - along * along);
        if (left < 0.0f) {
            return FALSE;
        }
    }
    *distance = along - Float_Sqrt(left);
    return TRUE;
}

/* How far along the ray does it enter the cylinder? It is below 0 if the ray starts inside, and also if the
   cylinder is behind it, unless the two are at a right angle. The way of the ray has to be of length 1. */
int Geom_CastAtCylinder(const sRay *ray, const sCylinder *cylinder, f32 *distance) {
    sVec3 from;
    sVec3 way;
    sVec3 point;
    f32 radiusSquared;
    f32 first;                              // where it comes between the two ends, and where it leaves
    f32 last;
    f32 nearest;
    // RULE-EXCEPTION: R30, the second half of the function uses these three again, as the registers show.
    // Each half says what they hold in it. The letters are those of the equation in the second half (the
    // prototype has a and b the other way round)
    f32 a;
    f32 b;
    f32 c;

    Vec3_Subtract(&point, &ray->from, &cylinder->center);
    Vec3_MulMatTransposed(&from, &point, &cylinder->rot);
    Vec3_MulMatTransposed(&way, &ray->way, &cylinder->rot);
    radiusSquared = cylinder->radius * cylinder->radius;
    if (Float_Abs(way.z) <= GEOM_EPSILON) {
        if (from.z < 0.0f || from.z > cylinder->length) {
            return FALSE;
        }
        // At a right angle to the axis: a ray at a circle. Here b is the squared distance to the axis, a is
        // how far the nearest point is, and c what is left of the squared radius there
        b = from.x * from.x + from.y * from.y;
        a = -from.x * way.x - from.y * way.y;
        if (b <= radiusSquared) {
            c = radiusSquared - (b - a * a);
        } else {
            if (a < 0.0f) {
                return FALSE;
            }
            c = radiusSquared - (b - a * a);
            if (c < 0.0f) {
                return FALSE;
            }
        }
        *distance = a - Float_Sqrt(c);
        return TRUE;
    }
    if (way.z > 0.0f) {
        first = -from.z / way.z;
        last = (cylinder->length - from.z) / way.z;
    } else {
        last = -from.z / way.z;
        first = (cylinder->length - from.z) / way.z;
    }
    if (last < 0.0f) {
        return FALSE;
    }
    // The squared distance to the axis at t is a * t * t - 2 * b * t + d, where d is that of `from`. c is
    // b / a, how far the nearest point is
    a = way.x * way.x + way.y * way.y;
    if (a <= GEOM_EPSILON) {
        // A bug of the original: it should be `from`, in the space of the cylinder
        if (ray->from.x * ray->from.x + ray->from.y * ray->from.y <= radiusSquared) {
            *distance = first;
            return TRUE;
        }
        return FALSE;
    }
    b = -from.x * way.x - from.y * way.y;
    c = b / a;
    nearest = MIN(MAX(c, first), last);
    point.x = from.x + nearest * way.x;
    point.y = from.y + nearest * way.y;
    if (point.x * point.x + point.y * point.y > radiusSquared) {
        return FALSE;
    }
    // Now b is the distance of the line to the axis times the root of a, and a becomes half of the piece
    // inside
    b = from.y * way.x - from.x * way.y;
    a = Float_Sqrt(radiusSquared - b * b / a) / Float_Sqrt(a);
    *distance = MAX(c - a, first);
    return TRUE;
}

/* Where a box is: FRUSTUM_OUTSIDE if all of it is beyond one of the planes, FRUSTUM_INSIDE, or
   FRUSTUM_CROSSING, which also comes out for a box that is outside but not beyond any single plane. For each
   plane it tests the corner that is the farthest in, and then the one opposite to it. */
int Geom_TestBoxInFrustum(const sFrustum *frustum, const sBox *box) {
    sVec3 corner;
    sVec3 toCorner;
    int isCrossing = FALSE;
    u32 i;

    for (i = 0; i < FRUSTUM_PLANES; i++) {
        const sVec3 *normal = &frustum->planes[i].normal;

        if (normal->x >= 0.0f) {
            toCorner.x = -box->half.x;
        } else {
            toCorner.x = box->half.x;
        }
        if (normal->y >= 0.0f) {
            toCorner.y = -box->half.y;
        } else {
            toCorner.y = box->half.y;
        }
        if (normal->z >= 0.0f) {
            toCorner.z = -box->half.z;
        } else {
            toCorner.z = box->half.z;
        }
        Vec3_Add(&corner, &box->center, &toCorner);
        if (Vec3_Dot(&corner, normal) + frustum->planes[i].distance > 0.0f) {
            return FRUSTUM_OUTSIDE;
        }
        Vec3_Subtract(&corner, &box->center, &toCorner);
        if (Vec3_Dot(&corner, normal) + frustum->planes[i].distance > 0.0f) {
            isCrossing = TRUE;
        }
    }
    return isCrossing ? FRUSTUM_CROSSING : FRUSTUM_INSIDE;
}

/* Where a turned box is: FRUSTUM_OUTSIDE if all of it is beyond one of the planes, FRUSTUM_INSIDE, or
   FRUSTUM_CROSSING, which also comes out for a box that is outside but not beyond any single plane. */
int Geom_TestTurnedBoxInFrustum(const sFrustum *frustum, const sTurnedBox *box) {
    u32 i;
    sVec3 point;
    f32 along;
    f32 reach;
    int isCrossing = FALSE;

    for (i = 0; i < FRUSTUM_PLANES; i++) {
        const sVec3 *normal = &frustum->planes[i].normal;

        along = Vec3_Dot(normal, &box->rot.rows[0]);
        if (along >= 0.0f) {
            reach = box->half.x * along;
        } else {
            reach = -box->half.x * along;
        }
        along = Vec3_Dot(normal, &box->rot.rows[1]);
        if (along >= 0.0f) {
            reach += box->half.y * along;
        } else {
            reach -= box->half.y * along;
        }
        along = Vec3_Dot(normal, &box->rot.rows[2]);
        if (along >= 0.0f) {
            reach += box->half.z * along;
        } else {
            reach -= box->half.z * along;
        }
        point.x = box->center.x - reach * normal->x;
        point.y = box->center.y - reach * normal->y;
        point.z = box->center.z - reach * normal->z;
        if (Vec3_Dot(&point, normal) + frustum->planes[i].distance > 0.0f) {
            return FRUSTUM_OUTSIDE;
        }
        point.x = box->center.x + reach * normal->x;
        point.y = box->center.y + reach * normal->y;
        point.z = box->center.z + reach * normal->z;
        if (Vec3_Dot(&point, normal) + frustum->planes[i].distance > 0.0f) {
            isCrossing = TRUE;
        }
    }
    return isCrossing ? FRUSTUM_CROSSING : FRUSTUM_INSIDE;
}

/* Where a sphere is: FRUSTUM_OUTSIDE if all of it is beyond one of the planes, FRUSTUM_INSIDE, or
   FRUSTUM_CROSSING, which also comes out for a sphere that is outside but not beyond any single plane. */
int Geom_TestSphereInFrustum(const sFrustum *frustum, const sSphere *sphere) {
    u32 i;
    f32 along;
    int isCrossing = FALSE;
    f32 radiusSquared = sphere->radius * sphere->radius;

    for (i = 0; i < FRUSTUM_PLANES; i++) {
        along = Vec3_Dot(&frustum->planes[i].normal, &sphere->center) + frustum->planes[i].distance;
        if (along > sphere->radius) {
            return FRUSTUM_OUTSIDE;
        } else if (along * along <= radiusSquared) {
            isCrossing = TRUE;
        }
    }
    return isCrossing ? FRUSTUM_CROSSING : FRUSTUM_INSIDE;
}

/* Do two spheres touch? They do too if one is all inside the other. */
int Geom_DoSpheresTouch(const sSphere *a, const sSphere *b) {
    sVec3 way;
    f32 radius;

    Vec3_Subtract(&way, &a->center, &b->center);
    radius = a->radius + b->radius;
    return Vec3_Dot(&way, &way) <= radius * radius;
}

/* The cylinder grows by the radius of the sphere, and keeps its sharp edges. */
int Geom_DoSphereCylinderTouch(const sSphere *sphere, const sCylinder *cylinder) {
    sVec3 toCenter;
    f32 x;
    // RULE-EXCEPTION: R30, along the third row, and then along the second: one register, in the prototype too
    f32 part;
    f32 radius;

    Vec3_Subtract(&toCenter, &sphere->center, &cylinder->center);
    part = Vec3_Dot(&toCenter, &cylinder->rot.rows[2]);
    if (part < -sphere->radius || part > sphere->radius + cylinder->length) {
        return FALSE;
    }
    radius = sphere->radius + cylinder->radius;
    x = Vec3_Dot(&toCenter, &cylinder->rot.rows[0]);
    part = Vec3_Dot(&toCenter, &cylinder->rot.rows[1]);
    return x * x + part * part <= radius * radius;
}
