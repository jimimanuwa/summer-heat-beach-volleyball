// sand.h -- the sand of the beach, which keeps the marks of the feet and of the balls
// Names are invented.

#ifndef SAND_H
#define SAND_H

#include "common.h"
#include "shape.h"
#include "texture.h"
#include "vec.h"

void Sand_Load(void);                           // makes it, flat
void Sand_SetColor(const sShape *shape);        // that of the first vertex of the model of the level
void Sand_Draw(void);

// Each frame: before anything presses the sand, and after
void Sand_ClearChanged(void);
void Sand_LightChanged(void);

void Sand_Press(const sVec3 *position, f32 radius);         // under a foot
void Sand_PressTowards(const sVec3 *position, const sVec3 *velocity, f32 radius);       // under a ball
void Sand_MakeLow(const sVec3 *position, f32 radius);       // under a foot that slides
void Sand_Smooth(void);                         // the marks become shallow

#endif
