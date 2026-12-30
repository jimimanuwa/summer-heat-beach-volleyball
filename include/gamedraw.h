// gamedraw.h -- draws what is on the court: the level, the players, the balls (every name is invented)

#ifndef GAMEDRAW_H
#define GAMEDRAW_H

#include "common.h"
#include "light.h"
#include "rdrfx.h"
#include "vec.h"

// The sun
typedef struct {
    sVec3 position;
    sVec3 direction;                            // of its light, of length 1
    f32   red;
    f32   green;
    f32   blue;
    sRdrFxColor ambCol;                         // nothing uses it, as in the prototype (prototype name)
} sSun;

extern sVec3 g_defaultLights[MAX_LIGHTS];       // colors, for a character who has none of his own
extern sSun  g_sun;

void GameDraw_Init(void);
void GameDraw_Draw(void);                       // during a game
void GameDraw_DrawHouse(void);                  // behind the front end
void GameDraw_DrawCredits(u32 time);
void Lights_SetColors(const sVec3 *colors);     // MAX_LIGHTS of them

#endif
