// pad.c -- controllers: libpad and libmtap
//
// Function names are invented unless noted; "sInput" is known.

#include "common.h"
#include "inp.h"
#include "mem.h"
#include "sdk/libmtap.h"
#include "sdk/libpad.h"

#define NUM_DIGITAL         16              // buttons below this one are a bit of the pad data

#define DIGITAL_LEVEL       (INP_FULL / 2)  // level of a held button without a pressure reading

// a stick rests at 128; nothing counts between these two positions
#define STICK_LOW           96
#define STICK_HIGH          160

// terminal ids
#define PAD_ID_DIGITAL      4
#define PAD_ID_DUALSHOCK    7

// the id in the pad data: type of terminal, then number of halfwords
#define PAD_TYPE(id)        ((id) & 0xf0)
#define PAD_TYPE_JOYSTICK   0x50
#define PAD_TYPE_ANALOG     0x70

#define PAD_ID_PRESSURE     0x79            // first id with pressure readings
#define NUM_PRESSURE_IDS    7

typedef enum {
    PHASE_IDENTIFY = 0,
    PHASE_DIGITAL_CHECK = 40,               // a digital pad may have an analog mode
    PHASE_DIGITAL_SET_MODE,
    PHASE_DIGITAL_WAIT_MODE,
    PHASE_ANALOG_SET_ACTUATORS = 70,
    PHASE_ANALOG_WAIT_ACTUATORS,
    PHASE_ANALOG_CHECK_PRESSURE,
    PHASE_ANALOG_SET_PRESSURE = 76,
    PHASE_ANALOG_WAIT_PRESSURE,
    PHASE_READY = 99
} PadPhase;

// where the pad data has the pressure of a button or the axis of a stick, 0 if nowhere
static const u8 s_buttonOffsets[INP_NUM_BUTTONS] = {
    18, 19, 16, 17, 12, 13, 14, 15,
    0, 0, 0, 0, 10, 8, 11, 9,
    7, 7, 6, 6, 5, 5, 4, 4
};

static u8 s_padBuffers[INP_MAX_PADS][scePadDmaBufferMax * 16] __attribute__((aligned(64)));

u32      gInp_PadData;                      // buttons of the first controller; never read
sInput **g_padInputs;

// Nothing uses these four (prototype names)
void *gpMemPad1;
void *gpMemPad2;
void *gpMemPad3;
void *gpMemKey1;

static int init_usbinterface(void);

/* Starts libpad and libmtap, opens every port and allocates the inputs. */
void Pad_Init(void) {
    int i;
    int j;
    sInput **inputs;
    sInput *input;

    sceMtapInit();
    sceMtapPortOpen(0);
    sceMtapPortOpen(1);
    scePadInit(0);
    for (i = 0; i < INP_MAX_PADS; i++) {
        scePadPortOpen(i / 4, i % 4, s_padBuffers[i]);
    }
    init_usbinterface();

    inputs = Mem_Malloc(INP_MAX_PADS * sizeof(sInput *), "p32");
    if (!inputs) {
        return;
    }
    g_padInputs = inputs;
    for (i = 0; i < INP_MAX_PADS; i++) {
        input = Mem_Malloc(sizeof(sInput), "sInput");
        if (!input) {
            return;
        }
        inputs[i] = input;
        input->port = i / 4;
        input->slot = i % 4;
        input->numButtons = INP_NUM_BUTTONS;
        for (j = 0; j < 6; j++) {
            input->actuators[j] = 0;
            input->actuatorMap[j] = 0xff;
        }
        input->actuatorMap[0] = 0;
        input->actuatorMap[1] = 1;
    }
}

/* Is there a multitap in a port? */
int Pad_GetMultitap(int port) {
    return sceMtapGetConnection(port);
}

/* Returns the input of a controller. */
sInput *Pad_GetInput(u32 pad) {
    sInput **inputs = g_padInputs;

    if (pad >= INP_MAX_PADS) {
        return NULL;
    }
    return inputs[pad];
}

/* Takes the connection sequence of a controller one step further and reads it; returns its button bits. */
static u32 Pad_UpdateInput(sInput *input, u32 usec) {
    u8 padData[32];
    int port = input->port;
    int slot = input->slot;
    u32 buttons = 0;
    u8 *data = NULL;
    int state = scePadGetState(port, slot);
    int i;

    if (state == scePadStateDiscon) {
        input->phase = PHASE_IDENTIFY;
    }

    switch (input->phase) {
    case PHASE_IDENTIFY: {
        int id;
        int exId;

        if (state != scePadStateStable && state != scePadStateFindCTP1) {
            input->mode = -1;
            break;
        }
        id = scePadInfoMode(port, slot, InfoModeCurID, -1);
        if (id == 0) {
            input->mode = -1;
            break;
        }
        exId = scePadInfoMode(port, slot, InfoModeCurExID, 0);
        if (exId > 0) {
            id = exId;
        }
        switch (id) {
        case PAD_ID_DIGITAL:
            input->mode = id;
            input->phase = PHASE_DIGITAL_CHECK;
            break;
        case PAD_ID_DUALSHOCK:
            input->phase = PHASE_ANALOG_SET_ACTUATORS;
            input->mode = id;
            break;
        default:
            input->phase = PHASE_READY;
            input->mode = -1;
            break;
        }
        break;
    }

    case PHASE_DIGITAL_CHECK:
        if (scePadInfoMode(port, slot, InfoModeIdTable, -1) == 0) {
            input->phase = PHASE_READY;
            break;
        }
        input->phase++;
        // fall through
    case PHASE_DIGITAL_SET_MODE:
        if (scePadSetMainMode(port, slot, 1, 3) == 1) {
            input->phase++;
        }
        break;
    case PHASE_DIGITAL_WAIT_MODE:
        if (scePadGetReqState(port, slot) == scePadReqStateFaild) {
            input->phase--;
        }
        if (scePadGetReqState(port, slot) == scePadReqStateComplete) {
            input->phase = PHASE_IDENTIFY;
        }
        break;

    case PHASE_ANALOG_SET_ACTUATORS:
        if (scePadInfoAct(port, slot, -1, 0) == 0) {
            input->phase = PHASE_READY;
            break;
        }
        if (scePadSetActAlign(port, slot, input->actuatorMap) != 0) {
            input->phase++;
        }
        break;
    case PHASE_ANALOG_WAIT_ACTUATORS:
        if (scePadGetReqState(port, slot) == scePadReqStateFaild) {
            input->phase--;
        }
        if (scePadGetReqState(port, slot) == scePadReqStateComplete) {
            input->phase++;
        }
        break;
    case PHASE_ANALOG_CHECK_PRESSURE:
        if (scePadInfoPressMode(port, slot) == 1) {
            input->phase = PHASE_ANALOG_SET_PRESSURE;
            break;
        }
        input->phase = PHASE_READY;
        break;
    case PHASE_ANALOG_SET_PRESSURE:
        if (scePadEnterPressMode(port, slot) == 1) {
            input->phase++;
        }
        break;
    case PHASE_ANALOG_WAIT_PRESSURE:
        if (scePadGetReqState(port, slot) == scePadReqStateFaild) {
            input->phase--;
        }
        if (scePadGetReqState(port, slot) == scePadReqStateComplete) {
            input->phase = PHASE_READY;
        }
        break;

    default:
        if (state == scePadStateStable || state == scePadStateFindCTP1) {
            int length = scePadRead(port, slot, padData);

            if (length != 0) {
                if (padData[0] == 0) {
                    data = padData;
                    if (input->padId != 0 && padData[1] != input->padId) {
                        input->phase = PHASE_IDENTIFY;
                    }
                    input->padId = data[1];
                }
            }
        }
        break;
    }

    if (data) {
        buttons = 0xffff ^ ((data[2] << 8) | data[3]);
    }

    for (i = 0; i < INP_NUM_BUTTONS; i++) {
        u32 previous = input->buttons[i] >> INP_LEVEL_SHIFT;
        int level = 0;

        if (data && i < NUM_DIGITAL) {
            level = (buttons & (1 << i)) ? DIGITAL_LEVEL : 0;
            if (input->padId >= PAD_ID_PRESSURE && input->padId < PAD_ID_PRESSURE + NUM_PRESSURE_IDS
                && level) {
                int offset = s_buttonOffsets[i];

                if (offset) {
                    level = ((u32)data[offset] << 16) / 255;
                }
            }
        }
        if (data && i >= NUM_DIGITAL
            && (PAD_TYPE(input->padId) == PAD_TYPE_ANALOG || PAD_TYPE(input->padId) == PAD_TYPE_JOYSTICK)) {
            int position = data[s_buttonOffsets[i]];
            int axis = 0;

            if (position > STICK_HIGH) {
                axis = ((position - STICK_HIGH) << 16) / (255 - STICK_HIGH);
            }
            if (position < STICK_LOW) {
                axis = -(((STICK_LOW - position) << 16) / STICK_LOW);
            }
            if (i & 1) {
                level = axis >= 0 ? axis : 0;
            } else {
                level = axis < 0 ? -axis : 0;
            }
        }

        input->buttons[i] = level << INP_LEVEL_SHIFT;
        if (!previous && level) {
            input->buttons[i] |= INP_PRESSED;
        }
        if (previous && !level) {
            input->buttons[i] |= INP_RELEASED;
        }
    }
    return buttons;
}

/* Switches the small motor of a controller on (above 0) or off, and gives the large one its strength, 0 to
   255. The game never uses the large one. */
void Pad_SetVibration(sInput *input, int smallMotor, int largeMotor) {
    input->actuators[0] = smallMotor > 0;
    input->actuators[1] = largeMotor;
    scePadSetActDirect(input->port, input->slot, input->actuators);
}

/* Does nothing: no USB device is read. (prototype name) */
static int init_usbinterface(void) {
    return 0;
}

/* Reads every controller. */
void Pad_Update(u32 usec, u32 bUSBEnabled) {
    sInput **inputs = g_padInputs;
    u32 i = 0;

    while (i < INP_MAX_PADS) {
        u32 buttons = Pad_UpdateInput(inputs[i], usec);

        if (i == 0) {
            gInp_PadData = buttons;
        }
        i++;
    }
}
