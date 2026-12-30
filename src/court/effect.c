// effect.c -- the effects of the court: what the ball and the arms leave behind, hits, sand and icy breath
//
// The names of the textures say what each one is. The other names are invented unless noted.

#include "ballpower.h"
#include "camera.h"
#include "common.h"
#include "effect.h"
#include "game.h"
#include "libc.h"
#include "mat.h"
#include "player.h"
#include "random.h"
#include "rdr.h"
#include "rdrfx.h"
#include "res.h"
#include "resdata.h"
#include "setup.h"
#include "texgen.h"
#include "texture.h"
#include "vec.h"

#define MS                      0.001f
#define EFFECT_FLAG_01          0x01            // VB_FXTerm() clears it. Nothing sets it, or reads it

typedef struct {
    u8           flags;                         // EFFECT_FLAG_...
    u8           unk1[3];
    sRdrTexture *pBallSwipeTex[2];              // (prototype name)
    sRdrTexture *ballHits[8];
    u32          unk2C[4];
    sRdrTexture *sandCones[10];
    sRdrTexture *pPlyrSwipeTex[1];              // (prototype name)
    sRdrTexture *sandSprays[4];
    sRdrTexture *iceBreaths[4];
} sEffects;

static const char *s_ballPowerNames[NUM_BALL_POWERS] = {
    "ballpow1_tr.tex", "ballpow2_tr.tex", "ballpow3_tr.tex"
};

static void Effect_InitBalls(u32 numBalls, u32 time);
static void Effect_InitBallPower(sBall *ball, u32 time);
static void Effect_LoadTextures(void);
static void Effect_InitPlayer(sPlayer *player, u32 time);
static void Effect_LoadBreath(void);
static void Effect_UpdateJet(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                             int time);
static void Effect_UpdateHighJet(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                 int time);
static void Effect_UpdateBallPower(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                   int time);
static void Effect_UpdateBreath(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                int time);
static void Effect_UpdateColdBreath(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                    int time);
static void Effect_UpdateArmTrail(sRdrFxTrail *trail, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                  int time);

sEffects g_effects;

/* Forgets everything. Never called. */
void Effect_Clear(void) {
    memset(&g_effects, 0, sizeof(g_effects));
}

/* Sets the effects up for a game. (prototype name) */
void VB_FXInit(u32 numBalls, u32 time) {
    Effect_InitBalls(numBalls, time);
    Effect_LoadTextures();
    Effect_LoadBreath();
    Effect_InitPlayer(&g_players[0], g_game.time);
    Effect_InitPlayer(&g_players[1], g_game.time);
    Effect_InitPlayer(&g_players[2], g_game.time);
    Effect_InitPlayer(&g_players[3], g_game.time);
}

/* Clears a flag that nothing reads. (prototype name) */
void VB_FXTerm(void) {
    g_effects.flags &= ~EFFECT_FLAG_01;
}

/* Takes the effects away. (invented name) */
void Effect_ResetAll(u32 numBalls, u32 time) {
    Rdr_FXCleanUp();
    VB_FXBallReset(numBalls, time);
    VB_FXPlyrReset(&g_players[0], g_game.time);
    VB_FXPlyrReset(&g_players[1], g_game.time);
    VB_FXPlyrReset(&g_players[2], g_game.time);
    VB_FXPlyrReset(&g_players[3], g_game.time);
}

// The texture is one of "misc"
static inline void Trail_Init(sRdrFxTrail *trail, u32 duration, u32 time, const char *name) {
    Rdr_FXSwipeAdd(trail, duration, time);
    trail->texGen = 0;
    trail->texture = Res_Load(name, NULL, 0, NULL, "misc");
    Rdr_TexConstruct(trail->texture, 0);
}

/* Starts the trails and the power of every ball. */
static void Effect_InitBalls(u32 numBalls, u32 time) {
    sBall *ball = g_balls;
    u32 i;

    Rdr_TexConstruct(Res_Load(s_ballPowerNames[0], NULL, 0, NULL, "misc"), 0);
    Rdr_TexConstruct(Res_Load(s_ballPowerNames[1], NULL, 0, NULL, "misc"), 0);
    Rdr_TexConstruct(Res_Load(s_ballPowerNames[2], NULL, 0, NULL, "misc"), 0);
    for (i = 0; i < numBalls; i++) {
        Trail_Init(&ball->fxSwipe[0], 1000, time, "swoosh1_tr.tex");
        Trail_Init(&ball->fxSwipe[1], 500, time, "swoosh2_tr.tex");
        Trail_Init(&ball->fxSwipe[2], 150, time, "swoosh2_tr.tex");
        Effect_InitBallPower(ball, time);
        ball++;
    }
}

#define SET_COLOR(color, red, green, blue, alpha) { \
    (color).r = (red); \
    (color).g = (green); \
    (color).b = (blue); \
    (color).a = (alpha); \
}

/* Sets up the squares that show the power of a ball. */
static void Effect_InitBallPower(sBall *ball, u32 time) {
    sBallPower *power = &ball->power;
    u32 i;

    for (i = 0; i < NUM_BALL_POWERS; i++) {
        sRdrFxQuad *quad = &power->quads[i];

        Rdr_FXQuadAdd(quad, 100, time);
        quad->texture = Res_Load(s_ballPowerNames[i], NULL, 0, NULL, "Level");
        quad->flags |= RDRFX_FLAG_FACE;
        quad->update = Effect_UpdateBallPower;
        quad->misc = i;
        quad->unk74 = (u32)ball;
        quad->startTime = time;
    }
    power->durations[0] = 100;
    power->unk1B4[0] = 100;
    power->startSizes[0] = 0.17f;
    power->endSizes[0] = 0.19f;
    SET_COLOR(power->startColors[0], 128, 112, 48, 128);
    SET_COLOR(power->endColors[0], 128, 112, 48, 128);
    power->durations[1] = 100;
    power->unk1B4[1] = 100;
    power->startSizes[1] = 0.19f;
    power->endSizes[1] = 0.25f;
    SET_COLOR(power->startColors[1], 128, 112, 48, 128);
    SET_COLOR(power->endColors[1], 128, 112, 48, 128);
    power->durations[2] = 600;
    power->unk1B4[2] = 600;
    power->startSizes[2] = 0.1f;
    power->endSizes[2] = 2.5f;
    SET_COLOR(power->startColors[2], 128, 112, 48, 128);
    SET_COLOR(power->endColors[2], 128, 112, 48, 0);
}

/* Takes away the trails of every ball. (prototype name) */
void VB_FXBallReset(u32 numBalls, u32 time) {
    sBall *ball = g_balls;
    u32 i;

    for (i = 0; i < numBalls; i++) {
        Effect_ResetBallTrails(ball, time);
        ball++;
    }
}

/* Takes away the trails of a ball. (invented name) */
void Effect_ResetBallTrails(sBall *ball, u32 time) {
    Rdr_FXSwipeReset(&ball->fxSwipe[0], time);
    Rdr_FXSwipeReset(&ball->fxSwipe[1], time);
    Rdr_FXSwipeReset(&ball->fxSwipe[2], time);
}

// Of the three trails of a ball
static f32 s_trailScales[3] = { 1.0f, 1.0f, 1.0f };
static sRdrFxColor s_trailStartColors[3] = { { 128, 0, 0, 128 }, { 128, 128, 0, 128 }, { 128, 128, 0, 128 } };
static sRdrFxColor s_trailEndColors[3] = { { 128, 0, 0, 0 }, { 128, 0, 0, 0 }, { 128, 128, 128, 0 } };
static f32 s_trailFadeStart = 400.0f;            // after it starts
static f32 s_trailFadeRate = 1.0f / 700.0f;

const char *g_ballHitNames[8] = {
    "ballhit1_tr.tex", "ballhit2_tr.tex", "ballhit3_tr.tex", "ballhit4_tr.tex",
    "ballhit9_tr.tex", "ballhit10_tr.tex", "ballhit11_tr.tex", "ballhit12_tr.tex"
};

const char *g_sandConeNames[10] = {
    "sandcone1_tr.tex", "sandcone2_tr.tex", "sandcone3_tr.tex", "sandcone4_tr.tex", "sandcone5_tr.tex",
    "sandcone6_tr.tex", "sandcone7_tr.tex", "sandcone8_tr.tex", "sandcone9_tr.tex", "sandcone10_tr.tex"
};

const char *g_sandSprayNames[4] = {
    "sandspr1_tr.tex", "sandspr2_tr.tex", "sandspr3_tr.tex", "sandspr4_tr.tex"
};

/* Moves the trails of a ball, and the squares that show its power. */
void Effect_UpdateBall(sBall *ball, u32 time) {
    sVec3 ends1[2];
    sVec3 ends2[2];
    sRdrFxTrail *trail;
    u32 i;

    // BUG: arrowId is -1 for a ball without an arrow. What is read then is part of g_marks.headQuads, and 0
    if (g_marks.arrows[ball->arrowId].flags & ARROW_BLINKS) {
        ball->power.strength = 1.0f;
    } else if (ball->lastHit != LAST_HIT_SET) {
        ball->power.strength = 0.0f;
    }
    ball->power.position = ball->position;
    Rdr_FXSwipeGetRod1(&ends1[0], &ends2[0], &ball->vel, &ball->position,
                       ball->rad * 1.2f * s_trailScales[0]);
    Rdr_FXSwipeGetRod1(&ends1[1], &ends2[1], &ball->vel, &ball->position,
                       ball->rad * 1.1f * s_trailScales[1]);
    for (i = 0; i < 3; i++) {
        f32 age;
        f32 alpha;

        trail = &ball->fxSwipe[i];
        age = (f32)time - trail->startTime;
        if (age < s_trailFadeStart) {
            alpha = 1.0f;
        } else {
            alpha = 1.0f - (age - s_trailFadeStart) * s_trailFadeRate;
        }
        if (i >= 2) {
            alpha = 1.0f;
        }
        if (alpha < 0.01f) {
            alpha = 0.01f;
        }
        if (alpha > 1.0f) {
            alpha = 1.0f;
        }
        alpha *= ball->fxSwipe[i].alpha;
        if (trail->flags & RDRFX_FLAG_ADD) {
            trail->startColors[0].a = s_trailStartColors[i].a * s_trailScales[i] * alpha;
            trail->startColors[0].b = s_trailStartColors[i].b * s_trailScales[i] * alpha;
            trail->startColors[0].g = s_trailStartColors[i].g * s_trailScales[i] * alpha;
            trail->startColors[0].r = s_trailStartColors[i].r * s_trailScales[i] * alpha;
            trail->endColors[0].a = s_trailEndColors[i].a * s_trailScales[i] * alpha;
            trail->endColors[0].b = s_trailEndColors[i].b * s_trailScales[i] * alpha;
            trail->endColors[0].g = s_trailEndColors[i].g * s_trailScales[i] * alpha;
            trail->endColors[0].r = s_trailEndColors[i].r * s_trailScales[i] * alpha;
        } else {
            trail->startColors[0].a = s_trailStartColors[i].a * s_trailScales[i] * alpha;
            trail->startColors[0].b = s_trailStartColors[i].b * s_trailScales[i];
            trail->startColors[0].g = s_trailStartColors[i].g * s_trailScales[i];
            trail->startColors[0].r = s_trailStartColors[i].r * s_trailScales[i];
            trail->endColors[0].a = s_trailEndColors[i].a * s_trailScales[i] * alpha;
            trail->endColors[0].b = s_trailEndColors[i].b * s_trailScales[i];
            trail->endColors[0].g = s_trailEndColors[i].g * s_trailScales[i];
            trail->endColors[0].r = s_trailEndColors[i].r * s_trailScales[i];
        }
        trail->startColors[1] = trail->startColors[0];
        trail->endColors[1] = trail->endColors[0];
        if (i >= 2) {
            Rdr_FXSwipeAddRod(trail, &ends1[1], &ends2[1], time);
        } else if (alpha > 0.01f) {
            Rdr_FXSwipeAddRod(trail, &ends1[i], &ends2[i], time);
        }
    }
}

/* Loads the textures of the hits and of the sand. */
static void Effect_LoadTextures(void) {
    sEffects *effects = &g_effects;
    u32 i;

    for (i = 0; i < 8; i++) {
        effects->ballHits[i] = Res_Load(g_ballHitNames[i], NULL, 0, NULL, "misc");
        Rdr_TexConstruct(effects->ballHits[i], 0);
    }
    for (i = 0; i < 10; i++) {
        effects->sandCones[i] = Res_Load(g_sandConeNames[i], NULL, 0, NULL, "misc");
        Rdr_TexConstruct(effects->sandCones[i], 0);
    }
    for (i = 0; i < 4; i++) {
        effects->sandSprays[i] = Res_Load(g_sandSprayNames[i], NULL, 0, NULL, "misc");
        Rdr_TexConstruct(effects->sandSprays[i], 0);
    }
}

// Of the discs where a ball is hit, at the start and at the end: white with a yellow rim, and both fade out
static sRdrFxColor s_hitColors[2] = { { 128, 128, 128, 128 }, { 128, 128, 128, 0 } };
static sRdrFxColor s_hitRimColors[2] = { { 128, 128, 0, 128 }, { 128, 128, 0, 0 } };

static f32 s_hardHit = 0.8f;

/* Three discs where a ball is hit, and what starts to show around it. */
void Effect_HitBall(sBall *ball, u32 time, f32 side) {
    static u32 nextFirstDisc = 0;
    static u32 nextDisc = 0;
    const sVec3 *pos = &ball->position;
    sVec3 dir;
    sEffects *effects = &g_effects;
    sRdrFxDisc *disc;
    sRdrTexture *texture;
    sVec3 offset;
    u32 duration;
    f32 startSize;
    f32 startDepth;
    f32 endSize;
    f32 endDepth;

    Vec3_Copy(&dir, &ball->vel);
    Vec3_NormalizeFast(&dir);
    switch (ball->lastHit) {
    // These two do the same, but the original has the body twice: together, they would be tested as a range
    case LAST_HIT_SERVE:
        ball->power.strength = 0.0f;
        ball->fxSwipe[0].startTime = time;
        ball->fxSwipe[1].startTime = time;
        ball->fxSwipe[0].alpha = ball->quality;
        if (ball->fxSwipe[0].alpha < 0.2f) {
            ball->fxSwipe[0].alpha = 0.2f;
        }
        ball->fxSwipe[1].alpha = ball->fxSwipe[0].alpha;
        break;

    case LAST_HIT_SPIKE:
        ball->power.strength = 0.0f;
        ball->fxSwipe[0].startTime = time;
        ball->fxSwipe[1].startTime = time;
        ball->fxSwipe[0].alpha = ball->quality;
        if (ball->fxSwipe[0].alpha < 0.2f) {
            ball->fxSwipe[0].alpha = 0.2f;
        }
        ball->fxSwipe[1].alpha = ball->fxSwipe[0].alpha;
        break;

    case LAST_HIT_SET:
        ball->power.strength = 1.0f;
        break;

    default:
        ball->power.strength = 0.0f;
        break;
    }
    if (ball->quality > s_hardHit) {
        ball->power.startSizes[2] = 0.1f;
        ball->power.endSizes[2] = 2.3f;
    } else {
        ball->power.startSizes[2] = 0.1f;
        ball->power.endSizes[2] = 0.1f;
    }
    ball->fxSwipe[2].alpha = 1.0f;
    // MATCH-PENDING: an entry of effects->ballHits was read here, and nothing used it. The bytes prove that:
    // the address of the table is worked out between the `if` above and the call, for a value that is dropped
    // later. Which entry it was cannot be known: nextFirstDisc is a guess, and nextDisc, ball->lastHit or
    // time % 8 give the same bytes. The place is certain (elsewhere, 99.24% at best), and so is that the
    // index is not a constant. The prototype (VB_FXBallHit) does not have the read
    texture = effects->ballHits[nextFirstDisc];
    disc = Rdr_FXConeGetFree();
    if (disc == NULL) {
        return;
    }
    duration = Random_GetUnsignedRange(500, 750);
    startSize = Random_GetFloat() * 0.05f + 0.15f;
    startDepth = startSize * 1.4f;
    endSize = Random_GetFloat() * 0.15f + 0.6f;
    endDepth = endSize * 1.4f;
    Rdr_FXConeAdd(disc, duration, time);
    texture = effects->ballHits[nextFirstDisc];
    nextFirstDisc = (nextFirstDisc + 1) % 8;
    Mat33_FromDirection(&disc->rot, &dir);
    disc->texture = texture;
    disc->startColor = s_hitColors[0];
    disc->endColor = s_hitColors[1];
    disc->startRimColor = s_hitRimColors[0];
    disc->endRimColor = s_hitRimColors[1];
    if (side < 0.0f) {
        // leaves only the red
        disc->startColor.b = 0;
        disc->startColor.g = 0;
        disc->endColor.b = 0;
        disc->endColor.g = 0;
        disc->startRimColor.b = 0;
        disc->startRimColor.g = 0;
        disc->endRimColor.b = 0;
        disc->endRimColor.g = 0;
    }
    disc->detail = 2;
    Vec3_Set(&disc->startSize, startSize, startDepth, startSize);
    Vec3_Set(&disc->endSize, endSize, endDepth, endSize);
    Vec3_Scale(&offset, &disc->rot.rows[2], 0.07f);
    Vec3_Set(&disc->pos, pos->x - offset.x, pos->y - offset.y, pos->z - offset.z);

    disc = Rdr_FXConeGetFree();
    if (disc == NULL) {
        return;
    }
    duration = Random_GetUnsignedRange(550, 780);
    startSize = Random_GetFloat() * 0.1f + 0.25f;
    startDepth = startSize * 0.5f;
    endSize = Random_GetFloat() * 0.2f + 0.9f;
    endDepth = endSize * 0.5f;
    Rdr_FXConeAdd(disc, duration, time);
    texture = effects->ballHits[nextDisc];
    nextDisc = (nextDisc + 1) % 8;
    Mat33_FromDirection(&disc->rot, &dir);
    disc->texture = texture;
    disc->startColor = s_hitColors[0];
    disc->endColor = s_hitColors[1];
    disc->startRimColor = s_hitRimColors[0];
    disc->endRimColor = s_hitRimColors[1];
    if (side < 0.0f) {
        // leaves only the red
        disc->startColor.b = 0;
        disc->startColor.g = 0;
        disc->endColor.b = 0;
        disc->endColor.g = 0;
        disc->startRimColor.b = 0;
        disc->startRimColor.g = 0;
        disc->endRimColor.b = 0;
        disc->endRimColor.g = 0;
    }
    disc->detail = 2;
    Vec3_Set(&disc->startSize, startSize, startSize, startDepth);
    Vec3_Set(&disc->endSize, endSize, endSize, endDepth);
    Vec3_Scale(&offset, &disc->rot.rows[2], 0.1f);
    Vec3_Set(&disc->pos, pos->x - offset.x, pos->y - offset.y, pos->z - offset.z);

    disc = Rdr_FXConeGetFree();
    if (disc == NULL) {
        return;
    }
    duration = Random_GetUnsignedRange(610, 870);
    startSize = Random_GetFloat() * 0.1f + 0.3f;
    startDepth = startSize * 0.2f;
    endSize = Random_GetFloat() * 0.2f + 0.99f;
    endDepth = endSize * 0.2f;
    Rdr_FXConeAdd(disc, duration, time);
    texture = effects->ballHits[nextDisc];
    nextDisc = (nextDisc + 1) % 8;
    Mat33_FromDirection(&disc->rot, &dir);
    disc->texture = texture;
    disc->startColor = s_hitColors[0];
    disc->endColor = s_hitColors[1];
    disc->startRimColor = s_hitRimColors[0];
    disc->endRimColor = s_hitRimColors[1];
    disc->detail = 2;
    Vec3_Set(&disc->startSize, startSize, startSize, startDepth);
    Vec3_Set(&disc->endSize, endSize, endSize, endDepth);
    Vec3_Scale(&offset, &disc->rot.rows[2], 0.1f);
    Vec3_Set(&disc->pos, pos->x - offset.x, pos->y - offset.y, pos->z - offset.z);
}

// Of the discs where a ball comes down, at the start and at the end: the color of sand, which turns grey and
// fades out. Color_Vary() makes each disc a little different
static sRdrFxColor s_groundColors[2] = { { 69, 64, 48, 128 }, { 96, 96, 96, 0 } };
static sRdrFxColor s_groundRimColors[2] = { { 69, 64, 48, 128 }, { 96, 96, 80, 0 } };

/* Three discs of sand where a ball comes down. */
void Effect_HitGround(sBall *ball, u32 time, f32 scale) {
    static u32 nextRing = 0;
    static u32 nextCone = 0;
    sEffects *effects = &g_effects;
    const sVec3 *pos = &ball->prevPos;
    sVec3 dir;
    sMat33 rot;
    sRdrFxDisc *disc;
    sRdrTexture *texture;
    u32 duration;
    f32 startSize;
    f32 startDepth;
    f32 endSize;
    f32 endDepth;

    ball->power.strength = 0.0f;
    Vec3_Copy(&dir, &ball->prevVel);
    dir.y = 0.0f;
    dir.x += Random_GetFloat() * 0.3f - 0.15f;
    dir.z += Random_GetFloat() * 0.3f - 0.15f;
    Vec3_NormalizeFast(&dir);
    Vec3_Copy(&rot.rows[0], &dir);
    Vec3_Set(&rot.rows[2], 0.0f, 1.0f, 0.0f);
    Vec3_Cross(&rot.rows[1], &rot.rows[0], &rot.rows[2]);
    disc = Rdr_FXConeGetFree();
    if (disc == NULL) {
        return;
    }
    duration = Random_GetUnsignedRange(800, 1350);
    startSize = scale * (Random_GetFloat() * 0.05f + 0.08f);
    startDepth = startSize;
    endSize = scale * (Random_GetFloat() * 0.15f + 0.7f);
    endDepth = endSize;
    Rdr_FXConeAdd(disc, duration, time);
    texture = effects->sandCones[nextRing % 6 + 4];
    nextRing++;
    Mat33_Copy(&disc->rot, &rot);
    disc->texture = texture;
    Color_Vary(&disc->startColor, &s_groundColors[0], 0, 5, 4, 2);
    Color_Vary(&disc->endColor, &s_groundColors[1], 0, 5, 4, 2);
    Color_Vary(&disc->startRimColor, &s_groundRimColors[0], 0, 5, 4, 2);
    Color_Vary(&disc->endRimColor, &s_groundRimColors[1], 0, 5, 4, 2);
    disc->detail = 2;
    Vec3_Set(&disc->startSize, startSize, startSize, startDepth);
    Vec3_Set(&disc->endSize, endSize, endSize, endDepth);
    Vec3_Set(&disc->pos, pos->x, pos->y - (ball->rad + 0.01f), pos->z);

    disc = Rdr_FXConeGetFree();
    if (disc == NULL) {
        return;
    }
    duration = Random_GetUnsignedRange(700, 1200);
    startSize = scale * (Random_GetFloat() * 0.1f + 0.3f);
    startDepth = startSize * 0.5f;
    endSize = scale * (Random_GetFloat() * 0.3f + 0.9f);
    endDepth = endSize * 0.5f;
    Rdr_FXConeAdd(disc, duration, time);
    texture = effects->sandCones[nextCone % 4];
    nextCone++;
    Mat33_Copy(&disc->rot, &rot);
    disc->texture = texture;
    Color_Vary(&disc->startColor, &s_groundColors[0], 0, 5, 4, 2);
    Color_Vary(&disc->endColor, &s_groundColors[1], 0, 5, 4, 2);
    Color_Vary(&disc->startRimColor, &s_groundRimColors[0], 0, 5, 4, 2);
    Color_Vary(&disc->endRimColor, &s_groundRimColors[1], 0, 5, 4, 2);
    disc->detail = 2;
    Vec3_Set(&disc->startSize, startSize, startSize, startDepth);
    Vec3_Set(&disc->endSize, endSize, endSize, endDepth);
    Vec3_Set(&disc->pos, pos->x, pos->y - (ball->rad + 0.1f), pos->z);

    disc = Rdr_FXConeGetFree();
    if (disc == NULL) {
        return;
    }
    duration = Random_GetUnsignedRange(610, 1400);
    startSize = scale * (Random_GetFloat() * 0.1f + 0.3f);
    startDepth = startSize * 1.5f;
    endSize = scale * (Random_GetFloat() * 0.2f + 0.8f);
    endDepth = startSize;               // BUG: should be a part of endSize, as in the others?
    Rdr_FXConeAdd(disc, duration, time);
    texture = effects->sandCones[(nextCone + 1) % 6 + 4];
    Mat33_Copy(&disc->rot, &rot);
    disc->texture = texture;
    Color_Vary(&disc->startColor, &s_groundColors[0], 0, 5, 4, 2);
    Color_Vary(&disc->endColor, &s_groundColors[1], 0, 5, 4, 2);
    Color_Vary(&disc->startRimColor, &s_groundRimColors[0], 0, 5, 4, 2);
    Color_Vary(&disc->endRimColor, &s_groundRimColors[1], 0, 5, 4, 2);
    disc->detail = 2;
    Vec3_Set(&disc->startSize, startSize, startSize, startDepth);
    Vec3_Set(&disc->endSize, endSize, endSize, endDepth);
    Vec3_Set(&disc->pos, pos->x, pos->y - (ball->rad + 0.15f), pos->z);
}

static sRdrFxColor s_dustColors[2] = { { 128, 0, 0, 128 }, { 128, 128, 96, 0 } };

/* A puff around a ball. */
void Effect_PuffBall(sBall *ball, u32 time, f32 quality) {
    static u32 nextBallHit = 0;
    sRdrTexture *texture;
    sRdrFxQuad *quad;
    const sVec3 *pos = &ball->position;
    sEffects *effects = &g_effects;
    u32 duration;
    f32 startWidth;
    f32 startHeight;
    f32 endWidth;
    f32 endHeight;

    texture = effects->ballHits[nextBallHit];
    quad = Rdr_FXQuadGetFree();
    if (quad == NULL) {
        return;
    }
    nextBallHit = (nextBallHit + 1) % 8;
    duration = Random_GetUnsignedRange(740, 1080);
    startWidth = Random_GetFloat() * 0.1f + 0.2f;
    startHeight = startWidth;
    endWidth = Random_GetFloat() * 0.1f + 0.8f;
    endHeight = endWidth;
    Rdr_FXQuadAdd(quad, duration, time);
    quad->texture = texture;
    quad->flags |= RDRFX_FLAG_FACE;
    Vec2_Set(&quad->startSize, startWidth, startHeight);
    Vec2_Set(&quad->endSize, endWidth, endHeight);
    Vec3_Set(&quad->pos, pos->x, pos->y, pos->z);
    quad->startColor = s_dustColors[0];
    quad->endColor = s_dustColors[1];
    ball->fxSwipe[0].startTime = time;
    ball->fxSwipe[1].startTime = time;
}

/* Finds the vertices of a square of the power of a ball. It starts again when its time is over. */
static void Effect_UpdateBallPower(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                   int time) {
    sBall *ball = (sBall *)quad->unk74;
    const sBallPower *power = &ball->power;
    const sVec3 *pos = &ball->power.position;
    int elapsed;
    int duration;
    sVec3 right;
    sVec3 up;
    sVec3 center;
    sVec2 size;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    const sMat33 *rot;
    sRdrFxColor color;
    f32 fraction;

    g_rdr.texGens->screen = quad->screen;
    elapsed = time - quad->startTime;
    duration = quad->duration;
    if (duration < elapsed || quad->startTime == 0 || elapsed < 0) {
        quad->startTime = time;
        elapsed = 0;
        quad->duration = power->durations[quad->misc];
        quad->startSize.y = quad->startSize.x = power->startSizes[quad->misc];
        quad->endSize.y = quad->endSize.x = power->endSizes[quad->misc];
        quad->startColor = power->startColors[quad->misc];
        quad->endColor = power->endColors[quad->misc];
        duration = quad->duration;
    }
    fraction = (f32)elapsed / (f32)quad->duration;
    size.x = quad->startSize.x + (quad->endSize.x - quad->startSize.x) * fraction;
    size.y = quad->startSize.y + (quad->endSize.y - quad->startSize.y) * fraction;
    if (quad->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &quad->rot;
    }
    Vec3_Scale(&right, &rot->rows[0], size.x);
    Vec3_Scale(&up, &rot->rows[1], size.y);
    center = *pos;
    // The four corners: `right` and `up` go from the middle to the sides
    Vec4_Set((sVec4 *)&positions[0], center.x - right.x + up.x, center.y - right.y + up.y,
             center.z - right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[1], center.x + right.x + up.x, center.y + right.y + up.y,
             center.z + right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[2], center.x - right.x - up.x, center.y - right.y - up.y,
             center.z - right.z - up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[3], center.x + right.x - up.x, center.y + right.y - up.y,
             center.z + right.z - up.z, 0.0f);
    if (quad->texGen == 0) {
        // All of the texture
        Vec4_Set(&texCoords[0], 0.0f, 0.0f, 1.0f, 0.0f);
        Vec4_Set(&texCoords[1], 1.0f, 0.0f, 1.0f, 0.0f);
        Vec4_Set(&texCoords[2], 0.0f, 1.0f, 1.0f, 0.0f);
        Vec4_Set(&texCoords[3], 1.0f, 1.0f, 1.0f, 0.0f);
    } else if (quad->texGen == TEXGEN_SCREEN) {
        Camera_ProjectToTexture((sVec2 *)&texCoords[0], &positions[0].xyz);
        Camera_ProjectToTexture((sVec2 *)&texCoords[1], &positions[1].xyz);
        Camera_ProjectToTexture((sVec2 *)&texCoords[2], &positions[2].xyz);
        Camera_ProjectToTexture((sVec2 *)&texCoords[3], &positions[3].xyz);
    }
    // The color of now, on the way from `start` to `end`. The strength takes away from all of it, also from
    // the alpha
    start = &quad->startColor;
    end = &quad->endColor;
    color.r = (start->r - (start->r - end->r) * elapsed / duration) * power->strength;
    color.g = (start->g - (start->g - end->g) * elapsed / duration) * power->strength;
    color.b = (start->b - (start->b - end->b) * elapsed / duration) * power->strength;
    color.a = (start->a - (start->a - end->a) * elapsed / duration) * power->strength;
    colors[0] = *(u32 *)&color;
    colors[1] = *(u32 *)&color;
    colors[2] = *(u32 *)&color;
    colors[3] = *(u32 *)&color;
}

#define SAND_VARIATION      0.2f                // how much larger a square of sand may be, for a scale of 1

static sRdrFxColor s_sandColors[2] = { { 69, 64, 48, 128 }, { 101, 101, 85, 0 } };
static f32 s_jetStartSize = 0.1f;
static f32 s_jetEndSize = 0.7f;
static f32 s_puffStartSize = 0.15f;
static f32 s_puffEndSize = 0.55f;
static f32 s_stepStartVariation = 0.1f;
static f32 s_stepEndVariation = 0.55f;
static u16 s_jetMinDuration = 450;
static u16 s_jetMaxDuration = 900;
static u16 s_puffMinDuration = 400;
static u16 s_puffMaxDuration = 800;
static u16 s_stepMinDuration = 400;
static u16 s_stepMaxDuration = 900;

/* Sand that flies up from a place, one square flat and the others high. `pVel` is not used. */
void Effect_ThrowSand(const sVec3 *pos, const sVec3 *pVel, f32 spread, u32 time, f32 scale) {
    static u32 nextJet = 1;
    static u32 numJets = 2;
    sEffects *effects = &g_effects;
    sVec3 velocity;
    u32 i;

    // The colors of the sand of the level
    s_sandColors[1].r = gVBResMgr.levelStats->sandColor[0];
    s_sandColors[1].g = gVBResMgr.levelStats->sandColor[1];
    s_sandColors[1].b = gVBResMgr.levelStats->sandColor[2];
    s_sandColors[1].a = 0;
    if (g_setup.levelArchive != LEVEL_ICE_COURT) {
        s_sandColors[0].r = s_sandColors[1].r - 37;
        s_sandColors[0].g = s_sandColors[1].g - 37;
        s_sandColors[0].b = s_sandColors[1].b - 37;
    } else {
        s_sandColors[0].r = s_sandColors[1].r - 2;
        s_sandColors[0].g = s_sandColors[1].g - 2;
        s_sandColors[0].b = s_sandColors[1].b - 2;
    }
    Vec3_Set(&velocity, 0.0f, Random_GetFloat() * 0.5f + 1.3f, 0.0f);
    for (i = 0; i < numJets; i++) {
        sRdrFxQuad *quad = Rdr_FXQuadGetFree();
        u32 duration;
        f32 startSize;
        f32 endSize;

        if (!quad) {
            return;
        }
        duration = Random_GetUnsignedRange(s_jetMinDuration, s_jetMaxDuration);
        startSize = s_jetStartSize + Random_GetFloat() * s_jetStartSize * SAND_VARIATION * scale;
        endSize = s_jetEndSize + Random_GetFloat() * s_jetEndSize * SAND_VARIATION * scale;
        Rdr_FXQuadAdd(quad, duration, time);
        if (i != 0) {
            quad->update = Effect_UpdateJet;
        }
        quad->texture = effects->sandSprays[nextJet % 4];
        nextJet++;
        quad->flags |= RDRFX_FLAG_FACE | RDRFX_FLAG_FALL;
        Vec2_Set(&quad->startSize, startSize, startSize);
        Vec2_Set(&quad->endSize, endSize, endSize);
        Vec3_Vary(&quad->pos, pos, spread, spread * 0.01f, spread);
        quad->pos.y = Random_GetFloat() * 0.25f + 0.05f;
        Vec3_Vary(&quad->velocity, &velocity, 0.05f, 0.5f, 0.05f);
        // Lighter or darker at random; on the ice court the first color hardly varies. The first two lines
        // have no effect: every part is written again
        quad->startColor = s_dustColors[0];
        quad->endColor = s_dustColors[1];
        if (g_setup.levelArchive != LEVEL_ICE_COURT) {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 25);
        } else {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 2);
        }
        Color_VaryLight(&quad->endColor, &s_sandColors[1], 0, 5);
    }
}

/* A puff of sand. `pVel` is not used. */
void Effect_PuffSand(const sVec3 *pos, const sVec3 *pVel, f32 spread, u32 time, f32 scale) {
    static u32 nextPuff = 1;
    static u32 numPuffs = 2;
    sEffects *effects = &g_effects;
    sVec3 velocity;
    u32 i;

    // The colors of the sand of the level
    s_sandColors[1].r = gVBResMgr.levelStats->sandColor[0];
    s_sandColors[1].g = gVBResMgr.levelStats->sandColor[1];
    s_sandColors[1].b = gVBResMgr.levelStats->sandColor[2];
    s_sandColors[1].a = 0;
    if (g_setup.levelArchive != LEVEL_ICE_COURT) {
        s_sandColors[0].r = s_sandColors[1].r - 37;
        s_sandColors[0].g = s_sandColors[1].g - 37;
        s_sandColors[0].b = s_sandColors[1].b - 37;
    } else {
        s_sandColors[0].r = s_sandColors[1].r - 2;
        s_sandColors[0].g = s_sandColors[1].g - 2;
        s_sandColors[0].b = s_sandColors[1].b - 2;
    }
    Vec3_Set(&velocity, 0.0f, Random_GetFloat() * 0.3f + 0.9f, 0.0f);
    for (i = 0; i < numPuffs; i++) {
        sRdrFxQuad *quad = Rdr_FXQuadGetFree();
        u32 duration;
        f32 startSize;
        f32 endSize;

        if (!quad) {
            return;
        }
        duration = Random_GetUnsignedRange(s_puffMinDuration, s_puffMaxDuration);
        startSize = s_puffStartSize + Random_GetFloat() * s_puffStartSize * SAND_VARIATION * scale;
        endSize = s_puffEndSize + Random_GetFloat() * s_puffEndSize * SAND_VARIATION * scale;
        Rdr_FXQuadAdd(quad, duration, time);
        quad->texture = effects->sandSprays[nextPuff % 4];
        nextPuff++;
        quad->flags |= RDRFX_FLAG_FACE | RDRFX_FLAG_FALL;
        Vec2_Set(&quad->startSize, startSize, startSize);
        Vec2_Set(&quad->endSize, endSize, endSize);
        Vec3_Vary(&quad->pos, pos, spread, 0.0f, spread);
        quad->pos.y = Random_GetFloat() * 0.25f + 0.05f;
        Vec3_Vary(&quad->velocity, &velocity, 0.0f, 0.3f, 0.0f);
        // Lighter or darker at random; on the ice court the first color hardly varies. The first two lines
        // have no effect: every part is written again
        quad->startColor = s_dustColors[0];
        quad->endColor = s_dustColors[1];
        if (g_setup.levelArchive != LEVEL_ICE_COURT) {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 25);
        } else {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 2);
        }
        Color_VaryLight(&quad->endColor, &s_sandColors[1], 0, 5);
    }
}

/* Sand that flies higher. `pVel` is not used. */
void Effect_ThrowSandHigh(const sVec3 *pos, const sVec3 *pVel, f32 spread, u32 time, f32 scale) {
    static u32 nextHighJet = 1;
    static u32 numHighJets = 2;
    sEffects *effects = &g_effects;
    sVec3 velocity;
    u32 i;

    // The colors of the sand of the level
    s_sandColors[1].r = gVBResMgr.levelStats->sandColor[0];
    s_sandColors[1].g = gVBResMgr.levelStats->sandColor[1];
    s_sandColors[1].b = gVBResMgr.levelStats->sandColor[2];
    s_sandColors[1].a = 0;
    if (g_setup.levelArchive != LEVEL_ICE_COURT) {
        s_sandColors[0].r = s_sandColors[1].r - 37;
        s_sandColors[0].g = s_sandColors[1].g - 37;
        s_sandColors[0].b = s_sandColors[1].b - 37;
    } else {
        s_sandColors[0].r = s_sandColors[1].r - 2;
        s_sandColors[0].g = s_sandColors[1].g - 2;
        s_sandColors[0].b = s_sandColors[1].b - 2;
    }
    Vec3_Set(&velocity, 0.0f, Random_GetFloat() * 0.5f + 1.3f, 0.0f);
    for (i = 0; i < numHighJets; i++) {
        sRdrFxQuad *quad = Rdr_FXQuadGetFree();
        u32 duration;
        f32 startSize;
        f32 endSize;

        if (!quad) {
            return;
        }
        duration = Random_GetUnsignedRange(s_jetMinDuration, s_jetMaxDuration);
        startSize = s_jetStartSize + Random_GetFloat() * s_jetStartSize * SAND_VARIATION * scale;
        endSize = s_jetEndSize + Random_GetFloat() * s_jetEndSize * SAND_VARIATION * scale;
        Rdr_FXQuadAdd(quad, duration, time);
        quad->update = Effect_UpdateHighJet;
        quad->texture = effects->sandSprays[nextHighJet % 4];
        nextHighJet++;
        quad->flags |= RDRFX_FLAG_FACE | RDRFX_FLAG_FALL;
        Vec2_Set(&quad->startSize, startSize, startSize);
        Vec2_Set(&quad->endSize, endSize, endSize);
        Vec3_Vary(&quad->pos, pos, spread, spread * 0.01f, spread);
        quad->pos.y = Random_GetFloat() * 0.25f + 0.05f;
        Vec3_Vary(&quad->velocity, &velocity, 0.05f, 0.5f, 0.05f);
        quad->velocity.y = Random_GetFloat() * 0.3f + 0.3f;
        // Lighter or darker at random; on the ice court the first color hardly varies. The first two lines
        // have no effect: every part is written again
        quad->startColor = s_dustColors[0];
        quad->endColor = s_dustColors[1];
        if (g_setup.levelArchive != LEVEL_ICE_COURT) {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 25);
        } else {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 2);
        }
        Color_VaryLight(&quad->endColor, &s_sandColors[1], 0, 5);
    }
}

/* A puff of sand at a place: it gets larger while it falls. */
void Effect_StepOnSand(const sVec3 *pos, u32 time) {
    static u32 nextStep = 1;
    static u32 numSteps = 1;
    sEffects *effects = &g_effects;
    u32 i;

    // The colors of the sand of the level, with less alpha at the start. BUG: the other functions do not put
    // it back to 128, so after the first step on the sand it is 96 for all
    s_sandColors[1].r = gVBResMgr.levelStats->sandColor[0];
    s_sandColors[1].g = gVBResMgr.levelStats->sandColor[1];
    s_sandColors[1].b = gVBResMgr.levelStats->sandColor[2];
    s_sandColors[1].a = 0;
    if (g_setup.levelArchive != LEVEL_ICE_COURT) {
        s_sandColors[0].r = s_sandColors[1].r - 37;
        s_sandColors[0].g = s_sandColors[1].g - 37;
        s_sandColors[0].b = s_sandColors[1].b - 37;
        s_sandColors[0].a = 96;
    } else {
        s_sandColors[0].r = s_sandColors[1].r - 2;
        s_sandColors[0].g = s_sandColors[1].g - 2;
        s_sandColors[0].b = s_sandColors[1].b - 2;
        s_sandColors[0].a = 96;
    }
    for (i = 0; i < numSteps; i++) {
        sRdrFxQuad *quad = Rdr_FXQuadGetFree();
        u32 duration;
        f32 startWidth;
        f32 startHeight;
        f32 endWidth;
        f32 endHeight;

        if (!quad) {
            return;
        }
        duration = Random_GetUnsignedRange(s_stepMinDuration, s_stepMaxDuration);
        startWidth = s_puffStartSize + Random_GetFloat() * s_stepStartVariation * 0.2f;
        startHeight = startWidth * (Random_GetFloat() * 0.3f + 0.7f);
        endWidth = s_puffEndSize + Random_GetFloat() * s_stepEndVariation * 0.2f;
        endHeight = endWidth * (Random_GetFloat() * 0.3f + 0.7f);
        Rdr_FXQuadAdd(quad, duration, time);
        quad->texture = effects->sandSprays[nextStep % 4];
        nextStep++;
        quad->flags |= RDRFX_FLAG_FACE | RDRFX_FLAG_FALL;
        Vec2_Set(&quad->startSize, startWidth, startHeight);
        Vec2_Set(&quad->endSize, endWidth, endHeight);
        Vec3_Set(&quad->pos, pos->x, pos->y, pos->z);
        // Lighter or darker at random; on the ice court the first color hardly varies. The first two lines
        // have no effect: every part is written again
        quad->startColor = s_dustColors[0];
        quad->endColor = s_dustColors[1];
        if (g_setup.levelArchive != LEVEL_ICE_COURT) {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 25);
        } else {
            Color_VaryLight(&quad->startColor, &s_sandColors[0], 0, 2);
        }
        Color_VaryLight(&quad->endColor, &s_sandColors[1], 0, 5);
    }
}

/* Finds the vertices of a jet of sand: it gets higher while it goes up. */
static void Effect_UpdateJet(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                             int time) {
    static f32 jetGravity = -2.7f;
    int elapsed;
    int duration;
    sVec3 right;
    sVec3 up;
    sVec3 center;
    sVec3 move;
    sVec2 size;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    const sMat33 *rot;
    sRdrFxColor color;
    f32 seconds;
    f32 fraction;

    elapsed = time - quad->startTime;
    duration = quad->duration;
    if (duration < elapsed) {
        quad->flags |= RDRFX_FLAG_OVER;
        return;
    }
    seconds = elapsed * MS;
    fraction = (f32)elapsed / (f32)quad->duration;
    size.x = quad->startSize.x + (quad->endSize.x - quad->startSize.x) * fraction;
    size.y = quad->startSize.y;
    if (quad->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &quad->rot;
    }
    Vec3_Scale(&move, &quad->velocity, seconds);
    Vec3_Copy(&center, &quad->pos);         // sic: the next line writes over it
    Vec3_Add(&center, &quad->pos, &move);
    size.y += move.y;
    if (quad->flags & RDRFX_FLAG_FALL) {
        size.y += jetGravity * seconds * seconds;
        center.y += jetGravity * 1.3f * seconds * seconds;
    }
    if (size.y < quad->startSize.y) {
        size.y = quad->startSize.y;
    }
    Vec3_Scale(&right, &rot->rows[0], size.x);
    Vec3_Scale(&up, &rot->rows[1], size.y);
    // The four corners: `right` and `up` go from the middle to the sides
    Vec4_Set((sVec4 *)&positions[0], center.x - right.x + up.x, center.y - right.y + up.y,
             center.z - right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[1], center.x + right.x + up.x, center.y + right.y + up.y,
             center.z + right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[2], center.x - right.x - up.x, center.y - right.y - up.y,
             center.z - right.z - up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[3], center.x + right.x - up.x, center.y + right.y - up.y,
             center.z + right.z - up.z, 0.0f);
    // All of the texture
    Vec4_Set(&texCoords[0], 0.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[1], 1.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[2], 0.0f, 1.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[3], 1.0f, 1.0f, 1.0f, 0.0f);
    if (duration == 0) {
        duration = 1;
    }
    // The color of now, on the way from `start` to `end`
    start = &quad->startColor;
    end = &quad->endColor;
    color.r = start->r - (start->r - end->r) * elapsed / duration;
    color.g = start->g - (start->g - end->g) * elapsed / duration;
    color.b = start->b - (start->b - end->b) * elapsed / duration;
    color.a = start->a - (start->a - end->a) * elapsed / duration;
    colors[0] = *(u32 *)&color;
    colors[1] = *(u32 *)&color;
    colors[2] = *(u32 *)&color;
    colors[3] = *(u32 *)&color;
}

/* Finds the vertices of a jet of sand that goes higher than that of Effect_UpdateJet: here the middle falls
   by as much as the height. */
static void Effect_UpdateHighJet(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                 int time) {
    static f32 highJetGravity = -1.6f;
    int elapsed;
    int duration;
    sVec3 right;
    sVec3 up;
    sVec3 center;
    sVec3 move;
    sVec2 size;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    const sMat33 *rot;
    sRdrFxColor color;
    f32 seconds;
    f32 fraction;

    elapsed = time - quad->startTime;
    duration = quad->duration;
    if (duration < elapsed) {
        quad->flags |= RDRFX_FLAG_OVER;
        return;
    }
    seconds = elapsed * MS;
    fraction = (f32)elapsed / (f32)quad->duration;
    size.x = quad->startSize.x + (quad->endSize.x - quad->startSize.x) * fraction;
    size.y = quad->startSize.y;
    if (quad->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &quad->rot;
    }
    Vec3_Scale(&move, &quad->velocity, seconds);
    Vec3_Copy(&center, &quad->pos);         // sic: the next line writes over it
    Vec3_Add(&center, &quad->pos, &move);
    size.y += move.y;
    if (quad->flags & RDRFX_FLAG_FALL) {
        center.y += highJetGravity * seconds * seconds;
        size.y += highJetGravity * seconds * seconds;
    }
    if (size.y < quad->startSize.y) {
        size.y = quad->startSize.y;
    }
    Vec3_Scale(&right, &rot->rows[0], size.x);
    Vec3_Scale(&up, &rot->rows[1], size.y);
    // The four corners: `right` and `up` go from the middle to the sides
    Vec4_Set((sVec4 *)&positions[0], center.x - right.x + up.x, center.y - right.y + up.y,
             center.z - right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[1], center.x + right.x + up.x, center.y + right.y + up.y,
             center.z + right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[2], center.x - right.x - up.x, center.y - right.y - up.y,
             center.z - right.z - up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[3], center.x + right.x - up.x, center.y + right.y - up.y,
             center.z + right.z - up.z, 0.0f);
    // All of the texture
    Vec4_Set(&texCoords[0], 0.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[1], 1.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[2], 0.0f, 1.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[3], 1.0f, 1.0f, 1.0f, 0.0f);
    if (duration == 0) {
        duration = 1;
    }
    // The color of now, on the way from `start` to `end`
    start = &quad->startColor;
    end = &quad->endColor;
    color.r = start->r - (start->r - end->r) * elapsed / duration;
    color.g = start->g - (start->g - end->g) * elapsed / duration;
    color.b = start->b - (start->b - end->b) * elapsed / duration;
    color.a = start->a - (start->a - end->a) * elapsed / duration;
    colors[0] = *(u32 *)&color;
    colors[1] = *(u32 *)&color;
    colors[2] = *(u32 *)&color;
    colors[3] = *(u32 *)&color;
}

static int s_armTrailFade = 1000;
static int s_armTrailDuration = 200;
static int s_armTrailMinDuration = 45;

/* Starts the trails of the arms of a player. */
static void Effect_InitPlayer(sPlayer *player, u32 time) {
    u32 i;

    for (i = 0; i < 4; i++) {
        Rdr_FXSwipeAdd(&player->fxSwipe[i], 400, time);
        player->fxSwipe[i].update = Effect_UpdateArmTrail;
        player->fxSwipe[i].texture = gpWhiteTexture;
        player->fxSwipe[i].texGen = 0;
    }
    SET_COLOR(player->fxSwipe[0].startColors[0], 128, 128, 32, 96);
    SET_COLOR(player->fxSwipe[0].startColors[1], 128, 128, 32, 0);
    SET_COLOR(player->fxSwipe[0].endColors[0], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[0].endColors[1], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[1].startColors[0], 128, 128, 32, 128);
    SET_COLOR(player->fxSwipe[1].startColors[1], 128, 128, 32, 96);
    SET_COLOR(player->fxSwipe[1].endColors[0], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[1].endColors[1], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[2].startColors[0], 128, 128, 32, 96);
    SET_COLOR(player->fxSwipe[2].startColors[1], 128, 128, 32, 0);
    SET_COLOR(player->fxSwipe[2].endColors[0], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[2].endColors[1], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[3].startColors[0], 128, 128, 32, 128);
    SET_COLOR(player->fxSwipe[3].startColors[1], 128, 128, 32, 96);
    SET_COLOR(player->fxSwipe[3].endColors[0], 128, 128, 128, 0);
    SET_COLOR(player->fxSwipe[3].endColors[1], 128, 128, 128, 0);
}

/* Takes away the trails of a player. (prototype name) */
void VB_FXPlyrReset(sPlayer *player, u32 time) {
    Rdr_FXSwipeReset(&player->fxSwipe[0], time);
    Rdr_FXSwipeReset(&player->fxSwipe[1], time);
    Rdr_FXSwipeReset(&player->fxSwipe[2], time);
    Rdr_FXSwipeReset(&player->fxSwipe[3], time);
    player->swipeTime = time;
    player->swipeAlpha = 0.5f;
}

/* Moves the trails of the arms of a player. They last while he serves or attacks, and go away after; in the
   beach bowls they never show. */
void Effect_UpdatePlayer(sPlayer *player, u32 time) {
    if (!SubGame_IsInPlay(SUB_GAME_BEACH_BOWLS)
        && (g_game.playerMode->isServing(player) || g_game.playerMode->isAttacking(player))) {
        player->fxSwipe[0].duration = s_armTrailDuration;
        player->fxSwipe[1].duration = s_armTrailDuration;
        player->fxSwipe[2].duration = s_armTrailDuration;
        player->fxSwipe[3].duration = s_armTrailDuration;
        player->swipeAlpha = g_balls[player->ball].quality;
        if (player->swipeAlpha > 1.0f) {
            player->swipeAlpha = 1.0f;
        }
        if (player->swipeAlpha < 0.1f) {
            player->swipeAlpha = 0.1f;
        }
        player->fxSwipe[0].alpha = player->swipeAlpha;
        player->fxSwipe[1].alpha = player->swipeAlpha;
        player->fxSwipe[2].alpha = player->swipeAlpha;
        player->fxSwipe[3].alpha = player->swipeAlpha;
        player->swipeTime = time;
    } else {
        int elapsed = time - player->swipeTime;

        elapsed = MAX(elapsed, 0);
        if (elapsed < s_armTrailFade) {
            f32 rest = 1.0f - (f32)elapsed / (f32)s_armTrailFade;
            int duration = (int)(rest * (s_armTrailDuration - s_armTrailMinDuration)) + s_armTrailMinDuration;
            f32 alpha;

            player->fxSwipe[0].duration = duration;
            player->fxSwipe[1].duration = duration;
            player->fxSwipe[2].duration = duration;
            player->fxSwipe[3].duration = duration;
            alpha = rest * player->swipeAlpha;
            player->fxSwipe[0].alpha = alpha;
            player->fxSwipe[1].alpha = alpha;
            player->fxSwipe[2].alpha = alpha;
            player->fxSwipe[3].alpha = alpha;
        } else {
            player->fxSwipe[0].duration = s_armTrailMinDuration;
            player->fxSwipe[1].duration = s_armTrailMinDuration;
            player->fxSwipe[2].duration = s_armTrailMinDuration;
            player->fxSwipe[3].duration = s_armTrailMinDuration;
            player->fxSwipe[0].alpha = 0.0f;
            player->fxSwipe[1].alpha = 0.0f;
            player->fxSwipe[2].alpha = 0.0f;
            player->fxSwipe[3].alpha = 0.0f;
        }
    }
    Rdr_FXSwipeAddRod(&player->fxSwipe[1], SkelPose_GetBone(player->anim.pose, player->rightHand),
                      SkelPose_GetBone(player->anim.pose, player->rightRadius), time);
    Rdr_FXSwipeAddRod(&player->fxSwipe[0], SkelPose_GetBone(player->anim.pose, player->rightRadius),
                      SkelPose_GetBone(player->anim.pose, player->leftShoulder), time);
    Rdr_FXSwipeAddRod(&player->fxSwipe[3], SkelPose_GetBone(player->anim.pose, player->leftHand),
                      SkelPose_GetBone(player->anim.pose, player->leftRadius), time);
    Rdr_FXSwipeAddRod(&player->fxSwipe[2], SkelPose_GetBone(player->anim.pose, player->leftRadius),
                      SkelPose_GetBone(player->anim.pose, player->rightShoulder), time);
}

/* Finds the vertices of the trail of an arm, and forgets the points that are too old. */
static void Effect_UpdateArmTrail(sRdrFxTrail *trail, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                  int time) {
    const sVec3 *edges = trail->edges;
    int duration;
    u32 numOver;
    const sRdrFxColor *end;
    const sRdrFxColor *start;
    sRdrFxColor *out;
    u32 numPoints;
    u32 i;

    g_rdr.texGens->screen = trail->screen;
    duration = trail->duration;
    numOver = 0;
    numPoints = 0;
    for (i = 0; i < trail->count; i++) {
        u32 point = (trail->tail + i) % RDRFX_TRAIL_POINTS;
        u32 edge = point * 2;
        u32 vertex = numPoints * 2;
        int elapsed = time - trail->times[point];

        if ((int)trail->duration < elapsed) {
            numOver++;
        } else {
            if (trail->flags & RDRFX_FLAG_TURN) {
                sVec3 offset;
                sVec3 toEnd2;
                sVec3 view1;
                sVec3 view2;
                sVec3 middle;
                sVec3 across;
                f32 halfWidth;

                Vec3_Subtract(&offset, &edges[edge + 1], &edges[edge]);
                Vec3_Scale(&middle, &offset, 0.5f);
                Vec3_Offset(&middle, &edges[edge]);
                halfWidth = Vec3_GetLength(&offset) * 0.5f;
                Vec3_Subtract(&offset, &edges[edge], &g_camera->pos);
                Vec3_Subtract(&toEnd2, &edges[edge + 1], &g_camera->pos);
                Vec3_MulMatTransposed(&view1, &offset, &g_camera->rot);
                Vec3_MulMatTransposed(&view2, &toEnd2, &g_camera->rot);
                Vec3_Set(&across, view2.x - view1.x, view2.y - view1.y, 0.0f);
                Vec3_NormalizeFast(&across);
                Vec3_ScaleBy(&across, halfWidth);
                Vec3_MulMat(&offset, &across, &g_camera->rot);
                Vec3_Set(&positions[vertex].xyz, middle.x + offset.x, middle.y + offset.y,
                         middle.z + offset.z);
                Vec3_Set(&positions[vertex + 1].xyz, middle.x - offset.x, middle.y - offset.y,
                         middle.z - offset.z);
            } else {
                Vec4_Copy((sVec4 *)&positions[vertex], (sVec4 *)&edges[edge]);
                Vec4_Copy((sVec4 *)&positions[vertex + 1], (sVec4 *)&edges[edge + 1]);
            }
            if (trail->texGen == 0) {
                Vec4_Set(&texCoords[vertex], 0.0f, 0.0f, 1.0f, 0.0f);
                Vec4_Set(&texCoords[vertex + 1], 0.0f, 1.0f, 1.0f, 0.0f);
            } else if (trail->texGen == TEXGEN_SCREEN) {
                Camera_ProjectToTexture((sVec2 *)&texCoords[vertex], &positions[vertex].xyz);
                Camera_ProjectToTexture((sVec2 *)&texCoords[vertex + 1], &positions[vertex + 1].xyz);
            }
            if (duration == 0) {
                duration = 1;
            }
            // The color of now, on the way from `start` to `end`. trail->alpha takes away from the alpha only
            start = &trail->startColors[0];
            end = &trail->endColors[0];
            out = (sRdrFxColor *)&colors[vertex];
            out->r = start->r - (start->r - end->r) * elapsed / duration;
            out->g = start->g - (start->g - end->g) * elapsed / duration;
            out->b = start->b - (start->b - end->b) * elapsed / duration;
            out->a = (start->a - (start->a - end->a) * elapsed / duration) * trail->alpha;
            start = &trail->startColors[1];
            end = &trail->endColors[1];
            out = (sRdrFxColor *)&colors[vertex + 1];
            out->r = start->r - (start->r - end->r) * elapsed / duration;
            out->g = start->g - (start->g - end->g) * elapsed / duration;
            out->b = start->b - (start->b - end->b) * elapsed / duration;
            out->a = (start->a - (start->a - end->a) * elapsed / duration) * trail->alpha;
            numPoints++;
        }
    }
    trail->tail = (trail->tail + numOver) % RDRFX_TRAIL_POINTS;
    trail->count -= numOver;
}

static const char *s_iceBreathNames[4] = {
    "icebreath1_tr.tex", "icebreath2_tr.tex", "icebreath3_tr.tex", "icebreath4_tr.tex"
};

/* Loads the textures of the breath. */
static void Effect_LoadBreath(void) {
    sEffects *effects = &g_effects;
    u32 i;

    for (i = 0; i < 4; i++) {
        effects->iceBreaths[i] = Res_Load(s_iceBreathNames[i], NULL, 0, NULL, "misc");
        Rdr_TexConstruct(effects->iceBreaths[i], 0);
    }
}

static sRdrFxColor s_breathColors[2] = { { 117, 117, 117, 64 }, { 117, 117, 117, 0 } };
static sRdrFxColor s_coldBreathColors[2] = { { 90, 90, 12, 128 }, { 60, 60, 5, 48 } };
static f32 s_breathStartSize = 0.05f;
static f32 s_breathEndSize = 0.09f;
static f32 s_coldBreathStartSize = 0.01f;
static f32 s_coldBreathEndSize = 0.4f;
static u16 s_breathMinDuration = 250;
static u16 s_breathMaxDuration = 380;
static u16 s_coldBreathMinDuration = 80;        // in hundredths of a second
static u16 s_coldBreathMaxDuration = 90;
static u32 s_numBreaths = 1;
static f32 s_breathSpeed = 1.4f;
static u32 s_isColdBreath = FALSE;              // never set: another kind of breath, that was left out

/* Adds the breath of a player on the ice court to the effects: it can be seen for one second in two.
   (invented name) */
void Effect_AddBreath(const sVec3 *pos, const sVec3 *dir, u32 time) {
    sEffects *effects = &g_effects;
    f32 alpha;
    sVec3 velocity;
    u32 i;

    if (time % 2000 > 1000) {
        alpha = 0.0f;
    } else {
        alpha = Angle_Sin(time % 2000 * 65535 / 2000);
    }
    velocity = *dir;
    Vec3_ScaleBy(&velocity, s_breathSpeed);
    for (i = 0; i < s_numBreaths; i++) {
        sRdrFxQuad *quad = Rdr_FXQuadGetFree();
        u32 duration;
        f32 startSize;
        f32 endSize;

        if (!quad) {
            return;
        }
        if (s_isColdBreath) {
            if (s_numBreaths < 3) {
                s_numBreaths = 3;
            }
            duration = Random_GetUnsignedRange(s_coldBreathMinDuration, s_coldBreathMaxDuration) * 10;
            startSize = s_coldBreathStartSize + Random_GetFloat() * s_coldBreathStartSize * 0.3f;
            endSize = s_coldBreathEndSize + Random_GetFloat() * s_coldBreathEndSize * 0.3f;
            Rdr_FXQuadAdd(quad, duration, time);
            quad->update = Effect_UpdateColdBreath;
            quad->startColor = s_coldBreathColors[0];
            quad->endColor = s_coldBreathColors[1];
        } else {
            duration = Random_GetUnsignedRange(s_breathMinDuration, s_breathMaxDuration);
            startSize = s_breathStartSize + Random_GetFloat() * s_breathStartSize * 0.3f;
            endSize = s_breathEndSize + Random_GetFloat() * s_breathEndSize * 0.3f;
            Rdr_FXQuadAdd(quad, duration, time);
            quad->update = Effect_UpdateBreath;
            Color_VaryLight(&quad->startColor, &s_breathColors[0], 16, 5);
            Color_VaryLight(&quad->endColor, &s_breathColors[1], 0, 5);
            quad->startColor.a = quad->startColor.a * (0.7f * alpha);
        }
        quad->texture = effects->iceBreaths[Random_GetUnsignedRange(0, 3)];
        quad->flags |= RDRFX_FLAG_FACE | RDRFX_FLAG_FALL;
        Vec2_Set(&quad->startSize, startSize, startSize);
        Vec2_Set(&quad->endSize, endSize, endSize);
        Vec3_Vary(&quad->pos, pos, 0.015f, 0.015f, 0.015f);
        Vec3_Vary(&quad->velocity, &velocity, 0.05f, 0.05f, 0.05f);
    }
}

static f32 s_breathLift = 1.1f;
static f32 s_coldBreathLift = -1.1f;

/* Finds the vertices of a breath: it shows late, rises and goes away. */
static void Effect_UpdateBreath(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                int time) {
    int elapsed;
    int duration;
    const sRdrFxColor *start;
    sVec3 right;
    sVec3 up;
    sVec3 center;
    sVec3 move;
    sVec2 size;
    const sMat33 *rot;
    sRdrFxColor color;
    f32 seconds;
    f32 fraction;

    elapsed = time - quad->startTime;
    duration = quad->duration;
    if (duration < elapsed) {
        quad->flags |= RDRFX_FLAG_OVER;
        return;
    }
    seconds = elapsed * MS;
    fraction = (f32)elapsed / (f32)quad->duration;
    size.x = quad->startSize.x + (quad->endSize.x - quad->startSize.x) * fraction;
    size.y = quad->startSize.y + (quad->endSize.y - quad->startSize.y) * fraction;
    if (quad->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &quad->rot;
    }
    Vec3_Scale(&move, &quad->velocity, seconds);
    Vec3_Copy(&center, &quad->pos);         // sic: the next line writes over it
    Vec3_Add(&center, &quad->pos, &move);
    if (quad->flags & RDRFX_FLAG_FALL) {
        center.y += s_breathLift * 1.3f * seconds * seconds;
    }
    Vec3_Scale(&right, &rot->rows[0], size.x);
    Vec3_Scale(&up, &rot->rows[1], size.y);
    // The four corners: `right` and `up` go from the middle to the sides
    Vec4_Set((sVec4 *)&positions[0], center.x - right.x + up.x, center.y - right.y + up.y,
             center.z - right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[1], center.x + right.x + up.x, center.y + right.y + up.y,
             center.z + right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[2], center.x - right.x - up.x, center.y - right.y - up.y,
             center.z - right.z - up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[3], center.x + right.x - up.x, center.y + right.y - up.y,
             center.z + right.z - up.z, 0.0f);
    // All of the texture
    Vec4_Set(&texCoords[0], 0.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[1], 1.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[2], 0.0f, 1.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[3], 1.0f, 1.0f, 1.0f, 0.0f);
    start = &quad->startColor;
    color.r = start->r;
    color.g = start->g;
    color.b = start->b;
    color.a = start->a;
    if (fraction < 0.4f) {
        color.a = 0;
    } else if (fraction < 0.6f) {
        color.a = start->a * ((fraction - 0.4f) * 5.0f);
    } else if (fraction < 1.0f) {
        color.a = start->a * (1.0f - (fraction - 0.6f) * 2.5f);
    } else {
        color.a = 0;
    }
    colors[0] = *(u32 *)&color;
    colors[1] = *(u32 *)&color;
    colors[2] = *(u32 *)&color;
    colors[3] = *(u32 *)&color;
}

/* Finds the vertices of a breath that falls. */
static void Effect_UpdateColdBreath(sRdrFxQuad *quad, sVec3Quad *positions, sVec4 *texCoords, u32 *colors,
                                    int time) {
    int elapsed;
    int duration;
    sVec3 right;
    sVec3 up;
    sVec3 center;
    sVec3 move;
    sVec2 size;
    const sRdrFxColor *start;
    const sRdrFxColor *end;
    const sMat33 *rot;
    sRdrFxColor color;
    f32 seconds;
    f32 fraction;

    elapsed = time - quad->startTime;
    duration = quad->duration;
    if (duration < elapsed) {
        quad->flags |= RDRFX_FLAG_OVER;
        return;
    }
    seconds = elapsed * MS;
    fraction = (f32)elapsed / (f32)quad->duration;
    size.x = quad->startSize.x + (quad->endSize.x - quad->startSize.x) * fraction;
    size.y = quad->startSize.y + (quad->endSize.y - quad->startSize.y) * fraction;
    if (quad->flags & RDRFX_FLAG_FACE) {
        rot = &g_camera->rot;
    } else {
        rot = &quad->rot;
    }
    Vec3_Scale(&move, &quad->velocity, seconds);
    Vec3_Copy(&center, &quad->pos);         // sic: the next line writes over it
    Vec3_Add(&center, &quad->pos, &move);
    if (quad->flags & RDRFX_FLAG_FALL) {
        center.y += s_coldBreathLift * 1.3f * seconds * seconds;
    }
    Vec3_Scale(&right, &rot->rows[0], size.x);
    Vec3_Scale(&up, &rot->rows[1], size.y);
    // The four corners: `right` and `up` go from the middle to the sides
    Vec4_Set((sVec4 *)&positions[0], center.x - right.x + up.x, center.y - right.y + up.y,
             center.z - right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[1], center.x + right.x + up.x, center.y + right.y + up.y,
             center.z + right.z + up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[2], center.x - right.x - up.x, center.y - right.y - up.y,
             center.z - right.z - up.z, 0.0f);
    Vec4_Set((sVec4 *)&positions[3], center.x + right.x - up.x, center.y + right.y - up.y,
             center.z + right.z - up.z, 0.0f);
    // All of the texture
    Vec4_Set(&texCoords[0], 0.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[1], 1.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[2], 0.0f, 1.0f, 1.0f, 0.0f);
    Vec4_Set(&texCoords[3], 1.0f, 1.0f, 1.0f, 0.0f);
    if (duration == 0) {
        duration = 1;
    }
    // The color of now, on the way from `start` to `end`
    start = &quad->startColor;
    end = &quad->endColor;
    color.r = start->r - (start->r - end->r) * elapsed / duration;
    color.g = start->g - (start->g - end->g) * elapsed / duration;
    color.b = start->b - (start->b - end->b) * elapsed / duration;
    color.a = start->a - (start->a - end->a) * elapsed / duration;
    colors[0] = *(u32 *)&color;
    colors[1] = *(u32 *)&color;
    colors[2] = *(u32 *)&color;
    colors[3] = *(u32 *)&color;
}

/* Varies a color: each part by as much as it says. */
void Color_Vary(sRdrFxColor *out, const sRdrFxColor *color, u8 alpha, u8 red, u8 green, u8 blue) {
    s16 a = 0;
    s16 r = 0;
    s16 g = 0;
    s16 b = 0;

    if (alpha) {
        a = Random_GetRange(-alpha, alpha);
    }
    if (red) {
        r = Random_GetRange(-red, red);
    }
    if (green) {
        g = Random_GetRange(-green, green);
    }
    if (blue) {
        b = Random_GetRange(-blue, blue);
    }
    out->a = color->a + a;
    out->r = color->r + r;
    out->g = color->g + g;
    out->b = color->b + b;
}

/* Varies a color: all of it by the same, and how much it covers. */
void Color_VaryLight(sRdrFxColor *out, const sRdrFxColor *color, u8 alpha, u8 light) {
    s16 a = 0;
    s16 l = 0;

    if (alpha) {
        a = Random_GetRange(-alpha, alpha);
    }
    if (light) {
        l = Random_GetRange(-light, light);
    }
    out->a = color->a + a;
    out->r = color->r + l;
    out->g = color->g + l;
    out->b = color->b + l;
}

/* Varies a vector: each member by as much as it says. */
void Vec3_Vary(sVec3 *out, const sVec3 *v, f32 x, f32 y, f32 z) {
    sVec3 offset;

    offset.x = (Random_GetFloat() - 0.5f) * 2.0f * x;
    offset.y = (Random_GetFloat() - 0.5f) * 2.0f * y;
    offset.z = (Random_GetFloat() - 0.5f) * 2.0f * z;
    Vec3_Add(out, v, &offset);
}
