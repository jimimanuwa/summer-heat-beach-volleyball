// aiserve.c -- how the computer serves, and how it throws in the game of bowls
//
// The names are invented, but for gAIServeBowl and those that say so, which are the prototype's.

#include "ai.h"
#include "cameras.h"
#include "common.h"
#include "controls.h"
#include "game.h"
#include "libc.h"
#include "player.h"
#include "plserve.h"
#include "plstate.h"
#include "random.h"
#include "vec.h"

#define STICK_PER_METRE     0.7f            // for the best player
#define ANGLE_MARGIN        DEGREES(2)      // near enough to press the button
#define POWER_MARGIN        0.2f

// What the computer wants of a throw
typedef struct {
    u16   yaw;
    u16   pitch;
    f32   power;
    sVec2 target;
    sVec2 stick;                            // when the ball leaves his hand, which curves its way: along the
                                            // net, and across the court
    sVec3 vec;                              // nothing uses these two (prototype names)
    sVec3 hand;
} sAiThrow;

sAiThrow gAIServeBowl;

/* Chooses the serve, and where he serves from (invented name). */
void Ai_ChooseServe(void) {
    Player_GetServePosition(g_player, &g_player->vTargetPos);
    g_player->vTargetPos.z = (Random_GetFloat() * 2.0f - 1.0f) * 3.0f;
    if (Random_GetFloat() < 0.6f) {
        g_player->selectedShot = AI_SHOT_CROSS;
        g_player->desiredShotPower = Random_GetUnsignedRange(80, 91) * 0.01f;
    } else if (Random_GetFloat() < 0.7f) {
        g_player->selectedShot = AI_SHOT_SQUARE;
        g_player->desiredShotPower = Random_GetUnsignedRange(80, 95) * 0.01f;
    } else {
        g_player->selectedShot = AI_SHOT_BOTH;
        g_player->desiredShotPower = Random_GetUnsignedRange(80, 95) * 0.01f;
    }
}

/* Chooses where to aim the serve (invented name). */
static void Ai_ChooseServeAim(void) {
    g_player->vAimingPos.x = (Random_GetFloat() - 0.5f) * 0.4f - g_player->position.z * 0.05f;
    g_player->vAimingPos.z = (Random_GetFloat() - 0.5f) * 0.2f;
    if (g_player->selectedShot == AI_SHOT_BOTH) {
        g_player->vAimingPos.z *= 0.4f;
    }
    if (g_player->selectedShot == AI_SHOT_SQUARE) {
        g_player->vAimingPos.x *= 0.55f;
        g_player->vAimingPos.z *= 0.3f;
    }
    if (g_player->selectedShot == AI_SHOT_CROSS) {
        g_player->vAimingPos.z *= 0.4f;
    }
}

/* Goes to where he serves from, and then begins (invented name). */
void Ai_GoToServe(void) {
    if (Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, 100.0f, 0.2f)) {
        Ai_CenterSticks(g_player->index);
        Ai_PressShot();
        Ai_ChooseServeAim();
    }
}

/* Holds the button of the serve, and aims (invented name). */
void Ai_HoldServe(void) {
    if (Serve_GetProgress() < (u32)(g_player->desiredShotPower * 100.0f) - 2) {
        Ai_PressShot();
    }
    if (Random_GetFloat() < 0.05f) {
        Ai_ChooseServeAim();
    }
    Ai_SetStick(g_player->index, g_player->vAimingPos.x, g_player->vAimingPos.z);
}

/* While his partner serves: his place, and no shot chosen. (invented name) */
void Ai_StartPartnerServe(void) {
    VB_Plyr_GetStartPos2(g_player->index, &g_player->vTargetPos);
    Ai_ClearShot();
}

/* Goes to his place, on the side that his partner leaves free (invented name). */
void Ai_WaitPartnerServe(void) {
    u32 partner = g_player->index ^ PLAYER_PARTNER;
    f32 z = g_players[partner].position.z;

    if (g_player->vTargetPos.z > 0.0f) {
        if (z > 0.75f) {
            g_player->vTargetPos.z = -Float_Abs(g_player->vTargetPos.z);
        }
    } else if (z < -0.75f) {
        g_player->vTargetPos.z = Float_Abs(g_player->vTargetPos.z);
    }
    Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, 100.0f, 0.2f);
}

/* Plans how the computer throws the ball of g_player at a place: where he stands, the way, the power and the
   stick. The first ball, the jack, goes straight; for the others the stick goes from the place towards the
   jack, more the higher sGame.aiSkill is. */
void Ai_PlanThrow(const sVec2 *target) {
    sBall *ball;
    f32 length;

    memcpy(&gAIServeBowl.target, target, sizeof(gAIServeBowl.target));
    if (g_player->ball != 0) {
        gAIServeBowl.stick.y = g_balls[0].position.x - target->x;
        gAIServeBowl.stick.x = g_balls[0].position.z - target->y;
        gAIServeBowl.stick.x *= g_game.aiSkill * 0.01f * STICK_PER_METRE;
        gAIServeBowl.stick.y *= g_game.aiSkill * 0.01f * STICK_PER_METRE;
        if (gAIServeBowl.stick.x > 1.0f) {
            gAIServeBowl.stick.x = 1.0f;
        } else if (gAIServeBowl.stick.x < -1.0f) {
            gAIServeBowl.stick.x = -1.0f;
        }
        if (gAIServeBowl.stick.y > 1.0f) {
            gAIServeBowl.stick.y = 1.0f;
        } else if (gAIServeBowl.stick.y < -1.0f) {
            gAIServeBowl.stick.y = -1.0f;
        }
    } else {
        gAIServeBowl.stick.x = 0.0f;
        gAIServeBowl.stick.y = 0.0f;
    }
    Player_GetServePosition(g_player, &g_player->vTargetPos);
    g_player->vTargetPos.z = (Random_GetFloat() * 2.0f - 1.0f) * 3.0f;
    g_player->selectedShot = AI_SHOT_CROSS;
    ball = &g_bowlThrow.ball;
    ball->prevPos.x = g_player->vTargetPos.x + 0.4f;
    ball->prevPos.y = 0.0f;
    ball->prevPos.z = g_player->vTargetPos.z;
    VB_Ball_FireToGround(ball, &ball->vel, target->x, target->y, 2.3f, ball->prevPos.y, ball->prevPos.y,
                         1.0f);
    gAIServeBowl.yaw = THROW_YAW_MIDDLE - (int)(atan2f(ball->vel.z, ball->vel.x) * ANGLE_PER_RADIAN);
    length = Float_Sqrt(ball->vel.x * ball->vel.x + ball->vel.z * ball->vel.z);
    gAIServeBowl.pitch = -Angle_Get(ball->vel.y, length);
    gAIServeBowl.power = Vec3_GetLength(&ball->vel) * 0.8f;
    if (gAIServeBowl.power < THROW_MIN_POWER) {
        gAIServeBowl.power = THROW_MIN_POWER;
    } else if (gAIServeBowl.power > THROW_MAX_POWER) {
        gAIServeBowl.power = THROW_MAX_POWER;
    }
    gAIServeBowl.yaw = Angle_Clamp(gAIServeBowl.yaw, THROW_YAW_MIDDLE, THROW_YAW_RANGE);
    gAIServeBowl.pitch = Angle_Clamp(gAIServeBowl.pitch, THROW_PITCH_MIDDLE, THROW_PITCH_RANGE);
}

/* Goes to where he throws from, and then begins. */
void Ai_GoToThrow(void) {
    if (Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, 100.0f, 0.04f)) {
        Ai_CenterSticks(g_player->index);
        Ai_PressShot();
    }
}

/* Presses the button when the arrow, which swings by itself, passes by the direction that he wants. */
void Ai_ChooseThrowYaw(void) {
    int yaw = g_bowlThrow.yaw - gAIServeBowl.yaw;

    if (yaw < ANGLE_MARGIN && yaw > -ANGLE_MARGIN) {
        Ai_PressShot();
    }
}

/* Moves the pitch to the one that he wants, and then waits for the power. */
void Ai_ChooseThrowPitch(void) {
    f32 difference = g_bowlThrow.pitch - gAIServeBowl.pitch;

    if (difference < ANGLE_MARGIN && difference > -ANGLE_MARGIN) {
        difference = g_bowlThrow.power - gAIServeBowl.power;
        if (difference < POWER_MARGIN && difference > -POWER_MARGIN) {
            Ai_PressShot();
        }
    } else if (difference < 0.0f) {
        Ai_SetStick(g_player->index, 0.0f, 0.1f);
    } else {
        Ai_SetStick(g_player->index, 0.0f, -0.1f);
    }
}

/* The ball is about to leave his hand: pushes the stick, which Throw_ExitRelease() reads right after this to
   curve its way. */
void Ai_SteerBowl(void) {
    Ai_SetStick(g_player->index, gAIServeBowl.stick.x, gAIServeBowl.stick.y);
    Controls_UpdatePlayer(g_player->index);
}

/* At the end of the walk to the place where he throws from: lets go of the stick and the buttons. */
void Ai_ReleaseControls(void) {
    Ai_CenterSticks(g_player->index);
    Controls_ClearPlayer(g_player->index);
    g_player->action = ACT_NONE;
}
