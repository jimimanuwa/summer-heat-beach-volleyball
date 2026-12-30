// common.h -- basic types shared by every unit

#ifndef COMMON_H
#define COMMON_H

typedef signed char        s8;
typedef unsigned char      u8;
typedef signed short       s16;
typedef unsigned short     u16;
typedef signed int         s32;
typedef unsigned int       u32;
typedef signed long        s64;    // `long` is 64 bits on the EE
typedef unsigned long      u64;
typedef float              f32;

#define NULL 0

#define offsetof(type, member)  ((u32)&((type *)0)->member)

#define FALSE 0
#define TRUE 1

// Each argument is worked out twice
#define MIN(a, b)   ((a) < (b) ? (a) : (b))
#define MAX(a, b)   ((a) > (b) ? (a) : (b))

#endif
