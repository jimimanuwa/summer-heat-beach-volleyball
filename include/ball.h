// ball.h -- how the balls move, and what they hit
//
// Names are invented unless noted. game.h has the sBall, and declares the functions that most units call.

#ifndef BALL_H
#define BALL_H

#include "common.h"
#include "court.h"
#include "game.h"
#include "geom.h"
#include "nerd.h"
#include "player.h"
#include "sound.h"
#include "vec.h"

#define AIR_DRAG                0.0065f

extern sVec3 gvBallOldVel;                      // the velocity of a ball before the last touch
extern sVec3 gFGravity;                         // the weight of a ball: its sBall.f starts with it
                                                // (prototype name)
extern u8 gbDistinctHit;                        // how soon after sBall.launchTime the hit of gpBallCollidedA
                                                // came, and not a BOOL: 0 is less than 40 ms, 1 less than
                                                // 200, 2 later, or no hit (prototype name)
extern sBall *gpBallCollidedA;                  // the ball that is the first to hit something in what is left
                                                // of the step: Balls_Collide() works on it. NULL if none does
                                                // (prototype name)
extern sBall *gpBallCollidedB;                  // the ball that gpBallCollidedA ran into, or NULL
                                                // (prototype name)
extern u8 gPlayerColIndexThisFrame;             // the last touch of the step: NO_TOUCH, or a player's index,
                                                // with FREE_TOUCH if it does not count (prototype name)
extern int g_isThroughNet;                      // a ball went through the net in this step: Ball_HitCourt()
                                                // leaves the net out until something else is hit
                                                // (invented name)

// Of collision.c, after the ones of game.h
extern sSurface gColSurfArena;                  // of the walls (prototype name)
extern sSurface gColSurfPlyr;                   // of a player (prototype name)
extern sSurface gColSurfNet;                    // of the net (prototype name)
extern sSurface gColSurfNerd;                   // of a nerd (prototype name)
extern sSurface gColSurfBall;                   // of another ball

void Ball_Move(sBall *ball, f32 seconds);
void Ball_Spin(sBall *ball, f32 seconds);
void Ball_Roll(sBall *ball, const sVec3 *normal);
void Ball_SetCurveSpin(sBall *ball, const sVec3 *velocity, const sVec3 *curve, const sVec3 *pull);
void Ball_FindZone(sBall *ball);
f32  Ball_AddStrength(sBall *ball, sPlayer *player, f32 amount, int isKept);
f32  Ball_GetStrength(sBall *ball, sPlayer *player);
f32  Ball_GetOwnStrength(sBall *ball);
int  Balls_Collide(f32 *seconds, int isWithPlayers);
void Ball_ChoosePlayers(sBall *ball);
void Ball_Hold(sBall *ball);
void Ball_SetTouched(sBall *ball);
f32  Ball_GetFallTime(sBall *ball, f32 height);
void Ball_AimCurve(sBall *ball, sVec3 *velocity, f32 x, f32 y, f32 z, f32 height, f32 curveX, f32 curveZ,
                   f32 gravity);
int  Ball_FindAtHeight(sBall *ball, f32 y, f32 *x, f32 *z, f32 *timeLeft, f32 pullTime);
int  Ball_FindAtX(sBall *ball, f32 x, f32 *y, f32 *z, f32 *timeLeft, f32 pullTime);
void Ball_GetPositionAt(sBall *ball, f32 time, f32 *x, f32 *y, f32 *z);
int  Ball_FindNetCrossing(sBall *ball, f32 *y, f32 *z, f32 *timeLeft);
void Ball_FindLanding(sBall *ball, f32 *x, f32 *z, f32 *timeLeft);
void Ball_AimStraight(sBall *ball, sVec3 *velocity, f32 x, f32 y, f32 z, f32 seconds);
void Ball_SetVelocity(sBall *ball, const sVec3 *velocity);
void Ball_SetPlayer(sBall *ball, sPlayer *player);
f32  Ball_HitCourt(sBall *ball, f32 seconds);
f32  Ball_HitPlayers(sBall *ball, f32 seconds);
f32  Ball_HitNerds(sBall *ball, f32 seconds);
f32  Ball_HitBalls(sBall *ball, u32 index, f32 seconds);

// Is it on the far side of the net? See BALL_ON_FAR_SIDE
static inline int Ball_IsOnFarSide(sBall *ball) {
    return (ball->flags & BALL_ON_FAR_SIDE) != 0;
}

static inline int Ball_IsOnNearSide(sBall *ball) {
    return !Ball_IsOnFarSide(ball);
}

static inline void Ball_SetOnNearSide(sBall *ball) {
    ball->flags &= ~BALL_ON_FAR_SIDE;
}

static inline void Ball_SetOnFarSide(sBall *ball) {
    ball->flags |= BALL_ON_FAR_SIDE;
}

// What Ball_MayHit() answers from now on: the ball goes through the player, or hits him again. Nothing
// changes for a player who is not in the game
static inline void Ball_ForbidHit(sBall *ball, sPlayer *player) {
    if (Player_IsPresent(player)) {
        ball->flags2 |= BALL2_THROUGH_PLAYER_0 << player->index;
    }
}

static inline void Ball_AllowHit(sBall *ball, sPlayer *player) {
    if (Player_IsPresent(player)) {
        ball->flags2 &= ~(BALL2_THROUGH_PLAYER_0 << player->index);
    }
}

static inline int Ball_MayHit(sBall *ball, sPlayer *player) {
    if (Player_IsPresent(player)) {
        return (ball->flags2 & (BALL2_THROUGH_PLAYER_0 << player->index)) == 0;
    }
    return FALSE;
}

#endif
