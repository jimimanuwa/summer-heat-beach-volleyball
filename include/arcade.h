// arcade.h -- the seven matches of the arcade (names are invented, but for VB_Arcade_...): see sSetup.arcade

#ifndef ARCADE_H
#define ARCADE_H

struct sIgMenu;

void VB_Arcade_Init(void);                  // sets what never changes
void VB_Arcade_Start(void);                 // starts it anew
void VB_Arcade_WinMatch(void);              // the player has won a match
void VB_Arcade_LoseMatch(void);             // or lost it
void VB_Arcade_StartMatch(void);            // loads the next match
int  Arcade_CountLocked(int difficulty);    // how many of the things that it unlocks are still locked
struct sIgMenu *Arcade_CreateMenus(void);     // its menus of text
#endif
