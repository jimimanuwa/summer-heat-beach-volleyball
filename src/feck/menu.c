// menu.c -- input of the menus (every name is invented)

#include "menu.h"

#define STICK_THRESHOLD     110             // of 127: how far a stick must be to count as a button

sMenuInput g_menuPads[INP_MAX_PADS];
sMenuInput g_menuInput;
u32        g_menuPadMask;
int        g_menuStickThreshold;
u16        g_menuPadsConnected;

/* Forgets what is pressed, and lets every controller work the menus. A button that is still down counts as
   pressed again at the next reading. */
void Menu_InitInput(void) {
    sMenuInput *input = g_menuPads;
    int i;

    for (i = 0; i < INP_MAX_PADS; i++, input++) {
        input->held = 0;
        input->changed = 0;
        input->pressed = 0;
        input->released = 0;
        input->sticks[0] = 0;
        input->sticks[1] = 0;
        input->sticks[2] = 0;
        input->sticks[3] = 0;
    }
    g_menuPadMask = 0xFF;
    g_menuInput.held = 0;
    g_menuInput.changed = 0;
    g_menuInput.pressed = 0;
    g_menuInput.released = 0;
    g_menuInput.sticks[0] = 0;
    g_menuInput.sticks[1] = 0;
    g_menuInput.sticks[2] = 0;
    g_menuInput.sticks[3] = 0;
    g_menuStickThreshold = STICK_THRESHOLD;
    g_menuPadsConnected = 0;
}

/* Reads the controllers. Called once per frame. */
void Menu_ReadInput(void) {
    u32 allHeld;
    sMenuInput *input;
    int i;

    g_menuPadsConnected = 0;
    allHeld = 0;
    input = g_menuPads;
    for (i = 0; i < INP_MAX_PADS; i++) {
        int isConnected = Inp_IsConnected(i);

        if (isConnected) {
            u32 held = 0;

            g_menuPadsConnected |= 1 << i;
            if (Inp_IsDown(i, INP_UP)) {
                held |= MENU_UP;
            }
            if (Inp_IsDown(i, INP_DOWN)) {
                held |= MENU_DOWN;
            }
            if (Inp_IsDown(i, INP_LEFT)) {
                held |= MENU_LEFT;
            }
            if (Inp_IsDown(i, INP_RIGHT)) {
                held |= MENU_RIGHT;
            }
            if (Inp_IsDown(i, INP_CROSS)) {
                held |= MENU_CROSS;
            }
            if (Inp_IsDown(i, INP_SQUARE)) {
                held |= MENU_SQUARE;
            }
            if (Inp_IsDown(i, INP_CIRCLE)) {
                held |= MENU_CIRCLE;
            }
            if (Inp_IsDown(i, INP_TRIANGLE)) {
                held |= MENU_TRIANGLE;
            }
            if (Inp_IsDown(i, INP_START)) {
                held |= MENU_START;
            }
            if (Inp_IsDown(i, INP_SELECT)) {
                held |= MENU_SELECT;
            }
            if (Inp_IsDown(i, INP_L1)) {
                held |= MENU_L1;
            }
            if (Inp_IsDown(i, INP_R1)) {
                held |= MENU_R1;
            }
            if (Inp_IsDown(i, INP_L2)) {
                held |= MENU_L2;
            }
            if (Inp_IsDown(i, INP_R2)) {
                held |= MENU_R2;
            }

            input->sticks[0] = Inp_GetValue(i, INP_LEFT_STICK_RIGHT);
            if (input->sticks[0] <= -g_menuStickThreshold) {
                held |= MENU_STICK_LEFT;
            } else if (input->sticks[0] >= g_menuStickThreshold) {
                held |= MENU_STICK_RIGHT;
            }
            input->sticks[1] = Inp_GetValue(i, INP_LEFT_STICK_UP);
            if (input->sticks[1] <= -g_menuStickThreshold) {
                held |= MENU_STICK_DOWN;
            } else if (input->sticks[1] >= g_menuStickThreshold) {
                held |= MENU_STICK_UP;
            }
            input->sticks[2] = Inp_GetValue(i, INP_RIGHT_STICK_RIGHT);
            if (input->sticks[2] <= -g_menuStickThreshold) {
                held |= MENU_STICK2_LEFT;
            } else if (input->sticks[2] >= g_menuStickThreshold) {
                held |= MENU_STICK2_RIGHT;
            }
            input->sticks[3] = Inp_GetValue(i, INP_RIGHT_STICK_UP);
            if (input->sticks[3] <= -g_menuStickThreshold) {
                held |= MENU_STICK2_DOWN;
            } else if (input->sticks[3] >= g_menuStickThreshold) {
                held |= MENU_STICK2_UP;
            }

            input->changed = input->held ^ held;
            input->pressed = held & input->changed;
            input->released = input->held & input->changed;
            input->held = held;
            if ((1 << i) & g_menuPadMask) {
                allHeld |= held;
            }
        } else {
            input->held = 0;
            input->changed = 0;
            input->pressed = 0;
            input->released = 0;
            input->sticks[0] = 0;
            input->sticks[1] = 0;
            input->sticks[2] = 0;
            input->sticks[3] = 0;
        }
        input++;
    }
    g_menuInput.changed = g_menuInput.held ^ allHeld;
    g_menuInput.pressed = allHeld & g_menuInput.changed;
    g_menuInput.released = g_menuInput.held & g_menuInput.changed;
    g_menuInput.held = allHeld;
}

/* Acts as if buttons of a controller were held. */
void Menu_HoldButtons(u8 padNum, u32 buttons) {
    g_menuPads[padNum].held |= buttons;
    g_menuInput.held |= buttons;
}

/* Chooses the controllers that work the menus. */
void Menu_SetPads(u32 mask) {
    g_menuPadMask = mask;
}
