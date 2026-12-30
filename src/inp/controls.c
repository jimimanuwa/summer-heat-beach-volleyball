// controls.c -- what the controllers do to the game: the players, the pause, the replays and the cameras
//
// Names are invented unless noted.

#include "cameras.h"
#include "common.h"
#include "controls.h"
#include "fefuncs.h"
#include "fx.h"
#include "game.h"
#include "hud.h"
#include "inp.h"
#include "menu.h"
#include "picture.h"
#include "player.h"
#include "rdrfx.h"
#include "replay.h"
#include "res.h"
#include "setup.h"
#include "vec.h"

#define STICK_CENTER        127.0f          // and how far from the center the stick goes
#define TRIGGER_MIN         25.0f           // in a replay, less than this does not count
#define TRIGGER_MAX         255.0f
#define REPLAY_TRIGGER_MAX  250.0f          // in a replay, full speed from here on
#define MENU_DEAD_ZONE      13              // beyond it, from the center, the stick counts as a button
#define TEXT_NO_PADS_1      446             // the pads of port 1 are missing, and there is no multitap
#define TEXT_NO_PADS_2      447
#define TEXT_NO_PAD         448             // and one for each pad
#define TEXT_NO_PAD_HINT    456
#define NUM_PAD_TEXTS       11
#define QUARTER_TURN        16383           // sic: one less than ANGLE_COS

// guess: for the average of the last positions of a left stick. Nothing reads it (prototype names)
typedef struct {
    u8  first;
    u8  num;
    u8  unk2[10];                           // buf[5][2] in the prototype
    u32 totalLx;
    u32 totalLy;
} sVBInpAverage;

int g_canReadControls = TRUE;

sFrameInput g_controls;
sFrameInput gStepInput;
sControls  gAllPads;
sControls  g_cameraControls;
sVBInpAverage gVBInpAverage[NUM_CONTROLS];  // only Controls_Init() uses it (prototype name)
u32        padButtons[INP_MAX_PADS];
u32        lastPadButtons[INP_MAX_PADS];
u8         g_cameraPads;                    // the pads that g_cameraControls is about: one bit for each
                                            // (invented name)

/* Starts the records, with the sticks in the middle. */
void Controls_Init(void) {
    sFrameInput *controls = &g_controls;
    sFrameInput *players = &gStepInput;
    sVBInpAverage *averages = gVBInpAverage;
    u32 i;

    g_canReadControls = TRUE;
    memset(controls, 0, sizeof(g_controls));
    for (i = 0; i < NUM_CONTROLS; i++) {
        controls->pad[i].analogButtons[AXIS_LEFT_X] = STICK_CENTER_BYTE;
        controls->pad[i].analogButtons[AXIS_LEFT_Y] = STICK_CENTER_BYTE;
        controls->pad[i].analogButtons[AXIS_RIGHT_X] = STICK_CENTER_BYTE;
        controls->pad[i].analogButtons[AXIS_RIGHT_Y] = STICK_CENTER_BYTE;
        averages[i].num = 0;
        averages[i].totalLx = 0;
        averages[i].totalLy = 0;
        averages[i].first = 0;
    }
    memcpy(players, controls, sizeof(gStepInput));
}

/* Does nothing. (prototype name) */
void VB_Inp_Term(void) {
}

/* One bit for each controller that is connected. */
int Controls_GetConnected(void) {
    return Inp_GetConnected();
}

/* Reads the controller of a player into g_controls, unless g_canReadControls says no. */
void Controls_Read(s8 player, s8 padNum) {
    if (g_canReadControls) {
        Controls_ReadPad(&g_controls, player, padNum);
    }
}

/* The player has no controller: clears his record in g_controls. Sic: the sticks too, and 0 is not their
   middle, but as far as they go to the left and down. */
void Controls_Erase(s8 player) {
    memset(&g_controls.pad[player], 0, sizeof(sControls));
}

/* Reads the controller of a player into gStepInput, which is what he moves by. */
void Controls_ReadPlayer(s8 player, s8 padNum) {
    Controls_ReadPad(&gStepInput, player, padNum);
}

/* The player does nothing: no button is held, now or before, and the sticks are in the middle. L2 and R2 keep
   their values. */
void Controls_ClearPlayer(s8 player) {
    sControls *controls = &gStepInput.pad[player];

    controls->analogButtons[AXIS_LEFT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_LEFT_Y] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_Y] = STICK_CENTER_BYTE;
    controls->held = 0;
    controls->lastHeld = 0;
}

/* The four players do nothing: lets go of the buttons and the sticks of gStepInput. Nothing calls it. */
void Controls_ClearPlayers(void) {
    u32 i;

    for (i = 0; i < NUM_CONTROLS; i++) {
        Controls_ClearPlayer(i);
    }
}

/* Controls_ClearPlayer() for a record of g_controls. */
void Controls_Clear(s8 player) {
    sControls *controls = &g_controls.pad[player];

    controls->analogButtons[AXIS_LEFT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_LEFT_Y] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_X] = STICK_CENTER_BYTE;
    controls->analogButtons[AXIS_RIGHT_Y] = STICK_CENTER_BYTE;
    controls->held = 0;
    controls->lastHeld = 0;
}

/* Lets go of the buttons and the sticks of g_controls, until Controls_Read() reads them again. The players
   move by gStepInput, which is not changed. */
void Controls_ClearAll(void) {
    u32 i;

    for (i = 0; i < NUM_CONTROLS; i++) {
        Controls_Clear(i);
    }
}

/* Makes a direction on the court out of the stick or the pad of a player, as the camera in use shows it. */
void Controls_TurnPlayerStick(s8 player) {
    sControls *controls = &gStepInput.pad[player];
    sVec3 stick = g_vec3Zero;
    f32 length;

    stick.z = controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER_BYTE;
    stick.x = controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER_BYTE;
    if (!(g_game.flags & GAME_REPLAY)) {
        if (controls->held & BUTTON_LEFT) {
            stick.z = -STICK_CENTER;
        }
        if (controls->held & BUTTON_RIGHT) {
            stick.z = STICK_CENTER;
        }
        if (controls->held & BUTTON_UP) {
            stick.x = STICK_CENTER;
        }
        if (controls->held & BUTTON_DOWN) {
            stick.x = -STICK_CENTER;
        }
    }
    stick.z = -stick.z;
    length = Float_Sqrt(stick.x * stick.x + stick.z * stick.z);
    if (length > STICK_CENTER) {
        stick.x = stick.x * STICK_CENTER / length;
        stick.z = stick.z * STICK_CENTER / length;
    }
    if (!(g_game.flags & GAME_RAW_STICK)) {
        Vec3_RotateY(&stick, g_gameCam->yaw - QUARTER_TURN);
    }
    controls->analogButtons[AXIS_LEFT_X] = (int)(stick.z + STICK_CENTER);
    controls->analogButtons[AXIS_LEFT_Y] = (int)(stick.x + STICK_CENTER);
}

/* Moves a player as his controller says. */
void Controls_UpdatePlayer(int player) {
    sControls *controls = &gStepInput.pad[player];
    sVec2 stick;
    int action = 0;

    stick.y = controls->analogButtons[AXIS_LEFT_X] - STICK_CENTER_BYTE;
    stick.x = controls->analogButtons[AXIS_LEFT_Y] - STICK_CENTER_BYTE;
    if (controls->held & BUTTON_CROSS) {
        action |= ACTION_CROSS;
    }
    if (controls->held & BUTTON_SQUARE) {
        action |= ACTION_SQUARE;
    }
    if (controls->held & BUTTON_TRIANGLE) {
        action |= ACTION_TRIANGLE;
    }
    if (controls->held & BUTTON_CIRCLE) {
        action |= ACTION_CIRCLE;
    }
    VB_Plyr_Process(player, &stick, action);
}

/* Runs a step of the four players, those of the computer too. */
void Controls_UpdatePlayers(void) {
    u32 i;

    for (i = 0; i < NUM_CONTROLS; i++) {
        Controls_UpdatePlayer(i);
    }
}

int Player_GetAction(sPlayer *player) {
    return player->unk21[1];
}

/* Reads all the controllers, and makes buttons out of the stick. (prototype name) */
void VB_Inp_ProcessMenu(void) {
    Controls_ReadAll();
    if (gAllPads.analogButtons[AXIS_LEFT_Y] > STICK_CENTER_BYTE + MENU_DEAD_ZONE) {
        gAllPads.held |= BUTTON_UP;
    } else if (gAllPads.analogButtons[AXIS_LEFT_Y] < STICK_CENTER_BYTE - MENU_DEAD_ZONE) {
        gAllPads.held |= BUTTON_DOWN;
    }
    if (gAllPads.analogButtons[AXIS_LEFT_X] > STICK_CENTER_BYTE + MENU_DEAD_ZONE) {
        gAllPads.held |= BUTTON_RIGHT;
    } else if (gAllPads.analogButtons[AXIS_LEFT_X] < STICK_CENTER_BYTE - MENU_DEAD_ZONE) {
        gAllPads.held |= BUTTON_LEFT;
    }
}

// The first of some pads, or 0 if there is none
static inline int Pads_GetFirst(int pads) {
    if (pads & 0x01) {
        return 0;
    }
    if (pads & 0x02) {
        return 1;
    }
    if (pads & 0x04) {
        return 2;
    }
    if (pads & 0x08) {
        return 3;
    }
    if (pads & 0x10) {
        return 4;
    }
    if (pads & 0x20) {
        return 5;
    }
    if (pads & 0x40) {
        return 6;
    }
    if (pads & 0x80) {
        return 7;
    }
    return 0;
}

/* Opens the menu of the pause when somebody's controller is taken out, and says which. */
void Controls_CheckRemoved(void) {
    int menu = g_game.gameMode->getPauseMenu();
    int connected;
    int pads;
    int missing;
    int i;

    for (i = 0; i < NUM_PAD_TEXTS; i++) {
        g_texts[TEXT_NO_PADS_1 + i].isShown = FALSE;
    }
    if (menu) {
        connected = Controls_GetConnected();
        pads = Players_GetPads();
        missing = ~connected & pads;
        if (missing) {
            int pad = Pads_GetFirst(missing);
            int isTap1 = FALSE;
            int isTap2 = FALSE;

            if (pads & 0x0e) {
                isTap1 = TRUE;
            }
            if (Pad_GetMultitap(0)) {
                isTap1 = TRUE;
            }
            if (pads & 0xe0) {
                isTap2 = TRUE;
            }
            if (Pad_GetMultitap(1)) {
                isTap2 = TRUE;
            }
            if (pad == 0 && !isTap1) {
                g_texts[TEXT_NO_PADS_1].isShown = TRUE;
            } else if (pad == 4 && !isTap2) {
                g_texts[TEXT_NO_PADS_2].isShown = TRUE;
            } else {
                g_texts[TEXT_NO_PAD + pad].isShown = TRUE;
            }
            g_texts[TEXT_NO_PAD_HINT].isShown = TRUE;
            g_game.pauseMenu = PAUSE_MENU_NO_PAD;
            g_game.pausePads = pads;
            g_feCanResume = FALSE;
            if (VB_Game_GetMode() != GAME_PAUSE) {
                VB_Game_SetMode(GAME_PAUSE);
            }
        } else {
            if (!g_feCanResume) {
                g_game.pausePads = pads;
                Menu_SetPads(g_game.pausePads);
            }
            g_feCanResume = TRUE;
        }
    }
}

/* What the controllers do to a match or a sub game, once per frame. START opens the menu of the pause. In a
   replay, START ends it, CROSS ends it or goes to the next clip, and SQUARE lets the player move through it
   with R2 and L2. Outside a replay g_game.timeScale goes back to 1 in every frame, and L2 and R2 change it
   only with a camera of g_switches.freecam_noHud. The tutorials get no further than the pause. In a
   demonstration any button or stick asks for Demo_Quit(), and nothing else is read. */
void Controls_UpdateGame(void) {
    sFrameInput *pads = &g_controls;
    u32 menu = g_game.gameMode->getPauseMenu();
    sControls *controls;
    int trigger;
    f32 change;                             // of the speed
    u32 i;

    if (g_setup.demoFlags) {
        Controls_ReadAll();
        if (gAllPads.analogButtons[AXIS_LEFT_X] > 144 || gAllPads.analogButtons[AXIS_LEFT_X] < 112
            || gAllPads.analogButtons[AXIS_LEFT_Y] > 144 || gAllPads.analogButtons[AXIS_LEFT_Y] < 112
            || gAllPads.analogButtons[AXIS_RIGHT_X] > 144 || gAllPads.analogButtons[AXIS_RIGHT_X] < 112
            || gAllPads.analogButtons[AXIS_RIGHT_Y] > 144 || gAllPads.analogButtons[AXIS_RIGHT_Y] < 112
            || gAllPads.analogButtons[AXIS_L2] > 16 || gAllPads.analogButtons[AXIS_R2] > 16
            || gAllPads.held) {
            if (Res_IsQueueEmpty()) {
                Hud_SetOnDark(Demo_Quit);
                Hud_Show(HUD_FADE);
            }
        }
        return;
    }
    Controls_CheckRemoved();
    Controls_ReadCameraPads();
    for (i = 0; i < NUM_CONTROLS; i++) {
        controls = &g_controls.pad[i];
        if (menu && menu != PAUSE_MENU_NO_PAD) {
            if (Controls_WasPressed(controls, BUTTON_START)) {
                Menu_HoldButtons(g_players[i].padNum, MENU_START);
                g_game.pauseMenu = menu;
                if (VB_Game_GetMode() != GAME_PAUSE) {
                    g_game.pausePads = 1 << g_players[i].padNum;
                    VB_Game_SetMode(GAME_PAUSE);
                }
            } else if (menu >= PAUSE_MENU_MATCH_OVER) {
                g_game.pauseMenu = menu;
                if (VB_Game_GetMode() != GAME_PAUSE) {
                    g_game.pausePads = Players_GetPads();
                    VB_Game_SetMode(GAME_PAUSE);
                }
            }
        }
        if (Controls_WasReleased(controls, BUTTON_L1) && i == 0) {
            func_00138C98();
        }
    }
    if (VB_Game_GetMode() == GAME_SUB_GAME) {
        int subGame = g_game.subGame;

        if (subGame >= SUB_GAME_TUT_SERVE && subGame <= SUB_GAME_TUT_SPIKE) {
            return;
        }
    }
    if (!(g_game.flags & GAME_REPLAY)) {
        // BUG: a trigger pressed by less than TRIGGER_MIN changes the speed the other way
        trigger = pads->pad[0].analogButtons[AXIS_L2];
        if (trigger) {
            change = trigger;
            change = (change - TRIGGER_MIN) / (TRIGGER_MAX - TRIGGER_MIN);
            g_game.timeScale = 1.0f - change;
        } else {
            g_game.timeScale = 1.0f;
        }
        trigger = pads->pad[0].analogButtons[AXIS_R2];
        if (trigger) {
            change = trigger;
            change = (change - TRIGGER_MIN) / (TRIGGER_MAX - TRIGGER_MIN);
            g_game.timeScale = 1.0f + change;
        }
        if (!g_switches.freecam_noHud) {
            g_game.timeScale = 1.0f;
        }
    }
    if (g_game.flags & GAME_REPLAY) {
        controls = &g_cameraControls;
        if (g_game.flags & GAME_HIGHLIGHTS) {
            if (Controls_WasPressed(controls, BUTTON_CROSS)) {
                Replay_EndClip(TRUE);
                Controls_IgnoreHeld(pads, BUTTON_CROSS);
            }
            if (Controls_WasPressed(controls, BUTTON_START)) {
                Replay_EndClip(FALSE);
                Controls_IgnoreHeld(pads, BUTTON_START);
            }
        } else {
            if (Controls_WasPressed(controls, BUTTON_START)) {
                Replay_EndClip(FALSE);
                Controls_IgnoreHeld(pads, BUTTON_START);
            }
            if (!(g_replays.flags & REPLAY_MANUAL)) {
                if (Controls_WasPressed(controls, BUTTON_CROSS)) {
                    Replay_EndClip(FALSE);
                    Controls_IgnoreHeld(pads, BUTTON_CROSS);
                }
                if (Controls_WasPressed(controls, BUTTON_SQUARE)) {
                    Fx_Set(FX_NORMAL);
                    VB_Hud_SetReplayMode(REPLAY_MODE_SHUFFLE);
                    g_replays.flags |= REPLAY_MANUAL;
                    Rdr_FXRender(FALSE);
                }
            }
        }
        if (g_replays.flags & REPLAY_MANUAL) {
            f32 speed = controls->analogButtons[AXIS_R2];

            if (speed >= TRIGGER_MIN) {
                speed = (speed - TRIGGER_MIN) / (REPLAY_TRIGGER_MAX - TRIGGER_MIN);
                if (speed > 1.0f) {
                    speed = 1.0f;
                }
                g_game.timeScale = speed;
            } else {
                g_game.timeScale = 0.0f;
            }
            speed = controls->analogButtons[AXIS_L2];
            if (speed >= TRIGGER_MIN) {
                speed = (speed - TRIGGER_MIN) / (REPLAY_TRIGGER_MAX - TRIGGER_MIN);
                if (speed > 1.0f) {
                    speed = 1.0f;
                }
                g_game.timeScale -= speed;
            }
        } else if (VB_Game_GetMode() == GAME_MATCH && !(g_game.flags & GAME_HIGHLIGHTS)) {
            g_game.timeScale = g_replays.clips[g_replays.clip].speed;
        } else {
            g_game.timeScale = 1.0f;
        }
    }
}

// Is a stick away from the middle? Nobody looks at AXIS_RIGHT_X
static inline u8 Controls_IsStickMoved(sControls *controls) {
    return controls->analogButtons[AXIS_LEFT_X] > 137 || controls->analogButtons[AXIS_LEFT_X] < 117
           || controls->analogButtons[AXIS_LEFT_Y] > 137 || controls->analogButtons[AXIS_LEFT_Y] < 117
           || controls->analogButtons[AXIS_RIGHT_Y] > 137 || controls->analogButtons[AXIS_RIGHT_Y] < 117;
}

/* Changes the camera with the pad, when that is allowed. */
void Controls_ChangeCamera(void) {
    sControls *controls = &g_cameraControls;
    s16 camera = g_cameraKind;
    int isPrevious = FALSE;
    int isNext = FALSE;
    int isUp = FALSE;
    int isDown = FALSE;
    int isMoved;
    int wanted;
    int skipped;

    if (g_switches.freecam_noHud) {
        wanted = CAMERA_FREE;
        skipped = CAMERA_DYNAMIC_2;
    } else {
        wanted = CAMERA_DYNAMIC_2;
        skipped = CAMERA_FREE;
    }
    if (SubGame_IsTutorial(g_game.subGame)) {
        return;
    }
    if (Controls_WasPressed(controls, BUTTON_RIGHT)) {
        isNext = TRUE;
    } else if (Controls_WasPressed(controls, BUTTON_LEFT)) {
        isPrevious = TRUE;
    }
    // Nothing is left of what these two did
    if (Controls_WasPressed(controls, BUTTON_UP)) {
        isUp = TRUE;
    } else if (Controls_WasPressed(controls, BUTTON_DOWN)) {
        isDown = TRUE;
    }
    isMoved = Controls_IsStickMoved(controls);
    if (((g_game.flags & GAME_REPLAY) || g_switches.freecam_noHud) && (isNext || isPrevious)) {
        if (g_game.flags & GAME_REPLAY) {
            if (isNext) {
                camera++;
            } else if (isPrevious) {
                camera--;
            }
            while (camera == -1 || camera == skipped || camera == CAMERA_OVER_BALL
                   || camera == CAMERA_BOWLS_AREA || camera == CAMERA_SIDE || camera == CAMERA_FILM
                   || camera == CAMERA_DYNAMIC_2 || camera == CAMERA_DYNAMIC_3 || camera == CAMERA_BASELINE
                   || camera == CAMERA_ABOVE || camera == CAMERA_FIXED || camera == CAMERA_BOWL
                   || camera == CAMERA_POINT || camera == CAMERA_NERD_SMASH || camera == CAMERA_HOUSE
                   || camera == CAMERA_HEAD || camera == CAMERA_FILE) {
                if (isNext) {
                    camera++;
                    if (camera >= CAMERA_FILE) {
                        camera = 0;
                    }
                } else {
                    camera--;
                    if (camera < 0) {
                        camera = CAMERA_HEAD;
                    }
                }
            }
        } else {
            if (isNext) {
                camera++;
            } else if (isPrevious) {
                camera--;
            }
            while (camera != wanted) {
                if (isNext) {
                    camera++;
                    if (camera >= CAMERA_FILE) {
                        camera = 0;
                    }
                } else {
                    camera--;
                    if (camera < 0) {
                        camera = CAMERA_HEAD;
                    }
                }
            }
        }
        Cameras_SetManualAfterWipe(FALSE);
        Wipe_SetKind(WIPE_WHITE);
        Cameras_SelectAfterWipe(camera);
    }
    if ((g_replays.flags & REPLAY_MANUAL) && isMoved) {
        Cameras_SetManualAfterWipe(TRUE);
    }
}

/* TRUE if one of `buttons` is held and none of them was at the reading before. So a button that is pressed
   while another of them is held does not count. */
int Controls_WasPressed(sControls *pad, int buttons) {
    u32 held = pad->held;
    u32 last = pad->lastHeld;

    if (!(held & buttons)) {
        return FALSE;
    }
    if (last & buttons) {
        return FALSE;
    }
    return TRUE;
}

/* TRUE if one of `buttons` was held at the reading before and none of them is now. So a button that is let go
   while another of them is held does not count. */
int Controls_WasReleased(sControls *pad, int buttons) {
    u32 held = pad->held;
    u32 last = pad->lastHeld;

    if (held & buttons) {
        return FALSE;
    }
    if (last & buttons) {
        return TRUE;
    }
    return FALSE;
}

int Controls_IsHeld(sControls *pad, int buttons) {
    u32 held = pad->held;

    return (held & buttons) != 0;
}

/* Lets buttons that are still held count as pressed again. Nothing calls it. */
void Controls_AllowHeldOf(sControls *pad, int buttons) {
    pad->lastHeld &= ~buttons;
}

static inline void Controls_SetLastHeld(sControls *pad, int buttons) {
    pad->lastHeld = buttons;
}

/* What is held now does not count as pressed. The buttons to wait for are not looked at. */
void Controls_IgnoreHeldOf(sControls *pad, u32 buttons) {
    if (pad->held) {
        Controls_SetLastHeld(pad, BUTTON_ALL);
    } else {
        Controls_SetLastHeld(pad, 0);
    }
}

/* What is held now on the four records of `input` does not count as pressed, whatever `buttons` says: it is
   not looked at. */
void Controls_IgnoreHeld(sFrameInput *input, u32 buttons) {
    Controls_IgnoreHeldOf(&input->pad[0], buttons);
    Controls_IgnoreHeldOf(&input->pad[1], buttons);
    Controls_IgnoreHeldOf(&input->pad[2], buttons);
    Controls_IgnoreHeldOf(&input->pad[3], buttons);
}

void Controls_WaitRelease(int buttons) {
    Controls_IgnoreHeld(&g_controls, buttons);
}

void Controls_WaitPlayerRelease(void) {
    Controls_IgnoreHeld(&gStepInput, BUTTON_ALL);
}

/* Has one of `buttons` just been pressed in any of the four records of g_controls? Each is asked with
   Controls_WasPressed(). */
u8 Controls_AnyPressed(int buttons) {
    if (Controls_WasPressed(&g_controls.pad[0], buttons)) {
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[1], buttons)) {
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[2], buttons)) {
        return TRUE;
    }
    if (Controls_WasPressed(&g_controls.pad[3], buttons)) {
        return TRUE;
    }
    return FALSE;
}

/* Reads all the controllers as if they were one, into gAllPads. */
void Controls_ReadAll(void) {
    int sums[NUM_AXES];
    sFrameInput read;
    u16 last = gAllPads.held;
    u32 pad;
    u32 i;

    memset(&gAllPads, 0, sizeof(gAllPads));
    for (i = 0; i < NUM_AXES; i++) {
        sums[i] = 0;
    }
    for (pad = 0; pad < INP_MAX_PADS; pad++) {
        if (Inp_IsConnected(pad)) {
            Controls_ReadPad(&read, 0, pad);
            for (i = 0; i < NUM_STICK_AXES; i++) {
                sums[i] += read.pad[0].analogButtons[i] - STICK_CENTER_BYTE;
            }
            for (i = NUM_STICK_AXES; i < NUM_AXES; i++) {
                sums[i] += read.pad[0].analogButtons[i];
            }
            gAllPads.held |= read.pad[0].held;
            lastPadButtons[pad] = padButtons[pad];
            padButtons[pad] = read.pad[0].held;
        }
    }
    for (i = 0; i < NUM_STICK_AXES; i++) {
        gAllPads.analogButtons[i] = sums[i] + STICK_CENTER_BYTE;
    }
    for (i = NUM_STICK_AXES; i < NUM_AXES; i++) {
        gAllPads.analogButtons[i] = sums[i];
    }
    gAllPads.lastHeld = last;
}

/* Was one of `buttons` held on a controller, in one of the last two times that Controls_ReadAll() read it?
   The controller is read again too, and that is not looked at. Only the buttons up to BUTTON_CIRCLE fit in
   the u8. (prototype name) */
int VB_Inp_PressedPad(u8 pad, u8 buttons) {
    sFrameInput read;

    if (!Inp_IsConnected(pad)) {
        return FALSE;
    }
    Controls_ReadPad(&read, 0, pad);
    return ((lastPadButtons[pad] | padButtons[pad]) & buttons) != 0;
}

/* Chooses the controllers that turn the camera: one bit for each. */
void Controls_SetCameraPads(u8 pads) {
    g_cameraPads = pads;
}

/* Reads the controllers that Controls_SetCameraPads() chose, as if they were one, into g_cameraControls. */
void Controls_ReadCameraPads(void) {
    int sums[NUM_AXES];
    sFrameInput read;
    u32 held[INP_MAX_PADS];         // these two only copy each other: Controls_ReadAll() has padButtons and
    u32 lastHeld[INP_MAX_PADS];     // lastPadButtons for the same
    u16 last = g_cameraControls.held;
    u32 pad;
    u32 i;

    memset(&g_cameraControls, 0, sizeof(g_cameraControls));
    for (i = 0; i < NUM_AXES; i++) {
        sums[i] = 0;
    }
    for (pad = 0; pad < INP_MAX_PADS; pad++) {
        if (((g_cameraPads >> pad) & 1) && Inp_IsConnected(pad)) {
            Controls_ReadPad(&read, 0, pad);
            for (i = 0; i < NUM_STICK_AXES; i++) {
                sums[i] += read.pad[0].analogButtons[i] - STICK_CENTER_BYTE;
            }
            for (i = NUM_STICK_AXES; i < NUM_AXES; i++) {
                sums[i] += read.pad[0].analogButtons[i];
            }
            g_cameraControls.held |= read.pad[0].held;
            lastHeld[pad] = held[pad];
            held[pad] = read.pad[0].held;
        }
    }
    for (i = 0; i < NUM_STICK_AXES; i++) {
        g_cameraControls.analogButtons[i] = sums[i] + STICK_CENTER_BYTE;
    }
    for (i = NUM_STICK_AXES; i < NUM_AXES; i++) {
        g_cameraControls.analogButtons[i] = sums[i];
    }
    g_cameraControls.lastHeld = last;
}
