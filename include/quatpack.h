// quatpack.h -- rotations in 32 bits (every name is invented)

#ifndef QUATPACK_H
#define QUATPACK_H

#include "common.h"
#include "libc.h"
#include "quat.h"

// A rotation in 32 bits: the number of its largest member, and the others in 10 bits each
#define PACKED_QUAT_BITS        10
#define PACKED_QUAT_MASK        0x3ff
#define PACKED_QUAT_HALF        511.5f
#define PACKED_QUAT_SCALE       (0.70710678f / PACKED_QUAT_HALF)    // no other member can be above sqrt(1/2)

// The opposite of packing (invented name). `packed`: see PACKED_QUAT_BITS.
static inline void Quat_Unpack(sQuat *quat, u32 packed) {
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    f32 *members;                           // of `quat`, w first

    a = (packed >> (2 * PACKED_QUAT_BITS)) & PACKED_QUAT_MASK;
    a -= PACKED_QUAT_HALF;
    a *= PACKED_QUAT_SCALE;
    b = (packed >> PACKED_QUAT_BITS) & PACKED_QUAT_MASK;
    b -= PACKED_QUAT_HALF;
    b *= PACKED_QUAT_SCALE;
    c = packed & PACKED_QUAT_MASK;
    c -= PACKED_QUAT_HALF;
    c *= PACKED_QUAT_SCALE;
    d = Float_Sqrt(1.0f - a * a - b * b - c * c);

    members = &quat->w;
    switch (packed >> (3 * PACKED_QUAT_BITS)) {
    case 0:
        members[0] = d;
        members[1] = a;
        members[2] = b;
        members[3] = c;
        break;
    case 1:
        members[0] = a;
        members[1] = d;
        members[2] = b;
        members[3] = c;
        break;
    case 2:
        members[0] = a;
        members[1] = b;
        members[2] = d;
        members[3] = c;
        break;
    case 3:
        members[0] = a;
        members[1] = b;
        members[2] = c;
        members[3] = d;
        break;
    }
}

static inline u32 Quat_Pack(const sQuat *quat) {
    sQuat copy;
    f32 *member;
    f32 *largest;
    f32 max;
    f32 size;
    u32 packed;
    u8 index;
    u8 shift;
    u8 i;

    Quat_Copy(&copy, quat);
    largest = &copy.w;
    max = Float_Abs(*largest);
    index = 0;
    member = &copy.x;
    for (i = 1; i < 4; i++, member++) {
        size = Float_Abs(*member);
        if (size > max) {
            max = size;
            largest = member;
            index = i;
        }
    }
    if (*largest < 0.0f) {                  // so that it can be found again from the others
        copy.w = -copy.w;
        copy.x = -copy.x;
        copy.y = -copy.y;
        copy.z = -copy.z;
    }
    packed = index << (3 * PACKED_QUAT_BITS);
    member = &copy.w;
    for (i = 0, shift = 2 * PACKED_QUAT_BITS; i < 4; i++, member++) {
        if (i != index) {
            u32 value;

            *member *= PACKED_QUAT_HALF * 1.41421356f;
            *member += PACKED_QUAT_HALF;
            if (*member < 0.0f) {
                value = 0;
            } else if (*member > PACKED_QUAT_MASK) {
                value = PACKED_QUAT_MASK;
            } else {
                value = *member;
            }
            packed |= value << shift;
            shift -= PACKED_QUAT_BITS;
        }
    }
    return packed;
}

#endif
