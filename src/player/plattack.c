// plattack.c -- how the players attack: the place that they aim at, and the hit
//
// Names are invented unless noted.
//
// An attack is one of the NUM_SHOTS actions from FIRST_ATTACK on. While the player waits for the ball, the
// stick moves the place that he aims at; when he touches it, Attack_OnHit() sends it there.

#include "ball.h"
#include "common.h"
#include "court.h"
#include "game.h"
#include "libc.h"
#include "player.h"
#include "plattack.h"
#include "plhit.h"
#include "plserve.h"
#include "plstate.h"
#include "random.h"
#include "sound.h"
#include "team.h"
#include "vec.h"

#define FIRST_ATTACK        ACT_ATTACK_POWER

#define MAX_STICK           0.9f
#define STICK_DEAD_ZONE     70.0f
#define AIM_FRAMES          10                  // after the first choice

sVBPlyrSpike gVBPlyrSpike[MAX_PLAYERS];

static int  Attack_OnHit(int time);
static void Attack_HitBall(void);

/* A number of sAiTable for one of the attacks: between that of the worst player and that of the best, by the
   skill of this one. `shot` counts from FIRST_ATTACK. */
f32 Attack_GetSkill(f32 (*range)[NUM_SHOTS], const f32 *skills, int shot) {
    return range[BEST][shot] * skills[shot] + range[WORST][shot] * (1.0f - skills[shot]);
}

/* Does nothing, and nothing uses it. (prototype name) */
void VB_PlyrSpike_SetCamera(void) {
}

/* The stick counts less once the player has chosen a side. */
static void Aim_UpdateWeight(sVBPlyrSpike *aim, u32 time) {
    if (aim->stage == 0) {
        aim->fCurrentScale = 1.0f;
        aim->unk30.x = 0.0f;
        aim->unk30.y = 0.0f;
    } else {
        aim->fCurrentScale = 0.5f;
    }
}

static void Aim_GetMiddle(sVBPlyrSpike *aim, f32 *x, f32 *z) {
    *x = aim->vInitial.x;
    *z = aim->vInitial.y;
}

/* Where the ball would go to with the stick there. `weight` is that of the first choice. The longer g_player
   has held the button, the smaller the area that he can choose from. */
void Aim_GetTarget(sVBPlyrSpike *aim, f32 stickX, f32 stickY, f32 *x, f32 *z, f32 weight) {
    f32 scale = (1.0f - weight) + weight * aim->fCurrentScale;
    f32 firstX = weight * aim->unk30.x;
    f32 firstY = weight * aim->unk30.y;
    f32 areaScale;
    f32 length;
    f32 nearWidth;
    f32 farWidth;
    f32 width;
    f32 firstWidth;
    sVec2 way;
    sVec2 side;

    if (aim->shot == NO_SHOT) {
        areaScale = 1.0f - Hit_GetHeld(FALSE) * 0.33f;
    } else {
        areaScale = 1.0f - (1.0f - g_playerSkills->unk15C[aim->shot]) * Hit_GetHeld(FALSE);
    }
    length = aim->fLength * areaScale;
    nearWidth = aim->fNearWidth * areaScale;
    farWidth = aim->fFarWidth * areaScale;
    Aim_GetMiddle(aim, x, z);
    way.x = *x - aim->vConeStart.x;
    way.y = *z - aim->vConeStart.y;
    Vec2_NormalizeFast(&way);
    side.x = way.y;
    side.y = -way.x;
    *x += scale * way.x * stickY * length;
    *z += scale * way.y * stickY * length;
    width = nearWidth * (1.0f + stickY) + farWidth * (1.0f - stickY);
    firstWidth = aim->fNearWidth * (1.0f + firstY) + aim->fFarWidth * (1.0f - firstY);
    *x += firstY * way.x * length;
    *z += firstY * way.y * length;
    *x += side.x * firstX * firstWidth * 0.5f;
    *z += side.y * firstX * firstWidth * 0.5f;
    width *= scale;
    *x += side.x * stickX * width * 0.5f;
    *z += side.y * stickX * width * 0.5f;
}

/* Does nothing, and nothing uses it. By its name, it did what Aim_GetTarget() does the other way round.
   (prototype name) */
void VB_PlyrSpike_GetRatioFromPosition(sVBPlyrSpike *aim, f32 *ratioX, f32 *ratioY, f32 x, f32 z) {
}

/* g_player aims at the middle: shows the area that he can choose from, and the mark in it. */
void Aim_Reset(void) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    sVec2 way;

    aim->stage = 0;
    aim->unk30.x = 0.0f;
    aim->unk30.y = 0.0f;
    aim->targetRatio.x = 0.0f;
    aim->targetRatio.y = 0.0f;
    aim->xLock = 10;
    aim->yLock = 10;
    Vec2_Subtract(&way, &aim->vInitial, &aim->vConeStart);
    Marks_SetAttackArea(g_player->index, &aim->vConeStart, &way, aim->fLength, aim->fNearWidth,
                        aim->fFarWidth);
    Vec2_NormalizeFast(&way);                   // nothing reads it from here on
    Aim_UpdateWeight(aim, g_game.time);
    Aim_GetTarget(aim, aim->targetRatio.x, aim->targetRatio.y, &aim->target.x, &aim->target.y, 1.0f);
    Marks_SetAim(g_player->index, &aim->target);
    Marks_SetAimAlpha(g_player->index, 192);
    Marks_SetAimFade(g_player->index, 0);
}

/* Works out the place that the player can aim at. */
void Aim_Start(void) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    u32 shot = g_player->action - FIRST_ATTACK;
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;
    f32 power;
    f32 skill;
    f32 side = 1.0f;
    f32 height;
    sBall *ball;

    if (shot >= NUM_SHOTS) {
        shot = 2;
    }
    aim->shot = shot;
    Hit_GetArea(g_player->index, Hit_GetAreaKind(g_player->action) + AREA_OF_CHOICE, 1.0f, 0,
                &minX, &maxX, &minZ, &maxZ);
    power = Ball_GetStrength(&g_balls[g_player->ball], g_player);
    skill = g_aiTable->u.first.unk38 * power
            + (1.0f - g_aiTable->u.first.unk38) * g_playerSkills->unk10C[shot];
    aim->fLength = g_aiTable->unk334.ends[BEST][shot] * skill
                 + g_aiTable->unk334.ends[WORST][shot] * (1.0f - skill);
    aim->fNearWidth = g_aiTable->unk2F4.ends[BEST][shot] * skill
                 + g_aiTable->unk2F4.ends[WORST][shot] * (1.0f - skill);
    aim->fFarWidth = g_aiTable->unk314.ends[BEST][shot] * skill
                 + g_aiTable->unk314.ends[WORST][shot] * (1.0f - skill);
    aim->vInitial.x = (maxX - minX) * 0.5f + minX;
    aim->vInitial.y = (maxZ - minZ) * 0.5f + minZ;
    if (aim->vInitial.x < 0.0f) {
        side = -1.0f;
    }
    // MATCH-PENDING: one more `case` shares the body of `default`. That it is 31, ANIM_SPIKENEW_LH_CENTRE,
    // is likely, not proven. The bytes cannot tell the number: each from 30 to 400 gives this tree of
    // comparisons. Of some 1,100 forms with only lower numbers (one or two more `case`s, a range), none does.
    // It is one line, not two: VB_PlyrSpike_Init, this function in the April prototype, has the same switch,
    // and its debug data keep the source lines and the numbers that the compiler gave to its labels, one for
    // each `case`.
    // For 31: Player_StartAction() tests the pick for 29, 27 and 31, these three, in this order, here and in
    // the prototype. And of the spikes in the lists of plpick.c, only these have women's files with names in
    // lower case ("spikerightleft_F_fast.anm"): 33 to 43 ("SpikePowerCentre_F.anm") seem to be a later batch.
    // Against it: 33, ANIM_SPIKE_LH_CENTREPOWER, is the second in the list of the first attack, between 29
    // and 27
    switch (g_player->pick->index) {
    case ANIM_SPIKE_LH_CENTREFAST:
        aim->vInitial.x += side * 1.75f;
        break;
    case ANIM_SPIKE_LH_CENTRESLOW:
        aim->vInitial.x += side * 1.5f;
        break;
    case ANIM_SPIKENEW_LH_CENTRE:
    default:
        aim->vInitial.x += side * 1.25f;
        break;
    }
    ball = &g_balls[g_player->ball];
    height = g_anims[Player_GetSexByIndex(g_player->index)][Pick_GetAnim(g_player, g_player->pick)].hitPos.y;
    Ball_FindAtHeight(ball, height, &aim->vConeStart.x, &aim->vConeStart.y, NULL, -1.0f);
    g_marks.aimStartTime[g_player->index] = g_game.time;
    Aim_Reset();
}

/* Enter handler of PSTATE_ATTACK_GO: he goes for the attack, and starts to aim it. In a match, half of the
   times, his partner calls VOICE_YOURS or VOICE_SPIKE (invented name). */
void Attack_EnterGo(void) {
    gVBPlyrSpike[g_player->index].shot = g_player->action - FIRST_ATTACK;
    if (g_teams[g_player->index >> 1].touches == 1) {
        Hit_CountPickUp();
    }
    if (g_game.subGame == SUB_GAME_NONE || g_game.subGame == SUB_GAME_MATCH) {
        if (Random_GetMatchBool() == TRUE) {
            if (Random_GetMatchBool() == TRUE) {
                Sound_PlayVoice(g_player->index ^ PLAYER_PARTNER, VOICE_YOURS, TRUE, 0);
            } else {
                Sound_PlayVoice(g_player->index ^ PLAYER_PARTNER, VOICE_SPIKE, TRUE, 0);
            }
        }
    }
    Hit_GoForReturn();
    g_balls[g_player->ball].onHit[g_player->index] = Attack_OnHit;
    Aim_Start();
}

/* Enter handler of PSTATE_ATTACK_SWING (invented name). */
void Attack_EnterSwing(void) {
    Hit_StartSwing();
}

/* Aims with the stick (invented name). Update handler of PSTATE_ATTACK_SWING and
 * PSTATE_ATTACK_HIT; the serve calls it too. */
void Attack_UpdateAim(void) {
    u8 index = g_player->index;
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[index];
    sVBPlyrSpike *aim = &gVBPlyrSpike[index];
    f32 speedX;
    f32 speedY;
    sVec2 stick;
    u16 angle;

    if (g_player->action <= ACT_SERVE_JUMP) {
        speedX = Serve_GetSkill(g_aiTable->unk274.ends, g_playerSkills->unkAC,
                                g_player->action - ACT_SERVE_UNDERARM);
        speedY = Serve_GetSkill(g_aiTable->unk294.ends, g_playerSkills->unkBC,
                                g_player->action - ACT_SERVE_UNDERARM);
    } else {
        speedX = Attack_GetSkill(g_aiTable->unk394.ends, g_playerSkills->unk13C,
                                 g_player->action - FIRST_ATTACK);
        speedY = Attack_GetSkill(g_aiTable->unk3B4.ends, g_playerSkills->unk14C,
                                 g_player->action - FIRST_ATTACK);
    }
    Marks_Show(MARKS_AIM << index);
    Hit_UpdateButton();
    Vec2_Copy(&stick, &g_player->stick);
    angle = Angle_Get(aim->vInitial.x - aim->vConeStart.x, aim->vInitial.y - aim->vConeStart.y);
    Vec2_Rotate(&stick, angle);
    // A stick that he was already pushing when he pressed the button does not aim, for 400 ms at most. After
    // that, or once he lets it go, a ratio that is not 0 says that it does
    if (aim->targetRatio.x == 0.0f && aim->targetRatio.y == 0.0f) {
        if ((Float_Abs(stick.x) > STICK_DEAD_ZONE || Float_Abs(stick.y) > STICK_DEAD_ZONE)
            && g_game.time - pPlyrHit->initialPressTime < 400) {
            stick.x = 0.0f;
            stick.y = 0.0f;
        } else {
            aim->targetRatio.x = -0.000003f;
        }
    }
    Aim_GetTarget(aim, aim->targetRatio.x, aim->targetRatio.y, &aim->target.x, &aim->target.y, 1.0f);
    if (g_player->action != ACT_ATTACK_FEINT) {
        switch (aim->stage) {
        case 0:
            if (Float_Abs(aim->targetRatio.x) > 0.5f || Float_Abs(aim->targetRatio.y) > 0.5f) {
                aim->unk30.x = aim->targetRatio.x;
                aim->unk30.y = aim->targetRatio.y;
                aim->targetRatio.x = 0.0f;
                aim->targetRatio.y = 0.0f;
                aim->stage++;
            }
            break;
        default:
            if (aim->stage < AIM_FRAMES) {
                aim->stage++;
            }
            break;
        }
    }
    Aim_UpdateWeight(aim, g_game.time);
    aim->targetRatio.x += stick.x * speedX * 0.001f;
    aim->targetRatio.y += stick.y * speedY * 0.001f;
    if (aim->targetRatio.x < -MAX_STICK) {
        aim->targetRatio.x = -MAX_STICK;
    }
    if (aim->targetRatio.y < -MAX_STICK) {
        aim->targetRatio.y = -MAX_STICK;
    }
    if (aim->targetRatio.x > MAX_STICK) {
        aim->targetRatio.x = MAX_STICK;
    }
    if (aim->targetRatio.y > MAX_STICK) {
        aim->targetRatio.y = MAX_STICK;
    }
    g_marks.spikeConeXLock[index] = aim->xLock;
    g_marks.spikeConeYLock[index] = aim->yLock;
    Aim_GetTarget(aim, aim->targetRatio.x, aim->targetRatio.y, &aim->target.x, &aim->target.y, 1.0f);
    Marks_SetAim(index, &aim->target);
}

/* Exit handler of PSTATE_ATTACK_HIT (invented name). */
void Attack_ExitHit(void) {
    Hit_Stop();
}

/* Lowers `*power` to what is allowed that far from the net: all of it up to 0.3 metres, and from there on 5%
   less with each metre, down to 10%. */
static void Attack_LimitByDistance(f32 *power) {
    f32 distance = Float_Abs(g_balls[gBallCurrentIndex].position.x) - 0.3f;
    f32 limit;

    if (distance < 0.0f) {
        distance = 0.0f;
    }
    limit = 1.0f - distance * 0.05f;
    if (limit < 0.1f) {
        limit = 0.1f;
    }
    if (limit < *power) {
        *power = limit;
    }
}

/* sBall.onHit of an attack: sends the ball to the aim if what he picked is a spike or a poke, and high if it
   is neither. With an ACT_LAST_CHANCE he does not send it: TRUE, and it bounces off him. */
static int Attack_OnHit(int time) {
    sBall *ball = &g_balls[gBallCurrentIndex];
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    int isSpike;
    int isPoke;

    Ball_SetTouched(ball);
    Hit_SetAttackable(ball, FALSE);
    VB_Team_SetNextHitterLocked(g_player->index);
    if (pPlyrHit->flags & HIT_LAST_CHANCE) {
        Ball_SetPlayer(ball, g_player);
        return TRUE;
    }
    pPlyrHit->flags |= HIT_ATTACKED;
    isSpike = Pick_IsSpike(g_player->pick);
    isPoke = Pick_IsPoke(g_player->pick);
    if (Hit_GetAreaKind(g_player->action) >= AREA_ATTACK && (isSpike || isPoke)) {
        ball->lastHit = isSpike ? LAST_HIT_SPIKE : LAST_HIT_POKE;
        if (!(g_game.flags & GAME_REPLAY)) {
            g_stats.players[g_player->index].numAttacks++;
        }
        Attack_HitBall();
        g_stats.players[g_player->index].didAttack = TRUE;
        g_stats.players[g_player->index].didBlock = FALSE;
    } else {
        Hit_SendHigh(TRUE);
    }
    Sound_PlayHit(ball);
    return FALSE;
}

/* Sends the ball to the place that was aimed at. Another ball, the last of g_balls, rehearses it, higher each
   time, until it gets over the net or `height` is above 6. */
static void Attack_HitBall(void) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    int found = FALSE;
    f32 random = Random_GetMatchFloat();
    sBall *ball = &g_balls[g_player->ball];
    f32 height;                                 // how high the ball flies: it grows until the ball gets over
    f32 topspin;                                // `gravity` in Ball_AimCurve(): it pulls the ball down
    f32 power;
    f32 held;                                   // nothing reads it in the end
    f32 weakHeight;
    f32 strongHeight;
    f32 step;
    sVec3 before;
    sVec3 after;
    sVec3 change;

    topspin = Attack_GetSkill(g_aiTable->unk2D4.ends, g_playerSkills->unkDC,
                              g_player->action - FIRST_ATTACK);
    held = Hit_GetHeld(TRUE);
    Attack_LimitByDistance(&held);
    Hit_AddStrength(TRUE);
    g_balls[gBallCurrentIndex].quality += Attack_GetSkill(g_aiTable->unk3D4.ends, g_playerSkills->unk16C,
                                                g_player->action - FIRST_ATTACK);
    if (g_balls[gBallCurrentIndex].quality > 1.0f) {
        g_balls[gBallCurrentIndex].quality = 1.0f;
    }
    Vec3_Copy(&before, &ball->vel);
    power = Ball_GetStrength(ball, g_player);
    strongHeight = Attack_GetSkill(g_aiTable->unk374.ends, g_playerSkills->unk12C,
                                   g_player->action - FIRST_ATTACK);
    weakHeight = Attack_GetSkill(g_aiTable->unk354.ends, g_playerSkills->unk11C,
                                 g_player->action - FIRST_ATTACK);
    height = weakHeight - power * (weakHeight - strongHeight);
    height += g_aiTable->u.first.unk34 * Float_Abs(aim->target.x);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].prevPos, &ball->prevPos);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].position, &ball->position);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].f, &ball->f);
    step = 0.15f;
    height -= step;
    do {
        sBall *trial = &g_balls[MAX_BALLS - 1];

        height += step;
        g_balls[MAX_BALLS - 1].playerLastHitIndex = g_player->index;
        VB_Ball_FireToGround(trial, &trial->vel, aim->target.x, aim->target.y, height, 0.0f, 0.0f, topspin);
        Ball_SetMotion(trial, trial->lastTime, &trial->prevVel, &trial->prevPos);
        if (trial->hitResult < BALL_SAME_SIDE) {
            if (!trial->bPerformNetCollision) {
                found = TRUE;
            } else if (random < 0.05f && power > 0.8f) {
                // one strong hit in twenty may touch the net on its way
                found = TRUE;
            }
        } else if (trial->bPerformNetCollision && trial->hitResult == BALL_SAME_SIDE_NET_TOP
                   && g_teams[g_player->index >> 1].touches < 3
                   && power < 0.6f && random > 0.9f) {
            // and one weak hit in ten may hit its top and stay on this side
            found = TRUE;
        }
        if (height > 6.0f) {
            found = TRUE;
        }
        if (trial->netCrossEstimateY < gNetTop - 0.4f) {
            step = 0.45f;
        } else {
            step = 0.15f;
        }
    } while (!found);
    VB_Ball_FireToGround(ball, &ball->vel, aim->target.x, aim->target.y, height, 0.0f, 0.0f, topspin);
    Vec3_Copy(&after, &ball->vel);
    Vec3_NormalizeFast(&before);
    Vec3_NormalizeFast(&after);
    Vec3_Subtract(&change, &before, &after);
    Vec3_NormalizeFast(&change);
    Ball_Roll(ball, &change);
    if (topspin > 1.0f) {
        ball->axisRot.x = 0.0f;
        ball->axisRot.y = 0.0f;
        if (after.x < 0.0f) {
            ball->axisRot.z = 1.0f;
        } else {
            ball->axisRot.z = -1.0f;
        }
        Vec3_Copy(&ball->axisDelta, &g_vec3Zero);
        ball->rotSpeed = (int)(topspin * 6000.0f);
    }
    Vec3_Copy(&ball->prevVel, &ball->vel);
    Ball_SetPlayer(ball, g_player);
    Marks_Hide(MARKS_SERVE);
}

/* Update handler of PSTATE_ATTACK_GO: he waits for the ball, and aims (invented name). */
void Attack_UpdateGo(void) {
    Hit_Wait();
    Attack_UpdateAim();
}
