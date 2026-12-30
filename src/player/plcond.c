// plcond.c -- conditions that take a player from state to state, shared by the machines of every game
//
// They work on g_player and g_playerTeam. The states that the comments name are those of a match (plmatch.c);
// the other games use some of the conditions between states of their own. A player is free when his animation
// can be stopped (VB_Plyr_AnimIsBlocking is false). Names are invented unless noted.

#include "ai.h"
#include "common.h"
#include "game.h"
#include "player.h"
#include "plstate.h"
#include "team.h"

/* Takes the name of the machine of a game, at its start (g_plMatchName and the others, all "NULL"). Empty
   (invented name). */
void PlCond_SetName(const char *name) {
}

/* Empty. Never called. (prototype name) */
void VBStateMachHistoryAdd(u8 state, u8 player) {
}

/* Empty. VB_Game_UpdateLogic() calls it in each step of the game. (prototype name) */
void VBStateMachHistoryStateDisplay(void) {
}

/* Empty. Never called. (prototype name) */
void VBStateMachHistoryDisplayPlyrState(void) {
}

/* Sets PLAYER_ANALOG_DISABLED of g_player. Never called. (prototype name) */
void VB_SMP_SetDisableAnalog(void) {
    g_player->flags |= PLAYER_ANALOG_DISABLED;
}

/* Centres the sticks of g_player if PLAYER_ANALOG_DISABLED is set, and clears it. Never called.
   (prototype name) */
void VB_SMP_TestDisableAnalog(void) {
    if (g_player->flags & PLAYER_ANALOG_DISABLED) {
        Ai_CenterSticks(g_player->index);
    }
    g_player->flags &= ~PLAYER_ANALOG_DISABLED;
}

/* Always false. Nothing uses it. */
int PlCond_Never(void) {
    return FALSE;
}

/* Always true. */
int PlCond_Always(void) {
    return TRUE;
}

/* He has chosen a serve (ACT_SERVE_...): from PSTATE_SERVE_CHOOSE to PSTATE_SERVE_TOSS (invented name). */
int PlCond_IsServeChosen(void) {
    if (g_player->action == ACT_SERVE_OVERARM || g_player->action == ACT_SERVE_UNDERARM
        || g_player->action == ACT_SERVE_SKY || g_player->action == ACT_SERVE_JUMP) {
        return TRUE;
    }
    return FALSE;
}

/* Always false: it guards PSTATE_SERVE_GAUGE to PSTATE_SERVE_SECOND_GAUGE. (prototype name) */
int VB_SMPTransTest_StartPowerBar(void) {
    return FALSE;
}

/* Always false: it guards PSTATE_SERVE_SECOND_GAUGE to PSTATE_SERVE_TOSS. (prototype name) */
int VB_SMPTransTest_EndPowerBar(void) {
    return FALSE;
}

/* The ball of the serve is in the air: from PSTATE_SERVE_TOSS to PSTATE_SERVE_HIT (invented name). */
int PlCond_IsTossed(void) {
    return g_serve.flags & SERVE_TOSSED;
}

/* He touched the ball last (sBall.playerLastHitIndex): after his serve, to
 * PSTATE_BACK_THEIR_FIRST (invented name). */
int PlCond_TouchedLast(void) {
    return g_balls[g_player->ball].playerLastHitIndex == g_player->index;
}

/* He has chosen a hit, of any kind: from ..._MINE or ..._OPEN to ..._GO. His team takes him for the ball
   (Team_SetPlayer), unless the hit is one of the two ACT_LAST_CHANCE... (invented name). */
int PlCond_HasChosenHit(void) {
    if (g_player->action >= ACT_DIG_OVER) {
        if (g_player->action < ACT_LAST_CHANCE) {
            Team_SetPlayer(g_player);
        }
        return TRUE;
    }
    return FALSE;
}

/* His action is no longer the one of gVBPlyrHit: from ..._GO, ..._SWING or ..._HIT back to ..._MINE
   (invented name). */
int PlCond_HasChangedAction(void) {
    return g_player->action != gVBPlyrHit[g_player->index].action;
}

/* He has chosen to send the ball over the net, and neither with a dive nor with a reflex of one arm. His team
   takes him for the ball even when it is with one of these: to PSTATE_ATTACK_GO (invented name). */
int PlCond_HasChosenAttack(void) {
    if (g_player->action == ACT_ATTACK_POWER || g_player->action == ACT_ATTACK_FEINT
        || g_player->action == ACT_ATTACK_POSITIONAL || g_player->action == ACT_ATTACK_INSTANT
        || g_player->action == ACT_DIG_OVER || g_player->action == ACT_VOLLEY_OVER) {
        Team_SetPlayer(g_player);
        if (Pick_IsDive(g_player->pick)) {
            return FALSE;
        }
        if (Pick_IsOneArmReflex(g_player->pick)) {
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

/* It is time to swing: Hit_Wait() has set HIT_SWING_DUE, and sVBPlyrHit.startHitTime has come. For a
   HIT_LAST_CHANCE the first of the two is enough. From ..._GO to ..._SWING (invented name). */
int PlCond_IsSwingTime(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

    if (pPlyrHit->flags & HIT_SWING_DUE) {
        if (g_game.nextSetTime >= pPlyrHit->startHitTime || (pPlyrHit->flags & HIT_LAST_CHANCE)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* He or his partner has met the ball, or has only a HIT_LAST_CHANCE: from PSTATE_FIRST_SWING to
   PSTATE_FIRST_HIT. Only HIT_UNEXPECTED is cleared here. A hit sets HIT_ATTACKED or HIT_SENT, and they
   stay until the players are put in place for another rally: after the first hit of the pair this is TRUE at
   once (invented name). */
int PlCond_HasHit(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

    if ((pPlyrHit->flags & HIT_FLAG_02) || (pPlyrHit->flags & HIT_ATTACKED)
        || (pPlyrHit->flags & HIT_SENT) || (pPlyrHit->flags & HIT_LAST_CHANCE)
        || (pPlyrHit->flags & HIT_UNEXPECTED)) {
        pPlyrHit->flags &= ~HIT_UNEXPECTED;
        return TRUE;
    }
    pPlyrHit = &gVBPlyrHit[g_player->index ^ PLAYER_PARTNER];
    if ((pPlyrHit->flags & HIT_FLAG_02) || (pPlyrHit->flags & HIT_ATTACKED)
        || (pPlyrHit->flags & HIT_SENT) || (pPlyrHit->flags & HIT_LAST_CHANCE)
        || (pPlyrHit->flags & HIT_UNEXPECTED)) {
        pPlyrHit->flags &= ~HIT_UNEXPECTED;
        return TRUE;
    }
    return FALSE;
}

/* PlCond_HasHit, for the second touch: from PSTATE_SECOND_SWING to PSTATE_SECOND_HIT (invented name). */
int PlCond_HasHitSecond(void) {
    return PlCond_HasHit();
}

/* PlCond_HasHit, for the third touch, a fourth one and an attack: from ..._SWING to ..._HIT (invented
   name). */
int PlCond_HasHitThird(void) {
    return PlCond_HasHit();
}

/* The ball hit him before he went for it: Hit_HitUnexpected() has set HIT_UNEXPECTED, which is cleared
   here. To the ..._PARTNERS of the next touch, or to PSTATE_BACK_THEIR_FIRST after the third (invented
   name). */
int PlCond_HasTouched(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

    if (pPlyrHit->flags & HIT_UNEXPECTED) {
        pPlyrHit->flags &= ~HIT_UNEXPECTED;
        return TRUE;
    }
    return FALSE;
}

/* His animation can be stopped (VB_Plyr_AnimIsBlocking is false): from ..._HIT or ..._AFTER to the next state
   (invented name). */
int PlCond_IsFree(void) {
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* He is free, and PlCond_MustCover: to PSTATE_COVER (invented name). */
int PlCond_IsFreeToCover(void) {
    if (VB_Plyr_AnimIsBlocking(g_player)) {
        return FALSE;
    }
    return PlCond_MustCover();
}

/* The next touch of his side is the second, and he is free: from PSTATE_ATTACK_AFTER to PSTATE_SECOND_MINE
   (invented name). */
int PlCond_IsFreeForSecond(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 2) {
        return FALSE;
    }
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* The next touch of his side is the second, he touched the ball last, and he is free: from
   PSTATE_ATTACK_AFTER to PSTATE_SECOND_PARTNERS (invented name). */
int PlCond_LeftSecondToPartner(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 2) {
        return FALSE;
    }
    if (g_balls[g_player->ball].playerLastHitIndex != g_player->index) {
        return FALSE;
    }
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* The next touch of his side is the third, and he is free: from PSTATE_ATTACK_AFTER to PSTATE_THIRD_MINE
   (invented name). */
int PlCond_IsFreeForThird(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 3) {
        return FALSE;
    }
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* The next touch of his side is the third, he touched the ball last, and he is free: from PSTATE_ATTACK_AFTER
   to PSTATE_THIRD_PARTNERS (invented name). */
int PlCond_LeftThirdToPartner(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 3) {
        return FALSE;
    }
    if (g_balls[g_player->ball].playerLastHitIndex != g_player->index) {
        return FALSE;
    }
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* The next touch of his side is the fourth or a later one, and he is free: to PSTATE_FOURTH_MINE
   (invented name). */
int PlCond_IsFreeForFourth(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches < 4) {
        return FALSE;
    }
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches >= TEAM_WAITS) {
        return FALSE;
    }
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* He is free, and the next touch of his side is still the first: he missed the ball. From PSTATE_FIRST_HIT or
   ..._AFTER to PSTATE_FIRST_OPEN (invented name). */
int PlCond_IsFirstNext(void) {
    if (!VB_Plyr_AnimIsBlocking(g_player)) {
        if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 1) {
            return TRUE;
        }
    }
    return FALSE;
}

/* He is free, and the next touch of his side is still the second: he missed the ball. From PSTATE_SECOND_HIT
   or ..._AFTER to PSTATE_SECOND_MINE (invented name). */
int PlCond_IsSecondNext(void) {
    if (!VB_Plyr_AnimIsBlocking(g_player)) {
        if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 2) {
            return TRUE;
        }
    }
    return FALSE;
}

/* He is free, and the next touch of his side is still the third: he missed the ball. From PSTATE_THIRD_HIT or
   ..._AFTER to PSTATE_THIRD_MINE (invented name). */
int PlCond_IsThirdNext(void) {
    if (!VB_Plyr_AnimIsBlocking(g_player)) {
        if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 3) {
            return TRUE;
        }
    }
    return FALSE;
}

/* His partner touched the ball last (sBall.playerLastHitIndex) (invented name). */
int PlCond_PartnerTouchedLast(void) {
    return g_balls[g_player->ball].playerLastHitIndex == (g_player->index ^ PLAYER_PARTNER);
}

/* The next touch of his side is the second, and his partner touched the ball last: to PSTATE_SECOND_MINE
   (invented name). */
int PlCond_IsSecondMine(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 2) {
        return FALSE;
    }
    return PlCond_PartnerTouchedLast();
}

/* The next touch of his side is the third, and his partner touched the ball last: to PSTATE_THIRD_MINE
   (invented name). */
int PlCond_IsThirdMine(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 3) {
        return FALSE;
    }
    return PlCond_PartnerTouchedLast();
}

/* The next touch of his side is the fourth or a later one, and his partner touched the ball last: from
   PSTATE_COVER to PSTATE_FOURTH_MINE (invented name). */
int PlCond_IsFourthMine(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches < 4) {
        return FALSE;
    }
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches >= TEAM_WAITS) {
        return FALSE;
    }
    return PlCond_PartnerTouchedLast();
}

/* He is free, and PlCond_IsSecondMine: from PSTATE_FIRST_HIT (invented name). */
int PlCond_IsFreeForSecondMine(void) {
    if (!VB_Plyr_AnimIsBlocking(g_player)) {
        return PlCond_IsSecondMine();
    }
    return FALSE;
}

/* His side waits (TEAM_WAITS): the ball went over the net, to PSTATE_BACK_THEIR_FIRST (invented name). */
int PlCond_IsBallOver(void) {
    return g_playerTeam->touches >= TEAM_WAITS;
}

/* The other side waits: the ball comes over the net to his side, to PSTATE_FIRST_OPEN (invented name). */
int PlCond_IsBallComing(void) {
    return g_teams[PLAYER_OTHER_TEAM_INDEX(g_player)].touches >= TEAM_WAITS;
}

/* The ball will not be where he expected it: it comes down at another time (sBall.landingTime) than when he
   went for it (sVBPlyrHit.hitGroundTime). Not after a touch of his own, nor when the ball is dead, nor for a
   HIT_LAST_CHANCE. To PSTATE_GIVE_UP (invented name). */
int PlCond_MustGiveUp(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

    if (!(pPlyrHit->flags & HIT_LAST_CHANCE)) {
        if (g_balls[g_player->ball].landingTime != pPlyrHit->hitGroundTime) {
            if (g_balls[g_player->ball].playerLastHitIndex != g_player->index) {
                if (g_balls[g_player->ball].flags & BALL_PLAYABLE) {
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

/* The ball does not come down on his side (VB_Plyr_WillBallLandOnMyHalfOfCourt): from PSTATE_GIVE_UP to
   PSTATE_BACK_THEIR_FIRST (invented name). */
int PlCond_IsBallAway(void) {
    return !VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player);
}

/* The next touch of his side is the first, and the ball comes down on it: from PSTATE_GIVE_UP to
   PSTATE_FIRST_OPEN (invented name). */
int PlCond_IsFirstOnSide(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 1) {
        return FALSE;
    }
    return VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player);
}

/* The next touch of his side is the second, and the ball comes down on it: from PSTATE_GIVE_UP to
   PSTATE_SECOND_OPEN (invented name). */
int PlCond_IsSecondOnSide(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 2) {
        return FALSE;
    }
    return VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player);
}

/* The next touch of his side is the third, and the ball comes down on it: from PSTATE_GIVE_UP to
   PSTATE_THIRD_MINE (invented name). */
int PlCond_IsThirdOnSide(void) {
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches != 3) {
        return FALSE;
    }
    return VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player);
}

/* The ball does not come down on his side. No state uses its transition, to PSTATE_BACK_THEIR_FIRST: the one
   of PlCond_IsBallAway, which asks the same, does that. (prototype name) */
int VB_SMPTransTest_BallLandingOnWrongSide(void) {
    return !VB_Plyr_WillBallLandOnMyHalfOfCourt(g_player);
}

/* He plays a reaction to the point (ANIM_INSTANTREACT_...): from PSTATE_POINT_OVER to PSTATE_STAND.
   (prototype name) */
int VB_SMPTransTest_InstantReactionPlayed(void) {
    if (VB_Anim_Get(&g_player->anim) >= ANIM_INSTANTREACT_WINFIRST
        && VB_Anim_Get(&g_player->anim) <= ANIM_INSTANTREACT_LOSELAST) {
        return TRUE;
    }
    return FALSE;
}

/* g_match.bUseUmpire is set: from PSTATE_POINT_OVER to PSTATE_FACE_UMPIRE (invented name). */
int PlCond_IsUmpireUsed(void) {
    return g_match.bUseUmpire != 0;
}

/* He has chosen a block (ACT_BLOCK_...): from ..._NET_... to ..._BLOCK_... (invented name). */
int PlCond_HasChosenBlock(void) {
    return g_player->action == ACT_BLOCK_SHALLOW || g_player->action == ACT_BLOCK_DEEP;
}

/* He is free: his block is over. From ..._BLOCK_... back to ..._NET_... (invented name). */
int PlCond_IsBlockOver(void) {
    return !VB_Plyr_AnimIsBlocking(g_player);
}

/* He is free, and PlCond_IsBallComing: from a block (invented name). */
int PlCond_IsFreeAndBallComing(void) {
    if (VB_Plyr_AnimIsBlocking(g_player)) {
        return FALSE;
    }
    return PlCond_IsBallComing();
}

/* He is free, and PlCond_IsBallOver: from a block (invented name). */
int PlCond_IsFreeAndBallOver(void) {
    if (VB_Plyr_AnimIsBlocking(g_player)) {
        return FALSE;
    }
    return PlCond_IsBallOver();
}

/* The ball stays on his side after his block, which counts as the first touch: he is free, the last touch was
   his block (BALL_BLOCKED), and the next one is the second. To PSTATE_SECOND_OPEN: he may touch it again
   (invented name). */
int PlCond_IsSecondOpenAfterBlock(void) {
    if (VB_Plyr_AnimIsBlocking(g_player)) {
        return FALSE;
    }
    if (!PlCond_IsBallComing()) {
        return FALSE;
    }
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 2
        && (g_balls[g_player->ball].flags & BALL_BLOCKED)
        && g_balls[g_player->ball].playerLastHitIndex == g_player->index) {
        return TRUE;
    }
    return FALSE;
}

/* He is free after a block, the ball is on his side, the next touch is the third, and his partner touched the
   ball last: to PSTATE_THIRD_MINE (invented name). */
int PlCond_IsThirdMineAfterBlock(void) {
    if (VB_Plyr_AnimIsBlocking(g_player)) {
        return FALSE;
    }
    if (!PlCond_IsBallComing()) {
        return FALSE;
    }
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 3
        && g_balls[g_player->ball].playerLastHitIndex == (g_player->index ^ PLAYER_PARTNER)) {
        return TRUE;
    }
    return FALSE;
}

/* He is free after a block, the ball is on his side, the next touch is the second, and his partner touched
   the ball last, but not with a block (BALL_BLOCKED): to PSTATE_SECOND_MINE (invented name). */
int PlCond_IsSecondMineAfterBlock(void) {
    if (VB_Plyr_AnimIsBlocking(g_player)) {
        return FALSE;
    }
    if (!PlCond_IsBallComing()) {
        return FALSE;
    }
    if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 2
        && !(g_balls[g_player->ball].flags & BALL_BLOCKED)
        && g_balls[g_player->ball].playerLastHitIndex == (g_player->index ^ PLAYER_PARTNER)) {
        return TRUE;
    }
    return FALSE;
}

/* The ball can be attacked, or his partner has chosen to send it over the net: from PSTATE_SECOND_PARTNERS to
   PSTATE_COVER (invented name). */
int PlCond_MustCover(void) {
    if (g_balls[g_player->ball].flags & BALL_ATTACKABLE) {
        return TRUE;
    } else {
        switch (g_players[g_player->index ^ PLAYER_PARTNER].action) {
        case ACT_DIG_OVER:
        case ACT_VOLLEY_OVER:
        case ACT_ATTACK_POWER:
        case ACT_ATTACK_POSITIONAL:
        case ACT_ATTACK_INSTANT:
        case ACT_ATTACK_FEINT:
            return TRUE;
        }
        return FALSE;
    }
}

/* Always true: from PSTATE_THIRD_PARTNERS to PSTATE_COVER. (prototype name) */
int VB_SMPTransTest_HesPlayingOverThird(void) {
    return TRUE;
}

/* The other side waits: the serve comes over the net to his side, from PSTATE_RECEIVE_SERVE to
   PSTATE_FIRST_OPEN (invented name). */
int PlCond_IsServeComing(void) {
    return g_teams[PLAYER_OTHER_TEAM_INDEX(g_player)].touches >= TEAM_WAITS;
}

/* His side waits: the serve of his partner went over the net, from PSTATE_PARTNER_SERVES to
   PSTATE_BACK_THEIR_FIRST (invented name). */
int PlCond_IsServeOver(void) {
    if (g_playerTeam->touches >= TEAM_WAITS) {
        return TRUE;
    }
    return FALSE;
}

/* His team chose him for the next touch (sTeam.player): to ..._MINE (invented name). */
int PlCond_IsChosen(void) {
    if (g_playerTeam->player == TEAM_NO_PLAYER) {
        return FALSE;
    }
    if (g_playerTeam->player == g_player->index) {
        return TRUE;
    }
    return FALSE;
}

/* His team chose his partner for the next touch (sTeam.player): to ..._PARTNERS (invented name). */
int PlCond_IsPartnerChosen(void) {
    if (g_playerTeam->player == TEAM_NO_PLAYER) {
        return FALSE;
    }
    if (g_playerTeam->player == (g_player->index ^ PLAYER_PARTNER)) {
        return TRUE;
    }
    return FALSE;
}

/* His team chose nobody: to PSTATE_SECOND_OPEN (invented name). */
int PlCond_IsNobodyChosen(void) {
    return g_playerTeam->player == TEAM_NO_PLAYER;
}

/* The next touch of his side is not the first, and his partner touched the ball last: from PSTATE_FIRST_OPEN
   to PSTATE_SECOND_MINE (invented name). */
int PlCond_IsAfterPartner(void) {
    if (g_playerTeam->touches == 1) {
        return FALSE;
    }
    if (g_balls[g_player->ball].playerLastHitIndex == (g_player->index ^ PLAYER_PARTNER)) {
        return TRUE;
    }
    return FALSE;
}

/* The next touch of his side is not the first, and he touched the ball last: from PSTATE_FIRST_OPEN to
   PSTATE_SECOND_PARTNERS (invented name). */
int PlCond_IsAfterHim(void) {
    if (g_playerTeam->touches == 1) {
        return FALSE;
    }
    if (g_balls[g_player->ball].playerLastHitIndex == g_player->index) {
        return TRUE;
    }
    return FALSE;
}

/* The other side has touched the ball once or more: to ..._THEIR_SECOND (invented name). */
int PlCond_IsTheirSecond(void) {
    return g_teams[PLAYER_OTHER_TEAM_INDEX(g_player)].touches >= 2;
}

/* The other side has touched the ball twice or more: to ..._THEIR_THIRD (invented name). */
int PlCond_IsTheirThird(void) {
    return g_teams[PLAYER_OTHER_TEAM_INDEX(g_player)].touches >= 3;
}

/* He is less than 1.1 from the net: to ..._NET_... (invented name). */
int PlCond_IsNearNet(void) {
    return Float_Abs(g_player->position.x) < 1.1f;
}

/* He is more than 1.5 from the net: to ..._BACK_... (invented name). */
int PlCond_IsAwayFromNet(void) {
    return Float_Abs(g_player->position.x) > 1.5f;
}

/* Nobody may play the ball any more (none of BALL_PLAYABLE is set): the rally is over, to PSTATE_POINT_OVER.
   The machines of the games (gstate.h) use it too (invented name). */
int PlCond_IsBallDead(void) {
    return !(g_balls[g_player->ball].flags & BALL_PLAYABLE);
}

/* The ball went under the net (BALL_NET_CROSS_ERROR): to PSTATE_POINT_OVER. (prototype name) */
int VB_SMPTransTest_NetCrossError(void) {
    if (g_balls[g_player->ball].flags & BALL_NET_CROSS_ERROR) {
        return TRUE;
    }
    return FALSE;
}

/* A player touched the ball twice in a row (BALL_TWO_TOUCHES): to PSTATE_POINT_OVER (invented name). */
int PlCond_HasTwoTouches(void) {
    if (g_balls[g_player->ball].flags & BALL_TWO_TOUCHES) {
        return TRUE;
    }
    return FALSE;
}

/* A team touched the ball four times in a row (BALL_FOUR_TOUCHES): to PSTATE_POINT_OVER (invented name). */
int PlCond_HasFourTouches(void) {
    if (g_balls[g_player->ball].flags & BALL_FOUR_TOUCHES) {
        return TRUE;
    }
    return FALSE;
}

/* He touched the ball last, less than 49 ms ago, or three frames: from ..._HIT to ..._AFTER (invented
   name). */
int PlCond_HasJustTouched(void) {
    if (g_balls[g_player->ball].playerLastHitIndex != g_player->index) {
        return FALSE;
    }
    if ((int)(g_game.nextSetTime - g_balls[g_player->ball].launchTime) < 49) {
        return TRUE;
    }
    return FALSE;
}
