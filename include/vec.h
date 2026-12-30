// vec.h -- vectors and angles (every name here is invented)
//
// The court is the plane of x and z, so a sVec2 taken from a position holds its x and z.

#ifndef VEC_H
#define VEC_H

#include "common.h"
#include "libc.h"

#define ANGLE_PER_RADIAN    (65536.0f / (2.0f * 3.14159265f))
#define VEC_EPSILON         0.0001f
#define ANGLE_COS           16384           // a quarter of a turn: what makes a cosine out of a sine

typedef struct {
    f32 x;
    f32 y;
} sVec2;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
} sVec3;

extern f32 g_sinTable[65536];               // a full turn. Not `const`: the compiler
                                            // orders loads of it after stores
extern sVec3 g_vec3Zero;

void Vec_Init(void);                        // fills the tables

// The rule for the next two: they are what the game calls, and not fabsf() and sqrtf(), in every place that
// can be compared with the prototype. The one exception is the root inside Float_InvertSqrt().
static inline f32 Float_Abs(f32 x) {
    return fabsf(x);
}

static inline f32 Float_Sqrt(f32 x) {
    return sqrtf(x);
}

static inline f32 Float_Invert(f32 x) {
    return 1.0f / x;
}

static inline f32 Float_InvertSqrt(f32 x) {
    return 1.0f / sqrtf(x);
}

static inline f32 Float_Square(f32 x) {
    return x * x;
}

// Without its fraction. The number must not be negative
static inline u32 Float_ToInt(f32 x) {
    return x;
}

static inline f32 Angle_Sin(u16 angle) {
    return g_sinTable[angle];
}

static inline f32 Angle_Cos(u16 angle) {
    return g_sinTable[(u16)(angle + ANGLE_COS)];
}

static inline f32 Angle_Tangent(u16 angle) {
    return Angle_Sin(angle) / Angle_Cos(angle);
}

static inline void Vec2_SetDirection(sVec2 *v, u16 angle) {
    v->x = Angle_Sin(angle);
    v->y = Angle_Cos(angle);
}

// Degrees to an angle, for a constant: Angle_FromDegrees() leaves a test of the divisor in the code
#define DEGREES(degrees)    ((degrees) * 65536 / 360)

static inline u32 Angle_FromDegrees(u32 degrees) {
    return degrees * 65536 / 360;
}

static inline u16 Angle_FromRadians(f32 radians) {
    return radians * ANGLE_PER_RADIAN;
}

static inline u16 Angle_FromCosine(f32 cosine) {
    return acosf(cosine) * ANGLE_PER_RADIAN;
}

static inline f32 Degrees_ToRadians(f32 degrees) {
    return degrees * (3.14159265f / 180.0f);
}

static inline void Vec3_Copy(sVec3 *to, const sVec3 *from) {
    *to = *from;
}

static inline void Vec2_Copy(sVec2 *to, const sVec2 *from) {
    *to = *from;
}

static inline void Vec2_Set(sVec2 *v, f32 x, f32 y) {
    v->x = x;
    v->y = y;
}

static inline void Vec3_Subtract(sVec3 *result, const sVec3 *a, const sVec3 *b) {
    result->x = a->x - b->x;
    result->y = a->y - b->y;
    result->z = a->z - b->z;
}

static inline void Vec3_ScaleBy(sVec3 *v, f32 scale) {
    v->x *= scale;
    v->y *= scale;
    v->z *= scale;
}

// With the square root of the FPU, in single precision. Call Vec3_GetLength()
static inline f32 Vec3_GetLengthFast(const sVec3 *v) {
    return Float_Sqrt(v->x * v->x + v->y * v->y + v->z * v->z);
}

// The length that the game uses: the fast one
static inline f32 Vec3_GetLength(const sVec3 *v) {
    return Vec3_GetLengthFast(v);
}

// With the square root of the C library, in double precision. Slow: only two places use it
static inline f32 Vec3_GetLengthExact(const sVec3 *v) {
    return sqrt(v->x * v->x + v->y * v->y + v->z * v->z);
}

static inline f32 Vec3_GetLengthSquared(const sVec3 *v) {
    return v->x * v->x + v->y * v->y + v->z * v->z;
}

static inline f32 Vec3_GetInverseLength(const sVec3 *v) {
    return Float_Invert(Vec3_GetLength(v));
}

// The vector must not be null
static inline void Vec3_NormalizeFast(sVec3 *v) {
    Vec3_ScaleBy(v, Vec3_GetInverseLength(v));
}

static inline void Vec2_Subtract(sVec2 *out, const sVec2 *a, const sVec2 *b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
}

static inline void Vec2_Offset(sVec2 *v, const sVec2 *offset) {
    v->x += offset->x;
    v->y += offset->y;
}

// Vec2_Offset() the other way
static inline void Vec2_OffsetBack(sVec2 *v, const sVec2 *offset) {
    v->x -= offset->x;
    v->y -= offset->y;
}

static inline void Vec2_Scale(sVec2 *out, const sVec2 *v, f32 scale) {
    out->x = v->x * scale;
    out->y = v->y * scale;
}

static inline void Vec2_ScaleBy(sVec2 *v, f32 scale) {
    v->x *= scale;
    v->y *= scale;
}

// Call Vec2_GetLength(): see the lengths of a sVec3, above
static inline f32 Vec2_GetLengthFast(const sVec2 *v) {
    return Float_Sqrt(v->x * v->x + v->y * v->y);
}

static inline f32 Vec2_GetLength(const sVec2 *v) {
    return Vec2_GetLengthFast(v);
}

static inline f32 Vec2_GetLengthSquared(const sVec2 *v) {
    return v->x * v->x + v->y * v->y;
}

static inline f32 Vec2_GetInverseLength(const sVec2 *v) {
    return Float_Invert(Vec2_GetLength(v));
}

// The vector must not be null
static inline void Vec2_NormalizeFast(sVec2 *v) {
    Vec2_ScaleBy(v, Vec2_GetInverseLength(v));
}

static inline f32 Vec2_Dot(const sVec2 *a, const sVec2 *b) {
    return a->x * b->x + a->y * b->y;
}

// Of a direction: 0 is that of z
static inline u16 Angle_Get(f32 x, f32 z) {
    return (int)(atan2f(x, z) * ANGLE_PER_RADIAN);
}

// More than 0 if b is on one side of a, less if it is on the other
static inline f32 Vec2_Cross(const sVec2 *a, const sVec2 *b) {
    return a->y * b->x - a->x * b->y;
}

static inline void Vec2_Rotate(sVec2 *v, u16 angle) {
    if (angle != 0) {
        f32 cosine = Angle_Cos(angle);
        f32 sine = Angle_Sin(angle);
        f32 x = v->x;
        f32 y = v->y;

        v->x = x * cosine - y * sine;
        v->y = y * cosine + x * sine;
    }
}

static inline void Vec3_RotateX(sVec3 *v, u16 angle) {
    if (angle != 0) {
        f32 sine = Angle_Sin(angle);
        f32 cosine = Angle_Cos(angle);
        f32 y = v->y * cosine - v->z * sine;
        f32 z = v->z * cosine + v->y * sine;

        v->y = y;
        v->z = z;
    }
}

static inline void Vec3_RotateY(sVec3 *v, u16 angle) {
    if (angle != 0) {
        f32 cosine = Angle_Cos(angle);
        f32 sine = Angle_Sin(angle);
        f32 z = v->z * cosine - v->x * sine;

        v->x = v->x * cosine + v->z * sine;
        v->z = z;
    }
}

// Also gives the length. A vector too short to have a direction is left alone, and so is `length`.
static inline void Vec2_Normalize(sVec2 *v, f32 *length) {
    if (Float_Abs(v->x) > VEC_EPSILON || Float_Abs(v->y) > VEC_EPSILON) {
        f32 scale;

        *length = Float_Sqrt(v->x * v->x + v->y * v->y);
        scale = 1.0f / *length;
        v->x *= scale;
        v->y *= scale;
    }
}

// Angle 0 is the direction of y
static inline void Vec2_SetPolar(sVec2 *v, f32 length, u16 angle) {
    v->x = 0.0f;
    v->y = length;
    if (angle != 0) {
        v->x = -(length * g_sinTable[angle]);
        v->y = length * g_sinTable[(u16)(angle + ANGLE_COS)];
    }
}

#endif
