// team.c -- what the two players of a side know of each other: whose ball it is, and the touches
//
// Names are invented unless noted.

#include "common.h"
#include "game.h"
#include "libc.h"
#include "player.h"
#include "plhit.h"
#include "plstate.h"
#include "team.h"

#define REACH           1.5f

sTeam  g_teams[2];
sTeam *g_playerTeam;

void Team_ResetTouches(u8 team) {
    g_teams[team].touches = 1;
    g_teams[team].nearNet = TEAM_NO_PLAYER;
}

/* Notes where the two players are, and chooses who goes for the ball if the computer plays both. */
void Team_Update(u8 team) {
    u8 index1 = team * 2;
    u8 index2 = index1 | 1;

    if (!Player_IsPresent(&g_players[index1]) || !Player_IsPresent(&g_players[index2])) {
        g_teams[team].distance1 = 1.0f;
        g_teams[team].distance2 = 1.0f;
        g_teams[team].player = index1;
        g_teams[team].nearNet = index1;
    } else {
        sVec3 target;
        f32 x;
        f32 z;

        target.x = g_balls[g_players[index1].ball].unk88.x;
        target.z = g_balls[g_players[index1].ball].unk88.y;
        x = g_players[index1].position.x - target.x;
        z = g_players[index1].position.z - target.z;
        g_teams[team].distance1 = Float_Sqrt(x * x + z * z);
        x = g_players[index2].position.x - target.x;
        z = g_players[index2].position.z - target.z;
        g_teams[team].distance2 = Float_Sqrt(x * x + z * z);
        if (g_teams[team].player == TEAM_NO_PLAYER) {
            if (Player_IsComputer(&g_players[index1]) && Player_IsComputer(&g_players[index2])) {
                if (VB_Plyr_WillBallLandOnMyHalfOfCourt(&g_players[index1])) {
                    if (g_game.time - g_balls[g_players[index1].ball].launchTime >= 16) {
                        if (Team_IsFirst(&g_players[index1])) {
                            g_teams[team].player = index1;
                        } else {
                            g_teams[team].player = index2;
                        }
                    }
                }
            }
        }
        if (g_players[index1].position.z < g_players[index2].position.z) {
            g_teams[team].flags |= TEAM_FIRST_HAS_LOWER_Z;
        } else {
            g_teams[team].flags &= ~TEAM_FIRST_HAS_LOWER_Z;
        }
        if (g_players[index1].state != PSTATE_COVER && g_players[index2].state != PSTATE_COVER) {
            if (Float_Abs(g_players[index1].position.x) < Float_Abs(g_players[index2].position.x)) {
                g_teams[team].nearNet = index1;
            } else {
                g_teams[team].nearNet = index2;
            }
        }
    }
}

/* Team_Update() for both teams. Not only once in each step: Ball_SetMotion() calls it too. */
void Team_UpdateAll(void) {
    u8 team;

    for (team = 0; team < 2; team++) {
        Team_Update(team);
    }
}

/* A touch that sends the ball to the other side: it is the turn of the other team, from its first touch, and
   his team waits. If his team has had its three, the ball gets BALL_FOUR_TOUCHES, and the turns stay as they
   are. */
void Team_TouchOver(sPlayer *player) {
    if (g_teams[PLAYER_TEAM_INDEX(player)].touches >= 4) {
        g_balls[player->ball].flags |= BALL_FOUR_TOUCHES;
    } else {
        g_teams[PLAYER_OTHER_TEAM_INDEX(player)].touches = 1;
        g_teams[PLAYER_TEAM_INDEX(player)].touches++;
        g_teams[PLAYER_TEAM_INDEX(player)].touches |= TEAM_WAITS;
        Hit_ClearOtherTeam();
    }
    Stats_ClearTeamActions((player->index ^ PLAYER_TEAM) >> 1);
}

/* A touch that leaves the ball on the same side: the turn is still of his team, and the other one waits. If
   his team has had its three, the ball gets BALL_FOUR_TOUCHES too. Shows the arrow of the first ball, or both
   in Nerd Smash. */
void Team_TouchWithin(sPlayer *player) {
    if (g_teams[PLAYER_TEAM_INDEX(player)].touches >= 4) {
        g_balls[player->ball].flags |= BALL_FOUR_TOUCHES;
    }
    g_teams[PLAYER_TEAM_INDEX(player)].touches++;
    g_teams[PLAYER_OTHER_TEAM_INDEX(player)].touches =
        g_teams[PLAYER_TEAM_INDEX(player)].touches | TEAM_WAITS;
    Marks_Show(MARKS_ARROWS);
    if (g_game.subGame == SUB_GAME_NERD_SMASH) {
        Marks_EnableArrows();
    } else {
        Marks_EnableArrow(0);
    }
}

/* Counts a touch of the ball: over the net if the `hitResult` of his ball is one of BALL_OVER_...
   (Team_TouchOver), and within his side if not (Team_TouchWithin). */
void Team_Touch(sPlayer *player) {
    if (g_balls[player->ball].hitResult < BALL_SAME_SIDE) {
        Team_TouchOver(player);
    } else {
        Team_TouchWithin(player);
    }
}

/* A touch that does not count and sends the ball to the other side: it is the turn of the other team, from
   its first touch, and his team waits with the count that it had. */
void Team_FreeTouchOver(sPlayer *player) {
    g_teams[PLAYER_OTHER_TEAM_INDEX(player)].touches = 1;
    g_teams[PLAYER_TEAM_INDEX(player)].touches |= TEAM_WAITS;
    Hit_ClearOtherTeam();
}

/* A touch that does not count and leaves the ball on the same side: it is the turn of his team again, with
   the count that it had, and the other team waits. Shows the arrows as Team_TouchWithin() does. */
void Team_FreeTouchWithin(sPlayer *player) {
    g_teams[PLAYER_TEAM_INDEX(player)].touches &= ~TEAM_WAITS;
    g_teams[PLAYER_OTHER_TEAM_INDEX(player)].touches =
        g_teams[PLAYER_TEAM_INDEX(player)].touches | TEAM_WAITS;
    Marks_Show(MARKS_ARROWS);
    if (g_game.subGame == SUB_GAME_NERD_SMASH) {
        Marks_EnableArrows();
    } else {
        Marks_EnableArrow(0);
    }
}

/* A touch that does not count: over the net if the `hitResult` of his ball is one of BALL_OVER_...
   (Team_FreeTouchOver), and within his side if not (Team_FreeTouchWithin). */
void Team_FreeTouch(sPlayer *player) {
    if (g_balls[player->ball].hitResult < BALL_SAME_SIDE) {
        Team_FreeTouchOver(player);
    } else {
        Team_FreeTouchWithin(player);
    }
}

/* Nobody goes for the ball. `index` is of either player of the team, here and below. */
void Team_ClearPlayer(u8 index) {
    g_teams[TEAM_FROM_PLAYER(index)].player = TEAM_NO_PLAYER;
    g_teams[TEAM_FROM_PLAYER(index)].flags &= ~TEAM_NEXT_HITTER_LOCKED;
}

void Team_SetPlayer(sPlayer *player) {
    g_teams[PLAYER_TEAM_INDEX(player)].player = player->index;
}

/* Sets TEAM_NEXT_HITTER_LOCKED: one of the two has touched the ball. Nothing reads it. (prototype name) */
void VB_Team_SetNextHitterLocked(u8 index) {
    g_teams[TEAM_FROM_PLAYER(index)].flags |= TEAM_NEXT_HITTER_LOCKED;
}

/* Will the player be at the ball before his partner? */
int Team_IsFirst(sPlayer *player) {
    u8 team = PLAYER_TEAM_INDEX(player);
    f32 distance1 = g_teams[team].distance1;
    f32 distance2 = g_teams[team].distance2;
    u8 index1 = team * 2;
    u8 index2 = team * 2 + 1;

    if (VB_Plyr_AnimIsBlocking(&g_players[index1])) {
        // How long until his animation ends
        int time = g_players[index1].anim.layers[0].state.endTime - g_game.time;

        if (time < 0) {
            time = 0;
        }
        if (g_players[index1].state != PSTATE_GIVE_UP) {
            distance1 += Player_GetRunSpeed(&g_players[index1]) * (time + 100) * 0.001f;
        }
    }
    if (VB_Plyr_AnimIsBlocking(&g_players[index2])) {
        int time = g_players[index2].anim.layers[0].state.endTime - g_game.time;

        if (time < 0) {
            time = 0;
        }
        if (g_players[index2].state != PSTATE_GIVE_UP) {
            distance2 += Player_GetRunSpeed(&g_players[index2]) * (time + 100) * 0.001f;
        }
    }
    if (distance1 < distance2) {
        return team * 2 == player->index;
    } else {
        return team * 2 != player->index;
    }
}

/* Can his partner reach the ball? */
int Team_CanPartnerReach(sPlayer *player) {
    u8 partner = player->index ^ PLAYER_PARTNER;
    u8 team = PLAYER_TEAM_INDEX(player);
    f32 distance;

    if (partner == team * 2) {
        distance = g_teams[team].distance1;
    } else {
        distance = g_teams[team].distance2;
    }
    if (VB_Plyr_AnimIsBlocking(&g_players[partner])) {
        // How long until his animation ends
        int time = g_players[partner].anim.layers[0].state.endTime - g_game.time;

        if (time < 0) {
            time = 0;
        }
        distance += Player_GetRunSpeed(&g_players[partner]) * (time + 200) * 0.001f;
    }
    if (distance < REACH) {
        return TRUE;
    }
    return FALSE;
}

/* Has the player a lower z than his partner? */
int Team_HasLowerZ(sPlayer *player) {
    return (player->index & PLAYER_PARTNER)
           ^ (g_teams[PLAYER_TEAM_INDEX(player)].flags & TEAM_FIRST_HAS_LOWER_Z);
}

int Team_IsFarSide(u8 team) {
    return g_players[team << 1].flags & PLAYER_FAR_SIDE;
}
