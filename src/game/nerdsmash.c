// nerdsmash.c -- flow of Nerd Smash
//
// Names are invented unless noted.

#include "cameras.h"
#include "common.h"
#include "court.h"
#include "fsm.h"
#include "fx.h"
#include "game.h"
#include "gstate.h"
#include "hud.h"
#include "libc.h"
#include "nerd.h"
#include "player.h"
#include "plhit.h"
#include "plstate.h"
#include "random.h"
#include "res.h"
#include "sand.h"
#include "snapshot.h"
#include "sound.h"
#include "team.h"
#include "vec.h"

#define BALLS_PER_PLAYER    2
#define NUM_BALLS           (NERD_SMASH_PLAYERS * BALLS_PER_PLAYER)
#define FREEZE_TIME         10000           // in milliseconds

static void NerdSmash_Init(void);
static void NerdSmash_Update(void);
static void NerdSmash_Reset(void);
static void NerdSmash_Restart(void);
static int  NerdSmash_GetPauseMenu(void);
static void NerdSmash_Unfreeze(void);
static void NerdSmash_PlacePlayer(u8 index);
static void NerdSmash_UpdateTimer(void);
static void NerdSmash_ShowTimer(void);
static void NerdSmash_ShowScore(void);
static int  VB_SMGM3TransTest_IntroDone(void);
static int  VB_SMGM3TransTest_InitPlyrDone(void);
static int  VB_SMGM3TransTest_InitBallDone(void);
static int  NerdSmash_IsTimeUp(void);
static int  VB_SMGM3TransTest_SmashFailed(void);
static int  VB_SMGM3TransTest_SmashSucceeded(void);
static int  VB_SMGM3TransTest_Quit(void);
static int  NerdSmash_IsReadyDone(void);
static int  NerdSmash_IsPlayer1Done(void);
static int  NerdSmash_IsPlayer2Done(void);
static int  NerdSmash_IsTimeForVersus(void);
static int  NerdSmash_IsVersusDone(void);
static int  NerdSmash_IsTimeUpDone(void);
static int  NerdSmash_IsResultDone(void);
static int  NerdSmash_IsIntroSkipped(void);
static int  NerdSmash_IsIntroSkipDone(void);
static void NerdSmash_EnterVenue(void);
static void NerdSmash_LeaveVenue(void);
static void NerdSmash_EnterPlayer1(void);
static void NerdSmash_LeavePlayer1(void);
static void NerdSmash_UpdatePlayer(void);
static void NerdSmash_EnterPlayer2(void);
static void NerdSmash_LeavePlayer2(void);
static void NerdSmash_EnterVersus(void);
static void NerdSmash_LeaveVersus(void);
static void NerdSmash_EnterIntroSkip(void);
static void NerdSmash_UpdateIntroSkip(void);
static void NerdSmash_EnterReady(void);
static void NerdSmash_LeaveReady(void);
static void NerdSmash_EnterPlay(void);
static void NerdSmash_UpdatePlay(void);
static void NerdSmash_EnterTimeUp(void);
static void NerdSmash_LeaveTimeUp(void);
static void NerdSmash_EnterResult(void);
static void NerdSmash_LeaveResult(void);
static void VB_SMGM3Entry_PostSmash(void);
static void VB_SMGM3Exit_SmashFail(void);
static void VB_SMGM3Exit_SmashSuccess(void);
static void VB_SMGM3Entry_Quit(void);
static void NerdSmash_UpdateState(void);

u32 gVB_SMGM3_CurrentBallIndex = 0;         // nothing uses it (prototype name)

sGameMode g_nerdSmashMode = {
    NerdSmash_Init,
    NerdSmash_Update,
    NerdSmash_Reset,
    NerdSmash_Restart,
    NerdSmash_GetPauseMenu,
    0
};

char g_nerdSmashName[40] = "NULL";

// Those to GSTATE_MATCH_VENUE go to 0, a state of another machine: in the prototype they go to states that
// this game no longer has. None of them is ever tried: 7 and 8 come after GSTATE_NERD_SMASH_POST_SMASH, to
// which no transition leads.
sFsmTransition g_nerdSmashTransitions[] = {
    /*  0 */ { VB_SMGM3TransTest_IntroDone, GSTATE_NERD_SMASH_PLAYER_1 },
    /*  1 */ { VB_SMGM3TransTest_InitPlyrDone, GSTATE_MATCH_VENUE },    // no state uses it
    /*  2 */ { VB_SMGM3TransTest_InitBallDone, GSTATE_MATCH_VENUE },    // no state uses it
    /*  3 */ { PlCond_Always, GSTATE_MATCH_VENUE },    // no state uses it
    /*  4 */ { NerdSmash_IsTimeUp, GSTATE_NERD_SMASH_TIME_UP },
    /*  5 */ { VB_SMGM3TransTest_SmashFailed, GSTATE_NERD_SMASH_SMASH_FAIL },
    /*  6 */ { VB_SMGM3TransTest_SmashSucceeded, GSTATE_NERD_SMASH_SMASH_SUCCESS },
    /*  7 */ { PlCond_Always, GSTATE_MATCH_VENUE },
    /*  8 */ { PlCond_Always, GSTATE_MATCH_VENUE },
    /*  9 */ { VB_SMGM3TransTest_Quit, GSTATE_NERD_SMASH_QUIT },    // no state uses it
    /* 10 */ { NerdSmash_IsReadyDone, GSTATE_NERD_SMASH_PLAY },
    /* 11 */ { NerdSmash_IsPlayer1Done, GSTATE_NERD_SMASH_PLAYER_2 },
    /* 12 */ { NerdSmash_IsPlayer2Done, GSTATE_NERD_SMASH_VERSUS },
    /* 13 */ { NerdSmash_IsTimeForVersus, GSTATE_NERD_SMASH_VERSUS },    // no state uses it
    /* 14 */ { NerdSmash_IsVersusDone, GSTATE_NERD_SMASH_READY },
    /* 15 */ { NerdSmash_IsTimeUpDone, GSTATE_NERD_SMASH_RESULT },
    /* 16 */ { NerdSmash_IsResultDone, GSTATE_NERD_SMASH_END },
    /* 17 */ { NerdSmash_IsIntroSkipped, GSTATE_NERD_SMASH_INTRO_SKIP },
    /* 18 */ { NerdSmash_IsIntroSkipDone, GSTATE_NERD_SMASH_READY }
};

u32 g_nerdSmashGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_nerdSmashStates[] = {
    // GSTATE_NERD_SMASH_VENUE
    { NULL, NULL, NULL, NerdSmash_EnterVenue, NerdSmash_LeaveVenue, NULL,
      { 17, 0, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_PLAYER_1
    { NULL, NULL, NULL, NerdSmash_EnterPlayer1, NerdSmash_LeavePlayer1, NerdSmash_UpdatePlayer,
      { 17, 11, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_PLAYER_2
    { NULL, NULL, NULL, NerdSmash_EnterPlayer2, NerdSmash_LeavePlayer2, NerdSmash_UpdatePlayer,
      { 17, 12, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_VERSUS
    { NULL, NULL, NULL, NerdSmash_EnterVersus, NerdSmash_LeaveVersus, NULL,
      { 17, 14, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_INTRO_SKIP
    { NULL, NULL, NULL, NerdSmash_EnterIntroSkip, NULL, NerdSmash_UpdateIntroSkip,
      { 18, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_READY
    { NULL, NULL, NULL, NerdSmash_EnterReady, NerdSmash_LeaveReady, NULL,
      { 10, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_PLAY
    { NULL, NULL, NULL, NerdSmash_EnterPlay, NULL, NerdSmash_UpdatePlay,
      { 4, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_TIME_UP
    { NULL, NULL, NULL, NerdSmash_EnterTimeUp, NerdSmash_LeaveTimeUp, NULL,
      { 15, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_RESULT
    { NULL, NULL, NULL, NerdSmash_EnterResult, NerdSmash_LeaveResult, NULL,
      { 16, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_POST_SMASH
    { NULL, NULL, NULL, VB_SMGM3Entry_PostSmash, NULL, NULL,
      { 5, 6, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_SMASH_FAIL
    { NULL, NULL, NULL, NULL, VB_SMGM3Exit_SmashFail, NULL,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_SMASH_SUCCESS
    { NULL, NULL, NULL, NULL, VB_SMGM3Exit_SmashSuccess, NULL,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_462
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_END
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_QUIT
    { NULL, NULL, NULL, VB_SMGM3Entry_Quit, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_NERD_SMASH_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_nerdSmashFsm = {
    g_nerdSmashStates - GSTATE_NERD_SMASH_VENUE,
    g_nerdSmashTransitions,
    NerdSmash_UpdateState,
    g_nerdSmashGlobalTransitions,
    GSTATE_NERD_SMASH_VENUE,
    GSTATE_NERD_SMASH_NULL
};

sNerdSmash g_nerdSmash;

/* Sets the game up: clears g_nerdSmash, gives the four players the machine of Nerd Smash, gives the four
   balls to the far side of the net, and starts what comes out of the sand. It ends in GSTATE_NERD_SMASH_NULL,
   which is empty: NerdSmash_Restart() starts the scenes. */
static void NerdSmash_Init(void) {
    u32 i;

    memset(&g_nerdSmash, 0, sizeof(g_nerdSmash));
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plNerdSmashMode;
        g_plNerdSmashMode.init(&g_players[i]);
        NerdSmash_PlacePlayer(i);
        g_nerdSmash.multiplier[i] = 1;          // sic: there are only two
        if (g_setup.players[i].isComputer) {
            g_players[i].flags |= PLAYER_COMPUTER;
        } else {
            g_players[i].flags &= ~PLAYER_COMPUTER;
        }
    }
    NerdSmash_Reset();
    for (i = 0; i < NUM_BALLS; i++) {
        VB_Ball_RegisterNonPlayerHit(&g_balls[i], TRUE);
    }
    g_match.servingTeam = 0;
    Nerds_Init(g_game.time);
    Ball_ClearArrows();
    Wipe_Reset();
}

static void NerdSmash_SetState(u32 state) {
    Fsm_SetState(state, g_nerdSmash.fsm, &g_nerdSmash.state, FALSE);
}

static void NerdSmash_Reset(void) {
    g_nerdSmash.fsm = &g_nerdSmashFsm;
    g_nerdSmash.state = GSTATE_NERD_SMASH_NULL;
    NerdSmash_SetState(GSTATE_NERD_SMASH_NULL);
}

/* Starts the scenes of the game, from that of the venue. */
static void NerdSmash_Restart(void) {
    NerdSmash_SetState(GSTATE_NERD_SMASH_VENUE);
}

/* Runs the machine until it settles in a state. */
static void NerdSmash_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_nerdSmash.fsm;
        state = &g_nerdSmash.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

/* Runs in every state. During the play (GSTATE_NERD_SMASH_PLAY) it runs the clock and shows the time left and
   the scores; otherwise it only keeps the time, from which the clock goes on. */
static void NerdSmash_UpdateState(void) {
    if (g_nerdSmash.state == GSTATE_NERD_SMASH_PLAY) {
        NerdSmash_UpdateTimer();
        NerdSmash_ShowTimer();
        NerdSmash_ShowScore();
    }
    g_nerdSmash.lastTime = g_game.time;
}

/* The menu of the pause: PAUSE_MENU_MINI_GAME during the play, where START opens it, and
   PAUSE_MENU_MINI_GAME_OVER at the end (GSTATE_NERD_SMASH_END), which opens by itself. PAUSE_MENU_NONE
   otherwise. */
static int NerdSmash_GetPauseMenu(void) {
    switch (g_nerdSmash.state) {
        case GSTATE_NERD_SMASH_PLAY:
            return PAUSE_MENU_MINI_GAME;
        case GSTATE_NERD_SMASH_END:
            return PAUSE_MENU_MINI_GAME_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Puts a player who is present in PSTATE_NERD_SMASH_NONE, without moving him. Nothing calls it. */
void NerdSmash_ResetPlayer(u8 index) {
    sPlayer *player = &g_players[index];

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    g_game.playerMode->reset(player, PSTATE_NERD_SMASH_NONE);
}

/* Puts a player where the game starts. */
static void NerdSmash_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetStartPosition(player, &position);
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_STAND_BALLCENTRE, &position, &facing);
    g_game.playerMode->reset(player, PSTATE_NERD_SMASH_NONE);
}

/* Puts the ball at `position` without speed. */
static void NerdSmash_DropBall(sBall *ball, sVec3 *position) {
    ball->flags = BALL_ENABLED;
    ball->thisFramesCollisions = 0;
    ball->unk6C = 0;
    ball->rotSpeed = 0;
    Vec3_Copy(&ball->position, position);
    Vec3_Copy(&ball->prevPos, position);
    Vec3_Copy(&ball->prevVel, &g_vec3Zero);
    Vec3_Copy(&ball->vel, &g_vec3Zero);
    VB_Ball_RegisterNonPlayerHit(ball, FALSE);
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, position);
    Rdr_FXSwipeReset(&ball->fxSwipe[0], g_game.time);
    Rdr_FXSwipeReset(&ball->fxSwipe[1], g_game.time);
    Rdr_FXSwipeReset(&ball->fxSwipe[2], g_game.time);
}

/* Sends the ball to a place on the ground (`target->y` is its z), by way of a height of 7 metres. Both
   players can touch it, but only the one whose ball it is (sPlayer.ball) can attack with it. The touches of
   the first team, which both are in, go back to 1. */
static void NerdSmash_Launch(sBall *ball, sVec2 *target) {
    Team_ResetTouches(0);
    VB_Ball_FireToGround(ball, &ball->prevVel, target->x, target->y, 7.0f, 0.0f, 0.0f, 1.0f);
    VB_Ball_RegisterNonPlayerHit(ball, FALSE);
    ball->flags |= BALL_PLAYABLE_0 | BALL_PLAYABLE_1;
    Ball_SetMotion(ball, g_game.time, &ball->prevVel, &ball->prevPos);
    Marks_Show(MARKS_ARROWS);
    Hit_SetAttackable(ball, TRUE);
    VB_Ball_ForceBallQuality(ball, &g_players[0], 1.0f);
}

/* Takes the time since the last update from what is left, down to 0. While the clock is frozen it takes none,
   until `freezeEnd`. */
static void NerdSmash_UpdateTimer(void) {
    u32 elapsed = g_game.time - g_nerdSmash.lastTime;

    if (g_nerdSmash.state != GSTATE_NERD_SMASH_VENUE) {
        if (NerdSmash_IsFrozen()) {
            if (g_game.time >= g_nerdSmash.freezeEnd) {
                NerdSmash_Unfreeze();
            }
        } else {
            g_nerdSmash.timeLeft -= elapsed;
            if (g_nerdSmash.timeLeft < 0) {
                g_nerdSmash.timeLeft = 0;
            }
        }
    }
}

/* Stops the clock, but not the game, for a while. */
void NerdSmash_Freeze(void) {
    Sound_PlayNerdSmash();
    if (g_nerdSmash.flags & NERD_SMASH_FROZEN) {
        g_nerdSmash.freezeEnd += FREEZE_TIME;
    } else {
        g_nerdSmash.flags |= NERD_SMASH_FROZEN;
        g_nerdSmash.freezeEnd = g_game.time + FREEZE_TIME;
    }
}

static void NerdSmash_Unfreeze(void) {
    Sound_StopNerdSmash();
    g_nerdSmash.flags &= ~NERD_SMASH_FROZEN;
    g_nerdSmash.freezeEnd = g_game.time;
}

static void NerdSmash_ShowTimer(void) {
    Hud_SetTimeLeft((g_nerdSmash.timeLeft + 500) / 1000, NerdSmash_IsFrozen());
}

/* Shows the scores of both players, and the multiplier of each while it is above 1. */
static void NerdSmash_ShowScore(void) {
    if (g_nerdSmash.multiplier[0] > 1) {
        Hud_Show(HUD_NERD_MULTIPLIER_1);
        Hud_SetMultiplier(g_nerdSmash.multiplier[0], 0);
    } else {
        Hud_Hide(HUD_NERD_MULTIPLIER_1);
    }
    if (g_nerdSmash.multiplier[1] > 1) {
        Hud_Show(HUD_NERD_MULTIPLIER_2);
        Hud_SetMultiplier(g_nerdSmash.multiplier[1], 1);
    } else {
        Hud_Hide(HUD_NERD_MULTIPLIER_2);
    }
    Hud_SetNerdScores(g_nerdSmash.score[0], g_nerdSmash.score[1]);
}

/* How long the option makes a game last, in milliseconds: 30 seconds, 1 minute or 2. */
static int NerdSmash_GetDuration(void) {
    switch (g_setup.nerdSmashLength) {
        case 0:
            return 30000;
        case 1:
            return 60000;
        case 2:
            return 120000;
        default:
            return 60000;
    }
}

int NerdSmash_IsLevel0(void) {
    return g_setup.nerdSmashDifficulty == 0;
}

int NerdSmash_IsLevel1(void) {
    return g_setup.nerdSmashDifficulty == 1;
}

int NerdSmash_IsLevel2(void) {
    return g_setup.nerdSmashDifficulty == 2;
}

/* Where the next ball comes down: each player has half of the court. */
static void NerdSmash_ChooseTarget(u8 index, sVec2 *target) {
    target->x = Random_GetFloat() * 2.5f + 0.3f;
    target->y = Random_GetFloat() * 3.0f + 0.5f;
    if (index == 0) {
        target->y = -target->y;
    }
}

/* Where the next ball of a player waits: on the ground at 5 metres along z, on the side of his half of the
   court, and at random along x, from 0 to 8 metres. */
static void NerdSmash_ChoosePosition(u8 index, sVec3 *position) {
    position->x = Random_GetFloat() * 8.0f + 4.0f - 4.0f;   // sic: adds 4 and takes it away
    position->y = g_ballLimits.y;
    position->z = -5.0f;
    if (index != 0) {
        position->z = -position->z;
    }
}

/* Changes to the other ball of a player, with his arrow, and puts it down beside his half of the court.
   NerdSmash_LaunchBall() sends it from there. */
static void NerdSmash_NextBall(u8 index) {
    sVec3 position;

    Ball_SetArrow(&g_balls[g_players[index].ball], -1);
    g_players[index].ball++;
    if (g_players[index].ball >= g_nerdSmash.firstBall[index] + BALLS_PER_PLAYER) {
        g_players[index].ball = g_nerdSmash.firstBall[index];
    }
    Ball_SetArrow(&g_balls[g_players[index].ball], index);
    NerdSmash_ChoosePosition(index & 1, &position);
    NerdSmash_DropBall(&g_balls[g_players[index].ball], &position);
}

/* Sends the ball that a player has now to a random place in his half of the court. */
static void NerdSmash_LaunchBall(u8 index) {
    sVec2 target;

    NerdSmash_ChooseTarget(index, &target);
    NerdSmash_Launch(&g_balls[g_players[index].ball], &target);
}

/* Makes a player ready for a ball, in PSTATE_NERD_SMASH_THIRD_MINE. Whatever is held then on any controller,
   and not only CROSS, does not count as pressed. */
static void NerdSmash_StartPlayer(u8 index) {
    Controls_WaitRelease(BUTTON_CROSS);
    g_players[index].action = ACT_NONE;
    g_game.playerMode->reset(&g_players[index], PSTATE_NERD_SMASH_THIRD_MINE);
}

/* Makes room for the introductions: takes the balls out of the game, hides most of the marks, clears the
   actions, and lets the players go anywhere. It also flags that all of them were put somewhere else. */
static void NerdSmash_ClearCourt(void) {
    Players_ClearActions();
    VB_Plyr_SetAllPlyrCol(FALSE);
    VB_Plyr_SignalTeleport(NULL);
    VB_BallDisableAll();
    Marks_Hide(MARKS_SERVE | MARKS_ALL_VECTORS | MARKS_SPIKE_HELPER | MARKS_ARROWS | MARKS_ALL_AIMS);
}

/* Shows the beach before the game, with nobody on the court, and asks for the animations of the
   introductions. It also puts the four balls beside the court, two for each player, and sets the time that
   the game lasts. */
static void NerdSmash_EnterVenue(void) {
    u32 i;

    Wipe_Reset();
    VB_Hud_Clear(FALSE);
    Controls_ClearAll();
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Fx_Set(FX_FLYBY);
    gDrawChars = FALSE;
    if (g_game.shown & GAME_SHOWS_SAND) {
        Sand_Smooth();
    }
    VB_FXPlyrReset(&g_players[0], g_game.time);
    VB_FXPlyrReset(&g_players[1], g_game.time);
    VB_FXPlyrReset(&g_players[2], g_game.time);
    VB_FXPlyrReset(&g_players[3], g_game.time);
    VB_FXBallReset(MAX_BALLS, g_game.time);
    Script_Load(g_scriptTwoPlayers, 2);
    VB_Game_DisableReplays();
    VB_Plyr_SetAllPlyrCol(FALSE);
    for (i = 0; i < MAX_BALLS; i++) {
        g_balls[i].flags = 0;
    }
    for (i = 0; i < NUM_BALLS; i++) {
        sVec3 position;

        NerdSmash_ChoosePosition(i >= BALLS_PER_PLAYER, &position);
        g_balls[i].shape->flags &= ~(SHAPE_FLAG_EVEN | SHAPE_FLAG_ODD);
        NerdSmash_DropBall(&g_balls[i], &position);
    }
    g_nerdSmash.firstBall[0] = 0;
    g_players[0].ball = 0;
    g_nerdSmash.firstBall[1] = BALLS_PER_PLAYER;
    g_players[1].ball = BALLS_PER_PLAYER;
    g_nerdSmash.timeLeft = NerdSmash_GetDuration();
    Marks_Hide(MARKS_ARROWS);
    Marks_EnableArrow(0);
    Marks_EnableArrow(1);
    Ball_SetArrow(&g_balls[g_nerdSmash.firstBall[0]], 0);
    Ball_SetArrow(&g_balls[g_nerdSmash.firstBall[1]], 1);
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Hud_SetVenueText(TEXT_NERD_SMASH);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_SKIP);
    Hud_Show(HUD_NEXT);
    Wipe_SetKind(WIPE_BLACK);
    g_nerdSmash.endTime = g_game.time + 60000;
}

/* Introduces the first player, with his voice, his script and his statistics. The second one is absent. */
static void NerdSmash_EnterPlayer1(void) {
    gDrawChars = TRUE;
    Fx_Set(FX_NORMAL);
    Controls_WaitRelease(BUTTON_START);
    Controls_WaitRelease(BUTTON_CROSS);
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 1);
    Sound_StopVoices();
    Sound_StopSpeech();
    Sound_PlayFirstVoice(0, TRUE);
    NerdSmash_ClearCourt();
    Script_Start(g_scriptTwoPlayers);
    Hud_Show(HUD_STATS);
    Hud_Show(HUD_SKIP);
    Hud_Show(HUD_NEXT);
    Hud_SetPlayerNames(&g_players[0], NERD_SMASH_PLAYERS);
    VB_Hud_SetPlyrStats(&g_players[0]);
    Player_SetPresent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the second player, with his voice, his script and his statistics. The first one stays
   present. */
static void NerdSmash_EnterPlayer2(void) {
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 0);
    Sound_StopVoices();
    Sound_PlayFirstVoice(1, TRUE);
    Sound_StopEmitters(TRUE);
    Script_Start(g_scriptPlayer2);
    VB_Hud_SetPlyrStats(&g_players[1]);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    g_match.isWipeDone = FALSE;
}

/* After both introductions (GSTATE_NERD_SMASH_VERSUS): shows HUD_PLAYERS, the names with a "vs" between them,
   over the fly-by of the beach, for a minute at most, and puts the players back where the game starts. They
   are not drawn meanwhile. */
static void NerdSmash_EnterVersus(void) {
    Fx_Set(FX_FLYBY);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Cameras_StartAnim(g_game.systemTime);
    gDrawChars = FALSE;
    Hud_Hide(HUD_STATS);
    Hud_Show(HUD_PLAYERS);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    NerdSmash_PlacePlayer(0);
    NerdSmash_PlacePlayer(1);
    g_players[0].ball = g_nerdSmash.firstBall[0];
    g_players[1].ball = g_nerdSmash.firstBall[1];
    g_nerdSmash.endTime = g_game.time + 60000;
}

static void NerdSmash_LeaveVersus(void) {
    Hud_Hide(HUD_PLAYERS);
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
}

/* START leads here, to GSTATE_NERD_SMASH_INTRO_SKIP, from the venue, from the introductions and from the
   screen of HUD_PLAYERS (GSTATE_NERD_SMASH_VENUE to GSTATE_NERD_SMASH_VERSUS): ends the script of the scene,
   hides HUD_STATS, HUD_SKIP and HUD_NEXT, and puts the players where the game starts. The next state follows
   at once. */
static void NerdSmash_EnterIntroSkip(void) {
    Script_Start(NULL);
    Hud_Hide(HUD_STATS);
    Hud_Hide(HUD_SKIP);
    Hud_Hide(HUD_NEXT);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    NerdSmash_PlacePlayer(0);
    NerdSmash_PlacePlayer(1);
    g_players[0].ball = g_nerdSmash.firstBall[0];
    g_players[1].ball = g_nerdSmash.firstBall[1];
}

/* Enters the second and a half that shows "ready", with the camera of the game. The players can already
   move. */
static void NerdSmash_EnterReady(void) {
    g_nerdSmash.enterTime = g_game.time;
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
    Hud_Show(HUD_READY);
    Cameras_Select(CAMERA_NERD_SMASH);
    Cameras_SetManual(FALSE);
    gDrawChars = TRUE;
    NerdSmash_StartPlayer(0);
    NerdSmash_StartPlayer(1);
}

/* Ends the play: shows for 3 seconds that the time is up, hides the scores, and stops both players and the
   sound of the frozen clock. */
static void NerdSmash_EnterTimeUp(void) {
    Hud_Hide(HUD_NERD_SCORE);
    Hud_Hide(HUD_NERD_MULTIPLIER_1);
    Hud_Hide(HUD_NERD_MULTIPLIER_2);
    Hud_Hide(HUD_READY);
    Hud_Hide(HUD_GO);
    Hud_Hide(HUD_TWO_NAMES);
    Hud_Show(HUD_NERD_TIME_UP);
    g_game.playerMode->reset(&g_players[0], PSTATE_NERD_SMASH_NONE);
    g_game.playerMode->reset(&g_players[1], PSTATE_NERD_SMASH_NONE);
    g_nerdSmash.enterTime = g_game.time;
    Sound_StopNerdSmash();
}

/* Shows the scores. The table is in the order of the players, and not from the best to the worst. */
static void NerdSmash_EnterResult(void) {
    u8 order[NERD_SMASH_PLAYERS];
    char lines[NERD_SMASH_PLAYERS][32];
    u8 i;

    for (i = 0; i < NERD_SMASH_PLAYERS; i++) {
        order[i] = i;
        sprintf(lines[i], "%d", g_nerdSmash.score[i]);
    }
    Hud_SetResult(order, lines, NERD_SMASH_PLAYERS);
    Hud_Show(HUD_RESULT);
    Hud_Show(HUD_NEXT);
    Fx_Set(FX_FLYBY);
    gDrawChars = FALSE;
    Wipe_SetKind(WIPE_BLACK);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
}

static void NerdSmash_LeaveResult(void) {
    Hud_Hide(HUD_NEXT);
}

/* Starts the play. `launchTime` begins now, so that NerdSmash_UpdatePlay() waits a second before it launches
   the first balls. */
static void NerdSmash_EnterPlay(void) {
    u32 i;

    for (i = 0; i < NERD_SMASH_PLAYERS; i++) {
        g_nerdSmash.launchTime[i] = g_game.time;
    }
    Hud_Hide(HUD_SKIP);
    Hud_Hide(HUD_NEXT);
}

/* Does nothing. No transition leads to its state. (prototype name) */
static void VB_SMGM3Entry_PostSmash(void) {
}

/* Quits the game for the front end. No transition that a state tests leads here. (prototype name) */
static void VB_SMGM3Entry_Quit(void) {
    Hud_Hide(HUD_NERD_SCORE);
    Hud_Hide(HUD_NERD_TIME_UP);
    Marks_Hide(MARKS_ARROWS);
    Marks_DisableArrows();
    Hud_DrawBlack();
    VB_Game_SetMode(GAME_FRONT_END);
}

static void NerdSmash_LeaveVenue(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_NORMAL);
    Hud_Hide(HUD_VENUE);
}

static void NerdSmash_LeavePlayer1(void) {
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Leaves the introduction of the second player (GSTATE_NERD_SMASH_PLAYER_2): ends the script of the scene and
   the voices, and puts the limits of the players back. */
static void NerdSmash_LeavePlayer2(void) {
    VB_Plyr_SetAllPlyrCol(TRUE);
    Script_Start(NULL);
    g_snapshot.script.command = NULL;
    Sound_StopVoices();
    Sound_StopEmitters(FALSE);
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
}

static void NerdSmash_LeaveReady(void) {
    Hud_Show(HUD_GO);
    Hud_Show(HUD_NERD_SCORE);
}

static void NerdSmash_LeaveTimeUp(void) {
    Hud_Hide(HUD_NERD_TIME_UP);
}

/* Waits for the buttons to be released. (prototype name) */
static void VB_SMGM3Exit_SmashFail(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
}

/* Waits for the buttons to be released. (prototype name) */
static void VB_SMGM3Exit_SmashSuccess(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
}

/* Does nothing. Nothing uses it. (prototype name) */
void VB_SMGM3Update_InitBall(void) {
}

/* Does nothing. Nothing uses it. (prototype name) */
void VB_SMGM3Update_ThrowUpBall(void) {
}

/* Lets the introduction of a player be skipped: when CROSS is pressed and no wipe is in its first half, it
   sets `isWipeDone`, which here means just that. It asks for START too, but START never gets here:
   NerdSmash_IsIntroSkipped() has already led to GSTATE_NERD_SMASH_INTRO_SKIP, past all the introductions. */
static void NerdSmash_UpdatePlayer(void) {
    if (!g_match.isWipeDone && Wipe_IsOver() && Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START)) {
        g_match.isWipeDone = TRUE;
    }
}

static void NerdSmash_UpdateIntroSkip(void) {
}

/* Launches the next ball of each player when the last one lies on the sand. */
static void NerdSmash_UpdatePlay(void) {
    u32 elapsed;
    u32 i;

    for (i = 0; i < NERD_SMASH_PLAYERS; i++) {
        elapsed = g_game.time - g_nerdSmash.launchTime[i];
        if (elapsed >= 200 && elapsed < 249) {
            Marks_EnableArrows();
        }
        if (elapsed > 1000) {
            if (Ball_IsAtRest(&g_balls[g_players[i].ball])) {
                NerdSmash_NextBall(i);
                NerdSmash_LaunchBall(i);
                NerdSmash_StartPlayer(i);
                g_nerdSmash.launchTime[i] = g_game.time;
            }
        }
    }
}

/* Was CROSS or START pressed? Nothing uses it. (prototype name) */
int VB_SMGM3TransTest_Restart(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}

/* Is the scene of the venue over: has everything loaded, and was CROSS pressed or has the time passed?
   (prototype name) */
static int VB_SMGM3TransTest_IntroDone(void) {
    return Res_IsQueueEmpty() && (Match_WasButtonPressed(BUTTON_CROSS) || g_game.time > g_nerdSmash.endTime);
}

/* Has cross been pressed? (prototype name) */
static int VB_SMGM3TransTest_InitPlyrDone(void) {
    return Controls_AnyPressed(BUTTON_CROSS);
}

/* Does the second player come now: has everything loaded, and is the introduction of the first one over or
   skipped? */
static int NerdSmash_IsPlayer1Done(void) {
    return Res_IsQueueEmpty() && (g_match.isWipeDone || Script_IsDone());
}

/* Has everything loaded, and is the introduction of the second player over or skipped? */
static int NerdSmash_IsPlayer2Done(void) {
    return Res_IsQueueEmpty() && (g_match.isWipeDone || Script_IsDone());
}

/* Was START pressed? No state uses its transition, which goes to GSTATE_NERD_SMASH_VERSUS. */
static int NerdSmash_IsTimeForVersus(void) {
    return Match_WasButtonPressed(BUTTON_START);
}

/* Has CROSS or START been pressed, or has the time of the screen passed? */
static int NerdSmash_IsVersusDone(void) {
    return Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START) || g_game.time > g_nerdSmash.endTime;
}

/* Is the second and a half of "ready" over? */
static int NerdSmash_IsReadyDone(void) {
    u32 elapsed = g_game.time - g_nerdSmash.enterTime;

    if (elapsed > 1500) {
        return TRUE;
    }
    return FALSE;
}

/* Always false. No state uses its transition. In the prototype it asks whether more than 200 ms have passed.
   (prototype name) */
static int VB_SMGM3TransTest_InitBallDone(void) {
    return FALSE;
}

static int NerdSmash_IsTimeUp(void) {
    return g_nerdSmash.timeLeft == 0;
}

/* Has it been 3 seconds since the time was up? */
static int NerdSmash_IsTimeUpDone(void) {
    u32 elapsed = g_game.time - g_nerdSmash.enterTime;

    if (elapsed > 3000) {
        return TRUE;
    }
    return FALSE;
}

/* Never true: it asks whether player 0 is in PSTATE_TUT_SERVE_COMPLETE, a state of the tutorial on the serve,
   with the ball dead. Nothing uses it. (prototype name) */
int VB_SMGM3TransTest_ServeDone(void) {
    if (g_players[0].state == PSTATE_TUT_SERVE_COMPLETE) {
        return PlCond_IsBallDead();
    }
    return FALSE;
}

/* Always true. (prototype name) */
static int VB_SMGM3TransTest_SmashFailed(void) {
    return TRUE;
}

/* Always true. (prototype name) */
static int VB_SMGM3TransTest_SmashSucceeded(void) {
    return TRUE;
}

/* Has start been pressed? (prototype name) */
static int VB_SMGM3TransTest_Quit(void) {
    return Controls_AnyPressed(BUTTON_START);
}

static int NerdSmash_IsResultDone(void) {
    return Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

static int NerdSmash_IsIntroSkipped(void) {
    return Match_WasButtonPressed(BUTTON_START);
}

/* Always true: GSTATE_NERD_SMASH_INTRO_SKIP ends as soon as NerdSmash_EnterIntroSkip() has run. */
static int NerdSmash_IsIntroSkipDone(void) {
    return TRUE;
}
