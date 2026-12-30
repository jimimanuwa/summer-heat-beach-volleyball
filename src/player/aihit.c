// aihit.c -- how the computer plays the ball: the shot, the place that it asks for, and the aim of an attack
//
// Names are invented unless noted. The functions without arguments are about g_player.

#include "ai.h"
#include "ball.h"
#include "common.h"
#include "court.h"
#include "game.h"
#include "libc.h"
#include "player.h"
#include "plhit.h"
#include "plstate.h"
#include "random.h"
#include "team.h"
#include "vec.h"

/* Cross more often than not. Both buttons only if the others had counted a touch before the ball came. */
static inline void Ai_ChoosePass(void) {
    g_player->selectedShot = AI_SHOT_CROSS;
    if (Random_GetFloat() < 0.6f) {
        return;
    }
    if (Random_GetFloat() < 0.9f) {
        g_player->selectedShot = AI_SHOT_SQUARE;
    } else if (g_teams[PLAYER_OTHER_TEAM_INDEX(g_player)].touches >= TEAM_WAITS + 2) {
        g_player->selectedShot = AI_SHOT_BOTH;
    }
}

/* Chooses how to pass the ball, and how long to hold the button (invented name). */
static void Ai_ChooseFirstShot(void) {
    if (g_player->selectedShot == AI_SHOT_NONE) {
        Ai_ChoosePass();
        if (Random_GetFloat() < Ai_GetPlayerRangeValue(AI_SKILL_INSTANT, g_player)) {
            g_player->aiFlags |= AI_WANTS_INSTANT;
        } else {
            g_player->aiFlags &= ~AI_WANTS_INSTANT;
        }
    }
    if ((g_player->flags & PLAYER_CAN_ATTACK_INSTANT) && (g_player->aiFlags & AI_WANTS_INSTANT)) {
        g_player->selectedShot = AI_SHOT_BOTH;
    }
    g_player->desiredShotPower = Random_GetUnsignedRange(50, 100) * 0.01f;
}

/* Chooses how to hit the ball at the second touch, square more often than not, and how long to hold the
   button (invented name). */
static void Ai_ChooseSecondShot(void) {
    if (g_player->selectedShot == AI_SHOT_NONE) {
        if (g_balls[g_player->ball].flags & BALL_ATTACKABLE) {
            if (Random_GetFloat() < 0.7f) {
                g_player->selectedShot = AI_SHOT_SQUARE;
            } else if (Random_GetFloat() < 0.7f) {
                g_player->selectedShot = AI_SHOT_CROSS;
            } else {
                g_player->selectedShot = AI_SHOT_BOTH;
            }
        } else if (Random_GetFloat() < 0.97f) {
            g_player->selectedShot = AI_SHOT_SQUARE;
        } else if (Random_GetFloat() < 0.3f) {
            g_player->selectedShot = AI_SHOT_CROSS;
        } else {
            g_player->selectedShot = AI_SHOT_BOTH;
        }
        if (Random_GetFloat() < Ai_GetPlayerRangeValue(AI_SKILL_INSTANT, g_player) * 2.0f) {
            g_player->aiFlags |= AI_WANTS_INSTANT;
        } else {
            g_player->aiFlags &= ~AI_WANTS_INSTANT;
        }
    }
    if ((g_player->flags & PLAYER_CAN_ATTACK_INSTANT) && (g_player->aiFlags & AI_WANTS_INSTANT)) {
        g_player->selectedShot = AI_SHOT_BOTH;
    }
    g_player->desiredShotPower = Random_GetUnsignedRange(50, 90) * 0.01f;
}

/* Chooses how to hit the ball at the third touch, square more often than not, and how long to hold the
   button (invented name). */
static void Ai_ChooseThirdShot(void) {
    if (g_player->selectedShot == AI_SHOT_NONE) {
        if (g_balls[g_player->ball].flags & BALL_ATTACKABLE) {
            if (Random_GetFloat() < 0.7f) {
                g_player->selectedShot = AI_SHOT_SQUARE;
            } else if (Random_GetFloat() < 0.7f) {
                g_player->selectedShot = AI_SHOT_CROSS;
            } else {
                g_player->selectedShot = AI_SHOT_BOTH;
            }
        } else if (Random_GetFloat() < 0.6f) {
            g_player->selectedShot = AI_SHOT_SQUARE;
        } else if (Random_GetFloat() < 0.6f) {
            g_player->selectedShot = AI_SHOT_CROSS;
        } else {
            g_player->selectedShot = AI_SHOT_BOTH;
        }
    }
    g_player->desiredShotPower = Random_GetUnsignedRange(60, 100) * 0.01f;
}

/* Chooses for him (invented name). */
void Ai_ChooseShot(int shot) {
    g_player->selectedShot = shot;
    g_player->desiredShotPower = Random_GetUnsignedRange(50, 100) * 0.01f;
}

/* Will the ball come down in the court, or very near? (invented name) */
static int Ai_IsBallIn(void) {
    f32 marginX = 0.6f;
    f32 marginZ = 0.4f;

    if (Float_Abs(g_balls[g_player->ball].unk88.x) > g_court.x + marginX) {
        return FALSE;
    }
    if (Float_Abs(g_balls[g_player->ball].unk88.y) > g_court.z + marginZ) {
        return FALSE;
    }
    return TRUE;
}

/* The first touch, while his side has not chosen who makes it: he goes for the ball if he comes first and his
   partner cannot reach it. If it goes out he only runs to where it does (invented name). */
void Ai_UpdateFirstTouch(void) {
    switch (g_balls[g_player->ball].hitResult) {
    case BALL_OVER_OUT_NORTH:
    case BALL_OVER_OUT_SOUTH:
    case BALL_OVER_OUT_LONG:
        if (!Ai_IsBallIn()) {
            Ai_MoveToBallOut();
            return;
        }
        break;

    case BALL_SAME_SIDE:
    case BALL_SAME_SIDE_NET_TOP:
        return;
    }
    if (Team_IsFirst(g_player)) {
        if (!Team_CanPartnerReach(g_player)) {
            Ai_MoveToBall();
            if (VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player)) {
                Ai_ChooseFirstShot();
                Ai_PressShot();
            }
        }
    }
}

/* The second touch, while his side has not chosen who makes it: he goes for the ball if he comes first and
   his partner cannot reach it. Nothing, if the ball goes over the net. (invented name) */
void Ai_UpdateSecondTouch(void) {
    switch (g_balls[g_player->ball].hitResult) {
    case BALL_OVER_OUT_NORTH:
    case BALL_OVER_OUT_SOUTH:
    case BALL_OVER_OUT_LONG:
    case BALL_OVER_IN:
    case BALL_OVER_OUTSIDE_PYLON:
        return;
    }
    if (Team_IsFirst(g_player)) {
        if (!Team_CanPartnerReach(g_player)) {
            Ai_MoveToBall();
            if (VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player)) {
                Ai_ChooseSecondShot();
                Ai_PressShot();
            }
        }
    }
}

/* The first touch, when it is his: runs to the ball and hits it. If it goes out he only runs to where it does
   (Ai_MoveToBallOut). (invented name) */
void Ai_TakeFirstTouch(void) {
    switch (g_balls[g_player->ball].hitResult) {
    case BALL_OVER_OUT_NORTH:
    case BALL_OVER_OUT_SOUTH:
    case BALL_OVER_OUT_LONG:
        if (!Ai_IsBallIn()) {
            Ai_MoveToBallOut();
            return;
        }
        break;

    case BALL_SAME_SIDE:
    case BALL_SAME_SIDE_NET_TOP:
        return;
    }
    Ai_MoveToBall();
    Ai_ChooseFirstShot();
    Ai_PressShot();
}

/* The second touch, when it is his. (invented name) */
void Ai_TakeSecondTouch(void) {
    Ai_MoveToBall();
    Ai_ChooseSecondShot();
    Ai_PressShot();
}

/* The third touch, when it is his. (invented name) */
void Ai_TakeThirdTouch(void) {
    Ai_MoveToBall();
    Ai_ChooseThirdShot();
    Ai_PressShot();
}

/* After a touch or a block: if he touched the ball last, he runs to where he asked for it. (invented name) */
void Ai_FollowUp(void) {
    if (g_balls[g_player->ball].playerLastHitIndex == g_player->index) {
        Ai_RunToAskedPlace();
    }
}

/* Where his partner should send the ball of the set to him. FALSE if he does not ask for it.
   (invented name) */
static int Ai_GetAskedPlace(f32 *x, f32 *z) {
    if (g_player->chosenIdealPosition != AI_NO_PLACE) {
        f32 minX;
        f32 maxX;
        f32 minZ;
        f32 maxZ;

        Hit_GetArea(g_player->index ^ PLAYER_PARTNER, AREA_PARTNER + AREA_OF_CHOICE, 1.0f,
                    g_player->chosenIdealPosition, &minX, &maxX, &minZ, &maxZ);
        *x = (minX + maxX) * 0.5f;
        *z = (minZ + maxZ) * 0.5f;
        return TRUE;
    }
    return FALSE;
}

/* Runs to where he asked for the ball (invented name). */
void Ai_RunToAskedPlace(void) {
    u8 anim = VB_Anim_Get(&g_player->anim);
    f32 x;
    f32 z;

    if (anim >= ANIM_STAGGER_FORWARD && anim <= ANIM_STAGGER_FORWARDLEFT) {
        g_player->chosenIdealPosition = AI_NO_PLACE;
    }
    if (Ai_GetAskedPlace(&x, &z)) {
        Ai_MoveTo(g_player->index, x, z, 126.0f, 0.2f);
    }
}

/* The line through two points: value = slope * time + start (invented name). */
static void Ai_GetLine(f32 *slope, f32 *start, f32 from, f32 to, f32 time1, f32 time2) {
    *slope = (to - from) / (time2 - time1);
    *start = to - *slope * time2;
}

/* The times between which two things that move along an axis are nearer than a metre. Each goes from a place
   to another between two times (invented name). */
void Ai_GetNearTimes(int *start, int *end, f32 from1, f32 to1, int startTime1, int endTime1,
                     f32 from2, f32 to2, int startTime2, int endTime2) {
    f32 slope1;
    f32 base1;
    f32 slope2;
    f32 base2;
    f32 time1;
    f32 time2;

    Ai_GetLine(&slope1, &base1, from1, to1, startTime1, endTime1);
    Ai_GetLine(&slope2, &base2, from2, to2, startTime2, endTime2);
    slope1 -= slope2;
    base1 -= base2;
    time1 = (-base1 - 1.0f) / slope1;
    time2 = (-base1 + 1.0f) / slope1;
    if (time1 < time2) {
        *start = time1;
        *end = time2;
    } else {
        *start = time2;
        *end = time1;
    }
}

/* If he ran to where he asks for the ball, would it come within a metre of him on the way, and lower than
   1.8 m? Gives the time when they part, or 0 if it would not, or if he asks for nothing. (invented name) */
static u32 Ai_GetAskedCrossingTime(void) {
    sVec2 to;

    if (Ai_GetAskedPlace(&to.x, &to.y)) {
        sBall *ball = &g_balls[g_player->ball];
        sVec2 from;
        sVec2 way;
        sVec2 ballFrom;
        sVec2 ballTo;
        int now;
        int arrival;
        int ballStart;
        int ballEnd;
        int startX;
        int endX;
        int startZ;
        int endZ;
        int start;
        int end;

        from.x = g_player->position.x;
        from.y = g_player->position.z;
        now = g_game.time;
        Vec2_Subtract(&way, &from, &to);
        arrival = Vec2_GetLength(&way) * 1000.0f / Player_GetRunSpeed(g_player);
        arrival += now;
        ballFrom.x = ball->startPosition.x;
        ballFrom.y = ball->startPosition.z;
        ballStart = ball->launchTime;
        ballTo.x = ball->unk88.x;
        ballTo.y = ball->unk88.y;
        ballEnd = ball->landingTime;
        Ai_GetNearTimes(&startX, &endX, from.x, to.x, now, arrival, ballFrom.x, ballTo.x, ballStart, ballEnd);
        Ai_GetNearTimes(&startZ, &endZ, from.y, to.y, now, arrival, ballFrom.y, ballTo.y, ballStart, ballEnd);
        start = startX;
        if (start < startZ) {
            start = startZ;
        }
        end = endX;
        if (end > endZ) {
            end = endZ;
        }
        if (start < ballEnd && end > ballStart) {
            f32 x;
            f32 y;
            f32 z;

            if (end > ballEnd) {
                end = ballEnd;
            }
            if (start < ballStart) {
                start = ballStart;
            }
            Ball_GetPositionAt(ball, start, &x, &y, &z);
            if (y < 1.8f) {
                return end;
            }
            Ball_GetPositionAt(ball, end, &x, &y, &z);
            if (y < 1.8f) {
                return end;
            }
        }
    }
    return 0;
}

/* Chooses the place where he asks for the ball: one of the three that he gets to without crossing its way, or
   else the one where he crosses it soonest. The first that he tries is at random. (invented name) */
void Ai_ChooseAskedPlace(void) {
    int bestTime = 9999999;
    u32 best = 99;
    u32 i;

    g_player->chosenIdealPosition = Random_GetUnsignedRange(0, 2);
    for (i = 0; i < 3; i++) {
        int time = Ai_GetAskedCrossingTime() - g_game.time;

        if (time < bestTime) {
            bestTime = time;
            best = g_player->chosenIdealPosition;
        }
        g_player->chosenIdealPosition = (g_player->chosenIdealPosition + 1) % 3;
    }
    if (Pick_IsDive(g_player->pick)) {
        if (best == 0 && g_player->position.z < -1.0f) {
            best = 1;
        }
        if (best == 2 && g_player->position.z > 1.0f) {
            best = 1;
        }
    }
    g_player->chosenIdealPosition = best;
    if (g_game.subGame == SUB_GAME_TUT_SET && Tutorial_IsAdvanced()) {
        g_player->chosenIdealPosition = TutSet_GetAskedPlace();
    }
}

/* Chooses again where to ask for the ball, after his touch. (invented name) */
void Ai_AskAgain(void) {
    Ai_ChooseAskedPlace();
}

/* Holds the button until the gauge is where he wants it (invented name). */
void Ai_HoldShot(void) {
    f32 limit = Ai_GetPlayerRangeValue(AI_SKILL_HOLD, g_player) * g_player->desiredShotPower;

    if (Hit_GetHeld(FALSE) < limit) {
        Ai_PressShot();
    }
}

/* Forgets the shot that he chose. (invented name) */
void Ai_ClearShot(void) {
    g_player->selectedShot = AI_SHOT_NONE;
    g_player->aiFlags &= ~AI_WANTS_INSTANT;
}

/* Chooses where to aim: how far from the middle along the net is by his skill, and how deep, by chance
   (invented name). */
void Ai_ChooseAim(void) {
    int isOutOfRange = TRUE;
    f32 low = Ai_GetPlayerRangeValue(AI_SKILL_AIM_LOW, g_player);
    f32 high = Ai_GetPlayerRangeValue(AI_SKILL_AIM_HIGH, g_player);

    do {
        g_player->vAimingPos.x = Random_GetFloat() - 0.5f;
        g_player->vAimingPos.z = Random_GetFloat() - 0.5f;
        if (low >= high) {
            break;
        }
        if (Float_Abs(g_player->vAimingPos.x) > low && Float_Abs(g_player->vAimingPos.x) < high) {
            isOutOfRange = FALSE;
        }
    } while (isOutOfRange);
}

/* Aims the attack, away from the edges of the court (invented name). */
void Ai_AimAttack(void) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    sVBPlyrHit *touch = &gVBPlyrHit[g_player->index];
    f32 strength = Ai_GetPlayerRangeValue(AI_SKILL_STICK, g_player);
    int time = Ai_GetPlayerRangeValue(AI_SKILL_AIM_TIME, g_player);

    if (Float_Abs(aim->targetRatio.x) < VEC_EPSILON && Float_Abs(aim->targetRatio.y) < VEC_EPSILON) {
        if (touch->predictedHitTime - g_game.time > time) {
            Ai_SetStick(g_player->index, 0.0f, 0.0f);
        } else {
            f32 x = g_player->vAimingPos.x * 0.4f;
            f32 z = g_player->vAimingPos.z * 0.4f;

            Ai_SetStick(g_player->index, strength * x, strength * z);
        }
    } else {
        if (aim->target.y < 0.2f - g_court.z) {
            g_player->vAimingPos.x = Float_Abs(g_player->vAimingPos.x);
        }
        if (aim->target.y > g_court.z - 0.2f) {
            g_player->vAimingPos.x = -Float_Abs(g_player->vAimingPos.x);
        }
        if (aim->target.x < 0.5f - g_court.x) {
            g_player->vAimingPos.z = Float_Abs(g_player->vAimingPos.z);
        }
        if (aim->target.x > g_court.x - 0.5f) {
            g_player->vAimingPos.z = -Float_Abs(g_player->vAimingPos.z);
        }
        Ai_SetStick(g_player->index, strength * g_player->vAimingPos.x, strength * g_player->vAimingPos.z);
    }
    Ai_HoldShot();
}
