// vec.c -- the table of sines, the random numbers, and square roots built from the bits of a float
//
// Nothing in the game calls what comes after Vec_Init(). In the prototype these are two units: Trig_Term() is
// in mathtrig.c, and what follows it in maths.c.

#include "common.h"
#include "libc.h"
#include "random.h"
#include "vec.h"

#define TWO_PI              6.28318530717958647693

// The parts of a float
#define EXPONENT_SHIFT      23
#define EXPONENT_MASK       0xff
#define EXPONENT_BIAS       127
#define MANTISSA_ONE        8388608.0f              // 1 << EXPONENT_SHIFT

// The square roots only use the high bits of the mantissa
#define HIGH_SHIFT          8
#define HIGH_MASK           0x7fff
#define HIGH_ONE            32768.0f

#define SQRT_TESTS          1000

f32 g_sinTable[65536];

u32 g_randomSeed;
u32 g_matchRandomSeed;

/* Fills g_sinTable, where Angle_Sin() and the others look. (invented name) */
void Angle_InitTable(void) {
    int i;

    for (i = 0; i < 65536; i++) {
        g_sinTable[i] = sin(i * (TWO_PI / 65536.0));
    }
}

/* Does nothing. (prototype name) */
void Trig_Term(void) {
}

/* Fills the tables. The game calls it once, when it starts. (invented name) */
void Vec_Init(void) {
    Angle_InitTable();
}

/* The end of what Vec_Init() began. (invented name) */
void Vec_Shutdown(void) {
    Trig_Term();
}

/* Does nothing. (prototype name) */
void Math_InitSqrtTable(void) {
}

/* Does nothing. (prototype name) */
void Math_InitInvSqrtTable(void) {
}

/* Does nothing. (prototype name) */
void Math_InitInvTable(void) {
}

/* The square root: half the exponent, and the sqrt() of the mantissa. It uses only the 15 high bits of the
   mantissa, so it is not exact. `x` must be above 0. (invented name) */
f32 Vec_SqrtFromBits(f32 x) {
    s32 bits = *(s32 *)&x;
    s32 mantissa = (bits >> HIGH_SHIFT) & HIGH_MASK;
    s32 exponent = (bits >> EXPONENT_SHIFT) & EXPONENT_MASK;
    s32 half;
    s32 newMantissa;
    f32 significand;                        // of x, from 1 to 2, and then of the root
    f32 root;

    significand = mantissa / HIGH_ONE + 1.0f;
    significand = sqrt(significand);
    exponent -= EXPONENT_BIAS;
    if (exponent >= 0) {
        half = exponent >> 1;
    } else {
        // rounded down, as the shift does
        half = -exponent;
        half++;
        half >>= 1;
        half = -half;
    }
    if (exponent & 1) {
        significand *= (f32)sqrt(2.0);
    }
    half += EXPONENT_BIAS;
    significand -= 1.0f;
    significand *= MANTISSA_ONE;
    newMantissa = significand;
    bits = newMantissa | (half << EXPONENT_SHIFT);
    root = *(f32 *)&bits;
    return root;
}

/* 1 / sqrt(x). `x` must be above 0. (invented name) */
f32 Vec_InverseSqrtFromBits(f32 x) {
    s32 bits = *(s32 *)&x;
    s32 mantissa = (bits >> HIGH_SHIFT) & HIGH_MASK;
    s32 exponent = (bits >> EXPONENT_SHIFT) & EXPONENT_MASK;
    s32 half;
    s32 newMantissa;
    f32 significand;                        // of x, from 1 to 2, and then of the root
    f32 root;

    significand = mantissa / HIGH_ONE + 1.0f;
    significand = 1.0f / (f32)sqrt(significand);
    exponent = EXPONENT_BIAS - exponent;
    if (exponent >= 0) {
        half = exponent >> 1;
    } else {
        // rounded down, as the shift does
        half = -exponent;
        half++;
        half >>= 1;
        half = -half;
    }
    if (exponent & 1) {
        significand *= (f32)sqrt(2.0);
    }
    if (significand < 1.0f) {
        significand *= 2.0f;
        half--;
    }
    half += EXPONENT_BIAS;
    significand -= 1.0f;
    significand *= HIGH_ONE;
    newMantissa = significand;
    bits = (newMantissa << HIGH_SHIFT) | (half << EXPONENT_SHIFT);
    root = *(f32 *)&bits;
    return root;
}

/* Prints a line. (invented name)
   It comes after Vec_TestInverses() in the game: the compiler cannot expand it, and leaves it for the end.
   Bug in the original: the arguments after `format` come in registers, but it looks for them in memory. */
static inline void Vec_Print(const char *format, ...) {
    char line[256];

    vsprintf(line, format, (char *)(&format + 1));
    strcat(line, "\n");
    printf(line);
}

/* Compares Float_Invert() with the division, which in the game is the same one. (invented name) */
void Vec_TestInverses(void) {
    int i;

    srand(0);
    for (i = 0; i < SQRT_TESTS; i++) {
        f32 a = rand();
        f32 b = rand();
        f32 c = rand();
        f32 d = rand();
        f32 x = a / b;
        f32 y = b / (a * c);
        f32 z = x * c;
        f32 w = z / d;

        if (fabs(Float_Invert(x) - 1.0f / x) > 0.0) {
            Vec_Print("Different %f %f", Float_Invert(x), 1.0f / x);
        }
        if (fabs(Float_Invert(y) - 1.0f / y) > 0.0) {
            Vec_Print("Different %f %f", Float_Invert(y), 1.0f / y);
        }
        if (fabs(Float_Invert(z) - 1.0f / z) > 0.0) {
            Vec_Print("Different %f %f", Float_Invert(z), 1.0f / z);
        }
        if (fabs(Float_Invert(w) - 1.0f / w) > 0.0) {
            Vec_Print("Different %f %f", Float_Invert(w), 1.0f / w);
        }
    }
}
