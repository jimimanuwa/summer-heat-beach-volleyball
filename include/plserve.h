// plserve.h -- the serve (names are invented unless noted)

#ifndef PLSERVE_H
#define PLSERVE_H

#include "common.h"
#include "game.h"
#include "player.h"
#include "shots.h"

// How much of the time until the hit has passed, in percent
u32  Serve_GetProgress(void);

// A number of sAiTable for one of the serves, by the skill of the player: as Attack_GetSkill()
f32  Serve_GetSkill(f32 (*range)[NUM_SHOTS], const f32 *skills, int shot);

#endif
