// mat.h -- 3x3 matrices
//
// The names follow IOPVec3_MulMat and IOPMat33_Transpose, of the game's IOP module; the rest is invented.

#ifndef MAT_H
#define MAT_H

#include "common.h"
#include "vec.h"

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} sVec4;

// A sVec3 in a quadword, for the DMA and the VUs. Invented name.
typedef struct {
    sVec3 xyz;
    f32   w;
} sVec3Quad;

typedef struct {
    f32 m[2][2];
} sMat22;                                   // (prototype name)

typedef union {
    f32   m[3][3];
    sVec3 rows[3];
} sMat33;

// A 3x3 matrix with a translation after it (prototype name)
typedef union {
    f32 m[4][3];
    struct {
        sMat33 rot;
        sVec3  pos;
    };
} sMat43;

typedef struct {
    f32 m[4][4];
} sMat44;

#define MAT44_SET_ROW(mat, row, a, b, c, d) { \
    (mat)->m[row][0] = (a); \
    (mat)->m[row][1] = (b); \
    (mat)->m[row][2] = (c); \
    (mat)->m[row][3] = (d); \
}

// Not a struct assignment in the original: it copies one float at a time.
static inline void Mat33_Copy(sMat33 *dest, const sMat33 *src) {
    dest->m[0][0] = src->m[0][0];
    dest->m[0][1] = src->m[0][1];
    dest->m[0][2] = src->m[0][2];
    dest->m[1][0] = src->m[1][0];
    dest->m[1][1] = src->m[1][1];
    dest->m[1][2] = src->m[1][2];
    dest->m[2][0] = src->m[2][0];
    dest->m[2][1] = src->m[2][1];
    dest->m[2][2] = src->m[2][2];
}

// Lays on the ground what is drawn in the plane of x and y: its z points up
static inline void Mat33_SetFlat(sMat33 *mat) {
    mat->m[0][0] = 1.0f;
    mat->m[0][1] = 0.0f;
    mat->m[0][2] = 0.0f;
    mat->m[1][0] = 0.0f;
    mat->m[1][1] = 0.0f;
    mat->m[1][2] = -1.0f;
    mat->m[2][0] = 0.0f;
    mat->m[2][1] = 1.0f;
    mat->m[2][2] = 0.0f;
}

static inline void Mat33_SetIdentity(sMat33 *mat) {
    mat->m[0][0] = 1.0f;
    mat->m[0][1] = 0.0f;
    mat->m[0][2] = 0.0f;
    mat->m[1][0] = 0.0f;
    mat->m[1][1] = 1.0f;
    mat->m[1][2] = 0.0f;
    mat->m[2][0] = 0.0f;
    mat->m[2][1] = 0.0f;
    mat->m[2][2] = 1.0f;
}

// About the vertical
static inline void Mat33_SetRotationY(sMat33 *mat, u16 angle) {
    f32 sine = Angle_Sin(angle);
    f32 cosine = Angle_Cos(angle);

    mat->m[0][0] = cosine;
    mat->m[0][1] = 0.0f;
    mat->m[0][2] = -sine;
    mat->m[1][0] = 0.0f;
    mat->m[1][1] = 1.0f;
    mat->m[1][2] = 0.0f;
    mat->m[2][0] = sine;
    mat->m[2][1] = 0.0f;
    mat->m[2][2] = cosine;
}

// Not a struct assignment in the original either
static inline void Vec3_Set(sVec3 *v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void Vec4_Set(sVec4 *v, f32 x, f32 y, f32 z, f32 w) {
    v->x = x;
    v->y = y;
    v->z = z;
    v->w = w;
}

static inline void Vec4_Copy(sVec4 *to, const sVec4 *from) {
    *to = *from;
}

// About the axis of the first row, then of the second and then of the third
static inline void Mat33_SetAngles(sMat33 *mat, u16 pitch, u16 yaw, u16 roll) {
    f32 cosPitch = Angle_Cos(pitch);
    f32 sinPitch = Angle_Sin(pitch);
    f32 cosYaw = Angle_Cos(yaw);
    f32 sinYaw = Angle_Sin(yaw);
    f32 cosRoll = Angle_Cos(roll);
    f32 sinRoll = Angle_Sin(roll);

    mat->m[0][0] = cosYaw * cosRoll;
    mat->m[0][1] = cosYaw * sinRoll;
    mat->m[0][2] = -sinYaw;
    mat->m[1][0] = -sinRoll * cosPitch + sinPitch * sinYaw * cosRoll;
    mat->m[1][1] = cosPitch * cosRoll + sinPitch * sinYaw * sinRoll;
    mat->m[1][2] = sinPitch * cosYaw;
    mat->m[2][0] = sinPitch * sinRoll + cosPitch * sinYaw * cosRoll;
    mat->m[2][1] = -sinPitch * cosRoll + cosPitch * sinYaw * sinRoll;
    mat->m[2][2] = cosPitch * cosYaw;
}

static inline void Vec3_Add(sVec3 *out, const sVec3 *a, const sVec3 *b) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

// b x a, in fact
static inline void Vec3_Cross(sVec3 *out, const sVec3 *a, const sVec3 *b) {
    out->x = a->z * b->y - a->y * b->z;
    out->y = a->x * b->z - a->z * b->x;
    out->z = a->y * b->x - a->x * b->y;
}

static inline void Vec3_Scale(sVec3 *out, const sVec3 *v, f32 scale) {
    out->x = v->x * scale;
    out->y = v->y * scale;
    out->z = v->z * scale;
}

// Vec3_NormalizeFast() to another vector
static inline void Vec3_SetNormalizedFast(sVec3 *out, const sVec3 *v) {
    Vec3_Scale(out, v, Vec3_GetInverseLength(v));
}

static inline void Vec3_Offset(sVec3 *v, const sVec3 *offset) {
    v->x += offset->x;
    v->y += offset->y;
    v->z += offset->z;
}

// Vec3_Offset() the other way
static inline void Vec3_OffsetBack(sVec3 *v, const sVec3 *offset) {
    v->x -= offset->x;
    v->y -= offset->y;
    v->z -= offset->z;
}

static inline int Vec3_IsEqual(const sVec3 *a, const sVec3 *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

static inline f32 Vec3_Dot(const sVec3 *a, const sVec3 *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

// out = v * mat: from the space of the rows to the one they are written in
static inline void Vec3_MulMat(sVec3 *out, const sVec3 *v, const sMat33 *mat) {
    out->x = v->x * mat->m[0][0] + v->y * mat->m[1][0] + v->z * mat->m[2][0];
    out->y = v->x * mat->m[0][1] + v->y * mat->m[1][1] + v->z * mat->m[2][1];
    out->z = v->x * mat->m[0][2] + v->y * mat->m[1][2] + v->z * mat->m[2][2];
}

// out = v * mat, with the translation of `mat`: the place of a point, and not a direction
static inline void Vec3_MulMat43(sVec3 *out, const sVec3 *v, const sMat43 *mat) {
    out->x = v->x * mat->m[0][0] + v->y * mat->m[1][0] + v->z * mat->m[2][0] + mat->m[3][0];
    out->y = v->x * mat->m[0][1] + v->y * mat->m[1][1] + v->z * mat->m[2][1] + mat->m[3][1];
    out->z = v->x * mat->m[0][2] + v->y * mat->m[1][2] + v->z * mat->m[2][2] + mat->m[3][2];
}

// out = mat * v: the way back, when the rows are orthonormal
static inline void Vec3_MulMatTransposed(sVec3 *out, const sVec3 *v, const sMat33 *mat) {
    out->x = v->x * mat->m[0][0] + v->y * mat->m[0][1] + v->z * mat->m[0][2];
    out->y = v->x * mat->m[1][0] + v->y * mat->m[1][1] + v->z * mat->m[1][2];
    out->z = v->x * mat->m[2][0] + v->y * mat->m[2][1] + v->z * mat->m[2][2];
}

// out = a * transposed b
static inline void Mat33_MulTransposed(sMat33 *out, const sMat33 *a, const sMat33 *b) {
    out->m[0][0] = a->m[0][0] * b->m[0][0] + a->m[0][1] * b->m[0][1] + a->m[0][2] * b->m[0][2];
    out->m[0][1] = a->m[0][0] * b->m[1][0] + a->m[0][1] * b->m[1][1] + a->m[0][2] * b->m[1][2];
    out->m[0][2] = a->m[0][0] * b->m[2][0] + a->m[0][1] * b->m[2][1] + a->m[0][2] * b->m[2][2];
    out->m[1][0] = a->m[1][0] * b->m[0][0] + a->m[1][1] * b->m[0][1] + a->m[1][2] * b->m[0][2];
    out->m[1][1] = a->m[1][0] * b->m[1][0] + a->m[1][1] * b->m[1][1] + a->m[1][2] * b->m[1][2];
    out->m[1][2] = a->m[1][0] * b->m[2][0] + a->m[1][1] * b->m[2][1] + a->m[1][2] * b->m[2][2];
    out->m[2][0] = a->m[2][0] * b->m[0][0] + a->m[2][1] * b->m[0][1] + a->m[2][2] * b->m[0][2];
    out->m[2][1] = a->m[2][0] * b->m[1][0] + a->m[2][1] * b->m[1][1] + a->m[2][2] * b->m[1][2];
    out->m[2][2] = a->m[2][0] * b->m[2][0] + a->m[2][1] * b->m[2][1] + a->m[2][2] * b->m[2][2];
}

// out = transposed a * b
static inline void Mat33_TransposedMul(sMat33 *out, const sMat33 *a, const sMat33 *b) {
    out->m[0][0] = a->m[0][0] * b->m[0][0] + a->m[1][0] * b->m[1][0] + a->m[2][0] * b->m[2][0];
    out->m[0][1] = a->m[0][0] * b->m[0][1] + a->m[1][0] * b->m[1][1] + a->m[2][0] * b->m[2][1];
    out->m[0][2] = a->m[0][0] * b->m[0][2] + a->m[1][0] * b->m[1][2] + a->m[2][0] * b->m[2][2];
    out->m[1][0] = a->m[0][1] * b->m[0][0] + a->m[1][1] * b->m[1][0] + a->m[2][1] * b->m[2][0];
    out->m[1][1] = a->m[0][1] * b->m[0][1] + a->m[1][1] * b->m[1][1] + a->m[2][1] * b->m[2][1];
    out->m[1][2] = a->m[0][1] * b->m[0][2] + a->m[1][1] * b->m[1][2] + a->m[2][1] * b->m[2][2];
    out->m[2][0] = a->m[0][2] * b->m[0][0] + a->m[1][2] * b->m[1][0] + a->m[2][2] * b->m[2][0];
    out->m[2][1] = a->m[0][2] * b->m[0][1] + a->m[1][2] * b->m[1][1] + a->m[2][2] * b->m[2][1];
    out->m[2][2] = a->m[0][2] * b->m[0][2] + a->m[1][2] * b->m[1][2] + a->m[2][2] * b->m[2][2];
}

// out = a * b
static inline void Mat44_Mul(sMat44 *out, const sMat44 *a, const sMat44 *b) {
    out->m[0][0] = a->m[0][0] * b->m[0][0] + a->m[0][1] * b->m[1][0] + a->m[0][2] * b->m[2][0]
                   + a->m[0][3] * b->m[3][0];
    out->m[0][1] = a->m[0][0] * b->m[0][1] + a->m[0][1] * b->m[1][1] + a->m[0][2] * b->m[2][1]
                   + a->m[0][3] * b->m[3][1];
    out->m[0][2] = a->m[0][0] * b->m[0][2] + a->m[0][1] * b->m[1][2] + a->m[0][2] * b->m[2][2]
                   + a->m[0][3] * b->m[3][2];
    out->m[0][3] = a->m[0][0] * b->m[0][3] + a->m[0][1] * b->m[1][3] + a->m[0][2] * b->m[2][3]
                   + a->m[0][3] * b->m[3][3];
    out->m[1][0] = a->m[1][0] * b->m[0][0] + a->m[1][1] * b->m[1][0] + a->m[1][2] * b->m[2][0]
                   + a->m[1][3] * b->m[3][0];
    out->m[1][1] = a->m[1][0] * b->m[0][1] + a->m[1][1] * b->m[1][1] + a->m[1][2] * b->m[2][1]
                   + a->m[1][3] * b->m[3][1];
    out->m[1][2] = a->m[1][0] * b->m[0][2] + a->m[1][1] * b->m[1][2] + a->m[1][2] * b->m[2][2]
                   + a->m[1][3] * b->m[3][2];
    out->m[1][3] = a->m[1][0] * b->m[0][3] + a->m[1][1] * b->m[1][3] + a->m[1][2] * b->m[2][3]
                   + a->m[1][3] * b->m[3][3];
    out->m[2][0] = a->m[2][0] * b->m[0][0] + a->m[2][1] * b->m[1][0] + a->m[2][2] * b->m[2][0]
                   + a->m[2][3] * b->m[3][0];
    out->m[2][1] = a->m[2][0] * b->m[0][1] + a->m[2][1] * b->m[1][1] + a->m[2][2] * b->m[2][1]
                   + a->m[2][3] * b->m[3][1];
    out->m[2][2] = a->m[2][0] * b->m[0][2] + a->m[2][1] * b->m[1][2] + a->m[2][2] * b->m[2][2]
                   + a->m[2][3] * b->m[3][2];
    out->m[2][3] = a->m[2][0] * b->m[0][3] + a->m[2][1] * b->m[1][3] + a->m[2][2] * b->m[2][3]
                   + a->m[2][3] * b->m[3][3];
    out->m[3][0] = a->m[3][0] * b->m[0][0] + a->m[3][1] * b->m[1][0] + a->m[3][2] * b->m[2][0]
                   + a->m[3][3] * b->m[3][0];
    out->m[3][1] = a->m[3][0] * b->m[0][1] + a->m[3][1] * b->m[1][1] + a->m[3][2] * b->m[2][1]
                   + a->m[3][3] * b->m[3][1];
    out->m[3][2] = a->m[3][0] * b->m[0][2] + a->m[3][1] * b->m[1][2] + a->m[3][2] * b->m[2][2]
                   + a->m[3][3] * b->m[3][2];
    out->m[3][3] = a->m[3][0] * b->m[0][3] + a->m[3][1] * b->m[1][3] + a->m[3][2] * b->m[2][3]
                   + a->m[3][3] * b->m[3][3];
}

// The third row is the direction, which has to be of length 1. The first is level and at a right angle to it.
// The second is at a right angle to both, and points down: a camera turns it over
static inline void Mat33_FromDirection(sMat33 *mat, const sVec3 *direction) {
    mat->m[2][0] = direction->x;
    mat->m[2][1] = direction->y;
    mat->m[2][2] = direction->z;
    if (Float_Abs(direction->x * direction->x + direction->z * direction->z) > VEC_EPSILON) {
        f32 scale = Float_InvertSqrt(direction->x * direction->x + direction->z * direction->z);

        mat->m[0][0] = scale * direction->z;
        mat->m[0][1] = 0.0f;
        mat->m[0][2] = scale * -direction->x;
    } else {
        mat->m[0][0] = 1.0f;
        mat->m[0][1] = 0.0f;
        mat->m[0][2] = 0.0f;
    }
    Vec3_Cross(&mat->rows[1], &mat->rows[2], &mat->rows[0]);
}

extern sMat33 g_mat33Identity;

// out = a * b
static inline void Mat33_Mul(sMat33 *out, const sMat33 *a, const sMat33 *b) {
    out->m[0][0] = a->m[0][0] * b->m[0][0] + a->m[0][1] * b->m[1][0] + a->m[0][2] * b->m[2][0];
    out->m[0][1] = a->m[0][0] * b->m[0][1] + a->m[0][1] * b->m[1][1] + a->m[0][2] * b->m[2][1];
    out->m[0][2] = a->m[0][0] * b->m[0][2] + a->m[0][1] * b->m[1][2] + a->m[0][2] * b->m[2][2];
    out->m[1][0] = a->m[1][0] * b->m[0][0] + a->m[1][1] * b->m[1][0] + a->m[1][2] * b->m[2][0];
    out->m[1][1] = a->m[1][0] * b->m[0][1] + a->m[1][1] * b->m[1][1] + a->m[1][2] * b->m[2][1];
    out->m[1][2] = a->m[1][0] * b->m[0][2] + a->m[1][1] * b->m[1][2] + a->m[1][2] * b->m[2][2];
    out->m[2][0] = a->m[2][0] * b->m[0][0] + a->m[2][1] * b->m[1][0] + a->m[2][2] * b->m[2][0];
    out->m[2][1] = a->m[2][0] * b->m[0][1] + a->m[2][1] * b->m[1][1] + a->m[2][2] * b->m[2][1];
    out->m[2][2] = a->m[2][0] * b->m[0][2] + a->m[2][1] * b->m[1][2] + a->m[2][2] * b->m[2][2];
}

#endif
