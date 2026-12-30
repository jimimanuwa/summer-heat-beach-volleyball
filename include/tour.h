// tour.h -- the tour: twenty tournaments, opened a few at a time, and what they unlock
//
// Names are invented unless noted.

#ifndef TOUR_H
#define TOUR_H

#include "common.h"
#include "setup.h"

// How good the opponents are, of 100: from the first tournament to the last one
typedef struct {
    u8 first;
    u8 last;
} sTourSkills;

extern sTourSkills g_tourSkills[NUM_DIFFICULTIES];      // CHEAT_NAILS changes the last one

void Tour_Init(void);                       // sets what never changes, and forgets the tour of the profile
void Tour_Begin(void);                      // starts the tour anew
void Tour_StartTournament(int index);
void VB_Tournament_DisplayState(void);      // almost nothing is left of what it printed
void Tour_FindNextMatch(void);              // whom the player meets next, or how the tournament ended
void Tour_EndMatch(int isWon, int points, int opponentPoints);
void Tour_StartMatch(void);                 // loads the next match, and starts it
int  Tour_CountLocked(int difficulty, int index);       // what is still locked. -1 for them all
struct sIgMenu *Tour_CreateMenus(void);     // its menus of text

#endif
