// light.h -- colors of lit vertices

#ifndef LIGHT_H
#define LIGHT_H

#include "common.h"
#include "mat.h"
#include "skel.h"
#include "vec.h"

#define LIGHT_HALFWAY       2               // in the middle between the light and the camera: a highlight
#define LIGHT_AMBIENT       3               // has a color but no direction
#define MAX_LIGHTS          5               // the last one is not used

// Invented name
typedef struct {
    sMat44    matrix;                       // columns: the directions, in the space of the model
    sVec3Quad matrixColors[4];              // the color of the light of each column
    sVec3     directions[MAX_LIGHTS];       // to the lights
    sVec3     colors[MAX_LIGHTS];
    u32      *vertexColors[2];              // for each of the two frames
    u32       numColors;                    // used in the one of this frame
    u32       rgbIdxLast;                   // numKeptColors at the start of the frame (prototype name)
    u32       numKeptColors;                // the same when the models light in turns: both are used as one
    int       specOn;                       // the last model has a highlight (prototype name)
} sLights;

// The middle of the directions to the camera and to the light, of length 1. The second is for a skin.
void Rdr_LightGetShapeSpec(const sMat33 *rot, const sVec3 *pos, sVec3 *out);
void Rdr_LightGetSkinSpec(const sSkelPose *pose, sVec3 *out);
void Rdr_LightSetShape(const sMat33 *rot, const sVec3 *pos, int highlight);   // turns the lights to the model
void Rdr_LightSetSkin(const sSkelPose *pose, const sSkel *skel, int highlight);  // the same for skins
// The colors of the normals of a model. Those with a highlight come first; with bones, those of one bone come
// before the pairs, and each of the two groups has those with a highlight first.
void Rdr_LightSkin(u32 *colors, const sVec3Quad *normals, u32 numShiny, u32 numDull, u32 numShinyPairs,
                   u32 numDullPairs);
void Rdr_Light(u32 *colors, const sVec3Quad *normals, u32 numShiny, u32 numDull);
void Rdr_LightSet(int light, const sVec3 *direction, u8 red, u8 green, u8 blue);
void Rdr_SetGlobalAmbCol(f32 red, f32 green, f32 blue);

#endif
