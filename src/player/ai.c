// ai.c -- the runs and the buttons of a player that the computer moves
//
// Names are invented unless noted. The functions without arguments are about g_player.

#include "ai.h"
#include "ball.h"
#include "common.h"
#include "controls.h"
#include "court.h"
#include "game.h"
#include "libc.h"
#include "player.h"
#include "plstate.h"
#include "vec.h"

/* Pushes the stick toward a place, `speed` far (AI_STICK_FULL at most). Says if the player is within `margin`
   of it. Once he has been, he can go half a metre farther before he runs again: until then it is TRUE. */
int Ai_MoveTo(int player, f32 x, f32 z, f32 speed, f32 margin) {
    sPlayer *self = &g_players[player];
    sControls *controls = &gStepInput.pad[player];
    f32 offsetX = x - self->position.x;
    f32 offsetZ = z - self->position.z;
    f32 distance = Float_Sqrt(offsetX * offsetX + offsetZ * offsetZ);

    if (distance < margin) {
        self->flags |= PLAYER_ARRIVED;
        return TRUE;
    }
    if (distance > margin + 0.5f) {
        self->flags &= ~PLAYER_ARRIVED;
    } else if (self->flags & PLAYER_ARRIVED) {
        return TRUE;
    }
    offsetX /= distance;
    offsetZ /= distance;
    controls->lastHeld = controls->held;
    controls->held = 0;
    controls->analogButtons[AXIS_LEFT_X] = (int)(speed * offsetZ) + STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_LEFT_Y] = (int)(speed * offsetX) + STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_Y] = STICK_CENTER_BYTE;
    return FALSE;
}

/* Runs to where the ball will be, or a little behind it. Returns if he is there, which nobody looks at. */
int Ai_MoveToBall(void) {
    sBall *ball = &g_balls[g_player->ball];
    f32 offset = 0.2f;

    if (ball->flags & BALL_ATTACKABLE) {
        if (ball->landingTime - g_game.time > 1000) {
            offset = 1.4f;
        } else {
            offset = 0.5f;
        }
    }
    if (Float_Abs(ball->unk88.x) < 3.0f) {
        offset += (3.0f - Float_Abs(ball->unk88.x)) * 0.05f;
    }
    offset *= -VB_Plyr_GetNetDirn(g_player);
    return Ai_MoveTo(g_player->index, ball->unk88.x + offset, ball->unk88.y, 126.0f, 0.2f);
}

/*
 * Runs to where the ball crosses the end of the court or its side, 0.9 m from its way. For a ball that goes
 * out to the north he does nothing: its `break` is missing, and it is taken for one that crosses the south
 * side, which it never does. (invented name)
 */
void Ai_MoveToBallOut(void) {
    sBall *ball = &g_balls[g_player->ball];
    f32 part;                                   // of the way of the ball
    sVec2 target;
    sVec2 side;

    switch (ball->hitResult) {
    case BALL_OVER_OUT_LONG:
        if (ball->unk88.x - ball->startPosition.x == 0.0f) {
            part = -2.0f;
        } else if (ball->unk88.x > 0.0f) {
            part = (g_court.x - ball->startPosition.x) / (ball->unk88.x - ball->startPosition.x);
        } else {
            part = (-g_court.x - ball->startPosition.x) / (ball->unk88.x - ball->startPosition.x);
        }
        break;

    case BALL_OVER_OUT_NORTH:
        if (ball->unk88.y - ball->startPosition.z == 0.0f) {
            part = -2.0f;
        } else {
            part = (g_court.z - ball->startPosition.z) / (ball->unk88.y - ball->startPosition.z);
        }
        // BUG: the original has no `break` here. What is left of this case is the test; the rest is a guess
    case BALL_OVER_OUT_SOUTH:
        if (ball->unk88.y - ball->startPosition.z == 0.0f) {
            part = -2.0f;
        } else {
            part = (-g_court.z - ball->startPosition.z) / (ball->unk88.y - ball->startPosition.z);
        }
        break;

    default:
        return;
    }
    if (part < 0.0f || part > 1.0f) {
        return;
    }
    target.x = part * (ball->unk88.x - ball->startPosition.x);
    target.y = part * (ball->unk88.y - ball->startPosition.z);
    side.x = target.y;
    side.y = -target.x;
    Vec2_NormalizeFast(&side);
    {
        sVec2 toPlayer;

        toPlayer.x = g_player->position.x - ball->startPosition.x;
        toPlayer.y = g_player->position.z - ball->startPosition.z;
        if (Vec2_Dot(&toPlayer, &side) < 0.0f) {
            Vec2_ScaleBy(&side, -0.9f);
        } else {
            Vec2_ScaleBy(&side, 0.9f);
        }
    }
    target.x += ball->startPosition.x + side.x;
    target.y += ball->startPosition.z + side.y;
    Ai_MoveTo(g_player->index, target.x, target.y, 126.0f, 0.05f);
}

/* If he ran to a place now, would the ball come within a metre of him on the way, and lower than 1.8 m? Gives
   the time when they part, or 0 if it would not. Nothing calls it. (invented name) */
u32 Ai_GetCrossingTime(f32 x, f32 z) {
    sVec2 to = { x, z };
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
        f32 ballX;
        f32 ballY;
        f32 ballZ;

        if (end > ballEnd) {
            end = ballEnd;
        }
        if (start < ballStart) {
            start = ballStart;
        }
        Ball_GetPositionAt(ball, start, &ballX, &ballY, &ballZ);
        if (ballY < 1.8f) {
            return end;
        }
        Ball_GetPositionAt(ball, end, &ballX, &ballY, &ballZ);
        if (ballY < 1.8f) {
            return end;
        }
    }
    return 0;
}

/* Lets the sticks go. */
void Ai_CenterSticks(int player) {
    sControls *controls = &gStepInput.pad[player];

    controls->analogButtons[AXIS_LEFT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_LEFT_Y] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_Y] = STICK_CENTER_BYTE;
}

/* Holds the stick: `x` is along the net, and `y` across the court. */
void Ai_SetStick(int player, f32 x, f32 y) {
    sControls *controls = &gStepInput.pad[player];

    controls->analogButtons[AXIS_LEFT_X] = (int)(x * AI_STICK_FULL) + STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_LEFT_Y] = (int)(y * AI_STICK_FULL) + STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_Y] = STICK_CENTER_BYTE;
}

void Ai_PressCross(void) {
    sControls *controls = &gStepInput.pad[g_player->index];

    controls->held |= BUTTON_CROSS;
}

void Ai_PressSquare(void) {
    sControls *controls = &gStepInput.pad[g_player->index];

    controls->held |= BUTTON_SQUARE;
}

/* Nothing calls it. */
void Ai_PressCircle(void) {
    sControls *controls = &gStepInput.pad[g_player->index];

    controls->held |= BUTTON_CIRCLE;
}

/* Cross was held, and it is not any more. */
void Ai_ReleaseCross(void) {
    sControls *controls = &gStepInput.pad[g_player->index];

    controls->held = 0;
    controls->lastHeld |= BUTTON_CROSS;
}

/* Presses the buttons of the shot that he chose. */
void Ai_PressShot(void) {
    switch (g_player->selectedShot) {
    case AI_SHOT_CROSS:
        Ai_PressCross();
        break;

    case AI_SHOT_SQUARE:
        Ai_PressSquare();
        break;

    case AI_SHOT_BOTH:
        Ai_PressCross();
        Ai_PressSquare();
        break;

    case AI_SHOT_RELEASE:
        Ai_ReleaseCross();
        break;
    }
}

/* Lets the sticks go, and does nothing else. (invented name) */
void Ai_StandStill(void) {
    Ai_CenterSticks(g_player->index);
}
