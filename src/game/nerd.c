// nerd.c -- what comes out of the sand in Nerd Smash, to be hit with the balls
//
// Names are invented unless noted, but those of the kinds: see nerd.h.

#include "animobj.h"
#include "common.h"
#include "court.h"
#include "effect.h"
#include "game.h"
#include "gstate.h"
#include "libc.h"
#include "mat.h"
#include "nerd.h"
#include "path.h"
#include "random.h"
#include "rdrfx.h"
#include "res.h"
#include "resdata.h"
#include "sound.h"
#include "texture.h"
#include "vec.h"

#define NERD_DEPTH              1.5f            // under the sand
#define NERD_SPEED              0.0075f         // up and down, in metres per millisecond
#define NERD_HIDDEN_TIME        1700
#define NERD_HIT_TIME           2000            // at most
#define NERD_MIN_DISTANCE       1.4f            // from each other
#define NERD_BOMB_RADIUS        4.0f
#define NERD_CLOCK_TIME         10000
#define MAX_MULTIPLIER          10000

char g_nerdNames[NUM_NERD_KINDS + 1][32] = {
    "nerd", "nerd2", "chest", "bag", "tv", "hifi", "vase", "moby", "crab", "drink", "apple", "cherry",
    "skull", "skull", "cat", "mole", "x2", "x3", "x5", "bomb", "clock", "anticlock", "clockice", ""
};

char g_nerdAnimNames[3][32] = { "_idle", "_hit", "" };

char g_nerdShapeNames[3][32] = { "Prelit_Coconuts02.shp", "Prelit_TreeRope.shp", "" };

char g_nerdLevelNames[3][32] = { "Prelit_BoatRope.shp", "Prelit_RowBoatPodium.shp", "" };

const char *g_nerdPictureNames[NUM_NERD_PICTURES] = {
    "nerd_hit_pow_tr.tex",
    "1000Green_tr.tex",
    "800Green_tr.tex",
    "700Green_tr.tex",
    "500Green_tr.tex",
    "400Green_tr.tex",
    "250Green_tr.tex",
    "200Green_tr.tex",
    "150Green_tr.tex",
    "100Green_tr.tex",
    "50Green_tr.tex",
    "150Red_tr.tex",
    "250Red_tr.tex",
    "300Red_tr.tex",
    "500Red_tr.tex",
    "Explosion_tr.tex",
    "Snowflake_tr.tex",
    "TimeGreen_tr.tex",
    "TimeRed_tr.tex",
    "X2_tr.tex",
    "X3_tr.tex",
    "X5_tr.tex"
};

sNerdKind g_nerdKinds[NUM_NERD_KINDS] = {
    { 6000, 1000, 1, TRUE, { 0.0f, 0.58f, 0.0f }, 0.58f, 11 },              // NERD_NERD
    { 6000, 1000, 1, TRUE, { 0.0f, 0.58f, 0.0f }, 0.58f, 10 },              // NERD_NERD2
    { 10000, 800, 2, FALSE, { 0.0f, 0.435f, 0.0f }, 0.662f, 2 },            // NERD_CHEST
    { 10000, 700, 3, TRUE, { 0.0f, 0.445f, 0.0f }, 0.445f, 0 },             // NERD_BAG
    { 12000, 500, 4, FALSE, { -0.204f, 0.61f, 0.0f }, 0.61f, 14 },          // NERD_TV
    { 12000, 400, 5, TRUE, { -0.054f, 0.539f, 0.0f }, 0.654f, 7 },          // NERD_HIFI
    { 16000, 250, 6, FALSE, { 0.032f, 0.645f, 0.0f }, 0.55f, 15 },          // NERD_VASE
    { 20000, 150, 8, FALSE, { 0.0f, 0.58f, 0.0f }, 0.58f, 19 },             // NERD_MOBY
    { 20000, 100, 9, FALSE, { 0.0f, 0.421f, 0.0f }, 0.633f, 5 },            // NERD_CRAB
    { 30000, 50, 10, TRUE, { 0.0f, 0.496f, 0.0f }, 0.496f, 12 },            // NERD_DRINK
    { 30000, 50, 10, TRUE, { 0.0f, 0.51f, 0.0f }, 0.502f, 12 },             // NERD_APPLE
    { 30000, 50, 10, TRUE, { 0.0f, 0.564f, 0.0f }, 0.561f, 12 },            // NERD_CHERRY
    { 10000, -500, 14, TRUE, { 0.0f, 0.479f, 0.0f }, 0.479f, 21 },          // NERD_SKULL
    { 10000, -300, 13, TRUE, { 0.0f, 0.479f, 0.0f }, 0.479f, 21 },          // NERD_SKULL2
    { 8000, -250, 12, FALSE, { 0.0f, 0.49f, 0.0f }, 0.49f, 1 },             // NERD_CAT
    { 8000, -150, 11, FALSE, { -0.099f, 0.58f, 0.0f }, 0.683f, 9 },         // NERD_MOLE
    { 6000, 0, 19, TRUE, { 0.0f, 0.59f, 0.0f }, 0.59f, 16 },                // NERD_X2
    { 6000, 0, 20, TRUE, { 0.0f, 0.59f, 0.0f }, 0.59f, 17 },                // NERD_X3
    { 6000, 0, 21, TRUE, { 0.0f, 0.59f, 0.0f }, 0.59f, 18 },                // NERD_X5
    { 6000, 0, 15, TRUE, { 0.0f, 0.498f, 0.0f }, 0.492f, 6 },               // NERD_BOMB
    // sic: more time shows "TimeRed_tr.tex", and less time "TimeGreen_tr.tex"
    { 6000, 0, 18, TRUE, { 0.0f, 0.597f, 0.0f }, 0.597f, 3 },               // NERD_CLOCK
    { 6000, 0, 17, TRUE, { 0.0f, 0.597f, 0.0f }, 0.597f, 4 },               // NERD_ANTICLOCK
    { 6000, 0, 16, TRUE, { -0.031f, 0.587f, 0.0f }, 0.585f, 8 }             // NERD_CLOCKICE
};

sNerdShared g_nerdShared;
sNerd g_nerds[NUM_NERDS];

// The object of each nerd, with all that it points to. What they hold is copied from those of gVBResMgr.
sAnimObject         g_nerdObjects[NUM_NERDS];
sAnimObjectSkinned  g_nerdSkinned[NUM_NERDS];
sAnimObjectShape    g_nerdShapes[NUM_NERDS];
sPathPosTrack       g_nerdPositions[NUM_NERDS];
sPathPackedRotTrack g_nerdRotations[NUM_NERDS];
sPathPlayCtrl       g_nerdPositionCtrls[NUM_NERDS];
sPathPlayCtrl       g_nerdRotationCtrls[NUM_NERDS];
u32                 gVBNerdPAQtn[NUM_NERDS];    // nothing uses it, as in the prototype (prototype name)

static void Nerd_Update(sNerd *nerd, u32 time);
static int  Nerd_IsCrowded(const sNerd *nerd);
static void Nerd_Start(sNerd *nerd, u32 time);
static int  Nerd_IsThere(const sNerd *nerd);
static void Nerd_SetState(sNerd *nerd, eNerdState state, u32 time);
static eNerdKind Nerd_ChooseKind(void);
static int  NerdKind_IsSpecial(eNerdKind kind);
static void Nerd_ShowPoints(u32 time, const sNerd *nerd);
static void Nerd_ShowPicture(u32 time, const sVec3 *pos, sRdrTexture *picture, const sVec2 *startSize,
                             const sVec2 *endSize);
static void Nerd_Score(const sNerd *nerd, u8 player);
static void Nerd_Explode(const sNerd *nerd, u8 player);
static void Nerds_LinkObjects(void);
static void Nerd_SetObject(const sNerd *nerd, eNerdKind kind, int isHit);
static int  Nerd_HasEnded(const sNerd *nerd);

// The place on the sand where he goes through it
static inline void Nerd_GetGround(const sNerd *nerd, sVec3 *ground) {
    Vec3_Copy(ground, &nerd->position);
    ground->y = 0.0f;
}

/* Starts all of them. */
void Nerds_Init(u32 time) {
    u32 i;

    memset(g_nerds, 0, sizeof(g_nerds));
    g_nerdShared.unk0 = 0;
    Nerds_LinkObjects();
    for (i = 0; i < NUM_NERDS; i++) {
        sNerd *nerd = &g_nerds[i];

        nerd->index = i;
        Nerd_Start(nerd, time);
        Blocker_Init(&nerd->blocker);
    }
    for (i = 0; i < NUM_NERD_PICTURES; i++) {
        g_nerdShared.pictures[i] = Res_Load(g_nerdPictureNames[i], NULL, 0, NULL, "extras");
        Rdr_TexConstruct(g_nerdShared.pictures[i], 0);
    }
    g_nerdShared.time = time;
}

/* Runs the state of one, then moves and animates its object. It rises, stays out for the time of its kind,
   sinks and stays hidden for a while, and then Nerd_Start() makes another one of it. One that is hit does not
   sink: it hides when its animation ends, or after 2 seconds. */
static void Nerd_Update(sNerd *nerd, u32 time) {
    sVec3 ground;
    u32 elapsed = time - g_nerdShared.time;
    u32 stateElapsed = time - nerd->stateTime;

    switch (nerd->state) {
        case NERD_STATE_NONE:
            break;
        case NERD_STATE_OUT:
            if (stateElapsed > g_nerdKinds[nerd->kind].duration) {
                Nerd_GetGround(nerd, &ground);
                Effect_PuffSand(&ground, NULL, g_nerdKinds[nerd->kind].radius, time, 1.0f);
                Nerd_SetState(nerd, NERD_STATE_SINKS, time);
            }
            break;
        case NERD_STATE_HIDDEN:
            if (stateElapsed > NERD_HIDDEN_TIME) {
                Nerd_Start(nerd, time);
            }
            break;
        case NERD_STATE_RISES:
            nerd->position.y += elapsed * NERD_SPEED;
            if (nerd->position.y >= 0.0f) {
                Nerd_SetState(nerd, NERD_STATE_OUT, time);
            }
            break;
        case NERD_STATE_SINKS:
            nerd->position.y -= elapsed * NERD_SPEED;
            if (nerd->position.y <= -NERD_DEPTH) {
                Nerd_SetState(nerd, NERD_STATE_HIDDEN, time);
            }
            break;
        case NERD_STATE_HIT:
            if (Nerd_HasEnded(nerd) || stateElapsed > NERD_HIT_TIME) {
                Nerd_GetGround(nerd, &ground);
                Effect_PuffSand(&ground, NULL, g_nerdKinds[nerd->kind].radius, time, 1.0f);
                Nerd_SetState(nerd, NERD_STATE_HIDDEN, time);
            }
            break;
    }
    if (nerd->object->flags & ANIM_OBJECT_HAS_SHAPE) {
        Vec3_Copy(&nerd->object->shape->pos, &nerd->position);
    }
    if (nerd->object->flags & ANIM_OBJECT_HAS_SKIN) {
        Vec3_Copy(&nerd->object->skinned->position, &nerd->position);
    }
    AnimObject_Update(nerd->object, time);
}

/* Updates all of them. */
void Nerds_Update(u32 time) {
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        Nerd_Update(&g_nerds[i], time);
    }
    g_nerdShared.time = time;
}

/* Puts the blocker of each nerd, which is what the balls hit, where the nerd is now. */
void Nerds_PlaceBlockers(u32 time) {
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        sNerd *nerd = &g_nerds[i];
        sVec3 pos;

        Vec3_Set(&pos, nerd->position.x, nerd->position.y, nerd->position.z);
        Vec3_Offset(&pos, &g_nerdKinds[nerd->kind].offset);
        Blocker_Set(&nerd->blocker, &pos, g_nerdKinds[nerd->kind].radius, time);
    }
}

/* Nothing calls it; always TRUE. (prototype name) */
int VB_Nerd_AnimSet(sNerd *nerd) {
    return TRUE;
}

/* Does nothing. (prototype name) */
static void VB_Nerd_Animate(int time, u32 index) {
}

/* Nothing calls it: it only calls VB_Nerd_Animate(), which does nothing. (prototype name) */
void VB_Nerds_AnimateAll(int time) {
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        if (Nerd_IsOut(&g_nerds[i])) {
            VB_Nerd_Animate(time, i);
        }
    }
}

/* Is there another one too near to him? */
static int Nerd_IsCrowded(const sNerd *nerd) {
    sVec2 pos;
    u32 i;

    pos.x = nerd->position.x;
    pos.y = nerd->position.z;
    for (i = 0; i < NUM_NERDS; i++) {
        const sNerd *other = &g_nerds[i];

        if (i != nerd->index && Nerd_IsThere(other)) {
            sVec2 otherPos;
            sVec2 way;

            otherPos.x = other->position.x;
            otherPos.y = other->position.z;
            Vec2_Subtract(&way, &pos, &otherPos);
            if (Vec2_GetLength(&way) < NERD_MIN_DISTANCE) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* Another one begins to come out, at a place and of a kind chosen at random. */
static void Nerd_Start(sNerd *nerd, u32 time) {
    sMat33 rotation;
    sVec3 ground;

    Mat33_SetRotationY(&rotation, Angle_FromDegrees(270));
    nerd->position.y = -NERD_DEPTH;
    do {
        nerd->position.x = Random_GetFloat() * 6.0f - 8.0f;
        nerd->position.z = Random_GetFloat() * 8.0f - 4.0f;
    } while (Nerd_IsCrowded(nerd));
    nerd->kind = Nerd_ChooseKind();
    Nerd_SetState(nerd, NERD_STATE_RISES, time);
    Nerd_GetGround(nerd, &ground);
    Effect_PuffSand(&ground, NULL, g_nerdKinds[nerd->kind].radius, time, 1.0f);
    Nerd_SetObject(nerd, nerd->kind, FALSE);
    AnimObject_Start(nerd->object, time);
    if (nerd->object->flags & ANIM_OBJECT_HAS_SHAPE) {
        Vec3_Copy(&nerd->object->shape->pos, &nerd->position);
        Mat33_Copy(&nerd->object->shape->rot, &rotation);
    } else {
        Vec3_Copy(&nerd->object->skinned->position, &nerd->position);
        Mat33_Copy(&nerd->object->skinned->rotation, &rotation);
    }
}

/* The ball of a player has hit one of them. */
void Nerd_Hit(int index, u8 player) {
    sNerd *nerd = &g_nerds[index];
    u32 time = g_game.time;
    sMat33 rotation;

    if (g_nerdSmash.state == GSTATE_NERD_SMASH_PLAY && nerd->state != NERD_STATE_HIT) {
        Mat33_SetRotationY(&rotation, Angle_FromDegrees(270));
        Nerd_SetState(nerd, NERD_STATE_HIT, time);
        Nerd_SetObject(nerd, nerd->kind, TRUE);
        AnimObject_Start(nerd->object, time);
        if (nerd->object->flags & ANIM_OBJECT_HAS_SHAPE) {
            Vec3_Copy(&nerd->object->shape->pos, &nerd->position);
            Mat33_Copy(&nerd->object->shape->rot, &rotation);
        } else {
            Vec3_Copy(&nerd->object->skinned->position, &nerd->position);
            Mat33_Copy(&nerd->object->skinned->rotation, &rotation);
        }
        Sound_PlayNerd(nerd);
        Nerd_ShowPoints(time, nerd);
        Nerd_Score(nerd, player);
    }
}

/* Can a ball hit him? */
int Nerd_IsOut(const sNerd *nerd) {
    switch (nerd->state) {
        case NERD_STATE_NONE:
        case NERD_STATE_HIDDEN:
            break;
        case NERD_STATE_RISES:
        case NERD_STATE_OUT:
        case NERD_STATE_SINKS:
        case NERD_STATE_HIT:
            return TRUE;
    }
    return FALSE;
}

/* Does he have a place? */
static int Nerd_IsThere(const sNerd *nerd) {
    switch (nerd->state) {
        case NERD_STATE_HIDDEN:
        case NERD_STATE_RISES:
        case NERD_STATE_OUT:
        case NERD_STATE_SINKS:
        case NERD_STATE_HIT:
            return TRUE;
        case NERD_STATE_NONE:
        default:
            return FALSE;
    }
}

static void Nerd_SetState(sNerd *nerd, eNerdState state, u32 time) {
    nerd->state = state;
    nerd->stateTime = time;
}

static eNerdKind NerdKind_ChooseGood(void) {
    return Random_GetUnsignedRange(0, NERD_FIRST_BAD - 1);
}

static eNerdKind NerdKind_ChooseBad(void) {
    return Random_GetUnsignedRange(NERD_FIRST_BAD, NERD_FIRST_SPECIAL - 1);
}

static eNerdKind NerdKind_ChooseSpecial(void) {
    return Random_GetUnsignedRange(NERD_FIRST_SPECIAL, NUM_NERD_KINDS - 1);
}

/* Half of them give points, three in ten take them, and two in ten do something else. */
static eNerdKind Nerd_ChooseKind(void) {
    u16 choice = Random_GetUnsignedRange(0, 9);

    if (choice < 5) {
        return NerdKind_ChooseGood();
    } else if (choice < 8) {
        return NerdKind_ChooseBad();
    } else {
        return NerdKind_ChooseSpecial();
    }
}

static int NerdKind_IsGood(eNerdKind kind) {
    return kind < NERD_FIRST_BAD;
}

static int NerdKind_IsBad(eNerdKind kind) {
    return kind >= NERD_FIRST_BAD && kind < NERD_FIRST_SPECIAL;
}

static int NerdKind_IsSpecial(eNerdKind kind) {
    return kind >= NERD_FIRST_SPECIAL;
}

/* Shows what hitting him gives. */
static void Nerd_ShowPoints(u32 time, const sNerd *nerd) {
    sRdrTexture *picture = g_nerdShared.pictures[g_nerdKinds[nerd->kind].picture];
    sVec3 pos = nerd->blocker.spheres[0].center;
    sVec2 startSize;
    sVec2 endSize;
    f32 size;
    f32 lastSize;

    if (pos.y < 0.2f) {
        pos.y = 0.2f;
    }
    if (nerd->kind == NERD_BOMB) {
        size = Random_GetFloat() * 0.1f + 1.1f;
        lastSize = size * 5.0f;
        Vec2_Set(&startSize, size, size);
        Vec2_Set(&endSize, lastSize, lastSize);
    } else {
        size = Random_GetFloat() * 0.1f + 0.9f;
        lastSize = size * 3.0f;
        Vec2_Set(&startSize, size, size);
        Vec2_Set(&endSize, lastSize, lastSize);
    }
    Nerd_ShowPicture(time, &pos, picture, &startSize, &endSize);
}

/* Shows a picture above `pos`, facing the camera: it goes from one size to the other while it fades out, in
   240 to 380 milliseconds. Does nothing when no square is free. */
static void Nerd_ShowPicture(u32 time, const sVec3 *pos, sRdrTexture *picture, const sVec2 *startSize,
                             const sVec2 *endSize) {
    sRdrFxQuad *quad = Rdr_FXQuadGetFree();

    if (quad) {
        Rdr_FXQuadAdd(quad, Random_GetUnsignedRange(240, 380), time);
        quad->texture = picture;
        quad->flags |= RDRFX_FLAG_FACE;
        quad->startSize = *startSize;
        quad->endSize = *endSize;
        Vec3_Set(&quad->pos, pos->x, pos->y + 0.7f, pos->z);
        quad->endColor.a = 0;
        quad->endColor.r = 127;
        quad->endColor.g = 127;
        quad->endColor.b = 127;
        quad->startColor.a = 127;
        quad->startColor.r = 127;
        quad->startColor.g = 127;
        quad->startColor.b = 127;
    }
}

/* Gives a player what hitting him brings. */
static void Nerd_Score(const sNerd *nerd, u8 player) {
    if (!NerdKind_IsSpecial(nerd->kind)) {
        g_nerdSmash.score[player] += g_nerdKinds[nerd->kind].points * g_nerdSmash.multiplier[player];
        g_nerdSmash.multiplier[player] = 1;
    } else {
        switch (nerd->kind) {
            case NERD_X2:
                g_nerdSmash.multiplier[player] *= 2;
                if (g_nerdSmash.multiplier[player] > MAX_MULTIPLIER) {
                    g_nerdSmash.multiplier[player] = MAX_MULTIPLIER;
                }
                break;
            case NERD_X3:
                g_nerdSmash.multiplier[player] *= 3;
                if (g_nerdSmash.multiplier[player] > MAX_MULTIPLIER) {
                    g_nerdSmash.multiplier[player] = MAX_MULTIPLIER;
                }
                break;
            case NERD_X5:
                g_nerdSmash.multiplier[player] *= 5;
                if (g_nerdSmash.multiplier[player] > MAX_MULTIPLIER) {
                    g_nerdSmash.multiplier[player] = MAX_MULTIPLIER;
                }
                break;
            case NERD_BOMB:
                Nerd_Explode(nerd, player);
                break;
            case NERD_CLOCK:
                g_nerdSmash.timeLeft += NERD_CLOCK_TIME;
                break;
            case NERD_ANTICLOCK:
                g_nerdSmash.timeLeft -= NERD_CLOCK_TIME;
                break;
            case NERD_CLOCKICE:
                NerdSmash_Freeze();
                break;
            default:
                break;
        }
    }
}

/* Hits those around it. */
static void Nerd_Explode(const sNerd *nerd, u8 player) {
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        const sNerd *other = &g_nerds[i];

        if (nerd->index != i && Nerd_IsThere(other) && other->state != NERD_STATE_HIT) {
            sVec3 way;

            Vec3_Subtract(&way, &nerd->position, &other->position);
            if (Vec3_GetLength(&way) < NERD_BOMB_RADIUS) {
                Nerd_Hit(other->index, player);
            }
        }
    }
}

/* Gives each of them an object of its own, with its skeleton, shape and tracks. They are empty:
   Nerd_SetObject() copies those of a kind into them. */
static void Nerds_LinkObjects(void) {
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        g_nerds[i].object = &g_nerdObjects[i];
        strcpy(g_nerds[i].object->name, "uninitialised");
        g_nerds[i].object->flags = 0;
        g_nerds[i].object->shape = &g_nerdShapes[i];
        g_nerds[i].object->skinned = &g_nerdSkinned[i];
        g_nerdShapes[i].position = &g_nerdPositions[i];
        g_nerdPositions[i].ctrl = &g_nerdPositionCtrls[i];
        g_nerdShapes[i].rotation = &g_nerdRotations[i];
        g_nerdRotations[i].ctrl = &g_nerdRotationCtrls[i];
    }
}

/* Gives him the animation of a kind, or that of one that is hit. */
static void Nerd_SetObject(const sNerd *nerd, eNerdKind kind, int isHit) {
    sAnimObject *object = nerd->object;
    u32 index = g_nerdShared.firstObject + kind + isHit * NUM_NERD_KINDS;
    const sAnimObject *from = gVBResMgr.animObjects[index];

    object->flags = from->flags;
    strcpy(object->name, from->name);
    if (from->flags & ANIM_OBJECT_HAS_SHAPE) {
        object->shape->shape = from->shape->shape;
        object->shape->position->path = from->shape->position->path;
        object->shape->rotation->keys = from->shape->rotation->keys;
        Vec3_Copy(&object->shape->position->value, &from->shape->position->value);
        Quat_Copy(&object->shape->rotation->value, &from->shape->rotation->value);
        *object->shape->position->ctrl = *from->shape->position->ctrl;
        *object->shape->rotation->ctrl = *from->shape->rotation->ctrl;
    }
    if (from->flags & ANIM_OBJECT_HAS_SKIN) {
        *object->skinned = *from->skinned;
    }
}

/* Is his animation over? */
static int Nerd_HasEnded(const sNerd *nerd) {
    if (nerd->object->flags & ANIM_OBJECT_HAS_SHAPE) {
        if (nerd->object->shape->ctrl.state == PATH_ENDED || nerd->object->shape->ctrl.state == PATH_PAUSED) {
            return TRUE;
        }
    } else {
        if (nerd->object->skinned->playState == PATH_ENDED
                || nerd->object->skinned->playState == PATH_PAUSED) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Counts those that are less than `distance` away from him. */
static void Nerd_CountNear(const sNerd *nerd, int *numGood, int *numBad, int *numSpecial, f32 distance) {
    sVec2 pos;
    u32 i;

    *numSpecial = 0;
    *numBad = 0;
    *numGood = 0;
    pos.x = nerd->position.x;
    pos.y = nerd->position.z;
    for (i = 0; i < NUM_NERDS; i++) {
        const sNerd *other = &g_nerds[i];

        if (i != nerd->index && Nerd_IsThere(other)) {
            sVec2 otherPos;
            sVec2 way;

            otherPos.x = other->position.x;
            otherPos.y = other->position.z;
            Vec2_Subtract(&way, &pos, &otherPos);
            if (Vec2_GetLength(&way) < distance) {
                *numGood += NerdKind_IsGood(other->kind);
                *numBad += NerdKind_IsBad(other->kind);
                *numSpecial += NerdKind_IsSpecial(other->kind);
            }
        }
    }
}

/* Gives the place of the one that is best for the computer to aim at. If no priority is above 0, it is that
   of g_nerds[2], wherever it is. */
void Nerds_ChooseTarget(f32 *x, f32 *z) {
    int bestPriority = 0;
    int best = -1;
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        sNerd *nerd = &g_nerds[i];
        int numGood;
        int numBad;
        int numSpecial;

        nerd->priority = 0;
        if (nerd->state == NERD_STATE_NONE) {
            continue;
        }
        if (nerd->state == NERD_STATE_HIDDEN) {
            continue;
        }
        switch (nerd->state) {
            case NERD_STATE_OUT:
                nerd->priority = (u32)((1.0f - (f32)(g_game.time - nerd->stateTime) /
                                               g_nerdKinds[nerd->kind].duration) * 10.0f) + 10;
                break;
            case NERD_STATE_RISES:
                nerd->priority = 20;
                break;
            case NERD_STATE_SINKS:
                nerd->priority = 5;
                break;
            default:
                break;
        }
        if (!NerdSmash_IsLevel0()) {
            if (NerdKind_IsSpecial(nerd->kind)) {
                switch (nerd->kind) {
                    case NERD_BOMB:
                        nerd->priority += 13;
                        break;
                    case NERD_X5:
                    case NERD_CLOCKICE:
                        nerd->priority += 8;
                        break;
                    case NERD_X2:
                        nerd->priority += 4;
                        break;
                    case NERD_X3:
                    case NERD_ANTICLOCK:
                        nerd->priority += 6;
                        break;
                    case NERD_CLOCK:
                        nerd->priority -= 4;
                        break;
                    default:
                        break;
                }
            } else if (g_nerdKinds[nerd->kind].points < 0) {
                if (NerdSmash_IsLevel1()) {
                    nerd->priority += 5;
                } else {
                    nerd->priority += g_nerdKinds[nerd->kind].points / 50;
                }
            } else {
                nerd->priority += g_nerdKinds[nerd->kind].points / 100;
            }
        }
        Nerd_CountNear(nerd, &numGood, &numBad, &numSpecial, 2.5f);
        nerd->priority += numGood * 2 + numSpecial * 3 - numBad * 2;
        if (nerd->priority > bestPriority) {
            bestPriority = nerd->priority;
            best = i;
        }
    }
    if (best != -1) {
        *x = g_nerds[best].position.x;
        *z = g_nerds[best].position.z;
    } else {
        *x = g_nerds[2].position.x;
        *z = g_nerds[2].position.z;
    }
}
