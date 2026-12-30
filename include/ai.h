// ai.h -- what the computer does with the controller of a player (names are invented unless noted)
//
// The handlers that the machines of the players call are in plstate.h.

#ifndef AI_H
#define AI_H

#include "common.h"
#include "game.h"
#include "player.h"

// sPlayer.selectedShot: the buttons that Ai_PressShot() presses
enum {
    AI_SHOT_NONE,
    AI_SHOT_CROSS,
    AI_SHOT_SQUARE,
    AI_SHOT_BOTH = 4,
    AI_SHOT_RELEASE
};

// sPlayer.aiFlags
#define AI_WANTS_INSTANT    0x01            // to press both buttons whenever he can attack at once

// sPlayer.chosenIdealPosition: he does not ask for the ball
#define AI_NO_PLACE         255

#define AI_STICK_FULL       127.0f          // the fastest run

int  Ai_MoveTo(int player, f32 x, f32 z, f32 speed, f32 margin);    // is he there?
int  Ai_MoveToBall(void);                   // is he there?
void Ai_MoveToBallOut(void);
void Ai_CenterSticks(int player);
void Ai_SetStick(int player, f32 x, f32 y);
void Ai_PressCross(void);
void Ai_PressSquare(void);
void Ai_PressCircle(void);
void Ai_ReleaseCross(void);
void Ai_PressShot(void);

// aicover.c
int  Ai_IsPartnerAtNet(void);

// aihit.c
void Ai_GetNearTimes(int *start, int *end, f32 from1, f32 to1, int startTime1, int endTime1,
                     f32 from2, f32 to2, int startTime2, int endTime2);

// aiserve.c
void Ai_PlanThrow(const sVec2 *target);

#endif
