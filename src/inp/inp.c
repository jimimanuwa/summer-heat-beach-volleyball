// inp.c -- controllers: what the game asks about buttons and sticks
//
// Function names are invented.

#include "common.h"
#include "inp.h"

#define DOWN_LEVEL          8000            // a button counts as down above this level, out of INP_FULL

// level of one direction of a stick, 0 to 128
#define DIRECTION(input, button) \
    ((input)->numButtons > (button) ? ((input)->buttons[button] >> INP_LEVEL_SHIFT) >> 9 : 0)

sInput *g_inputs[INP_MAX_PADS];

/* Starts the controllers. */
void Inp_Init(void) {
    int i;

    Pad_Init();
    for (i = 0; i < INP_MAX_PADS; i++) {
        g_inputs[i] = Pad_GetInput(i);
    }
}

/* Does nothing, and nothing calls it. */
void Inp_Term(void) {
}

/* Reads every controller. */
void Inp_Update(void) {
    Pad_Update(0, 0);
}

/* Switches the vibration of a controller on (`level` above 0) or off. How much above 0 makes no difference:
   only the small motor is used, and it has no levels. */
void Inp_SetVibration(u32 pad, int level) {
    if (pad >= INP_MAX_PADS) {
        return;
    }
    Pad_SetVibration(g_inputs[pad], level, 0);
}

/* Is a button held down? */
int Inp_IsDown(u32 pad, u32 button) {
    sInput *input;

    if (pad >= INP_MAX_PADS) {
        return FALSE;
    }
    input = g_inputs[pad];
    return button < input->numButtons ? (input->buttons[button] >> INP_LEVEL_SHIFT) > DOWN_LEVEL : FALSE;
}

/*
 * Returns the level of a button, 0 to 255. Up and right of a stick stand for its axis and give the position
 * of the stick instead, -127 to 127.
 */
int Inp_GetValue(u32 pad, u32 button) {
    sInput *input;
    int value;

    if (pad >= INP_MAX_PADS) {
        return 0;
    }
    input = g_inputs[pad];
    switch (button) {
    case INP_LEFT_STICK_UP:
        value = DIRECTION(input, INP_LEFT_STICK_UP) - DIRECTION(input, INP_LEFT_STICK_DOWN);
        if (value > 127) {
            value = 127;
        }
        if (value < -127) {
            value = -127;
        }
        break;
    case INP_LEFT_STICK_RIGHT:
        value = DIRECTION(input, INP_LEFT_STICK_RIGHT) - DIRECTION(input, INP_LEFT_STICK_LEFT);
        if (value > 127) {
            value = 127;
        }
        if (value < -127) {
            value = -127;
        }
        break;
    case INP_RIGHT_STICK_UP:
        value = DIRECTION(input, INP_RIGHT_STICK_UP) - DIRECTION(input, INP_RIGHT_STICK_DOWN);
        if (value > 127) {
            value = 127;
        }
        if (value < -127) {
            value = -127;
        }
        break;
    case INP_RIGHT_STICK_RIGHT:
        value = DIRECTION(input, INP_RIGHT_STICK_RIGHT) - DIRECTION(input, INP_RIGHT_STICK_LEFT);
        if (value > 127) {
            value = 127;
        }
        if (value < -127) {
            value = -127;
        }
        break;
    default:
        value = button < input->numButtons ? (input->buttons[button] >> INP_LEVEL_SHIFT) >> 8 : 0;
        if (value > 255) {
            value = 255;
        }
        break;
    }
    return value;
}

/* Did a button go down in the last update? */
int Inp_WasPressed(u32 pad, u32 button) {
    sInput *input;

    if (pad >= INP_MAX_PADS) {
        return FALSE;
    }
    input = g_inputs[pad];
    return button < input->numButtons ? input->buttons[button] & INP_PRESSED : FALSE;
}

/* Did a button go up in the last update? Nothing calls it. */
int Inp_WasReleased(u32 pad, u32 button) {
    sInput *input;

    if (pad >= INP_MAX_PADS) {
        return FALSE;
    }
    input = g_inputs[pad];
    return button < input->numButtons ? input->buttons[button] & INP_RELEASED : FALSE;
}

/* Has the connection sequence found a pad? */
int Inp_IsConnected(u32 pad) {
    if (pad < INP_MAX_PADS) {
        sInput *input = g_inputs[pad];

        return input->mode != -1;
    }
    return FALSE;
}

/* Returns one bit per controller that is connected. */
int Inp_GetConnected(void) {
    int connected = 0;
    int i;

    for (i = 0; i < INP_MAX_PADS; i++) {
        if (Inp_IsConnected(i)) {
            connected |= 1 << i;
        }
    }
    return connected;
}
