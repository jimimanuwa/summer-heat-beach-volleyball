// plhit.c -- the hits that are not attacks: passes, sets, and the balls that only bounce off a player
//
// Names are invented unless noted.
//
// A ball that comes too hard for the player goes wrong: one of some ways for that is picked at random.

#include "animevent.h"
#include "ball.h"
#include "common.h"
#include "court.h"
#include "game.h"
#include "marks.h"
#include "player.h"
#include "plhit.h"
#include "plpick.h"
#include "plstate.h"
#include "quat.h"
#include "random.h"
#include "resdata.h"
#include "sound.h"
#include "team.h"
#include "vec.h"

#define NO_FRAME                0xffffffffu

static void VB_PlyrHit_GetSafePosition(const sPlayer *player, f32 *x, f32 *z);
static int  Hit_FindContactEvent(int sex, sAnimEntry *entry, int *bone, sVec3 *offset);
static int  Hit_HasAttacks(void);
static int  Hit_HitFirstTouch(int time);
static int  Hit_HitSecondTouch(int time);
static int  Hit_HitReturn(int time);

sVBPlyrHit gVBPlyrHit[MAX_PLAYERS];

int gIdealLocationPredictionFails = 0; // times that a partner was nearer to another place than the chosen
                                       // one. Never read (prototype name)

// For a vector that is not null
static inline void Vec2_SetMinLength(sVec2 *v, f32 minimum) {
    f32 length = Vec2_GetLength(v);

    if (length < minimum) {
        Vec2_NormalizeFast(v);
        Vec2_ScaleBy(v, minimum);
    }
}

/*
 * Where a ball of g_balls[sPlayer.ball] can be sent to: a piece of the court. `kind` is an AREA_..., and
 * AREA_OF_CHOICE more asks for the place `choice`, of three, where the partner waits for it. `weight` near 0
 * puts it by him. (invented name)
 */
void Hit_GetArea(int player, u32 kind, f32 weight, u32 choice, f32 *minX, f32 *maxX, f32 *minZ,
                 f32 *maxZ) {
    sPlayer *hitter = &g_players[player];
    sPlayer *partner = &g_players[player ^ PLAYER_PARTNER];
    f32 side = -1.0f;
    sVec3 ball;
    f32 reach;
    f32 centre;

    weight += 0.2f;
    if (weight > 1.0f) {
        weight = 1.0f;
    }
    if (hitter->flags & PLAYER_FAR_SIDE) {
        side = 1.0f;
    }
    ball.x = g_balls[hitter->ball].unk88.x;
    ball.z = g_balls[hitter->ball].unk88.y;
    switch (kind) {
    case AREA_PARTNER:
    case AREA_PARTNER + AREA_OF_CHOICE: {
        sVec3 places[3];
        u32 nearest;
        u32 own = 1;
        u32 i;
        f32 partnerX;
        f32 partnerZ;

        if (ball.z > 2.5f) {
            own = 0;
        } else if (-ball.z > 2.5f) {
            own = 2;
        }
        places[0].z = 3.5f;
        places[2].z = -3.5f;
        if (own == 1) {
            if (ball.z < 0.0f) {
                places[1].z = ball.z + 2.0f;
            } else {
                places[1].z = ball.z - 2.0f;
            }
        } else {
            places[1].z = 0.0f;
        }
        for (i = 0; i < 3; i++) {
            places[i].y = 0.2f;
            if (Float_Abs(ball.x) > 2.5f) {
                places[i].x = side * 1.25f;
                if (i == own) {
                    if (ball.z < 0.0f) {
                        places[i].z = ball.z + 2.0f;
                    } else {
                        places[i].z = ball.z - 2.0f;
                    }
                    places[i].x = side * 0.75f;
                }
            } else {
                places[i].x = side * 0.5f;
                if (i == own) {
                    places[i].x = side * 3.5f;
                }
            }
        }
        if (kind >= AREA_OF_CHOICE) {
            nearest = choice;
        } else {
            f32 best = 100.0f;

            nearest = 0;
            for (i = 0; i < 3; i++) {
                sVec3 way;
                f32 stickZ = gStepInput.pad[partner->index].analogButtons[AXIS_LEFT_X] - STICK_CENTER_BYTE;
                f32 stickX = gStepInput.pad[partner->index].analogButtons[AXIS_LEFT_Y] - STICK_CENTER_BYTE;
                sVec3 stick;
                f32 along[3];
                f32 distance;

                stick.z = stickZ;
                stick.y = 0.0f;
                stick.x = stickX;
                way.x = places[i].x + side * 2.5f - partner->position.x;
                way.y = 0.0f;
                way.z = places[i].z - partner->position.z;
                if (stick.x != 0.0f || stick.z != 0.0f) {
                    Vec3_NormalizeFast(&stick);
                    along[i] = Vec3_Dot(&stick, &way);
                    if (along[i] >= 0.0f) {
                        Vec3_ScaleBy(&stick, along[i]);
                        Vec3_OffsetBack(&way, &stick);
                    }
                }
                distance = Vec3_GetLength(&way);
                if (distance < best) {
                    best = distance;
                    nearest = i;
                }
            }
            if (nearest != choice && Player_IsComputer(partner) && !(g_game.flags & GAME_REPLAY)) {
                gIdealLocationPredictionFails++;
            }
        }
        if (kind >= AREA_OF_CHOICE) {
            places[nearest].x += side * 2.5f;
        }
        *minX = places[nearest].x - 0.25f;
        *maxX = places[nearest].x + 0.25f;
        *minZ = places[nearest].z - 0.25f;
        *maxZ = places[nearest].z + 0.25f;
        VB_PlyrHit_GetSafePosition(&g_players[player ^ PLAYER_PARTNER], &partnerX, &partnerZ);
        partnerX -= 0.5f;
        partnerZ -= 0.5f;
        *minX = *minX * weight + partnerX * (1.0f - weight);
        *minZ = *minZ * weight + partnerZ * (1.0f - weight);
        *maxX = *maxX * weight + (partnerX + 1.0f) * (1.0f - weight);
        *maxZ = *maxZ * weight + (partnerZ + 1.0f) * (1.0f - weight);
        if (hitter->action != ACT_NONE) {
            sVBPlyrHit *pPlyrHit = &gVBPlyrHit[hitter->index];
            f32 longest = Pick_GetLongestSend(hitter->pick);
            sVec2 way;
            f32 length;

            way.x = (*minX + *maxX) * 0.5f - pPlyrHit->hitPos.x;
            way.y = (*minZ + *maxZ) * 0.5f - pPlyrHit->hitPos.z;
            length = Vec2_GetLength(&way);
            if (length - longest > 0.0f) {
                Vec2_NormalizeFast(&way);
                Vec2_ScaleBy(&way, length - longest);
                *minX -= way.x;
                *maxX -= way.x;
                *minZ -= way.y;
                *maxZ -= way.y;
            }
        }
        if (g_game.subGame == SUB_GAME_TUT_PASS || g_game.subGame == SUB_GAME_TUT_SET) {
            *minX += 2.0f;
            *maxX += 2.0f;
        }
        break;
    }
    case AREA_RETURN:
    case AREA_RETURN + AREA_OF_CHOICE:
    default:
        reach = Float_Abs(3.0f - Float_Abs(ball.x)) * -0.75f + 6.5f;
        while (reach > 7.0f) {
            reach -= 1.0f;
        }
        while (reach < 3.0f) {
            reach += 0.5f;
        }
        if (side < 0.0f) {
            *minX = 3.0f;
            *maxX = reach;
        } else {
            *minX = -reach;
            *maxX = -3.0f;
        }
        *minZ = ball.z * 0.5f - 1.5f;
        *maxZ = *minZ + 3.0f;
        break;
    case AREA_ATTACK:
    case AREA_ATTACK + AREA_OF_CHOICE:
        reach = Float_Abs(ball.x * 0.5f) + 5.0f;
        while (reach > 7.0f) {
            reach -= 1.0f;
        }
        if (side < 0.0f) {
            *minX = 3.5f;
            *maxX = reach;
        } else {
            *minX = -reach;
            *maxX = -3.5f;
        }
        *minZ = ball.z * 0.25f - 1.5f;
        *maxZ = *minZ + 3.0f;
        break;
    case AREA_FEINT:
    case AREA_FEINT + AREA_OF_CHOICE:
        reach = Float_Abs(ball.x * 0.1f) + 2.0f;
        while (reach > 8.0f) {
            reach -= 0.5f;
        }
        if (side < 0.0f) {
            *maxX = reach;
            *minX = reach - 1.0f;
        } else {
            *minX = -reach;
            *maxX = -reach + 1.0f;
        }
        if (ball.z < 0.0f) {
            *minZ = ball.z * 0.75f;
            while (*minZ < -g_court.z) {
                *minZ += 0.5f;
            }
            *maxZ = *minZ + 2.0f;
        } else {
            *maxZ = ball.z * 0.75f;
            while (*maxZ > g_court.z) {
                *maxZ -= 0.5f;
            }
            *minZ = *maxZ - 2.0f;
        }
        break;
    case AREA_OWN_BACK:
    case AREA_OWN_BACK + AREA_OF_CHOICE:
        centre = ball.z * 0.5f;
        if (side < 0.0f) {
            *minX = -10.5f;
            *maxX = -5.5f;
        } else {
            *minX = 5.5f;
            *maxX = 10.5f;
        }
        *minZ = centre - 2.0f;
        *maxZ = centre + 2.0f;
        break;
    case AREA_OTHER_BACK:
    case AREA_OTHER_BACK + AREA_OF_CHOICE:
        centre = ball.z * 0.5f;
        if (side > 0.0f) {
            *minX = -7.5f;
            *maxX = -6.0f;
        } else {
            *minX = 6.0f;
            *maxX = 7.5f;
        }
        *minZ = centre - 2.0f;
        *maxZ = centre + 2.0f;
        break;
    case AREA_OTHER_OUT:
    case AREA_OTHER_OUT + AREA_OF_CHOICE:
        centre = ball.z * 0.5f;
        if (side > 0.0f) {
            *minX = -9.0f;
            *maxX = -8.1f;
        } else {
            *minX = 8.1f;
            *maxX = 9.0f;
        }
        *minZ = centre - 3.0f;
        *maxZ = centre + 3.0f;
        break;
    case AREA_OTHER_FRONT:
    case AREA_OTHER_FRONT + AREA_OF_CHOICE:
        centre = ball.z * 0.4f;
        if (side > 0.0f) {
            *minX = -3.9f;
            *maxX = -2.5f;
        } else {
            *minX = 2.5f;
            *maxX = 3.9f;
        }
        *minZ = centre - 3.0f;
        *maxZ = centre + 3.0f;
        break;
    case AREA_OWN_FRONT:
    case AREA_OWN_FRONT + AREA_OF_CHOICE:
        centre = ball.z * 0.4f;
        if (side < 0.0f) {
            *minX = -4.4f;
            *maxX = -2.5f;
        } else {
            *minX = 2.5f;
            *maxX = 4.4f;
        }
        *minZ = centre - 3.0f;
        *maxZ = centre + 3.0f;
        break;
    case AREA_POSITIONAL:
    case AREA_POSITIONAL + AREA_OF_CHOICE:
        reach = Float_Abs(ball.x) * 0.25f + 4.5f;
        while (reach > 7.0f) {
            reach -= 1.0f;
        }
        if (side < 0.0f) {
            *minX = 3.5f;
            *maxX = reach;
        } else {
            *minX = -reach;
            *maxX = -3.5f;
        }
        *minZ = ball.z * 0.4f - 1.0f;
        *maxZ = *minZ + 2.0f;
        break;
    }
}

/* Which piece of the court an action sends the ball to: an AREA_..., for Hit_GetArea() (invented name). */
u32 Hit_GetAreaKind(u8 action) {
    if (action == ACT_ATTACK_POWER || action == ACT_ATTACK_INSTANT) {
        return AREA_ATTACK;
    }
    if (action == ACT_ATTACK_FEINT) {
        return AREA_FEINT;
    }
    if (action == ACT_ATTACK_POSITIONAL) {
        return AREA_POSITIONAL;
    }
    if (action < ACT_PASS) {
        return AREA_RETURN;
    } else {
        return AREA_PARTNER;
    }
}

/* Adds to the strength of the ball of g_player, and shows it around his feet. `isHit` when he hits it now.
   (invented name) */
void Hit_AddStrength(int isHit) {
    f32 held = Hit_GetHeld(isHit);
    f32 most = Ball_AddStrength(&g_balls[g_player->ball], g_player, Pick_GetExactness(g_player, 1.0f), FALSE);
    f32 now = Ball_GetStrength(&g_balls[g_player->ball], g_player);
    f32 strength = Ball_AddStrength(&g_balls[g_player->ball], g_player, Pick_GetExactness(g_player, held),
                                    isHit);

    if (isHit && held == 0.0f) {
        Marks_ShowVector(g_player->index, TRUE);
    } else {
        Marks_ShowVector(g_player->index, FALSE);
    }
    Marks_SetRingAlpha(g_player->index, 127);
    Marks_SetStrength(g_player->index, strength, most, now);
}

/* He holds the button for the action, or has let it go: then the hit is as strong as it was at that time.
   (invented name) */
void Hit_UpdateButton(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

    if (!(pPlyrHit->flags & HIT_RELEASED)) {
        int action = Player_GetAction(g_player);

        if ((action & g_player->unk21[0]) != g_player->unk21[0]) {
            pPlyrHit->flags |= HIT_RELEASED;
        }
        if (pPlyrHit->flags & HIT_RELEASED) {
            pPlyrHit->initialReleaseTime = g_game.time;
        }
    }
    Hit_AddStrength(FALSE);
}

/* Gives where a player is on the ground. (prototype name) */
static void VB_PlyrHit_GetSafePosition(const sPlayer *player, f32 *x, f32 *z) {
    *x = player->position.x;
    *z = player->position.z;
}

/* Reads the place of the player, and does nothing with it. (prototype name) */
void VB_PlyrHit_ShowSafePosition(void) {
    sVec3 position = { 0.0f, 0.2f, 0.0f };

    VB_PlyrHit_GetSafePosition(g_player, &position.x, &position.z);
}

/* How long g_player has held the button, from 0 to 1: that is all the time there was. With `isHit`, 0 if he
   still holds it (invented name). */
f32 Hit_GetHeld(int isHit) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    f32 most = 1.0f;
    u32 time;
    f32 held;

    if (pPlyrHit->flags & HIT_RELEASED) {
        time = pPlyrHit->initialReleaseTime;
    } else {
        time = g_game.time;
        if (isHit) {
            most = 0.0f;
        }
    }
    if (pPlyrHit->predictedHitTime > pPlyrHit->initialPressTime) {
        held = (f32)(time + 1 - pPlyrHit->initialPressTime) /
               (f32)(pPlyrHit->predictedHitTime - pPlyrHit->initialPressTime);
    } else {
        held = 0.0f;
    }
    if (held < 0.0f) {
        held = 0.0f;
    }
    if (held > most) {
        held = most;
    }
    return held;
}

/*
 * Finds where the ball is when a player hits it with an animation, and when that is. Also the first and the
 * last frame of the jump, if it has one, and where the root is in them. (invented name)
 */
void Hit_FindAnimContact(int sex, sAnimEntry *entry) {
    sPlayerAnim anim;
    sVec3 looking;
    sMat33 rotation;
    sVec3 offset;
    sVec3 turned;
    sQuat quat;
    int bone = -1;
    u32 frame = NO_FRAME;
    sVec3 *position = &entry->hitPos;
    sVec3 *firstRoot = &entry->jumpStartPos;
    sVec3 *lastRoot = &entry->jumpEndPos;
    u32 *time = &entry->timeToHit;
    int i;

    Vec3_Set(&looking, 1.0f, 0.0f, 0.0f);
    // the matrix of a player who looks that way, as VB_Anim_2DDirnToMat() makes it
    Mat33_FromDirection(&rotation, &looking);
    rotation.m[1][0] = -rotation.m[1][0];
    rotation.m[1][1] = -rotation.m[1][1];
    rotation.m[1][2] = -rotation.m[1][2];
    rotation.m[2][0] = -rotation.m[2][0];
    rotation.m[2][1] = -rotation.m[2][1];
    rotation.m[2][2] = -rotation.m[2][2];
    rotation.m[0][0] = -rotation.m[0][0];
    rotation.m[0][1] = -rotation.m[0][1];
    rotation.m[0][2] = -rotation.m[0][2];
    VB_Anim_Init(&anim, gpPlyrSkel[sex], NULL);
    anim.flags |= PLANIM_KEEPS_HEIGHT;
    entry->jumpStartFrame = 0;
    entry->jumpEndFrame = 0;
    for (i = 0; i < entry->numEvents; i++) {
        sAnimEvent *event = &gpAnimTriggerList[sex][entry->firstEvent + i];

        if (event->kind == ANIM_EVENT_HIT) {
            frame = event->firstFrame;
            bone = event->bone;
            Vec3_Copy(&offset, &g_vec3Zero);
        }
        if (event->kind == ANIM_EVENT_HIT_HELD || event->kind == VB_TRIG_BOWL_WITHOFFSET) {
            frame = event->firstFrame;
            if (!Hit_FindContactEvent(sex, entry, &bone, &offset)) {
                printf("Could not find offset for anim %s.\n", entry->name);
            }
        }
        if (event->kind == ANIM_EVENT_JUMP) {
            entry->jumpStartFrame = event->firstFrame;
            entry->jumpEndFrame = event->lastFrame;
            VB_Anim_Construct(&anim, entry, 0);
            VB_Anim_FindPosAtFrame(&anim, &rotation, entry->jumpStartFrame, 0, firstRoot, &quat);
            VB_Anim_FindPosAtFrame(&anim, &rotation, entry->jumpEndFrame, 0, lastRoot, &quat);
        }
    }
    if (frame == NO_FRAME) {
        Vec3_Copy(position, &g_vec3Zero);
        *time = 0;
        return;
    }
    if (bone == -1) {
        printf("Invalid bone specified for hit trigger in player anim.\n");
    }
    *time = frame * 1000 / 30;
    VB_Anim_Construct(&anim, entry, 0);
    VB_Anim_FindPosAtFrame(&anim, &rotation, frame, bone, position, &quat);
    Vec3_Rotate(&turned, &offset, &quat);
    Vec3_Offset(position, &turned);
}

/* Gives the point of the body that touches the ball, from the event of an animation that says it.
   (invented name) */
static int Hit_FindContactEvent(int sex, sAnimEntry *entry, int *bone, sVec3 *offset) {
    u32 i;

    for (i = 0; i < entry->numEvents; i++) {
        sAnimEvent *event = &gpAnimTriggerList[sex][entry->firstEvent + i];

        if (event->kind == ANIM_EVENT_HOLD) {
            *bone = event->bone;
            Vec3_Copy(offset, &event->u.offset);
            return TRUE;
        }
    }
    return FALSE;
}

/* g_player begins to go for the ball: he runs to the place where he hits it (invented name). */
static void Hit_GoForBall(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    sPick *pick = g_player->pick;
    u32 now = g_game.settime;

    pPlyrHit->firstFrame = 0;
    pPlyrHit->initialPressTime = now;
    pPlyrHit->action = g_player->action;
    pPlyrHit->flags &= ~HIT_TOUCHED;
    pPlyrHit->flags &= ~HIT_RELEASED;
    if (!(pPlyrHit->flags & HIT_LAST_CHANCE)) {
        int overlap;
        int time;

        g_pickAnim = &g_anims[Player_GetSexByIndex(g_player->index)][pick->index];
        g_pickTimeScale = g_player->timeScale;
        // how long he may go on moving after the animation starts: until 50 ms before he jumps, or before he
        // hits the ball if he does not
        overlap = g_pickAnim->leaveGndFrame * g_pickTimeScale - 50.0f;
        time = MIN(overlap, 300) + pPlyrHit->startHitTime - now;
        if (time > 600) {
            time = 600;
        }
        PlayerRun_Start(&pPlyrHit->run, &g_player->position, &g_player->facing, now, &pPlyrHit->target,
                        &pPlyrHit->dirn, now + time);
        g_player->flags |= PLAYER_RUNS_TO_BALL;
    }
    Marks_SetArrowFade(0, -4);
}

/*
 * Where and when he can hit the ball with the animation of g_pickAnim: at `place` from himself, and at
 * `contact` on the court. FALSE if there is no time for it. (invented name)
 */
int Hit_FindReach(sVec3 *place, sVec3 *contact, u32 *time, u32 *hitTime) {
    sBall *ball = &g_balls[g_player->ball];
    f32 seconds;
    u32 needed;

    Vec3_Copy(place, &g_pickAnim->hitPos);
    needed = g_pickAnim->timeToHit * g_pickTimeScale;
    if (!Ball_FindAtHeight(ball, place->y, &contact->x, &contact->z, &seconds, -1.0f)) {
        return FALSE;
    }
    *hitTime = g_game.time + (u32)(seconds * 1000.0f);
    if (contact->x < 0.04f && (g_player->flags & PLAYER_FAR_SIDE)) {
        return FALSE;
    }
    if (contact->x > -0.04f && !(g_player->flags & PLAYER_FAR_SIDE)) {
        return FALSE;
    }
    if ((u32)(seconds * 1000.0f) > needed) {
        *time = *hitTime - needed;
        return TRUE;
    }
    return FALSE;
}

/* As Hit_FindReach(), for an animation in which he jumps: he hits the ball `height` higher.
   (invented name) */
int Hit_FindJumpReach(sVec3 *place, sVec3 *contact, u32 *time, u32 *hitTime, f32 height) {
    sBall *ball = &g_balls[g_player->ball];
    f32 seconds;
    u32 needed;

    Vec3_Copy(place, &g_pickAnim->hitPos);
    needed = g_pickAnim->timeToHit * g_pickTimeScale;
    place->y += height;
    if (!Ball_FindAtHeight(ball, place->y, &contact->x, &contact->z, &seconds, -1.0f)) {
        return FALSE;
    }
    *hitTime = g_game.time + (u32)(seconds * 1000.0f);
    if (contact->x < 0.04f && (g_player->flags & PLAYER_FAR_SIDE)) {
        return FALSE;
    }
    if (contact->x > -0.04f && !(g_player->flags & PLAYER_FAR_SIDE)) {
        return FALSE;
    }
    if ((u32)(seconds * 1000.0f) > needed) {
        *time = *hitTime - needed;
        return TRUE;
    }
    return FALSE;
}

/* Where he has to be, for the ball to be at `contact` when it is at `place` from him (invented name). */
void Hit_GetPlaceForContact(const sVec2 *facing, const sVec3 *place, const sVec3 *contact, sVec3 *position) {
    position->y = -place->y;
    position->x = contact->x - (facing->x * place->x - facing->y * place->z);
    position->z = contact->z - (facing->x * place->z + facing->y * place->x);
}

/* Where he has to be, for the root of his animation to be at `target` at a time. Never called.
   (invented name) */
void Hit_GetPlaceForRoot(sPlayerAnim *anim, sVec3 *out, u32 time, const sVec3 *target) {
    sAnimEntry *entry = anim->layers[0].anim;
    sAnim *data = gVBResMgr.anims[entry->index];
    // RULE-EXCEPTION: R30, the length of a loop, then the number of loops, and then the part done of the last
    // one: all three are in $f20, here and in the prototype, and only the second lives through a call
    f32 numLoops = data->numFrames * MS_PER_FRAME;
    u32 whole;
    u32 frame;
    sAnimState state;
    sVec3 movement;
    sMat33 rotation;

    numLoops = time / numLoops;
    whole = Float_ToInt(numLoops);
    numLoops -= whole;
    frame = Float_ToInt(data->numFrames * numLoops);
    Vec3_Copy(&movement, &entry->movement);
    Vec3_ScaleBy(&movement, whole);
    VB_Plyr_GetMat(g_player, &rotation);
    state.anim = data;                      // sic: nothing reads `state`
    state.skel = g_player->skel;
    VB_Anim_FindPosAtFrame(anim, &rotation, frame, 0, out, NULL);
    Vec3_Offset(&movement, out);
    Vec3_Subtract(out, target, &movement);
}

/* Slows a ball that is too hard for the way that g_player hits it, until it goes up enough.
   (invented name) */
void Hit_SlowBall(sBall *ball) {
    if (ball->position.y < 1.5f) {
        u32 flattest;                           // the angle from the vertical that it may have, or 0 for any

        switch (g_player->pick->index) {
        case ANIM_DIGUNDERLNG_2H_CENTRELOW:
        case ANIM_DIGUNDERLNG_2H_CENTRELOWFAST:
        case ANIM_DIGUNDERLNG_2H_LEFTLOW:
        case ANIM_DIGUNDERLNG_2H_RIGHTLOW:
            flattest = 500;
            break;
        case ANIM_DIGUNDERLNG_2H_CENTREMED:
        case ANIM_DIGUNDERLNG_2H_CENTREHIGH:
            flattest = 700;
            break;
        case ANIM_DIGDIVE_2H_RIGHTMED:
        case ANIM_DIGDIVE_2H_LEFTMED:
        case ANIM_DIGDIVE_2H_CENTREMED:
        case ANIM_DIGDIVE_2H_CENTREFAST:
            flattest = 800;
            break;
        case ANIM_DIGUNDER_2H_CENTREMED:
            flattest = 2000;
            break;
        case ANIM_DIGCROUCH_2H_LEFT:
        case ANIM_DIGCROUCH_2H_RIGHT:
            flattest = 3000;
            break;
        case ANIM_DIGCROUCH_2H_CENTRE:
        case ANIM_DIGDIVE_LH_BACKLEFT:
        case ANIM_DIGDIVE_RH_BACKRIGHT:
        case ANIM_DIGDIVE_LH_CENTRE:
        case ANIM_FLIPPER_RH_CENTRE:
        case ANIM_FLIPPER_RH_RIGHT:
        case ANIM_FLIPPER_LH_LEFT:
            flattest = 4000;
            break;
        case ANIM_DIGREVJMP_2H_LEFTHIGH:
        case ANIM_DIGREVJMP_2H_RIGHTHIGH:
        case ANIM_DIGREVJMP_2H_CENTREHIGH:
        case ANIM_DIGREVJMP_2H_LEFTMID:
        case ANIM_DIGREVJMP_2H_RIGHTMID:
        case ANIM_DIGREVJMP_2H_CENTREMID:
            flattest = 7000;
            break;
        default:
            flattest = 10000;
            break;
        }
        if (flattest != 0) {
            int isFlat;

            do {
                sVec2 way;
                f32 length;

                isFlat = FALSE;
                way.x = ball->vel.x;
                way.y = ball->vel.z;
                length = Vec2_GetLength(&way);
                Vec2_NormalizeFast(&way);
                if (Vec2_Dot(&g_player->facing, &way) < -0.5f) {
                    u16 angle = Angle_Get(length, ball->vel.y);

                    if (angle > flattest) {
                        ball->vel.x *= 0.75f;
                        ball->vel.z *= 0.75f;
                        if (ball->vel.y < 10.0f) {
                            ball->vel.y += 0.3f;
                        }
                        isFlat = TRUE;
                    }
                    if (ball->vel.x * ball->vel.x + ball->vel.z * ball->vel.z < 0.2f) {
                        isFlat = FALSE;
                    }
                }
            } while (isFlat);
        }
        if (Float_Abs(ball->vel.x) < 0.2f && Float_Abs(ball->vel.z) < 0.2f) {
            ball->f.x = ball->f.z = 0.0f;
        } else {
            ball->f.x = ball->vel.x * Float_Abs(ball->vel.x) * -AIR_DRAG;
            ball->f.z = ball->vel.z * Float_Abs(ball->vel.z) * -AIR_DRAG;
        }
    }
}

/* Somebody has touched the ball. `isAttackable` when the next one may attack with it (invented name). */
void Hit_SetAttackable(sBall *ball, int isAttackable) {
    Marks_ColorArrow(ball->arrowId, isAttackable);
    if (isAttackable && Hit_HasAttacks()) {
        ball->flags |= BALL_ATTACKABLE;
    } else {
        ball->flags &= ~BALL_ATTACKABLE;
    }
}

/* Are there attacks in this game? Sic: one of the sub games is asked for twice (invented name). */
static int Hit_HasAttacks(void) {
    if (VB_Game_GetSubGame() == SUB_GAME_TUT_PASS || VB_Game_GetSubGame() == SUB_GAME_TUT_SET
        || VB_Game_GetSubGame() == SUB_GAME_TUT_SET) {
        return FALSE;
    }
    return TRUE;
}

/* g_player gets to a ball that the other team attacked with (invented name). */
void Hit_CountPickUp(void) {
    if (g_stats.players[g_player->index ^ PLAYER_TEAM].didAttack
        || g_stats.players[g_player->index ^ (PLAYER_TEAM | PLAYER_PARTNER)].didAttack) {
        if (!(g_game.flags & GAME_REPLAY)) {
            g_stats.players[g_player->index].numPickUps++;
        }
        g_stats.players[g_player->index].didPickUp = TRUE;
    }
}

/* He goes for the first touch (invented name). */
void Hit_GoForFirstTouch(void) {
    Hit_GoForBall();
    g_balls[g_player->ball].onHit[g_player->index] = Hit_HitFirstTouch;
    Hit_CountPickUp();
}

/* He goes for the second touch (invented name). */
void Hit_GoForSecondTouch(void) {
    Hit_GoForBall();
    g_balls[g_player->ball].onHit[g_player->index] = Hit_HitSecondTouch;
}

/* He goes for a ball that he sends over the net (invented name). */
void Hit_GoForReturn(void) {
    Hit_GoForBall();
    g_balls[g_player->ball].onHit[g_player->index] = Hit_HitReturn;
}

/* He waits for the ball. If his run should be over, he is put where it ends (invented name). */
void Hit_Wait(void) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    int timeLeft = pPlyrHit->startHitTime - g_game.nextSetTime;

    Hit_UpdateButton();
    if (timeLeft < 0) {
        pPlyrHit->flags |= HIT_SWING_DUE;
    }
    if (PlayerRun_IsOver(&pPlyrHit->run, g_game.time) || (pPlyrHit->flags & HIT_LAST_CHANCE)) {
        if (timeLeft > 0) {
            if (!(pPlyrHit->flags & HIT_LAST_CHANCE)) {
                Vec2_Copy(&g_player->facing, &pPlyrHit->dirn);
                Vec3_Copy(&g_player->position, &pPlyrHit->target);
            }
        }
    }
}

/* He gives the ball up (invented name). */
void Hit_GiveUp(void) {
    VB_Plyr_AnimSet(g_player, ANIM_STAND_NOBALLMED, 0, 5, TRUE, PLAYER_ANIM_RATE);
    PlayerAnim_FreeClock(&g_player->anim);
    g_player->flags &= ~PLAYER_RUNS_TO_BALL;
    VB_Anim_SubAnimStop(&g_player->anim, g_game.time, 3);
    Hit_Stop();
    Team_ClearPlayer(g_player->index);
}

/* Begins the animation of the hit, so that it touches the ball in time (invented name). */
void Hit_StartSwing(void) {
    int anim = Pick_GetAnim(g_player, g_player->pick);
    f32 framesPerSecond = PLAYER_ANIM_RATE / g_player->timeScale;
    int blendFrames = g_anims[Player_GetSexByIndex(g_player->index)][anim].timeToHit
                      * framesPerSecond * 0.001f - 1.0f;
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    sMat33 rotation;

    pPlyrHit->flags &= ~HIT_SWING_DUE;
    if (blendFrames > 5) {
        blendFrames = 5;
    }
    if (gVBResMgr.anims[g_anims[Player_GetSex(g_player)][anim].index]
        != g_player->anim.layers[0].state.anim) {
        if (!VB_Plyr_AnimSet(g_player, anim, pPlyrHit->firstFrame, blendFrames, FALSE, framesPerSecond)) {
            VB_Plyr_AnimSet(g_player, anim, pPlyrHit->firstFrame, blendFrames, TRUE, framesPerSecond);
        }
    }
    PlayerAnim_FreeClock(&g_player->anim);
    if (!(pPlyrHit->flags & HIT_LAST_CHANCE)) {
        int delta = pPlyrHit->startHitTime - g_player->anim.layers[0].state.startTime;

        if (delta != 0) {
            g_player->anim.layers[0].state.startTime += delta;
            g_player->anim.layers[0].state.endTime += delta;
            g_player->anim.layers[0].state.blendStartTime += delta;
            g_player->anim.layers[0].state.blendEndTime += delta;
        }
    }
    VB_Anim_2DDirnToMat(&pPlyrHit->dirn, &rotation);
    VB_Anim_SetRot(&g_player->anim, &rotation);
}

/* Aims a hit that is not an attack: at the middle of the place for the action, if he can send it so far.
   (invented name) */
static void Hit_Aim(void) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    f32 farthest = Pick_GetLongestSend(g_player->pick) + 1.0f;
    sVec2 way;
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;

    Hit_GetArea(g_player->index, Hit_GetAreaKind(g_player->action) + AREA_OF_CHOICE, 1.0f, 0,
                &minX, &maxX, &minZ, &maxZ);
    aim->target.x = (maxX - minX) * 0.5f + minX;
    aim->target.y = (maxZ - minZ) * 0.5f + minZ;
    way.x = aim->target.x - pPlyrHit->hitPos.x;
    way.y = aim->target.y - pPlyrHit->hitPos.z;
    if (Vec2_GetLength(&way) > farthest) {
        Vec2_NormalizeFast(&way);
        Vec2_ScaleBy(&way, farthest);
        aim->target.x = way.x + pPlyrHit->hitPos.x;
        aim->target.y = way.y + pPlyrHit->hitPos.z;
    }
    if (Float_Abs(aim->target.x) < 1.5f) {
        if (g_player->flags & PLAYER_FAR_SIDE) {
            aim->target.x = -0.5f;
        } else {
            aim->target.x = 0.5f;
        }
    }
}

/* sBall.onHit, of the first touch (invented name). */
static int Hit_HitFirstTouch(int time) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    sBall *ball = &g_balls[gBallCurrentIndex];

    Ball_SetTouched(ball);
    VB_Team_SetNextHitterLocked(g_player->index);
    if (pPlyrHit->flags & HIT_LAST_CHANCE) {
        Hit_SetAttackable(ball, FALSE);
        Ball_SetPlayer(ball, g_player);
        Sound_PlayHit(ball);
        return TRUE;
    }
    pPlyrHit->flags |= HIT_SENT;
    if (g_player->action < ACT_PASS) {
        Hit_SetAttackable(ball, FALSE);
        Hit_Aim();
        Hit_SendHigh(FALSE);
    } else {
        Hit_SetAttackable(ball, g_player->unk21[2] & PLAYER_ACTION_ATTACKABLE);
        Hit_PassToPartner();
    }
    Sound_PlayHit(ball);
    return FALSE;
}

/* sBall.onHit, of the second touch. The same as Hit_HitFirstTouch() (invented name). */
static int Hit_HitSecondTouch(int time) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    sBall *ball = &g_balls[gBallCurrentIndex];

    Ball_SetTouched(ball);
    VB_Team_SetNextHitterLocked(g_player->index);
    if (pPlyrHit->flags & HIT_LAST_CHANCE) {
        Hit_SetAttackable(ball, FALSE);
        Ball_SetPlayer(ball, g_player);
        Sound_PlayHit(ball);
        return TRUE;
    }
    pPlyrHit->flags |= HIT_SENT;
    if (g_player->action < ACT_PASS) {
        Hit_SetAttackable(ball, FALSE);
        Hit_Aim();
        Hit_SendHigh(FALSE);
    } else {
        Hit_SetAttackable(ball, g_player->unk21[2] & PLAYER_ACTION_ATTACKABLE);
        Hit_PassToPartner();
    }
    Sound_PlayHit(ball);
    return FALSE;
}

/* sBall.onHit, of a ball that he sends over the net (invented name). */
static int Hit_HitReturn(int time) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];
    sBall *ball = &g_balls[gBallCurrentIndex];

    Hit_SetAttackable(ball, FALSE);
    Ball_SetTouched(ball);
    VB_Team_SetNextHitterLocked(g_player->index);
    if (pPlyrHit->flags & HIT_LAST_CHANCE) {
        Hit_SetAttackable(ball, FALSE);
        Ball_SetPlayer(ball, g_player);
        Sound_PlayHit(ball);
        return TRUE;
    }
    pPlyrHit->flags |= HIT_SENT;
    Hit_Aim();
    Hit_SendHigh(FALSE);
    Sound_PlayHit(ball);
    return FALSE;
}

/* The player stops whatever he was about to do with the ball (invented name). */
void Hit_Stop(void) {
    g_player->action = ACT_NONE;
    Player_ClearInput(g_player);
    PlayerAnim_FreeClock(&g_player->anim);
}

/*
 * sBall.onHit, of a player who does not expect the ball. It bounces off him, unless he has just touched it.
 * (invented name)
 */
int Hit_HitUnexpected(int time) {
    sBall *ball = &g_balls[gBallCurrentIndex];

    if (gbDistinctHit == 2 || ball->playerLastHitIndex != g_player->index) {
        sVBPlyrHit *pPlyrHit = &gVBPlyrHit[g_player->index];

        ball->lastHit = LAST_HIT_BAD;
        if (Vec3_GetLength(&ball->vel) > 8.0f) {
            if (g_player->action != ACT_NONE) {
                if (g_player->pick->next != NEXT_NONE) {
                    Pick_PlayNext(0, g_player->pick->next);
                }
            } else {
                Pick_PlayNext(0, NEXT_HARD_BALL_AT_HEAD);
            }
        }
        Hit_SetAttackable(ball, FALSE);
        VB_Team_SetNextHitterLocked(g_player->index);
        Ball_SetTouched(ball);
        Ball_SetPlayer(ball, g_player);
        pPlyrHit->flags |= HIT_UNEXPECTED;
        ball->flags2 |= BALL2_SOUND_OF_FORCE;
        PlayerAnim_FreeClock(&g_player->anim);
        return TRUE;
    }
    ball->flags2 |= BALL2_SOUND_OF_FORCE;
    return gbDistinctHit == 1;
}

/*
 * Passes the ball to the other player of the pair, at some place that he can reach. A pass that goes wrong
 * changes target.y, which is not read again: only its x and its time are different in the game.
 * (invented name)
 */
void Hit_PassToPartner(void) {
    sBall *ball = &g_balls[gBallCurrentIndex];
    f32 held = Hit_GetHeld(FALSE);
    f32 longest;
    f32 lack;
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;
    f32 seconds;
    sVec3 before;
    sVec3 after;
    sVec3 change;
    sVec3 target;
    sVec2 way;

    Hit_AddStrength(TRUE);
    Hit_GetArea(g_player->index, AREA_PARTNER, held + 0.2f,
                g_players[g_player->index ^ PLAYER_PARTNER].chosenIdealPosition, &minX, &maxX, &minZ, &maxZ);
    held = Hit_GetHeld(TRUE);
    target.x = Random_GetMatchFloat() * (maxX - minX) + minX;
    target.z = Random_GetMatchFloat() * (maxZ - minZ) + minZ;
    Vec3_Copy(&before, &ball->vel);
    VB_Plyr_TimeToPtRadius(&g_players[g_player->index ^ PLAYER_PARTNER], &target, &seconds, 1.5f);
    if (ball->flags & BALL_ATTACKABLE) {
        ball->lastHit = LAST_HIT_SET;
        if (seconds < 0.4f) {
            seconds = 0.4f;
        }
        if (seconds > 0.8f) {
            seconds = 0.8f;
        }
        seconds += 1.2f;
    } else {
        ball->lastHit = LAST_HIT_PASS;
        if (seconds < 0.4f) {
            seconds = 0.4f;
        }
        if (g_teams[PLAYER_TEAM_INDEX(g_player)].touches == 3) {
            seconds += 0.2f;
        }
        if (seconds > 1.0f) {
            seconds = 1.0f;
        }
        seconds += 0.9f;
    }
    seconds -= held * 0.3f;
    longest = Pick_GetLongestHitTime();
    if (seconds > longest) {
        seconds = longest;
    }
    if (g_game.subGame == SUB_GAME_TUT_SET && Tutorial_IsAdvanced()) {
        seconds += 0.5f;
    }
    way.x = target.x - ball->position.x;
    way.y = target.z - ball->position.z;
    lack = Ai_GetRangeValue(AI_SKILL_STRENGTH) - Ball_GetStrength(ball, g_player);
    if (lack > Player_GetAllowedLack(g_player)) {
        sVec3 velocity;

        Vec3_Copy(&velocity, &ball->vel);
        velocity.y *= 0.2f;
        if (Pick_IsDive(g_player->pick) || Vec3_GetLength(&velocity) > 10.0f) {
            int angle;

            ball->lastHit = LAST_HIT_BAD;
            if (Vec3_GetLength(&velocity) > 18.0f
                && Random_GetMatchFloat() > Player_GetNoReactionChance(g_player)) {
                Pick_PlayNext(0, g_player->pick->next);
            }
            Hit_SetAttackable(ball, FALSE);
            switch (Random_GetMatchRange(0, 9)) {
            case 0:
            case 1:
                angle = Random_GetMatchRange(0, 8192);
                if (Random_GetMatchFloat() > 0.5f) {
                    angle = -angle;
                }
                Vec2_SetMinLength(&way, 2.0f);
                Vec2_Rotate(&way, angle);
                target.x = way.x + ball->position.x;
                target.y = way.y + ball->position.z;
                seconds = (0.6f - lack) * Random_GetMatchFloat() * 0.5f + 1.6f;
                break;
            case 2:
            case 3:
                angle = Random_GetMatchRange(24576, 32768);
                if (Random_GetMatchFloat() > 0.5f) {
                    angle = -angle;
                }
                Vec2_SetMinLength(&way, 2.5f);
                Vec2_Rotate(&way, angle);
                target.x = way.x + ball->position.x;
                target.y = way.y + ball->position.z;
                seconds = (0.6f - lack) * Random_GetMatchFloat() + 1.2f;
                break;
            case 4:
            case 5:
                angle = Random_GetMatchRange(0, 16384);
                if (Random_GetMatchFloat() > 0.5f) {
                    angle = -angle;
                }
                Vec2_NormalizeFast(&way);
                Vec2_ScaleBy(&way, 2.5f);
                Vec2_Rotate(&way, angle);
                target.x = way.x + ball->position.x;
                target.y = way.y + ball->position.z;
                seconds = (0.6f - lack) * Random_GetMatchFloat() + 0.6f;
                break;
            case 6:
            case 7:
                target.x = Random_GetMatchRange(100, 400) * 0.01f;
                target.y = Random_GetMatchRange(100, 400) * 0.01f;
                if (Random_GetMatchFloat() > 0.5f) {
                    target.x = -target.x;
                }
                if (Random_GetMatchFloat() > 0.5f) {
                    target.y = -target.y;
                }
                target.x += ball->position.x;
                target.y += ball->position.z;
                seconds = (0.6f - lack) * Random_GetMatchFloat() + 0.8f;
                break;
            case 8:
            case 9:
                target.y = Random_GetMatchRange(100, 400) * 0.01f;
                if (ball->position.z > 0.0f) {
                    target.y = -target.y;
                }
                target.x = Random_GetMatchRange(0, 150) * 0.01f;
                if (Random_GetMatchFloat() > 0.5f) {
                    target.x = -target.x;
                }
                target.x += ball->position.x;
                seconds = (0.6f - lack) * Random_GetMatchFloat() + 1.0f;
                break;
            }
            if (Float_Abs(target.x) < 0.75f) {
                if (target.x > 0.0f) {
                    target.x = 0.75f;
                } else {
                    target.x = -0.75f;
                }
            }
        }
    }
    if (Float_Abs(target.x) > gOuterCourt.x - 1.5f) {
        target.x *= 0.8f;
    }
    if (Float_Abs(target.z) > gOuterCourt.z - 1.5f) {
        target.z *= 0.8f;
    }
    way.x = target.x - ball->position.x;
    way.y = target.z - ball->position.z;
    if (Vec2_GetLength(&way) < 2.0f) {
        if (way.y < 0.0f) {
            target.z -= 1.0f;
        } else {
            target.z += 1.0f;
        }
    }
    ball->f.y = gFGravity.y;
    Ball_AimStraight(ball, &ball->vel, target.x, 0.0f, target.z, seconds);
    Hit_SlowBall(ball);
    Vec3_Copy(&after, &ball->vel);
    Vec3_NormalizeFast(&before);
    Vec3_NormalizeFast(&after);
    Vec3_Subtract(&change, &before, &after);
    Vec3_NormalizeFast(&change);
    Ball_Roll(ball, &change);
    Vec3_Copy(&ball->prevVel, &ball->vel);
    Ball_SetPlayer(ball, g_player);
    Marks_Hide(MARKS_SERVE);
}

/*
 * Sends the ball high, to the place that he aimed at (see plattack.c). `isFree` when Hit_SlowBall() does not
 * slow a ball that goes well: the attacks ask for it (an invented name). (invented name)
 */
void Hit_SendHigh(int isFree) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    sBall *ball = &g_balls[gBallCurrentIndex];
    int found = FALSE;
    f32 random = Random_GetMatchFloat();
    f32 held = Hit_GetHeld(TRUE);
    f32 limit;
    f32 x;
    f32 z;
    f32 height;
    f32 lack;
    sBall *trial;
    sVec3 before;
    sVec3 after;
    sVec3 change;

    ball->lastHit = LAST_HIT_RETURN;
    Hit_AddStrength(TRUE);
    x = aim->target.x;
    z = aim->target.y;
    Vec3_Copy(&before, &ball->vel);
    limit = 1.0f - Float_Abs(x - ball->position.x) * 0.2f;
    if (held > limit) {
        held = limit;
    }
    height = 3.0f - held;
    Vec3_Copy(&g_balls[MAX_BALLS - 1].prevPos, &ball->prevPos);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].position, &ball->position);
    Vec3_Copy(&g_balls[MAX_BALLS - 1].f, &ball->f);
    trial = &g_balls[MAX_BALLS - 1];
    height -= 0.3f;
    do {
        height += 0.3f;
        trial->playerLastHitIndex = g_player->index;
        VB_Ball_FireToGround(trial, &trial->vel, x, z, height, 0.0f, 0.0f, 1.0f);
        Ball_SetMotion(trial, trial->lastTime, &trial->prevVel, &trial->prevPos);
        if (trial->hitResult < BALL_SAME_SIDE) {
            if (trial->bPerformNetCollision == 0) {
                found = TRUE;
            } else if (random < 0.1f && Ball_GetStrength(ball, g_player) > 0.8f) {
                found = TRUE;
            }
        } else if (trial->bPerformNetCollision != 0 && trial->hitResult == BALL_SAME_SIDE_NET_TOP
                   && g_teams[g_player->index >> 1].touches < 3
                   && Ball_GetStrength(ball, g_player) < 0.4f && random > 0.9f) {
            found = TRUE;
        }
        if (height > 7.0f) {
            height = 3.0f;
            found = TRUE;
        }
    } while (!found);
    lack = Ai_GetRangeValue(AI_SKILL_STRENGTH) - Ball_GetStrength(ball, g_player);
    if (lack > Player_GetAllowedLack(g_player)) {
        sVec3 velocity;

        Vec3_Copy(&velocity, &ball->vel);
        velocity.y *= 0.2f;
        if ((Pick_IsDive(g_player->pick) && Float_Abs(ball->position.x) > 5.0f)
            || Vec3_GetLength(&velocity) > 7.0f) {
            sVec2 way;
            int angle;

            ball->lastHit = LAST_HIT_BAD;
            isFree = FALSE;
            if (Vec3_GetLength(&velocity) > 18.0f
                && Random_GetMatchFloat() > Player_GetNoReactionChance(g_player)) {
                Pick_PlayNext(0, g_player->pick->next);
            }
            switch (Random_GetMatchRange(0, 9)) {
            case 0:
            case 1:
            case 2:
                angle = Random_GetMatchRange(0, 8192);
                if (Random_GetMatchFloat() > 0.5f) {
                    angle = -angle;
                }
                way.x = x - ball->position.x;
                way.y = z - ball->position.z;
                Vec2_SetMinLength(&way, 2.0f);
                Vec2_Rotate(&way, angle);
                x = way.x + ball->position.x;
                z = way.y + ball->position.z;
                height = (0.6f - lack) * Random_GetMatchFloat() * 0.5f + 2.5f;
                break;
            case 3:
            case 4:
            case 5:
                angle = Random_GetMatchRange(8192, 16384);
                if (Random_GetMatchFloat() > 0.5f) {
                    angle = -angle;
                }
                way.x = x - ball->position.x;
                way.y = z - ball->position.z;
                Vec2_Rotate(&way, angle);
                x = way.x + ball->position.x;
                z = way.y + ball->position.z;
                height = (0.5f - lack) * Random_GetMatchFloat() + 2.0f;
                break;
            case 6:
            case 7:
            case 8:
            case 9:
                angle = Random_GetMatchRange(0, 8192);
                if (Random_GetMatchFloat() > 0.5f) {
                    angle = -angle;
                }
                way.x = x - ball->position.x;
                way.y = z - ball->position.z;
                Vec2_Rotate(&way, angle);
                x = way.x + ball->position.x;
                z = way.y + ball->position.z;
                height = (0.5f - lack) * Random_GetMatchFloat() + 1.8f;
                break;
            }
            if (Float_Abs(x) < 0.75f) {
                if (x > 0.0f) {
                    x = 0.75f;
                } else {
                    x = -0.75f;
                }
            }
        }
    }
    if (Float_Abs(x) == 0.5f) {
        ball->f.y = gFGravity.y;
        Ball_AimStraight(ball, &ball->vel, x, 2.6f, z, 1.0f);
    } else {
        VB_Ball_FireToGround(ball, &ball->vel, x, z, height, 0.0f, 0.0f, 1.0f);
    }
    if (!isFree) {
        Hit_SlowBall(ball);
    }
    Vec3_Copy(&after, &ball->vel);
    Vec3_NormalizeFast(&before);
    Vec3_NormalizeFast(&after);
    Vec3_Subtract(&change, &before, &after);
    Vec3_NormalizeFast(&change);
    Ball_Roll(ball, &change);
    Vec3_Copy(&ball->prevVel, &ball->vel);
    Ball_SetPlayer(ball, g_player);
    Marks_Hide(MARKS_SERVE);
}

/* Marks where the players go for a ball. Never called (invented name). */
void Hit_MarkLanding(int index) {
    f32 x = g_balls[index].unk88.x;
    f32 z = g_balls[index].unk88.y;

    Marks_PlaceServe(x, z, 0, 1.5f);
    Marks_SetVectorsTo(x, z);
}

/* The other team has nobody who goes for the ball (invented name). */
void Hit_ClearOtherTeam(void) {
    Team_ClearPlayer(g_player->index ^ PLAYER_TEAM);
}
