// movie.h -- the videos that the front end asks for: igmenu.c plays them

#ifndef MOVIE_H
#define MOVIE_H

#include "common.h"

extern int g_movieToPlay;                       // number of the video that Movie_PlayAsked() will play, from
                                                // 1, or 0 (invented name)

void Movie_PlayAsked(void);                     // invented name

#endif
