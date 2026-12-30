// team.h -- what the two players of a side know of each other: whose ball it is, and the touches
//
// Names are invented unless noted in team.c. sTeam and g_teams are in game.h.

#ifndef TEAM_H
#define TEAM_H

#include "common.h"
#include "player.h"

void Team_ResetTouches(u8 team);
void Team_Update(u8 team);                  // notes where the two are, and who goes for the ball
void Team_UpdateAll(void);
void Team_TouchOver(sPlayer *player);       // a touch that sends the ball to the other side
void Team_TouchWithin(sPlayer *player);     // one that leaves it on this side
void Team_Touch(sPlayer *player);           // either
void Team_FreeTouchOver(sPlayer *player);   // the same three, for a touch that does not count
void Team_FreeTouchWithin(sPlayer *player);
void Team_FreeTouch(sPlayer *player);
void Team_ClearPlayer(u8 index);            // nobody goes for the ball. `index` is of either player
void Team_SetPlayer(sPlayer *player);
void VB_Team_SetNextHitterLocked(u8 index);
int  Team_IsFirst(sPlayer *player);         // will he be at the ball before his partner?
int  Team_CanPartnerReach(sPlayer *player);
int  Team_HasLowerZ(sPlayer *player);       // has he a lower z than his partner?
int  Team_IsFarSide(u8 team);

#endif
