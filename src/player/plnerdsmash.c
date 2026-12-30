// plnerdsmash.c -- players of Nerd Smash
//
// Names are invented unless noted.

#include "ai.h"
#include "common.h"
#include "fsm.h"
#include "game.h"
#include "gstate.h"
#include "nerd.h"
#include "player.h"
#include "plstate.h"
#include "random.h"
#include "team.h"
#include "vec.h"

static void PlNerdSmash_Init(sPlayer *player);
static void PlNerdSmash_Reset(sPlayer *player, u32 state);
static void PlNerdSmash_Update(sPlayer *player, int runAi);
static eMovement PlNerdSmash_GetMovement(sPlayer *player);
static ePlayerLimits PlNerdSmash_GetLimits(sPlayer *player);
static int  PlNerdSmash_IsDependentState(sPlayer *player);
static void PlNerdSmash_Start(void);
static eActionSet PlNerdSmash_GetActionSet(sPlayer *player);
static int  PlNerdSmash_IsServing(sPlayer *player);
static int  PlNerdSmash_IsAttacking(sPlayer *player);
static void PlNerdSmash_TakeBall(void);
static void PlNerdSmash_ChooseAim(void);
static void PlNerdSmash_AimAttack(void);
static void PlNerdSmash_UpdateState(void);

char g_plNerdSmashName[40] = "NULL";

sPlayerMode g_plNerdSmashMode = {
    PlNerdSmash_Init,
    PlNerdSmash_Reset,
    PlNerdSmash_Update,
    PlNerdSmash_GetMovement,
    PlNerdSmash_GetLimits,
    PlNerdSmash_IsDependentState,
    PlNerdSmash_Start,
    PlNerdSmash_GetActionSet,
    PlNerdSmash_IsServing,
    PlNerdSmash_IsAttacking
};

sFsmTransition g_plNerdSmashTransitions[] = {
    /*  0 */ { PlCond_HasChosenAttack, PSTATE_NERD_SMASH_ATTACK_GO },
    /*  1 */ { PlCond_HasChosenHit, PSTATE_NERD_SMASH_THIRD_GO },
    /*  2 */ { PlCond_IsSwingTime, PSTATE_NERD_SMASH_THIRD_SWING },
    /*  3 */ { PlCond_HasHitThird, PSTATE_NERD_SMASH_THIRD_HIT },
    /*  4 */ { PlCond_IsFree, PSTATE_NERD_SMASH_NONE },    // no state uses it
    /*  5 */ { PlCond_IsThirdNext, PSTATE_NERD_SMASH_THIRD_MINE },
    /*  6 */ { PlCond_HasJustTouched, PSTATE_NERD_SMASH_THIRD_AFTER },
    /*  7 */ { PlCond_HasChosenAttack, PSTATE_NERD_SMASH_ATTACK_GO },    // no state uses it
    /*  8 */ { PlCond_IsSwingTime, PSTATE_NERD_SMASH_ATTACK_SWING },
    /*  9 */ { PlCond_HasHitThird, PSTATE_NERD_SMASH_ATTACK_HIT },
    /* 10 */ { PlCond_HasJustTouched, PSTATE_NERD_SMASH_ATTACK_AFTER }
};

u32 g_plNerdSmashGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_plNerdSmashStates[] = {
    // PSTATE_NERD_SMASH_THIRD_MINE
    { Ai_ClearShot, NULL, PlNerdSmash_TakeBall, NULL, NULL, NULL,
      { 0, 1, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_THIRD_PARTNERS
    { NULL, NULL, Ai_WaitForBall, NULL, NULL, VB_PlyrHit_ShowSafePosition,
      { FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_THIRD_GO
    { NULL, NULL, Ai_HoldShot, Hit_GoForReturn, NULL, Hit_Wait,
      { 2, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_THIRD_SWING
    { NULL, NULL, Ai_HoldShot, Hit_StartSwing, NULL, Hit_UpdateButton,
      { 3, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_THIRD_HIT
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 5, 6, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_THIRD_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_THIRD_MISSED
    { Ai_ClearShot, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_ATTACK_GO
    { PlNerdSmash_ChooseAim, NULL, PlNerdSmash_AimAttack, Attack_EnterGo, NULL, Attack_UpdateGo,
      { 8, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_ATTACK_SWING
    { NULL, NULL, PlNerdSmash_AimAttack, Attack_EnterSwing, NULL, Attack_UpdateAim,
      { 9, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_ATTACK_HIT
    { NULL, Ai_ClearShot, PlNerdSmash_AimAttack, NULL, Attack_ExitHit, Attack_UpdateAim,
      { 5, 10, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_ATTACK_AFTER
    { NULL, Ai_ClearShot, Ai_FollowUp, NULL, Hit_Stop, NULL,
      { 5, FSM_NO_TRANSITION } },
    // PSTATE_NERD_SMASH_NONE
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_plNerdSmashFsm = {
    g_plNerdSmashStates - PSTATE_NERD_SMASH_THIRD_MINE,
    g_plNerdSmashTransitions,
    PlNerdSmash_UpdateState,
    g_plNerdSmashGlobalTransitions,
    PSTATE_NERD_SMASH_THIRD_MINE,
    PSTATE_NERD_SMASH_NONE
};

/* How the player moves in his state, for sPlayer.movement: MOVEMENT_NORMAL in all of them but
   PSTATE_NERD_SMASH_NONE, where his stick and his buttons do nothing. */
static eMovement PlNerdSmash_GetMovement(sPlayer *player) {
    switch (player->state) {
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
            return MOVEMENT_NORMAL;
        default:
            return MOVEMENT_NO_CTRL;
    }
}

/* What the buttons do: an attack, during the play and while his ball may be attacked with, and nothing
   otherwise. */
static eActionSet PlNerdSmash_GetActionSet(sPlayer *player) {
    if (g_nerdSmash.state == GSTATE_NERD_SMASH_PLAY && (g_balls[player->ball].flags & BALL_ATTACKABLE)) {
        return ACTIONS_ATTACK;
    }
    return ACTIONS_NONE;
}

static ePlayerLimits PlNerdSmash_GetLimits(sPlayer *player) {
    return LIMITS_AREA;
}

static int PlNerdSmash_IsDependentState(sPlayer *player) {
    return FALSE;
}

static int PlNerdSmash_IsServing(sPlayer *player) {
    return FALSE;
}

/* Is he in an attack, from when he goes for it until the hit? After it he is not. */
static int PlNerdSmash_IsAttacking(sPlayer *player) {
    switch (player->state) {
        case PSTATE_NERD_SMASH_ATTACK_GO:
        case PSTATE_NERD_SMASH_ATTACK_SWING:
        case PSTATE_NERD_SMASH_ATTACK_HIT:
            return TRUE;
        default:
            return FALSE;
    }
}

/* Gives the player the machine of this game. */
static void PlNerdSmash_Init(sPlayer *player) {
    player->fsm = &g_plNerdSmashFsm;
    player->state = PSTATE_NERD_SMASH_NONE;
    player->speechSoundSource = -1;
    PlNerdSmash_Start();
}

/* Changes the state of a player, who becomes the current one (g_player). */
static void PlNerdSmash_SetState(sPlayer *player, u32 state) {
    sFsm *fsm = player->fsm;
    int isComputer = Player_IsComputer(player);
    u32 *currentState = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_SetState(state, fsm, currentState, isComputer);
}

/* Puts the player in `state` as if it came from the empty last one: the present state is not left. */
static void PlNerdSmash_Reset(sPlayer *player, u32 state) {
    player->state = PSTATE_NERD_SMASH_NONE;
    PlNerdSmash_SetState(player, state);
}

static void PlNerdSmash_Start(void) {
    PlNerdSmash_Reset(&g_players[0], PSTATE_NERD_SMASH_NONE);
    Team_ResetTouches(0);
    PlCond_SetName(g_plNerdSmashName);
}

/* Runs the machine of a player for one step: one change of state at most, and then the handlers of the state
   he is in. `runAi` runs those of the A.I. too. The player becomes the current one (g_player). */
static void PlNerdSmash_Update(sPlayer *player, int runAi) {
    sFsm *fsm = player->fsm;
    u32 *state = &player->state;

    g_player = player;
    g_playerTeam = &g_teams[PLAYER_TEAM_INDEX(player)];
    g_playerSkills = Player_GetSkills(player);
    Fsm_CheckTransitions(fsm, state, runAi);
    player->movement = PlNerdSmash_GetMovement(player);
    if (runAi) {
        Fsm_Update(fsm, state, TRUE);
    }
    Fsm_Update(fsm, state, FALSE);
}

static void PlNerdSmash_UpdateState(void) {
}

/* Chooses a shot for the computer, by the x of the best target, and keeps the one that he has already chosen.
   The power is chosen anew in each call, from 60 to 100%. */
static void PlNerdSmash_ChooseShot(void) {
    if (g_player->selectedShot == AI_SHOT_NONE) {
        f32 x;
        f32 z;

        Nerds_ChooseTarget(&x, &z);
        if (x > -1.5) {
            g_player->selectedShot = AI_SHOT_BOTH;
        } else if (x > -3.0) {
            g_player->selectedShot = AI_SHOT_CROSS;
        } else {
            g_player->selectedShot = AI_SHOT_SQUARE;
        }
    }
    g_player->desiredShotPower = Random_GetUnsignedRange(60, 100) * 0.01f;
}

/* Stops what g_player was doing: his action, his buttons and his script. His ball may not be attacked with.
   The hit and the controls that it clears are those of player 0, whoever he is. Nothing calls it. */
void PlNerdSmash_ResetPlayer(void) {
    sPlayer *player = g_player;

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    g_balls[player->ball].flags |= BALL_FLAGS_RESET;
    g_balls[player->ball].flags &= ~BALL_ATTACKABLE;
    gVBPlyrHit[0].flags = 0;
    Controls_ClearPlayer(0);
}

static void PlNerdSmash_ChooseAim(void) {
    Nerds_ChooseTarget(&g_player->vAimingPos.x, &g_player->vAimingPos.z);
}

/* Runs to where his ball will be, chooses a shot and presses its button. */
static void PlNerdSmash_TakeBall(void) {
    Ai_MoveToBall();
    PlNerdSmash_ChooseShot();
    Ai_PressShot();
}

/* The attack of the computer: chooses the target anew in each step, turns the aim to it with the stick, and
   holds the button of the shot for as long as he wants. The stick goes further in the harder games, half as
   far when the aim is less than 2 metres away, and not at all below 20 centimetres. */
static void PlNerdSmash_AimAttack(void) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[g_player->index];
    f32 speed;
    f32 distance = 0.0f;
    f32 scale;
    sVec2 target;
    sVec2 position;
    sVec2 move;

    if (NerdSmash_IsLevel0()) {
        speed = 0.5f;
    } else if (NerdSmash_IsLevel1()) {
        speed = 0.8f;
    } else {
        speed = 1.0f;
    }
    Nerds_ChooseTarget(&g_player->vAimingPos.x, &g_player->vAimingPos.z);
    position.x = g_player->vAimingPos.x;
    position.y = g_player->vAimingPos.z;
    target = aim->target;
    move.x = position.y - target.y;
    move.y = position.x - target.x;
    Vec2_Normalize(&move, &distance);
    if (distance < 0.2f) {
        scale = 0.0f;
    } else if (distance > 0.2f && distance < 2.0f) {
        scale = speed * 0.5f;
    } else {
        scale = speed;
    }
    Vec2_ScaleBy(&move, scale);
    Ai_SetStick(g_player->index, move.x, move.y);
    Ai_HoldShot();
}
