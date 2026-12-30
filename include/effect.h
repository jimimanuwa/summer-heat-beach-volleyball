// effect.h -- the effects of the court: what the ball and the arms leave behind, hits, sand and icy breath
//
// Names are invented unless noted. game.h declares the rest of effect.c.

#ifndef EFFECT_H
#define EFFECT_H

#include "common.h"
#include "game.h"
#include "player.h"
#include "vec.h"

void Effect_Clear(void);
void VB_FXTerm(void);                           // clears a flag that nothing reads
void Effect_UpdatePlayer(sPlayer *player, u32 time);
void Effect_UpdateBall(sBall *ball, u32 time);
void Effect_HitBall(sBall *ball, u32 time, f32 side);           // `side` is 1, or -1 for a red one
void Effect_HitGround(sBall *ball, u32 time, f32 scale);
void Effect_PuffBall(sBall *ball, u32 time, f32 quality);
void Effect_ThrowSand(const sVec3 *pos, const sVec3 *pVel, f32 spread, u32 time, f32 scale);
void Effect_PuffSand(const sVec3 *pos, const sVec3 *pVel, f32 spread, u32 time, f32 scale);
void Effect_ThrowSandHigh(const sVec3 *pos, const sVec3 *pVel, f32 spread, u32 time, f32 scale);
void Effect_StepOnSand(const sVec3 *pos, u32 time);
void Color_Vary(sRdrFxColor *out, const sRdrFxColor *color, u8 alpha, u8 red, u8 green, u8 blue);
void Color_VaryLight(sRdrFxColor *out, const sRdrFxColor *color, u8 alpha, u8 light);
void Vec3_Vary(sVec3 *out, const sVec3 *v, f32 x, f32 y, f32 z);

#endif
