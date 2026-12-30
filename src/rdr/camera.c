// camera.c -- the camera: what it sees and where it puts things on the screen
//
// Function names are invented unless noted. Texture generation is here too: its small variables come before
// g_camera, and Camera_ProjectToTexture shares its state. Rdr_TexGenST to Rdr_TexGenSkinSTQ are assembly:
// they run VU0 over blocks of vertices.

#include "common.h"
#include "camera.h"
#include "dma.h"
#include "light.h"
#include "mat.h"
#include "origasm.h"
#include "random.h"
#include "rdr.h"
#include "skel.h"
#include "spr.h"
#include "texgen.h"
#include "vu.h"
#include "vu0.h"
#include "vu0asm.h"

#define SCREEN_CENTER       2048.0f         // of the GS space
#define PIXEL_ASPECT        0.937f          // height / width
#define FOV_DEFAULT         Degrees_ToRadians(55.0f)
#define SCREEN_LIMIT        1000.0f         // in pixels
#define TEXTURE_SIZE        1024.0f         // of the textures that hold a screen

// The scratchpad while VU0 gets the matrices
typedef struct {
    u8      unk0[0x2FE0];
    sDmaTag chain[2];
    sMat44  bones[SKEL_MAX_BONES];
} sTexGenScratch;

#define SCRATCH             ((sTexGenScratch *)SCRATCHPAD)

#define TEXGEN_BLOCK_QWC    252             // of Vu0_TransformBlocks

// What makes coordinates: of a model, and of one with bones
typedef void fnTexGen(sVec4 *texCoords, const sVec4 *source, const sMat44 *mat, u32 count);
typedef void fnTexGenSkinned(sVec4 *texCoords, const sVec4 *source, u32 count);

fnTexGen Rdr_TexGen;
fnTexGen func_001B3830;
fnTexGen Rdr_TexGenH;
fnTexGenSkinned Rdr_TexGenSkin;
fnTexGenSkinned func_001B38D8;
fnTexGenSkinned Rdr_TexGenSkinH;

// By TEXGEN_STATE. The names of the two tables of functions are invented; the others are of the prototype
u32 gRdrTexGenBpt[9] = {
    GS_STATE_ADD_MASKED, GS_STATE_ADD_MASKED, GS_STATE_BLEND, GS_STATE_BLEND, GS_STATE_ADD, GS_STATE_ADD,
    GS_STATE_BLEND, GS_STATE_BLEND, GS_STATE_ADD
};
u32 gRdrOnePassTexGenBpt[9] = {
    GS_STATE_OPAQUE, GS_STATE_OPAQUE, GS_STATE_BLEND, GS_STATE_BLEND, GS_STATE_ADD, GS_STATE_ADD,
    GS_STATE_BLEND, -1, GS_STATE_OPAQUE
};
fnTexGen *g_texGenFuncs[9] = {
    Rdr_TexGen, Rdr_TexGen, Rdr_TexGen, Rdr_TexGenH, Rdr_TexGenH, Rdr_TexGen, Rdr_TexGenH,
    Rdr_TexGen, Rdr_TexGen
};
fnTexGenSkinned *g_texGenSkinFuncs[9] = {
    Rdr_TexGenSkin, Rdr_TexGenSkin, Rdr_TexGenSkin, Rdr_TexGenSkinH, Rdr_TexGenSkinH, Rdr_TexGenSkin,
    Rdr_TexGenSkinH, Rdr_TexGenSkin, Rdr_TexGenSkin
};

static f32 gEnvPlanarScaleX = 0.3f;         // how far TEXGEN_PARALLAX goes
static f32 gEnvPlanarScaleY = 0.2f;
sCamera *g_camera;

sMat44   gRdrTexGenMat;                     // of the model that TexGen_Make works on (prototype name)
sTexGens gRdrTexGenMgr;
sVec4    g_vec4Zero;                        // for the assembly below, which loads it in vf31 (invented name)

void TexGen_SetMatrix(sMat44 *mat, const sTexGen *texGen, u32 flags, const sMat33 *rot, const sVec3 *pos,
                             const sVec3 *pProj, f32 fov);
void TexGen_LoadMatrices(const sTexGen *texGen, u32 flags, const sSkelPose *pose, const sSkel *skel,
                                const sVec3 *pProj, f32 fov);

/* Finds where the screens are and gives a period to each of the waves. */
void TexGen_Init(void) {
    sTexGens *texGens = &gRdrTexGenMgr;
    u32 i;

    g_rdr.texGens = texGens;
    g_camera = NULL;
    texGens->texCoords[0] = NULL;
    texGens->texCoords[1] = NULL;
    texGens->numTexCoords = 0;
    texGens->screen = SCREEN_QUARTER;
    texGens->centers[0].x = gRdr_FsAA.drawWd * (0.5f / TEXTURE_SIZE);
    texGens->centers[0].y = gRdr_FsAA.drawHt * (0.5f * PIXEL_ASPECT / TEXTURE_SIZE);
    texGens->centers[1].x = gRdr_FsAA.dispWd * (0.5f / TEXTURE_SIZE);
    texGens->centers[1].y = gRdr_FsAA.dispHt * (0.5f * PIXEL_ASPECT / TEXTURE_SIZE);
    texGens->centers[2].x = texGens->centers[0].x;
    texGens->centers[2].y = texGens->centers[0].y * 0.5f;
    texGens->centers[3].x = texGens->centers[0].x;
    texGens->centers[3].y = texGens->centers[2].y * 0.5f;
    texGens->centers[4].x = texGens->centers[0].x;
    texGens->centers[4].y = texGens->centers[2].y * 0.5f;
    texGens->centers[5].x = texGens->centers[0].x;
    texGens->centers[5].y = texGens->centers[2].y * 0.5f;
    texGens->scrnFBP[0] = gRdr_FsAA.drawFBP;
    texGens->scrnPSM[0] = gRdr_FsAA.drawPSM;
    texGens->widths[0] = gRdr_FsAA.drawWd;
    texGens->heights[0] = gRdr_FsAA.drawHt;
    texGens->scrnFBP[1] = gRdr_FsAA.dispFBP;
    texGens->scrnPSM[1] = gRdr_FsAA.dispPSM;
    texGens->widths[1] = gRdr_FsAA.dispWd;
    texGens->heights[1] = gRdr_FsAA.dispHt;
    texGens->scrnFBP[2] = gRdr_FsAA.mipFBP[0];
    texGens->scrnPSM[2] = gRdr_FsAA.mipPSM;
    texGens->widths[2] = gRdr_FsAA.mipWd[0];
    texGens->heights[2] = gRdr_FsAA.mipHt[0];
    texGens->scrnFBP[3] = gRdr_FsAA.mipFBP[1];
    texGens->scrnPSM[3] = gRdr_FsAA.mipPSM;
    texGens->widths[3] = gRdr_FsAA.mipWd[1];
    texGens->heights[3] = gRdr_FsAA.mipHt[1];
    texGens->scrnFBP[4] = gRdr_FsAA.mipFBP[2];
    texGens->scrnPSM[4] = gRdr_FsAA.mipPSM;
    texGens->widths[4] = gRdr_FsAA.mipWd[2];
    texGens->heights[4] = gRdr_FsAA.mipHt[2];
    texGens->scrnFBP[5] = gRdr_FsAA.mipFBP[3];
    texGens->scrnPSM[5] = gRdr_FsAA.mipPSM;
    texGens->widths[5] = gRdr_FsAA.mipWd[3];
    texGens->heights[5] = gRdr_FsAA.mipHt[3];
    for (i = 0; i < TEXGEN_WAVES; i++) {
        texGens->periods[i] = Random_GetUnsignedRange(1000, 3000);
    }
    Vec4_Set(&g_vec4Zero, 0.0f, 0.0f, 0.0f, 0.0f);
}

/* Sets a camera at the origin that looks along z. */
void Camera_Init(sCamera *camera) {
    camera->rot = g_mat33Identity;
    camera->pos = g_vec3Zero;
    camera->prevRot = camera->rot;
    camera->prevPos = camera->pos;
    Camera_SetLens(camera, 0.01f, 100.0f, FOV_DEFAULT, FOV_DEFAULT);
}

/* Draws with a camera from now on. */
void Camera_Use(sCamera *camera) {
    g_camera = camera;
    g_rdr.camera = camera;
}

/* Moves and turns a camera. */
void Camera_SetTransform(sCamera *camera, const sMat33 *rot, const sVec3 *pos) {
    const sLens *lens = &camera->lens;
    sVec3 vector;                           // RULE-EXCEPTION: R30, the prototype has only one too
    f32 sine;
    f32 cosine;

    camera->prevRot = camera->rot;
    camera->prevPos = camera->pos;
    camera->rot = *rot;
    camera->pos = *pos;
    camera->prevView = camera->view;
    vector.x = -Vec3_Dot(&rot->rows[0], pos);
    vector.y = -Vec3_Dot(&rot->rows[1], pos);
    vector.z = -Vec3_Dot(&rot->rows[2], pos);
    camera->view.m[0][0] = rot->m[0][0];
    camera->view.m[0][1] = rot->m[1][0];
    camera->view.m[0][2] = rot->m[2][0];
    camera->view.m[0][3] = 0.0f;
    camera->view.m[1][0] = rot->m[0][1];
    camera->view.m[1][1] = rot->m[1][1];
    camera->view.m[1][2] = rot->m[2][1];
    camera->view.m[1][3] = 0.0f;
    camera->view.m[2][0] = rot->m[0][2];
    camera->view.m[2][1] = rot->m[1][2];
    camera->view.m[2][2] = rot->m[2][2];
    camera->view.m[2][3] = 0.0f;
    camera->view.m[3][0] = vector.x;
    camera->view.m[3][1] = vector.y;
    camera->view.m[3][2] = vector.z;
    camera->view.m[3][3] = 1.0f;

    Vec3_Copy(&camera->planes[0], &rot->rows[2]);
    Vec3_Set(&camera->planes[1], -rot->m[2][0], -rot->m[2][1], -rot->m[2][2]);
    sine = lens->sinX;
    cosine = lens->cosX;
    Vec3_Set(&vector, cosine, 0.0f, sine);
    Vec3_MulMat(&camera->planes[2], &vector, rot);
    Vec3_Set(&vector, -cosine, 0.0f, sine);
    Vec3_MulMat(&camera->planes[3], &vector, rot);
    sine = lens->sinY;
    cosine = lens->cosY;
    Vec3_Set(&vector, 0.0f, cosine, sine);
    Vec3_MulMat(&camera->planes[4], &vector, rot);
    Vec3_Set(&vector, 0.0f, -cosine, sine);
    Vec3_MulMat(&camera->planes[5], &vector, rot);

    Vec3_Copy(&camera->clipPlanes[0], &rot->rows[2]);
    Vec3_Set(&camera->clipPlanes[1], -rot->m[2][0], -rot->m[2][1], -rot->m[2][2]);
    sine = lens->clipSinX;
    cosine = lens->clipCosX;
    Vec3_Set(&vector, cosine, 0.0f, sine);
    Vec3_MulMat(&camera->clipPlanes[2], &vector, rot);
    Vec3_Set(&vector, -cosine, 0.0f, sine);
    Vec3_MulMat(&camera->clipPlanes[3], &vector, rot);
    sine = lens->clipSinY;
    cosine = lens->clipCosY;
    Vec3_Set(&vector, 0.0f, cosine, sine);
    Vec3_MulMat(&camera->clipPlanes[4], &vector, rot);
    Vec3_Set(&vector, 0.0f, -cosine, sine);
    Vec3_MulMat(&camera->clipPlanes[5], &vector, rot);
}

/* Finds where a place in the space of the camera is on the screen. */
void Camera_ProjectView(sVec3 *screen, const sVec3 *view) {
    sCamera *camera = g_camera;
    f32 w = 1.0f / view->z;

    screen->z = w * (DEPTH_SCALE * 16.0f);
    screen->x = view->x * w * camera->lens.scaleX + SCREEN_CENTER - g_rdr.sprOffX;
    screen->y = SCREEN_CENTER - view->y * w * camera->lens.scaleY - g_rdr.sprOffY;
    if (screen->x < -SCREEN_LIMIT || screen->x > SCREEN_LIMIT || screen->y < -SCREEN_LIMIT
        || screen->y > SCREEN_LIMIT) {
        screen->z = -2.0f;
    }
}

/* Finds where a place of the world is on the screen. `screen->z` is -1 if the place is behind the camera, or
   nearer than the lens allows; else -2 if it is far out of the screen: more than SCREEN_LIMIT from its top
   left corner, on either axis. Just out of the screen, it is above 0 as on it. */
void Camera_Project(sVec3 *screen, const sVec3 *world) {
    sVec3 view;
    sVec3 toPoint;

    Vec3_Subtract(&toPoint, world, &g_camera->pos);
    Vec3_MulMatTransposed(&view, &toPoint, &g_camera->rot);
    Camera_ProjectView(screen, &view);
    if (view.z < g_camera->lens.nearZ) {
        screen->z = -1.0f;
    }
}

/* Moves a place of the world to the space of the camera. */
void Camera_ToView(sVec3 *view, const sVec3 *world) {
    sVec3 toPoint;

    Vec3_Subtract(&toPoint, world, &g_camera->pos);
    Vec3_MulMatTransposed(view, &toPoint, &g_camera->rot);
}

/* Finds what is behind a place of the world in the image of the screen. */
void Camera_ProjectToTexture(sVec2 *texCoord, const sVec3 *world) {
    sCamera *camera = g_camera;
    const sVec2 *center = &gRdrTexGenMgr.centers[gRdrTexGenMgr.screen];
    sVec3 view;
    sVec3 toPoint;
    f32 w;

    Vec3_Subtract(&toPoint, world, &g_camera->pos);
    Vec3_MulMatTransposed(&view, &toPoint, &camera->rot);
    w = 1.0f / view.z;
    texCoord->x = center->x + view.x * w * camera->lens.zoom * center->x;
    texCoord->y = center->y - view.y * w * camera->lens.zoom * center->y;
}

/* Sets the angles that a camera sees, in radians, and how far. */
void Camera_SetLens(sCamera *camera, f32 nearZ, f32 farZ, f32 fovX, f32 fovY) {
    sLens *lens = &camera->lens;
    sMat44 *projection = &camera->projection;
    u16 angleX;
    u16 angleY;

    lens->fovAngle = Angle_FromRadians(fovX);
    lens->zoom = 1.0f / Angle_Tangent(Angle_FromRadians(fovX * 0.5f));
    lens->distance = lens->zoom * g_rdr.drawWd * 0.5f;
    lens->scaleX = lens->zoom * g_rdr.drawWd * 0.5f;
    lens->scaleY = lens->zoom * g_rdr.drawWd * 0.5f;
    lens->scaleY *= PIXEL_ASPECT;
    lens->aspect = 4.0f / 3.0f;
    lens->fovY = fovY;
    lens->fovX = fovX;
    lens->nearZ = nearZ;
    lens->farZ = farZ;
    lens->depth = farZ - nearZ;
    angleY = Angle_FromRadians(fovY * 0.5f);
    lens->sinY = Angle_Sin(angleY);
    angleX = Angle_FromRadians(fovX * 0.5f);
    lens->sinX = Angle_Sin(angleX);
    lens->cosY = Angle_Cos(angleY);
    lens->cosX = Angle_Cos(angleX);
    lens->clipFovX = lens->clipFovY = 2.0f * atan2f(SCREEN_CENTER, lens->distance);
    angleY = Angle_FromRadians(lens->clipFovY * 0.5f);
    lens->clipSinY = Angle_Sin(angleY);
    angleX = Angle_FromRadians(lens->clipFovX * 0.5f);
    lens->clipSinX = Angle_Sin(angleX);
    lens->clipCosY = Angle_Cos(angleY);
    lens->clipCosX = Angle_Cos(angleX);
    projection->m[0][0] = lens->scaleX / DEPTH_SCALE;
    projection->m[0][1] = 0.0f;
    projection->m[0][2] = 0.0f;
    projection->m[0][3] = 0.0f;
    projection->m[1][0] = 0.0f;
    projection->m[1][1] = lens->scaleY / DEPTH_SCALE;
    projection->m[1][2] = 0.0f;
    projection->m[1][3] = 0.0f;
    projection->m[2][0] = 0.0f;
    projection->m[2][1] = 0.0f;
    projection->m[2][2] = 0.0f;
    projection->m[2][3] = 1.0f / DEPTH_SCALE;
    projection->m[3][0] = 0.0f;
    projection->m[3][1] = 0.0f;
    projection->m[3][2] = 1.0f;
    projection->m[3][3] = 0.0f;
}

/* Sets the angles that a camera sees, in radians, and how far, for an image `width` pixels wide with square
   pixels. Each angle has a zoom of its own; in Camera_SetLens(), `fovX` gives it for both. */
void Camera_SetSquareLens(sCamera *camera, f32 nearZ, f32 farZ, f32 fovX, f32 fovY, u32 width) {
    sLens *lens = &camera->lens;
    sMat44 *projection = &camera->projection;
    u16 angleX;
    u16 angleY;
    f32 zoomY;

    lens->fovAngle = Angle_FromRadians(fovX);
    lens->zoom = 1.0f / Angle_Tangent(Angle_FromRadians(fovX * 0.5f));
    zoomY = 1.0f / Angle_Tangent(Angle_FromRadians(fovY * 0.5f));
    lens->distance = lens->zoom * width * 0.5f;
    lens->scaleX = lens->zoom * width * 0.5f;
    lens->scaleY = zoomY * width * 0.5f;
    lens->aspect = 1.0f;
    lens->fovY = fovY;
    lens->fovX = fovX;
    lens->nearZ = nearZ;
    lens->farZ = farZ;
    lens->depth = farZ - nearZ;
    angleY = Angle_FromRadians(fovY * 0.5f);
    lens->sinY = Angle_Sin(angleY);
    angleX = Angle_FromRadians(fovX * 0.5f);
    lens->sinX = Angle_Sin(angleX);
    lens->cosY = Angle_Cos(angleY);
    lens->cosX = Angle_Cos(angleX);
    lens->clipFovX = lens->clipFovY = 2.0f * atan2f(SCREEN_CENTER, lens->distance);
    angleY = Angle_FromRadians(lens->clipFovY * 0.5f);
    lens->clipSinY = Angle_Sin(angleY);
    angleX = Angle_FromRadians(lens->clipFovX * 0.5f);
    lens->clipSinX = Angle_Sin(angleX);
    lens->clipCosY = Angle_Cos(angleY);
    lens->clipCosX = Angle_Cos(angleX);
    projection->m[0][0] = lens->scaleX / DEPTH_SCALE;
    projection->m[0][1] = 0.0f;
    projection->m[0][2] = 0.0f;
    projection->m[0][3] = 0.0f;
    projection->m[1][0] = 0.0f;
    projection->m[1][1] = lens->scaleY / DEPTH_SCALE;
    projection->m[1][2] = 0.0f;
    projection->m[1][3] = 0.0f;
    projection->m[2][0] = 0.0f;
    projection->m[2][1] = 0.0f;
    projection->m[2][2] = 0.0f;
    projection->m[2][3] = 1.0f / DEPTH_SCALE;
    projection->m[3][0] = 0.0f;
    projection->m[3][1] = 0.0f;
    projection->m[3][2] = 1.0f;
    projection->m[3][3] = 0.0f;
}

/* Starts a frame: the buffer of texture coordinates is empty again, and the waves move on. */
void TexGen_BeginFrame(void) {
    sTexGens *texGens = &gRdrTexGenMgr;
    u32 time = g_rdr.textureTime;
    u32 i;

    texGens->numTexCoords = 0;
    for (i = 0; i < TEXGEN_WAVES; i++) {
        u32 period = texGens->periods[i];

        texGens->waves[i] = Angle_Cos((time % period) * 65536 / period);
    }
}

/* Makes the texture coordinates of a model for this frame, in a buffer that is used up frame by frame. */
void TexGen_Make(sTexGen *texGen, const sMat33 *rot, const sVec3 *pos) {
    sMat44 *mat = &gRdrTexGenMat;
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sTexGens *texGens = rdr->texGens;
    u32 flags = texGen->flags;
    u32 count = texGen->count;
    const sVec4 *source = texGen->source;
    u32 first = texGen->first;
    sVec4 *texCoords;

    Vu0_LoadMicrocode(Rdr_VU0Mpg);
    TexGen_SetMatrix(mat, texGen, flags, rot, pos, 0, 0.0f);
    texCoords = &texGens->texCoords[half][texGens->numTexCoords];
    texGens->numTexCoords += count;
    if (!rdr->parallaxOn && flags == TEXGEN_PARALLAX) {
        texCoords = NULL;
    } else {
        g_texGenFuncs[flags & TEXGEN_STATE](texCoords, source + first, mat, count);
    }
    texGen->texCoords = texCoords;
}

/* Makes the texture coordinates of a model in the caller's `texCoords`, and not in the buffer of the frame.
   Never called. */
void TexGen_MakeAt(sVec4 *texCoords, sTexGen *texGen, const sMat33 *rot, const sVec3 *pos) {
    sMat44 *mat = &gRdrTexGenMat;
    u32 flags = texGen->flags;
    u32 count = texGen->count;
    const sVec4 *source = texGen->source;
    u32 first = texGen->first;

    Vu0_LoadMicrocode(Rdr_VU0Mpg);
    TexGen_SetMatrix(mat, texGen, flags, rot, pos, 0, 0.0f);
    g_texGenFuncs[flags & TEXGEN_STATE](texCoords, source + first, mat, count);
    texGen->texCoords = texCoords;
}

/* Makes the coordinates of a model with bones. The matrices stay in VU0 for the next ones of the model. */
void TexGen_MakeSkinned(sTexGen *texGen, const sSkelPose *pose, const sSkel *skel, int first) {
    u32 count;
    u32 firstVertex;
    sVec4 *texCoords;
    const sVec4 *source;
    sRdr *rdr = &g_rdr;
    u32 half = rdr->frame & 1;
    sTexGens *texGens = rdr->texGens;
    u32 flags = texGen->flags;

    if (!(flags & (TEXGEN_NORMALS | TEXGEN_POSITIONS))) {
        TexGen_Make(texGen, &pose->rot[0], &pose->pos[0]);
        return;
    }
    count = texGen->count;
    source = texGen->source;
    firstVertex = texGen->first;
    Vu0_LoadMicrocode(Rdr_VU0MpgSkin);
    if (first) {
        TexGen_LoadMatrices(texGen, flags, pose, skel, 0, 0.0f);
    }
    texCoords = &texGens->texCoords[half][texGens->numTexCoords];
    texGens->numTexCoords += count;
    g_texGenSkinFuncs[flags & TEXGEN_STATE](texCoords, source + firstVertex, count);
    texGen->texCoords = texCoords;
}

/* Finds the matrix that makes the texture coordinates of a model. Its last column is all 0, without the usual
   1 at the end. `pProj` and `fov` are not used. */
void TexGen_SetMatrix(sMat44 *mat, const sTexGen *texGen, u32 flags, const sMat33 *rot, const sVec3 *pos,
                      const sVec3 *pProj, f32 fov) {
    switch (flags) {
        case TEXGEN_CAMERA_MAP: {
            sMat33 view;
            const sMat33 *cameraRot = &g_camera->rot;

            Mat33_MulTransposed(&view, rot, cameraRot);
            // From 0 to 1, out of x and y of the normal as the camera sees it
            MAT44_SET_ROW(mat, 0, view.m[0][0] * 0.5f, -view.m[0][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 1, view.m[1][0] * 0.5f, -view.m[1][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 2, view.m[2][0] * 0.5f, -view.m[2][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 3, 0.5f, 0.5f, 0.0f, 0.0f);
            break;
        }
        case TEXGEN_PARALLAX: {
            sVec3 direction;
            f32 u;
            f32 v;

            Vec3_Subtract(&direction, pos, &g_camera->pos);
            Vec3_NormalizeFast(&direction);
            // The coordinates that the model has, moved
            u = direction.x;
            u *= gEnvPlanarScaleX;
            v = -direction.y;
            v *= gEnvPlanarScaleY;
            MAT44_SET_ROW(mat, 0, 1.0f, 0.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 1, 0.0f, 1.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 2, 0.0f, 0.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 3, u, v, 0.0f, 0.0f);
            break;
        }
        case TEXGEN_SCREEN: {
            f32 scaleX;
            f32 scaleY;
            sMat44 transform;
            sMat44 projection;
            sMat33 view;
            sVec3 toPoint;
            sVec3 viewPos;
            const sMat33 *cameraRot = &g_camera->rot;
            const sVec2 *center = &gRdrTexGenMgr.centers[gRdrTexGenMgr.screen];

            Mat33_MulTransposed(&view, rot, cameraRot);
            Vec3_Subtract(&toPoint, pos, &g_camera->pos);
            Vec3_MulMatTransposed(&viewPos, &toPoint, cameraRot);
            scaleX = g_camera->lens.zoom * center->x;
            scaleY = -g_camera->lens.zoom * center->y;
            // To the space of the camera, and from there to the image of the screen
            MAT44_SET_ROW(&transform, 0, view.m[0][0], view.m[0][1], view.m[0][2], 0.0f);
            MAT44_SET_ROW(&transform, 1, view.m[1][0], view.m[1][1], view.m[1][2], 0.0f);
            MAT44_SET_ROW(&transform, 2, view.m[2][0], view.m[2][1], view.m[2][2], 0.0f);
            MAT44_SET_ROW(&transform, 3, viewPos.x, viewPos.y, viewPos.z, 0.0f);
            MAT44_SET_ROW(&projection, 0, scaleX, 0.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(&projection, 1, 0.0f, scaleY, 0.0f, 0.0f);
            MAT44_SET_ROW(&projection, 2, center->x, center->y, 1.0f, 0.0f);
            MAT44_SET_ROW(&projection, 3, 0.0f, 0.0f, 0.0f, 0.0f);
            Mat44_Mul(mat, &transform, &projection);
            break;
        }
        case TEXGEN_SCROLL: {
            u32 period = texGen->period * 1000.0f;
            u32 time = g_rdr.textureTime % period;
            f32 offset = (f32)time / (f32)period;

            MAT44_SET_ROW(mat, 0, 1.0f, 0.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 1, 0.0f, 1.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 2, 0.0f, 0.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 3, offset, 0.0f, 0.0f, 0.0f);
            break;
        }
        case TEXGEN_LIGHT_MAP: {
            sMat33 view;
            sMat33 light;

            Mat33_FromDirection(&light, &g_rdr.lights->directions[0]);
            Mat33_MulTransposed(&view, rot, &light);
            MAT44_SET_ROW(mat, 0, view.m[0][0] * 0.5f, -view.m[0][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 1, view.m[1][0] * 0.5f, -view.m[1][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 2, view.m[2][0] * 0.5f, -view.m[2][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 3, 0.5f, 0.5f, 0.0f, 0.0f);
            break;
        }
        case TEXGEN_HIGHLIGHT: {
            sMat33 view;
            sMat33 light;
            sVec3 halfway;

            Rdr_LightGetShapeSpec(rot, pos, &halfway);
            Mat33_FromDirection(&light, &halfway);
            Mat33_MulTransposed(&view, rot, &light);
            MAT44_SET_ROW(mat, 0, view.m[0][0] * 0.5f, -view.m[0][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 1, view.m[1][0] * 0.5f, -view.m[1][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 2, view.m[2][0] * 0.5f, -view.m[2][1] * 0.5f, 0.0f, 0.0f);
            MAT44_SET_ROW(mat, 3, 0.5f, 0.5f, 0.0f, 0.0f);
            break;
        }
    }
}

/* Finds the matrices of the bones of a model, each as TexGen_SetMatrix() does, and sends them to VU0: always
   at least four. `pProj` and `fov` are not used. */
void TexGen_LoadMatrices(const sTexGen *texGen, u32 flags, const sSkelPose *pose, const sSkel *skel,
                         const sVec3 *pProj, f32 fov) {
    switch (flags) {
        case TEXGEN_CAMERA_MAP: {
            u32 i;
            sMat33 view;
            sMat44 *mat;
            const sMat33 *rot;
            const sMat33 *cameraRot = &g_camera->rot;

            for (i = 0; i < skel->numBones; i++) {
                rot = &pose->rot[i];
                mat = SCRATCH->bones;
                mat += i;
                Mat33_MulTransposed(&view, rot, cameraRot);
                MAT44_SET_ROW(mat, 0, view.m[0][0] * 0.5f, -view.m[0][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 1, view.m[1][0] * 0.5f, -view.m[1][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 2, view.m[2][0] * 0.5f, -view.m[2][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 3, 0.5f, 0.5f, 0.0f, 0.0f);
            }
            if (pose->numBones < 4) {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
            } else {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
            }
            Vu0_SetEnd(&SCRATCH->chain[1]);
            Vu0_SendChain(SCRATCH->chain);
            break;
        }
        case TEXGEN_SCROLL: {
            u32 i;
            sMat44 *mat;
            u32 period = texGen->period * 1000.0f;
            u32 time = g_rdr.textureTime % period;
            f32 offset = (f32)time / (f32)period;

            for (i = 0; i < skel->numBones; i++) {
                mat = SCRATCH->bones;
                mat += i;
                MAT44_SET_ROW(mat, 0, 1.0f, 0.0f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 1, 0.0f, 1.0f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 2, 0.0f, 0.0f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 3, offset, 0.0f, 0.0f, 0.0f);
            }
            if (pose->numBones < 4) {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
            } else {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
            }
            Vu0_SetEnd(&SCRATCH->chain[1]);
            Vu0_SendChain(SCRATCH->chain);
            break;
        }
        case TEXGEN_LIGHT_MAP: {
            u32 i;
            sMat33 view;
            sMat44 *mat;
            const sMat33 *rot;
            sMat33 light;

            // sic: TexGen_SetMatrix() takes the first light
            Mat33_FromDirection(&light, &g_rdr.lights->directions[LIGHT_HALFWAY]);
            for (i = 0; i < skel->numBones; i++) {
                rot = &pose->rot[i];
                mat = SCRATCH->bones;
                mat += i;
                Mat33_MulTransposed(&view, rot, &light);
                MAT44_SET_ROW(mat, 0, view.m[0][0] * 0.5f, -view.m[0][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 1, view.m[1][0] * 0.5f, -view.m[1][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 2, view.m[2][0] * 0.5f, -view.m[2][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 3, 0.5f, 0.5f, 0.0f, 0.0f);
            }
            if (pose->numBones < 4) {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
            } else {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
            }
            Vu0_SetEnd(&SCRATCH->chain[1]);
            Vu0_SendChain(SCRATCH->chain);
            break;
        }
        case TEXGEN_HIGHLIGHT: {
            u32 i;
            sMat33 view;
            sMat44 *mat;
            const sMat33 *rot;
            sMat33 light;
            sVec3 halfway;

            Rdr_LightGetSkinSpec(pose, &halfway);
            Mat33_FromDirection(&light, &halfway);
            for (i = 0; i < skel->numBones; i++) {
                rot = &pose->rot[i];
                mat = SCRATCH->bones;
                mat += i;
                Mat33_MulTransposed(&view, rot, &light);
                MAT44_SET_ROW(mat, 0, view.m[0][0] * 0.5f, -view.m[0][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 1, view.m[1][0] * 0.5f, -view.m[1][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 2, view.m[2][0] * 0.5f, -view.m[2][1] * 0.5f, 0.0f, 0.0f);
                MAT44_SET_ROW(mat, 3, 0.5f, 0.5f, 0.0f, 0.0f);
            }
            if (pose->numBones < 4) {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
            } else {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
            }
            Vu0_SetEnd(&SCRATCH->chain[1]);
            Vu0_SendChain(SCRATCH->chain);
            break;
        }
        case TEXGEN_SCREEN: {
            u32 i;
            f32 scaleX;
            f32 scaleY;
            sMat44 transform;
            sMat44 projection;
            sMat33 view;
            sVec3 viewPos;
            sVec3 bonePos;
            sVec3 offset;
            const sVec3 *pos;
            sMat44 *mat;
            const sMat33 *rot;
            const sVec3 *cameraPos = &g_camera->pos;
            const sMat33 *cameraRot = &g_camera->rot;
            const sVec2 *center = &gRdrTexGenMgr.centers[gRdrTexGenMgr.screen];

            scaleX = g_camera->lens.zoom * center->x;
            scaleY = -g_camera->lens.zoom * center->y;
            MAT44_SET_ROW(&projection, 0, scaleX, 0.0f, 0.0f, 0.0f);
            MAT44_SET_ROW(&projection, 1, 0.0f, scaleY, 0.0f, 0.0f);
            MAT44_SET_ROW(&projection, 2, center->x, center->y, 1.0f, 0.0f);
            MAT44_SET_ROW(&projection, 3, 0.0f, 0.0f, 0.0f, 0.0f);
            for (i = 0; i < skel->numBones; i++) {
                rot = &pose->rot[i];
                pos = &pose->pos[i];
                mat = SCRATCH->bones;
                mat += i;
                Mat33_MulTransposed(&view, rot, cameraRot);
                Vec3_MulMat(&offset, &skel->bones[i].pos, rot);
                Vec3_Subtract(&bonePos, pos, &offset);
                Vec3_OffsetBack(&bonePos, cameraPos);
                Vec3_MulMatTransposed(&viewPos, &bonePos, cameraRot);
                MAT44_SET_ROW(&transform, 0, view.m[0][0], view.m[0][1], view.m[0][2], 0.0f);
                MAT44_SET_ROW(&transform, 1, view.m[1][0], view.m[1][1], view.m[1][2], 0.0f);
                MAT44_SET_ROW(&transform, 2, view.m[2][0], view.m[2][1], view.m[2][2], 0.0f);
                MAT44_SET_ROW(&transform, 3, viewPos.x, viewPos.y, viewPos.z, 0.0f);
                Mat44_Mul(mat, &transform, &projection);
            }
            if (pose->numBones < 4) {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, 4 * 4, 0);
            } else {
                Vu0_SetUnpack(&SCRATCH->chain[0], SCRATCH->bones, pose->numBones * 4, 0);
            }
            Vu0_SetEnd(&SCRATCH->chain[1]);
            Vu0_SendChain(SCRATCH->chain);
            break;
        }
    }
}

// The loops below are assembly in the original: the compiler never gives `addi`, it aligns functions to 8
// bytes and not to 16, and here one half of a block is loaded and stored while VU0 works on the other half.
// At the end they start a last program, which does nothing: a `vcallms` waits for the one before it to end.
// The numbers after `vcallms` are addresses in the microcode of VU0: vutexgen.vsm and vutexgenskin.vsm have
// them.
//
// $4: the vertices, which move on ahead of the stores; $5: how many are left; $8: where the stores are.

// Twelve vertices, in vf1 to vf12 and in vf13 to vf24

#define LOAD_FIRST_12 \
    "lqc2 vf1,0x00($4)\n" \
    "lqc2 vf2,0x10($4)\n" \
    "lqc2 vf3,0x20($4)\n" \
    "lqc2 vf4,0x30($4)\n" \
    "lqc2 vf5,0x40($4)\n" \
    "lqc2 vf6,0x50($4)\n" \
    "lqc2 vf7,0x60($4)\n" \
    "lqc2 vf8,0x70($4)\n" \
    "lqc2 vf9,0x80($4)\n" \
    "lqc2 vf10,0x90($4)\n" \
    "lqc2 vf11,0xA0($4)\n" \
    "lqc2 vf12,0xB0($4)\n"

#define LOAD_SECOND_12 \
    "lqc2 vf13,0xC0($4)\n" \
    "lqc2 vf14,0xD0($4)\n" \
    "lqc2 vf15,0xE0($4)\n" \
    "lqc2 vf16,0xF0($4)\n" \
    "lqc2 vf17,0x100($4)\n" \
    "lqc2 vf18,0x110($4)\n" \
    "lqc2 vf19,0x120($4)\n" \
    "lqc2 vf20,0x130($4)\n" \
    "lqc2 vf21,0x140($4)\n" \
    "lqc2 vf22,0x150($4)\n" \
    "lqc2 vf23,0x160($4)\n" \
    "lqc2 vf24,0x170($4)\n"

#define STORE_FIRST_12 \
    "sqc2 vf1,0x00($8)\n" \
    "sqc2 vf2,0x10($8)\n" \
    "sqc2 vf3,0x20($8)\n" \
    "sqc2 vf4,0x30($8)\n" \
    "sqc2 vf5,0x40($8)\n" \
    "sqc2 vf6,0x50($8)\n" \
    "sqc2 vf7,0x60($8)\n" \
    "sqc2 vf8,0x70($8)\n" \
    "sqc2 vf9,0x80($8)\n" \
    "sqc2 vf10,0x90($8)\n" \
    "sqc2 vf11,0xA0($8)\n" \
    "sqc2 vf12,0xB0($8)\n"

#define STORE_SECOND_12 \
    "sqc2 vf13,0xC0($8)\n" \
    "sqc2 vf14,0xD0($8)\n" \
    "sqc2 vf15,0xE0($8)\n" \
    "sqc2 vf16,0xF0($8)\n" \
    "sqc2 vf17,0x100($8)\n" \
    "sqc2 vf18,0x110($8)\n" \
    "sqc2 vf19,0x120($8)\n" \
    "sqc2 vf20,0x130($8)\n" \
    "sqc2 vf21,0x140($8)\n" \
    "sqc2 vf22,0x150($8)\n" \
    "sqc2 vf23,0x160($8)\n" \
    "sqc2 vf24,0x170($8)\n"

// A w of 1: that of vf31, which is 0, plus 1. The programs do not read it, and leave it in the vertices

#define SET_W_FIRST_4 \
    "vadd.w vf1w,vf31w,vf0w\n" \
    "vadd.w vf2w,vf31w,vf0w\n" \
    "vadd.w vf3w,vf31w,vf0w\n" \
    "vadd.w vf4w,vf31w,vf0w\n"

#define SET_W_SECOND_4 \
    "vadd.w vf5w,vf31w,vf0w\n" \
    "vadd.w vf6w,vf31w,vf0w\n" \
    "vadd.w vf7w,vf31w,vf0w\n" \
    "vadd.w vf8w,vf31w,vf0w\n"

#define SET_W_FIRST_12 \
    SET_W_FIRST_4 \
    SET_W_SECOND_4 \
    "vadd.w vf9w,vf31w,vf0w\n" \
    "vadd.w vf10w,vf31w,vf0w\n" \
    "vadd.w vf11w,vf31w,vf0w\n" \
    "vadd.w vf12w,vf31w,vf0w\n"

#define SET_W_SECOND_12 \
    "vadd.w vf13w,vf31w,vf0w\n" \
    "vadd.w vf14w,vf31w,vf0w\n" \
    "vadd.w vf15w,vf31w,vf0w\n" \
    "vadd.w vf16w,vf31w,vf0w\n" \
    "vadd.w vf17w,vf31w,vf0w\n" \
    "vadd.w vf18w,vf31w,vf0w\n" \
    "vadd.w vf19w,vf31w,vf0w\n" \
    "vadd.w vf20w,vf31w,vf0w\n" \
    "vadd.w vf21w,vf31w,vf0w\n" \
    "vadd.w vf22w,vf31w,vf0w\n" \
    "vadd.w vf23w,vf31w,vf0w\n" \
    "vadd.w vf24w,vf31w,vf0w\n"

// Four vertices, in vf1 to vf4 and in vf5 to vf8

#define LOAD_FIRST_4 \
    "lqc2 vf1,0x00($4)\n" \
    "lqc2 vf2,0x10($4)\n" \
    "lqc2 vf3,0x20($4)\n" \
    "lqc2 vf4,0x30($4)\n"

#define LOAD_SECOND_4 \
    "lqc2 vf5,0x40($4)\n" \
    "lqc2 vf6,0x50($4)\n" \
    "lqc2 vf7,0x60($4)\n" \
    "lqc2 vf8,0x70($4)\n"

#define STORE_FIRST_4 \
    "sqc2 vf1,0x00($8)\n" \
    "sqc2 vf2,0x10($8)\n" \
    "sqc2 vf3,0x20($8)\n" \
    "sqc2 vf4,0x30($8)\n"

#define STORE_SECOND_4 \
    "sqc2 vf5,0x40($8)\n" \
    "sqc2 vf6,0x50($8)\n" \
    "sqc2 vf7,0x60($8)\n" \
    "sqc2 vf8,0x70($8)\n"

// The first byte of each vertex, the address in VU0 of the matrix of its bone, goes to an integer register

#define LOAD_FIRST_4_BONES \
    "lbu $10,0x00($4)\n" \
    "ctc2 $10,vi1\n" \
    "lbu $10,0x10($4)\n" \
    "ctc2 $10,vi2\n" \
    "lbu $10,0x20($4)\n" \
    "ctc2 $10,vi3\n" \
    "lbu $10,0x30($4)\n" \
    "ctc2 $10,vi4\n"

#define LOAD_SECOND_4_BONES \
    "lbu $10,0x40($4)\n" \
    "ctc2 $10,vi5\n" \
    "lbu $10,0x50($4)\n" \
    "ctc2 $10,vi6\n" \
    "lbu $10,0x60($4)\n" \
    "ctc2 $10,vi7\n" \
    "lbu $10,0x70($4)\n" \
    "ctc2 $10,vi8\n"

// ORIGINAL-ASM: Rdr_TexGenST
// Runs VU0 over vertices of a model with one matrix, 24 at a time. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_TexGenST")
    "addiu $8,$4,0\n"
    LOAD_FIRST_12
    "vcallms 0x3A0\n"
    "1:\n"
    LOAD_SECOND_12
    "addiu $4,$4,0x180\n"
    "vcallms 0x520\n"
    STORE_FIRST_12
    "nop\n"
    LOAD_FIRST_12
    "vcallms 0x3A0\n"
    "addi $5,$5,-24\n"
    STORE_SECOND_12
    "bgtz $5,1b\n"
    "addiu $8,$8,0x180\n"
    "vcallms 0xCE0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: func_001B3230
// Runs VU0 over vertices of a model with one matrix, 24 at a time, as Rdr_TexGenST(), but always with the
// program at 0x6A0, and sets the w of every vertex to 1 first. That program works only on the first twelve of
// the 24: nothing else is done to the others.
__asm__(
    ASM_FUNCTION("func_001B3230")
    "la $2,g_vec4Zero\n"
    "addiu $8,$4,0\n"
    "lqc2 vf31,0($2)\n"
    LOAD_FIRST_12
    SET_W_FIRST_12
    "vcallms 0x6A0\n"
    "1:\n"
    LOAD_SECOND_12
    SET_W_SECOND_12
    "addiu $4,$4,0x180\n"
    "vcallms 0x6A0\n"
    STORE_FIRST_12
    "nop\n"
    LOAD_FIRST_12
    SET_W_FIRST_12
    "vcallms 0x6A0\n"
    "addi $5,$5,-24\n"
    STORE_SECOND_12
    "bgtz $5,1b\n"
    "addiu $8,$8,0x180\n"
    "vcallms 0xCE0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: Rdr_TexGenSTQ
// Runs VU0 over vertices of a model with one matrix, 24 at a time, as Rdr_TexGenST(), with the programs at
// 0x6A0 and 0x9C0 by turns. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_TexGenSTQ")
    "addiu $8,$4,0\n"
    LOAD_FIRST_12
    "vcallms 0x6A0\n"
    "1:\n"
    LOAD_SECOND_12
    "addiu $4,$4,0x180\n"
    "vcallms 0x9C0\n"
    STORE_FIRST_12
    "nop\n"
    LOAD_FIRST_12
    "vcallms 0x6A0\n"
    "addi $5,$5,-24\n"
    STORE_SECOND_12
    "bgtz $5,1b\n"
    "addiu $8,$8,0x180\n"
    "vcallms 0xCE0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: Rdr_TexGenSkinST
// Runs VU0 over vertices of a model with bones, eight at a time. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_TexGenSkinST")
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x000\n"
    "1:\n"
    LOAD_SECOND_4
    LOAD_SECOND_4_BONES
    "addiu $4,$4,0x80\n"
    "vcallms 0x0C0\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x000\n"
    "addi $5,$5,-8\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x80\n"
    "vcallms 0x4A0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: func_001B35F0
// Runs VU0 over vertices of a model with bones, eight at a time, as Rdr_TexGenSkinST(), but always with the
// program at 0x180, and sets the w of every vertex to 1 first. That program works only on the first four of
// the eight: nothing else is done to the others.
__asm__(
    ASM_FUNCTION("func_001B35F0")
    "la $2,g_vec4Zero\n"
    "addiu $8,$4,0\n"
    "lqc2 vf31,0($2)\n"
    LOAD_FIRST_4
    SET_W_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x180\n"
    "1:\n"
    LOAD_SECOND_4
    SET_W_SECOND_4
    LOAD_SECOND_4_BONES
    "addiu $4,$4,0x80\n"
    "vcallms 0x180\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    SET_W_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x180\n"
    "addi $5,$5,-8\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x80\n"
    "vcallms 0x4A0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

// ORIGINAL-ASM: Rdr_TexGenSkinSTQ
// Runs VU0 over vertices of a model with bones, eight at a time, as Rdr_TexGenSkinST(), with the programs at
// 0x180 and 0x310 by turns. (prototype name)
__asm__(
    ASM_FUNCTION("Rdr_TexGenSkinSTQ")
    "addiu $8,$4,0\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x180\n"
    "1:\n"
    LOAD_SECOND_4
    LOAD_SECOND_4_BONES
    "addiu $4,$4,0x80\n"
    "vcallms 0x310\n"
    STORE_FIRST_4
    "nop\n"
    LOAD_FIRST_4
    LOAD_FIRST_4_BONES
    "vcallms 0x180\n"
    "addi $5,$5,-8\n"
    STORE_SECOND_4
    "bgtz $5,1b\n"
    "addiu $8,$8,0x80\n"
    "vcallms 0x4A0\n"
    "jr $31\n"
    "nop\n"
    ASM_END
);

/* Runs VU0 over vertices of a model with one matrix. (prototype name) */
void Rdr_TexGen(sVec4 *texCoords, const sVec4 *source, const sMat44 *mat, u32 count) {
    VU0_LOAD_TEXGEN_MATRIX(mat);
    Vu0_TransformBlocks(texCoords, source, count, 0, Rdr_TexGenST, TEXGEN_BLOCK_QWC);
}

/* Rdr_TexGen() with the program func_001B3230(). Never called, and not in the prototype. */
void func_001B3830(sVec4 *texCoords, const sVec4 *source, const sMat44 *mat, u32 count) {
    VU0_LOAD_TEXGEN_MATRIX(mat);
    Vu0_TransformBlocks(texCoords, source, count, 0, func_001B3230, TEXGEN_BLOCK_QWC);
}

/* Rdr_TexGen() with the program Rdr_TexGenSTQ(). (prototype name) */
void Rdr_TexGenH(sVec4 *texCoords, const sVec4 *source, const sMat44 *mat, u32 count) {
    VU0_LOAD_TEXGEN_MATRIX(mat);
    Vu0_TransformBlocks(texCoords, source, count, 0, Rdr_TexGenSTQ, TEXGEN_BLOCK_QWC);
}

/* Runs VU0 over vertices of a model with bones. (prototype name) */
void Rdr_TexGenSkin(sVec4 *texCoords, const sVec4 *source, u32 count) {
    Vu0_Transform(texCoords, source, count, 0, Rdr_TexGenSkinST);
}

/* Rdr_TexGenSkin() with the program func_001B35F0(). Never called, and not in the prototype. */
void func_001B38D8(sVec4 *texCoords, const sVec4 *source, u32 count) {
    Vu0_Transform(texCoords, source, count, 0, func_001B35F0);
}

/* Rdr_TexGenSkin() with the program Rdr_TexGenSkinSTQ(). (prototype name) */
void Rdr_TexGenSkinH(sVec4 *texCoords, const sVec4 *source, u32 count) {
    Vu0_Transform(texCoords, source, count, 0, Rdr_TexGenSkinSTQ);
}
