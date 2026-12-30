// cull.c -- what the camera sees
//
// Function names are invented.

#include "camera.h"
#include "common.h"
#include "cull.h"
#include "mat.h"
#include "vec.h"

/* Tells if a sphere is outside of what the camera sees, inside, or has to be clipped: CULL_... One beyond the
   far plane is not outside. */
u32 Cull_TestSphere(const sVec3 *center, f32 radius) {
    f32 depth;
    sVec3 toCenter;
    const sVec3 *planes = g_camera->planes;

    Vec3_Subtract(&toCenter, center, &g_camera->pos);
    depth = Vec3_Dot(&toCenter, &planes[0]);
    if (depth + radius < g_camera->lens.nearZ || Vec3_Dot(&toCenter, &planes[2]) < -radius
        || Vec3_Dot(&toCenter, &planes[3]) < -radius || Vec3_Dot(&toCenter, &planes[4]) < -radius
        || Vec3_Dot(&toCenter, &planes[5]) < -radius) {
        return CULL_OUTSIDE;
    }
    if (Float_Abs(depth - g_camera->lens.nearZ) < radius) {
        return CULL_CROSSING;
    }
    if (Float_Abs(Vec3_Dot(&toCenter, &g_camera->clipPlanes[2])) < radius
        || Float_Abs(Vec3_Dot(&toCenter, &g_camera->clipPlanes[3])) < radius
        || Float_Abs(Vec3_Dot(&toCenter, &g_camera->clipPlanes[4])) < radius
        || Float_Abs(Vec3_Dot(&toCenter, &g_camera->clipPlanes[5])) < radius) {
        return CULL_CROSSING;
    }
    return CULL_INSIDE;
}

/* Tells if the camera cannot see a point. One beyond the far plane counts as seen. Never called. */
int Cull_IsPointOutside(const sVec3 *point) {
    sVec3 toPoint;
    const sVec3 *planes = g_camera->planes;

    Vec3_Subtract(&toPoint, point, &g_camera->pos);
    if (Vec3_Dot(&toPoint, &planes[0]) < g_camera->lens.nearZ || Vec3_Dot(&toPoint, &planes[2]) < 0.0f
        || Vec3_Dot(&toPoint, &planes[3]) < 0.0f || Vec3_Dot(&toPoint, &planes[4]) < 0.0f
        || Vec3_Dot(&toPoint, &planes[5]) < 0.0f) {
        return TRUE;
    }
    return FALSE;
}
