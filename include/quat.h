// quat.h -- rotations as quaternions (every name is invented)

#ifndef QUAT_H
#define QUAT_H

#include "common.h"
#include "libc.h"
#include "mat.h"

typedef struct {
    f32 w;
    f32 x;
    f32 y;
    f32 z;
} sQuat;

extern int gaQtnNxt[3];                     // the axis after each one: 1, 2, 0

static inline void Quat_Set(sQuat *quat, f32 w, f32 x, f32 y, f32 z) {
    quat->w = w;
    quat->x = x;
    quat->y = y;
    quat->z = z;
}

static inline void Quat_Copy(sQuat *to, const sQuat *from) {
    to->w = from->w;
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

// The turn by `angle` (65536 is a whole turn) about an axis, which has to be of length 1
static inline void Quat_SetAxisAngle(sQuat *quat, const sVec3 *axis, int angle) {
    f32 sine = Angle_Sin(angle >> 1);

    quat->w = Angle_Cos(angle >> 1);
    quat->x = axis->x * sine;
    quat->y = axis->y * sine;
    quat->z = axis->z * sine;
}

// out = a * b. `out` must be neither.
static inline void Quat_Mul(sQuat *out, const sQuat *a, const sQuat *b) {
    out->w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    out->x = a->w * b->x + a->x * b->w + a->y * b->z - a->z * b->y;
    out->y = a->w * b->y + a->y * b->w + a->z * b->x - a->x * b->z;
    out->z = a->w * b->z + a->z * b->w + a->x * b->y - a->y * b->x;
}

// Turns a vector: q * (0, v) * the conjugate of q
static inline void Vec3_Rotate(sVec3 *out, const sVec3 *v, const sQuat *quat) {
    sQuat turned;

    turned.w = -(quat->x * v->x) - quat->y * v->y - quat->z * v->z;
    turned.x = quat->w * v->x + quat->y * v->z - quat->z * v->y;
    turned.y = quat->w * v->y + quat->z * v->x - quat->x * v->z;
    turned.z = quat->w * v->z + quat->x * v->y - quat->y * v->x;
    out->x = turned.x * quat->w - turned.w * quat->x - turned.y * quat->z + turned.z * quat->y;
    out->y = turned.y * quat->w - turned.w * quat->y - turned.z * quat->x + turned.x * quat->z;
    out->z = turned.z * quat->w - turned.w * quat->z - turned.x * quat->y + turned.y * quat->x;
}

static inline void Quat_FromMat33(sQuat *quat, const sMat33 *rot) {
    const f32 (*mat)[3] = rot->m;
    f32 trace = mat[0][0] + mat[1][1] + mat[2][2];
    f32 root;
    int i;
    int j;
    int k;
    f32 *members;

    if (trace > 0.0f) {
        root = Float_Sqrt(trace + 1.0f);
        quat->w = root * 0.5f;
        root = 0.5f / root;
        quat->x = (mat[1][2] - mat[2][1]) * root;
        quat->y = (mat[2][0] - mat[0][2]) * root;
        quat->z = (mat[0][1] - mat[1][0]) * root;
    } else {
        members = &quat->w;
        i = 0;
        if (mat[1][1] > mat[0][0]) {
            i = 1;
        }
        if (mat[2][2] > mat[i][i]) {
            i = 2;
        }
        j = gaQtnNxt[i];
        k = gaQtnNxt[j];
        root = Float_Sqrt(mat[i][i] - (mat[j][j] + mat[k][k]) + 1.0f);
        members[i + 1] = root * 0.5f;
        root = 0.5f / root;
        quat->w = (mat[j][k] - mat[k][j]) * root;
        members[j + 1] = (mat[i][j] + mat[j][i]) * root;
        members[k + 1] = (mat[i][k] + mat[k][i]) * root;
    }
}

static inline void Mat33_FromQuat(sMat33 *rot, const sQuat *quat) {
    f32 (*mat)[3] = rot->m;
    f32 x2 = quat->x + quat->x;
    f32 y2 = quat->y + quat->y;
    f32 z2 = quat->z + quat->z;
    f32 xx = quat->x * x2;
    f32 yy = quat->y * y2;
    f32 zz = quat->z * z2;
    f32 wx = quat->w * x2;
    f32 wy = quat->w * y2;
    f32 wz = quat->w * z2;
    f32 xy = quat->x * y2;
    f32 yz = quat->y * z2;
    f32 xz = quat->x * z2;

    mat[0][0] = 1.0f - (yy + zz);
    mat[1][1] = 1.0f - (xx + zz);
    mat[2][2] = 1.0f - (xx + yy);
    mat[0][1] = xy + wz;
    mat[1][0] = xy - wz;
    mat[0][2] = xz - wy;
    mat[2][0] = xz + wy;
    mat[1][2] = yz + wx;
    mat[2][1] = yz - wx;
}

static inline f32 Quat_Dot(const sQuat *a, const sQuat *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

// Goes from one rotation to another, the short way
static inline void Quat_Slerp(sQuat *out, const sQuat *from, const sQuat *to, f32 t) {
    sQuat end;
    f32 angle;
    f32 cosine;
    f32 scale;
    f32 fromScale;
    f32 toScale;

    cosine = Quat_Dot(from, to);
    if (cosine < 0.0f) {
        cosine = -cosine;
        end.x = -to->x;
        end.y = -to->y;
        end.z = -to->z;
        end.w = -to->w;
    } else {
        end = *to;
    }
    if (1.0f - cosine > 0.00001f) {
        angle = acosf(cosine);
        scale = 1.0f / sinf(angle);
        fromScale = scale * sinf((1.0f - t) * angle);
        toScale = scale * sinf(t * angle);
    } else {
        fromScale = 1.0f - t;
        toScale = t;
    }
    out->x = fromScale * from->x + toScale * end.x;
    out->y = fromScale * from->y + toScale * end.y;
    out->z = fromScale * from->z + toScale * end.z;
    out->w = fromScale * from->w + toScale * end.w;
}

#endif
