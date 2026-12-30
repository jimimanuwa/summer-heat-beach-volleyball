// pathdraw.h -- paths as they come from a file, and lines that show them (names are invented unless noted)

#ifndef PATHDRAW_H
#define PATHDRAW_H

#include "common.h"
#include "path.h"

void PathDraw_Init(void);
void Spline_Term(void);
void Path_Link(sPath *path);                                // offsets become addresses
void Path_LinkSet(sPathSet *set);
void PathDraw_Tangents(const sPath *path, u32 color);
void PathDraw_Points(const sPath *path, u32 color);         // joins them with straight lines
void PathDraw_Curve(const sPath *path, u32 numSteps, u32 color);

#endif
