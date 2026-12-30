// camera.h -- what the renderer sees the world from

#ifndef CAMERA_H
#define CAMERA_H

#include "common.h"
#include "mat.h"
#include "quat.h"
#include "vec.h"

// Invented name. "Clip" is about all that can be drawn without clipping, which is the whole GS space.
typedef struct {
    f32 nearZ;
    f32 farZ;
    f32 depth;                              // from one to the other
    f32 aspect;
    f32 fovX;                               // radians, as the next
    f32 fovY;
    f32 sinX;                               // of half of fovX
    f32 cosX;
    f32 sinY;
    f32 cosY;
    f32 clipFovX;
    f32 clipFovY;
    f32 clipSinX;                           // of half of clipFovX
    f32 clipSinY;
    f32 clipCosX;
    f32 clipCosY;
    u16 fovAngle;                           // fovX again
    f32 zoom;                               // 1 / tangent of half of fovX
    f32 distance;                           // in pixels, to where things have their size
    f32 scaleX;                             // from x / z to pixels
    f32 scaleY;
} sLens;

// Invented name
typedef struct {
    sVec3  pos;
    sMat33 rot;                             // rows: right, up and forward of the camera in the world
    sQuat  qtn;                             // (prototype name)
    sVec3  prevPos;                         // of the last time it moved
    sMat33 prevRot;
    sQuat  prevQtn;                         // (prototype name)
    sVec3  planes[6];                       // normals of near, far and the four sides of what it sees
    sVec3  clipPlanes[6];                   // the same for what can be drawn without clipping
    sLens  lens;
    f32    unk164;
    sMat44 projection;
    sMat44 view;                            // from the world to the space of the camera
    sMat44 viewMtxInv;                      // (prototype name)
    sMat44 prevView;
} sCamera;

extern sCamera *g_camera;                   // the one in use

// Invented names. The angles of a lens are in radians.
void Camera_Init(sCamera *camera);
void Camera_Use(sCamera *camera);
void Camera_SetTransform(sCamera *camera, const sMat33 *rot, const sVec3 *pos);
void Camera_ProjectView(sVec3 *screen, const sVec3 *view);              // from the space of the camera
void Camera_Project(sVec3 *screen, const sVec3 *world);                 // z < 0: behind, or far outside
void Camera_ToView(sVec3 *view, const sVec3 *world);
void Camera_ProjectToTexture(sVec2 *texCoord, const sVec3 *world);   // of the screen in use, see texgen.h
void Camera_SetLens(sCamera *camera, f32 nearZ, f32 farZ, f32 fovX, f32 fovY);
void Camera_SetSquareLens(sCamera *camera, f32 nearZ, f32 farZ, f32 fovX, f32 fovY, u32 width);

#endif
