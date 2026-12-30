// ball.c -- how the balls move, and what they hit
//
// Names are invented unless noted.

#include "ball.h"
#include "body.h"
#include "common.h"
#include "court.h"
#include "effect.h"
#include "game.h"
#include "geom.h"
#include "icecourt.h"
#include "libc.h"
#include "mat.h"
#include "player.h"
#include "plhit.h"
#include "plhold.h"
#include "quat.h"
#include "random.h"
#include "rdr.h"
#include "replay.h"
#include "sand.h"
#include "sound.h"
#include "team.h"
#include "vec.h"
#include "vibrate.h"

#define BALLS_DISTANCE          0.2132f         // between two balls that touch
#define INSIDE_TIME_LEFT        1e-14f          // for a ball that starts inside of something

// gPlayerColIndexThisFrame: nobody, or the index of a player and perhaps this flag
#define NO_TOUCH                255
#define FREE_TOUCH              0x80

// sBallHit.part of BALL_HIT_COURT and BALL_HIT_NET
enum {
    COURT_GROUND,
    COURT_WALL_1,
    COURT_WALL_2,
    COURT_WALL_3,
    COURT_WALL_4,
    COURT_NET
};

// What Balls_Collide() returns
typedef enum {
    COLLIDE_NONE,
    COLLIDE_PASS,                               // the ball goes through
    COLLIDE_BOUNCE,
    COLLIDE_TOUCH                               // a player has sent it somewhere
} eCollision;

#define MS                      0.001f
#define MAX_SPEED               50.0f
#define SPIN_STEPS              62.5f           // in a second: the spin is measured in steps of 16 ms
#define BALL_MASS               0.26f           // a volleyball, in kilograms
#define NET_MARGIN              0.1f

// sBall.playerLastHitIndex when nobody has touched it
#define BALL_OF_FAR_SIDE        253
#define BALL_OF_NEAR_SIDE       254
#define BALL_OF_NOBODY          255

static void Balls_Step(f32 seconds);

sVec3 gvBallOldVel = { 0.0f, 0.0f, 0.0f };
sVec3 gFGravity = { 0.0f, -9.8f * BALL_MASS, 0.0f };
sBall g_balls[MAX_BALLS];

u32 gBallCurrentIndex;
u8 gbDistinctHit;
sBall *gpBallCollidedA;
sBall *gpBallCollidedB;
u8 gPlayerColIndexThisFrame;
int g_isThroughNet;

/* Starts a ball anew, at the origin. (prototype name) */
void VB_Ball_Init(sBall *ball, f32 radius, int time) {
    Vec3_Copy(&ball->prevPos, &g_vec3Zero);
    ball->flags = 0;
    ball->flags2 = 0;
    ball->lastHit = LAST_HIT_NONE;
    Vec3_Set(&ball->axisRot, 0.0f, 1.0f, 0.0f);
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->axisDelta, &g_vec3Zero);
    Vec3_Copy(&ball->position, &ball->prevPos);
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    ball->netColTime = -1;
    ball->oneOverM = 1.0f / BALL_MASS;
    ball->lastTime = time;
    ball->launchTime = time;
    ball->rad = radius;
    Vec3_Copy(&ball->netColVel, &g_vec3Zero);
    Vec3_Copy(&ball->startPosition, &ball->position);
    Vec3_Copy(&ball->startVelocity, &ball->prevVel);
    ball->onHit[0] = Hit_HitUnexpected;
    ball->onHit[1] = Hit_HitUnexpected;
    ball->onHit[2] = Hit_HitUnexpected;
    ball->onHit[3] = Hit_HitUnexpected;
    ball->playerLastHitIndex = BALL_OF_NOBODY;
    Vec3_Copy(&ball->f, &gFGravity);
    VB_Ball_ForceBallQuality(ball, &g_players[0], 1.0f);
    Ball_SetArrow(ball, -1);
}

/* Takes the ball to where it is `seconds` after the last step. */
void Ball_Move(sBall *ball, f32 seconds) {
    f32 t = seconds + (int)(ball->lastTime - ball->launchTime) * MS;
    f32 pull;

    if (t < 0.0f) {
        t = 0.0f;
    }
    pull = ball->f.x * ball->oneOverM;
    ball->vel.x = ball->startVelocity.x + pull * t;
    ball->position.x = ball->startPosition.x + (ball->startVelocity.x * t + pull * t * t * 0.5f);
    pull = ball->f.y * ball->oneOverM;
    ball->vel.y = ball->startVelocity.y + pull * t;
    ball->position.y = ball->startPosition.y + (ball->startVelocity.y * t + pull * t * t * 0.5f);
    pull = ball->f.z * ball->oneOverM;
    ball->vel.z = ball->startVelocity.z + pull * t;
    ball->position.z = ball->startPosition.z + (ball->startVelocity.z * t + pull * t * t * 0.5f);
}

/* Moves all the balls up to `time`. (prototype name) */
void VB_Balls_Motion(u32 time) {
    f32 seconds = -1.0f;
    sBall *ball;

    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        ball = &g_balls[gBallCurrentIndex];

        if (ball->flags & BALL_ENABLED) {
            ball->lastFramesCollisions = ball->thisFramesCollisions;
            ball->thisFramesCollisions = 0;
            if (time >= ball->lastTime) {
                seconds = (time - ball->lastTime) * MS;
            }
        }
    }
    if (seconds > 0.0f) {
        Balls_Step(seconds);
        for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
            ball = &g_balls[gBallCurrentIndex];

            if (ball->flags & BALL_ENABLED) {
                Vec3_Copy(&ball->prevPos, &ball->position);
                Vec3_Copy(&ball->prevVel, &ball->vel);
                Ball_Spin(ball, seconds);
                ball->lastTime = time;
            }
        }
    }
}

/* Turns the ball, and its axis. */
void Ball_Spin(sBall *ball, f32 seconds) {
    f32 steps = seconds * SPIN_STEPS;
    sQuat quat;

    ball->unk6C += (u16)(ball->rotSpeed * steps);
    // BUG: this stays, so after a step of 32 ms the axis goes on turning twice as fast
    Vec3_ScaleBy(&ball->axisDelta, steps);
    Vec3_OffsetBack(&ball->axisRot, &ball->axisDelta);
    Vec3_NormalizeFast(&ball->axisRot);
    Quat_SetAxisAngle(&quat, &ball->axisRot, ball->unk6C);
    Mat33_FromQuat(&ball->rotation, &quat);
}

/* The ball starts to roll over what it has hit. */
void Ball_Roll(sBall *ball, const sVec3 *normal) {
    sVec3 along;

    Vec3_Copy(&along, normal);
    Vec3_ScaleBy(&along, Vec3_Dot(normal, &ball->vel));
    Vec3_Subtract(&along, &ball->vel, &along);
    if (Float_Abs(along.x) > 0.02f || Float_Abs(along.z) > 0.02f || Float_Abs(along.y) > 0.02f) {
        u16 speed = Vec3_GetLength(&along) * 750.0f;

        if (speed > 2000) {
            speed = 2000;
        }
        Vec3_Cross(&along, &ball->vel, normal);
        Vec3_NormalizeFast(&along);
        Vec3_Subtract(&along, &ball->axisRot, &along);
        Vec3_ScaleBy(&along, 0.05f);
        Vec3_Copy(&ball->axisDelta, &along);
        ball->rotSpeed = speed;
    } else {
        Vec3_ScaleBy(&ball->axisDelta, 0.5f);
        ball->rotSpeed /= 2;
    }
}

/* Gives the ball the spin of a curved throw. */
void Ball_SetCurveSpin(sBall *ball, const sVec3 *velocity, const sVec3 *curve, const sVec3 *pull) {
    f32 strength;
    int speed;
    sVec3 across;
    sVec3 side;
    sVec3 axis;
    sVec3 direction;
    sVec3 step;
    sVec3 up = { 0.0f, 1.0f, 0.0f };

    Vec3_Copy(&direction, velocity);
    Vec3_NormalizeFast(&direction);
    Vec3_Cross(&across, curve, &direction);
    Vec3_Cross(&side, &direction, &up);
    Vec3_NormalizeFast(&side);
    strength = Vec3_GetLength(pull);
    if (Vec3_Dot(pull, &side) > 0.0f) {
        Vec3_ScaleBy(&side, -strength);
    } else {
        Vec3_ScaleBy(&side, strength);
    }
    Vec3_Add(&axis, &across, &side);
    Vec3_Subtract(&step, &ball->axisRot, &axis);
    Vec3_ScaleBy(&step, 0.05f);
    speed = Vec3_GetLength(&axis) * 10.0f;
    Vec3_Copy(&ball->axisDelta, &step);
    ball->rotSpeed = speed;
    if (ball->rotSpeed < 1500) {
        ball->rotSpeed = 1500;
    }
}

/* Finds out where the ball is going: whether it passes the net, and where it comes down. */
void Ball_FindZone(sBall *ball) {
    f32 side;
    f32 x;

    ball->bPerformNetCollision = FALSE;
    if (ball->playerLastHitIndex == BALL_OF_NEAR_SIDE) {
        side = 1.0f;
    } else if (ball->playerLastHitIndex == BALL_OF_FAR_SIDE) {
        side = -1.0f;
    } else {
        side = VB_Plyr_GetNetDirn(&g_players[ball->playerLastHitIndex]);
    }
    x = ball->unk88.x * side;
    if (x < 0.0f) {
        ball->hitResult = BALL_SAME_SIDE;
    } else if (x > g_court.x) {
        ball->hitResult = BALL_OVER_OUT_LONG;
    } else if (ball->unk88.y > g_court.z) {
        ball->hitResult = BALL_OVER_OUT_NORTH;
    } else if (ball->unk88.y < -g_court.z) {
        ball->hitResult = BALL_OVER_OUT_SOUTH;
    } else {
        ball->hitResult = BALL_OVER_IN;
    }
    if (ball->netCrossEstimateY < gNetTop + NET_MARGIN) {
        if (ball->netCrossEstimateY > gNetBottom) {
            ball->bPerformNetCollision = TRUE;
            if (ball->startPosition.x * side < 0.0f) {
                if (ball->netCrossEstimateY < gNetTop - NET_MARGIN) {
                    ball->hitResult = BALL_SAME_SIDE;
                } else if (ball->netCrossEstimateY < gNetTop) {
                    ball->hitResult = BALL_SAME_SIDE_NET_TOP;
                }
            }
        } else if (ball->startPosition.x * side < 0.0f) {
            ball->hitResult = BALL_SAME_SIDE;
        }
    } else if (ball->startPosition.x * side > 0.0f) {
        ball->hitResult = BALL_SAME_SIDE;
    }
}

/* From `time` on, the ball goes on from a place with a velocity. Works out where it is going. An x of 0 in
   `position` becomes a little more: the plane of the net is there. */
void Ball_SetMotion(sBall *ball, u32 time, sVec3 *velocity, sVec3 *position) {
    f32 seconds;

    ball->launchTime = time;
    if (position->x == 0.0f) {
        position->x = 0.00001f;
    }
    Vec3_Copy(&ball->startPosition, position);
    Vec3_Copy(&ball->startVelocity, velocity);
    if (ball->startVelocity.x > MAX_SPEED) {
        ball->startVelocity.x = MAX_SPEED;
    }
    if (ball->startVelocity.x < -MAX_SPEED) {
        ball->startVelocity.x = -MAX_SPEED;
    }
    if (ball->startVelocity.y > MAX_SPEED) {
        ball->startVelocity.y = MAX_SPEED;
    }
    if (ball->startVelocity.y < -MAX_SPEED) {
        ball->startVelocity.y = -MAX_SPEED;
    }
    if (ball->startVelocity.z > MAX_SPEED) {
        ball->startVelocity.z = MAX_SPEED;
    }
    if (ball->startVelocity.z < -MAX_SPEED) {
        ball->startVelocity.z = -MAX_SPEED;
    }
    ball->lastTime = time;
    if (ball->f.y != 0.0f) {
        Ball_FindLanding(ball, &ball->unk88.x, &ball->unk88.y, &seconds);
        ball->landingTime = g_game.time + seconds * 1000.0f;
        Ball_FindNetCrossing(ball, &ball->netCrossEstimateY, &ball->netCrossEstimateZ, NULL);
        Ball_FindZone(ball);
        if (ball->flags & BALL_PLAYABLE) {
            ball->landing.x = ball->unk88.x;
            ball->landing.y = ball->unk88.y;
        }
    }
    Marks_SetAimFade(0, -20);
    Marks_SetAimFade(1, -20);
    Marks_SetAimFade(2, -20);
    Marks_SetAimFade(3, -20);
    Team_UpdateAll();
}

/* Sets the strength of the ball. It is kept as the one of the team of `player`, and BALL_QUALITY_OF_TEAM_A
   says whether that is team A. (prototype name) */
void VB_Ball_ForceBallQuality(sBall *ball, sPlayer *player, f32 strength) {
    ball->quality = strength;
    if (player->index & PLAYER_TEAM) {
        ball->flags &= ~BALL_QUALITY_OF_TEAM_A;
    } else {
        ball->flags |= BALL_QUALITY_OF_TEAM_A;
    }
}

/* How hard the next hit of a player can be. With `isKept` it becomes the strength of the ball. */
f32 Ball_AddStrength(sBall *ball, sPlayer *player, f32 amount, int isKept) {
    f32 strength = Ball_GetStrength(ball, player);
    f32 result;

    if (Hit_GetAreaKind(player->action) < AREA_ATTACK) {
        f32 bonus = 0.15f;

        // sic: Pick_GetAnim() gives a right-handed player the number after each of these, and the actions
        // that get here have no spike in their lists
        if (Pick_GetAnim(g_player, g_player->pick) == ANIM_SPIKE_LH_CENTREFAST) {
            bonus += 0.2f;
        }
        if (Pick_GetAnim(g_player, g_player->pick) == ANIM_SPIKE_LH_CENTRESLOW) {
            bonus += 0.175f;
        }
        amount += bonus;
    }
    if (Pick_IsDive(player->pick)) {
        strength *= 0.5f;
    }
    if (Pick_IsOneArmReflex(player->pick)) {
        strength *= 0.75f;
    }
    if (amount < 0.3f) {
        result = strength * (amount / 0.3f);
    } else {
        result = strength + (amount - 0.3f) * 0.6f;
    }
    if (result > 1.0f) {
        result = 1.0f;
    }
    if (result < 0.0f) {
        result = 0.0f;
    }
    if (isKept) {
        f32 least = strength * 0.8f;

        if (result < least) {
            result = least;
        }
        ball->quality = result;
        if (player->index & PLAYER_TEAM) {
            ball->flags &= ~BALL_QUALITY_OF_TEAM_A;
        } else {
            ball->flags |= BALL_QUALITY_OF_TEAM_A;
        }
    }
    return result;
}

/* The strength of the ball as a player sees it: what is good for one team is bad for the other. */
f32 Ball_GetStrength(sBall *ball, sPlayer *player) {
    int isOther = player->index >> 1;

    if ((ball->flags & BALL_QUALITY_OF_TEAM_A) == 0) {
        isOther = !isOther;
    }
    if (isOther) {
        return 1.0f - ball->quality;
    }
    return ball->quality;
}

/* The strength of the ball as the player who touched it last sees it; `quality` as it is if nobody has.
   Never called. */
f32 Ball_GetOwnStrength(sBall *ball) {
    if (Ball_HasPlayer(ball)) {
        return Ball_GetStrength(ball, &g_players[ball->playerLastHitIndex]);
    }
    return ball->quality;
}

/* Moves the balls through a step, which starts again after every hit. */
static void Balls_Step(f32 seconds) {
    static u32 maxHits = 20;                    // in one step
    int isHit = FALSE;
    u32 numHits = 0;
    int isWithPlayers = TRUE;
    sBall *ball;

    gPlayerColIndexThisFrame = NO_TOUCH;
    g_isThroughNet = FALSE;
    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        ball = &g_balls[gBallCurrentIndex];
        if (ball->position.y < 0.3f) {
            ball->flags &= ~BALL_HITS_NOTHING;
        }
    }
    do {
        for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
            ball = &g_balls[gBallCurrentIndex];
            if (ball->flags & BALL_ENABLED) {
                if (ball->flags & BALL_HELD) {
                    ball->vel.x = ball->vel.y = ball->vel.z = 0.0f;
                } else {
                    Ball_Move(ball, seconds);
                }
            }
        }
        // `ball` is the last one, whichever was hit
        if (isHit && ball->hit.kind == BALL_HIT_PLAYER) {
            isWithPlayers = FALSE;
        }
        isHit = Balls_Collide(&seconds, isWithPlayers);
        if (isHit) {
            numHits++;
        }
        if (numHits > maxHits) {
            for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
                ball = &g_balls[gBallCurrentIndex];
                if (ball->flags & BALL_ENABLED) {
                    if (ball->flags & BALL_HELD) {
                        ball->vel.x = ball->vel.y = ball->vel.z = 0.0f;
                    } else {
                        Ball_Move(ball, seconds);
                    }
                }
            }
            break;
        }
    } while (isHit);
    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        ball = &g_balls[gBallCurrentIndex];
        if (ball->flags & BALL_ENABLED) {
            if (ball->f.y == 0.0f) {
                ball->f.y = gFGravity.y;
            }
            if (ball->position.y < g_ballLimits.y + 0.002) {
                ball->position.y = g_ballLimits.y + 0.002;
            }
        }
    }
    if (gPlayerColIndexThisFrame != NO_TOUCH) {
        if (gPlayerColIndexThisFrame < FREE_TOUCH) {
            Team_Touch(&g_players[gPlayerColIndexThisFrame]);
        } else {
            Team_FreeTouch(&g_players[gPlayerColIndexThisFrame & 0x7f]);
        }
    }
}

/* Looks for the first hit of the step, takes the time back to it and does what it asks for. Returns
   COLLIDE_...; what is left of the step goes to `seconds`. */
int Balls_Collide(f32 *seconds, int isWithPlayers) {
    f32 timeLeft = 0.0f;
    int isBouncing = TRUE;
    eCollision result = COLLIDE_PASS;
    int wasNotBlocked;
    int lastPlayer;
    u32 hitTime;
    sBall *ball;
    int i;

    gbDistinctHit = 2;
    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        ball = &g_balls[gBallCurrentIndex];
        ball->flags &= ~BALL_TOUCHED;
        ball->flags2 &= ~BALL2_SOUND_OF_FORCE;
        ball->hit.part = -1;
        ball->hit.index = 0;
        ball->hit.timeLeft = 0.0f;
        ball->hit.kind = BALL_HIT_NONE;
    }
    for (gBallCurrentIndex = 0; gBallCurrentIndex < MAX_BALLS; gBallCurrentIndex++) {
        ball = &g_balls[gBallCurrentIndex];
        if (ball->flags & BALL_ENABLED) {
            if (!(ball->flags & BALL_HITS_NOTHING) && !(ball->flags & BALL_HELD)) {
                Ball_HitCourt(ball, *seconds);
                Ball_ChoosePlayers(ball);
                if (!gbPlayerCollisionsDisabled && isWithPlayers) {
                    Ball_HitPlayers(ball, *seconds);
                }
                if (g_game.subGame == SUB_GAME_NERD_SMASH) {
                    Ball_HitNerds(ball, *seconds);
                }
                Ball_HitBalls(ball, gBallCurrentIndex, *seconds);
            }
        }
    }
    gpBallCollidedA = NULL;
    gpBallCollidedB = NULL;
    for (i = 0; i < MAX_BALLS; i++) {
        ball = &g_balls[i];
        if ((ball->flags & BALL_ENABLED) && ball->hit.kind != BALL_HIT_NONE
            && ball->hit.timeLeft > timeLeft) {
            gpBallCollidedA = ball;
            timeLeft = ball->hit.timeLeft;
            gBallCurrentIndex = i;
        }
    }
    if (!gpBallCollidedA) {
        return COLLIDE_NONE;
    }
    wasNotBlocked = !(gpBallCollidedA->flags & BALL_BLOCKED);
    lastPlayer = gpBallCollidedA->playerLastHitIndex;
    hitTime = g_game.time - (u32)(gpBallCollidedA->hit.timeLeft * 1000.0f);
    if ((int)(hitTime - gpBallCollidedA->launchTime) < 200) {
        gbDistinctHit = 1;
    }
    if ((int)(hitTime - gpBallCollidedA->launchTime) < 40) {
        gbDistinctHit = 0;
    }
    if ((int)(hitTime - gpBallCollidedA->launchTime) < 70 && gpBallCollidedA->hit.kind == BALL_HIT_PLAYER
        && lastPlayer == gpBallCollidedA->hit.index - 1) {
        switch (gpBallCollidedA->hit.part) {
        case BODY_LEFT_SHOULDER:
        case BODY_LEFT_HAND:
        case BODY_RIGHT_SHOULDER:
        case BODY_RIGHT_HAND:
        case BODY_LEFT_UPPER_ARM:
        case BODY_LEFT_FOREARM:
        case BODY_RIGHT_UPPER_ARM:
        case BODY_RIGHT_FOREARM:
            return COLLIDE_NONE;
        }
    }
    if (gpBallCollidedA->hit.kind == BALL_HIT_BALL) {
        gpBallCollidedB = &g_balls[gpBallCollidedA->hit.index];
    }
    if (gpBallCollidedA->hit.kind == BALL_HIT_NET) {
        f32 y = gpBallCollidedA->hit.position.y;
        // BUG: some tutorials throw the ball over the net, and playerLastHitIndex is then BALL_OF_NEAR_SIDE
        // or BALL_OF_FAR_SIDE: this reads far past the end of g_players
        int isToNear = (g_players[gpBallCollidedA->playerLastHitIndex].flags & PLAYER_FAR_SIDE) == 0;

        if (gpBallCollidedA->hitResult < BALL_SAME_SIDE) {
            isToNear = !isToNear;
        }
        if (isToNear) {
            Ball_SetOnNearSide(gpBallCollidedA);
        } else {
            Ball_SetOnFarSide(gpBallCollidedA);
        }
        if (!gpBallCollidedA->bPerformNetCollision) {
            result = COLLIDE_PASS;
            isBouncing = FALSE;
            g_isThroughNet = TRUE;
            if (y < gNetBottom) {
                gpBallCollidedA->flags |= BALL_NET_CROSS_ERROR | BALL_UNDER_NET;
            } else {
                gpBallCollidedA->flags &= ~(BALL_NET_CROSS_ERROR | BALL_UNDER_NET);
            }
        } else {
            *seconds = gpBallCollidedA->hit.timeLeft;
            g_isThroughNet = FALSE;
            gpBallCollidedA->netColTime = hitTime;
            Vec3_Copy(&gpBallCollidedA->netColVel, &gpBallCollidedA->vel);
            Vec3_Copy(&gpBallCollidedA->netColPos, &gpBallCollidedA->position);
            gpBallCollidedA->flags &= ~BALL_NET_CROSS_ERROR;
            if (isToNear) {
                gpBallCollidedA->hit.position.x = 0.001f;
                Vec3_Set(&gpBallCollidedA->hit.normal, -1.0f, 0.0f, 0.0f);
            } else {
                gpBallCollidedA->hit.position.x = -0.001f;
                Vec3_Set(&gpBallCollidedA->hit.normal, 1.0f, 0.0f, 0.0f);
            }
            if (gpBallCollidedA->hitResult < BALL_SAME_SIDE) {
                gpBallCollidedA->flags &= ~BALL_UNDER_NET;
                Vec3_Set(&gpBallCollidedA->hit.normal, 0.0f, Random_GetMatchFloat() * 2.0f + 0.2f,
                         Random_GetMatchFloat() - 0.5f);
                if (gpBallCollidedA->lastHit == LAST_HIT_SERVE) {
                    gpBallCollidedA->hit.normal.z += Random_GetMatchFloat() * g_serve.unk3C.x;
                }
                Vec3_NormalizeFast(&gpBallCollidedA->hit.normal);
                gpBallCollidedA->flags &= ~BALL_NET_CROSS_ERROR;
            }
            if (gpBallCollidedA->hitResult < BALL_SAME_SIDE) {
                gpBallCollidedA->hit.velocity.y = Random_GetMatchFloat() * -3.0f + -4.0f;
                gpBallCollidedA->hit.velocity.x *= Random_GetMatchFloat() * 1.5f + 0.5f;
                if (gpBallCollidedA->hit.velocity.x > 10.0f) {
                    gpBallCollidedA->hit.velocity.x = 10.0f;
                }
                if (gpBallCollidedA->hit.velocity.x < -10.0f) {
                    gpBallCollidedA->hit.velocity.x = -10.0f;
                }
            } else if (gpBallCollidedA->hitResult == BALL_SAME_SIDE_NET_TOP) {
                gpBallCollidedA->hit.velocity.y = Random_GetMatchFloat() * 10.0f + 5.0f;
            }
        }
    } else {
        *seconds = gpBallCollidedA->hit.timeLeft;
        g_isThroughNet = FALSE;
    }
    if (gpBallCollidedA->hit.kind != BALL_HIT_NET || gpBallCollidedA->bPerformNetCollision) {
        VB_Col_ResolvePos(&gpBallCollidedA->prevPos, &gpBallCollidedA->hit.position);
        if (gpBallCollidedB) {
            VB_Col_ResolvePos(&gpBallCollidedB->prevPos, &gpBallCollidedB->hit.position);
        }
    }
    if (gpBallCollidedA->hit.kind == BALL_HIT_COURT) {
        if (g_game.subGame == SUB_GAME_MATCH && gpBallCollidedA->hit.part == COURT_GROUND
            && (gpBallCollidedA->flags & BALL_PLAYABLE)) {
            IceCourt_HitByBall(gpBallCollidedA, hitTime);
        }
        gpBallCollidedA->flags &= ~BALL_PLAYABLE;
        // BUG: a ball without an arrow, as most of the bowls, has arrowId -1, which is 255 here: this clears
        // a bit past the end of g_marks, in g_players[0]
        Marks_DisableArrow(gpBallCollidedA->arrowId);
        if (gpBallCollidedA->hit.part == COURT_GROUND) {
            if (gpBallCollidedA->hit.velocity.y > -0.1f) {
                gpBallCollidedA->hit.velocity.y = 0.0f;
                if (Vec3_GetLength(&gpBallCollidedA->hit.velocity) < 0.1f) {
                    Vec3_Copy(&gpBallCollidedA->hit.velocity, &g_vec3Zero);
                    gpBallCollidedA->prevPos.y = g_ballLimits.y;
                }
            }
            if (gpBallCollidedA->prevVel.y < -1.0f) {
                f32 force = Vec3_GetLength(&gpBallCollidedA->prevVel) - 4.0f;

                if (force > 0.0f) {
                    force *= 0.1f;
                    Effect_HitGround(gpBallCollidedA, g_rdr.textureTime, force + 0.5f);
                }
            }
            if (Vec3_GetLength(&gpBallCollidedA->prevVel) > 0.02f) {
                Sand_PressTowards(&gpBallCollidedA->prevPos, &gpBallCollidedA->prevVel,
                                  gpBallCollidedA->rad * 2.0f);
            }
        }
    }
    if (gpBallCollidedA->hit.kind == BALL_HIT_PLAYER
        && (gpBallCollidedA->flags & (BALL_PLAYABLE_0 << (gpBallCollidedA->hit.index - 1)))) {
        sPlayer *player = &g_players[gpBallCollidedA->hit.index - 1];

        g_player = player;
        g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
        g_playerSkills = Player_GetSkills(player);
        gpBallCollidedA->playerHitTime = hitTime;
        if ((g_game.flags & GAME_REPLAY) && !(g_replays.flags & REPLAY_MANUAL)
            && !(g_game.flags & GAME_HIGHLIGHTS) && hitTime >= g_replays.clips[g_replays.clip].eventTime) {
            Sound_PlayTutorIntro(g_replays.clips[g_replays.clip].firstEvent,
                                 g_replays.clips[g_replays.clip].secondEvent);
            g_replays.clips[g_replays.clip].eventTime = -1;
        }
        switch (gpBallCollidedA->hit.part) {
        case BODY_LEFT_HAND:
        case BODY_RIGHT_HAND:
        case BODY_LEFT_FOREARM:
        case BODY_RIGHT_FOREARM:
            if (g_player->action == ACT_BLOCK_SHALLOW || g_player->action == ACT_BLOCK_DEEP) {
                if (lastPlayer != gpBallCollidedA->hit.index - 1) {
                    result = COLLIDE_TOUCH;
                }
                isBouncing = Block_HitBall(hitTime);
            } else {
                int (*hitPlayer)(int time) = gpBallCollidedA->onHit[gpBallCollidedA->hit.index - 1];

                if (hitPlayer != Hit_HitUnexpected) {
                    result = COLLIDE_TOUCH;
                }
                isBouncing = hitPlayer(hitTime);
            }
            break;
        case BODY_CHEST:
        case BODY_NECK:
        case BODY_HEAD:
            if (g_player->action == ACT_BLOCK_SHALLOW || g_player->action == ACT_BLOCK_DEEP) {
                if (lastPlayer != gpBallCollidedA->hit.index - 1) {
                    result = COLLIDE_TOUCH;
                }
                isBouncing = Block_HitBall(hitTime);
            } else {
                isBouncing = Hit_HitUnexpected(hitTime);
            }
            break;
        case BODY_LEFT_SHOULDER:
        case BODY_RIGHT_SHOULDER:
        case BODY_LEFT_UPPER_ARM:
        case BODY_RIGHT_UPPER_ARM:
            if (g_player->action == ACT_BLOCK_SHALLOW || g_player->action == ACT_BLOCK_DEEP) {
                if (lastPlayer != gpBallCollidedA->hit.index - 1) {
                    result = COLLIDE_TOUCH;
                }
                isBouncing = Block_HitBall(hitTime);
            } else if (VB_Anim_Get(&g_player->anim) == ANIM_CHIC_RH_CENTREMED
                       || VB_Anim_Get(&g_player->anim) == ANIM_CHIC_LH_CENTREMED) {
                int (*hitPlayer)(int time) = gpBallCollidedA->onHit[gpBallCollidedA->hit.index - 1];

                if (hitPlayer != Hit_HitUnexpected) {
                    result = COLLIDE_TOUCH;
                }
                isBouncing = hitPlayer(hitTime);
            } else {
                isBouncing = Hit_HitUnexpected(hitTime);
            }
            break;
        default:
            isBouncing = Hit_HitUnexpected(hitTime);
            break;
        }
        gpBallCollidedA->onHit[gpBallCollidedA->hit.index - 1] = Hit_HitUnexpected;
        if (g_player->anim.layers[0].state.framesPerSecond > PLAYER_ANIM_RATE
            && g_player->anim.layers[0].state.framesPerSecond == PLAYER_ANIM_RATE / g_player->timeScale) {
            VB_Anim_ChangeRate(&g_player->anim, PLAYER_ANIM_RATE, g_game.nextSetTime);
        }
    }
    if (isBouncing) {
        Vec3_Copy(&gpBallCollidedA->prevVel, &gpBallCollidedA->hit.velocity);
        if (gpBallCollidedA->prevVel.x != 0.0f || gpBallCollidedA->prevVel.y != 0.0f ||
            gpBallCollidedA->prevVel.z != 0.0f) {
            VB_Col_ResolveVel(&gpBallCollidedA->prevVel, &gpBallCollidedA->hit.position,
                              &gpBallCollidedA->hit.normal, gpBallCollidedA->hit.surface);
        }
        Vec3_Copy(&gpBallCollidedA->f, &gFGravity);
        result = COLLIDE_BOUNCE;
        if (gpBallCollidedA->hit.kind == BALL_HIT_COURT && gpBallCollidedA->hit.part == COURT_GROUND) {
            Sound_PlayLanding(gpBallCollidedA);
        }
        if (gpBallCollidedA->hit.kind == BALL_HIT_NERD) {
            Nerd_Hit(gpBallCollidedA->hit.index - 1, gpBallCollidedA->playerLastHitIndex);
            Marks_DisableArrow(gpBallCollidedA->arrowId);
        }
        if (gpBallCollidedB) {
            Vec3_Copy(&gpBallCollidedB->prevVel, &gpBallCollidedB->hit.velocity);
            if (gpBallCollidedB->prevVel.x != 0.0f || gpBallCollidedB->prevVel.y != 0.0f ||
                gpBallCollidedB->prevVel.z != 0.0f) {
                VB_Col_ResolveVel(&gpBallCollidedB->prevVel, &gpBallCollidedB->hit.position,
                                  &gpBallCollidedB->hit.normal, gpBallCollidedB->hit.surface);
            }
            Vec3_Copy(&gpBallCollidedB->f, &gFGravity);
        }
    }
    if (result >= COLLIDE_BOUNCE) {
        Ball_SetMotion(gpBallCollidedA, hitTime, &gpBallCollidedA->prevVel, &gpBallCollidedA->prevPos);
        if (gpBallCollidedB) {
            Ball_SetMotion(gpBallCollidedB, hitTime, &gpBallCollidedB->prevVel, &gpBallCollidedB->prevPos);
        }
    }
    if (result == COLLIDE_BOUNCE) {
        Ball_Roll(gpBallCollidedA, &gpBallCollidedA->hit.normal);
        if (gpBallCollidedB) {
            Ball_Roll(gpBallCollidedB, &gpBallCollidedB->hit.normal);
        }
    }
    if (gpBallCollidedA->hit.kind == BALL_HIT_COURT && gpBallCollidedA->hit.part == COURT_GROUND) {
        gpBallCollidedA->f.y = 0.0f;
    }
    if (gpBallCollidedA->flags & BALL_TOUCHED) {
        if (!Player_IsComputer(&g_players[gpBallCollidedA->hit.index - 1])) {
            Vibrate_Start(g_players[gpBallCollidedA->hit.index - 1].padNum, g_game.systemTime,
                          VIBRATE_STRONG);
        }
        Sound_PlayStrain(gpBallCollidedA->hit.index - 1);
        if (isBouncing || (gpBallCollidedA->flags2 & BALL2_SOUND_OF_FORCE)) {
            Sound_PlayBall(gpBallCollidedA, VB_Ball_CalculateHitStrength(gpBallCollidedA), SOUND_OF_FORCE);
        }
        if (gVBPlyrHit[gpBallCollidedA->hit.index - 1].flags & HIT_UNEXPECTED) {
            Effect_HitBall(gpBallCollidedA, g_game.time, -1.0f);
        } else {
            Effect_HitBall(gpBallCollidedA, g_game.time, 1.0f);
        }
    } else if (gpBallCollidedA->hit.kind == BALL_HIT_NET && result != COLLIDE_PASS) {
        Effect_PuffBall(gpBallCollidedA, g_game.time, 1.0f);
    }
    if (gpBallCollidedA->hit.kind == BALL_HIT_PLAYER) {
        switch (gbDistinctHit) {
        case 1:
            if (gpBallCollidedA->hit.index - 1 == lastPlayer) {
                gPlayerColIndexThisFrame = gpBallCollidedA->hit.index - 1 + FREE_TOUCH;
            } else {
                gPlayerColIndexThisFrame = gpBallCollidedA->hit.index - 1;
            }
            break;
        case 2:
            gPlayerColIndexThisFrame = gpBallCollidedA->hit.index - 1;
            if (gpBallCollidedA->hit.index - 1 == lastPlayer && wasNotBlocked) {
                gpBallCollidedA->flags |= BALL_TWO_TOUCHES;
            }
            break;
        default:
            if (gpBallCollidedA->hit.index - 1 != lastPlayer) {
                gPlayerColIndexThisFrame = gpBallCollidedA->hit.index - 1;
            }
            break;
        }
    }
    return result;
}

/* How hard it was hit, up to 255: the square of the change in its velocity since the last touch.
   (prototype name) */
int VB_Ball_CalculateHitStrength(sBall *ball) {
    sVec3 change;
    f32 strength;

    Vec3_Subtract(&change, &ball->vel, &gvBallOldVel);
    strength = Vec3_GetLengthSquared(&change);
    if (strength > 255.0f) {
        strength = 255.0f;
    }
    return strength;
}

/* Takes the points of the three trails of the ball away: they start anew. (invented name) */
void Ball_ResetTrails(sBall *ball) {
    Rdr_FXSwipeReset(&ball->fxSwipe[0], g_game.time);
    Rdr_FXSwipeReset(&ball->fxSwipe[1], g_game.time);
    Rdr_FXSwipeReset(&ball->fxSwipe[2], g_game.time);
}

/* While the ball is at the net, it goes through the players of the side that it is not on. */
void Ball_ChoosePlayers(sBall *ball) {
    if (ball->position.y < gNetTop && ball->position.y > gNetBottom && Float_Abs(ball->position.x) < 1.0f) {
        if (Ball_IsOnNearSide(ball)) {
            if (!Player_IsFarSide(0)) {
                Ball_AllowHit(ball, &g_players[0]);
                Ball_AllowHit(ball, &g_players[1]);
                Ball_ForbidHit(ball, &g_players[2]);
                Ball_ForbidHit(ball, &g_players[3]);
            } else {
                Ball_ForbidHit(ball, &g_players[0]);
                Ball_ForbidHit(ball, &g_players[1]);
                Ball_AllowHit(ball, &g_players[2]);
                Ball_AllowHit(ball, &g_players[3]);
            }
        } else {
            if (VB_Plyr_IsPlyrOnWestSide(&g_players[0])) {
                Ball_AllowHit(ball, &g_players[0]);
                Ball_AllowHit(ball, &g_players[1]);
                Ball_ForbidHit(ball, &g_players[2]);
                Ball_ForbidHit(ball, &g_players[3]);
            } else {
                Ball_ForbidHit(ball, &g_players[0]);
                Ball_ForbidHit(ball, &g_players[1]);
                Ball_AllowHit(ball, &g_players[2]);
                Ball_AllowHit(ball, &g_players[3]);
            }
        }
    } else {
        Ball_AllowHit(ball, &g_players[0]);
        Ball_AllowHit(ball, &g_players[1]);
        Ball_AllowHit(ball, &g_players[2]);
        Ball_AllowHit(ball, &g_players[3]);
    }
}

/* Stops the ball for g_player to hold, before a serve or a throw: no speed, no spin, and it hits nothing. It
   counts as hit last by his side. */
void Ball_Hold(sBall *ball) {
    ball->flags |= BALL_HITS_NOTHING | BALL_HELD;
    ball->flags2 = BALL2_RESET_TRAILS;
    ball->lastHit = LAST_HIT_HELD;
    ball->flags &= ~(BALL_FOUR_TOUCHES | BALL_NET_CROSS_ERROR | BALL_UNDER_NET | BALL_TWO_TOUCHES);
    ball->thisFramesCollisions = 0;
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    ball->position.y = 1.0f;
    VB_Ball_RegisterNonPlayerHit(ball, VB_Plyr_IsPlyrOnWestSide(g_player));
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, &ball->prevPos);
}

// `angle` is half of it at first
static inline void Quat_ToAxisAngle(const sQuat *quat, sVec3 *axis, u32 *angle) {
    f32 scale;

    *angle = Angle_FromCosine(quat->w);
    scale = 1.0f / Angle_Sin(*angle);
    *angle *= 2;
    axis->x = quat->x * scale;
    axis->y = quat->y * scale;
    axis->z = quat->z * scale;
}

/* Puts the ball in the hand of a player. (prototype name) */
void VB_Ball_StickToPlyrHand(sBall *ball, sPlayer *player) {
    if (Player_IsPresent(player)) {
        if (gVBExtraBoneInfo[player->index].flags & HOLD_ACTIVE) {
            Vec3_Copy(&ball->position, &gVBExtraBoneInfo[player->index].pos);
            Mat33_FromQuat(&ball->rotation, &gVBExtraBoneInfo[player->index].rot);
            // it writes a whole word: `rotSpeed`, the next member, becomes 0
            Quat_ToAxisAngle(&gVBExtraBoneInfo[player->index].rot, &ball->axisRot, (u32 *)&ball->unk6C);
        } else {
            Vec3_Copy(&ball->position, &player->anim.pose->pos[ball->boneId]);
        }
        ball->vel.x = 1.0f;
        ball->vel.y = 0.0f;
        ball->vel.z = -1.0f;
        if (ball->position.x < 0.0f) {
            ball->vel.x = -1.0f;
        }
        Ball_SetMotion(ball, g_game.time, &ball->vel, &ball->prevPos);
    }
}

/* The ball has been touched. */
void Ball_SetTouched(sBall *ball) {
    ball->flags |= BALL_TOUCHED;
    gvBallOldVel = ball->vel;
}

/* How long the ball takes to fall from a height, or to rise to it. */
f32 Ball_GetFallTime(sBall *ball, f32 height) {
    f32 seconds = 0.0f;

    if (height > 0.0f) {
        seconds = Float_Sqrt(-(height * 2.0f) / (ball->f.y * ball->oneOverM));
    }
    return seconds;
}

/* Works out the velocity that takes the ball to a place, by way of a height. A curve turns it aside on the
   way. */
void Ball_AimCurve(sBall *ball, sVec3 *velocity, f32 x, f32 y, f32 z, f32 height, f32 curveX, f32 curveZ,
                   f32 gravity) {
    f32 seconds;

    if (Float_Abs(curveX) > 0.0f || Float_Abs(curveZ) > 0.0f) {
        sVec3 pull;
        sVec3 spin;
        sVec3 direction;
        sVec3 curve;
        f32 length;
        f32 dot;
        f32 bent;

        direction.x = x - ball->prevPos.x;
        direction.y = y - ball->prevPos.y;
        direction.z = z - ball->prevPos.z;
        curve.x = curveX;
        curve.y = 0.0f;
        curve.z = curveZ;
        length = Vec3_GetLength(&direction);
        Vec3_NormalizeFast(&direction);
        dot = Vec3_Dot(&curve, &direction);
        Vec3_Copy(&pull, &direction);
        Vec3_ScaleBy(&pull, dot);
        bent = length + dot;
        ball->f.y = gFGravity.y * (bent / length);
        seconds = Ball_GetFallTime(ball, height - ball->prevPos.y) + Ball_GetFallTime(ball, height - y);
        Vec3_ScaleBy(&direction, bent);
        Vec3_Offset(&direction, &ball->prevPos);
        Ball_AimStraight(ball, velocity, direction.x, direction.y, direction.z, seconds);
        curve.x += x;
        curve.y += y;
        curve.z += z;
        Vec3_Subtract(&spin, &curve, &direction);
        ball->f.x += 2.0f * spin.x / (seconds * seconds * ball->oneOverM);
        ball->f.z += 2.0f * spin.z / (seconds * seconds * ball->oneOverM);
        spin.y = 0.0f;
        pull.y = 0.0f;
        spin.x *= 10.0f;
        spin.z *= 10.0f;
        Ball_SetCurveSpin(ball, velocity, &spin, &pull);
    } else {
        ball->f.y = gFGravity.y * gravity;
        seconds = Ball_GetFallTime(ball, height - ball->prevPos.y) + Ball_GetFallTime(ball, height - y);
        Ball_AimStraight(ball, velocity, x, y, z, seconds);
    }
}

/* Works out the velocity that takes the ball to a place on the ground, by way of a height, with a curve: see
   Ball_AimCurve(). (prototype name) */
void VB_Ball_FireToGround(sBall *ball, sVec3 *velocity, f32 x, f32 z, f32 height, f32 curveX, f32 curveZ,
                          f32 gravity) {
    Ball_AimCurve(ball, velocity, x, g_ballLimits.y, z, height, curveX, curveZ, gravity);
}

/* Finds where the ball is when it comes down to a height. `pullTime` is how long something pulls it aside: -1
   for all the way. FALSE if it never gets so high: then it is the highest place. */
int Ball_FindAtHeight(sBall *ball, f32 y, f32 *x, f32 *z, f32 *timeLeft, f32 pullTime) {
    f32 rise = y - ball->startPosition.y;
    f32 root = ball->startVelocity.y * ball->startVelocity.y + 2.0f * ball->f.y * ball->oneOverM * rise;
    f32 seconds;
    int isFound = TRUE;

    if (root < 0.0f) {
        root = 0.0f;
        isFound = FALSE;
    }
    if (ball->f.y == 0.0f) {
        if (ball->startVelocity.y == 0.0f) {
            seconds = 0.0f;
        } else {
            seconds = rise / ball->startVelocity.y;
        }
    } else {
        seconds = (-ball->startVelocity.y - Float_Sqrt(root)) / (ball->f.y * ball->oneOverM);
    }
    if (pullTime < 0.0f) {
        pullTime = seconds;
    }
    *x = ball->startPosition.x + ball->startVelocity.x * seconds
         + ball->f.x * ball->oneOverM * pullTime * pullTime * 0.5f;
    *z = ball->startPosition.z + ball->startVelocity.z * seconds
         + ball->f.z * ball->oneOverM * pullTime * pullTime * 0.5f;
    seconds -= (g_game.time - ball->launchTime) * MS;
    if (timeLeft) {
        *timeLeft = seconds;
    }
    return isFound;
}

/* Finds the height and z of the ball when it gets to `x`, and the time left until then. `pullTime` is how
   long something pulls it aside: -1 for all the way. FALSE if it never gets there (y is -100 then), or not
   after its start (y is -200). */
int Ball_FindAtX(sBall *ball, f32 x, f32 *y, f32 *z, f32 *timeLeft, f32 pullTime) {
    f32 way = x - ball->startPosition.x;
    f32 speed = ball->startVelocity.x;
    f32 root = speed * speed - 2.0f * ball->f.x * ball->oneOverM * -way;
    f32 seconds;
    f32 first;
    f32 second;

    if (root < 0.0f) {
        *y = -100.0f;
        return FALSE;
    }
    if (ball->f.x != 0.0f) {
        first = (-speed + Float_Sqrt(root)) / (ball->f.x * ball->oneOverM);
        second = (-speed - Float_Sqrt(root)) / (ball->f.x * ball->oneOverM);
        if (first > 0.0f && second > 0.0f) {
            if (first < second) {
                seconds = first;
            } else {
                seconds = second;
            }
        } else {
            if (first > 0.0f) {
                seconds = first;
            } else {
                seconds = second;
            }
        }
    } else if (speed != 0.0f) {
        seconds = way / speed;
    } else {
        seconds = -1.0f;
    }
    if (seconds <= 0.0f) {
        *y = -200.0f;
        return FALSE;
    }
    if (pullTime < 0.0f) {
        pullTime = seconds;
    }
    *y = ball->startPosition.y + ball->startVelocity.y * seconds
         + ball->f.y * ball->oneOverM * pullTime * pullTime * 0.5f;
    *z = ball->startPosition.z + ball->startVelocity.z * seconds
         + ball->f.z * ball->oneOverM * pullTime * pullTime * 0.5f;
    seconds -= (g_game.time - ball->launchTime) * MS;
    if (timeLeft) {
        *timeLeft = seconds;
    }
    return TRUE;
}

/* Where the ball is at a time, on its way to the ground. */
void Ball_GetPositionAt(sBall *ball, f32 time, f32 *x, f32 *y, f32 *z) {
    if (time < ball->launchTime) {
        *x = ball->startPosition.x;
        *y = ball->startPosition.y;
        *z = ball->startPosition.z;
    } else if (time > ball->landingTime) {
        *x = ball->unk88.x;
        *y = g_ballLimits.y;
        *z = ball->unk88.y;
    } else {
        time -= ball->launchTime;
        time *= MS;
        *x = ball->startPosition.x + ball->startVelocity.x * time
             + ball->f.x * ball->oneOverM * time * time * 0.5f;
        *y = ball->startPosition.y + ball->startVelocity.y * time
             + ball->f.y * ball->oneOverM * time * time * 0.5f;
        *z = ball->startPosition.z + ball->startVelocity.z * time
             + ball->f.z * ball->oneOverM * time * time * 0.5f;
        if (*y < g_ballLimits.y) {
            *y = g_ballLimits.y;
        }
    }
}

/* Where the ball crosses the net. */
int Ball_FindNetCrossing(sBall *ball, f32 *y, f32 *z, f32 *timeLeft) {
    return Ball_FindAtX(ball, 0.0f, y, z, timeLeft, -1.0f);
}

/* Where the ball comes down. */
void Ball_FindLanding(sBall *ball, f32 *x, f32 *z, f32 *timeLeft) {
    Ball_FindAtHeight(ball, g_ballLimits.y, x, z, timeLeft, -1.0f);
}

/* Works out the velocity that takes the ball to a place in some seconds, with the air against it. */
void Ball_AimStraight(sBall *ball, sVec3 *velocity, f32 x, f32 y, f32 z, f32 seconds) {
    sVec3 result;
    f32 drag = ball->oneOverM * AIR_DRAG;
    f32 pull = ball->f.y * ball->oneOverM;
    f32 rise = y - ball->prevPos.y;
    f32 peakTime = (pull * seconds * seconds - 2.0f * rise) / (2.0f * pull * seconds);
    f32 distance;

    result.y = -(peakTime * ball->f.y * ball->oneOverM);
    // Along x and then along z: the speed that the air slows down enough for the ball to go just so far
    distance = x - ball->prevPos.x;
    if (distance > 0.0f) {
        f32 root = 1.0f - 2.0f * drag * distance;

        if (root < 0.0f) {
            root = 0.0f;
        }
        result.x = (1.0f - Float_Sqrt(root)) / (drag * seconds);
    } else {
        f32 root = 1.0f + 2.0f * drag * distance;

        if (root < 0.0f) {
            root = 0.0f;
        }
        result.x = (-1.0f + Float_Sqrt(root)) / (drag * seconds);
    }
    distance = z - ball->prevPos.z;
    if (distance > 0.0f) {
        f32 root = 1.0f - 2.0f * drag * distance;

        if (root < 0.0f) {
            root = 0.0f;
        }
        result.z = (1.0f - Float_Sqrt(root)) / (drag * seconds);
    } else {
        f32 root = 1.0f + 2.0f * drag * distance;

        if (root < 0.0f) {
            root = 0.0f;
        }
        result.z = (-1.0f + Float_Sqrt(root)) / (drag * seconds);
    }
    Vec3_Copy(velocity, &result);
    if (Float_Abs(velocity->x) < 0.2f && Float_Abs(velocity->z) < 0.2f) {
        ball->f.x = ball->f.z = 0.0f;
    } else {
        ball->f.x = velocity->x * Float_Abs(velocity->x) * -AIR_DRAG;
        ball->f.z = velocity->z * Float_Abs(velocity->z) * -AIR_DRAG;
    }
    Vec3_Copy(&ball->prevVel, velocity);
}

/* The ball goes on from where it is with another velocity. */
void Ball_SetVelocity(sBall *ball, const sVec3 *velocity) {
    Vec3_Copy(&ball->prevPos, &ball->position);
    Vec3_Copy(&ball->prevVel, velocity);
}

void Ball_SetPlayer(sBall *ball, sPlayer *player) {
    gVBPlyrHit[player->index].flags |= HIT_TOUCHED;
    ball->playerLastHitIndex = player->index;
    ball->flags &= ~BALL_BLOCKED;
}

/* The ball is of a side of the net, and not of a player. (prototype name) */
void VB_Ball_RegisterNonPlayerHit(sBall *ball, int isFarSide) {
    if (isFarSide) {
        ball->playerLastHitIndex = BALL_OF_FAR_SIDE;
    } else {
        ball->playerLastHitIndex = BALL_OF_NEAR_SIDE;
    }
    ball->flags &= ~BALL_BLOCKED;
}

/* Looks for the first thing of the court that the ball runs into during a step: the ground, the walls around
   it or the net. Returns what is left of the step then, or 0. */
f32 Ball_HitCourt(sBall *ball, f32 seconds) {
    sBallHit *hit = &ball->hit;
    f32 timeLeft = 0.0f;
    f32 part;
    f32 left;

    if (ball->position.y <= g_ballLimits.y && ball->prevPos.y >= g_ballLimits.y) {
        if (ball->position.y == ball->prevPos.y) {
            part = 1.0f;
        } else {
            part = (g_ballLimits.y - ball->prevPos.y) / (ball->position.y - ball->prevPos.y);
        }
        if (part < 0.0f) {
            part = 0.0f;
        }
        if (part > 1.0f) {
            part = 1.0f;
        }
        left = (1.0f - part) * seconds;
        if (left > timeLeft) {
            timeLeft = left;
            hit->position.y = g_ballLimits.y;
            hit->position.x = ball->prevPos.x + part * (ball->position.x - ball->prevPos.x);
            hit->position.z = ball->prevPos.z + part * (ball->position.z - ball->prevPos.z);
            Vec3_Set(&hit->normal, 0.0f, 1.0f, 0.0f);
            hit->part = COURT_GROUND;
        }
    }
    if (ball->position.x < -g_ballLimits.x) {
        part = (-g_ballLimits.x - ball->prevPos.x) / (ball->position.x - ball->prevPos.x);
        left = (1.0f - part) * seconds;
        if (left > timeLeft) {
            timeLeft = left;
            hit->position.x = -g_ballLimits.x;
            hit->position.y = ball->prevPos.y + part * (ball->position.y - ball->prevPos.y);
            hit->position.z = ball->prevPos.z + part * (ball->position.z - ball->prevPos.z);
            Vec3_Set(&hit->normal, 1.0f, 0.0f, 0.0f);
            hit->part = COURT_WALL_2;
        }
    }
    if (ball->position.x > g_ballLimits.x) {
        part = (g_ballLimits.x - ball->prevPos.x) / (ball->position.x - ball->prevPos.x);
        left = (1.0f - part) * seconds;
        if (left > timeLeft) {
            timeLeft = left;
            hit->position.x = g_ballLimits.x;
            hit->position.y = ball->prevPos.y + part * (ball->position.y - ball->prevPos.y);
            hit->position.z = ball->prevPos.z + part * (ball->position.z - ball->prevPos.z);
            Vec3_Set(&hit->normal, -1.0f, 0.0f, 0.0f);
            hit->part = COURT_WALL_1;
        }
    }
    if (ball->position.z < -g_ballLimits.z) {
        part = (-g_ballLimits.z - ball->prevPos.z) / (ball->position.z - ball->prevPos.z);
        left = (1.0f - part) * seconds;
        if (left > timeLeft) {
            timeLeft = left;
            hit->position.z = -g_ballLimits.z;
            hit->position.y = ball->prevPos.y + part * (ball->position.y - ball->prevPos.y);
            hit->position.x = ball->prevPos.x + part * (ball->position.x - ball->prevPos.x);
            Vec3_Set(&hit->normal, 0.0f, 0.0f, 1.0f);
            hit->part = COURT_WALL_4;
        }
    }
    if (ball->position.z > g_ballLimits.z) {
        part = (g_ballLimits.z - ball->prevPos.z) / (ball->position.z - ball->prevPos.z);
        left = (1.0f - part) * seconds;
        if (left > timeLeft) {
            timeLeft = left;
            hit->position.z = g_ballLimits.z;
            hit->position.y = ball->prevPos.y + part * (ball->position.y - ball->prevPos.y);
            hit->position.x = ball->prevPos.x + part * (ball->position.x - ball->prevPos.x);
            Vec3_Set(&hit->normal, 0.0f, 0.0f, -1.0f);
            hit->part = COURT_WALL_3;
        }
    }
    if (!g_isThroughNet && Game_IsNotBowls()) {
        if ((Ball_IsOnNearSide(ball) && ball->position.x > gNetWidth * 0.5f)
            || (Ball_IsOnFarSide(ball) && ball->position.x < -gNetWidth * 0.5f)) {
            f32 way = ball->position.x - ball->prevPos.x;

            if (Ball_IsOnNearSide(ball)) {
                part = (-gNetWidth * 0.5f - ball->prevPos.x) / way;
            } else {
                part = (gNetWidth * 0.5f - ball->prevPos.x) / way;
            }
            left = (1.0f - part) * seconds;
            if (part >= 0.0f) {
                f32 y = ball->prevPos.y + part * (ball->position.y - ball->prevPos.y);
                f32 z = ball->prevPos.z + part * (ball->position.z - ball->prevPos.z);

                if (left > timeLeft) {
                    hit->position.y = y;
                    hit->position.z = z;
                    timeLeft = left;
                    hit->part = COURT_NET;
                }
            }
        }
    }
    if (timeLeft > 0.0f) {
        if (hit->part == COURT_NET) {
            hit->kind = BALL_HIT_NET;
            hit->surface = &gColSurfNet;
        } else {
            hit->kind = BALL_HIT_COURT;
            if (hit->part == COURT_GROUND) {
                hit->surface = gpColSurfArenaFloor;
            } else {
                hit->surface = &gColSurfArena;
            }
        }
        hit->timeLeft = timeLeft;
        ball->thisFramesCollisions |= 1 << hit->kind;
        Vec3_Copy(&ball->hit.velocity, &ball->prevVel);
    }
    return timeLeft;
}

/* Looks for the first part of a player that the ball runs into during a step. Returns what is left of the
   step then, or what the net left, if that was before; else 0. */
f32 Ball_HitPlayers(sBall *ball, f32 seconds) {
    sRay ray;
    sRay partRay;
    sRay normalized;
    sRay relative;
    sSphere sphere;
    sVec3 fromAxis;
    sVec3 along;
    f32 distance;
    sBody *body = NULL;
    sBallHit *hit = &ball->hit;
    f32 timeLeft = 0.0f;
    f32 netTimeLeft;
    f32 length;
    f32 partLength;
    f32 scale;
    f32 inverse;
    f32 left;
    u32 i;

    if (hit->kind == BALL_HIT_NET) {
        timeLeft = hit->timeLeft;
    }
    netTimeLeft = timeLeft;
    Vec3_Copy(&ray.from, &ball->prevPos);
    Vec3_Subtract(&ray.way, &ball->position, &ball->prevPos);
    if (Vec3_GetLength(&ray.way) == 0.0f) {
        ray.way.y = -0.0001f;
        return 0.0f;
    }
    length = Float_Sqrt(Vec3_Dot(&ray.way, &ray.way));
    scale = 1.0f / length;
    memcpy(&normalized, &ray, sizeof(normalized));
    if (length != 0.0f) {
        Vec3_NormalizeFast(&normalized.way);
    }
    Vec3_Copy(&relative.from, &ball->prevPos);
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];
        sBodySphere *pelvis = &player->body.spheres[0];
        u32 j;

        if (player->replayPose != -1 && Player_IsPresent(player) && Ball_MayHit(ball, player)) {
            Vec3_Scale(&partRay.way, &pelvis->motion.velocity, seconds);
            Vec3_Subtract(&sphere.center, &pelvis->motion.pos, &partRay.way);
            sphere.radius = player->skins[0]->radius + ball->rad + 0.5f;
            Vec3_Subtract(&relative.way, &ray.way, &partRay.way);
            partLength = Float_Sqrt(Vec3_Dot(&relative.way, &relative.way));
            if (Geom_IsInSphere(&relative.from, &sphere)
                || (Geom_CastAtSphere(&relative, &sphere, &distance) && distance < partLength
                    && distance > 0.0f)) {
                for (j = 0; j < BODY_SPHERES; j++) {
                    sBodySphere *part = &player->body.spheres[j];

                    Vec3_Scale(&partRay.way, &part->motion.velocity, seconds);
                    Vec3_Subtract(&relative.way, &ray.way, &partRay.way);
                    Vec3_Subtract(&part->shape.center, &part->motion.pos, &partRay.way);
                    if (Vec3_GetLength(&relative.way) == 0.0f) {
                        relative.way.y = -0.0001f;
                    } else {
                        partLength = Float_Sqrt(Vec3_Dot(&relative.way, &relative.way));
                        inverse = 1.0f / partLength;
                        Vec3_NormalizeFast(&relative.way);
                        if (Geom_CastAtSphere(&relative, &part->shape, &distance) && distance < partLength
                            && distance > 0.0f) {
                            distance *= inverse;
                            left = (1.0f - distance) * seconds;
                            if (left > timeLeft) {
                                timeLeft = left;
                                body = &player->body;
                                hit->index = i + 1;
                                Vec3_Scale(&hit->position, &ray.way, distance);
                                Vec3_Offset(&hit->position, &ray.from);
                                Vec3_ScaleBy(&partRay.way, distance);
                                Vec3_Offset(&part->shape.center, &partRay.way);
                                Vec3_Subtract(&hit->normal, &hit->position, &part->shape.center);
                                Vec3_NormalizeFast(&hit->normal);
                                Vec3_Subtract(&hit->velocity, &ball->vel, &part->motion.velocity);
                                hit->part = j;
                            }
                        }
                    }
                }
                for (j = 0; j < BODY_CYLINDERS; j++) {
                    sBodyCylinder *part = &player->body.cylinders[j];

                    Vec3_Scale(&partRay.way, &part->motion.velocity, seconds);
                    Vec3_Subtract(&relative.way, &ray.way, &partRay.way);
                    Vec3_Subtract(&part->shape.center, &part->motion.pos, &partRay.way);
                    if (Vec3_GetLength(&relative.way) == 0.0f) {
                        relative.way.y = -0.0001f;
                    } else {
                        partLength = Float_Sqrt(Vec3_Dot(&relative.way, &relative.way));
                        inverse = 1.0f / partLength;
                        Vec3_NormalizeFast(&relative.way);
                        if (Geom_CastAtCylinder(&relative, &part->shape, &distance) && distance < partLength
                            && distance > 0.0f) {
                            // of the ball alone, and not of the way between the two
                            distance *= scale;
                            left = (1.0f - distance) * seconds;
                            if (left > timeLeft) {
                                timeLeft = left;
                                body = &player->body;
                                hit->index = i + 1;
                                Vec3_Scale(&hit->position, &ray.way, distance);
                                Vec3_Offset(&hit->position, &ray.from);
                                Vec3_ScaleBy(&partRay.way, distance);
                                Vec3_Offset(&part->shape.center, &partRay.way);
                                Vec3_Subtract(&fromAxis, &hit->position, &part->shape.center);
                                Vec3_Scale(&along, &part->shape.rot.rows[2],
                                           Vec3_Dot(&fromAxis, &part->shape.rot.rows[2]));
                                Vec3_Subtract(&hit->normal, &fromAxis, &along);
                                Vec3_NormalizeFast(&hit->normal);
                                Vec3_Subtract(&hit->velocity, &ball->vel, &part->motion.velocity);
                                hit->part = j + BODY_SPHERES;
                            }
                        }
                    }
                }
            }
        }
    }
    if (timeLeft > netTimeLeft) {
        hit->kind = BALL_HIT_PLAYER;
        hit->surface = &gColSurfPlyr;
        hit->timeLeft = timeLeft;
        ball->thisFramesCollisions |= 1 << BALL_HIT_PLAYER;
        if (body) {
            if (hit->part < BODY_SPHERES) {
                body->spheresHit |= 1L << hit->part;
            } else {
                body->cylindersHit |= 1L << hit->part;
            }
        }
    }
    return timeLeft;
}

/* Looks for the first nerd out of the sand that the ball runs into during a step. Returns what is left of the
   step then, else 0. It takes the place in `hit` of the court and of the players, even if one of those came
   first. */
f32 Ball_HitNerds(sBall *ball, f32 seconds) {
    sRay ray;
    sRay normalized;
    sRay relative;
    sVec3 way;
    f32 distance;
    sBlocker *blocker = NULL;
    sBallHit *hit = &ball->hit;
    f32 timeLeft = 0.0f;
    f32 length;
    f32 scale;
    u32 i;

    Vec3_Copy(&ray.from, &ball->prevPos);
    Vec3_Subtract(&ray.way, &ball->position, &ball->prevPos);
    if (Vec3_GetLength(&ray.way) == 0.0f) {
        ray.way.y = -0.0001f;
    }
    length = Float_Sqrt(Vec3_Dot(&ray.way, &ray.way));
    scale = 1.0f / length;
    memcpy(&normalized, &ray, sizeof(normalized));
    if (length != 0.0f) {
        Vec3_NormalizeFast(&normalized.way);
    }
    Vec3_Copy(&relative.from, &ball->prevPos);
    for (i = 0; i < NUM_NERDS; i++) {
        sNerd *nerd = &g_nerds[i];
        u32 j;

        if (!Nerd_IsOut(nerd)) {
            continue;
        }
        for (j = 0; j < BLOCKER_SPHERES; j++) {
            sSphere *sphere = &nerd->blocker.spheres[j];

            if (Geom_CastAtSphere(&normalized, sphere, &distance) && distance < length && distance > 0.0f) {
                f32 left;

                distance *= scale;
                left = (1.0f - distance) * seconds;
                if (left > timeLeft) {
                    timeLeft = left;
                    blocker = &nerd->blocker;
                    hit->index = i + 1;
                    Vec3_Scale(&hit->position, &ray.way, distance);
                    Vec3_Offset(&hit->position, &ray.from);
                    Vec3_Subtract(&hit->normal, &hit->position, &sphere->center);
                    Vec3_NormalizeFast(&hit->normal);
                    Vec3_Copy(&hit->velocity, &ball->vel);
                    hit->part = j;
                }
            } else if (Geom_IsInSphere(&ray.from, sphere)) {
                if (timeLeft < INSIDE_TIME_LEFT && INSIDE_TIME_LEFT < seconds) {
                    timeLeft = INSIDE_TIME_LEFT;
                    blocker = &nerd->blocker;
                    Vec3_Scale(&way, &normalized.way, distance * 1.1f);
                    Vec3_Add(&hit->position, &way, &ray.from);
                    hit->index = i + 1;
                    Vec3_Copy(&hit->normal, &ray.way);
                    Vec3_NormalizeFast(&hit->normal);
                    hit->part = j;
                }
            }
        }
    }
    if (timeLeft > 0.0f) {
        hit->kind = BALL_HIT_NERD;
        hit->surface = &gColSurfNerd;
        hit->timeLeft = timeLeft;
        ball->thisFramesCollisions |= 1 << BALL_HIT_NERD;
        if (blocker) {
            blocker->spheresHit |= 1L << hit->part;
        }
    }
    return timeLeft;
}

/* Looks for the first of the balls after this one in g_balls that it runs into during a step. Returns what is
   left of the step then, else 0. The hit goes to both balls. */
f32 Ball_HitBalls(sBall *ball, u32 index, f32 seconds) {
    f32 part;
    f32 left;
    f32 timeLeft = 0.0f;
    u32 i;
    sBall *other;
    sBallHit *hit = &ball->hit;
    sBallHit *otherHit;
    sVec3 way;
    sVec3 otherWay;
    sVec3 relative;
    sVec3 offset;
    sVec3 direction;
    f32 distance;
    f32 length;
    f32 along;
    f32 reach;
    f32 missSquared;                        // how far from the center of the other its line goes by
    f32 backSquared;                        // how far before that place the two touch

    for (i = index + 1; i < MAX_BALLS; i++) {
        other = &g_balls[i];
        if (!(other->flags & BALL_ENABLED) || (other->flags & (BALL_HITS_NOTHING | BALL_HELD))) {
            continue;
        }
        Vec3_Subtract(&offset, &ball->position, &other->position);
        if (Vec3_GetLengthSquared(&offset) > BALLS_DISTANCE * BALLS_DISTANCE) {
            continue;
        }
        Vec3_Subtract(&way, &ball->position, &ball->prevPos);
        Vec3_Subtract(&otherWay, &other->position, &other->prevPos);
        Vec3_Subtract(&relative, &way, &otherWay);
        Vec3_Subtract(&offset, &other->prevPos, &ball->prevPos);
        distance = Vec3_GetLength(&offset);
        length = Vec3_GetLength(&relative);
        reach = distance - BALLS_DISTANCE;
        if (length < reach) {
            continue;
        }
        Vec3_SetNormalizedFast(&direction, &relative);
        along = Vec3_Dot(&offset, &direction);
        if (along <= 0.0f) {
            continue;
        }
        missSquared = distance * distance - along * along;
        if (missSquared >= BALLS_DISTANCE * BALLS_DISTANCE) {
            continue;
        }
        backSquared = BALLS_DISTANCE * BALLS_DISTANCE - missSquared;
        if (backSquared < 0.0f) {
            continue;
        }
        reach = along - Float_Sqrt(backSquared);
        if (length < reach) {
            continue;
        }
        part = reach / length;
        left = (1.0f - part) * seconds;
        if (part < 0.0f) {
            part = 0.0f;
        }
        if (part > 1.0f) {
            part = 1.0f;
        }
        if (left > timeLeft) {
            otherHit = &other->hit;
            hit->kind = BALL_HIT_BALL;
            otherHit->kind = BALL_HIT_BALL;
            hit->index = i;
            otherHit->index = index;
            hit->timeLeft = left;
            otherHit->timeLeft = left;
            hit->surface = &gColSurfBall;
            otherHit->surface = &gColSurfBall;
            Vec3_ScaleBy(&way, part);
            Vec3_Add(&hit->position, &ball->prevPos, &way);
            Vec3_ScaleBy(&otherWay, part);
            Vec3_Add(&otherHit->position, &other->prevPos, &otherWay);
            Vec3_Subtract(&hit->normal, &hit->position, &otherHit->position);
            Vec3_NormalizeFast(&hit->normal);
            Vec3_Scale(&otherHit->normal, &hit->normal, -1.0f);
            Vec3_Subtract(&hit->velocity, &ball->vel, &other->vel);
            Vec3_Subtract(&otherHit->velocity, &other->vel, &ball->vel);
            timeLeft = left;
        }
    }
    return timeLeft;
}

/* Takes all the balls out of the game. (prototype name) */
void VB_BallDisableAll(void) {
    u32 i;

    for (i = 0; i < MAX_BALLS; i++) {
        g_balls[i].flags &= ~BALL_ENABLED;
    }
}

/* Does the ball lie still? TRUE at 0.1 or less above the ground, when it does not move or is slower than 0.3
   metres per second. */
int Ball_IsAtRest(sBall *ball) {
    if (ball->position.y > 0.1f) {
        return FALSE;
    }
    if (Float_Abs(ball->vel.x) > 0.0f || Float_Abs(ball->vel.y) > 0.0f || Float_Abs(ball->vel.z) > 0.0f) {
        f32 speed = Vec3_GetLength(&ball->vel);

        if (speed < 0.3f) {
            return TRUE;
        }
        return FALSE;
    }
    return TRUE;
}

/* Leaves every ball without an arrow: sBall.arrowId is -1 again. An arrow that is enabled stays so.
   (invented name) */
void Ball_ClearArrows(void) {
    u32 i;

    for (i = 0; i < MAX_BALLS; i++) {
        Ball_SetArrow(&g_balls[i], -1);
    }
}
