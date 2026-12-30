// player.c -- the players on the court: what they do, where they go and how they move
//
// Names are invented unless noted. The name of the unit is invented too.

#include "animevent.h"
#include "ball.h"
#include "body.h"
#include "cheat.h"
#include "common.h"
#include "controls.h"
#include "court.h"
#include "game.h"
#include "head.h"
#include "inp.h"
#include "libc.h"
#include "mem.h"
#include "planim.h"
#include "plattack.h"
#include "player.h"
#include "plpick.h"
#include "plrun.h"
#include "plstate.h"
#include "prim.h"
#include "quat.h"
#include "random.h"
#include "rdr.h"
#include "replay.h"
#include "resdata.h"
#include "subskel.h"
#include "team.h"
#include "vbpart.h"
#include "vec.h"

#define LAST_ANIM           ANIM_ICE_FALL       // a woman who plays it disappears near its end: see
                                                // VB_Plyr_Animate()

#define ANGLE_TURN          65536

#define ASKS_BOTH           (ACTION_CROSS | ACTION_SQUARE)      // a third button, for the game

// What is pressed, for Player_GetNextAction()
enum {
    PRESSED_NONE,
    PRESSED_CROSS,
    PRESSED_SQUARE,
    PRESSED_BOTH = 4
};

static int Player_IsBusy(sPlayer *player);
static int Player_StartAction(sPlayer *player, sVec2 *stick, u32 buttons);
static int Player_GetNextAction(sPlayer *player, sVec2 *stick, u32 *buttons, sPlayerAction *next,
                                sPlayerAction *other);
static void VB_Plyr_Move(sPlayer *player, sVec2 *stick);
static void VB_Plyr_MoveServe(sPlayer *player, sVec2 *stick);
static f32 VB_Plyr_GetSpeed(const sVec2 *stick);
static int VB_Plyr_CanDoNewIdle(sPlayer *player, int frames);
static int VB_Plyr_IsDoingIdleAnim(sPlayer *player);
static int VB_Plyr_IsDoingTurnAnim(sPlayer *player);
static int Player_GetTurn(sPlayer *player);
static int Player_GetTurnTo(sPlayer *player, int look);
static int VB_Plyr_AnimHasFollowUp(sPlayer *player);
static int VB_Plyr_LookAtTarget(sPlayer *player, int anim);
static void VB_Plyr_UpdateHeads(int index, u32 time);
static f32 VB_Plyr_GetLookAtRatio(sPlayer *player);
static void VB_Plyr_InterpDirn2D(f32 damp, sVec2 *direction, sVec2 *goal, u16 speed, u16 maxDelta);
static int VB_Plyr_AngleToTurnAnim(sPlayer *player, f32 side, u16 angle);
static void VB_Plyr_ChangeDirn(sPlayer *player, sVec2 *facing);
static void VB_Plyr_GetDirnChange(sPlayer *player, sVec2 *facing, sVec2 *body);
static void VB_Plyr_HandleIK(sPlayer *player, u32 time);
static void VB_Plyr_KeepIKFeetOnGnd(sPlayer *player, u32 time);
static int VB_Plyr_ResolvePos(sPlayer *player, sVec3 *position, int isCircleOnly);
void VB_Plyr_AnimateSubSkel(u32 time, sPlayer *player, int part);
int  VB_Plyr_CheckShift(sSubSkel *subSkel, const sVec3 *pos, const sMat33 *rot);
void VB_Plyr_ApplyShift(sSubSkel *subSkel, const sVec3 *pos, const sMat33 *rot);
static f32 VB_Plyr_GetSubAnimYPos(sPlayer *player, u32 time);
void VB_Plyr_ChangePos(sPlayer *player, sVec3 *offset);
void Player_ChangeAnimPos(sPlayer *player, sVec3 *offset);
void Player_SetAnimDirn(sPlayer *player, sVec2 *facing);
static void VB_Plyr_NextCol(sPlayer *player);
int  VB_Plyr_ColServeLine(sPlayer *player);
int  VB_Plyr_ColArena(sPlayer *player);
int  VB_Plyr_ColInnerArena(sPlayer *player);
int  VB_Plyr_ColNet(sPlayer *player);
int  VB_Plyr_ColChair(sPlayer *player);
int  VB_Plyr_Col2Plyr(sPlayer *player);

// What each part of a player does by itself, by its number: the hands and the face
static int s_restAnims[SUBSKEL_MAX] = { ANIM_LEFT_HAND_STRAIGHT, ANIM_RIGHT_HAND_STRAIGHT, ANIM_FACE_1 };

// By the number of the player, for those of the near side: the pair of the far side has the first two
sVec3 g_playerStartPositions[MAX_PLAYERS] = {
    { 4.0f, 0.0f, -1.5f }, { 4.0f, 0.0f, 1.5f }, { -4.0f, 0.0f, -1.5f }, { -4.0f, 0.0f, 1.5f }
};
sVec3 g_playerServePositions[MAX_PLAYERS] = {
    { 10.5f, 0.0f, -1.5f }, { 10.5f, 0.0f, 1.5f }, { -10.5f, 0.0f, -1.5f }, { -10.5f, 0.0f, 1.5f }
};
sVec2 g_playerStartFacings[MAX_PLAYERS] = {
    { -1.0f, 0.0f }, { -1.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 0.0f }
};

// The first bones of the sub skeletons that have a fixed number
char g_subSkelNames[SUBSKEL_MAX][32] = { "LeftHand", "RightHand", "Face", "LeftBoob", "RightBoob" };

int gVBFreeSubSklSlot = FIRST_UNNAMED_SUBSKEL;

sPlayer   g_players[MAX_PLAYERS];
f32       gVBPlyrTween[MAX_PLAYERS];
sSkelPose gPlyrAnimOut[MAX_PLAYERS];
sSkelPose gSubSkelAnimOut;

sPlayer *g_player;
sSkills *g_playerSkills;
sSkel   *gpPlyrSkel[2];

// For VB_Plyr_AngleToTurnAnim(). Clockwise: 0 to 3 are of 45 degrees, 4 to 7 of 90, 8 and 9 of 180, 20 and 21
// of 30. Counterclockwise: 10 to 13 are of 45, 14 to 17 of 90, 18 and 19 of 180, 22 and 23 of 30
int g_turnAnims[24] = {
    ANIM_TURN_CW45_ONERIGHT, ANIM_TURN_CW45_ONELEFT, ANIM_TURN_CW45_TWORIGHT, ANIM_TURN_CW45_TWOLEFT,
    ANIM_TURN_CW90_ONERIGHT, ANIM_TURN_CW90_ONELEFT, ANIM_TURN_CW90_TWORIGHT, ANIM_TURN_CW90_TWOLEFT,
    ANIM_TURN_CW180_TWORIGHT, ANIM_TURN_CW180_TWOLEFT,
    ANIM_TURN_CCW45_ONERIGHT, ANIM_TURN_CCW45_ONELEFT, ANIM_TURN_CCW45_TWORIGHT, ANIM_TURN_CCW45_TWOLEFT,
    ANIM_TURN_CCW90_ONERIGHT, ANIM_TURN_CCW90_ONELEFT, ANIM_TURN_CCW90_TWORIGHT, ANIM_TURN_CCW90_TWOLEFT,
    ANIM_TURN_CCW180_TWORIGHT, ANIM_TURN_CCW180_TWOLEFT,
    ANIM_TURN_CW30_ONERIGHT, ANIM_TURN_CW30_ONELEFT,
    ANIM_TURN_CCW30_ONERIGHT, ANIM_TURN_CCW30_ONELEFT
};

/* Puts every player where the rally begins. */
void Players_Place(void) {
    u32 i;
    sVec3 position;
    sVec2 facing;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        Player_GetStartFacing(player, &facing);
        player->movement = g_game.playerMode->getMovement(player);
        if (player->movement <= MOVEMENT_CPU_CTRL_SERVE) {
            Player_GetServePosition(player, &position);
        } else {
            Player_GetStartPosition(player, &position);
        }
        Player_Place(player, ANIM_STAND_NO_BALL, &position, &facing);
    }
    Team_UpdateAll();
}

/* Puts a player somewhere, with an animation, and makes him start anew: no script, no action, nothing in his
   hands, and his ball is the one in play. Of his old flags he keeps only the side, the computer and the hand
   that he hits with, so one who was absent is not any more. Leaves him in g_player. */
void Player_Place(sPlayer *player, int anim, sVec3 *position, sVec2 *facing) {
    sMat33 rotation;

    Vec3_Copy(&player->position, position);
    Vec2_Copy(&player->facing, facing);
    Vec3_Copy(&player->body.circle.pos, &player->position);
    player->flags &= PLAYER_FAR_SIDE | PLAYER_COMPUTER | PLAYER_RIGHT_HANDED;
    VB_Plyr_SignalTeleport(player);
    VB_Plyr_GetMat(player, &rotation);
    VB_Anim_Init(&player->anim, player->skel, &gPlyrAnimOut[player->index]);
    player->anim.flags |= PLANIM_KEEPS_HEIGHT;
    VB_Anim_Construct(&player->anim, &g_anims[Player_GetSex(player)][anim], g_game.time);
    PlayerAnim_FreeClock(&player->anim);
    VB_Anim_SetStartOrientation(&player->anim.layers[0], &player->position, &rotation);
    VB_Plyr_AnimSet(player, anim, 0, 1, TRUE, player->rate);
    PlayerAnim_EndBlend(&player->anim);
    player->action = ACT_NONE;
    Player_ClearInput(player);
    player->setTime = g_game.time;
    player->ball = g_ballInPlay;
    VB_Script_PlyrDoScript(player, NULL);
    gVBPlyrHit[player->index].flags = 0;
    Vec3_Copy(&player->headSpring.pos, &player->position);
    player->headSpring.pos.y = 1.8f;
    Vec3_Copy(&player->headSpring.velocity, &g_vec3Zero);
    player->headSpring.drag = 4.0f;
    player->headSpring.inertia = 10.0f;
    player->netTime = 0;
    VB_Plyr_RemoveAdditionalObject(player);
}

/* How good the character of a player is. */
sSkills *Player_GetSkills(sPlayer *player) {
    return &g_aiTable->skills[player->skillsIndex];
}

/* The height of the root of an animation without its jump: on the straight line from where the jump starts to
   where it ends, `frame` frames after jumpStartFrame. Pick_FindJump() and Pick_FindSpeed() pass a frame
   counted from the start of the animation instead. */
f32 Anim_GetJumpBase(const sAnimEntry *entry, f32 frame) {
    return frame / (entry->jumpEndFrame - entry->jumpStartFrame)
           * (entry->jumpEndPos.y - entry->jumpStartPos.y)
           + entry->jumpStartPos.y;
}

/* Flags that a player, or with NULL all of them, was put somewhere else. (prototype name) */
void VB_Plyr_SignalTeleport(sPlayer *player) {
    if (player) {
        g_game.flags |= GAME_TELEPORTED << player->index;
    } else {
        g_game.flags |= GAME_ALL_TELEPORTED;
    }
}

/* Makes everything ready for a rally. (prototype name) */
void VB_Plyrs_ResetToStartState(void) {
    u8 i;

    Team_ResetTouches(0);
    Team_ResetTouches(1);
    VB_Ball_Init(&g_balls[g_ballInPlay], BALL_RADIUS, g_game.time);
    g_balls[g_ballInPlay].flags |= BALL_FLAGS_RESET;
    Marks_DisableArrows();
    Marks_EnableArrow(0);
    Ball_ClearArrows();
    Ball_SetArrow(&g_balls[g_ballInPlay], 0);
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        player->stanceTime = 0;
        player->ball = g_ballInPlay;
    }
    g_game.playerMode->start();
    Players_Place();
}

/* Gives a controller to each player that is a person. Those who come after the last one share it. A player of
   the computer gets the number that the next person will have, and does not use it up. Nothing calls it. */
void Players_FindPads(void) {
    int pad = 0;
    int i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsComputer(player)) {
            player->padNum = pad;
        } else {
            while (!Inp_IsConnected(pad) && pad < INP_MAX_PADS - 1) {
                pad++;
            }
            player->padNum = pad;
            if (pad < INP_MAX_PADS - 1) {
                pad++;
            }
        }
    }
}

void Player_SetPad(u32 player, u32 padNum) {
    g_players[player].padNum = padNum;
}

/* Sets up the four players. (prototype name) */
void VB_Plyr_Init(void) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            player->rate = PLAYER_ANIM_RATE;
            player->index = i;
            player->stanceTime = Random_GetUnsignedRange(0, 500);
            player->stance = 0;
            player->action = ACT_NONE;
            VB_Anim_Init(&player->anim, player->skel, &gPlyrAnimOut[i]);
            player->anim.flags |= PLANIM_KEEPS_HEIGHT;
            if (TEAM_FROM_PLAYER(i)) {
                player->flags = 0;
            } else {
                player->flags = PLAYER_FAR_SIDE;
            }
            if (player->character->handedness == HANDEDNESS_RIGHT) {
                player->flags |= PLAYER_RIGHT_HANDED;
            }
            VB_Anim_Construct(&player->anim, &g_anims[Player_GetSex(player)][ANIM_STAND_NO_BALL],
                              g_game.time);
            PlayerAnim_EndBlend(&player->anim);
            Vec3_Set(&player->unk4C, 0.0f, 0.0f, 1.0f);
            player->state = PSTATE_MATCH_NONE;
            player->fsm = &g_plMatchFsm;
        }
    }
}

/* Does what a player has to do in this step, with his stick and his buttons. (prototype name) */
void VB_Plyr_Process(int index, sVec2 *stick, int action) {
    sPlayer *player = &g_players[index];

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    if (player->action != ACT_ATTACK_INSTANT) {
        player->flags &= ~PLAYER_CAN_ATTACK_INSTANT;
    }
    if (player->pick == NULL || player->action < ACT_ATTACK_POWER || player->action > ACT_ATTACK_FEINT
        || player->pick->index < ANIM_SPIKE_LH_RIGHTSLOW
        || player->pick->index > ANIM_SPIKE_RH_CENTREJUMPONSPOT) {
        player->flags &= ~PLAYER_CAN_ATTACK;
    }
    if (Player_IsPresent(player)) {
        player->movement = g_game.playerMode->getMovement(player);
        player->unk21[1] = action;
        if (Player_HasScript(player)) {
            Player_UpdateScript(player);
        } else {
            if (player->movement == MOVEMENT_NO_CTRL) {
                stick->x = 0.0f;
                stick->y = 0.0f;
                action = 0;
            }
            if (!Player_StartAction(player, stick, action) && player->movement != MOVEMENT_CPU_CTRL) {
                if (player->movement == MOVEMENT_BOWL) {
                    stick->x = 0.0f;
                    stick->y = 0.0f;
                }
                if (!VB_Plyr_AnimIsBlocking(player)) {
                    player->rate = PLAYER_ANIM_RATE;
                    if (Float_Abs(stick->x) > 0.0f || Float_Abs(stick->y) > 0.0f) {
                        VB_Plyr_Move(player, stick);
                    } else {
                        VB_Plyr_Idle(player, 0);
                        player->runSpeed = 0.0f;
                    }
                }
            }
        }
    }
}

/* Is he busy, so that the buttons mean nothing to him? */
static int Player_IsBusy(sPlayer *player) {
    switch (player->state) {
    case PSTATE_BACK_THEIR_FIRST:
    case PSTATE_BLOCK_THEIR_FIRST:
    case PSTATE_BACK_THEIR_SECOND:
    case PSTATE_BLOCK_THEIR_SECOND:
    case PSTATE_BACK_THEIR_THIRD:
    case PSTATE_BLOCK_THEIR_THIRD:
    case PSTATE_RECEIVE_SERVE:
    case PSTATE_FIRST_PARTNERS:
    case PSTATE_FIRST_AFTER:
    case PSTATE_SECOND_PARTNERS:
    case PSTATE_SECOND_AFTER:
    case PSTATE_THIRD_PARTNERS:
    case PSTATE_THIRD_AFTER:
    case PSTATE_ATTACK_AFTER:
    case PSTATE_FOURTH_PARTNERS:
    case PSTATE_FOURTH_AFTER:
    case PSTATE_GIVE_UP:
    case PSTATE_POINT_OVER:
        return TRUE;
    case PSTATE_FIRST_OPEN:
    case PSTATE_SECOND_OPEN:
        if (g_players[player->index ^ PLAYER_PARTNER].action >= ACT_DIG_OVER
            && g_players[player->index ^ PLAYER_PARTNER].action <= ACT_SET) {
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* Is the player in a state that shows his arrow? Nothing calls it. (prototype name) */
int VB_Plyr_ShouldShowArrow(sPlayer *player) {
    switch (player->state) {
    case PSTATE_FIRST_MINE:
    case PSTATE_FIRST_OPEN:
    case PSTATE_SECOND_MINE:
    case PSTATE_SECOND_OPEN:
    case PSTATE_THIRD_MINE:
    case PSTATE_FOURTH_MINE:
        return TRUE;
    }
    return FALSE;
}

/* Is the player going to attack, or attacking? (prototype name) */
int VB_Plyr_IsSpiking(int player) {
    switch (g_players[player].state) {
    case PSTATE_ATTACK_GO:
    case PSTATE_ATTACK_SWING:
    case PSTATE_ATTACK_HIT:
        return TRUE;

    default:
        return FALSE;
    }
}

void Player_ClearInput(sPlayer *player) {
    player->buttons = 0;
    player->flags |= PLAYER_INPUT_USED;
}

/*
 * Starts what the buttons ask for, if the player has the time for it. Returns whether he is doing something,
 * new or not.
 */
static int Player_StartAction(sPlayer *player, sVec2 *stick, u32 buttons) {
    sPlayerAction next;
    sPlayerAction other;                        // instead of `next`, if he is late for it
    u32 square;
    u32 both;
    sBall *ball = &g_balls[player->ball];
    sPick *pick;

    Vec2_Copy(&player->stick, stick);
    if (Player_IsBusy(player)) {
        Player_ClearInput(player);
        return player->action != ACT_NONE;
    }
    if (player->flags & PLAYER_INPUT_USED) {
        player->flags &= ~PLAYER_INPUT_USED;
        return player->action != ACT_NONE;
    }
    player->flags &= ~PLAYER_INPUT_USED;
    if (player->buttons == 0) {
        player->setTime = g_game.time;
    }
    player->buttons = buttons;
    if (!(ball->flags & BALL_HELD) && g_game.time < ball->launchTime + 20) {
        return player->action != ACT_NONE;
    }
    buttons = player->buttons;
    switch (player->action) {
    case ACT_ATTACK_POWER:
    case ACT_ATTACK_POSITIONAL:
        if ((buttons & ASKS_BOTH) != ASKS_BOTH) {
            break;
        }
    case ACT_NONE:
        square = ACTION_SQUARE;
        if (g_game.subGame != SUB_GAME_NERD_SMASH && g_game.subGame != SUB_GAME_TUT_ATTACK) {
            both = ASKS_BOTH;
            if (Player_GetNextAction(player, stick, &both, &next, &other) && next.action == ACT_ATTACK_INSTANT
                && Pick_Choose(player, ACT_TEST_ATTACK_INSTANT) && g_pickScore >= 0) {
                player->flags |= PLAYER_CAN_ATTACK_INSTANT;
                player->flags |= PLAYER_CAN_ATTACK;
            }
        }
        if (Player_GetNextAction(player, stick, &square, &next, &other)
            && next.action == ACT_ATTACK_POSITIONAL
            && Pick_Choose(player, ACT_TEST_ATTACK_POSITIONAL) && g_pickScore >= 0) {
            player->flags |= PLAYER_CAN_ATTACK;
        }
        if (Player_GetNextAction(player, stick, &buttons, &next, &other)) {
            if (next.action == ACT_ATTACK_FEINT
                && (player->action == ACT_ATTACK_POWER || player->action == ACT_ATTACK_POSITIONAL)) {
                player->action = next.action;
                gVBPlyrHit[g_player->index].action = next.action;
                Aim_Start();
                break;
            }
            pick = Pick_Choose(player, next.action);
            g_numPicks++;
            if (g_pickTime > 300 && Player_IsComputer(player)) {
                pick = NULL;
            } else if (other.action && (pick == NULL || (g_pickScore < 0 && !Player_IsComputer(player)))) {
                next.action = other.action;
                next.flags = other.flags;
                pick = Pick_Choose(player, next.action);
                if (Player_IsComputer(player) && ball->bPerformNetCollision
                    && ball->hit.surface != &gColSurfNet) {
                    pick = NULL;
                }
                g_pickScore = 0;
            }
            if (pick) {
                if (g_pickScore < 0 && Player_IsComputer(player)) {
                    break;
                }
                if (g_anims[Player_GetSex(player)][Pick_GetAnim(player, pick)].flags & ANIM_NET_BLOCK) {
                    if (next.action == ACT_BLOCK_DEEP) {
                        player->jump = g_playerSkills->unk0[6] * 0.7f * g_cheatScale;
                    } else {
                        player->jump = g_playerSkills->unk0[6] * 0.2f * g_cheatScale;
                    }
                } else if (Pick_IsSpike(pick) || Pick_IsPoke(pick)) {
                    if (g_anims[Player_GetSex(player)][Pick_GetAnim(player, pick)].jumpStartFrame != 0) {
                        player->jump =
                            Pick_FindJump(pick, player, Ball_GetStrength(&g_balls[player->ball], player));
                    } else {
                        player->jump = 0.0f;
                    }
                } else {
                    player->jump = 0.0f;
                }
                if (next.action >= ACT_DIG_OVER && next.action <= ACT_SET) {
                    f32 slowest = 20.0f;

                    if (Pick_IsSpike(pick) || Pick_IsPoke(pick)) {
                        slowest = 25.0f;
                    }
                    if (Pick_IsDive(pick)) {
                        slowest = 30.0f;
                    }
                    g_pickBestTimeScale = Pick_FindSpeed(pick, player, slowest);
                }
                if (g_pickTime <= 50 || !Player_IsComputer(player)) {
                    if (g_switches.unkC8
                        && (pick->index == ANIM_SPIKE_LH_CENTREFAST || pick->index == ANIM_SPIKE_LH_CENTRESLOW
                            || pick->index == ANIM_SPIKENEW_LH_CENTRE)) {
                        ball->flags |= BALL_HITS_NOTHING;
                    }
                    player->unk21[0] = buttons;
                    Player_ClearInput(player);
                    if (g_pickScore <= 0) {
                        gVBPlyrHit[player->index].flags |= HIT_LAST_CHANCE;
                    } else {
                        gVBPlyrHit[player->index].flags &= ~HIT_LAST_CHANCE;
                    }
                    player->unk21[2] = next.flags;
                    player->action = next.action;
                    player->pick = pick;
                    player->timeScale = g_pickBestTimeScale;
                    if (!(g_game.flags & GAME_REPLAY)
                        && (next.action == ACT_BLOCK_SHALLOW || next.action == ACT_BLOCK_DEEP)) {
                        g_stats.players[player->index].numBlocks++;
                    }
                }
            }
        }
        break;
    case ACT_SERVE_UNDERARM:
    case ACT_SERVE_SKY:
    case ACT_SERVE_OVERARM:
    case ACT_SERVE_JUMP:
    case ACT_BOWL_MIDDLE:
    case ACT_BOWL_LEFT:
    case ACT_BOWL_RIGHT:
    case ACT_BLOCK_SHALLOW:
    case ACT_BLOCK_DEEP:
    case ACT_DIG_OVER:
    case ACT_VOLLEY_OVER:
    case ACT_ATTACK_INSTANT:
    case ACT_ATTACK_FEINT:
    case ACT_PASS:
    case ACT_SET:
        break;
    }
    return player->action != ACT_NONE;
}

/*
 * What the buttons mean for a player now. `other` is what he may do instead, if he cannot do `next` in time.
 * Returns FALSE if there is nothing to do.
 */
static int Player_GetNextAction(sPlayer *player, sVec2 *stick, u32 *buttons, sPlayerAction *next,
                                sPlayerAction *other) {
    int actions = ACTIONS_NONE;
    u32 pressed;

    if ((*buttons & ASKS_BOTH) == ASKS_BOTH) {
        pressed = PRESSED_BOTH;
    } else {
        pressed = (*buttons & ACTION_CROSS) ? PRESSED_CROSS : PRESSED_NONE;
        if (*buttons & ACTION_SQUARE) {
            pressed = PRESSED_SQUARE;
        }
    }
    switch (player->movement) {
    case MOVEMENT_SERVE:
    case MOVEMENT_BOWL:
    case MOVEMENT_NORMAL:
    case MOVEMENT_CPU_CTRL:
    case MOVEMENT_BLOCK:
        actions = g_game.playerMode->getActionSet(player);
        break;
    case MOVEMENT_CPU_CTRL_SERVE:
    case MOVEMENT_RECEIVE:
        break;
    }
    other->action = ACT_NONE;
    other->flags &= ~PLAYER_ACTION_ATTACKABLE;
    switch (actions) {
    case ACTIONS_NONE:
        break;
    case ACTIONS_BLOCK:
        if (VB_Plyr_AnimIsBlocking(player)) {
            return FALSE;
        }
        if (pressed == PRESSED_CROSS) {
            next->action = ACT_BLOCK_SHALLOW;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_BLOCK_DEEP;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_PASS_OR_SET:
        other->action = ACT_LAST_CHANCE;
        if (g_game.time < player->netTime + 800 && g_teams[player->index / 2].touches == 1
            && !Player_IsComputer(player)) {
            other->action = ACT_LAST_CHANCE_AT_NET;
        }
        if (pressed == PRESSED_BOTH) {
            sBall *ball;

            next->action = ACT_VOLLEY_OVER;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            ball = &g_balls[g_player->ball];
            if (ball->lastHit != LAST_HIT_SERVE
                && (player->state != PSTATE_SECOND_MINE || (ball->flags & BALL_BLOCKED))) {
                next->action = ACT_ATTACK_INSTANT;
            }
            if (player->state == PSTATE_THIRD_MINE || player->state == PSTATE_FOURTH_MINE) {
                next->action = ACT_DIG_OVER;
            }
            return TRUE;
        }
        if (pressed == PRESSED_CROSS) {
            if (g_teams[player->index / 2].touches < 2) {
                next->action = ACT_PASS;
                next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            } else {
                next->action = ACT_SET;
                next->flags |= PLAYER_ACTION_ATTACKABLE;
            }
            return TRUE;
        }
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_SET;
            next->flags |= PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_OVER:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_BOTH) {
            next->action = ACT_VOLLEY_OVER;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        if (pressed == PRESSED_CROSS) {
            next->action = ACT_VOLLEY_OVER;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_VOLLEY_OVER;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_ATTACK:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_BOTH) {
            next->action = ACT_ATTACK_FEINT;
            return TRUE;
        }
        if (pressed == PRESSED_CROSS) {
            next->action = ACT_ATTACK_POWER;
            return TRUE;
        }
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_ATTACK_POSITIONAL;
            return TRUE;
        }
        break;
    case ACTIONS_SERVE: {
        u32 action;

        switch (pressed) {
        case PRESSED_BOTH:
            // Some characters serve with another animation
            if (player->character->id == CHARACTER_ABBY || player->character->id == CHARACTER_JESSICA
                || player->character->id == CHARACTER_LANCE || player->character->id == CHARACTER_PIERRE
                || player->character->id == CHARACTER_ARTEMIS || player->character->id == CHARACTER_ENIGMA) {
                action = ACT_SERVE_SKY;
            } else {
                action = ACT_SERVE_UNDERARM;
            }
            break;
        case PRESSED_CROSS:
            action = ACT_SERVE_OVERARM;
            break;
        case PRESSED_SQUARE:
            action = ACT_SERVE_JUMP;
            break;
        default:
            return FALSE;
        }
        if (VB_Plyr_AnimSetTest(player, Pick_GetAnim(player, Pick_Choose(player, action)), 0, 5, FALSE)) {
            next->action = action;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    }
    case ACTIONS_SERVE_UNDERARM:
        if (pressed == PRESSED_BOTH) {
            u32 action;

            if (player->character->id == CHARACTER_ABBY || player->character->id == CHARACTER_JESSICA
                || player->character->id == CHARACTER_LANCE || player->character->id == CHARACTER_PIERRE
                || player->character->id == CHARACTER_ARTEMIS || player->character->id == CHARACTER_ENIGMA) {
                action = ACT_SERVE_SKY;
            } else {
                action = ACT_SERVE_UNDERARM;
            }
            if (VB_Plyr_AnimSetTest(player, Pick_GetAnim(player, Pick_Choose(player, action)), 0, 5, FALSE)) {
                next->action = action;
                next->flags &= ~PLAYER_ACTION_ATTACKABLE;
                return TRUE;
            }
            return FALSE;
        }
        break;
    case ACTIONS_SERVE_OVERARM:
        if (pressed == PRESSED_CROSS) {
            u32 action = ACT_SERVE_OVERARM;

            if (VB_Plyr_AnimSetTest(player, Pick_GetAnim(player, Pick_Choose(player, action)), 0, 5, FALSE)) {
                next->action = action;
                next->flags &= ~PLAYER_ACTION_ATTACKABLE;
                return TRUE;
            }
            return FALSE;
        }
        break;
    case ACTIONS_SERVE_JUMP:
        if (pressed == PRESSED_SQUARE) {
            u32 action = ACT_SERVE_JUMP;

            if (VB_Plyr_AnimSetTest(player, Pick_GetAnim(player, Pick_Choose(player, action)), 0, 5, FALSE)) {
                next->action = action;
                next->flags &= ~PLAYER_ACTION_ATTACKABLE;
                return TRUE;
            }
            return FALSE;
        }
        break;
    case ACTIONS_PASS:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_CROSS) {
            next->action = ACT_PASS;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_SET:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_SET;
            next->flags |= PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_ATTACK_POWER:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_CROSS) {
            next->action = ACT_ATTACK_POWER;
            return TRUE;
        }
        break;
    case ACTIONS_ATTACK_POSITIONAL:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_ATTACK_POSITIONAL;
            return TRUE;
        }
        break;
    case ACTIONS_ATTACK_FEINT:
        other->action = ACT_LAST_CHANCE;
        if (pressed == PRESSED_BOTH) {
            next->action = ACT_ATTACK_FEINT;
            return TRUE;
        }
        break;
    case ACTIONS_BLOCK_SHALLOW:
        if (pressed == PRESSED_CROSS) {
            next->action = ACT_BLOCK_SHALLOW;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_BLOCK_DEEP:
        if (pressed == PRESSED_SQUARE) {
            next->action = ACT_BLOCK_DEEP;
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        break;
    case ACTIONS_BOWL:
        if (pressed == PRESSED_NONE) {
            if (g_bowlThrow.yaw <= ANGLE_TURN / 6) {
                next->action = ACT_BOWL_LEFT;
            } else if (g_bowlThrow.yaw <= ANGLE_TURN / 3) {
                next->action = ACT_BOWL_MIDDLE;
            } else {
                next->action = ACT_BOWL_RIGHT;
            }
            next->flags &= ~PLAYER_ACTION_ATTACKABLE;
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* Does he look at the ball itself? If not, he looks at the place where it comes down: that is while it goes
   over to the other team, until their first touch. It asks about g_player, whoever is given. (prototype
   name) */
int VB_Plyr_FaceBall(sPlayer *player) {
    return g_teams[PLAYER_OTHER_TEAM_INDEX(g_player)].touches != 1;
}

/* Is it his partner who plays the ball now? Nothing calls it. (prototype name) */
int VB_Plyr_FaceForward(sPlayer *player) {
    switch (player->state) {
    case PSTATE_FIRST_PARTNERS:
    case PSTATE_SECOND_PARTNERS:
    case PSTATE_THIRD_PARTNERS:
    case PSTATE_FOURTH_PARTNERS:
        return TRUE;
    }
    return FALSE;
}

/* Is the player in a state that does not turn? (prototype name) */
int VB_Plyr_TurnAnimsDisabled(sPlayer *player) {
    switch (player->state) {
    case PSTATE_FIRST_MINE:
    case PSTATE_FIRST_GO:
    case PSTATE_FIRST_SWING:
    case PSTATE_SECOND_MINE:
    case PSTATE_SECOND_GO:
    case PSTATE_SECOND_SWING:
    case PSTATE_THIRD_MINE:
    case PSTATE_THIRD_GO:
    case PSTATE_THIRD_SWING:
    case PSTATE_ATTACK_GO:
    case PSTATE_ATTACK_SWING:
    case PSTATE_FOURTH_MINE:
    case PSTATE_FOURTH_GO:
    case PSTATE_FOURTH_SWING:
        return TRUE;
    }
    return FALSE;
}

/* Does he look at the umpire, with his body when he stands and with his head? VB_Plyr_Move() asks it too, but
   he does not move in this state (MOVEMENT_NO_CTRL). */
int Player_FaceUmpire(sPlayer *player) {
    return player->state == PSTATE_FACE_UMPIRE;
}

/* Does he look at the net while he moves? (prototype name) */
int VB_Plyr_FaceNet(sPlayer *player) {
    switch (player->state) {
    case PSTATE_SECOND_MINE:
    case PSTATE_SECOND_GO:
    case PSTATE_SECOND_SWING:
    case PSTATE_SECOND_HIT:
    case PSTATE_SECOND_MISSED:
        return g_balls[player->ball].flags & BALL_ATTACKABLE;
    case PSTATE_THIRD_MINE:
    case PSTATE_THIRD_GO:
    case PSTATE_THIRD_SWING:
    case PSTATE_THIRD_HIT:
    case PSTATE_THIRD_MISSED:
    case PSTATE_FOURTH_MINE:
    case PSTATE_FOURTH_GO:
    case PSTATE_FOURTH_SWING:
    case PSTATE_FOURTH_HIT:
        return Float_Abs(g_balls[player->ball].unk88.x) < 3.5f;
    case PSTATE_SECOND_PARTNERS:
    case PSTATE_ATTACK_GO:
    case PSTATE_ATTACK_SWING:
    case PSTATE_ATTACK_HIT:
    case PSTATE_COVER:
    case PSTATE_NERD_SMASH_THIRD_MINE:
    case PSTATE_NERD_SMASH_THIRD_PARTNERS:
    case PSTATE_NERD_SMASH_THIRD_GO:
    case PSTATE_NERD_SMASH_THIRD_SWING:
    case PSTATE_NERD_SMASH_THIRD_HIT:
    case PSTATE_NERD_SMASH_THIRD_AFTER:
    case PSTATE_NERD_SMASH_THIRD_MISSED:
    case PSTATE_NERD_SMASH_ATTACK_GO:
    case PSTATE_NERD_SMASH_ATTACK_SWING:
    case PSTATE_NERD_SMASH_ATTACK_HIT:
    case PSTATE_NERD_SMASH_ATTACK_AFTER:
        return TRUE;
    }
    return FALSE;
}

/* Moves a player as his stick says. (prototype name) */
static void VB_Plyr_Move(sPlayer *player, sVec2 *stick) {
    switch (player->movement) {
    case MOVEMENT_SERVE:
        VB_Plyr_MoveServe(player, stick);
        break;
    case MOVEMENT_RECEIVE:
        VB_Plyr_MoveNormal(player, stick, LOOK_AT_NET, FALSE);
        break;
    case MOVEMENT_BLOCK:
        VB_Plyr_MoveNormal(player, stick, LOOK_AT_NET, FALSE);
        break;
    case MOVEMENT_NORMAL:
        if (VB_Plyr_FaceNet(player)) {
            VB_Plyr_MoveNormal(player, stick, LOOK_AT_NET, FALSE);
        } else if (Player_FaceUmpire(player)) {
            VB_Plyr_MoveNormal(player, stick, LOOK_AHEAD, FALSE);
        } else if (VB_Plyr_FaceBall(player)) {
            VB_Plyr_MoveNormal(player, stick, LOOK_AT_BALL, FALSE);
        } else {
            VB_Plyr_MoveNormal(player, stick, LOOK_WHERE_BALL_GOES, FALSE);
        }
        break;
    }
}

/* The animation to run with, for the angle between where he looks and where he goes, and to which side.
   (prototype name) */
int VB_Plyr_FindDirectionAnim(f32 side, u16 angle) {
    if (angle < Angle_FromDegrees(22)) {
        return ANIM_RUN_FORWARD;
    } else if (angle > Angle_FromDegrees(158)) {
        return ANIM_RUN_BACK;
    } else if (angle < Angle_FromDegrees(67)) {
        if (side < 0.0f) {
            return ANIM_RUN_FORWARDRIGHT;
        } else {
            return ANIM_RUN_FORWARDLEFT;
        }
    } else if (angle < Angle_FromDegrees(112)) {
        if (side < 0.0f) {
            return ANIM_RUN_RIGHT;
        } else {
            return ANIM_RUN_LEFT;
        }
    } else {
        if (side < 0.0f) {
            return ANIM_RUN_BACKRIGHT;
        } else {
            return ANIM_RUN_BACKLEFT;
        }
    }
}

/* The animation to take short steps with, for the angle between where he looks and where he goes, and to
   which side. (prototype name) */
static int VB_Plyr_FindCardinalDirectionAnim(f32 side, u16 angle) {
    if (angle < Angle_FromDegrees(45)) {
        return ANIM_SHORTSHUFFLE_FORWARD;
    } else if (angle > Angle_FromDegrees(135)) {
        return ANIM_SHORTSHUFFLE_BACK;
    } else {
        if (side < 0.0f) {
            return ANIM_SHORTSHUFFLE_RIGHT;
        } else {
            return ANIM_SHORTSHUFFLE_LEFT;
        }
    }
}

#define PLAYER_IS_BLOCKING(player) \
    (g_game.playerMode->getActionSet(player) == ACTIONS_BLOCK \
     || g_game.playerMode->getActionSet(player) == ACTIONS_BLOCK_SHALLOW \
     || g_game.playerMode->getActionSet(player) == ACTIONS_BLOCK_DEEP)

/* Moves a player at some speed, with the animation that it needs. With `alwaysWalks` that is
   ANIM_WALK_FORWARD, however fast he goes and whichever way; when he hardly moves he idles all the same.
   (prototype name) */
void VB_Plyr_MoveNormal(sPlayer *player, sVec2 *velocity, int look, int alwaysWalks) {
    sVec2 facing;
    sVec2 from;
    sVec2 target;
    sVec2 moved;
    sVec2 step;
    sVec3 position;
    sVec2 body;
    f32 height;
    f32 speed = VB_Plyr_GetSpeed(velocity);
    int hasMoved;

    from.x = player->position.x;
    from.y = player->position.z;
    player->rate = PLAYER_ANIM_RATE;
    switch (look) {
    case LOOK_WHERE_BALL_GOES:
        target.x = g_balls[player->ball].unk88.x;
        target.y = g_balls[player->ball].unk88.y;
        Vec2_Subtract(&facing, &target, &from);
        break;
    case LOOK_AT_BALL:
        Ball_GetPositionAt(&g_balls[player->ball], (int)(g_game.nextSetTime + 100), &target.x, &height,
                           &target.y);
        Vec2_Subtract(&facing, &target, &from);
        break;
    case LOOK_AHEAD:
        Vec2_Copy(&facing, velocity);
        break;
    case LOOK_AT_NET:
        Vec2_Set(&facing, VB_Plyr_GetNetDirn(player), 0.0f);
        break;
    case LOOK_AT_UMPIRE:
        facing.x = gUmpire.pose.pos[0].x - from.x;
        facing.y = gUmpire.pose.pos[0].z - from.y;
        break;
    case LOOK_AT_PARTNER:
        facing.x = g_players[player->index ^ PLAYER_PARTNER].position.x - from.x;
        facing.y = g_players[player->index ^ PLAYER_PARTNER].position.z - from.y;
        break;
    case LOOK_NOWHERE:
        Vec2_Copy(&facing, &player->facing);
        break;
    }
    if (facing.x != 0.0f || facing.y != 0.0f) {
        Vec2_NormalizeFast(&facing);
    } else {
        Vec2_Copy(&facing, &player->facing);
    }
    VB_Plyr_GetDirnChange(player, &facing, &body);
    Vec2_NormalizeFast(velocity);
    Vec2_Copy(&step, velocity);
    Vec2_NormalizeFast(&step);
    Vec2_ScaleBy(&step, speed);
    Vec2_ScaleBy(&step, (int)g_game.timeInc * 0.001f);
    Vec2_Scale(&step, velocity, Vec2_GetLength(&step));
    PlayerAnim_ClearFlag02(&player->anim);
    Vec3_Copy(&position, &player->body.circle.pos);
    moved.x = -position.x;
    moved.y = -position.z;
    position.x += step.x;
    position.z += step.y;
    hasMoved = VB_Plyr_ResolvePos(player, &position, TRUE);
    moved.x += player->body.circle.pos.x;
    moved.y += player->body.circle.pos.z;
    if (g_game.timeInc) {
        f32 length = Vec2_GetLength(&moved);
        f32 actual = length / ((int)g_game.timeInc * 0.001f);     // he may run into something
        f32 slowest;
        f32 side;
        int isSlow = FALSE;
        int anim;
        u16 angle;

        Vec2_NormalizeFast(&moved);
        angle = Angle_FromCosine(Vec2_Dot(&body, &moved));
        side = Vec2_Cross(&moved, &body);
        if (actual <= 2.7f) {
            isSlow = TRUE;
        }
        anim = VB_Plyr_FindDirectionAnim(side, angle);
        if (PLAYER_IS_BLOCKING(player)) {
            anim += ANIM_RUNBLOCK_BACK - ANIM_RUN_BACK;
            if (anim == ANIM_RUNBLOCK_LEFT || anim == ANIM_RUNBLOCK_RIGHT) {
                isSlow = TRUE;
            }
        }
        slowest = actual;
        if (isSlow) {
            // the same steps go from ANIM_RUNBLOCK_... to ANIM_SHUFFLEBLOCK_...
            anim += ANIM_SHUFFLE_BACK - ANIM_RUN_BACK;
        }
        if (player->runSpeed < slowest) {
            slowest = player->runSpeed;
        }
        player->runSpeed = actual;
        if (slowest < 0.3f) {
            VB_Plyr_Idle(player, 1);
            return;
        }
        if (slowest < 1.5f) {
            anim = VB_Plyr_FindCardinalDirectionAnim(side, angle);
            if (PLAYER_IS_BLOCKING(player)) {
                anim += ANIM_SHORTSHUFFLEBLOCK_BACK - ANIM_SHORTSHUFFLE_BACK;
            }
        }
        VB_Plyr_AnimSet(player, alwaysWalks ? ANIM_WALK_FORWARD : anim, 0, 5, FALSE, PLAYER_ANIM_RATE);
    }
    VB_Plyr_ChangeDirn(player, &facing);
    if (hasMoved) {
        VB_Plyr_SetPos(player, &player->body.circle.pos);
    }
}

/* Moves the one who serves: to the sides only. (prototype name) */
static void VB_Plyr_MoveServe(sPlayer *player, sVec2 *stick) {
    sVec2 facing;
    sVec2 step;
    sVec3 position;
    u16 angle;
    int anim;

    VB_Plyr_GetSpeed(stick);                    // sic
    Vec2_Set(&facing, VB_Plyr_GetNetDirn(player), 0.0f);
    Vec2_NormalizeFast(stick);
    angle = Angle_FromCosine(Vec2_Dot(&facing, stick));
    if (angle < Angle_FromDegrees(135) && angle > Angle_FromDegrees(45)) {
        anim = ANIM_SIDESTEP_LEFT;
        PlayerAnim_ClearFlag02(&player->anim);
        if (Vec2_Cross(stick, &facing) < 0.0f) {
            anim = ANIM_SIDESTEP_RIGHT;
        }
        Vec2_Copy(&player->facing, &facing);
        VB_Plyr_AnimSet(player, anim, 0, 5, FALSE, PLAYER_ANIM_RATE);
        VB_Anim_GetVelocityXZ(&g_anims[Player_GetSex(player)][anim], &step);
        Vec2_ScaleBy(&step, (int)g_game.timeInc * 0.001f);
        Vec2_Scale(&step, stick, Vec2_GetLength(&step));
        Vec3_Copy(&position, &player->body.circle.pos);
        position.x += step.x;
        position.z += step.y;
        if (VB_Plyr_ResolvePos(player, &position, TRUE)) {
            VB_Plyr_SetPos(player, &player->body.circle.pos);
        }
        VB_Plyr_SetDirn(player, &player->facing);
    } else {
        VB_Plyr_Idle(player, 0);
        player->runSpeed = 0.0f;
    }
}

// What the worst and the best do, and where the character is between them
#define PLAYER_SKILL(player, index) \
    (g_aiTable->u.first.unkC[index][WORST] * (1.0f - Player_GetSkills(player)->unk0[index]) \
     + g_aiTable->u.first.unkC[index][BEST] * Player_GetSkills(player)->unk0[index])

/* How fast he runs, in metres per second. */
f32 Player_GetRunSpeed(sPlayer *player) {
    return PLAYER_SKILL(player, 0);
}

/* How fast he plays the animations that follow a touch or a block: a factor for their frames per second. */
f32 Player_GetReactionSpeed(sPlayer *player) {
    return PLAYER_SKILL(player, 1);
}

/* How much strength a touch of his may lack before the ball can go wrong. Below 0 for the worst. */
f32 Player_GetAllowedLack(sPlayer *player) {
    return PLAYER_SKILL(player, 2);
}

/* What his skill adds to the strength of the ball that he blocks. Below 0 for the worst. */
f32 Player_GetBlockBonus(sPlayer *player) {
    return PLAYER_SKILL(player, 3);
}

/* The chance that a hard ball does not make him play the animation of a reaction. 0 for the worst. */
f32 Player_GetNoReactionChance(sPlayer *player) {
    return PLAYER_SKILL(player, 4);
}

#define STICK_RUN           110.0f              // of 127: he walks with the stick less far from its center
#define WALK_SPEED          2.5f                // metres per second

/* How fast g_player goes with the stick there. (prototype name) */
static f32 VB_Plyr_GetSpeed(const sVec2 *stick) {
    if (Vec2_GetLength(stick) > STICK_RUN) {
        return Player_GetRunSpeed(g_player);
    }
    return WALK_SPEED;
}

/* Enter handler of PSTATE_BACK_THEIR_FIRST: brings both teams up to date (invented name). */
void Player_UpdateTeams(void) {
    Team_UpdateAll();
}

// Those that begin where the one before them ended
#define FIRST_SCENE_ANIM    ANIM_ARGUMENT11WEAK1_A
#define LAST_SCENE_ANIM     ANIM_CONTACTCLAPONEACROSSLOW_C
#define FIRST_PAIRED_ANIM   ANIM_PAIRED_ARGUMENT11WEAK1

/* Changes the animation of a player, as VB_Plyr_AnimSet() does, but turned to `angle` and not to where he
   faces. */
int Player_SetAnimAtAngle(sPlayer *player, int anim, int firstFrame, int blendFrames, u8 isForced, u16 angle,
                          f32 framesPerSecond) {
    sAnimEntry *entry = &g_anims[Player_GetSex(player)][anim];
    sVec2 facing;
    sMat33 rotation;
    int isChanged;

    Vec2_SetDirection(&facing, angle);
    VB_Anim_2DDirnToMat(&facing, &rotation);
    if (anim >= FIRST_SCENE_ANIM && anim <= LAST_SCENE_ANIM) {
        sAnim *data = entry->data;

        Vec3_Copy(&data->frames[0].rootPos, &g_vec3Zero);
    }
    isChanged = VB_Anim_Set(&player->anim, entry, g_game.nextSetTime, firstFrame, blendFrames,
                            &player->position, &rotation, isForced, framesPerSecond);
    if (isChanged) {
        PlayerAnim_FreeClock(&player->anim);
    }
    return isChanged;
}

/* Makes g_player take another stance the next time he stands still (invented name). A handler of
 * PSTATE_PARTNER_SERVES and PSTATE_RECEIVE_SERVE; the serve and the throw call it too. */
void Player_ChangeStance(void) {
    g_player->stanceTime = 601;
}

/* Enter handler of PSTATE_RECEIVE_SERVE: g_player keeps his stance a full while (invented name). */
void Player_RestartStance(void) {
    g_player->stanceTime = 0;
}

/* What a player does when he stands still. `isStopping` is for one who was running. (prototype name) */
void VB_Plyr_Idle(sPlayer *player, int isStopping) {
    u32 blockStance = 20;
    int choice;                                 // a turn, and then the way to stand
    int frames;
    int anim;

    if (isStopping) {
        blockStance = 40;
    }
    choice = Player_GetTurn(player);
    if (choice != NO_PLAYER_ANIM) {
        VB_Plyr_AnimSet(player, choice, 0, 5, FALSE, PLAYER_ANIM_RATE);
        return;
    }
    switch (player->state) {
    case PSTATE_SERVE_CHOOSE:
    case PSTATE_TUT_SERVE_CHOOSE:
    case PSTATE_TUT_SERVE_IDLE_WITH_BALL:
    case PSTATE_TUT_MOVE_SERVE_CHOOSE:
    case PSTATE_TUT_MOVE_IDLE_WITH_BALL:
    case PSTATE_BOWLS_POS:
    case PSTATE_BOWLS_POS_PRIM_DOWN:
    case PSTATE_BOWLS_AIM:
    case PSTATE_BOWLS_AIM_PRIM_DOWN:
    case PSTATE_BOWLS_POWER:
    case PSTATE_BOWLS_POWER_PRIM_DOWN:
    case PSTATE_BOWLS_IDLE_WITH_BALL:
        frames = 6;
        break;
    default:
        frames = 6;                             // sic
        break;
    }
    if (VB_Plyr_CanDoNewIdle(player, frames)) {
        u32 first;
        u32 last;

        switch (player->state) {
        case PSTATE_RECEIVE_SERVE:
        case PSTATE_POINT_OVER:
            first = 0;
            last = 4;
            if (isStopping) {                   // there is an animation for the end of a run
                if (player->stance != 30) {
                    player->stanceTime = 601;
                }
                first = last = 30;
            }
            break;
        case PSTATE_SERVE_CHOOSE:
        case PSTATE_TUT_SERVE_CHOOSE:
        case PSTATE_TUT_SERVE_IDLE_WITH_BALL:
        case PSTATE_TUT_MOVE_SERVE_CHOOSE:
        case PSTATE_TUT_MOVE_IDLE_WITH_BALL:
        case PSTATE_BOWLS_POS:
        case PSTATE_BOWLS_POS_PRIM_DOWN:
        case PSTATE_BOWLS_AIM:
        case PSTATE_BOWLS_AIM_PRIM_DOWN:
        case PSTATE_BOWLS_POWER:
        case PSTATE_BOWLS_POWER_PRIM_DOWN:
        case PSTATE_BOWLS_IDLE_WITH_BALL:
            first = 10;
            last = 11;
            break;
        case PSTATE_PARTNER_SERVES:
            first = 0;
            last = 4;
            if (isStopping) {
                if (player->stance != 30) {
                    player->stanceTime = 601;
                }
                first = last = 30;
            }
            break;
        default:
            first = 0;
            last = 1;
            if (isStopping) {
                if (player->stance != 30) {
                    player->stanceTime = 601;
                }
                first = last = 30;
            }
            break;
        }
        if (!isStopping && player->stance == 30) {
            player->stanceTime = 601;
        }
        if (PLAYER_IS_BLOCKING(player)) {
            first = blockStance;
            last = first;
            if (player->stance != first) {
                player->stanceTime = 601;
            }
        } else if (player->stance == 20 || player->stance == 40) {
            player->stanceTime = 601;
        }
        if (player->stanceTime > 600
            || (!AnimEntry_Loops(player->anim.layers[0].anim)
                && (VB_Plyr_IsDoingIdleAnim(player) || VB_Plyr_IsDoingTurnAnim(player)))) {
            if (first < last) {
                do {
                    choice = Random_GetMatchRange(first, last);
                } while (choice == g_players[player->index ^ PLAYER_PARTNER].stance);
            } else {
                choice = first;
            }
            if (VB_Plyr_IsDoingTurnAnim(player)) {
                choice = first;
            }
            player->stanceTime = 0;
            player->stance = choice;
        }
        switch (player->stance) {
        case 0:
            anim = ANIM_STAND_NO_BALL;
            break;
        case 2:
            anim = ANIM_IDLE_BRUSHMIDRIFF;
            break;
        case 3:
            anim = ANIM_IDLE_SMOOTHSANDRIGHT;
            break;
        case 10:
            anim = ANIM_STAND_BALLCENTRE;
            break;
        case 11:
            anim = ANIM_IDLE_BANGBALL;
            break;
        case 20:
            anim = ANIM_IDLE_BLOCK1;
            break;
        case 30:
            anim = ANIM_IDLE_STILL;
            break;
        case 40:
            anim = ANIM_IDLE_STILLBLOCK;
            break;
        default:
            anim = ANIM_IDLE_HANDSONKNEES;
            break;
        }
        if (anim == ANIM_IDLE_HANDSONKNEES) {
            if (player->state >= PSTATE_FIRST_MINE && player->state <= PSTATE_ATTACK_AFTER) {
                player->stance = 0;
                player->stanceTime = 590;
                anim = ANIM_STAND_NO_BALL;
            }
            switch (player->state) {
            case PSTATE_NET_THEIR_FIRST:
            case PSTATE_BLOCK_THEIR_FIRST:
            case PSTATE_NET_THEIR_SECOND:
            case PSTATE_BLOCK_THEIR_SECOND:
            case PSTATE_NET_THEIR_THIRD:
            case PSTATE_BACK_THEIR_THIRD:
            case PSTATE_BLOCK_THEIR_THIRD:
                player->stance = 0;
                player->stanceTime = 590;
                anim = ANIM_STAND_NO_BALL;
                break;
            }
        }
        if (g_game.subGame == SUB_GAME_BEACH_BOWLS) {
            Player_SetAnimAtAngle(player, anim, 0, 5, FALSE, ANGLE_COS, PLAYER_ANIM_RATE);
        } else {
            VB_Plyr_AnimSet(player, anim, 0, 5, FALSE, PLAYER_ANIM_RATE);
        }
        player->stanceTime++;
    }
}

/* Can he begin another animation? Not while he turns, nor in the last frames of one. (prototype name) */
static int VB_Plyr_CanDoNewIdle(sPlayer *player, int frames) {
    if (!VB_Plyr_IsDoingIdleAnim(player) && !VB_Plyr_IsDoingTurnAnim(player)) {
        return TRUE;
    }
    if (AnimEntry_Loops(player->anim.layers[0].anim)) {
        sVec3 forward;
        sVec3 looking;
        sVec3 facing;

        Vec3_Set(&forward, 0.0f, 0.0f, -1.0f);
        Vec3_Set(&facing, player->facing.x, 0.0f, player->facing.y);
        Vec3_MulMat(&looking, &forward, &player->anim.layers[0].rotation);
        if (Vec3_Dot(&facing, &looking) < 0.99756f) {               // 4 degrees
            return FALSE;
        }
    } else {
        return Anim_IsEnding(&player->anim, g_game.time, frames);
    }
    return TRUE;
}

/* Does he stand, waiting? (prototype name) */
static int VB_Plyr_IsDoingIdleAnim(sPlayer *player) {
    switch (VB_Anim_Get(&player->anim)) {
    case ANIM_IDLE_HANDSONKNEES:
    case ANIM_IDLE_BRUSHMIDRIFF:
    case ANIM_IDLE_SMOOTHSANDRIGHT:
    case ANIM_IDLE_BANGBALL:
    case ANIM_IDLE_BLOCK1:
    case ANIM_IDLE_STILL:
    case ANIM_IDLE_STILLBLOCK:
    case ANIM_STAND_BALLCENTRE:
    case ANIM_STAND_NOBALLMED:
    case ANIM_STAND_NO_BALL:
        return TRUE;

    default:
        return FALSE;
    }
}

/* Does he turn where he is? (prototype name) */
static int VB_Plyr_IsDoingTurnAnim(sPlayer *player) {
    switch (VB_Anim_Get(&player->anim)) {
    case ANIM_TURN_CW180_TWORIGHT:
    case ANIM_TURN_CW180_TWOLEFT:
    case ANIM_TURN_CW45_ONERIGHT:
    case ANIM_TURN_CW45_ONELEFT:
    case ANIM_TURN_CW45_TWORIGHT:
    case ANIM_TURN_CW45_TWOLEFT:
    case ANIM_TURN_CW90_ONERIGHT:
    case ANIM_TURN_CW90_ONELEFT:
    case ANIM_TURN_CW90_TWORIGHT:
    case ANIM_TURN_CW90_TWOLEFT:
    case ANIM_TURN_CW30_ONERIGHT:
    case ANIM_TURN_CW30_ONELEFT:
    case ANIM_TURN_CCW180_TWORIGHT:
    case ANIM_TURN_CCW180_TWOLEFT:
    case ANIM_TURN_CCW45_ONERIGHT:
    case ANIM_TURN_CCW45_ONELEFT:
    case ANIM_TURN_CCW45_TWORIGHT:
    case ANIM_TURN_CCW45_TWOLEFT:
    case ANIM_TURN_CCW90_ONERIGHT:
    case ANIM_TURN_CCW90_ONELEFT:
    case ANIM_TURN_CCW90_TWORIGHT:
    case ANIM_TURN_CCW90_TWOLEFT:
    case ANIM_TURN_CCW30_ONERIGHT:
    case ANIM_TURN_CCW30_ONELEFT:
        return TRUE;

    default:
        return FALSE;
    }
}

/* The animation to turn to what he should look at, or NO_PLAYER_ANIM. */
static int Player_GetTurn(sPlayer *player) {
    int anim = NO_PLAYER_ANIM;

    if (VB_Plyr_IsDoingTurnAnim(player) || player->state == PSTATE_POINT_OVER
        || player->state == PSTATE_STAND) {
        return NO_PLAYER_ANIM;
    }
    switch (player->movement) {
    case MOVEMENT_SERVE:
    case MOVEMENT_BOWL:
    case MOVEMENT_CPU_CTRL_SERVE:
    case MOVEMENT_RECEIVE:
    case MOVEMENT_CPU_CTRL:
        break;
    case MOVEMENT_BLOCK:
        anim = Player_GetTurnTo(player, LOOK_AT_NET);
        break;
    case MOVEMENT_NORMAL:
    case MOVEMENT_NO_CTRL:
        if (VB_Plyr_TurnAnimsDisabled(player)) {
            anim = Player_GetTurnTo(player, LOOK_NOWHERE);
        } else if (VB_Plyr_FaceNet(player)) {
            anim = Player_GetTurnTo(player, LOOK_AT_NET);
        } else if (Player_FaceUmpire(player)) {
            anim = Player_GetTurnTo(player, LOOK_AT_UMPIRE);
        } else if (VB_Plyr_FaceBall(player)) {
            anim = Player_GetTurnTo(player, LOOK_AT_BALL);
        } else {
            anim = Player_GetTurnTo(player, LOOK_WHERE_BALL_GOES);
        }
        break;
    }
    return anim;
}

/* The animation that turns a player to what `look` says (LOOK_...), or NO_PLAYER_ANIM if he is less than 30
   degrees away from it. LOOK_NOWHERE and LOOK_AHEAD stand for the way that he faces already. */
static int Player_GetTurnTo(sPlayer *player, int look) {
    sVec2 direction;
    sVec2 from;
    sVec2 target;
    f32 height;
    u16 angle;

    from.x = player->position.x;
    from.y = player->position.z;
    switch (look) {
    case LOOK_AT_NET:
        Vec2_Set(&direction, VB_Plyr_GetNetDirn(player), 0.0f);
        break;
    case LOOK_AT_BALL:
        Ball_GetPositionAt(&g_balls[player->ball], (int)(g_game.nextSetTime + 100), &target.x, &height,
                           &target.y);
        Vec2_Subtract(&direction, &target, &from);
        break;
    case LOOK_WHERE_BALL_GOES:
        target.x = g_balls[player->ball].unk88.x;
        target.y = g_balls[player->ball].unk88.y;
        Vec2_Subtract(&direction, &target, &from);
        break;
    case LOOK_AT_UMPIRE:
        direction.x = gUmpire.pose.pos[0].x - from.x;
        direction.y = gUmpire.pose.pos[0].z - from.y;
        break;
    case LOOK_AT_PARTNER:
        direction.x = g_players[player->index ^ PLAYER_PARTNER].position.x - from.x;
        direction.y = g_players[player->index ^ PLAYER_PARTNER].position.z - from.y;
        break;
    default:
        Vec2_Copy(&direction, &player->facing);
        break;
    }
    if (direction.x != 0.0f || direction.y != 0.0f) {
        Vec2_NormalizeFast(&direction);
    } else {
        Vec2_Copy(&direction, &player->facing);
    }
    angle = Angle_FromCosine(Vec2_Dot(&direction, &player->facing));
    return VB_Plyr_AngleToTurnAnim(player, Vec2_Cross(&player->facing, &direction), angle);
}

/* The animation to turn by an angle, to one side or the other. There are a few for each. (prototype name) */
static int VB_Plyr_AngleToTurnAnim(sPlayer *player, f32 side, u16 angle) {
    int first;
    int last;

    if (angle < Angle_FromDegrees(30)) {
        return NO_PLAYER_ANIM;
    } else if (angle < Angle_FromDegrees(55)) {
        if (side < 0.0f) {
            first = 22;
            last = 23;
        } else {
            first = 20;
            last = 21;
        }
    } else if (angle < Angle_FromDegrees(80)) {
        if (side < 0.0f) {
            first = 10;
            last = 13;
        } else {
            first = 0;
            last = 3;
        }
    } else if (angle < Angle_FromDegrees(165)) {
        if (side < 0.0f) {
            first = 14;
            last = 17;
        } else {
            first = 4;
            last = 7;
        }
    } else {
        if (side < 0.0f) {
            first = 18;
            last = 19;
        } else {
            first = 8;
            last = 9;
        }
    }
    return g_turnAnims[Random_GetMatchRange(first, last)];
}

/* How far a reach may move the hands: more as `time` grows, up to `longest`. (prototype name) */
f32 VB_Plyr_GetIKMaxTravel(int time, int longest) {
    if (time < 50) {
        return g_pickMargin;
    }
    if (time > longest) {
        time = longest;
    }
    return g_pickMargin + time * 0.006f;
}

/* How far the player may reach after running for `time`. (prototype name) */
f32 VB_Plyr_GetRunThenIKMaxTravel(int time) {
    if (time < 50) {
        return g_pickMargin;
    }
    if (time < 250) {
        return g_pickMargin + time * 0.006f;
    }
    return g_pickMargin + (Player_GetRunSpeed(g_player) * (time - 250) + 1500.0f) * 0.001f;
}

/* How far a reach may turn: more as `time` grows, up to `longest`. (prototype name) */
u16 VB_Plyr_GetIKMaxRotation(int time, int longest) {
    if (time < 25) {
        return 6144;
    }
    if (time > longest) {
        time = longest;
    }
    return time * 40 + 6144;
}

/* The time that an animation of g_player takes from one place to another, in seconds. Nothing calls it.
   (prototype name) */
void VB_Plyr_TimeToPt(const sVec2 *from, const sVec2 *to, f32 *seconds, int anim) {
    sVec2 velocity;
    sVec2 way;

    VB_Anim_GetVelocityXZ(&g_anims[Player_GetSex(g_player)][anim], &velocity);
    Vec2_Subtract(&way, to, from);
    *seconds = Vec2_GetLength(&way) / Vec2_GetLength(&velocity);
}

/* The time, in seconds, that a player needs to do something at a place. He may stay `margin` away.
   (prototype name) */
void VB_Plyr_TimeToPtRadius(sPlayer *player, const sVec3 *position, f32 *seconds, f32 margin) {
    sVec3 way;
    f32 distance;

    *seconds = 0.3f;
    Vec3_Subtract(&way, &player->position, position);
    way.y = 0.0f;
    distance = Vec3_GetLength(&way) - margin;
    if (distance > 0.0f) {
        *seconds = distance * 0.125f + 0.3f;
    }
    if (VB_Plyr_AnimIsBlocking(player)) {
        int left = player->anim.layers[0].state.endTime - g_game.time;

        if (left < 0) {
            left = 0;
        }
        left = left * 7 / 8;
        *seconds += left * 0.001f;
    }
}

/* Is the ball, where he goes for it, on his side of the net? (prototype name) */
int VB_Plyr_WillBallLandOnMyHalfOfCourt(sPlayer *player) {
    if (g_balls[player->ball].unk88.x > 0.0f) {
        return (player->flags & PLAYER_FAR_SIDE) != 0;
    } else {
        return (player->flags & PLAYER_FAR_SIDE) == 0;
    }
}

/* Is he in the middle of an animation that has to end? (prototype name) */
int VB_Plyr_AnimIsBlocking(sPlayer *player) {
    return VB_Plyr_AnimIsBlockingandNotFinishing(player);
}

/* Is the animation one of the dives after which VB_Plyr_Animate() starts another, to get up?
   ANIM_FLIPPER_RH_CENTRE counts only for a man. (prototype name) */
static int VB_Plyr_AnimHasFollowUp(sPlayer *player) {
    if (VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_2H_CENTREMED
        || VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_2H_LEFTMED
        || VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_2H_RIGHTMED
        || VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_LH_BACKLEFT
        || VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_RH_BACKRIGHT
        || VB_Anim_Get(&player->anim) == ANIM_FLIPPER_LH_LEFT
        || VB_Anim_Get(&player->anim) == ANIM_FLIPPER_RH_RIGHT
        || VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_LH_CENTRE
        || VB_Anim_Get(&player->anim) == ANIM_DIGDIVE_2H_CENTREFAST) {
        return TRUE;
    }
    if (VB_Anim_Get(&player->anim) == ANIM_FLIPPER_RH_CENTRE) {
        if (Player_GetSex(player) == SEX_MAN) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Does the player's animation keep him from staggering? (prototype name) */
int VB_Plyr_AnimNoStagger(sPlayer *player) {
    if (VB_Plyr_AnimHasFollowUp(player)) {
        return TRUE;
    }
    switch (VB_Anim_Get(&player->anim)) {
    case ANIM_DIGKNEEBOTH_2H_CENTRE:
    case ANIM_DIGKNEEBOTH_2H_LEFT:
    case ANIM_DIGKNEEBOTH_2H_RIGHT:
    case ANIM_DIGKNEEBOTH_LH_LEFT:
    case ANIM_DIGKNEEBOTH_RH_RIGHT:
    case ANIM_FLIPPER_RH_CENTRE:
    case ANIM_GETUP_FRONT:
    case ANIM_GETUP_LEFT:
    case ANIM_GETUP_RIGHT:
    case ANIM_DIGREACT:
    case ANIM_VOLLEYREACT:
    case ANIM_BLOCKREACT:
    case ANIM_BLOCKBIGREACT:
        return TRUE;
    }
    return FALSE;
}

/* Does the animation that plays block, and is it far from its end, or followed by another?
   (prototype name) */
int VB_Plyr_AnimIsBlockingandNotFinishing(sPlayer *player) {
    if (!PlayerAnim_Blocks(&player->anim)) {
        return FALSE;
    }
    if (VB_Plyr_AnimHasFollowUp(player)) {
        return TRUE;
    }
    return !Anim_IsEnding(&player->anim, g_game.nextSetTime, 6);
}

/* Does the animation that plays block the others, and either has more than 10 frames left or is one of those
   of VB_Plyr_AnimHasFollowUp()? VB_Plyr_AnimIsBlockingandNotFinishing() asks the same with 6 frames. */
int Player_IsAnimBlockingScript(sPlayer *player) {
    if (!PlayerAnim_Blocks(&player->anim)) {
        return FALSE;
    }
    if (VB_Plyr_AnimHasFollowUp(player)) {
        return TRUE;
    }
    return !Anim_IsEnding(&player->anim, g_game.nextSetTime, 10);
}

/* The bones of g_player where a part of the body (SUBANIM_...) begins: one, or two, and -1 where there is no
   other. The two arms are crossed: "Bone_RightShoulder" is the one of SUBANIM_LEFTARM. (prototype name) */
void VB_Plyr_FindSubAnimNodes(u32 part, s8 *joints) {
    switch (part) {
    case SUBANIM_LEGS:
        joints[0] = g_player->leftHip;
        joints[1] = g_player->rightHip;
        break;
    case SUBANIM_TOPHALF:
        joints[0] = 14;
        joints[1] = -1;
        break;
    case SUBANIM_HEAD:
        joints[0] = g_player->head;
        joints[1] = -1;
        break;
    case SUBANIM_ARMS:
        joints[0] = g_player->rightShoulder;
        joints[1] = g_player->leftShoulder;
        break;
    case SUBANIM_LEFTARM:
        joints[0] = g_player->rightShoulder;    // sic: the prototype calls it lShoulder too
        joints[1] = -1;
        break;
    case SUBANIM_RIGHTARM:
        joints[0] = g_player->leftShoulder;     // sic
        joints[1] = -1;
        break;
    case SUBANIM_LEFTLEG:
        joints[0] = g_player->leftHip;
        joints[1] = -1;
        break;
    case SUBANIM_RIGHTLEG:
        joints[0] = g_player->rightHip;
        joints[1] = -1;
        break;
    case SUBANIM_NONE:
    default:
        joints[0] = -1;
        joints[1] = -1;
        break;
    }
}

/* Can this animation begin? Not if it plays already, nor while the last one blends into the one that plays,
   unless it is forced. `firstFrame` and `blendFrames` are not used. (prototype name) */
int VB_Plyr_AnimSetTest(sPlayer *player, int anim, int firstFrame, int blendFrames, u8 isForced) {
    if (anim == VB_Anim_Get(&player->anim)) {
        return FALSE;
    }
    if (PlayerAnim_IsChanging(&player->anim, g_game.nextSetTime) && !isForced) {
        return FALSE;
    }
    return TRUE;
}

/* Changes the animation of a player. Returns whether it did. (prototype name) */
int VB_Plyr_AnimSet(sPlayer *player, int anim, int firstFrame, int blendFrames, u8 isForced,
                    f32 framesPerSecond) {
    sAnimEntry *entry = &g_anims[Player_GetSex(player)][anim];
    sMat33 rotation;
    int isChanged;

    VB_Plyr_GetMat(player, &rotation);
    if (anim >= FIRST_SCENE_ANIM && anim <= LAST_SCENE_ANIM) {
        sAnim *data = entry->data;

        Vec3_Copy(&data->frames[0].rootPos, &g_vec3Zero);
    }
    isChanged = VB_Anim_Set(&player->anim, entry, g_game.nextSetTime, firstFrame, blendFrames,
                            &player->position, &rotation, isForced, framesPerSecond);
    if (isChanged) {
        PlayerAnim_FreeClock(&player->anim);
    }
    return isChanged;
}

/* Changes the animation of a player, as VB_Plyr_AnimSet() does, but takes the entry itself, and the place
   and the turn. Returns whether it did. (prototype name) */
int VB_Plyr_AnimSetInfo(sPlayer *player, sAnimEntry *entry, int firstFrame, int blendFrames, u8 isForced,
                        f32 framesPerSecond, sVec3 *position, sMat33 *rotation) {
    int isChanged;

    isChanged = VB_Anim_Set(&player->anim, entry, g_game.nextSetTime, firstFrame, blendFrames, position,
                            rotation, isForced, framesPerSecond);
    return isChanged;
}

/* Updates the end of the blend of the player's animation. (prototype name) */
void VB_Plyr_AnimUpdateBlendFlag(sPlayer *player, u32 time) {
    VB_Anim_UpdateBlendFlag(&player->anim, time);
}

/* Turns a player a little, to face that way. (prototype name) */
static void VB_Plyr_ChangeDirn(sPlayer *player, sVec2 *facing) {
    sVec2 body;

    VB_Plyr_GetDirnChange(player, facing, &body);
    VB_Plyr_SetDirn(player, &body);
}

/* Where his body will look in this step, if it turns to `facing`. (prototype name) */
static void VB_Plyr_GetDirnChange(sPlayer *player, sVec2 *facing, sVec2 *body) {
    sVec3 forward;
    sVec3 looking;

    Vec3_Set(&forward, 0.0f, 0.0f, -1.0f);
    Vec3_MulMat(&looking, &forward, &player->anim.layers[0].rotation);
    body->x = looking.x;
    body->y = looking.z;
    Vec2_NormalizeFast(body);
    VB_Plyr_InterpDirn2D(0.0f, body, facing, ANGLE_TURN / 40, ANGLE_COS);
    Vec2_NormalizeFast(body);
}

/* Turns a direction towards another, at most by `speed` in 16 ms. `maxDelta` is not used. (prototype name) */
static void VB_Plyr_InterpDirn(sVec3 *direction, sVec3 *goal, u16 speed, u16 maxDelta) {
    u16 angle = Angle_FromCosine(Vec3_Dot(goal, direction));

    if (angle != 0) {
        sVec3 way;                              // the axis, and then the new direction
        sQuat turn;

        Vec3_Cross(&way, goal, direction);
        Vec3_NormalizeFast(&way);
        if (angle < speed) {
            Quat_SetAxisAngle(&turn, &way, (u16)(angle * g_game.timeInc) / 16);
        } else {
            Quat_SetAxisAngle(&turn, &way, (u16)(speed * g_game.timeInc) / 16);
        }
        Vec3_Rotate(&way, direction, &turn);
        Vec3_Copy(direction, &way);
    }
}

/* Turns a direction on the ground toward another: see VB_Plyr_InterpDirn(). `damp` is not used. (prototype
   name) */
static void VB_Plyr_InterpDirn2D(f32 damp, sVec2 *direction, sVec2 *goal, u16 speed, u16 maxDelta) {
    sVec3 from;
    sVec3 to;

    from.y = to.y = 0.0f;
    from.x = direction->x;
    from.z = direction->y;
    to.x = goal->x;
    to.z = goal->y;
    VB_Plyr_InterpDirn(&from, &to, speed, maxDelta);
    direction->x = from.x;
    direction->y = from.z;
    goal->x = to.x;
    goal->y = to.z;
}

/* Gives the rotation of the player. (prototype name) */
void VB_Plyr_GetMat(sPlayer *player, sMat33 *rotation) {
    VB_Anim_2DDirnToMat(&player->facing, rotation);
}

/* May the player go for the ball? (prototype name) */
int VB_Plyr_StandardPlyrColl(int player) {
    switch (g_players[player].state) {
    case PSTATE_FIRST_MINE:
    case PSTATE_SECOND_MINE:
    case PSTATE_THIRD_MINE:
    case PSTATE_FOURTH_MINE:
    case PSTATE_NERD_SMASH_THIRD_MINE:
    case PSTATE_NERD_SMASH_THIRD_PARTNERS:
        switch (g_players[player ^ PLAYER_PARTNER].state) {
        case PSTATE_FIRST_GO:
        case PSTATE_FIRST_SWING:
        case PSTATE_FIRST_HIT:
        case PSTATE_SECOND_GO:
        case PSTATE_SECOND_SWING:
        case PSTATE_SECOND_HIT:
        case PSTATE_THIRD_GO:
        case PSTATE_THIRD_SWING:
        case PSTATE_THIRD_HIT:
        case PSTATE_ATTACK_GO:
        case PSTATE_ATTACK_SWING:
        case PSTATE_ATTACK_HIT:
        case PSTATE_FOURTH_GO:
        case PSTATE_FOURTH_SWING:
        case PSTATE_FOURTH_HIT:
        case PSTATE_NERD_SMASH_THIRD_GO:
        case PSTATE_NERD_SMASH_THIRD_SWING:
        case PSTATE_NERD_SMASH_THIRD_HIT:
        case PSTATE_NERD_SMASH_ATTACK_GO:
        case PSTATE_NERD_SMASH_ATTACK_SWING:
        case PSTATE_NERD_SMASH_ATTACK_HIT:
            if (g_players[player ^ PLAYER_PARTNER].action < ACT_LAST_CHANCE) {
                return TRUE;
            }
            break;
        case PSTATE_FIRST_MINE:
        case PSTATE_SECOND_MINE:
        case PSTATE_THIRD_MINE:
        case PSTATE_FOURTH_MINE:
        case PSTATE_NERD_SMASH_THIRD_MINE:
        case PSTATE_NERD_SMASH_THIRD_PARTNERS:
            return FALSE;
        case PSTATE_SERVE_CHOOSE:
        case PSTATE_SERVE_GAUGE:
        case PSTATE_SERVE_SECOND_GAUGE:
        case PSTATE_SERVE_TOSS:
        case PSTATE_SERVE_HIT:
            return TRUE;
        }
        return g_balls[g_players[player].ball].playerLastHitIndex == player;
    case PSTATE_FIRST_GO:
    case PSTATE_FIRST_SWING:
    case PSTATE_FIRST_HIT:
    case PSTATE_SECOND_GO:
    case PSTATE_SECOND_SWING:
    case PSTATE_SECOND_HIT:
    case PSTATE_THIRD_GO:
    case PSTATE_THIRD_SWING:
    case PSTATE_THIRD_HIT:
    case PSTATE_ATTACK_GO:
    case PSTATE_ATTACK_SWING:
    case PSTATE_ATTACK_HIT:
    case PSTATE_FOURTH_GO:
    case PSTATE_FOURTH_SWING:
    case PSTATE_FOURTH_HIT:
    case PSTATE_NERD_SMASH_THIRD_GO:
    case PSTATE_NERD_SMASH_THIRD_SWING:
    case PSTATE_NERD_SMASH_THIRD_HIT:
    case PSTATE_NERD_SMASH_ATTACK_GO:
    case PSTATE_NERD_SMASH_ATTACK_SWING:
    case PSTATE_NERD_SMASH_ATTACK_HIT:
        if (g_players[player].action >= ACT_LAST_CHANCE) {
            return TRUE;
        }
        // fall through
    case PSTATE_SERVE_CHOOSE:
    case PSTATE_SERVE_GAUGE:
    case PSTATE_SERVE_SECOND_GAUGE:
    case PSTATE_SERVE_TOSS:
    case PSTATE_SERVE_HIT:
        return g_balls[g_players[player].ball].playerLastHitIndex == player;
    default:
        return TRUE;
    }
}

/* Poses a player, and begins another animation when his ends. (prototype name) */
void VB_Plyr_Animate(u32 time, int index) {
    sPlayer *player = &g_players[index];
    sPlayerAnim *anim = &player->anim;
    sSkelPose *pose = anim->pose;

    gpVB_AnimTrigCurPlyr = player;
    g_player = player;
    VB_Anim_Output(anim, time, TRUE, FALSE);
    VB_Plyr_ResolvePos(player, &pose->pos[0], FALSE);
    VB_Plyr_ResolvePos(player, &pose->pos[0], FALSE);   // sic
    VB_Plyr_HandleIK(player, time);
    VB_Anim_Output(anim, time, FALSE, TRUE);
    if (VB_Anim_HaveFeetReturnedToGnd(anim, -9)) {
        VB_Anim_SubAnimStop(anim, g_game.time, 6);
    } else if (VB_Anim_HaveFeetLeftGnd(anim, 0) && player->pick->fLegKickRatio != 0.0f) {
        s8 bones[ANIM_LIMB_BONES];

        VB_Plyr_FindSubAnimNodes(SUBANIM_LEGS, bones);
        VB_Anim_SubAnimSet(anim, &g_anims[Player_GetSex(player)][ANIM_SPIKEKICK], g_game.nextSetTime, 0, 90,
                           player->pick->fLegKickRatio, bones, 3.0f);
    }
    if ((player->flags & PLAYER_RUNS_TO_BALL) && PlayerAnim_HasLimb(&player->anim)
        && VB_SubAnim_Get(&player->anim) != ANIM_SPIKEKICK) {
        VB_Plyr_KeepIKFeetOnGnd(player, time);
    }
    if (VB_Anim_HaveFeetLeftGnd(&player->anim, 0) && !VB_Anim_HaveFeetReturnedToGnd(&player->anim, 0) &&
        player->jump != 0.0f) {
        f32 frame = (u32)(time - player->anim.layers[0].state.startTime)
                        / player->anim.layers[0].state.framesPerSecond
                    + (player->anim.layers[0].state.firstFrame - player->anim.layers[0].anim->jumpStartFrame);
        f32 height = Anim_GetJumpBase(player->anim.layers[0].anim, frame);

        VB_Anim_ApplyYOffset(&player->anim, (player->anim.pose->pos[0].y - height) * player->jump);
    }
    if (PlayerAnim_IsChanging(anim, g_game.nextSetTime)) {
        gVBPlyrTween[index] = g_animBlend;
    } else {
        gVBPlyrTween[index] = 0.0f;
    }
    player->position.x = pose->pos[0].x;
    player->position.y = 0.0f;
    player->position.z = pose->pos[0].z;
    VB_Anim_Get2DDirn(&player->anim, 0, player->head, &player->facing);
    // sic: sAnimEntry.index goes on from the women's animations to the men's, so no man's is LAST_ANIM
    if (anim->layers[0].anim->index == LAST_ANIM && Anim_IsEnding(anim, time, 11)
        && !AnimEntry_Loops(anim->layers[0].anim)) {
        player->flags |= PLAYER_ABSENT;
    }
    if (VB_Plyr_AnimHasFollowUp(player)) {
        if (Anim_IsEnding(anim, time, 16) && !AnimEntry_Loops(anim->layers[0].anim)) {
            f32 framesPerSecond = PLAYER_ANIM_RATE;
            int next = ANIM_GETUP_FRONT;

            switch (VB_Anim_Get(&player->anim)) {
            case ANIM_FLIPPER_LH_LEFT:
                if (Player_GetSex(player) == SEX_MAN) {
                    next = ANIM_GETUP_LEFT;
                }
                break;
            case ANIM_FLIPPER_RH_RIGHT:
                if (Player_GetSex(player) == SEX_MAN) {
                    next = ANIM_GETUP_RIGHT;
                }
                break;
            case ANIM_FLIPPER_RH_CENTRE:
                next = ANIM_GETUP_RIGHT;
                break;
            }
            // sic: never here, as LAST_ANIM is not one of the dives
            if (anim->layers[0].anim->index == LAST_ANIM) {
                player->flags |= PLAYER_ABSENT;
            }
            if (player->state >= PSTATE_POINT_OVER && player->state <= PSTATE_MATCH_NONE) {
                framesPerSecond = 12.0f;
            }
            VB_Plyr_AnimSet(player, next, 0, 15, FALSE, framesPerSecond);
        }
    } else if (Anim_IsEnding(anim, time, 5) && !AnimEntry_Loops(anim->layers[0].anim)) {
        Player_ChangeStance();
        VB_Plyr_Idle(player, FALSE);
        player->runSpeed = 0.0f;
    }
    if (g_cheats & CHEAT_EXOSZ) {
        sQuat turn;
        sVec3 up;

        Vec3_Set(&up, 0.0f, 1.0f, 0.0f);
        Quat_SetAxisAngle(&turn, &up, time * 100);
        VB_Anim_ApplyRotNode(anim->skel, pose, g_player->head, &turn);
    } else {
        VB_Plyr_UpdateHeads(player->index, time);
    }
    pose->numBones = player->pExtSkl->numBones;
    Rdr_SkinCreateMtxPalette(player->unk3D58, pose, player->pExtSkl);
}

/* Can the player turn his head while he plays this animation? (prototype name) */
static int VB_Plyr_LookAtTarget(sPlayer *player, int anim) {
    if (anim < ANIM_SPIKE_LH_RIGHTSLOW || anim >= ANIM_SIGNAL_BOTHFIST) {
        return FALSE;
    }
    return player->movement >= MOVEMENT_NORMAL;
}

/* Turns the head of a player to the ball, or to the umpire. While an animation that lets him look changes to
   one that does not, or the other way, his head goes little by little. (prototype name) */
static void VB_Plyr_UpdateHeads(int index, u32 time) {
    sPlayer *player = &g_players[index];
    sPlayerAnim *anim = &player->anim;
    sAnimLayer *last = &player->anim.layers[1];

    if (Player_IsPresent(player)) {
        sVec3 target;
        f32 weight;
        int isTurning;
        int wasTurning;
        int number;
        int lastNumber;

        if (Player_FaceUmpire(player)) {
            target = gUmpire.position;
        } else {
            Ball_GetPositionAt(&g_balls[g_ballInPlay], time + 70, &target.x, &target.y, &target.z);
        }
        if (VB_Plyr_GetLookAtRatio(player) < 0.0001f) {
            return;
        }
        if (anim->layers[0].anim == NULL || last->anim == NULL) {
            return;
        }
        number = anim->layers[0].anim->index % NUM_PLAYER_ANIMS;
        lastNumber = last->anim->index % NUM_PLAYER_ANIMS;
        isTurning = VB_Plyr_LookAtTarget(player, number);
        wasTurning = VB_Plyr_LookAtTarget(player, lastNumber);
        if (isTurning != wasTurning) {
            // How far the change is, from 0 to 1
            if (time <= last->state.blendStartTime) {
                weight = 0.0f;
            } else if (time >= last->state.blendEndTime) {
                weight = 1.0f;
            } else {
                f32 length = (int)(last->state.blendEndTime - last->state.blendStartTime);

                if (length == 0.0f) {
                    weight = 0.0f;
                } else {
                    weight = (time - last->state.blendStartTime) / length;
                }
            }
            if (wasTurning) {
                weight = 1.0f - weight;
            }
        } else if (isTurning) {
            weight = 1.0f;
        } else {
            weight = 0.0f;
        }
        Head_Turn(&player->headSpring, anim->pose, player->head, player->neck, &target, 8192, 8192,
                  (int)g_game.timeInc * 0.001f, weight);
    }
}

/* 0 in the tutorial of moves, 1 elsewhere. (prototype name) */
static f32 VB_Plyr_GetLookAtRatio(sPlayer *player) {
    if (g_game.subGame == SUB_GAME_TUT_MOVE) {
        return 0.0f;
    }
    return 1.0f;
}

/* Takes a player to the place where he hits the ball, and begins to hit it when it is time.
   (prototype name) */
static void VB_Plyr_HandleIK(sPlayer *player, u32 time) {
    sVBPlyrHit *touch = &gVBPlyrHit[player->index];
    int isRunning = TRUE;
    int isChanged = FALSE;

    if (player->flags & PLAYER_RUNS_TO_BALL) {
        sVec3 position;
        sVec3 before;
        sVec2 facing;
        s8 bones[ANIM_LIMB_BONES];
        u32 anim;
        f32 lastSpeed;
        f32 speed;
        int frames;

        lastSpeed = PlayerRun_Update(&touch->run, touch->run.lastTime, &before, &facing, &anim, player);
        speed = PlayerRun_Update(&touch->run, time, &position, &facing, &anim, player);
        switch (player->pick->index) {
        case ANIM_DIGUNDERLNG_2H_CENTREMED:
        case ANIM_DIGUNDERLNG_2H_CENTRELOWFAST:
        case ANIM_DIGUNDERLNG_2H_LEFTLOW:
        case ANIM_DIGUNDERLNG_2H_RIGHTLOW:
        case ANIM_DIGUNDERLNG_2H_CENTREHIGH:
            anim = ANIM_CROUCHSHUFFLE_TO_LUNGE;
            break;
        case ANIM_DIGCROUCH_2H_CENTRE:
        case ANIM_DIGCROUCH_2H_LEFT:
        case ANIM_DIGCROUCH_2H_RIGHT:
            anim = ANIM_CROUCHSHUFFLE_TO_CROUCH;
            break;
        }
        touch->run.lastTime = time;
        frames = (touch->predictedHitTime - time) * player->rate * 0.001f - 1.0f;
        if (frames > 10) {
            frames = 10;
        }
        if (frames < 1) {
            frames = 1;
        }
        if (!Pick_IsDive(player->pick) || touch->startHitTime < g_game.nextSetTime + 80) {
            isChanged = VB_Plyr_AnimSet(player, Pick_GetAnim(player, player->pick), 0, frames, FALSE,
                                        PLAYER_ANIM_RATE / player->timeScale);
            if (!isChanged
                && player->anim.layers[0].anim->index
                       != g_anims[Player_GetSex(player)][Pick_GetAnim(player, player->pick)].index) {
                // Makes the change end when the hit begins, without moving how far it is now
                f32 end = player->anim.layers[1].state.blendEndTime;
                f32 hit = touch->startHitTime;
                f32 now = (int)g_game.nextSetTime;

                if (now < end && hit < end && now < hit) {
                    f32 start = player->anim.layers[1].state.blendStartTime;
                    f32 blend = (now - start) / (end - start);
                    f32 length = (hit - now) / (1.0f - blend);

                    player->anim.layers[1].state.blendEndTime = hit;
                    player->anim.layers[1].state.blendStartTime = now - blend * length;
                }
            }
        } else if (touch->startHitTime >= g_game.nextSetTime) {
            VB_Plyr_AnimSet(player, ANIM_STAND_NOBALLMED, 0, frames, FALSE,
                            PLAYER_ANIM_RATE / player->timeScale);
        }
        if (isChanged) {
            u32 next = g_game.nextSetTime + 16;

            if (touch->startHitTime + 16 >= next) {
                PlayerAnim_FollowClock(&player->anim, (touch->startHitTime - next) % 16 - 32);
            } else {
                u32 rest = (next - touch->startHitTime) % 16;
                u32 offset = -16 - rest;

                if (rest == 0) {
                    offset -= 16;
                }
                PlayerAnim_FollowClock(&player->anim, offset);
            }
        }
        if (speed > 0.0f || lastSpeed > 0.0f) {
            VB_Plyr_FindSubAnimNodes(SUBANIM_LEGS, bones);
            if (speed == 0.0f) {
                sVec3 place;
                sVec3 way;

                Vec3_Add(&place, &position, &player->position);
                Vec3_OffsetBack(&place, &player->anim.layers[0].position);
                Vec3_OffsetBack(&position, &before);
                VB_Plyr_ChangePos(player, &position);
                Vec3_Subtract(&way, &place, &player->position);
                way.y = 0.0f;
                if (Vec3_GetLength(&way) > 0.075f) {
                    VB_Plyr_SetPos(player, &place);
                }
                VB_Anim_SubAnimStop(&player->anim, time, 1);
                isRunning = FALSE;
            } else {
                Vec3_OffsetBack(&position, &before);
                Player_ChangeAnimPos(player, &position);
            }
            Player_SetAnimDirn(player, &facing);
            if (!(touch->run.flags & RUN_IS_LONG) && Pick_IsNotCrouched(player)) {
                isRunning = FALSE;
            }
            if (touch->run.endTime - time < player->anim.layers[0].state.msPerFrame
                || VB_Anim_HaveFeetLeftGnd(&player->anim, -3)) {
                VB_Anim_SubAnimStop(&player->anim, time, 2);
            } else if (isRunning) {
                VB_Anim_SubAnimSet(&player->anim, &g_anims[Player_GetSex(player)][anim], g_game.nextSetTime,
                                   0, 2, 0.6f, bones, speed);
            }
        } else {
            player->flags &= ~PLAYER_RUNS_TO_BALL;
        }
    }
}

/* While he runs to the ball, the height of his root goes little by little to that of the other animation.
   (prototype name) */
static void VB_Plyr_KeepIKFeetOnGnd(sPlayer *player, u32 time) {
    sAnimLimb *limb = &player->anim.limb;
    f32 weight = 1.0f;
    f32 rest = 0.0f;
    f32 hitHeight = VB_Plyr_GetSubAnimYPos(player, time);
    f32 height = player->anim.pose->pos[0].y;
    f32 offset;

    if (limb->fadeStartTime < time) {
        if (time < limb->fadeEndTime) {
            if (PlayerAnim_IsLimbComing(&player->anim)) {
                weight = (f32)(time - limb->fadeStartTime) / (f32)(limb->fadeEndTime - limb->fadeStartTime);
            } else if (PlayerAnim_IsLimbGoing(&player->anim)) {
                weight = 1.0f
                         - (f32)(time - limb->fadeStartTime) / (f32)(limb->fadeEndTime - limb->fadeStartTime);
            }
        }
    } else {
        weight = 0.0f;
    }
    weight *= limb->weight;
    rest = 1.0f - weight;
    offset = weight * hitHeight + rest * height - height;
    if (g_switches.unkCC) {
        VB_Anim_ApplyYOffset(&player->anim, offset);
    }
}

/* The height of the root in the animation of the legs alone. (prototype name) */
static f32 VB_Plyr_GetSubAnimYPos(sPlayer *player, u32 time) {
    sPlayerAnim anim;
    sVec3 looking;
    sVec3 position;
    sMat33 rotation;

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
    VB_Anim_Init(&anim, player->anim.skel, NULL);
    anim.flags |= PLANIM_KEEPS_HEIGHT;
    VB_Anim_Construct(&anim, player->anim.limb.anim, player->anim.limb.state.startTime);
    AnimState_SetRate(&anim.layers[0].state, player->anim.limb.state.framesPerSecond);
    VB_Anim_FindRootPosAtTime(&anim, &rotation, time, &position, NULL);
    return position.y;
}

/* Moves the player to a place. (prototype name) */
void VB_Plyr_SetPos(sPlayer *player, sVec3 *position) {
    sVec3 offset;

    Vec3_Subtract(&offset, position, &player->position);
    VB_Plyr_ChangePos(player, &offset);
}

/* Moves a player, and his animation with him. (prototype name) */
void VB_Plyr_ChangePos(sPlayer *player, sVec3 *offset) {
    VB_Anim_ChangePos(&player->anim, offset);
    Vec3_Offset(&player->position, offset);
}

/* Moves only the animation of a player, and not the player as VB_Plyr_ChangePos() does. */
void Player_ChangeAnimPos(sPlayer *player, sVec3 *offset) {
    VB_Anim_ChangePos(&player->anim, offset);
}

/* Turns the player, and his animation, to face a direction. (prototype name) */
void VB_Plyr_SetDirn(sPlayer *player, sVec2 *facing) {
    sMat33 rotation;

    Vec2_Copy(&player->facing, facing);
    VB_Plyr_GetMat(player, &rotation);
    VB_Anim_SetRot(&player->anim, &rotation);
}

/* Turns only the animation of a player, and not the player as VB_Plyr_SetDirn() does. */
void Player_SetAnimDirn(sPlayer *player, sVec2 *facing) {
    sMat33 rotation;

    VB_Anim_2DDirnToMat(facing, &rotation);
    VB_Anim_SetRot(&player->anim, &rotation);
}

/* Animates every player who is present. (prototype name) */
void VB_Plyr_AnimateAll(u32 time) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (Player_IsPresent(&g_players[i])) {
            VB_Plyr_Animate(time, i);
        }
    }
}

/* Finds what is in the way of each player. (prototype name) */
void VB_Plyr_Col(void) {
    int i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        VB_Plyr_NextCol(player);
    }
}

/* Keeps the player inside what limits him now. (prototype name) */
static void VB_Plyr_NextCol(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;

    circle->numNormals = 0;
    switch (g_game.playerMode->getLimits(player)) {
    case LIMITS_SERVE:
        VB_Plyr_ColServeLine(player);
        break;
    case LIMITS_COURT:
        VB_Plyr_Col2Plyr(player);
        VB_Plyr_ColInnerArena(player);
        VB_Plyr_ColNet(player);
        break;
    case LIMITS_AREA:
        VB_Plyr_ColChair(player);
        VB_Plyr_Col2Plyr(player);
        VB_Plyr_ColArena(player);
        VB_Plyr_ColNet(player);
        break;
    }
}

// Somebody who runs into the player makes him stumble: one animation for each eighth of a turn
#define FIRST_PUSHED_ANIM   ANIM_STAGGER_FORWARD
#define LAST_PUSHED_ANIM    ANIM_STAGGER_FORWARDLEFT

#define PLAYER_IS_PUSHED(player) \
    (VB_Anim_Get(&(player)->anim) >= FIRST_PUSHED_ANIM \
     && VB_Anim_Get(&(player)->anim) <= LAST_PUSHED_ANIM)

// Keeps a circle that goes to `to` between the two side lines of the court. The macro is ours: the prototype
// has the test written out in both places
#define KEEP_BETWEEN_SIDE_LINES(place, to, radius) \
    if ((to).z + (radius) > g_court.z) { \
        (place).z = g_court.z - (radius); \
    } else if ((to).z - (radius) < -g_court.z) { \
        (place).z = -g_court.z + (radius); \
    }

/*
 * Takes the circle of a player to `position`, or as near as what is in his way lets him. Unless
 * `isCircleOnly`, his animation goes with it. Returns whether the circle may have moved. (prototype name)
 */
static int VB_Plyr_ResolvePos(sPlayer *player, sVec3 *position, int isCircleOnly) {
    // MATCH-PENDING: what `isPartnerAlone` begins with is a guess, and so is that it is a variable: nothing
    // reads it. Certain: on the line after `isAlone`, the source named a member of an element of g_players,
    // or its address, with an index that is not constant, and the compiler dropped it. Without it the code is
    // another (95.37%). The April prototype has the same leftover on the same line (its `isAlone` is
    // bStaggerMeAvailable), and the numbers of its labels leave no room there for an `if`, an `&&` or a call
    // to an inline: it was a plain value. 17 were tried, and all give the same bytes. `numNormals < 2` only
    // copies the line of `isAlone`
    u8 isDone[BODY_MAX_NORMALS];
    int isPushed = FALSE;                       // by the other player of the pair
    int hasMoved = FALSE;
    sBodyCircle *circle = &player->body.circle;

    if (player->movement == MOVEMENT_CPU_CTRL_SERVE) {
        if (isCircleOnly) {
            VB_Plyr_SetPos(player, &circle->pos);
        }
        return FALSE;
    }
    if (player->movement == MOVEMENT_SERVE) {
        if (isCircleOnly) {
            f32 radius = circle->radius;
            sVec3 place;

            Vec3_Copy(&place, position);
            place.x = player->body.circle.pos.x;
            KEEP_BETWEEN_SIDE_LINES(place, place, radius);
            Vec3_Copy(&player->body.circle.pos, &place);
            VB_Plyr_SetPos(player, &place);
            return FALSE;
        } else if (player->state == PSTATE_SERVE_CHOOSE || player->state == PSTATE_BOWLS_POS
                   || player->state == PSTATE_BOWLS_POS_PRIM_DOWN || player->state == PSTATE_BOWLS_AIM
                   || player->state == PSTATE_BOWLS_AIM_PRIM_DOWN || player->state == PSTATE_BOWLS_POWER
                   || player->state == PSTATE_BOWLS_POWER_PRIM_DOWN || player->state == PSTATE_BOWLS_IDLE) {
            f32 radius = player->body.circle.radius;
            sVec3 place;
            sVec3 servePlace;

            Player_GetServePosition(player, &servePlace);
            place.z = player->position.z;
            place.x = servePlace.x;
            place.y = 0.0f;
            KEEP_BETWEEN_SIDE_LINES(place, *position, radius);
            VB_Plyr_SetPos(player, &place);
            return FALSE;
        }
    }
    if (circle->numNormals != 0) {
        sVec3 way;
        sVec3 direction;
        int i;
        sSurface surface = { 1.0f, 0.5f };
        int isAlone = circle->numNormals < 2;
        // Sic: nothing reads it. What it begins with is a guess: see above
        int isPartnerAlone = g_players[player->index ^ PLAYER_PARTNER].body.circle.numNormals < 2;

        if (isCircleOnly) {
            surface.along = 1.0f;
            surface.away = 0.0f;
        }
        if (PLAYER_IS_PUSHED(player)) {
            isAlone = FALSE;
        }
        if (Player_IsPresent(&g_players[player->index ^ PLAYER_PARTNER])
            && PLAYER_IS_PUSHED(&g_players[player->index ^ PLAYER_PARTNER])) {
            isPartnerAlone = FALSE;
        }
        Vec3_Copy(&way, position);
        way.y = 0.0f;
        Vec3_Subtract(&way, &way, &circle->pos);
        for (i = 0; i < circle->numNormals; i++) {
            isDone[i] = FALSE;
        }
        for (i = 0; i < circle->numNormals; i++) {
            f32 dot;

            Vec3_Copy(&direction, &way);
            if (Float_Abs(direction.x) > 0.0f || Float_Abs(direction.z) > 0.0f) {
                sVec3 normal;

                Vec3_Copy(&normal, &circle->normals[i]);
                Vec3_NormalizeFast(&normal);
                Vec3_NormalizeFast(&direction);
                dot = Vec3_Dot(&direction, &normal);
                if (dot > 0.0f) {
                    if (!VB_Plyr_StandardPlyrColl(player->index ^ PLAYER_PARTNER)
                        && Vec3_GetLength(&circle->normals[i]) > 10.0f && isAlone) {
                        hasMoved = TRUE;
                        isPushed = TRUE;
                    }
                    if (VB_Plyr_StandardPlyrColl(player->index)
                        || Vec3_GetLength(&circle->normals[i]) < 10.0f) {
                        VB_Col_ResolveVel(&way, &circle->pos, &normal, &surface);
                        hasMoved = TRUE;
                        isDone[i] = TRUE;
                    }
                } else if (VB_Plyr_StandardPlyrColl(player->index)
                           || Vec3_GetLength(&circle->normals[i]) < 10.0f) {
                    hasMoved = TRUE;
                }
            }
        }
        for (i = 0; i < circle->numNormals; i++) {
            f32 dot;

            Vec3_Copy(&direction, &way);
            if (Float_Abs(direction.x) > 0.0f || Float_Abs(direction.z) > 0.0f) {
                sVec3 normal;

                Vec3_Copy(&normal, &circle->normals[i]);
                Vec3_NormalizeFast(&normal);
                Vec3_NormalizeFast(&direction);
                dot = Vec3_Dot(&direction, &normal);
                if (dot > 0.01f) {
                    if (!VB_Plyr_StandardPlyrColl(player->index ^ PLAYER_PARTNER)
                        && Vec3_GetLength(&circle->normals[i]) > 10.0f && isAlone) {
                        hasMoved = TRUE;
                        isPushed = TRUE;
                    }
                    if (VB_Plyr_StandardPlyrColl(player->index)
                        || Vec3_GetLength(&circle->normals[i]) < 10.0f) {
                        hasMoved = TRUE;
                        if (!isDone[i]) {
                            VB_Col_ResolveVel(&way, &circle->pos, &normal, &surface);
                        } else {
                            Vec3_Set(&way, 0.0f, 0.0f, 0.0f);
                            break;
                        }
                    }
                } else if (VB_Plyr_StandardPlyrColl(player->index)
                           || Vec3_GetLength(&circle->normals[i]) < 10.0f) {
                    hasMoved = TRUE;
                }
            }
        }
        if (hasMoved) {
            if (isCircleOnly) {
                Vec3_Offset(&circle->pos, &way);
            } else {
                Vec3_ScaleBy(&way, 1.2f);
                Vec3_Offset(&circle->pos, &way);
                circle->pos.y = 0.0f;
                VB_Anim_ChangePos(&player->anim, &way);
            }
        }
    } else {
        hasMoved = TRUE;
        Vec3_Copy(&circle->pos, position);
        circle->pos.y = 0.0f;
    }
    if (isPushed) {
        sVec2 toPartner;
        sVec2 stick;
        f32 length;
        u16 angle;
        u16 turn;
        u8 eighth;

        if (VB_Plyr_AnimNoStagger(player)) {
            return hasMoved;
        }
        toPartner.x = g_players[player->index ^ PLAYER_PARTNER].position.x - player->position.x;
        toPartner.y = g_players[player->index ^ PLAYER_PARTNER].position.z - player->position.z;
        Vec2_NormalizeFast(&toPartner);
        Vec2_Copy(&stick, &g_players[player->index ^ PLAYER_PARTNER].stick);
        length = Vec2_GetLength(&stick);
        if (length != 0.0f) {
            Vec2_ScaleBy(&stick, 1.0f / length);
            if (Vec2_Dot(&stick, &toPartner) > 0.5f) {
                if (Vec2_Cross(&stick, &toPartner) > 0.0f) {
                    Vec2_Rotate(&toPartner, ANGLE_TURN / 8);
                } else {
                    Vec2_Rotate(&toPartner, ANGLE_TURN - ANGLE_TURN / 8);
                }
            }
        }
        angle = Angle_Get(toPartner.x, toPartner.y);
        turn = Angle_Get(player->facing.x, player->facing.y) - angle;
        // Which eighth of a turn his partner is in, from 0 for straight behind him
        eighth = ((ANGLE_TURN / 2 + ANGLE_TURN / 16 - turn) & (ANGLE_TURN - 1)) / (ANGLE_TURN / 8);
        VB_Plyr_AnimSet(player, FIRST_PUSHED_ANIM + eighth, 0, 1, TRUE, 22.5f);
    }
    return hasMoved;
}

/* The player moves to where his body is after a step. (prototype name) */
void VB_Plyr_UpdateCol(u32 time) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            g_player = player;
            Body_Update(&player->body, player->anim.pose, player->skel, time,
                        player->character->sex == SEX_MAN);
            VB_Plyr_SetPos(player, &player->body.circle.pos);
            Vec3_Copy(&player->position, &player->body.circle.pos);
            if (g_replays.step > 0) {
                player->replayPose = 0;
            }
        }
    }
}

/* Does nothing, and nothing calls it. (prototype name) */
void VB_Plyr_DrawSkel(sSkel *skel, sSkelPose *pose, u32 color) {
}

/* Finds the bones that the game needs by their names ("Bone_RightHand", ...) (invented name). */
void Player_FindBones(sPlayer *player) {
    sSkel *skel = player->skel;
    int i;

    for (i = 0; i < skel->numBones; i++) {
        if (strcmp("Bone_RightHand", skel->bones[i].name) == 0) {
            player->rightHand = i;
        }
        if (strcmp("Bone_LeftHand", skel->bones[i].name) == 0) {
            player->leftHand = i;
        }
        if (strcmp("Bone_Head", skel->bones[i].name) == 0) {
            player->head = i;
        }
        if (strcmp("Bone_Neck", skel->bones[i].name) == 0) {
            player->neck = i;
        }
        if (strcmp("Bone_Thorax", skel->bones[i].name) == 0) {
            player->thorax = i;
        }
        if (strcmp("Bone_RightHip", skel->bones[i].name) == 0) {
            player->rightHip = i;
        }
        if (strcmp("Bone_LeftHip", skel->bones[i].name) == 0) {
            player->leftHip = i;
        }
        if (strcmp("Bone_RightRadius", skel->bones[i].name) == 0) {
            player->rightRadius = i;
        }
        if (strcmp("Bone_LeftRadius", skel->bones[i].name) == 0) {
            player->leftRadius = i;
        }
        if (strcmp("Bone_RightShoulder", skel->bones[i].name) == 0) {
            player->rightShoulder = i;
        }
        if (strcmp("Bone_LeftShoulder", skel->bones[i].name) == 0) {
            player->leftShoulder = i;
        }
        if (strcmp("Bone_UpperBack", skel->bones[i].name) == 0) {
            player->upperBack = i;
        }
        if (strcmp("Bone_LowerBack", skel->bones[i].name) == 0
            || strcmp("Bone_Lower Back", skel->bones[i].name) == 0) {
            player->lowerBack = i;
        }
        if (strcmp("Bone_LeftHumerous", skel->bones[i].name) == 0) {
            player->leftHumerus = i;
        }
        if (strcmp("Bone_RightHumerous", skel->bones[i].name) == 0) {
            player->rightHumerus = i;
        }
    }
}

/* How to stand before an animation. Nothing calls it. (prototype name) */
int VB_Plyr_FindInPosAnimation(u32 anim) {
    // MATCH-PENDING: there was one more `case` here, with the body of `default`, and its number is a guess.
    // Without it the tree of comparisons is another. Any number from 0 to 126 gives these bytes, and none
    // above 127, ANIM_SETSTAND_2H_CENTREMED, does. If it is a hit, as the other two are (the parameter is
    // `hitAnim` in the April prototype), 1 to 62 and 122 to 126 are left. 122 is also a hit with both hands
    // to the centre, but nothing else speaks for it, and nothing calls this function
    switch (anim) {
    case ANIM_DIGUNDER_2H_CENTREMED:            // a dig: wait low
        return ANIM_STAND_NOBALLLOW;
    case ANIM_BLOCKSHAL_2H_CENTREGOOD:          // guess: a block
    default:
        return ANIM_STAND_NOBALLMED;
    case ANIM_SETSTAND_2H_CENTREMED:            // a set: wait high
        return ANIM_STAND_NOBALLHIGH;
    }
}

void Player_SetComputer(sPlayer *player) {
    player->flags |= PLAYER_COMPUTER;
}

int Player_IsComputer(sPlayer *player) {
    return (player->flags & PLAYER_COMPUTER) != 0;
}

/* One who serves stays between the side lines, and at the same distance from the net. (prototype name) */
int VB_Plyr_ColServeLine(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;
    f32 radius = circle->radius;

    if (circle->pos.z + radius > g_court.z) {
        Vec3_Set(&circle->normals[circle->numNormals], 0.0f, 0.0f, 1.0f);
        circle->numNormals++;
    } else if (circle->pos.z - radius < -g_court.z) {
        Vec3_Set(&circle->normals[circle->numNormals], 0.0f, 0.0f, -1.0f);
        circle->numNormals++;
    }
    Vec3_Set(&circle->normals[circle->numNormals], 1.0f, 0.0f, 0.0f);
    circle->numNormals++;
    Vec3_Set(&circle->normals[circle->numNormals], -1.0f, 0.0f, 0.0f);
    circle->numNormals++;
    return TRUE;
}

/* Adds the limits of gOuterCourt, the area round the court, that the player is at. (prototype name) */
int VB_Plyr_ColArena(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;
    f32 radius = circle->radius;
    int isStopped = FALSE;

    if (!Player_StaysOnCourt(player)) {
        return FALSE;
    }
    if (circle->pos.z + radius > gOuterCourt.z) {
        Vec3_Set(&circle->normals[circle->numNormals], 0.0f, 0.0f, 1.0f);
        circle->numNormals++;
        isStopped = TRUE;
    } else if (circle->pos.z - radius < -gOuterCourt.z) {
        Vec3_Set(&circle->normals[circle->numNormals], 0.0f, 0.0f, -1.0f);
        circle->numNormals++;
        isStopped = TRUE;
    }
    if (circle->pos.x + radius > gOuterCourt.x) {
        Vec3_Set(&circle->normals[circle->numNormals], 1.0f, 0.0f, 0.0f);
        circle->numNormals++;
        isStopped = TRUE;
    } else if (circle->pos.x - radius < -gOuterCourt.x) {
        Vec3_Set(&circle->normals[circle->numNormals], -1.0f, 0.0f, 0.0f);
        circle->numNormals++;
        isStopped = TRUE;
    }
    return isStopped;
}

/* Adds the limits of g_court that the player is at. (prototype name) */
int VB_Plyr_ColInnerArena(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;
    f32 radius = circle->radius;
    int isStopped = FALSE;

    if (!Player_StaysOnCourt(player)) {
        return FALSE;
    }
    if (circle->pos.z + radius > g_court.z) {
        Vec3_Set(&circle->normals[circle->numNormals], 0.0f, 0.0f, 1.0f);
        circle->numNormals++;
        isStopped = TRUE;
    } else if (circle->pos.z - radius < -g_court.z) {
        Vec3_Set(&circle->normals[circle->numNormals], 0.0f, 0.0f, -1.0f);
        circle->numNormals++;
        isStopped = TRUE;
    }
    if (circle->pos.x + radius > g_court.x) {
        Vec3_Set(&circle->normals[circle->numNormals], 1.0f, 0.0f, 0.0f);
        circle->numNormals++;
        isStopped = TRUE;
    } else if (circle->pos.x - radius < -g_court.x) {
        Vec3_Set(&circle->normals[circle->numNormals], -1.0f, 0.0f, 0.0f);
        circle->numNormals++;
        isStopped = TRUE;
    }
    return isStopped;
}

/* The net. (prototype name) */
int VB_Plyr_ColNet(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;
    f32 radius = circle->radius;
    int isStopped = FALSE;

    if (!Player_StaysBehindNet(player)) {
        return FALSE;
    }
    if (player->flags & PLAYER_FAR_SIDE) {
        if (player->body.circle.pos.x < gNetPos + radius + 0.1f) {
            Vec3_Set(&circle->normals[circle->numNormals], -1.0f, 0.0f, 0.0f);
            circle->numNormals++;
            isStopped = TRUE;
        }
    } else {
        if (player->body.circle.pos.x > -gNetPos - radius - 0.1f) {
            Vec3_Set(&circle->normals[circle->numNormals], 1.0f, 0.0f, 0.0f);
            circle->numNormals++;
            isStopped = TRUE;
        }
    }
    return isStopped;
}

/* The chair of the umpire. BUG: the test is the reverse of the ones for the net, the arena and the players.
   The chair stops nobody while VB_Plyr_SetAllPlyrCol() keeps the limits, and is the only one of the four that
   stops a player when it takes them away. (prototype name) */
int VB_Plyr_ColChair(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;
    f32 radius = circle->radius;
    int isStopped = FALSE;
    sVec3 way;

    if (Player_HitsChair(player)) {            // sic
        return FALSE;
    }
    Vec3_Subtract(&way, &gColChair.center, &circle->pos);
    if (Float_Sqrt(Vec3_Dot(&way, &way)) < gColChair.radius + radius) {
        Vec3_NormalizeFast(&way);
        Vec3_Copy(&circle->normals[circle->numNormals], &way);
        circle->numNormals++;
        isStopped = TRUE;
    }
    return isStopped;
}

/* The other players on his side of the net. (prototype name) */
int VB_Plyr_Col2Plyr(sPlayer *player) {
    sBodyCircle *circle = &player->body.circle;
    f32 radius = circle->radius;
    f32 otherRadius;
    sVec3 way;
    int isStopped = FALSE;
    int i;
    sPlayer *other;
    sBodyCircle *otherCircle;

    if (!Player_HitsPlayers(player)) {
        return FALSE;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        other = &g_players[i];
        otherCircle = &other->body.circle;
        otherRadius = otherCircle->radius;
        if (!Player_HitsPlayers(other)) {
            continue;
        }
        if (!Player_IsPresent(other)) {
            continue;
        }
        if (Vec3_IsEqual(&otherCircle->pos, &circle->pos)) {
            continue;
        }
        if (!(player->flags & PLAYER_FAR_SIDE) && (other->flags & PLAYER_FAR_SIDE)) {
            continue;
        }
        if ((player->flags & PLAYER_FAR_SIDE) && !(other->flags & PLAYER_FAR_SIDE)) {
            continue;
        }
        Vec3_Subtract(&way, &otherCircle->pos, &circle->pos);
        if (Float_Sqrt(Vec3_Dot(&way, &way)) < otherRadius + radius) {
            Vec3_NormalizeFast(&way);
            Vec3_ScaleBy(&way, 20.0f);
            Vec3_Copy(&circle->normals[circle->numNormals], &way);
            circle->numNormals++;
            isStopped = TRUE;
        }
    }
    return isStopped;
}

/* For debugging: red while something stops him. (prototype name) */
void VB_Plyr_DrawColSphere(sPlayer *player) {
    if (player->body.circle.numNormals != 0) {
        Prim_AddSphere(&player->body.circle.pos, 0.4f, Color_Pack(255, 255, 0, 0));
    } else {
        Prim_AddSphere(&player->body.circle.pos, 0.4f, Color_Pack(255, 0, 255, 0));
    }
}

/* Which way the net is: 1 or -1. (prototype name) */
f32 VB_Plyr_GetNetDirn(sPlayer *player) {
    if (player->flags & PLAYER_FAR_SIDE) {
        return -1.0f;
    }
    return 1.0f;
}

/* Where a player starts when he does not serve, 4 metres from the net. The side is the one that he is on now
   (PLAYER_FAR_SIDE), whatever his team. */
void Player_GetStartPosition(sPlayer *player, sVec3 *position) {
    if (player->flags & PLAYER_FAR_SIDE) {
        Vec3_Copy(position, &g_playerStartPositions[player->index & PLAYER_PARTNER]);
        return;
    }
    Vec3_Copy(position, &g_playerStartPositions[player->index | PLAYER_TEAM]);
}

/* Where a player starts, on his side. (prototype name) */
void VB_Plyr_GetStartPos2(u8 index, sVec3 *position) {
    if (g_players[index].flags & PLAYER_FAR_SIDE) {
        Vec3_Copy(position, &g_playerStartPositions[index & PLAYER_PARTNER]);
        return;
    }
    Vec3_Copy(position, &g_playerStartPositions[index | PLAYER_TEAM]);
}

/* The way that a player faces at the start: to the net, from the side that he is on now (PLAYER_FAR_SIDE). */
void Player_GetStartFacing(sPlayer *player, sVec2 *facing) {
    if (player->flags & PLAYER_FAR_SIDE) {
        Vec2_Copy(facing, &g_playerStartFacings[player->index & PLAYER_PARTNER]);
        return;
    }
    Vec2_Copy(facing, &g_playerStartFacings[player->index | PLAYER_TEAM]);
}

/* Where a player serves from, on the side that he is on now: 10.5 metres from the net, and the men 60 cm
   more. In Beach Bowls it is one place for all, at -7.5 along x. */
void Player_GetServePosition(sPlayer *player, sVec3 *position) {
    if (VB_Game_GetSubGame() == SUB_GAME_BEACH_BOWLS) {
        Vec3_Set(position, -7.5f, 0.0f, 0.0f);
        return;
    }
    if (player->flags & PLAYER_FAR_SIDE) {
        Vec3_Copy(position, &g_playerServePositions[player->index & PLAYER_PARTNER]);
        if (Player_GetSex(player) == SEX_MAN) {
            position->x += 0.6f;
        }
        return;
    }
    Vec3_Copy(position, &g_playerServePositions[player->index | PLAYER_TEAM]);
    if (Player_GetSex(player) == SEX_MAN) {
        position->x -= 0.6f;
    }
}

/* Where a player serves from, on his side, by sex. (prototype name) */
void VB_Plyr_GetServePos2(u8 index, sVec3 *position) {
    if (g_players[index].flags & PLAYER_FAR_SIDE) {
        Vec3_Copy(position, &g_playerServePositions[index & PLAYER_PARTNER]);
        if (Player_GetSex(&g_players[index]) == SEX_MAN) {
            position->x += 0.6f;
        }
        return;
    }
    Vec3_Copy(position, &g_playerServePositions[index | PLAYER_TEAM]);
    if (Player_GetSex(&g_players[index]) == SEX_MAN) {
        position->x -= 0.6f;
    }
}

/* The teams change sides. (prototype name) */
void VB_Plyr_SwitchSides(void) {
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        g_players[i].flags ^= PLAYER_FAR_SIDE;
    }
}

/* Shows or hides the players' marks for the kind of game. (prototype name) */
void VB_Plyr_Markers(void) {
    sPlayer *player;
    u8 i;

    if (!(g_game.flags & GAME_SUB_GAME)) {
        Marks_Hide(MARKS_THROW | MARKS_JACK | MARKS_TARGET);
    }
    if ((g_game.flags & GAME_FRONT_END) || (g_game.flags & (GAME_SUB_GAME | GAME_REPLAY)) == GAME_REPLAY) {
        Marks_Hide(MARKS_ALL_HEADS);
        // BUG: the aims of players 2 and 3 are left out: a replay does not hide them
        Marks_Hide(MARKS_SERVE | MARKS_ALL_VECTORS | MARKS_SPIKE_HELPER | MARKS_ARROWS | (MARKS_AIM << 0)
                   | (MARKS_AIM << 1));
        Marks_Hide(MARKS_ALL_STRENGTHS);
        Marks_Hide(MARKS_BALL_OFF);
    } else if (g_game.subGame == SUB_GAME_NERD_SMASH) {
        Marks_Hide(MARKS_ALL_STRENGTHS);
    } else {
        Marks_Show(MARKS_ALL_STRENGTHS);
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        player = &g_players[i];
        if (Player_IsPresent(player) && player->anim.pose) {
            Marks_SetHead(i, &player->anim.pose->pos[player->head]);
        }
    }
}

/* Finds the first VB_TRIG_BLENDIN of an animation. (prototype name) */
void VB_Plyr_CalcMaxBlendInFrame(int sex, sAnimEntry *entry) {
    int i;

    entry->maxBlendIn = 0;
    for (i = 0; i < entry->numEvents; i++) {
        sAnimEvent *event = &gpAnimTriggerList[sex][i + entry->firstEvent];

        if (event->kind == VB_TRIG_BLENDIN) {
            entry->maxBlendIn = event->firstFrame;
            break;
        }
    }
}

/* The number of the sub skeleton whose first bone has this name. The unknown ones get the next numbers.
   (prototype name) */
int VB_Plyr_GetSubSkelIdx(const char *name) {
    u8 i;

    for (i = 0; i < SUBSKEL_MAX; i++) {
        if (strlen(g_subSkelNames[i]) == 0) {
            break;
        }
        if (strstr(name, g_subSkelNames[i])) {
            return i;
        }
    }
    return gVBFreeSubSklSlot++;
}

/* Puts each sub skeleton of a file in the place that its name gives it, with a copy of its particles, or
   else with an animation of the player's. VB_FE_SetUpSubSkels() does this for the menus, with the particles
   of the file itself, and sets no animation up. (prototype name) */
void VB_Plyr_AddSkelSet(sPlayer *player, sSubSkelSet *set) {
    sSubSkel *subSkel;
    int part;
    u32 i;
    int numAnims = 0;

    gVBFreeSubSklSlot = FIRST_UNNAMED_SUBSKEL;
    memset(player->subSkels, 0, sizeof(player->subSkels));
    if (!set) {
        return;
    }
    subSkel = set->subSkels;
    for (i = 0; i < set->numSubSkels; i++) {
        part = VB_Plyr_GetSubSkelIdx(subSkel->skel->bones[1].name);
        if (part != -1) {
            player->subSkels[part] = *subSkel;
            if (player->subSkels[part].system) {
                sVBParticleSystem *system;

                system = Mem_MallocFromHeap(subSkel->systemSize, "VB Particle Sys", gMemMainHeap);
                player->subSkels[part].system = system;
                memcpy(system, subSkel->system, subSkel->systemSize);
                VBPart_Link(system);
                system->numIterConstraint = 3;
                if (part == SUBSKEL_3 || part == SUBSKEL_4) {
                    Vec3_Set(&system->gravity.xyz, 0.0f, -0.02f, 0.0f);
                } else {
                    Vec3_Set(&system->gravity.xyz, 0.0f, -5.0f, 0.0f);
                }
            } else {
                player->subSkels[part].anim = &player->extraAnims[numAnims++];
                VB_Anim_Init(player->subSkels[part].anim, player->subSkels[part].skel, &gSubSkelAnimOut);
            }
        }
        subSkel++;
    }
}

/* Starts an animation of the hands or of the face. (prototype name) */
void VB_Plyr_SubSkelAnimSet(sPlayer *player, int part, int anim) {
    sPlayerAnim *extra = player->subSkels[part].anim;

    if (extra) {
        VB_Anim_Construct(extra, &g_anims[EXTRA_ANIMS][anim], g_game.time);
    }
}

#define SUBSKEL_STEP        16                  // in milliseconds
#define SUBSKEL_MAX_TIME    32                  // the most that one call makes up for

/* Moves the sub skeletons of the players: those with particles, in steps of 16 ms. (prototype name) */
void VB_Plyr_AnimateAllSubSkels(int elapsed) {
    static u32 subSkelSteps = 0;                // a clock for the particles
    sPlayer *player;
    u32 i;
    u32 j;

    subSkelSteps++;
    for (i = 0; i < MAX_PLAYERS; i++) {
        player = &g_players[i];
        if (Player_IsPresent(player)) {
            for (j = 0; j < SUBSKEL_MAX; j++) {
                if (player->subSkels[j].system) {
                    VB_Plyr_AnimateSubSkel(subSkelSteps * SUBSKEL_STEP, player, j);
                } else {
                    VB_Plyr_AnimateSubSkel(g_game.time, player, j);
                }
            }
        }
    }
    for (elapsed -= SUBSKEL_STEP; elapsed > 0 && elapsed < SUBSKEL_MAX_TIME; elapsed -= SUBSKEL_STEP) {
        subSkelSteps++;
        for (i = 0; i < MAX_PLAYERS; i++) {
            player = &g_players[i];
            if (Player_IsPresent(player)) {
                for (j = 0; j < SUBSKEL_MAX; j++) {
                    if (player->subSkels[j].system) {
                        VB_Plyr_AnimateSubSkel(subSkelSteps * SUBSKEL_STEP, player, j);
                    }
                }
            }
        }
    }
    g_game.flags &= ~GAME_ALL_TELEPORTED;
}

/* Changes the animation of the hands or of the face, over some frames. (prototype name) */
void VB_Plyr_SubSkelAnimStartBlend(sPlayer *player, int part, int anim, int blendFrames, int lastframe) {
    sPlayerAnim *extra = player->subSkels[part].anim;

    player->subSkels[part].unkC = lastframe;
    if (!extra) {
        return;
    }
    if (extra->layers[0].anim->index == g_anims[EXTRA_ANIMS][anim].index) {
        return;
    }
    extra->blendFrames = 5;
    extra->flags |= PLANIM_CHANGING;
    extra->layers[1] = extra->layers[0];
    VB_Anim_Construct(extra, &g_anims[EXTRA_ANIMS][anim], g_game.time);
    AnimState_ReplaceAtFrame(&extra->layers[1].state, &extra->layers[0].state, -blendFrames, 0, blendFrames,
                             g_game.time);
}

#define STEP_MS             60                  // sic: they play at 60 frames in a second
#define PART_FRAME_RATE     60.0f

// Plays an animation of a part of the body from its first frame, which is at time 0
#define ANIM_STATE_SET_PART(state, data, partSkel) \
    (state).anim = (data); \
    (state).frames = (u8 *)(data)->frames; \
    (state).skel = (partSkel); \
    (state).firstFrame = 0; \
    (state).framesPerSecond = PART_FRAME_RATE; \
    (state).msPerFrame = 1000.0f / PART_FRAME_RATE; \
    (state).startTime = 0; \
    (state).endTime = (data)->numFrames * STEP_MS

/* Moves the bones of a sub skeleton: with its particles, or else with the animations that the one of the body
   asks for. The first four locals of the second block are declared in the order of the prototype
   (pSSAnimCtrl, pSubAnimOut, copyNodes, outputIdx): it decides the schedule before the call of
   Player_GetSex(). (prototype name) */
void VB_Plyr_AnimateSubSkel(u32 time, sPlayer *player, int part) {
    sSubSkel *subSkel = &player->subSkels[part];
    sSkelPose *pose = player->anim.pose;
    sVec3 *pos = &pose->pos[subSkel->parentBone];
    sMat33 *rot = &pose->rot[subSkel->parentBone];
    u32 i;

    if (subSkel->skel == NULL) {
        return;
    }
    if (subSkel->system) {
        sVec3 start;
        sVec3 end;
        sVBCollider *collider = subSkel->system->colliders;
        u32 numColliders = ((u32)subSkel->system->particles - (u32)collider) / sizeof(sVBCollider);
        sVBSphere *sphere;                  // these three: what the collider moves, inside the system
        sVBPlane *plane;
        sVBLimb *limb;

        if (subSkel->system->particles) {
            for (i = 0; i < numColliders; i++, collider++) {
                Vec3_Rotate(&start, &collider->pos, &pose->quat[collider->bone]);
                Vec3_Offset(&start, &pose->pos[collider->bone]);
                if (collider->kind == COLLIDER_SPHERE) {
                    sphere = (sVBSphere *)((u32)subSkel->system + collider->target);
                    Vec3_Copy(&sphere->center, &start);
                } else {
                    Vec3_Rotate(&end, &collider->end, &pose->quat[collider->bone]);
                    if (collider->kind == COLLIDER_PLANE) {
                        plane = (sVBPlane *)((u32)subSkel->system + collider->target);
                        Vec3_Copy(&plane->pos, &start);
                        Vec3_Copy(&plane->normal, &end);
                    } else {
                        limb = (sVBLimb *)((u32)subSkel->system + collider->target);
                        Vec3_Copy(&limb->pos, &start);
                        limb->length = Vec3_GetLength(&end);
                        Vec3_Copy(&limb->direction.xyz, &end);
                        limb->direction.w = 0.0f;
                        Vec3_NormalizeFast(&limb->direction.xyz);
                    }
                }
            }
        }
        if (VB_Plyr_CheckShift(subSkel, pos, rot)) {
            VB_Plyr_ApplyShift(subSkel, pos, rot);
        }
        Vec3_Copy(&subSkel->lastPos, pos);
        Mat33_Copy(&subSkel->lastRot, rot);
        if (g_game.flags & (GAME_TELEPORTED << player->index)) {
            VB_Plyr_ResetPtlSys(subSkel, pos, rot, time);
        }
        VBPart_Update(subSkel->system, pos, rot, time);
        SubSkel_Pose(subSkel, pose, rot, 0, strstr(subSkel->skel->bones[0].name, "Head") != NULL);
    } else {
        sPlayerAnim *anim = subSkel->anim;
        sSkelPose *partPose = anim->pose;
        int numBones = subSkel->skel->numBones - 1;
        int firstBone = subSkel->firstBone;
        u32 fromFirst = 0;
        u32 startTime;
        u32 fromTime;
        u32 toLast;
        int fromAnim;
        int toAnim;
        u32 toTime;
        u32 frameTime = player->anim.layers[0].state.framesPerSecond;
        int sex;
        int number;
        sAnimEntry *entry;
        u32 frame;

        toLast = player->anim.layers[0].state.anim->numFrames;
        fromAnim = s_restAnims[part];
        startTime = player->anim.layers[0].state.startTime;
        fromTime = startTime;
        toAnim = fromAnim;
        sex = Player_GetSex(player);
        frame = (time - player->anim.layers[0].state.startTime) / STEP_MS;
        number = player->anim.layers[0].anim->index - g_anims[sex][0].index;
        entry = &g_anims[sex][number];
        toTime = startTime + toLast * frameTime;

        if (entry->numEvents > 50) {
            printf(" LOADS OF TRIGGERS %d [%d].\n", entry->numEvents, player->anim.layers[0].anim->index);
        }
        for (i = entry->firstEvent; i < entry->firstEvent + entry->numEvents; i++) {
            sAnimEvent *event = &gpAnimTriggerList[sex][i];

            if (event->kind == ANIM_EVENT_EXTRA && event->u.extra.part == part) {
                u32 last = event->lastFrame;

                if (event->firstFrame < frame && fromFirst < event->firstFrame) {
                    fromTime = last * frameTime + startTime;
                    fromAnim = event->u.extra.anim;
                    fromFirst = event->firstFrame;
                }
                if (frame < last && last < toLast) {
                    toAnim = event->u.extra.anim;
                    toLast = last;
                    toTime = event->firstFrame * frameTime + startTime;
                }
            }
        }
        if (toAnim != fromAnim) {
            sAnim *fromData = g_anims[EXTRA_ANIMS][fromAnim].data;
            sAnim *toData = g_anims[EXTRA_ANIMS][toAnim].data;

            ANIM_STATE_SET_PART(anim->layers[0].state, fromData, subSkel->skel);
            anim->layers[0].state.blendStartTime = fromTime;
            anim->layers[0].state.blendEndTime = toTime;
            anim->layers[0].state.blendFrames = (toTime - fromTime) / STEP_MS;
            ANIM_STATE_SET_PART(anim->layers[1].state, toData, subSkel->skel);
            Anim_PoseChange(partPose, &anim->layers[0].state, &anim->layers[1].state, time, pos, rot,
                            pos, rot, TRUE);
        } else {
            sAnim *data = g_anims[EXTRA_ANIMS][toAnim].data;

            ANIM_STATE_SET_PART(anim->layers[0].state, data, subSkel->skel);
            Anim_Pose(partPose, &anim->layers[0].state, time, pos, rot, TRUE);
        }
        memcpy(&pose->pos[firstBone], &partPose->pos[1], numBones * sizeof(sVec3));
        memcpy(&pose->rot[firstBone], &partPose->rot[1], numBones * sizeof(sMat33));
        memcpy(&pose->quat[firstBone], &partPose->quat[1], numBones * sizeof(sQuat));
    }
}

/* Frees the particles of the players. (prototype name) */
void VB_Plyr_FreeAllPtlSys(void) {
    u32 i;
    u32 j;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (player->subSkels) {
            for (j = 0; j < SUBSKEL_MAX; j++) {
                sVBParticleSystem *system = player->subSkels[j].system;

                if (system) {
                    Mem_SetHeap(gMemMainHeap);
                    Mem_Free(system);
                    Mem_SetHeap(gMemSmallHeap);
                    player->subSkels[j].system = NULL;
                }
            }
        }
    }
}

/* Has the parent bone jumped, or turned too much, since the last update? (prototype name) */
int VB_Plyr_CheckShift(sSubSkel *subSkel, const sVec3 *pos, const sMat33 *rot) {
    sVec3 way;
    const sVec3 *looking = &rot->rows[2];
    const sVec3 *lastLooking = &subSkel->lastRot.rows[2];
    f32 cosine = Vec3_Dot(looking, lastLooking);

    if (cosine < 0.8f) {
        return TRUE;
    }
    Vec3_Subtract(&way, pos, &subSkel->lastPos);
    if (Vec3_GetLengthSquared(&way) > 0.25f) {
        return TRUE;
    }
    return FALSE;
}

/* Takes the free particles with the parent bone, as if they had been tied to it since the last update.
   (prototype name) */
void VB_Plyr_ApplyShift(sSubSkel *subSkel, const sVec3 *pos, const sMat33 *rot) {
    sVBParticleSystem *system = subSkel->system;
    sVBParticle *particle;
    sMat33 turn;
    u32 i;

    Mat33_TransposedMul(&turn, &subSkel->lastRot, rot);
    for (i = system->numFixed, particle = &system->particles[i]; i < system->numParticles; i++, particle++) {
        sVec3 now;
        sVec3 before;

        Vec3_OffsetBack(&particle->pos[0].xyz, &subSkel->lastPos);
        Vec3_OffsetBack(&particle->pos[1].xyz, &subSkel->lastPos);
        Vec3_Copy(&now, &particle->pos[0].xyz);
        Vec3_Copy(&before, &particle->pos[1].xyz);
        Vec3_MulMat(&particle->pos[0].xyz, &now, &turn);
        Vec3_MulMat(&particle->pos[1].xyz, &before, &turn);
        Vec3_Offset(&particle->pos[0].xyz, pos);
        Vec3_Offset(&particle->pos[1].xyz, pos);
    }
}

/* Moves the particles as far as the first one has gone. `position` is not used, and nothing calls this.
   (prototype name) */
void VB_Plyr_TeleportPtlSys(sVBParticleSystem *system, const sVec3 *position) {
    sVBParticle *particle;
    u32 i;
    u32 current = system->current;
    u32 previous = current ^ 1;
    sVec3 moved;

    Vec3_Subtract(&moved, &system->particles[0].pos[current].xyz, &system->particles[0].pos[previous].xyz);
    for (i = 0, particle = system->particles; i < system->numParticles; i++, particle++) {
        Vec3_Offset(&particle->pos[0].xyz, &moved);
        Vec3_Offset(&particle->pos[1].xyz, &moved);
    }
}

/* Moves the free particles with the first one, by a part of the way that it has gone. (prototype name) */
void VB_Plyr_ShiftPtlSys(sVBParticleSystem *system, f32 scale) {
    sVBParticle *particle;
    u32 current = system->current;
    u32 previous = current ^ 1;
    u32 i;
    sVec3 moved;

    Vec3_Subtract(&moved, &system->particles[0].pos[current].xyz, &system->particles[0].pos[previous].xyz);
    Vec3_ScaleBy(&moved, scale);
    for (i = system->numFixed, particle = &system->particles[i]; i < system->numParticles; i++, particle++) {
        Vec3_Offset(&particle->pos[0].xyz, &moved);
        Vec3_Offset(&particle->pos[1].xyz, &moved);
    }
}

/* Puts the particles where the bones are at rest, without any speed. (prototype name) */
void VB_Plyr_ResetPtlSys(sSubSkel *subSkel, const sVec3 *pos, const sMat33 *rot, u32 time) {
    sVBParticleSystem *system = subSkel->system;
    sSkel *skel = subSkel->skel;
    sVec3 place;
    int index;
    sVBParticle *particle;
    u32 i;

    if (system == NULL || skel == NULL) {
        return;
    }
    system->time = time - 16;
    if (system->flags & VBPART_BONES) {
        for (i = 0; i < skel->numBones; i++) {
            index = subSkel->particles[i].particle;
            particle = &system->particles[index];
            Vec3_MulMat(&place, &skel->bones[i].pos, &rot[index]);      // sic: the bone is `i`
            Vec3_Offset(&place, pos);
            Vec3_Copy(&particle->pos[0].xyz, &place);
            Vec3_Copy(&particle->pos[1].xyz, &place);
        }
    } else {
        for (i = 0; i < skel->numBones; i++) {
            index = subSkel->particles[i].particle;
            particle = &system->particles[index];
            Vec3_MulMat(&place, &skel->bones[i].pos, rot);
            Vec3_Offset(&place, pos);
            Vec3_Copy(&particle->pos[0].xyz, &place);
            Vec3_Copy(&particle->pos[1].xyz, &place);
        }
    }
}

int Player_GetSex(sPlayer *player) {
    return player->character->sex;
}

int Player_GetSexByIndex(u8 index) {
    return g_players[index].character->sex;
}

/* Sets the level of detail of the player's skin: 0, 1 or SKIN_... (prototype name) */
void VB_Plyr_SetLOD(sPlayer *player, int detail) {
    player->skinDetail = detail;
}

/* Lets the players go anywhere, or only where the game lets them. (prototype name) */
void VB_Plyr_SetAllPlyrCol(u8 hasLimits) {
    sPlayer *player;
    u8 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        player = &g_players[i];
        if (hasLimits) {
            Player_SetHitsPlayers(player);
            Player_SetStaysOnCourt(player);
            Player_SetStaysBehindNet(player);
            Player_SetHitsChair(player);
        } else {
            Player_SetPassesPlayers(player);
            Player_SetLeavesCourt(player);
            Player_SetCrossesNet(player);
            Player_SetPassesChair(player);
        }
    }
}

/* Chooses what the player holds: at random, the same, or the one given. (prototype name) */
void VB_Plyr_SetAdditionalObject(sPlayer *player, int shape) {
    switch (shape) {
    case HELD_SHAPE_ANY:
        player->heldShape = Random_GetUnsignedRange(0, 1);
        break;
    case HELD_SHAPE_SAME:
        break;
    default:
        player->heldShape = shape;
        break;
    }
}

/* Takes the held object away from the player. (prototype name) */
void VB_Plyr_RemoveAdditionalObject(sPlayer *player) {
    VB_Plyr_SetAdditionalObject(player, HELD_SHAPE_NONE);
}

#define FAR_SQUARED         (6.0f * 6.0f)       // metres from the camera, to use the second skin

/* Draws the body of a player, with the skin that `skinDetail` says. (prototype name) */
void VB_Plyr_Render(sPlayer *player) {
    if (g_switches.useFirstSkin) {
        player->skins[0]->textures = player->skinTextures[0];
        player->skins[1]->colors = NULL;
        Skin_Draw(player->skins[0], player->anim.pose, player->pExtSkl);
    } else if (player->skinDetail < 2) {
        player->skins[player->skinDetail]->textures = player->skinTextures[player->skinDetail];
        player->skins[player->skinDetail ^ 1]->colors = NULL;
        Skin_Draw(player->skins[player->skinDetail], player->anim.pose, player->pExtSkl);
    } else {
        int detail = 0;

        switch (player->skinDetail) {
        case SKIN_BY_DISTANCE: {
            sVec3 way;

            Vec3_Subtract(&way, &player->position, &g_rdr.camera->pos);
            if (Vec3_GetLengthSquared(&way) > FAR_SQUARED) {
                detail = 1;
            }
            break;
        }
        case SKIN_UNTIL_FAR: {
            sVec3 way;

            Vec3_Subtract(&way, &player->position, &g_rdr.camera->pos);
            if (Vec3_GetLengthSquared(&way) > FAR_SQUARED) {
                detail = 1;
                player->skinDetail = detail;
            }
            break;
        }
        }
        player->skins[detail]->textures = player->skinTextures[detail];
        player->skins[detail ^ 1]->colors = NULL;
        Skin_Draw(player->skins[detail], player->anim.pose, player->pExtSkl);
    }
}

/*
 * The animation of a scene of two players. There are three for each scene, and the last one is for a man and
 * a woman. `which` is 0 or 1, or -1 for the one that the other player does not have. (prototype name)
 */
int VB_Plyr_GetPairedAnim(sPlayer *player, int anim, int which) {
    sPlayer *partner = &g_players[player->index ^ PLAYER_PARTNER];
    int isMixed = Player_GetSex(player) != Player_GetSex(partner);
    u32 partnerAnim;
    int first;
    u32 partnerPaired;
    int number;
    int isPartnerPaired;

    first = (anim - FIRST_PAIRED_ANIM) * 3;
    first += FIRST_SCENE_ANIM;
    if (isMixed) {
        number = 2;
    } else if (which == -1) {
        partnerAnim = VB_Anim_Get(&partner->anim);
        isPartnerPaired = partnerAnim >= FIRST_SCENE_ANIM && partnerAnim <= LAST_SCENE_ANIM;
        if (isPartnerPaired) {
            // From here on, partnerAnim is the number of the partner's animation in its scene
            partnerPaired = partnerAnim - FIRST_SCENE_ANIM;
            partnerAnim = partnerPaired % 3;
            partnerPaired /= 3;
            partnerPaired += FIRST_PAIRED_ANIM;
            number = 0;
            if (anim == partnerPaired) {
                number = partnerAnim ^ 1;
            }
        } else {
            number = 0;
        }
    } else {
        number = which;
    }
    return first + number;
}
