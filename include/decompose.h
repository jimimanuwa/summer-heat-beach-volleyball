// decompose.h -- splits a matrix into translation, rotation and stretch
//
// From "Polar Matrix Decomposition" by Ken Shoemake, in Graphics Gems IV: the names and types are those of
// the published Decompose.h.

#ifndef DECOMPOSE_H
#define DECOMPOSE_H

#include "mat.h"
#include "quat.h"

typedef struct {
    float x;
    float y;
    float z;
    float w;
} Quat;

enum QuatPart { X, Y, Z, W };

typedef Quat HVect;                         // homogeneous 3D vector
typedef float HMatrix[4][4];                // for column vectors: the translation is in the last column

typedef struct {
    HVect t;                                // translation
    Quat  q;                                // rotation
    Quat  u;                                // rotation of the axes of the stretch
    HVect k;                                // stretch along each axis
    float f;                                // sign of the determinant
} AffineParts;

// AffineParts in the types of the game. The names from here on are invented.
typedef struct {
    sVec3 translation;
    sQuat rotation;
    sQuat stretchRotation;
    sVec3 stretch;
    f32   sign;
} sDecomposed;

void Mat43_Decompose(sDecomposed *out, const sMat43 *mat);
void Mat44_Decompose(sDecomposed *out, const sMat44 *mat);

float polar_decomp(HMatrix M, HMatrix Q, HMatrix S);
HVect spect_decomp(HMatrix S, HMatrix U);
Quat snuggle(Quat q, HVect *k);
void decomp_affine(HMatrix A, AffineParts *parts);
void invert_affine(AffineParts *parts, AffineParts *inverse);

#endif
