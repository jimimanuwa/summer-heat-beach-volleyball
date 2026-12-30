// bowls.c -- flow of Beach Bowls
//
// Names are invented unless noted.

#include "animobj.h"
#include "cameras.h"
#include "common.h"
#include "court.h"
#include "fsm.h"
#include "fx.h"
#include "game.h"
#include "gstate.h"
#include "hud.h"
#include "libc.h"
#include "player.h"
#include "plstate.h"
#include "random.h"
#include "res.h"
#include "sand.h"
#include "snapshot.h"
#include "sound.h"
#include "vec.h"

static void Bowls_Init(void);
static void Bowls_Update(void);
static void Bowls_Reset(void);
static void Bowls_Restart(void);
static int  Bowls_GetPauseMenu(void);
static void Bowls_ShowTurn(void);
static void Bowls_ClearCourt(void);
static void Bowls_PlacePlayer(u8 index);
static int  VB_SMGM1TransTest_IntroDone(void);
static int  VB_SMGM1TransTest_BallLaunched(void);
static int  Bowls_IsBallStopped(void);
static int  VB_SMGM1TransTest_NextPlayer(void);
static int  VB_SMGM1TransTest_GameOver(void);
static int  Bowls_IsSuddenDeathStarted(void);
static int  VB_SMGM1TransTest_JackLaunched(void);
static int  VB_SMGM1TransTest_JackDone(void);
static int  VB_SMGM1TransTest_NextPlayerSD(void);
static int  VB_SMGM1TransTest_SDDraw(void);
static int  VB_SMGM1TransTest_SDOver(void);
static int  VB_SMGM1TransTest_Restart(void);
static int  Bowls_IsVenueDone(void);
static int  Bowls_IsTimeForPlayer2(void);
static int  Bowls_IsTimeForPlayer3(void);
static int  Bowls_IsTimeForPlayer4(void);
static int  Bowls_IsLastPlayerDone(void);
static int  Bowls_IsVersusDone(void);
static int  Bowls_IsTimeForNextRound(void);
static int  Bowls_IsGameStarted(void);
static int  Bowls_IsRoundStarted(void);
static int  VB_SMGM1TransTest_SuddenDeath(void);
static int  Bowls_IsResultDone(void);
static int  Bowls_IsJackOut(void);
static int  Bowls_IsIntroSkipped(void);
static void Bowls_EnterVenue(void);
static void Bowls_LeaveVenue(void);
static void Bowls_EnterPlayer1(void);
static void Bowls_LeavePlayer(void);
static void Bowls_UpdatePlayer(void);
static void Bowls_EnterPlayer2(void);
static void Bowls_EnterPlayer3(void);
static void Bowls_EnterPlayer4(void);
static void Bowls_LeavePlayer4(void);
static void Bowls_EnterVersus(void);
static void Bowls_LeaveVersus(void);
static void Bowls_EnterIntroSkip(void);
static void Bowls_UpdateIntroSkip(void);
static void Bowls_StartGame(void);
static void Bowls_StartRound(void);
static void Bowls_ThrowJack(void);
static void VB_SMGM1Exit_Jack(void);
static void Bowls_UpdateTurn(void);
static void VB_SMGM1Entry_JackFlight(void);
static void VB_SMGM1Exit_JackFlight(void);
static void Bowls_ThrowBowl(void);
static void VB_SMGM1Exit_Play(void);
static void VB_SMGM1Entry_Display(void);
static void Bowls_JudgeThrow(void);
static void VB_SMGM1Exit_Score(void);
static void Bowls_EndRound(void);
static void Bowls_LeaveRoundEnd(void);
static void Bowls_EnterSuddenDeath(void);
static void Bowls_ClearPoints(void);
static void VB_SMGM1Exit_SD_Jack(void);
static void VB_SMGM1Entry_SD_JackFlight(void);
static void VB_SMGM1Exit_SD_JackFlight(void);
static void VB_SMGM1Entry_SD_Play(void);
static void VB_SMGM1Exit_SD_Play(void);
static void VB_SMGM1Entry_SD_Display(void);
static void VB_SMGM1Exit_SD_Display(void);
static void Bowls_EnterResult(void);
static void Bowls_LeaveResult(void);
static void Bowls_UpdateState(void);

sGameMode g_bowlsMode = {
    Bowls_Init,
    Bowls_Update,
    Bowls_Reset,
    Bowls_Restart,
    Bowls_GetPauseMenu,
    0
};

sFsmTransition g_bowlsTransitions[] = {
    /*  0 */ { VB_SMGM1TransTest_IntroDone, GSTATE_BOWLS_JACK },    // no state uses it
    /*  1 */ { VB_SMGM1TransTest_BallLaunched, GSTATE_BOWLS_JACK_FLIGHT },
    /*  2 */ { Bowls_IsBallStopped, GSTATE_BOWLS_JUDGE_THROW },    // no state uses it
    /*  3 */ { Bowls_IsBallStopped, GSTATE_BOWLS_JUDGE_THROW },
    /*  4 */ { VB_SMGM1TransTest_NextPlayer, GSTATE_BOWLS_PLAY },
    /*  5 */ { VB_SMGM1TransTest_GameOver, GSTATE_BOWLS_ROUND_END },
    /*  6 */ { Bowls_IsSuddenDeathStarted, GSTATE_BOWLS_SD_JACK },
    /*  7 */ { VB_SMGM1TransTest_JackLaunched, GSTATE_BOWLS_SD_JACK_FLIGHT },
    /*  8 */ { VB_SMGM1TransTest_JackDone, GSTATE_BOWLS_SD_PLAY },
    /*  9 */ { VB_SMGM1TransTest_BallLaunched, GSTATE_BOWLS_SD_DISPLAY },
    /* 10 */ { VB_SMGM1TransTest_NextPlayerSD, GSTATE_BOWLS_SD_PLAY },
    /* 11 */ { VB_SMGM1TransTest_SDDraw, GSTATE_BOWLS_SD_JACK },    // no state uses it
    /* 12 */ { VB_SMGM1TransTest_SDOver, GSTATE_BOWLS_ROUND_END },
    /* 13 */ { VB_SMGM1TransTest_Restart, GSTATE_BOWLS_RESULT },
    /* 14 */ { Bowls_IsVenueDone, GSTATE_BOWLS_PLAYER_1 },
    /* 15 */ { Bowls_IsTimeForPlayer2, GSTATE_BOWLS_PLAYER_2 },
    /* 16 */ { Bowls_IsTimeForPlayer3, GSTATE_BOWLS_PLAYER_3 },
    /* 17 */ { Bowls_IsTimeForPlayer4, GSTATE_BOWLS_PLAYER_4 },
    /* 18 */ { Bowls_IsLastPlayerDone, GSTATE_BOWLS_VERSUS },
    /* 19 */ { Bowls_IsVersusDone, GSTATE_BOWLS_START_GAME },
    /* 20 */ { Bowls_IsTimeForNextRound, GSTATE_BOWLS_START_ROUND },
    /* 21 */ { Bowls_IsGameStarted, GSTATE_BOWLS_START_ROUND },
    /* 22 */ { Bowls_IsRoundStarted, GSTATE_BOWLS_JACK },
    /* 23 */ { VB_SMGM1TransTest_SuddenDeath, GSTATE_BOWLS_SUDDEN_DEATH },    // no state uses it
    /* 24 */ { VB_SMGM1TransTest_BallLaunched, GSTATE_BOWLS_DISPLAY },
    /* 25 */ { Bowls_IsResultDone, GSTATE_BOWLS_END },
    /* 26 */ { Bowls_IsJackOut, GSTATE_BOWLS_JACK },
    /* 27 */ { Bowls_IsIntroSkipped, GSTATE_BOWLS_INTRO_SKIP }
};

u32 g_bowlsGlobalTransitions[] = { FSM_NO_TRANSITION };

sFsmState g_bowlsStates[] = {
    // GSTATE_BOWLS_VENUE
    { NULL, NULL, NULL, Bowls_EnterVenue, Bowls_LeaveVenue, NULL,
      { 27, 14, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_PLAYER_1
    { NULL, NULL, NULL, Bowls_EnterPlayer1, Bowls_LeavePlayer, Bowls_UpdatePlayer,
      { 27, 18, 15, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_PLAYER_2
    { NULL, NULL, NULL, Bowls_EnterPlayer2, Bowls_LeavePlayer, Bowls_UpdatePlayer,
      { 27, 18, 16, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_PLAYER_3
    { NULL, NULL, NULL, Bowls_EnterPlayer3, Bowls_LeavePlayer, Bowls_UpdatePlayer,
      { 27, 18, 17, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_PLAYER_4
    { NULL, NULL, NULL, Bowls_EnterPlayer4, Bowls_LeavePlayer4, Bowls_UpdatePlayer,
      { 27, 18, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_VERSUS
    { NULL, NULL, NULL, Bowls_EnterVersus, Bowls_LeaveVersus, NULL,
      { 19, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_INTRO_SKIP
    { NULL, NULL, NULL, Bowls_EnterIntroSkip, NULL, Bowls_UpdateIntroSkip,
      { 19, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_START_GAME
    { NULL, NULL, NULL, Bowls_StartGame, NULL, NULL,
      { 21, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_START_ROUND
    { NULL, NULL, NULL, Bowls_StartRound, NULL, NULL,
      { 22, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_JACK
    { NULL, NULL, NULL, Bowls_ThrowJack, VB_SMGM1Exit_Jack, Bowls_UpdateTurn,
      { 1, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_JACK_FLIGHT
    { NULL, NULL, NULL, VB_SMGM1Entry_JackFlight, VB_SMGM1Exit_JackFlight, NULL,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_PLAY
    { NULL, NULL, NULL, Bowls_ThrowBowl, VB_SMGM1Exit_Play, Bowls_UpdateTurn,
      { 24, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_DISPLAY
    { NULL, NULL, NULL, VB_SMGM1Entry_Display, NULL, NULL,
      { 3, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_JUDGE_THROW
    { NULL, NULL, NULL, Bowls_JudgeThrow, VB_SMGM1Exit_Score, NULL,
      { 26, 4, 5, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_ROUND_END
    { NULL, NULL, NULL, Bowls_EndRound, Bowls_LeaveRoundEnd, NULL,
      { 13, 20, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_SUDDEN_DEATH
    { NULL, NULL, NULL, Bowls_EnterSuddenDeath, NULL, NULL,
      { 6, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_SD_JACK
    { NULL, NULL, NULL, Bowls_ClearPoints, VB_SMGM1Exit_SD_Jack, NULL,
      { 7, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_SD_JACK_FLIGHT
    { NULL, NULL, NULL, VB_SMGM1Entry_SD_JackFlight, VB_SMGM1Exit_SD_JackFlight, NULL,
      { 8, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_SD_PLAY
    { NULL, NULL, NULL, VB_SMGM1Entry_SD_Play, VB_SMGM1Exit_SD_Play, Bowls_UpdateTurn,
      { 9, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_SD_DISPLAY
    { NULL, NULL, NULL, VB_SMGM1Entry_SD_Display, VB_SMGM1Exit_SD_Display, NULL,
      { 10, 12, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_RESULT
    { NULL, NULL, NULL, Bowls_EnterResult, Bowls_LeaveResult, NULL,
      { 25, FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_END
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_REST
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } },
    // GSTATE_BOWLS_NULL
    { NULL, NULL, NULL, NULL, NULL, NULL,
      { FSM_NO_TRANSITION } }
};

sFsm g_bowlsFsm = {
    g_bowlsStates - GSTATE_BOWLS_VENUE,
    g_bowlsTransitions,
    Bowls_UpdateState,
    g_bowlsGlobalTransitions,
    GSTATE_BOWLS_VENUE,
    GSTATE_BOWLS_NULL
};

sBowls g_bowls;

/* Sets the game up: clears g_bowls, except for the shape of the court, and gives the four players the machine
   of Beach Bowls. It ends in GSTATE_BOWLS_REST, which is empty: Bowls_Restart() starts the scenes. */
static void Bowls_Init(void) {
    u32 i;
    sShape *court = g_bowls.court;

    memset(&g_bowls, 0, sizeof(g_bowls));
    g_bowls.court = court;
    g_bowls.startTime = g_game.time;
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_game.playerMode = &g_plBowlsMode;
        g_plBowlsMode.init(&g_players[i]);
        Bowls_PlacePlayer(i);
        if (g_setup.players[i].isComputer) {
            g_players[i].flags |= PLAYER_COMPUTER;
        } else {
            g_players[i].flags &= ~PLAYER_COMPUTER;
        }
    }
    Bowls_Reset();
    Court_SetFloor(&gColSurfArenaFloor_Bowls);
    Wipe_Reset();
}

static void Bowls_SetState(u32 state) {
    Fsm_SetState(state, g_bowls.fsm, &g_bowls.state, FALSE);
}

static void Bowls_Reset(void) {
    g_bowls.fsm = &g_bowlsFsm;
    g_bowls.state = GSTATE_BOWLS_REST;
    Bowls_SetState(GSTATE_BOWLS_REST);
}

/* Starts the scenes of the game, from that of the venue. */
static void Bowls_Restart(void) {
    Bowls_SetState(GSTATE_BOWLS_VENUE);
}

/* Runs the machine until it settles in a state. */
static void Bowls_Update(void) {
    sFsm *fsm;
    u32 *state;
    int changed;

    do {
        fsm = g_bowls.fsm;
        state = &g_bowls.state;
        changed = Fsm_CheckTransitions(fsm, state, FALSE) >= 0;
        Fsm_Update(fsm, state, FALSE);
    } while (changed);
}

/* Runs in every state: marks the bowls that the people who hold CIRCLE have thrown. While one of them holds
   it, the jack is marked too, once it has been thrown. At the end of a round (GSTATE_BOWLS_ROUND_END) the
   mark of the jack stays without the button. */
static void Bowls_UpdateState(void) {
    u8 pressing[MAX_PLAYERS];
    u8 count = 0;
    u8 i;

    for (i = 0; i < g_setup.numPlayers; i++) {
        if (!g_setup.players[i].isComputer) {
            if (Controls_IsHeld(&g_controls.pad[g_players[i].index], BUTTON_CIRCLE)) {
                pressing[count++] = i;
            }
        }
    }
    if (count != 0) {
        Marks_SetBowlers(pressing, count);
        Marks_Show(MARKS_BOWLS);
        if (g_balls[0].flags & BALL_ENABLED) {
            if (g_bowls.ball != 0) {
                Marks_PlaceJack(g_balls[0].position.x, 0.0f, g_balls[0].position.z);
                Marks_Show(MARKS_JACK);
            }
        }
    } else {
        Marks_Hide(MARKS_BOWLS);
        if (g_bowls.state != GSTATE_BOWLS_ROUND_END) {
            Marks_Hide(MARKS_JACK);
        }
    }
    g_bowls.lastState = g_bowls.state;
}

/* The menu of the pause: PAUSE_MENU_MINI_GAME from the throw of the jack to the judgement of a bowl, where
   START opens it, and PAUSE_MENU_MINI_GAME_OVER at the end (GSTATE_BOWLS_END), which opens by itself.
   PAUSE_MENU_NONE otherwise, as while the points of a round are shown. */
static int Bowls_GetPauseMenu(void) {
    switch (g_bowls.state) {
        case GSTATE_BOWLS_JACK:
        case GSTATE_BOWLS_JACK_FLIGHT:
        case GSTATE_BOWLS_PLAY:
        case GSTATE_BOWLS_DISPLAY:
        case GSTATE_BOWLS_JUDGE_THROW:
        case GSTATE_BOWLS_SUDDEN_DEATH:
            return PAUSE_MENU_MINI_GAME;
        case GSTATE_BOWLS_END:
            return PAUSE_MENU_MINI_GAME_OVER;
        default:
            return PAUSE_MENU_NONE;
    }
}

/* Stops what a player was doing: his action, his script, his hit and his input. His ball is left with
   BALL_FLAGS_RESET alone. Nothing calls it. */
void Bowls_ResetPlayer(int index) {
    sPlayer *player = &g_players[index];

    player->action = ACT_NONE;
    Player_ClearInput(player);
    VB_Script_PlyrDoScript(player, NULL);
    g_balls[player->ball].flags = BALL_FLAGS_RESET;
    g_balls[player->ball].flags2 = 0;
    gVBPlyrHit[index].flags = 0;
    Controls_ClearPlayer(index);
}

/* Puts a player where the bowls are thrown from. */
static void Bowls_PlacePlayer(u8 index) {
    sPlayer *player = &g_players[index];
    sVec3 position;
    sVec2 facing;

    if (!Player_IsPresent(&g_players[index])) {
        return;
    }
    Player_GetServePosition(player, &position);
    Player_GetStartFacing(player, &facing);
    Player_Place(player, ANIM_STAND_BALLCENTRE, &position, &facing);
    player->flags &= ~PLAYER_FAR_SIDE;
    g_game.playerMode->reset(player, PSTATE_BOWLS_IDLE_WITH_BALL);
    Controls_ClearPlayer(index);
}

/* Is the game in sudden death? Never called. (prototype name) */
int VB_SMGM1_TestSuddenDeath(void) {
    return g_bowls.Status == 1;
}

/* Gives the turn to a player: nobody else is on the court. */
static void Bowls_SetTurn(int index) {
    u8 i;

    g_bowls.turn = index;
    g_bowls.player = &g_players[index];
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (i != index) {
            Player_SetAbsent(player);
        } else {
            Player_SetPresent(player);
        }
    }
}

/* Hands the next ball to the player whose turn it is. */
static void Bowls_PrepareThrow(void) {
    u8 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (i != g_bowls.turn) {
            g_players[i].flags |= PLAYER_ABSENT;
        }
    }
    g_bowls.player->flags &= ~PLAYER_ABSENT;
    Bowls_PlacePlayer(g_bowls.turn);
    g_bowls.player->ball = g_bowls.ball;
    g_ballInPlay = g_bowls.ball;
    if (g_bowls.player->flags & PLAYER_RIGHT_HANDED) {
        g_balls[g_bowls.ball].boneId = g_players[g_bowls.turn].rightHand;
    } else {
        g_balls[g_bowls.ball].boneId = g_players[g_bowls.turn].leftHand;
    }
    g_balls[g_bowls.ball].flags = BALL_FLAGS_RESET | BALL_HELD;
    g_balls[g_bowls.ball].playerLastHitIndex = g_bowls.turn;
}

/* Shows the beach before the game, with nobody on the court, and asks for the animations of the
   introductions. It also stops drawing the net. */
static void Bowls_EnterVenue(void) {
    u32 i;

    Wipe_Reset();
    VB_Hud_Clear(FALSE);
    Hud_Hide(HUD_FADE);
    g_game.shown &= ~GAME_SHOWS_NET;
    Controls_ClearAll();
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    Fx_Set(FX_FLYBY);
    gDrawChars = FALSE;
    switch (g_setup.numPlayers) {
        case 1:
            Script_Load(g_scriptOnePlayer, 1);
            break;
        case 2:
            Script_Load(g_scriptTwoPlayers, 2);
            break;
        case 3:
            Script_Load(g_scriptThreePlayers, 3);
            break;
        case 4:
            Script_Load(g_scriptFourPlayers, 4);
            break;
    }
    VB_Game_DisableReplays();
    VB_Plyr_SetAllPlyrCol(FALSE);
    for (i = 0; i < MAX_BALLS; i++) {
        g_balls[i].flags = 0;
    }
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Hud_SetVenueText(TEXT_BEACH_BOWLS);
    Hud_Show(HUD_VENUE);
    Hud_Show(HUD_SKIP);
    Hud_Show(HUD_NEXT);
    Wipe_SetKind(WIPE_BLACK);
    Music_Set(MUSIC_LOADING, g_setup.levelArchive);
    g_bowls.endTime = g_game.time + 60000;
}

static void Bowls_LeaveVenue(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Fx_Set(FX_NORMAL);
    Hud_Hide(HUD_VENUE);
}

/* The players are introduced one by one, with the script that shows those of the game. */
static void Bowls_EnterPlayer1(void) {
    gDrawChars = TRUE;
    Fx_Set(FX_NORMAL);
    Controls_WaitRelease(BUTTON_START);
    Controls_WaitRelease(BUTTON_CROSS);
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Sound_StopVoices();
    Sound_StopSpeech();
    Sound_PlayFirstVoice(0, TRUE);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Bowls_ClearCourt();
    switch (g_setup.numPlayers) {
        case 1:
            Script_Start(g_scriptOnePlayer);
            break;
        case 2:
            Script_Start(g_scriptTwoPlayers);
            break;
        case 3:
            Script_Start(g_scriptThreePlayers);
            break;
        case 4:
            Script_Start(g_scriptFourPlayers);
            break;
    }
    Hud_Show(HUD_STATS);
    Hud_Show(HUD_SKIP);
    Hud_Show(HUD_NEXT);
    Hud_SetPlayerNames(&g_players[0], g_setup.numPlayers);
    VB_Hud_SetPlyrStats(&g_players[0]);
    Bowls_SetTurn(0);
    Player_SetPresent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the second player, with his voice, his script and his statistics. The first one stays
   present. */
static void Bowls_EnterPlayer2(void) {
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 0);
    VB_Plyr_SetLOD(&g_players[2], 1);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Sound_StopVoices();
    Sound_PlayFirstVoice(1, TRUE);
    Sound_StopEmitters(TRUE);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Script_Start(g_scriptPlayer2);
    VB_Hud_SetPlyrStats(&g_players[1]);
    Bowls_SetTurn(1);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the third player, with his voice, his script and his statistics. The second one stays present,
   and the first one is absent. */
static void Bowls_EnterPlayer3(void) {
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 0);
    VB_Plyr_SetLOD(&g_players[2], 0);
    VB_Plyr_SetLOD(&g_players[3], 1);
    Sound_StopVoices();
    Sound_PlayFirstVoice(2, TRUE);
    Sound_StopEmitters(TRUE);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Script_Start(g_scriptPlayer3);
    VB_Hud_SetPlyrStats(&g_players[2]);
    Bowls_SetTurn(2);
    Player_SetAbsent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    g_match.isWipeDone = FALSE;
}

/* Introduces the last of four players, with his voice, his script and his statistics. The third one stays
   present, and the first two are absent. */
static void Bowls_EnterPlayer4(void) {
    VB_Plyr_SetLOD(&g_players[0], 1);
    VB_Plyr_SetLOD(&g_players[1], 1);
    VB_Plyr_SetLOD(&g_players[2], 0);
    VB_Plyr_SetLOD(&g_players[3], 0);
    Sound_StopVoices();
    Sound_PlayFirstVoice(3, TRUE);
    Sound_StopEmitters(TRUE);
    Sound_PlayBeforeServe(g_setup.levelArchive);
    Wipe_SetKind(WIPE_BLACK);
    Script_Start(g_scriptPlayer4);
    VB_Hud_SetPlyrStats(&g_players[3]);
    Bowls_SetTurn(3);
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    g_match.isWipeDone = FALSE;
}

static void Bowls_LeavePlayer(void) {
    Controls_WaitRelease(BUTTON_CROSS);
}

/* Leaves the introduction of the fourth player (GSTATE_BOWLS_PLAYER_4): ends the script of the scene and the
   voices, and puts the limits of the players back. */
static void Bowls_LeavePlayer4(void) {
    VB_Plyr_SetAllPlyrCol(TRUE);
    Script_Start(NULL);
    g_snapshot.script.command = NULL;
    Sound_StopVoices();
    Sound_StopEmitters(FALSE);
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
}

/* START leads here, to GSTATE_BOWLS_INTRO_SKIP, from the venue and from the introductions: ends the script of
   the scene and hides HUD_STATS, HUD_SKIP and HUD_NEXT. `endTime` is already past, so that the state ends at
   once. */
static void Bowls_EnterIntroSkip(void) {
    Script_Start(NULL);
    Hud_Hide(HUD_STATS);
    Hud_Hide(HUD_SKIP);
    Hud_Hide(HUD_NEXT);
    Hud_SetPlayerNames(&g_players[0], g_setup.numPlayers);
    g_bowls.endTime = g_game.time - 16;
}

/* After the last introduction (GSTATE_BOWLS_VERSUS): shows HUD_PLAYERS, the names with a "vs" between them,
   over the fly-by of the beach, for a minute at most. The players are not drawn meanwhile. */
static void Bowls_EnterVersus(void) {
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 0);
    VB_Plyr_SetLOD(&g_players[2], 0);
    VB_Plyr_SetLOD(&g_players[3], 0);
    Fx_Set(FX_FLYBY);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
    Cameras_StartAnim(g_game.systemTime);
    AnimObjects_Start(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
    gDrawChars = FALSE;
    Hud_Hide(HUD_STATS);
    Hud_Show(HUD_PLAYERS);
    g_bowls.endTime = g_game.time + 60000;
}

static void Bowls_LeaveVersus(void) {
    Hud_Hide(HUD_PLAYERS);
    Controls_WaitRelease(BUTTON_CROSS | BUTTON_START);
}

/* Starts a game: nobody has points or rounds, and all four are in play. The round is -1, for
   Bowls_StartRound() to count up. */
static void Bowls_StartGame(void) {
    u8 i;

    Fx_Set(FX_NORMAL);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_bowls.points[i] = 0;
        g_bowls.roundsWon[i] = 0;
        g_bowls.inPlay[i] = TRUE;
        g_bowls.total[i] = 0;
    }
    g_bowls.round = -1;
    g_bowls.isTurnHidden = TRUE;
    g_bowls.numTied = 0;
}

/* Begins a round: between the players who tied in the last one, or else the next one, for all. */
static void Bowls_StartRound(void) {
    u8 last = 0;
    u8 i;

    Fx_Set(FX_NORMAL);
    if (g_bowls.numTied != 0) {
        for (i = 0; i < MAX_BALLS; i++) {
            g_bowls.throwers[i] = -1;
        }
        for (i = 0; i < g_setup.numPlayers; i++) {
            if (g_bowls.inPlay[i]) {
                last = i;
            }
        }
        g_bowls.numBalls = (last + 1) * g_setup.numBowls;
    } else {
        g_bowls.round++;
        g_bowls.numBalls = g_setup.numPlayers * g_setup.numBowls;
        for (i = 0; i < g_setup.numPlayers; i++) {
            g_bowls.inPlay[i] = TRUE;
        }
    }
    Hud_SetInPlay(g_bowls.inPlay, g_setup.numPlayers);
    if (g_game.shown & GAME_SHOWS_SAND) {
        Sand_Smooth();
    }
}

/* Chooses who throws the jack, the first ball of the round: one of those who tied, if any; or else the one
   with the fewest points in the last round, or anybody with isJackRandom. Then clears the points. */
static void Bowls_ThrowJack(void) {
    u32 i;

    if (g_bowls.numTied != 0) {
        u8 chosen = g_bowls.numTied > 1 ? Random_GetUnsignedRange(0, g_bowls.numTied - 1) : 0;
        u8 count = 0;

        for (i = 0; i < MAX_PLAYERS; i++) {
            if (g_bowls.inPlay[i]) {
                if (count == chosen) {
                    g_bowls.turn = i;
                    break;
                }
                count++;
            }
        }
    } else {
        g_bowls.turn = g_setup.numPlayers > 1 ? Random_GetUnsignedRange(0, g_setup.numPlayers - 1) : 0;
        if (!g_setup.isJackRandom) {
            u8 lowest = g_bowls.points[g_bowls.turn];

            for (i = 1; i < g_setup.numPlayers; i++) {
                u32 index = (g_bowls.turn + i) % g_setup.numPlayers;
                u8 points = g_bowls.points[index];

                if (points < lowest) {
                    g_bowls.turn = index;
                    lowest = points;
                }
            }
        }
    }
    Bowls_SetTurn(g_bowls.turn);
    g_bowls.ball = 0;
    for (i = 0; i < MAX_BALLS; i++) {
        g_balls[i].flags = 0;
    }
    gDrawChars = TRUE;
    Bowls_PrepareThrow();
    g_bowls.throwers[0] = g_bowls.turn;
    g_game.playerMode->reset(g_bowls.player, PSTATE_BOWLS_POS);
    Cameras_Select(CAMERA_BOWL);
    Cameras_SetManual(TRUE);
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_bowls.points[i] = 0;
    }
    Hud_Hide(HUD_SKIP);
    Hud_Hide(HUD_NEXT);
    Bowls_ShowTurn();
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_Jack(void) {
}

/* Enters the flight of the jack: waits for the buttons to be released, hides the controls, and the camera
   follows the ball. (prototype name) */
static void VB_SMGM1Entry_JackFlight(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    Hud_Hide(HUD_BOWLS_CONTROLS);
    Cameras_SetKeepPlace(TRUE);
    Cameras_SetBowl(g_ballInPlay);
    Cameras_SetManual(FALSE);
    Cameras_SetKeepPlace(FALSE);
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_JackFlight(void) {
}

/* Gives a bowl to the next player. When some have tied, those who are out are skipped, but `ball` counts
   their bowls too. */
static void Bowls_ThrowBowl(void) {
    u8 next;

    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    g_bowls.Status = 0;
    g_balls[g_bowls.ball].flags = BALL_ENABLED;
    if (g_bowls.numTied != 0) {
        next = g_bowls.turn;
        do {
            next = (next + 1) % MAX_PLAYERS;
            if (next < g_setup.numPlayers) {
                g_bowls.ball++;
            }
        } while (!g_bowls.inPlay[next]);
    } else {
        g_bowls.ball++;
        next = (g_bowls.turn + 1) % g_setup.numPlayers;
    }
    Bowls_SetTurn(next);
    Bowls_PrepareThrow();
    g_bowls.throwers[g_bowls.ball] = g_bowls.turn;
    g_game.playerMode->reset(g_bowls.player, PSTATE_BOWLS_POS);
    Cameras_SetManual(TRUE);
    Bowls_ShowTurn();
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_Play(void) {
}

/* Enters the display of the throw: the camera follows the ball and the controls hide. (prototype name) */
static void VB_SMGM1Entry_Display(void) {
    Cameras_SetKeepPlace(TRUE);
    Cameras_SetBowl(g_ballInPlay);
    Cameras_SetManual(FALSE);
    Cameras_SetKeepPlace(FALSE);
    Hud_Hide(HUD_BOWLS_CONTROLS);
}

/* What a bowl is worth, by its distance to the jack. */
static int Bowls_GetPoints(u8 ball) {
    sVec3 toJack;
    f32 distance;

    Vec3_Subtract(&toJack, &g_balls[0].position, &g_balls[ball].position);
    distance = Vec3_GetLength(&toJack);
    if (distance < 0.5f) {
        return 3;
    }
    if (distance < 0.8f) {
        return 2;
    }
    if (distance < 1.2f) {
        return 1;
    }
    return 0;
}

/* Counts the points of all in g_bowls.points, from the bowls that were thrown so far. Returns the most that a
   player has, and puts in `winner`, if it is not NULL, the first of those who have them. */
static u8 Bowls_CountPoints(u8 *winner) {
    s8 best;
    u8 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        g_bowls.points[i] = 0;
    }
    for (i = 1; i <= g_bowls.ball; i++) {
        s8 thrower = g_bowls.throwers[i];

        if (thrower != -1) {
            g_bowls.points[thrower] += Bowls_GetPoints(i);
        }
    }
    best = -1;
    for (i = 0; i < g_setup.numPlayers; i++) {
        if (g_bowls.points[i] > best) {
            best = g_bowls.points[i];
            if (winner != NULL) {
                *winner = i;
            }
        }
    }
    return best;
}

/* Decides in `next` what follows a throw, and gives the players 3 seconds to see it, which CROSS or START
   cuts short. A jack off the court sets `isJackOut` and leaves `next` as it was. Otherwise a bowl follows,
   until `ball` comes to `numBalls`. Between players who have tied, the round also ends when everybody has
   thrown as many and one alone has the most points; there `numBalls` can run out before all have thrown all
   of theirs. */
static void Bowls_JudgeThrow(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    if (g_bowls.ball == 0) {
        sVec3 *jack = &g_balls[0].position;

        if (jack->x > g_court.x || jack->x < -g_court.x
            || jack->z > g_court.z || jack->z < -g_court.z) {
            g_bowls.isJackOut = TRUE;
            VB_Hud_SetMessage(MESSAGE_OUT, MESSAGE_NONE);
            Hud_Show(HUD_MESSAGE);
        } else {
            g_bowls.isJackOut = FALSE;
            g_bowls.next = BOWLS_NEXT_THROW;
        }
    } else {
        g_bowls.isJackOut = FALSE;
        if (g_bowls.ball < g_bowls.numBalls) {
            if (g_bowls.numTied != 0 && g_bowls.ball != 0 && g_bowls.turn == g_bowls.throwers[0]) {
                u8 best = Bowls_CountPoints(NULL);
                u8 count = 0;
                u8 i;

                for (i = 0; i < g_setup.numPlayers; i++) {
                    if (g_bowls.points[i] == best) {
                        count++;
                    }
                }
                if (count == 1) {
                    g_bowls.next = BOWLS_END_ROUND;
                } else {
                    g_bowls.next = BOWLS_NEXT_THROW;
                }
            } else {
                g_bowls.next = BOWLS_NEXT_THROW;
            }
        } else {
            g_bowls.next = BOWLS_END_ROUND;
        }
    }
    g_bowls.endTime = g_game.time + 3000;
}

/* Hides the message. (prototype name) */
static void VB_SMGM1Exit_Score(void) {
    Hud_Hide(HUD_MESSAGE);
}

/* Ends a round and shows its points. If several share the most points, only they stay in play and another
   round follows between them. Otherwise the best player wins the round, and the game when he has more than
   half of the rounds: then the state waits for a button, and not for `endTime`. */
static void Bowls_EndRound(void) {
    u8 winner;
    u8 best;
    u8 i;

    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    best = Bowls_CountPoints(&winner);
    g_bowls.numTied = 0;
    for (i = 0; i < g_setup.numPlayers; i++) {
        if (g_bowls.inPlay[i] && g_bowls.points[i] == best) {
            g_bowls.numTied++;
        } else {
            g_bowls.inPlay[i] = FALSE;
        }
    }
    while (i < MAX_PLAYERS) {
        g_bowls.inPlay[i++] = FALSE;
    }
    for (i = 0; i < g_setup.numPlayers; i++) {
        g_bowls.total[i] += g_bowls.points[i];
    }
    if (g_bowls.numTied < 2) {
        g_bowls.numTied = 0;
        g_bowls.roundsWon[winner]++;
        g_bowls.next = BOWLS_NEXT_ROUND;
        if (g_bowls.roundsWon[winner] > g_setup.numRounds / 2) {
            Hud_SetGameWinner(winner);
            g_bowls.next = BOWLS_END_GAME;
        } else {
            Hud_SetRoundWinner(winner);
        }
        Hud_Show(HUD_BOWLS_WINNER);
    } else {
        g_bowls.next = BOWLS_NEXT_ROUND;
        Hud_Show(HUD_BOWLS_TIE);
    }
    Hud_SetPoints(g_bowls.points, g_setup.numPlayers);
    Hud_SetRoundsWon(g_bowls.roundsWon, g_setup.numPlayers);
    Hud_Show(HUD_BOWLS_POINTS);
    Hud_Show(HUD_BOWLS_ROUNDS);
    Hud_Show(HUD_NEXT);
    Cameras_SetKeepPlace(TRUE);
    Cameras_SetBowl(0);
    Cameras_SetManual(FALSE);
    Cameras_SetKeepPlace(FALSE);
    Marks_PlaceJack(g_balls[0].position.x, 0.0f, g_balls[0].position.z);
    Marks_Show(MARKS_JACK);
    g_bowls.endTime = g_game.time + 10000;
}

/* Leaves GSTATE_BOWLS_ROUND_END: hides what Bowls_EndRound() showed, with the mark of the jack. */
static void Bowls_LeaveRoundEnd(void) {
    Hud_Hide(HUD_BOWLS_WINNER);
    Hud_Hide(HUD_BOWLS_ROUNDS);
    Hud_Hide(HUD_BOWLS_POINTS);
    Hud_Hide(HUD_BOWLS_TIE);
    Hud_Hide(HUD_NEXT);
    Marks_Hide(MARKS_JACK);
}

static void Bowls_EnterSuddenDeath(void) {
}

/* Enter handler of GSTATE_BOWLS_SD_JACK: clears the points of the round. It belongs to sudden death
   (GSTATE_BOWLS_SUDDEN_DEATH to GSTATE_BOWLS_SD_DISPLAY), which no transition in use leads into, so that it
   never runs. */
static void Bowls_ClearPoints(void) {
    u8 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        g_bowls.points[i] = 0;
    }
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_SD_Jack(void) {
}

/* Hides the controls. (prototype name) */
static void VB_SMGM1Entry_SD_JackFlight(void) {
    Hud_Hide(HUD_BOWLS_CONTROLS);
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_SD_JackFlight(void) {
}

/* Shows whose turn it is. (prototype name) */
static void VB_SMGM1Entry_SD_Play(void) {
    Bowls_ShowTurn();
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_SD_Play(void) {
}

/* Enters the display of the shot: the camera follows the ball. (prototype name) */
static void VB_SMGM1Entry_SD_Display(void) {
    Cameras_SetKeepPlace(TRUE);
    Cameras_SetBowl(g_ballInPlay);
    Cameras_SetManual(FALSE);
    Cameras_SetKeepPlace(FALSE);
}

/* Does nothing. (prototype name) */
static void VB_SMGM1Exit_SD_Display(void) {
}

/* Shows the rounds that each player won, and all his points in brackets. The table is in the order of the
   players, and not from the best to the worst. */
static void Bowls_EnterResult(void) {
    u8 order[MAX_PLAYERS];
    char lines[MAX_PLAYERS][32];
    u8 i;

    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    for (i = 0; i < g_setup.numPlayers; i++) {
        order[i] = i;
        sprintf(lines[i], "%d   (%d)", g_bowls.roundsWon[i], g_bowls.total[i]);
    }
    Hud_SetResult(order, lines, g_setup.numPlayers);
    Hud_Show(HUD_RESULT);
    Hud_Show(HUD_NEXT);
    Fx_Set(FX_FLYBY);
    gDrawChars = FALSE;
    Wipe_SetKind(WIPE_BLACK);
    Cameras_SelectFile("cam_flyby", FILM_PLACE, 0);
}

/* Hides the prompt to go on. */
static void Bowls_LeaveResult(void) {
    Hud_Hide(HUD_NEXT);
}

/* Leaves the game for the front end. Nothing calls it. */
void Bowls_Quit(void) {
    Controls_WaitRelease(BUTTON_CROSS);
    Controls_WaitRelease(BUTTON_START);
    VB_Game_SetMode(GAME_FRONT_END);
    VB_Game_SetSubGame(SUB_GAME_NONE);
}

/* Makes room for the introductions: takes the balls out of the game, hides most of the marks, clears the
   actions, and lets the players go anywhere. It also flags that all of them were put somewhere else. */
static void Bowls_ClearCourt(void) {
    Players_ClearActions();
    VB_Plyr_SetAllPlyrCol(FALSE);
    VB_Plyr_SignalTeleport(NULL);
    VB_BallDisableAll();
    Marks_Hide(MARKS_SERVE | MARKS_ALL_VECTORS | MARKS_SPIKE_HELPER | MARKS_ARROWS | MARKS_ALL_AIMS);
}

/* Has cross or start been pressed on the introduction? (prototype name) */
static int VB_SMGM1TransTest_IntroDone(void) {
    return Controls_AnyPressed(BUTTON_CROSS) || Controls_AnyPressed(BUTTON_START);
}

/* Has the jack been thrown? (prototype name) */
static int VB_SMGM1TransTest_JackLaunched(void) {
    return g_bowls.player->state == PSTATE_BOWLS_IDLE;
}

/* Is the jack dead? It is as soon as it touches the court, and may still roll. (prototype name) */
static int VB_SMGM1TransTest_JackDone(void) {
    return PlCond_IsBallDead();
}

/* Has the thrower let go of the ball? (prototype name) */
static int VB_SMGM1TransTest_BallLaunched(void) {
    return g_bowls.player->state == PSTATE_BOWLS_IDLE;
}

/* Has the ball stopped? */
static int Bowls_IsBallStopped(void) {
    if (g_bowls.player->state == PSTATE_BOWLS_COMPLETE) {
        sVec3 *velocity = &g_balls[g_bowls.ball].vel;

        if (Vec3_GetLengthSquared(velocity) < 0.01f) {
            return TRUE;
        } else {
            return FALSE;
        }
    } else {
        return FALSE;
    }
}

/* Is the ball dead, with another throw to come, and the pause over or skipped? (prototype name) */
static int VB_SMGM1TransTest_NextPlayer(void) {
    if (g_bowls.next == BOWLS_NEXT_THROW && PlCond_IsBallDead()
        && (g_game.time > g_bowls.endTime || Controls_AnyPressed(BUTTON_CROSS | BUTTON_START))) {
        return TRUE;
    }
    return FALSE;
}

/* Is the ball dead at the end of the round, and the pause over or skipped? (prototype name) */
static int VB_SMGM1TransTest_GameOver(void) {
    if (g_bowls.next == BOWLS_END_ROUND && PlCond_IsBallDead()
        && (g_game.time > g_bowls.endTime || Controls_AnyPressed(BUTTON_CROSS | BUTTON_START))) {
        return TRUE;
    }
    return FALSE;
}

/* Never true: the values of `next` (BOWLS_...) end at 3, and this one asks for 4. No state uses its
   transition, which goes to GSTATE_BOWLS_SUDDEN_DEATH. (prototype name) */
static int VB_SMGM1TransTest_SuddenDeath(void) {
    return g_bowls.next == 4 && Controls_AnyPressed(BUTTON_CROSS | BUTTON_START);
}

/* Always false. (prototype name) */
static int VB_SMGM1TransTest_NextPlayerSD(void) {
    return FALSE;
}

/* Always true. (prototype name) */
static int VB_SMGM1TransTest_SDDraw(void) {
    return TRUE;
}

/* Always true. (prototype name) */
static int VB_SMGM1TransTest_SDOver(void) {
    return TRUE;
}

/* Always true. Nothing uses it. (prototype name) */
int VB_SMGM1TransTest_LeaveScore(void) {
    return TRUE;
}

/* At the end of the game, has cross or start been pressed? (prototype name) */
static int VB_SMGM1TransTest_Restart(void) {
    return g_bowls.next == BOWLS_END_GAME && Controls_AnyPressed(BUTTON_CROSS | BUTTON_START);
}

/* Is the venue over: has everything loaded, and has somebody let go of CROSS or has the time passed? */
static int Bowls_IsVenueDone(void) {
    return Res_IsQueueEmpty() && (Match_WasReleased(BUTTON_CROSS) || g_game.time > g_bowls.endTime);
}

/* Does the second player come now: is there one, has everything loaded, and is the introduction before his
   over or skipped? */
static int Bowls_IsTimeForPlayer2(void) {
    if (g_setup.numPlayers > 1 && Res_IsQueueEmpty() && (g_match.isWipeDone || Script_IsDone())) {
        return TRUE;
    }
    return FALSE;
}

/* Does the third player come now: is there one, has everything loaded, and is the introduction before his
   over or skipped? */
static int Bowls_IsTimeForPlayer3(void) {
    if (g_setup.numPlayers > 2 && Res_IsQueueEmpty() && (g_match.isWipeDone || Script_IsDone())) {
        return TRUE;
    }
    return FALSE;
}

/* Does the fourth player come now: is there one, has everything loaded, and is the introduction before his
   over or skipped? */
static int Bowls_IsTimeForPlayer4(void) {
    if (g_setup.numPlayers > 3 && Res_IsQueueEmpty() && (g_match.isWipeDone || Script_IsDone())) {
        return TRUE;
    }
    return FALSE;
}

/* Is this the introduction of the last player, and is it over or skipped? */
static int Bowls_IsLastPlayerDone(void) {
    return g_setup.numPlayers == g_bowls.turn + 1 && (g_match.isWipeDone || Script_IsDone());
}

/* Has somebody let go of CROSS or START, or has the time of the screen passed? GSTATE_BOWLS_INTRO_SKIP asks
   it too, with a time that is already past. */
static int Bowls_IsVersusDone(void) {
    return Match_WasReleased(BUTTON_CROSS | BUTTON_START) || g_game.time > g_bowls.endTime;
}

/* Always true: GSTATE_BOWLS_START_GAME ends as soon as Bowls_StartGame() has run. */
static int Bowls_IsGameStarted(void) {
    return TRUE;
}

/* Does another round come now: is one to follow, and is the time of the points over or skipped? */
static int Bowls_IsTimeForNextRound(void) {
    if (g_bowls.next == BOWLS_NEXT_ROUND
        && (g_game.time > g_bowls.endTime || Controls_AnyPressed(BUTTON_CROSS | BUTTON_START))) {
        return TRUE;
    }
    return FALSE;
}

/* Always true: GSTATE_BOWLS_START_ROUND ends as soon as Bowls_StartRound() has run. */
static int Bowls_IsRoundStarted(void) {
    return TRUE;
}

/* Always true: GSTATE_BOWLS_SUDDEN_DEATH would end at once. */
static int Bowls_IsSuddenDeathStarted(void) {
    return TRUE;
}

static int Bowls_IsResultDone(void) {
    return Match_WasButtonPressed(BUTTON_CROSS | BUTTON_START);
}

/* Is the jack to be thrown again: did it leave the court, and is the pause over or skipped? Until then it is
   FALSE, even with the jack out. */
static int Bowls_IsJackOut(void) {
    return g_bowls.isJackOut
           && (g_game.time > g_bowls.endTime || Controls_AnyPressed(BUTTON_CROSS | BUTTON_START));
}

static int Bowls_IsIntroSkipped(void) {
    return Match_WasReleased(BUTTON_START);
}

/* Lets the introduction of a player be skipped: when CROSS is let go of and no wipe is in its first half, it
   sets `isWipeDone`, which here means just that. It asks for START too, but START never gets here:
   Bowls_IsIntroSkipped() has already led to GSTATE_BOWLS_INTRO_SKIP, past all the introductions. */
static void Bowls_UpdatePlayer(void) {
    if (!g_match.isWipeDone && Wipe_IsOver() && Match_WasReleased(BUTTON_CROSS | BUTTON_START)) {
        g_match.isWipeDone = TRUE;
    }
}

static void Bowls_UpdateIntroSkip(void) {
}

/* Shows whose turn it is for a while, and then how to throw. Until then the input of all the players is
   ignored. */
static void Bowls_UpdateTurn(void) {
    if (!g_bowls.isTurnHidden) {
        if (g_game.time > g_bowls.endTime) {
            g_bowls.isTurnHidden = TRUE;
            Hud_Hide(HUD_BOWLS_ROUNDS);
            Hud_Hide(HUD_BOWLS_TURN);
            Hud_Show(HUD_BOWLS_CONTROLS);
        } else {
            Controls_ClearPlayer(0);
            Controls_ClearPlayer(1);
            Controls_ClearPlayer(2);
            Controls_ClearPlayer(3);
        }
    }
}

/* Shows who throws, how many bowls he has left with this one (or that it is the jack) and the rounds won, for
   a second and a half: then Bowls_UpdateTurn() hides them. Between players who have tied, the round can end
   before he throws all of those. */
static void Bowls_ShowTurn(void) {
    g_bowls.endTime = g_game.time + 1500;
    g_bowls.isTurnHidden = FALSE;
    if (g_bowls.state == GSTATE_BOWLS_JACK || g_bowls.state == GSTATE_BOWLS_SD_JACK) {
        Hud_SetTurn(g_bowls.player, 0, TRUE);
    } else {
        int numLeft = g_setup.numBowls - (g_bowls.ball - 1) / g_setup.numPlayers;

        Hud_SetTurn(g_bowls.player, numLeft, FALSE);
    }
    Hud_SetRoundsWon(g_bowls.roundsWon, g_setup.numPlayers);
    Hud_Show(HUD_BOWLS_ROUNDS);
    Hud_Show(HUD_BOWLS_TURN);
}
