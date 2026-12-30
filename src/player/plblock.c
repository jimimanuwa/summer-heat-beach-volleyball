// plblock.c -- the block at the net
//
// Names are invented unless noted.

#include "animevent.h"
#include "ball.h"
#include "common.h"
#include "game.h"
#include "marks.h"
#include "player.h"
#include "plhit.h"
#include "plpick.h"
#include "plstate.h"
#include "random.h"
#include "team.h"
#include "vec.h"

// What Block_Bounce() makes of the speed of the ball
enum {
    BLOCK_SLOW,
    BLOCK_FAST,
    BLOCK_VERY_FAST,
    BLOCK_3                             // nothing gives it
};

/* Enter handler of the states of a block: begins the animation that g_player picked for it (invented
   name). */
void Block_PlayAnim(void) {
    VB_Plyr_AnimSet(g_player, Pick_GetAnim(g_player, g_player->pick), 0, 5, TRUE, g_player->rate);
}

/* Enter handler of the states at the net, before a block: forgets the buttons that g_player pressed
   (invented name). */
void Block_ClearInput(void) {
    Player_ClearInput(g_player);
}

/* Update handler of PSTATE_NET_THEIR_* (invented name). For 800 ms after it, what he does for the first
 * touch when he cannot do what he is asked for is ACT_LAST_CHANCE_AT_NET, and not ACT_LAST_CHANCE; but not
 * if the computer plays him. */
void Block_NoteNetTime(void) {
    g_player->netTime = g_game.time;
}

/* Exit handler of the states of a block: g_player has no action any more (invented name). */
void Block_ClearAction(void) {
    g_player->action = ACT_NONE;
}

/* How well he blocks the ball now: 0.8 in the middle of his jump, 0.2 at its ends and less outside it, and
   0.2 if his animation has none. Sic: the time is divided by the frames per second, and not by the
   milliseconds of a frame; at PLAYER_ANIM_RATE the two are close. `power` is not used (invented name). */
static f32 Block_GetQuality(sPlayer *player, f32 power, int time) {
    if (player->anim.layers[0].anim->jumpEndFrame > player->anim.layers[0].anim->jumpStartFrame) {
        f32 frame = (time - player->anim.layers[0].state.startTime)
                        / player->anim.layers[0].state.framesPerSecond
                    + player->anim.layers[0].state.firstFrame;
        f32 middle = (player->anim.layers[0].anim->jumpStartFrame
                      + player->anim.layers[0].anim->jumpEndFrame) * 0.5f;
        f32 half = (player->anim.layers[0].anim->jumpEndFrame
                    - player->anim.layers[0].anim->jumpStartFrame) * 0.5f;

        return (1.0f - Float_Abs((frame - middle) / half)) * 0.6f + 0.2f;
    }
    return 0.2f;
}

/* The ball bounces off the block of g_player: how hard it came and how well he blocked it say where to.
   `time` is when. Always returns FALSE (invented name). */
static int Block_Bounce(int time) {
    sBall *ball = &g_balls[g_player->ball];
    f32 speed = Vec3_GetLength(&ball->vel) * g_player->pick->fHeightPowerMultiplier;
    int kind;
    sPlayer *partner;
    f32 hit;
    f32 skill;
    int area;
    f32 height;
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;
    f32 x;
    f32 z;
    sVec3 before;
    sVec3 after;
    sVec3 change;

    if (speed > 20.0f) {
        kind = BLOCK_VERY_FAST;
    } else if (speed > 13.0f) {
        kind = BLOCK_FAST;
    } else {
        kind = BLOCK_SLOW;
    }
    partner = &g_players[g_player->index ^ PLAYER_PARTNER];
    partner->flags &= ~PLAYER_RUNS_TO_BALL;
    VB_Anim_SubAnimStop(&partner->anim, g_game.time, 3);
    partner->action = ACT_NONE;
    Player_ClearInput(partner);
    hit = Block_GetQuality(g_player, g_player->pick->fHeightPowerMultiplier, time);
    Ball_AddStrength(&g_balls[gBallCurrentIndex], g_player, hit, TRUE);
    skill = Ball_GetStrength(ball, g_player);
    skill += Player_GetBlockBonus(g_player);
    if (skill > 1.0f) {
        skill = 1.0f;
    }
    if (skill < 0.0f) {
        skill = 0.0f;
    }
    switch (kind) {
    case BLOCK_SLOW:
        switch (7 - (u32)(skill * 5.99f)) {
        case 0:
        case 1:
        case 2:
        default:
            area = AREA_OTHER_FRONT;
            height = 1.0f;
            break;
        case 3:
            area = AREA_OTHER_FRONT;
            height = 2.2f;
            break;
        case 4:
            area = AREA_OTHER_FRONT;
            height = 3.8f;
            break;
        case 5:
            area = AREA_OWN_FRONT;
            height = 4.2f;
            break;
        case 6:
            area = AREA_OWN_BACK;
            height = 4.0f;
            Pick_PlayNext(0, g_player->pick->next);
            break;
        case 7:
        case 8:
        case 9:
            area = AREA_OWN_FRONT;
            height = 1.0f;
            Pick_PlayNext(1, g_player->pick->next);
            break;
        }
        break;
    case BLOCK_FAST:
        switch (8 - (u32)(skill * 7.99f)) {
        case 0:
        case 1:
        case 2:
        default:
            area = AREA_OTHER_FRONT;
            height = 0.8f;
            break;
        case 3:
            area = AREA_OTHER_BACK;
            height = 3.0f;
            break;
        case 4:
            area = AREA_OTHER_FRONT;
            height = 4.5f;
            break;
        case 5:
            area = AREA_OWN_FRONT;
            height = 4.8f;
            Pick_PlayNext(0, g_player->pick->next);
            break;
        case 6:
            area = AREA_OWN_BACK;
            height = 3.0f;
            Pick_PlayNext(1, g_player->pick->next);
            break;
        case 7:
        case 8:
        case 9:
            area = AREA_OWN_FRONT;
            height = 0.7f;
            Pick_PlayNext(2, g_player->pick->next);
            break;
        }
        break;
    case BLOCK_VERY_FAST:
    default:
        switch (9 - (u32)(skill * 9.49f)) {
        case 0:
        case 1:
        case 2:
        default:
            area = AREA_OTHER_FRONT;
            height = 0.7f;
            break;
        case 3:
            area = AREA_OTHER_BACK;
            height = 4.0f;
            break;
        case 4:
            area = AREA_OTHER_FRONT;
            height = 5.0f;
            Pick_PlayNext(0, g_player->pick->next);
            break;
        case 5:
            area = AREA_OWN_FRONT;
            height = 5.4f;
            Pick_PlayNext(1, g_player->pick->next);
            break;
        case 6:
            area = AREA_OWN_BACK;
            height = 4.0f;
            Pick_PlayNext(2, g_player->pick->next);
            break;
        case 7:
        case 8:
        case 9:
            area = AREA_OWN_FRONT;
            height = 0.4f;
            Pick_PlayNext(2, g_player->pick->next);
            break;
        }
        break;
    case BLOCK_3:
        return TRUE;
    }
    VB_Ball_ForceBallQuality(ball, g_players, Player_GetBlockBonus(g_player) + 0.5f);
    Hit_GetArea(g_player->index, area, 1.0f, 0, &minX, &maxX, &minZ, &maxZ);
    x = Random_GetMatchFloat() * (maxX - minX) + minX;
    z = Random_GetMatchFloat() * (maxZ - minZ) + minZ;
    Vec3_Copy(&before, &g_balls[gBallCurrentIndex].vel);
    VB_Ball_FireToGround(&g_balls[gBallCurrentIndex], &g_balls[gBallCurrentIndex].vel, x, z, height, 0.0f,
                         0.0f, 1.0f);
    Vec3_Copy(&after, &g_balls[gBallCurrentIndex].vel);
    Vec3_NormalizeFast(&before);
    Vec3_NormalizeFast(&after);
    Vec3_Subtract(&change, &before, &after);
    Vec3_NormalizeFast(&change);
    Ball_Roll(&g_balls[gBallCurrentIndex], &change);
    Vec3_Copy(&g_balls[gBallCurrentIndex].prevVel, &g_balls[gBallCurrentIndex].vel);
    Marks_Hide(MARKS_SERVE);
    return FALSE;
}

/* sBall.onHit, of a player who blocks (invented name). */
int Block_HitBall(int time) {
    sBall *ball = &g_balls[gBallCurrentIndex];

    if (ball->playerLastHitIndex != g_player->index) {
        ball->lastHit = LAST_HIT_BLOCK;
        Marks_Show(MARKS_ARROWS);
        Marks_EnableArrow(0);
        Hit_SetAttackable(ball, FALSE);
        Ball_SetTouched(ball);
        Team_ClearPlayer(g_player->index);
        Ball_SetPlayer(ball, g_player);
        ball->flags |= BALL_BLOCKED;
        if (!(g_game.flags & GAME_REPLAY)) {
            g_stats.players[g_player->index].blocksTouched++;
        }
        g_stats.players[g_player->index].didBlock = TRUE;
        g_stats.players[g_player->index].didAttack = FALSE;
        return Block_Bounce(time);
    }
    return FALSE;
}
