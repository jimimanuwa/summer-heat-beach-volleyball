// inp.h -- controllers

#ifndef INP_H
#define INP_H

#include "common.h"

#define INP_MAX_PADS        8               // two ports with a multitap each
#define ALL_PADS            0xff            // one bit for each pad
#define INP_NUM_BUTTONS     24

// Buttons: the bits of the pad data, then the four directions of each stick.
typedef enum {
    INP_L2,
    INP_R2,
    INP_L1,
    INP_R1,
    INP_TRIANGLE,
    INP_CIRCLE,
    INP_CROSS,
    INP_SQUARE,
    INP_SELECT,
    INP_L3,
    INP_R3,
    INP_START,
    INP_UP,
    INP_RIGHT,
    INP_DOWN,
    INP_LEFT,
    INP_LEFT_STICK_UP,
    INP_LEFT_STICK_DOWN,
    INP_LEFT_STICK_LEFT,
    INP_LEFT_STICK_RIGHT,
    INP_RIGHT_STICK_UP,
    INP_RIGHT_STICK_DOWN,
    INP_RIGHT_STICK_LEFT,
    INP_RIGHT_STICK_RIGHT
} InpButton;

// sInput.buttons: how far it is pressed, 0 to INP_FULL, above two flags
#define INP_PRESSED         0x1             // went down in this update
#define INP_RELEASED        0x2             // went up in this update
#define INP_LEVEL_SHIFT     8
#define INP_FULL            0x10000

// Name from the allocation tag "sInput"; member names are invented.
typedef struct {
    u16 padId;
    u16 port;
    u16 slot;
    u16 phase;                              // step of the connection sequence, a PadPhase
    u16 numButtons;
    s16 mode;                               // terminal id of the pad, -1 if there is none
    u16 unkC;
    u8  actuators[6];                       // vibration, as scePadSetActDirect takes it: first the small
                                            // motor, on or off, and then the large one, 0 to 255
    u8  actuatorMap[6];
    u32 buttons[INP_NUM_BUTTONS];
} sInput;

extern sInput *g_inputs[INP_MAX_PADS];

// inp.c: invented names; the prefix is from the I/O module's inp_iop.c (Inp_Start)
void Inp_Init(void);
void Inp_Term(void);
void Inp_Update(void);
void Inp_SetVibration(u32 pad, int level);
int  Inp_IsDown(u32 pad, u32 button);
int  Inp_GetValue(u32 pad, u32 button);
int  Inp_WasPressed(u32 pad, u32 button);
int  Inp_WasReleased(u32 pad, u32 button);
int  Inp_IsConnected(u32 pad);
int  Inp_GetConnected(void);

// pad.c: invented names
void    Pad_Init(void);
int     Pad_GetMultitap(int port);
sInput *Pad_GetInput(u32 pad);
void    Pad_SetVibration(sInput *input, int smallMotor, int largeMotor);
void    Pad_Update(u32 usec, u32 bUSBEnabled);

#endif
