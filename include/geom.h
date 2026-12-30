// geom.h -- shapes, and how they touch one another (every name is invented)

#ifndef GEOM_H
#define GEOM_H

#include "common.h"
#include "mat.h"
#include "vec.h"

// The names that end in 2 are of shapes on a plane
#define TRIANGLE_POINTS     3
#define QUAD_POINTS         4
#define FRUSTUM_PLANES      6

typedef struct {
    sVec2 from;
    sVec2 to;
} sSegment2;

typedef struct {
    sVec3 from;
    sVec3 to;
} sSegment;

typedef struct {
    sVec2 points[TRIANGLE_POINTS];
} sTriangle2;

typedef struct {
    sVec2 points[QUAD_POINTS];
} sQuad2;

// Where Vec3_Dot(&normal, point) + distance is 0. It is more on the side of the normal.
typedef struct {
    sVec3 normal;
    f32   distance;
} sPlane;

// What a camera sees is behind all of them
typedef struct {
    sPlane planes[FRUSTUM_PLANES];
} sFrustum;

#define FRUSTUM_INSIDE      0
#define FRUSTUM_OUTSIDE     1
#define FRUSTUM_CROSSING    2

// The edges are directions of length 1: 0 to 1, 0 to 2 and 1 to 2
typedef struct {
    sVec3  points[TRIANGLE_POINTS];
    sVec3  normal;
    f32    distance;
    sVec3  edges[TRIANGLE_POINTS];
    f32    edgeLengths[TRIANGLE_POINTS];
} sTriangle;

// The edges: 0 to 1, 1 to 2, 2 to 3 and 0 to 3
typedef struct {
    sVec3  points[QUAD_POINTS];
    sVec3  normal;
    f32    distance;
    sVec3  edges[QUAD_POINTS];
    f32    edgeLengths[QUAD_POINTS];
} sQuad;

// Along the axes of the world
typedef struct {
    sVec3 center;
    sVec3 half;                             // of the size
} sBox;

typedef struct {
    sVec3  center;
    sMat33 rot;                             // the rows are its axes
    sVec3  half;
} sTurnedBox;

typedef struct {
    sVec3 center;
    f32   radius;
} sSphere;

typedef struct {
    sVec3  center;                          // of one end
    sMat33 rot;                             // the third row goes along it
    f32    length;
    f32    radius;
} sCylinder;

typedef struct {
    sVec3 from;
    sVec3 way;
} sRay;

int Geom_DoWaysCross(const sVec2 *a, const sVec2 *b, const sVec2 *between);
int Geom_IsInTriangle2(const sVec2 *point, const sTriangle2 *triangle);
int Geom_IsInQuad2(const sVec2 *point, const sQuad2 *quad);
int Geom_DoSegmentTriangleTouch2(const sSegment2 *segment, const sTriangle2 *triangle);
int Geom_DoSegmentQuadTouch2(const sSegment2 *segment, const sQuad2 *quad);
int Geom_IsOverTriangle(const sVec3 *point, const sTriangle *triangle);
int Geom_IsInTriangle(const sVec3 *point, const sTriangle *triangle);
int Geom_IsOverQuad(const sVec3 *point, const sQuad *quad);
int Geom_IsInQuad(const sVec3 *point, const sQuad *quad);
int Geom_IsInBox(const sVec3 *point, const sBox *box);
int Geom_IsInTurnedBox(const sVec3 *point, const sTurnedBox *box);
int Geom_IsInSphere(const sVec3 *point, const sSphere *sphere);
int Geom_IsInCylinder(const sVec3 *point, const sCylinder *cylinder);
int Geom_DoTrianglesTouch2(const sTriangle2 *a, const sTriangle2 *b);
int Geom_DoTrianglesTouch(const sTriangle *a, const sTriangle *b);
int Geom_DoTriangleQuadTouch2(const sTriangle2 *triangle, const sQuad2 *quad);
int Geom_DoTriangleQuadTouch(const sTriangle *triangle, const sQuad *quad);
int Geom_DoTriangleBoxTouch(const sTriangle *triangle, const sBox *box);
int Geom_DoTriangleTurnedBoxTouch(const sTriangle *triangle, const sTurnedBox *box);
int Geom_DoTriangleSphereTouch(const sTriangle *triangle, const sSphere *sphere);
int Geom_DoQuadBoxTouch(const sQuad *quad, const sBox *box);
int Geom_DoQuadTurnedBoxTouch(const sQuad *quad, const sTurnedBox *box);
int Geom_DoQuadSphereTouch(const sQuad *quad, const sSphere *sphere);
int Geom_DoBoxesTouch(const sBox *a, const sBox *b);
int Geom_DoBoxTurnedBoxTouch(const sBox *box, const sTurnedBox *turnedBox);
int Geom_DoBoxSphereTouch(const sBox *box, const sSphere *sphere);
int Geom_DoTurnedBoxesTouch(const sTurnedBox *a, const sTurnedBox *b);
int Geom_DoTurnedBoxSphereTouch(const sTurnedBox *box, const sSphere *sphere);
int Geom_FindNearestOfRays(const sRay *a, const sRay *b, f32 *distanceA, f32 *distanceB);
int Geom_CastAtBox(const sRay *ray, const sBox *box, f32 *distance);
int Geom_CastAtTurnedBox(const sRay *ray, const sTurnedBox *box, f32 *distance);
int Geom_CastAtTriangle(const sRay *ray, const sTriangle *triangle, f32 *distance);
int Geom_CastAtQuad(const sRay *ray, const sQuad *quad, f32 *distance);
int Geom_CastAtSphere(const sRay *ray, const sSphere *sphere, f32 *distance);
int Geom_CastAtCylinder(const sRay *ray, const sCylinder *cylinder, f32 *distance);
int Geom_TestBoxInFrustum(const sFrustum *frustum, const sBox *box);
int Geom_TestTurnedBoxInFrustum(const sFrustum *frustum, const sTurnedBox *box);
int Geom_TestSphereInFrustum(const sFrustum *frustum, const sSphere *sphere);
int Geom_DoSpheresTouch(const sSphere *a, const sSphere *b);
int Geom_DoSphereCylinderTouch(const sSphere *sphere, const sCylinder *cylinder);

#endif
