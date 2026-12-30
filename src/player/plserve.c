// plserve.c -- the serve: the player aims, throws the ball up and hits it. In the Beach Bowls he throws it:
// the arrow swings, and each press of the button chooses something
//
// Names are invented unless noted.

#include "ai.h"
#include "animevent.h"
#include "ball.h"
#include "cameras.h"
#include "common.h"
#include "controls.h"
#include "court.h"
#include "game.h"
#include "hud.h"
#include "mat.h"
#include "plattack.h"
#include "player.h"
#include "plserve.h"
#include "plstate.h"
#include "quat.h"
#include "random.h"
#include "sound.h"
#include "vec.h"

#define SERVE_DISTANCE      4.5f
#define TIME_TO_SERVE       15000               // in milliseconds

#define YAW_SPEED           16384.0f            // each second
#define POWER_SPEED         5.0f
#define PITCH_SPEED         100.0f
#define STOP_TIME           400                 // what the button stops goes on for a while, ever slower

// sBowlThrow.flags
#define THROW_YAW_STOPS     0x01
#define THROW_POWER_STOPS   0x02

sServe g_serve;
sVec3 gDbgSrvHitPos;
sBowlThrow g_bowlThrow;

static void Serve_Aim(void);

/* A number of sAiTable for one of the serves: between that of the worst player and that of the best, by the
   skill of this one. `shot` counts from ACT_SERVE_UNDERARM (invented name). */
f32 Serve_GetSkill(f32 (*range)[NUM_SHOTS], const f32 *skills, int shot) {
    return range[BEST][shot] * skills[shot] + range[WORST][shot] * (1.0f - skills[shot]);
}

/* PSTATE_SERVE_CHOOSE, enter: he takes the ball, in the hand that he does not hit with. The serve will count
   as the third touch of his side (invented name). */
void Serve_EnterChoose(void) {
    sBall *ball = &g_balls[g_player->ball];

    if (g_player->flags & PLAYER_RIGHT_HANDED) {
        ball->boneId = g_player->leftHand;
    } else {
        ball->boneId = g_player->rightHand;
    }
    Ball_Hold(ball);
    if (VB_Plyr_GetNetDirn(g_player) > 0.0f) {
        Vec2_Set(&g_serve.center, SERVE_DISTANCE, 0.0f);
        Ball_SetOnNearSide(ball);
    } else {
        Vec2_Set(&g_serve.center, -SERVE_DISTANCE, 0.0f);
        Ball_SetOnFarSide(ball);
    }
    Vec2_Copy(&g_serve.aim, &g_serve.center);
    Vec2_Set(&g_serve.aimSpeed, 0.0f, 0.0f);
    g_serve.flags = 0;
    Marks_Hide(MARKS_SERVE);
    Marks_SetArrowAlpha(0, 0);
    Marks_SetArrowFade(0, -4);
    Player_ChangeStance();
    g_serve.chooseTime = g_game.time;
    g_teams[g_player->index >> 1].touches = 3;
    Stats_ClearTeamActions(0);
    Stats_ClearTeamActions(1);
}

/* The time is over: the game presses the buttons for him. */
static void Serve_PressButtons(void) {
    eActionSet actions = g_game.playerMode->getActionSet(g_player);

    g_serve.flags |= SERVE_AUTO;
    switch (actions) {
    case ACTIONS_SERVE_UNDERARM:
        Ai_PressCross();
        // falls through
    case ACTIONS_SERVE_JUMP:
        Ai_PressSquare();
        break;
    case ACTIONS_SERVE_OVERARM:
        Ai_PressCross();
        break;
    default:
        Ai_PressCross();
        break;
    }
}

/* PSTATE_SERVE_CHOOSE, update: waits for him to choose a serve. Outside a replay, HUD_HURRY_UP
   shows from 5 seconds to 1 second before TIME_TO_SERVE is over. Then the game chooses (invented name). */
void Serve_UpdateChoose(void) {
    u32 start = g_game.time - TIME_TO_SERVE;
    int timeLeft = g_serve.chooseTime - start;

    g_serve.center.y = g_player->position.z;
    Vec2_Copy(&g_serve.aim, &g_serve.center);
    if (timeLeft < 0) {
        Serve_PressButtons();
    } else if (!(g_game.flags & GAME_REPLAY)) {
        if (timeLeft < 1000) {
            Hud_Hide(HUD_HURRY_UP);
        } else if (timeLeft < 5000) {
            Hud_Show(HUD_HURRY_UP);
        }
    }
}

/* PSTATE_SERVE_CHOOSE, exit: the serve is chosen; the time until the hit begins (invented name). */
void Serve_ExitChoose(void) {
    // The harder the serve, the smaller its mark on the floor
    switch (g_player->action) {
        case ACT_SERVE_OVERARM:
            g_serve.markSize = 2.5f;
            break;
        case ACT_SERVE_UNDERARM:
        case ACT_SERVE_SKY:
            g_serve.markSize = 3.0f;
            break;
        case ACT_SERVE_JUMP:
        default:
            g_serve.markSize = 2.0f;
            break;
    }
    g_serve.rallyTime = g_game.time;
    g_serve.unk3C.x = g_serve.unk3C.y = 0.0f;
    Player_ChangeStance();
}

/* PSTATE_SERVE_GAUGE, enter: the gauge starts to swing. No transition leads here (invented name). */
void Serve_EnterGauge(void) {
    sGauge *gauge = &g_serve.gauge;

    gauge->value = 0;
    gauge->startTime = g_game.time;
    gauge->endTime = g_game.time + 2000;
    // The harder the serve, the smaller its mark on the floor
    switch (g_player->action) {
        case ACT_SERVE_OVERARM:
            g_serve.markSize = 2.5f;
            break;
        case ACT_SERVE_UNDERARM:
        case ACT_SERVE_SKY:
            g_serve.markSize = 3.0f;
            break;
        case ACT_SERVE_JUMP:
        default:
            g_serve.markSize = 2.0f;
            break;
    }
    Marks_Show(MARKS_SERVE);
    if (!(g_game.flags & GAME_REPLAY)) {
        VB_Hud_SetServeBarCol(0xffff0000);
    }
    Serve_Aim();
}

/* PSTATE_SERVE_GAUGE, update: the gauge swings, and he aims. It goes up to 100 in a second, and back to 0 in
   the next one. After those two seconds, which nothing checks, the value goes below 0 and wraps round
   (invented name). */
void Serve_UpdateGauge(void) {
    sGauge *gauge = &g_serve.gauge;
    u32 elapsed = g_game.time - gauge->startTime;

    gauge->value = elapsed / 10;
    if (gauge->value > 100) {
        gauge->value = 200 - gauge->value;
    }
    VB_Hud_SetServeBar(gauge->value);
    Serve_Aim();
}

/* PSTATE_SERVE_SECOND_GAUGE, update: repeats Serve_UpdateGauge(). Only a condition that is always false leads
   here (invented name). */
void Serve_UpdateSecondGauge(void) {
    sGauge *gauge = &g_serve.gauge;
    u32 elapsed = g_game.time - gauge->startTime;

    gauge->value = elapsed / 10;
    if (gauge->value > 100) {
        gauge->value = 200 - gauge->value;
    }
    VB_Hud_SetServeBar(gauge->value);
    Serve_Aim();
}

/* How much of the time until the hit has passed, in percent. Once he has let the button go it gives more:
   sServe.hitTime is less then. */
u32 Serve_GetProgress(void) {
    return (g_game.time - g_serve.rallyTime) / (g_serve.hitTime * 1000.0f) * 100.0f;
}

/* PSTATE_SERVE_TOSS and PSTATE_SERVE_HIT, update: when he lets the button go, the aim stays, and hitTime
   becomes the time that is left until the hit. The hit itself comes with the animation, and no sooner. In
   the tutorial on the serve, once the game has pressed the buttons for him (SERVE_AUTO), he only aims
   (invented name). */
void Serve_UpdateSwing(void) {
    Serve_Aim();
    if ((g_serve.flags & SERVE_AUTO) && g_game.subGame == SUB_GAME_TUT_SERVE) {
        return;
    }
    if (!(g_serve.flags & SERVE_RELEASED)) {
        int buttons = Player_GetAction(g_player);
        int action = g_player->action;

        if (action <= ACT_SERVE_JUMP && action != ACT_NONE
            && (buttons & g_player->unk21[0]) != g_player->unk21[0]) {
            g_serve.flags |= SERVE_RELEASED;
        }
        if (g_serve.flags & SERVE_RELEASED) {
            g_serve.hitTime -= (g_game.time - g_serve.rallyTime) * 0.001f;
        }
    }
}

/* Where the hand hits the ball, and when. Two events of the animation say it: the throw and the hit. */
static void Serve_FindHit(sVec3 *position, f32 *flightTime, f32 *hitTime, u8 *bone) {
    int hitBone = -1;
    u32 throwFrame = 0xffffffff;
    u32 hitFrame = 0xffffffff;
    sMat33 rotation;
    sPlayerAnim *anim = &g_player->anim;
    sAnimEntry *entry = anim->layers[0].anim;
    sQuat quat;
    sVec3 offset = { -0.05f, 0.0f, 0.0f };
    sVec3 turned;
    int i;

    for (i = 0; i < entry->numEvents; i++) {
        sAnimEvent *event = &gpAnimTriggerList[Player_GetSexByIndex(g_player->index)][entry->firstEvent + i];

        if (event->kind == VB_TRIG_THROWUP) {
            throwFrame = event->firstFrame;
            if (event->bone == g_player->leftHand) {
                *bone = g_player->leftHand;
            } else {
                *bone = g_player->rightHand;
            }
        }
        if (event->kind == VB_TRIG_SERVE) {
            hitFrame = event->firstFrame;
            if (event->bone == g_player->leftHand) {
                hitBone = g_player->leftHand;
                offset.x = -offset.x;
            } else {
                hitBone = g_player->rightHand;
            }
        }
    }
    *flightTime = (hitFrame - throwFrame) * anim->layers[0].state.msPerFrame * 0.001f;
    *flightTime -= 1.0f / 60.0f;
    *hitTime = hitFrame * anim->layers[0].state.msPerFrame * 0.001f;
    Mat33_Copy(&rotation, &g_player->anim.layers[0].rotation);
    VB_Anim_FindPosAtFrame(&g_player->anim, &rotation, hitFrame, hitBone, position, &quat);
    Vec3_Rotate(&turned, &offset, &quat);
    Vec3_Offset(position, &turned);
}

/* PSTATE_SERVE_TOSS, exit: the ball leaves his hand, so that the other one meets it (invented name). */
void Serve_ExitToss(void) {
    sBall *ball;
    sVec3 target;
    f32 flightTime;
    f32 hitTime;

    VB_Hud_SetServeBarCol(0xffc000c0);
    ball = &g_balls[g_player->ball];
    ball->lastHit = LAST_HIT_TOSS;
    ball->flags &= ~BALL_HELD;
    Serve_FindHit(&target, &flightTime, &hitTime, &ball->boneId);
    Vec3_Offset(&target, &g_player->anim.layers[0].position);
    ball->f.y = gFGravity.y;
    Vec3_Copy(&ball->prevPos, &ball->position);
    Vec3_Copy(&gDbgSrvHitPos, &target);
    Ball_AimStraight(ball, &ball->prevVel, target.x, target.y, target.z, flightTime);
    Ball_SetMotion(ball, ball->lastTime, &ball->prevVel, &ball->prevPos);
    ball->rotSpeed = Random_GetMatchRange(2000, 3000);
}

/* sBall.onHit of a serve: sends the ball to the aim. If he let the button go, the gauge and his skill say
   how high it flies, and his skill how it falls; if he did not, it goes to 4 metres past the net, whatever
   his skill. Its way curves as he moved the stick since he let go (sServe.unk3C), and without a curve the
   ball turns at random. */
static int Serve_HitBall(int time) {
    sBall *ball = &g_balls[g_player->ball];
    sVec3 curve;

    ball->lastHit = LAST_HIT_SERVE;
    Ball_SetTouched(ball);
    curve.x = g_serve.unk3C.x;
    curve.z = g_serve.unk3C.y;
    if (!(g_serve.flags & SERVE_RELEASED)) {
        if (g_player->flags & PLAYER_FAR_SIDE) {
            VB_Ball_FireToGround(ball, &ball->prevVel, -4.0f, g_serve.aim.y, 2.3f, curve.x, curve.z, 1.0f);
        } else {
            VB_Ball_FireToGround(ball, &ball->prevVel, 4.0f, g_serve.aim.y, 2.3f, curve.x, curve.z, 1.0f);
        }
    } else {
        f32 weightX = 2.0f;
        f32 weightZ = 0.5f;
        // how high the ball flies: with an empty gauge, and with a full one
        f32 emptyHeight = Serve_GetSkill(g_aiTable->unk154[4].ends, g_playerSkills->unk1C[4],
                                         g_player->action - ACT_SERVE_UNDERARM);
        f32 fullHeight = Serve_GetSkill(g_aiTable->unk154[5].ends, g_playerSkills->unk1C[5],
                                        g_player->action - ACT_SERVE_UNDERARM);
        f32 range;
        f32 topspin;                            // `gravity` in Ball_AimCurve(): it pulls the ball down
        f32 x;
        f32 z;
        f32 step;

        if (Player_GetSex(g_player) == SEX_MAN) {
            switch (g_player->action) {
            case ACT_SERVE_OVERARM:
                fullHeight += 0.03f;
                break;
            case ACT_SERVE_JUMP:
                fullHeight += 0.21f;
                break;
            }
        }
        range = emptyHeight - fullHeight;
        topspin = Serve_GetSkill(g_aiTable->unk154[0].ends, g_playerSkills->unk1C[0],
                                 g_player->action - ACT_SERVE_UNDERARM);
        x = g_serve.aim.x - weightX * curve.x;
        z = g_serve.aim.y - weightZ * curve.z;
        step = range * 0.01f;                   // for each percent of the gauge
        VB_Ball_FireToGround(ball, &ball->prevVel, x, z, emptyHeight - step * g_serve.gauge.value,
                             (weightX + 1.0f) * curve.x, (weightZ + 1.0f) * curve.z, topspin);
    }
    Vec3_Copy(&ball->vel, &ball->prevVel);
    Marks_Hide(MARKS_SERVE);
    Marks_ColorArrow(0, 0);
    Marks_Show(MARKS_ARROWS);
    Marks_EnableArrow(0);
    if (curve.x == 0.0f && curve.z == 0.0f) {
        sVec3 drift;
        sVec3 change;

        Vec3_Set(&drift, Random_GetMatchFloat() * 2.0f - 1.0f, Random_GetMatchFloat() * 2.0f - 1.0f, 0.0f);
        Vec3_NormalizeFast(&drift);
        Vec3_Subtract(&change, &ball->axisRot, &drift);
        Vec3_ScaleBy(&change, 0.05f);
        Vec3_Copy(&ball->axisDelta, &change);
        ball->rotSpeed = Random_GetMatchRange(400, 800);
    }
    Ball_SetPlayer(ball, g_player);
    VB_Ball_ForceBallQuality(ball, g_player,
                             g_serve.gauge.value * 0.004f
                             + Serve_GetSkill(g_aiTable->unk2B4.ends, g_playerSkills->unkCC,
                                              g_player->action - ACT_SERVE_UNDERARM));
    Sound_PlayThrow(ball);
    return FALSE;
}

/* PSTATE_SERVE_HIT, exit (invented name). */
void Serve_ExitHit(void) {
    g_player->action = ACT_NONE;
}

/* Until he lets the button go, the stick moves the place that he aims at, on the other side of the court, and
   its mark shrinks. After that the place stays, and the stick curves the way of the ball (sServe.unk3C). */
static void Serve_Aim(void) {
    f32 pull = Serve_GetSkill(g_aiTable->unk154[6].ends, g_playerSkills->unk1C[6],
                              g_player->action - ACT_SERVE_UNDERARM);
    f32 slow = Serve_GetSkill(g_aiTable->unk154[7].ends, g_playerSkills->unk1C[7],
                              g_player->action - ACT_SERVE_UNDERARM);
    f32 scale = Serve_GetSkill(g_aiTable->unk154[8].ends, g_playerSkills->unk1C[8],
                               g_player->action - ACT_SERVE_UNDERARM);
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

    if (g_serve.flags & SERVE_RELEASED) {
        pPlyrHit->flags |= HIT_RELEASED;
        Attack_UpdateAim();
        Marks_Show(MARKS_AIM << g_player->index);
        Marks_SetAimAlpha(g_player->index, 192);
        Marks_SetAimFade(g_player->index, 0);
        Vec2_Subtract(&g_serve.unk3C, &aim->target, &g_serve.aim);
        Marks_SetServeColor(255, 0, 128, 0);
        Marks_PlaceServe(g_serve.aim.x + g_serve.unk3C.x, g_serve.aim.y + g_serve.unk3C.y, 0, 0.5f);
    } else {
        sVec2 move;
        sVec2 oldPlace;
        sVec2 oldSpeed;
        int scheme = 2;                         // how the stick moves the mark: there is only this one
        f32 maxZ = g_ballLimits.z * 0.1f + g_court.z * 0.9f;
        f32 near = 2.5f;
        f32 minX;
        f32 maxX;

        if (g_player->action == ACT_SERVE_OVERARM) {
            near = 3.0f;
        }
        if (g_player->action == ACT_SERVE_JUMP) {
            near = 3.0f;
        }
        if (g_player->position.x > 0.0f) {
            maxX = -near;
            minX = -(g_ballLimits.x * 0.1f + g_court.x * 0.9f);
        } else {
            minX = near;
            maxX = g_ballLimits.x * 0.1f + g_court.x * 0.9f;
        }
        switch (scheme) {
        case 2:
            Vec2_Copy(&oldPlace, &g_serve.aim);
            Vec2_Copy(&oldSpeed, &g_serve.aimSpeed);
            Vec2_OffsetBack(&g_serve.aim, &g_serve.center);
            Vec2_ScaleBy(&g_serve.aimSpeed, slow);
            g_serve.aimSpeed.x += g_player->stick.x / 127.0f;
            g_serve.aimSpeed.y += g_player->stick.y / 127.0f;
            Vec2_Copy(&move, &g_serve.aimSpeed);
            Vec2_ScaleBy(&move, scale);
            Vec2_ScaleBy(&g_serve.aim, pull);
            Vec2_Offset(&g_serve.aim, &move);
            Vec2_Offset(&g_serve.aim, &g_serve.center);
            if (g_serve.aim.y < maxZ && g_serve.aim.y > -maxZ
                && g_serve.aim.x > minX && g_serve.aim.x < maxX) {
                break;
            }
            Vec2_Copy(&g_serve.aim, &oldPlace);
            Vec2_Copy(&g_serve.aimSpeed, &oldSpeed);
            Vec2_ScaleBy(&g_serve.aimSpeed, slow);
            break;
        }
        g_serve.markRadius = g_serve.markSize
                        * (1.0f - (g_game.time - g_serve.rallyTime) * 0.75f
                                  / (g_serve.hitTime * 1000.0f));
        g_serve.gauge.value = Serve_GetProgress();
        Marks_PlaceServe(g_serve.aim.x, g_serve.aim.y, 0, g_serve.markRadius);
        Marks_SetServeColor(255, 255, 0, 0);
        Marks_Show(MARKS_SERVE);
        Marks_SetVectorsTo(g_serve.aim.x, g_serve.aim.y);
        Marks_Show(MARKS_FLAG_20);
        aim->fLength = Serve_GetSkill(g_aiTable->unk154[3].ends, g_playerSkills->unk1C[3],
                                      g_player->action - ACT_SERVE_UNDERARM);
        aim->fNearWidth = Serve_GetSkill(g_aiTable->unk154[1].ends, g_playerSkills->unk1C[1],
                                         g_player->action - ACT_SERVE_UNDERARM);
        aim->fFarWidth = Serve_GetSkill(g_aiTable->unk154[2].ends, g_playerSkills->unk1C[2],
                                        g_player->action - ACT_SERVE_UNDERARM);
        aim->vConeStart.x = g_player->position.x;
        aim->vConeStart.y = g_player->position.z;
        aim->vInitial.x = g_serve.aim.x;
        aim->vInitial.y = g_serve.aim.y;
        pPlyrHit->flags &= ~HIT_RELEASED;
        aim->shot = NO_SHOT;
        pPlyrHit->initialPressTime = g_serve.rallyTime;
        pPlyrHit->initialReleaseTime = g_game.time;
        Marks_Show(MARKS_AIM << g_player->index);
        Aim_Reset();
    }
}

/* VB_TRIG_THROWUP, the frame of the toss: ends PSTATE_SERVE_TOSS (invented name). */
void Serve_OnToss(void) {
    if (gAnimCurrentTriggerWeight == 1.0f) {
        g_serve.flags |= SERVE_TOSSED;
    }
}

/* VB_TRIG_SERVE, the frame of the hit. Nothing reads the flag (invented name). */
void Serve_OnHit(void) {
    if (gAnimCurrentTriggerWeight == 1.0f) {
        g_serve.flags |= SERVE_HIT;
    }
}

/* VB_TRIG_COL_ON: from here on he can hit the ball (invented name). */
void Serve_OnReach(void) {
    if (gAnimCurrentTriggerWeight == 1.0f) {
        g_balls[gpVB_AnimTrigCurPlyr->ball].flags &= ~BALL_HITS_NOTHING;
        g_balls[gpVB_AnimTrigCurPlyr->ball].onHit[gpVB_AnimTrigCurPlyr->index] = Serve_HitBall;
    }
}

/* PSTATE_SERVE_TOSS, enter: he begins to serve (invented name). */
void Serve_EnterToss(void) {
    sVec3 target;
    f32 flightTime;
    sVBPlyrHit *pPlyrHit;

    if (VB_Plyr_AnimSet(g_player, Pick_GetAnim(g_player, g_player->pick), 0, 5, FALSE, PLAYER_ANIM_RATE)) {
        sBall *ball = &g_balls[g_player->ball];

        Serve_FindHit(&target, &flightTime, &g_serve.hitTime, &ball->boneId);
    }
    Marks_Show(MARKS_ARROWS);
    Marks_EnableArrow(0);
    Hud_Hide(HUD_NAMES);
    Hud_Hide(HUD_SCORE);
    Hud_Hide(HUD_SETS);
    Hud_Hide(HUD_SERVE_PLAYER);
    Hud_Hide(HUD_HURRY_UP);
    pPlyrHit = &gVBPlyrHit[g_player->index];
    pPlyrHit->predictedHitTime = g_serve.hitTime * 1000.0f + g_serve.rallyTime;
    if (!(g_game.flags & GAME_REPLAY)) {
        g_stats.players[g_player->index].numServes++;
    }
    g_stats.players[g_player->index].didServe = TRUE;
}

/* VB_TRIG_BOWL_WITHOFFSET: the ball of bowls leaves his hand, and ends PSTATE_BOWLS_RELEASE (invented
   name). */
void Serve_OnRelease(void) {
    if (gAnimCurrentTriggerWeight == 1.0f) {
        g_serve.flags |= SERVE_BOWL_THROWN;
    }
}

/* He takes the ball (invented name). */
void Throw_TakeBall(void) {
    sBall *ball = &g_balls[g_player->ball];

    Ball_Hold(ball);
    g_serve.flags = 0;
    Player_ChangeStance();
}

/* PSTATE_BOWLS_RELEASE, enter: the animation of the throw that he picked (invented name). */
void Throw_EnterRelease(void) {
    VB_Plyr_AnimSet(g_player, Pick_GetAnim(g_player, g_player->pick), 0, 5, TRUE, PLAYER_ANIM_RATE);
}

/* Where the ball comes down if he throws it now: the ball of rehearsal finds it. */
static void Throw_FindLanding(sVec3 *place) {
    sBall *ball = &g_bowlThrow.ball;

    ball->playerLastHitIndex = g_player->index;
    Vec3_Copy(&ball->f, &gFGravity);
    Ball_SetMotion(ball, g_game.time, &g_bowlThrow.direction, &g_bowlThrow.start);
    place->x = ball->unk88.x;
    place->y = g_ballLimits.y;
    place->z = ball->unk88.y;
}

/* PSTATE_BOWLS_RELEASE, exit: the ball leaves his hand. The stick curves its way (invented name). */
void Throw_ExitRelease(void) {
    sBall *rehearsal = &g_bowlThrow.ball;
    sBall *ball = &g_balls[g_player->ball];
    sVec3 velocity;
    f32 time;
    f32 half;
    f32 height;
    f32 lowest;
    f32 curveX;
    f32 curveZ;

    rehearsal->playerLastHitIndex = g_player->index;
    Vec3_Copy(&rehearsal->f, &gFGravity);
    Vec3_Copy(&ball->f, &gFGravity);
    Ball_SetMotion(rehearsal, g_game.time, &g_bowlThrow.direction, &g_bowlThrow.start);
    // BUG: gFGravity is a force, and the mass of the ball is left out: the rise comes out 3.8 times what
    // Ball_Move() makes of it. The ball flies higher than the one of rehearsal, to the same place
    time = -(rehearsal->startVelocity.y / gFGravity.y);
    half = time * 0.5f;
    height = rehearsal->startVelocity.y * time + gFGravity.y * half * time;
    height += rehearsal->startPosition.y;
    lowest = ball->prevPos.y + 0.25f;
    curveX = g_player->stick.x / 127.0f;
    curveZ = g_player->stick.y / 127.0f;
    if (height < lowest) {
        height = lowest;
    }
    VB_Ball_FireToGround(ball, &velocity, rehearsal->unk88.x, rehearsal->unk88.y, height, curveX, curveZ,
                         1.0f);
    Ball_SetVelocity(ball, &velocity);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, &ball->position);
    ball->flags &= ~BALL_HELD;
    ball->rotSpeed = Random_GetMatchRange(2000, 3000);
}

/* He begins to aim (invented name). */
void Throw_StartAim(void) {
    g_bowlThrow.swing = 1;
    g_bowlThrow.yaw = THROW_YAW_MIDDLE;
    g_bowlThrow.pitch = THROW_PITCH_MIDDLE + THROW_PITCH_RANGE;
    g_bowlThrow.power = (THROW_MIN_POWER + THROW_MAX_POWER) * 0.5f;
    g_bowlThrow.lastTime = g_game.time;
    g_bowlThrow.flags = 0;
    Throw_UpdateAim();
    Player_ChangeStance();
}

/* At the end of its range, the arrow goes the other way. */
static void Throw_SetYaw(u16 yaw) {
    g_bowlThrow.yaw = Angle_Clamp(yaw, THROW_YAW_MIDDLE, THROW_YAW_RANGE);
    if (g_bowlThrow.yaw != yaw) {
        g_bowlThrow.swing = -g_bowlThrow.swing;
    }
}

/* Sets the power of the throw. Past THROW_MIN_POWER or THROW_MAX_POWER it stays at that end, and what
   swings goes the other way. */
static void Throw_SetPower(f32 power) {
    if (power < THROW_MIN_POWER) {
        g_bowlThrow.power = THROW_MIN_POWER;
        g_bowlThrow.swing = -g_bowlThrow.swing;
    } else if (power > THROW_MAX_POWER) {
        g_bowlThrow.power = THROW_MAX_POWER;
        g_bowlThrow.swing = -g_bowlThrow.swing;
    } else {
        g_bowlThrow.power = power;
    }
}

/* PSTATE_BOWLS_AIM to PSTATE_BOWLS_POWER_PRIM_DOWN, update: moves what the button has not chosen yet, and
   shows the way of the throw (invented name). */
void Throw_UpdateAim(void) {
    sControls *controls = &gStepInput.pad[g_player->index];
    u32 time = g_game.time;
    f32 seconds = (time - g_bowlThrow.lastTime) * 0.001f;
    sVec3 ahead;
    sVec3 landing;
    sMat33 rotation;

    g_bowlThrow.lastTime = g_game.time;
    switch (g_player->state) {
    case PSTATE_BOWLS_POS:                            // nothing is chosen yet
    case PSTATE_BOWLS_POS_PRIM_DOWN:
        break;
    case PSTATE_BOWLS_AIM: {
        f32 speed = YAW_SPEED * g_bowlThrow.swing;

        Throw_SetYaw(g_bowlThrow.yaw + (int)(seconds * speed));
        break;
    }
    case PSTATE_BOWLS_AIM_PRIM_DOWN:
        if (!(g_bowlThrow.flags & THROW_YAW_STOPS)) {
            f32 speed;

            g_bowlThrow.flags |= THROW_YAW_STOPS;
            g_bowlThrow.stopTime = time;
            speed = YAW_SPEED * g_bowlThrow.swing;
            Throw_SetYaw(g_bowlThrow.yaw + (int)(seconds * speed));
        } else {
            u32 stopped = time - g_bowlThrow.stopTime;

            if (stopped < STOP_TIME) {
                f32 speed = 1.0f - (f32)stopped / STOP_TIME;

                speed *= YAW_SPEED;
                Throw_SetYaw(g_bowlThrow.yaw + (int)(seconds * speed * g_bowlThrow.swing));
            }
        }
        break;
    case PSTATE_BOWLS_POWER: {
        f32 speed = POWER_SPEED * g_bowlThrow.swing;

        Throw_SetPower(g_bowlThrow.power + seconds * speed);
        g_bowlThrow.pitch += (int)(seconds * PITCH_SPEED
                                    * (controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER_BYTE));
        g_bowlThrow.pitch = Angle_Clamp(g_bowlThrow.pitch, THROW_PITCH_MIDDLE, THROW_PITCH_RANGE);
        break;
    }
    case PSTATE_BOWLS_POWER_PRIM_DOWN:
        if (!(g_bowlThrow.flags & THROW_POWER_STOPS)) {
            f32 speed;

            g_bowlThrow.flags |= THROW_POWER_STOPS;
            g_bowlThrow.stopTime = time;
            speed = POWER_SPEED * g_bowlThrow.swing;
            Throw_SetPower(g_bowlThrow.power + seconds * speed);
        } else {
            u32 stopped = time - g_bowlThrow.stopTime;

            if (stopped < STOP_TIME) {
                f32 speed = 1.0f - (f32)stopped / STOP_TIME;

                speed *= POWER_SPEED;
                Throw_SetPower(g_bowlThrow.power + seconds * speed * g_bowlThrow.swing);
            }
        }
        break;
    case PSTATE_BOWLS_RELEASE:
        return;
    }
    Mat33_SetAngles(&rotation, g_bowlThrow.pitch, g_bowlThrow.yaw, 0);
    Vec3_Set(&ahead, 0.0f, 0.0f, g_bowlThrow.power);
    Vec3_MulMat(&g_bowlThrow.direction, &ahead, &rotation);
    Vec3_Copy(&g_bowlThrow.start, &g_player->position);
    g_bowlThrow.start.x += 0.4f;
    Throw_FindLanding(&landing);
    Marks_SetThrow(&g_bowlThrow.start, &g_bowlThrow.direction, &landing, g_bowlThrow.power);
}
