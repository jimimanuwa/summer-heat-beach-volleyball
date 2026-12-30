// plattack.h -- the attacks of the players (names are invented unless noted)

#ifndef PLATTACK_H
#define PLATTACK_H

#include "common.h"
#include "game.h"
#include "player.h"
#include "shots.h"

#define NO_SHOT             99                  // sVBPlyrSpike.shot: he serves

f32 Attack_GetSkill(f32 (*range)[NUM_SHOTS], const f32 *skills, int shot);      // for an attack, from 0
void Aim_Start(void);                                       // g_player begins to aim an attack
void Aim_Reset(void);                                       // of g_player: to the middle
// Where the ball would go to with the stick there. `weight` is that of the first choice
void Aim_GetTarget(sVBPlyrSpike *aim, f32 stickX, f32 stickY, f32 *x, f32 *z, f32 weight);

#endif
