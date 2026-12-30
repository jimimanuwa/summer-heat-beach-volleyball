// menu.h -- input of the menus

#ifndef MENU_H
#define MENU_H

#include "common.h"
#include "inp.h"

// Invented names. Menu_ReadInput() fills this in once per frame.

// Buttons, as the menus number them. A stick counts as pressed when it is pushed past a threshold.
#define MENU_CROSS          0x00001
#define MENU_SQUARE         0x00002
#define MENU_CIRCLE         0x00004
#define MENU_TRIANGLE       0x00008
#define MENU_L1             0x00010
#define MENU_R1             0x00020
#define MENU_L2             0x00040
#define MENU_R2             0x00080
#define MENU_LEFT           0x00100
#define MENU_RIGHT          0x00200
#define MENU_UP             0x00400
#define MENU_DOWN           0x00800
#define MENU_START          0x01000
#define MENU_SELECT         0x02000
#define MENU_STICK_LEFT     0x04000
#define MENU_STICK_RIGHT    0x08000
#define MENU_STICK_UP       0x10000
#define MENU_STICK_DOWN     0x20000
#define MENU_STICK2_LEFT    0x40000         // the right stick
#define MENU_STICK2_RIGHT   0x80000
#define MENU_STICK2_UP      0x100000
#define MENU_STICK2_DOWN    0x200000

// The pad or the stick
#define MENU_ANY_LEFT       (MENU_LEFT | MENU_STICK_LEFT)
#define MENU_ANY_RIGHT      (MENU_RIGHT | MENU_STICK_RIGHT)
#define MENU_ANY_UP         (MENU_UP | MENU_STICK_UP)
#define MENU_ANY_DOWN       (MENU_DOWN | MENU_STICK_DOWN)
#define MENU_SIDEWAYS       (MENU_ANY_LEFT | MENU_ANY_RIGHT)

#define MENU_SHOULDERS      (MENU_L1 | MENU_R1 | MENU_L2 | MENU_R2)

// Those that a screen can give an action to
#define MENU_ACTIONS        (MENU_CROSS | MENU_SQUARE | MENU_TRIANGLE | MENU_START | \
                             MENU_ANY_LEFT | MENU_ANY_RIGHT | MENU_ANY_UP | MENU_ANY_DOWN)

// The controllers that may work the menus, taken together
typedef struct {
    u32 held;
    u32 changed;                    // since the last frame
    u32 released;
    u32 pressed;
    int sticks[4];                  // x and y of the left one, then of the right one
} sMenuInput;

extern sMenuInput g_menuPads[INP_MAX_PADS]; // each controller by itself
extern sMenuInput g_menuInput;
extern u32        g_menuPadMask;            // those that g_menuInput takes
extern int        g_menuStickThreshold;
extern u16        g_menuPadsConnected;      // one bit for each controller

// menu.c
void Menu_InitInput(void);
void Menu_ReadInput(void);
void Menu_HoldButtons(u8 padNum, u32 buttons);
void Menu_SetPads(u32 mask);

#endif
