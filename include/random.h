// random.h -- pseudo random numbers (every name here is invented)

#ifndef RANDOM_H
#define RANDOM_H

#include "common.h"

#define RANDOM_MULTIPLIER   1664525
#define RANDOM_INCREMENT    1013904223
#define RANDOM_FLOAT_MASK   0x7fff

extern u32 g_randomSeed;
extern u32 g_matchRandomSeed;               // a second sequence, which starts from 0 when a match is loaded

static inline void Random_SetSeed(u32 seed) {
    g_randomSeed = seed;
}

static inline void Random_SetMatchSeed(u32 seed) {
    g_matchRandomSeed = seed;
}

static inline u32 Random_GetSeed(void) {
    return g_randomSeed;
}

static inline u32 Random_GetMatchSeed(void) {
    return g_matchRandomSeed;
}

static inline u32 Random_Next(void) {
    g_randomSeed = g_randomSeed * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    return g_randomSeed ^ (g_randomSeed >> 10);
}

static inline u32 Random_NextMatch(void) {
    g_matchRandomSeed = g_matchRandomSeed * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    return g_matchRandomSeed ^ (g_matchRandomSeed >> 10);
}

// A whole number from `low` to `high`, which may be negative
static inline int Random_GetRange(int low, int high) {
    u32 number = (Random_Next() >> 16) * (high - low + 1) >> 16;

    return low + number;
}

// The same, when neither is negative
static inline u16 Random_GetUnsignedRange(u16 low, u16 high) {
    u32 number = ((Random_Next() >> 16) * (high - low + 1) >> 16) + low;

    return number;
}

// The same, from the sequence of the match
static inline u16 Random_GetMatchRange(u16 low, u16 high) {
    u32 number = ((Random_NextMatch() >> 16) * (high - low + 1) >> 16) + low;

    return number;
}

static inline int Random_GetBool(void) {
    return Random_GetUnsignedRange(0, 1);
}

static inline int Random_GetMatchBool(void) {
    return Random_GetMatchRange(0, 1);
}

// A number from 0 to 1
static inline f32 Random_GetFloat(void) {
    f32 number = Random_Next() & RANDOM_FLOAT_MASK;

    return number * (1.0f / RANDOM_FLOAT_MASK);
}

static inline f32 Random_GetMatchFloat(void) {
    f32 number = Random_NextMatch() & RANDOM_FLOAT_MASK;

    return number * (1.0f / RANDOM_FLOAT_MASK);
}

#endif
