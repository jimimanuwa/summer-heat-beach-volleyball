// controls.h -- the controllers as the game sees them: one record for each pad, player and purpose
//
// Names are invented unless noted.

#ifndef CONTROLS_H
#define CONTROLS_H

#include "common.h"
#include "inp.h"

#define NUM_CONTROLS            4

// Buttons: Controls_ReadPad() reads each one from the controller that inp.c keeps
#define PAD_BUTTON_1            0x0001          // nothing sets it
#define BUTTON_UP               0x0002
#define BUTTON_DOWN             0x0004
#define BUTTON_LEFT             0x0008
#define BUTTON_RIGHT            0x0010
#define BUTTON_CROSS            0x0020
#define BUTTON_SQUARE           0x0040
#define BUTTON_CIRCLE           0x0080
#define BUTTON_TRIANGLE         0x0100
#define BUTTON_START            0x0800
#define BUTTON_SELECT           0x1000
#define BUTTON_L1               0x2000
#define BUTTON_R1               0x4000
#define BUTTON_STICKS           0x8000          // L3 or R3
#define BUTTON_ALL              0xffffffff

#define STICK_CENTER_BYTE       127

// Index into sControls.analogButtons. The sticks go from 0 to 254: to the left and down are the low values.
enum {
    AXIS_LEFT_X,
    AXIS_LEFT_Y,
    AXIS_RIGHT_X,
    AXIS_RIGHT_Y,
    NUM_STICK_AXES,
    AXIS_L2 = NUM_STICK_AXES,                   // these two from 0, when they are not pressed
    AXIS_R2,
    NUM_AXES
};

// The buttons of one controller
typedef struct {
    u16 held;
    u8  analogButtons[NUM_AXES];                // AXIS_... (prototype name)
    u16 lastHeld;
} sControls;

// The controllers of the four players, together: what is recorded of a step for a replay (prototype name)
typedef struct {
    sControls pad[NUM_CONTROLS];                // (prototype name)
} sFrameInput;

// What the player wants to do, in sPlayer.unk21[1]. They are put together with |, though the third is no bit
enum {
    ACTION_CROSS = 1,
    ACTION_SQUARE,
    ACTION_TRIANGLE,
    ACTION_CIRCLE
};

struct sPlayer;

extern sFrameInput g_controls;                  // of each pad
extern sFrameInput gStepInput;                  // of each player
extern sControls gAllPads;                      // of all the controllers together
extern sControls g_cameraControls;              // of those that Controls_SetCameraPads() chose, together
                                                // (invented name)
extern int       g_canReadControls;             // Controls_Read() works. HUD_FADE stops it when it starts to
                                                // darken the screen, until it has cleared it again.
                                                // Controls_ReadPlayer() does not ask (invented name)

void Controls_Init(void);
int  Controls_GetConnected(void);
void Controls_Read(s8 player, s8 padNum);                   // into g_controls
void Controls_Erase(s8 player);                             // when the player has no controller
void Controls_ReadPlayer(s8 player, s8 padNum);             // into gStepInput
void Controls_ClearPlayer(s8 player);
void Controls_ClearAll(void);                               // g_controls
void Controls_TurnPlayerStick(s8 player);                   // as the camera in use shows the court
void Controls_UpdatePlayer(int player);
void Controls_UpdatePlayers(void);
int  Player_GetAction(struct sPlayer *player);
void VB_Inp_ProcessMenu(void);
void Controls_CheckRemoved(void);
void Controls_UpdateGame(void);
void Controls_ChangeCamera(void);
int  Controls_WasPressed(sControls *pad, int buttons);      // is one held, and none at the last reading?
int  Controls_WasReleased(sControls *pad, int buttons);     // is none held, and one was at the last reading?
int  Controls_IsHeld(sControls *pad, int buttons);
void Controls_WaitRelease(int buttons);
void Controls_WaitPlayerRelease(void);
u8   Controls_AnyPressed(int buttons);                      // did anybody press one of them?
void Controls_IgnoreHeld(sFrameInput *input, u32 buttons);  // nothing that is held now counts as pressed
void Controls_ReadAll(void);                                   // reads the controllers
int  VB_Inp_PressedPad(u8 pad, u8 buttons);
void Controls_SetCameraPads(u8 pads);                       // one bit for each that is read, or ALL_PADS
void Controls_ReadCameraPads(void);

// main.c
void Controls_ReadPad(sFrameInput *input, s8 index, s8 pad);    // reads a controller into input->pad[index]

#endif
