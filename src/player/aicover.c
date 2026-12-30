// aicover.c -- the computer when it does not go for the ball: it covers the court, or blocks at the net
//
// Names are invented unless noted. The functions without arguments are about g_player.

#include "ai.h"
#include "ball.h"
#include "common.h"
#include "court.h"
#include "game.h"
#include "gstate.h"
#include "libc.h"
#include "player.h"
#include "plstate.h"
#include "random.h"
#include "team.h"
#include "vec.h"

/* Is his partner at the net? (invented name) */
int Ai_IsPartnerAtNet(void) {
    return Float_Abs(g_players[g_player->index ^ PLAYER_PARTNER].position.x) < 1.2f;
}

/* Before he waits for the ball: back to his place, nobody of his side at the net, and no shot chosen.
   (invented name) */
void Ai_StartWaiting(void) {
    VB_Plyr_GetStartPos2(g_player->index & PLAYER_TEAM, &g_player->vTargetPos);
    g_playerTeam->nearNet = TEAM_NO_PLAYER;
    Ai_ClearShot();
}

/* Goes to the place that his partner leaves free (invented name). */
void Ai_CoverFreeSide(void) {
    if (Player_IsComputer(&g_players[g_player->index ^ PLAYER_PARTNER])) {
        sVec3 position;

        if (Team_HasLowerZ(g_player)) {
            VB_Plyr_GetStartPos2(g_player->index & PLAYER_TEAM, &position);
            Ai_MoveTo(g_player->index, position.x, position.z, AI_STICK_FULL, 0.2f);
        } else {
            VB_Plyr_GetStartPos2((g_player->index & PLAYER_TEAM) | PLAYER_PARTNER, &position);
            Ai_MoveTo(g_player->index, position.x, position.z, AI_STICK_FULL, 0.2f);
        }
    } else {
        if (g_players[g_player->index ^ PLAYER_PARTNER].position.z < -0.25f) {
            VB_Plyr_GetStartPos2((g_player->index & PLAYER_TEAM) | PLAYER_PARTNER, &g_player->vTargetPos);
        } else if (g_players[g_player->index ^ PLAYER_PARTNER].position.z > 0.25f) {
            VB_Plyr_GetStartPos2(g_player->index & PLAYER_TEAM, &g_player->vTargetPos);
        }
        Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, AI_STICK_FULL, 0.2f);
    }
}

/* Covers the free side of the court. Nothing calls it. (prototype name) */
void VB_AI_Cover2_Unknown(void) {
    Ai_CoverFreeSide();
}

/* Covers the free side of the court. Nothing calls it. (prototype name) */
void VB_AI_Cover3_Unknown(void) {
    Ai_CoverFreeSide();
}

/* Notes who of his side is at the net, then waits for the ball: while his partner makes the last touch, or
   covers an attack. (invented name) */
void Ai_Cover(void) {
    if (Float_Abs(gVBPlyrHit[g_player->index ^ PLAYER_PARTNER].hitPos.x) < 2.0f) {
        g_playerTeam->nearNet = g_player->index ^ PLAYER_PARTNER;
    } else if (Float_Abs(g_players[g_player->index].position.x) < 1.2f
               && Float_Abs(g_players[g_player->index ^ PLAYER_PARTNER].position.x) > 1.5f) {
        g_playerTeam->nearNet = g_player->index;
    } else {
        g_playerTeam->nearNet = TEAM_NO_PLAYER;
    }
    Ai_WaitForBall();
}

/*
 * Waits for the ball while the others have it. If his partner is at the net, he goes to where the one who
 * attacks may send it; if he is the one at the net, he goes along it with the ball; or else he covers the
 * court. (invented name)
 */
void Ai_WaitForBall(void) {
    int speed = 60;
    int period = 60;

    if (Ai_IsPartnerAtNet()) {
        f32 limit = g_court.x - 2.0f;
        f32 weight = Ai_GetPlayerRangeValue(AI_SKILL_FOLLOW, g_player);

        if (VB_Plyr_IsSpiking(g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER))) {
            // Between the place that this one first aims at and the one that he sends the ball to
            if (g_game.time % period < 20) {
                g_player->vTargetPos.x = (1.0f - weight)
                    * gVBPlyrSpike[g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER)].vInitial.x;
                g_player->vTargetPos.z = (1.0f - weight)
                    * gVBPlyrSpike[g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER)].vInitial.y;
                g_player->vTargetPos.x += weight
                    * gVBPlyrSpike[g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER)].target.x;
                g_player->vTargetPos.z += weight
                    * gVBPlyrSpike[g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER)].target.y;
                g_player->vTargetPos.x *= 0.8f;
                g_player->vTargetPos.z *= 0.9f;
                if (g_player->vTargetPos.x > limit) {
                    g_player->vTargetPos.x = limit;
                }
                if (g_player->vTargetPos.x < -limit) {
                    g_player->vTargetPos.x = -limit;
                }
            }
            // The worst computer leaves it to its partner
            if (!VB_Game_IsDiffVeryEasy()
                || !Player_IsComputer(&g_players[g_player->index ^ PLAYER_PARTNER])) {
                Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, speed, 0.2f);
            }
        } else if (VB_Plyr_IsSpiking(g_player->index ^ PLAYER_TEAM)) {
            if (g_game.time % period < 20) {
                g_player->vTargetPos.x = (1.0f - weight)
                    * gVBPlyrSpike[g_player->index ^ PLAYER_TEAM].vInitial.x;
                g_player->vTargetPos.z = (1.0f - weight)
                    * gVBPlyrSpike[g_player->index ^ PLAYER_TEAM].vInitial.y;
                g_player->vTargetPos.x += weight
                    * gVBPlyrSpike[g_player->index ^ PLAYER_TEAM].target.x;
                g_player->vTargetPos.z += weight
                    * gVBPlyrSpike[g_player->index ^ PLAYER_TEAM].target.y;
                g_player->vTargetPos.x *= 0.8f;
                g_player->vTargetPos.z *= 0.9f;
                if (g_player->vTargetPos.x > limit) {
                    g_player->vTargetPos.x = limit;
                }
                if (g_player->vTargetPos.x < -limit) {
                    g_player->vTargetPos.x = -limit;
                }
            }
            if (!VB_Game_IsDiffVeryEasy()
                || !Player_IsComputer(&g_players[g_player->index ^ PLAYER_PARTNER])) {
                Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, speed, 0.2f);
            }
        } else {
            f32 scale = 1.1f;

            if (g_game.subGame == SUB_GAME_TUT_MOVE) {
                scale = 1.3f;
            }
            if (g_players[g_player->index ^ PLAYER_PARTNER].position.z < 0.0f) {
                VB_Plyr_GetStartPos2((g_player->index & PLAYER_TEAM) | PLAYER_PARTNER, &g_player->vTargetPos);
                g_player->vTargetPos.x *= scale;
            } else {
                VB_Plyr_GetStartPos2(g_player->index & PLAYER_TEAM, &g_player->vTargetPos);
                g_player->vTargetPos.x *= scale;
            }
            if (g_game.subGame == SUB_GAME_TUT_MOVE && g_tutMove.state == GSTATE_TUT_MOVE_EASY_MOVE_RIGHT) {
                if (g_player->vTargetPos.x > 4.0) {     // sic: a double
                    g_player->vTargetPos.x = 4.0f;
                }
            }
            Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, AI_STICK_FULL, 0.2f);
        }
    } else if (g_playerTeam->nearNet == g_player->index) {
        sVec3 position;
        f32 x;
        f32 z;
        f32 timeLeft;

        Ball_FindAtHeight(&g_balls[g_player->ball], 2.5f, &x, &z, &timeLeft, -1.0f);
        z *= 0.9f;
        if (g_teams[(g_player->index >> 1) ^ 1].touches == 1) {
            if (z > 3.0f) {
                z = 3.0f;
            }
            if (z < -3.0f) {
                z = -3.0f;
            }
        }
        if (timeLeft > 0.0f) {
            g_player->vTargetPos.z = z;
        }
        VB_Plyr_GetStartPos2(g_player->index & PLAYER_TEAM, &position);
        g_player->vTargetPos.x = position.x * 0.2f;
        // The original does the same either way
        if (Float_Abs(g_player->vTargetPos.x - g_player->position.x) > 0.5f) {
            Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, AI_STICK_FULL, 0.2f);
        } else {
            Ai_MoveTo(g_player->index, g_player->vTargetPos.x, g_player->vTargetPos.z, AI_STICK_FULL, 0.2f);
        }
    } else {
        Ai_CoverFreeSide();
    }
}

/* Waits while the others make their second touch. (invented name) */
void Ai_WaitForSecondTouch(void) {
    Ai_WaitForBall();
}

/* Waits while the others make their third touch. (invented name) */
void Ai_WaitForThirdTouch(void) {
    Ai_WaitForBall();
}

/* Chooses how to block one of the others, if he is about to send the ball over the net and it will pass near
   (invented name). */
static void Ai_ChooseBlock(sPlayer *attacker) {
    if (attacker->action >= ACT_DIG_OVER && attacker->action <= ACT_ATTACK_FEINT) {
        sVBPlyrHit *touch = &gVBPlyrHit[attacker->index];
        sVBPlyrSpike *aim = &gVBPlyrSpike[attacker->index];
        f32 ratio = (g_player->position.x - touch->hitPos.x) / (aim->target.x - touch->hitPos.x);
        f32 crossing = touch->hitPos.z + ratio * (aim->target.y - touch->hitPos.z);
        f32 offset = g_player->position.z - crossing;

        if (Float_Abs(offset) < 0.8f) {
            int timeLeft = gVBPlyrHit[attacker->index].predictedHitTime - g_game.time;
            int isPressed = FALSE;

            if (Random_GetFloat() < Ai_GetPlayerRangeValue(AI_SKILL_BLOCK, g_player)) {
                if (timeLeft > 600 && timeLeft < 680) {
                    Ai_PressSquare();
                    isPressed = TRUE;
                }
                if (timeLeft > 300 && timeLeft < 380) {
                    Ai_PressCross();
                    isPressed = TRUE;
                }
                if (isPressed) {
                    if (Random_GetFloat() < 0.5f) {
                        offset *= Random_GetFloat() * 2.0f - 1.0f;
                    }
                    if (offset > 0.3f) {
                        Ai_SetStick(g_player->index, -0.8f, 0.0f);
                    } else if (offset < -0.3f) {
                        Ai_SetStick(g_player->index, 0.8f, 0.0f);
                    } else {
                        Ai_SetStick(g_player->index, 0.0f, 0.0f);
                    }
                }
            }
        }
    }
}

/* Chooses how to block either of the others. (invented name) */
static void Ai_ChooseBlocks(void) {
    Ai_ChooseBlock(&g_players[g_player->index ^ PLAYER_TEAM]);
    Ai_ChooseBlock(&g_players[g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER)]);
}

/* Waits at the net while the others make their first touch. (invented name) */
void Ai_WaitAtNet(void) {
    Ai_WaitForBall();
}

/* At the net while the others make their second touch: waits, and chooses how to block. (invented name) */
void Ai_WaitToBlockSecondTouch(void) {
    Ai_WaitForBall();
    Ai_ChooseBlocks();
}

/* At the net while the others make their third touch: waits, and chooses how to block. (invented name) */
void Ai_WaitToBlockThirdTouch(void) {
    Ai_WaitForBall();
    Ai_ChooseBlocks();
}
