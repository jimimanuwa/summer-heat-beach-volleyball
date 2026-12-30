// main.c -- the start of the program: the I/O processor, the pictures that are shown while the game loads,
// and the loop of the frames
//
// Every name is invented. The April prototype has the modules, the aids for debugging, main() and
// Controls_ReadPad() in one unit too, vb_Main.c.

#include "common.h"
#include "arcade.h"
#include "camera.h"
#include "cardsys.h"
#include "controls.h"
#include "debug.h"
#include "feck.h"
#include "game.h"
#include "igmenu.h"
#include "inp.h"
#include "libc.h"
#include "mem.h"
#include "movie.h"
#include "pathdraw.h"
#include "picture.h"
#include "prim.h"
#include "random.h"
#include "rdr.h"
#include "replay.h"
#include "res.h"
#include "sdk/libcdvd.h"
#include "sdk/libgraph.h"
#include "sdk/sifdev.h"
#include "sdk/sifrpc.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "stream.h"
#include "texture.h"
#include "timer.h"
#include "vbfe.h"
#include "vec.h"

#define PATH_SIZE           256
#define NUM_MODULES         8
#define FROM_DISC           '+'             // the first character of the name of a module
#define FROM_HOST           '-'

#define SCREEN_WIDTH        640
#define SCREEN_HEIGHT       224
#define SMALL_HEAP_SIZE     0x5ed800
#define NUM_BLANK_FRAMES    10
#define FRAMES_PER_SECOND   60.0f

#define PICTURE_COLOR(alpha)    (((u32)((alpha) * 128.0f) << 24) + 0x808080)
#define LEGAL_FADE_FRAMES   30
#define LOGO_FADE_FRAMES    20
#define LOGO_SECONDS        3.0f

#define LINES_PER_FRAME     262.5f
#define TIME_BAR_DEPTH      0.01f

// One of the pictures, with its top left corner at (64, y)
#define PICTURE(y, height) { {                                                  \
    { { 64.0f, y, 1.0f }, 0x80808080, 0.0f, 0.0f },                             \
    { { 576.0f, y, 1.0f }, 0x80808080, 1.0f, 0.0f },                            \
    { { 576.0f, y + height, 1.0f }, 0x80808080, 1.0f, 1.0f },                   \
    { { 64.0f, y + height, 1.0f }, 0x80808080, 0.0f, 1.0f }                     \
}, NULL, PRIM_STATE_TRANSPARENT }

// The modules of the I/O processor, in the order that they are loaded
static const char *s_modules[NUM_MODULES] = {
    "+SIO2MAN", "+MTAPMAN", "+PADMAN", "+LIBSD", "+SDRDRV", "+MCMAN", "+MCSERV", "+PS2VB"
};

static sPrimQuad s_legalPicture = PICTURE(-32.0f, 512.0f);
static sPrimQuad s_publisherPicture = PICTURE(96.0f, 256.0f);
static sPrimQuad s_studioPicture = PICTURE(-32.0f, 512.0f);

// load.c loads them
sRdrTexture *gpWhiteTexture;
sRdrTexture *gpAlphaTexture;

sCamera g_startCamera;                     // the one in use until the game has its own

/* Starts the I/O processor again, with the modules of the disc. */
void Main_ResetIop(void) {
    sceSifInitRpc(0);
    sceCdInit(SCECdINIT);
    sceCdMmode(SCECdDVD);
    while (!sceSifRebootIop("cdrom0:\\IOPRP243.IMG;1")) {
        continue;
    }
    while (!sceSifSyncIop()) {
        continue;
    }
}

/* Loads the modules of the I/O processor. Returns FALSE if one of them failed. */
int Main_LoadModules(void) {
    char path[PATH_SIZE];
    u32 i;

    sceSifInitRpc(0);
    sceCdInit(SCECdINIT);
    sceCdMmode(SCECdDVD);
    sceFsReset();
    for (i = 0; i < NUM_MODULES; i++) {
        const char *name = s_modules[i];

        path[0] = '\0';
        if (*name == FROM_DISC) {
            strcpy(path, "cdrom0:\\");
            name++;
        } else if (*name == FROM_HOST) {
            strcpy(path, "host0:/code/ps2/PS2VB/");
            name++;
        }
        strcat(path, name);
        strcat(path, ".IRX");
        strcat(path, ";1");
        if (sceSifLoadModule(path, 0, NULL) < 0) {
            printf("loading %s.irx failed\n", name);
            return FALSE;
        }
    }
    sceCdDiskReady(0);
    return TRUE;
}

/* Says which assertion failed, and stops in the debugger. Nothing calls it. */
int Debug_AssertFired(const char *file, int line) {
    printf("Assert fired in %s, line %d\n", file, line);
    DEBUG_BREAK();
    return TRUE;
}

/* Prints a message. Nothing calls it. */
void Debug_Print(const char *format, ...) {
    char text[256];

    // sic: the arguments are not next to the format, which the compiler passes in a register
    vsprintf(text, format, (va_list)(&format + 1));
    printf(text);
}

/*
 * Draws a bar as high as the part of a frame that `numLines` horizontal blanks are. Each frame that they fill
 * changes its colour: red, green and blue. Nothing calls it.
 */
static void Debug_DrawTimeBar(f32 x, f32 y, int numLines, u32 color) {
    f32 percent;
    f32 width;
    f32 height;
    sPrimQuad quad;

    percent = numLines * (100.0f / LINES_PER_FRAME);
    color = 0xff0000;               // sic: not the one that it gets
    while (percent > 100.0f) {
        percent -= 100.0f;
        color >>= 8;
    }
    width = 4.0f;
    height = g_rdr.drawHt * percent * 0.01f;

    quad.gsState = GS_STATE_OPAQUE; // sic: the copy writes over these two
    quad.texture = gpWhiteTexture;
    quad = gPrimBufSpriteIdentity;
    quad.texture = gpWhiteTexture;
    color = Color_FromBytes(255, color >> 16, color >> 8, color);
    quad.vertices[0].color = color;
    quad.vertices[1].color = color;
    quad.vertices[2].color = color;
    quad.vertices[3].color = color;
    quad.vertices[0].u = 0.0f;
    quad.vertices[0].v = 0.0f;
    quad.vertices[1].u = 1.0f;
    quad.vertices[1].v = 0.0f;
    quad.vertices[2].u = 1.0f;
    quad.vertices[2].v = 1.0f;
    quad.vertices[3].u = 0.0f;
    quad.vertices[3].v = 1.0f;
    quad.vertices[0].pos.x = x;
    quad.vertices[0].pos.y = y;
    quad.vertices[1].pos.x = x + width;
    quad.vertices[1].pos.y = y;
    quad.vertices[2].pos.x = x + width;
    quad.vertices[2].pos.y = y + height;
    quad.vertices[3].pos.x = x;
    quad.vertices[3].pos.y = y + height;
    quad.vertices[0].pos.z = TIME_BAR_DEPTH;
    quad.vertices[1].pos.z = TIME_BAR_DEPTH;
    quad.vertices[2].pos.z = TIME_BAR_DEPTH;
    quad.vertices[3].pos.z = TIME_BAR_DEPTH;
    Prim_AddSprite(&quad);
}

/* The picture of the trademarks, and the camera. */
void Main_InitLegalPicture(void) {
    s_legalPicture.texture = (sRdrTexture *)&g_legalTexture;
    Rdr_TexConstruct((sRdrTexture *)&g_legalTexture, 0);
    Camera_Init(&g_startCamera);
    Camera_Use(&g_startCamera);
}

/* The logo of the publisher. */
void Main_InitPublisherPicture(void) {
    s_publisherPicture.texture = (sRdrTexture *)&g_publisherTexture;
    Rdr_TexConstruct((sRdrTexture *)&g_publisherTexture, 0);
}

/* The logo of the studio. */
void Main_InitStudioPicture(void) {
    s_studioPicture.texture = (sRdrTexture *)&g_studioTexture;
    Rdr_TexConstruct((sRdrTexture *)&g_studioTexture, 0);
}

/* Shows one picture less and less, and another one more and more. Either may be NULL. */
void Main_CrossFade(sPrimQuad *in, sPrimQuad *out, int numFrames) {
    int start = g_rdr.frame;
    int elapsed;
    f32 alpha;
    int i;

    do {
        elapsed = g_rdr.frame - start;
        alpha = 1.0f - (f32)elapsed / (f32)numFrames;
        Rdr_BeginFrame();
        if (out != NULL) {
            for (i = 0; i < 4; i++) {
                out->vertices[i].color = PICTURE_COLOR(alpha);
            }
            Prim_AddSprite(out);
        }
        if (in != NULL) {
            alpha = 1.0f - alpha;
            for (i = 0; i < 4; i++) {
                in->vertices[i].color = PICTURE_COLOR(alpha);
            }
            Prim_AddSprite(in);
        }
        Rdr_EndFrame(0);
    } while (elapsed <= numFrames);
}

/* Shows a picture for some time, or until somebody presses START. */
void Main_ShowPicture(sPrimQuad *picture, f32 seconds) {
    int numFrames = seconds * FRAMES_PER_SECOND;
    u32 i;
    u32 pad;

    Controls_SetCameraPads(ALL_PADS);
    for (i = 0; i < numFrames; i++) {
        Rdr_BeginFrame();
        Inp_Update();
        Prim_AddSprite(picture);
        Rdr_EndFrame(0);
        for (pad = 0; pad < INP_MAX_PADS; pad++) {
            if (Inp_IsDown(pad, INP_START)) {
                return;
            }
        }
    }
}

/* Starts everything, shows the pictures while the game loads, and runs the frames. */
int main(void) {
    u32 startLines;
    u32 time;
    f32 quotient;
    u32 i;

    Mem_Init(SMALL_HEAP_SIZE, 0);
    Main_ResetIop();
    Timer_Init(SCE_GS_NTSC);
    Rdr_Init(SCREEN_WIDTH, SCREEN_HEIGHT, SCE_GS_NTSC, 1, 16);
    sceGsSyncV(0);
    Rdr_GifClearVram();
    Main_InitLegalPicture();
    Main_InitPublisherPicture();
    Main_InitStudioPicture();
    for (i = 0; i < NUM_BLANK_FRAMES; i++) {
        Rdr_BeginFrame();
        Rdr_EndFrame(0);
    }
    Main_CrossFade(&s_legalPicture, NULL, LEGAL_FADE_FRAMES);

    Main_LoadModules();
    Res_Init(NULL);
    Res_SetPath("\\res\\");
    Inp_Init();
    StreamInit(8, 4, STREAM_CD, 0x60000);
    StreamCreateStream(0, 0, 0x10000, STREAM_FILE);
    Snd_Init();
    Snd_SetRoot("\\sounds\\ps2\\");
    Snd_SetBankPrefix("BVB");
    Snd_SetBaseStreamNum(1);
    Snd_Update(TRUE);
    PathDraw_Init();
    VB_Res_LoadMisc();
    Vec_Init();
    Flare_Init();
    Random_SetMatchSeed(0);
    Inp_Update();
    Replay_Init();
    Sound_Init();
    Controls_Init();

    Main_CrossFade(&s_studioPicture, &s_legalPicture, LOGO_FADE_FRAMES);
    Main_ShowPicture(&s_studioPicture, LOGO_SECONDS);
    Main_CrossFade(&s_publisherPicture, &s_studioPicture, LOGO_FADE_FRAMES);
    Main_ShowPicture(&s_publisherPicture, LOGO_SECONDS);
    Main_CrossFade(NULL, &s_publisherPicture, LOGO_FADE_FRAMES);

    VB_Game_Init();
    IgMenu_Init();
    VB_Arcade_Init();
    PauseMenu_Create();
    Setup_CreateMenus();
    Feck_Init();
    Rdr_SetClearColor(0, 0, 0, 255);
    while (!sceGsSyncV(0)) {
        continue;
    }
    Timer_Update();
    VB_Game_UpdateTimer();
    VB_Game_SetMode(GAME_START);
    VB_Game_StoreState(&g_snapshot);
    g_cardSys.booted = TRUE;

    while (TRUE) {
        // MATCH-PENDING: something is divided by 3000 at the end of the frame, and nothing uses the result:
        // only the check for a division by zero is left. What was divided is a guess. Measured on a copy of
        // the prototype's main (the same loop), with its bytes, line notes, blocks and label numbers:
        // - Timer_GetTime() is first: its lines in timer.h (80-81) load gTimer.time in VB_Game_UpdateTimer.
        //   There is no inline but it and Timer_Update(), so no second call took the time the frame lasted;
        // - numLines is read after it, not through an inline, and a result that is thrown away uses it. No
        //   other member of the clock gives these bytes;
        // - the locals are declared at the top of main, for the loop has no block of its own;
        // - the code that is gone took two labels and no more: a u32 turned into f32, a `||`, a `?:` or an
        //   if with an else, and the lines are in it. The arms of the if store something: `if (x) ; else ;`,
        //   as a switched-off ASSERT, does not match. It had no string, so no call that prints is hidden.
        // The form below gives all of that, but it is not the only one. The time, the time since the start of
        // the frame, g_game.time and g_timer.numLines can be what is divided too (by `/` or `%`), if the
        // lines of the frame are in another value that is not used. The June demo has the same code in
        // another loop, and takes the same forms. Against the lines: every other 3000 that has to do with
        // time is in milliseconds, and here Timer_GetTime() is called for nothing.
        // guess: the first half of a meter of the frame. Alias, whose clock is almost the same, also keeps
        // the lines and the time at the start of a frame, and has the bar of Debug_DrawTimeBar(). Nothing
        // calls that one here, and nothing reads g_rdr.drawTime, which is measured in the same way.
        Timer_Update();
        time = Timer_GetTime();
        startLines = g_timer.numLines;
        Rdr_BeginFrame();
        Inp_Update();
        VB_Game_MainGameLoop();
        Res_Update();
        Sound_Update(FALSE, g_game.time);
        Timer_Update();
        quotient = (g_timer.numLines - startLines) / 3000;
        Rdr_EndFrame(g_game.time);
        Movie_PlayAsked();
    }
}

/* Reads a controller into one record of an array. */
void Controls_ReadPad(sFrameInput *input, s8 index, s8 pad) {
    sControls *control = &input->pad[index];

    control->lastHeld = control->held;
    control->held = 0;
    control->analogButtons[AXIS_LEFT_X] = Inp_GetValue(pad, INP_LEFT_STICK_RIGHT) + STICK_CENTER_BYTE;
    control->analogButtons[AXIS_LEFT_Y] = Inp_GetValue(pad, INP_LEFT_STICK_UP) + STICK_CENTER_BYTE;
    control->analogButtons[AXIS_RIGHT_X] = Inp_GetValue(pad, INP_RIGHT_STICK_RIGHT) + STICK_CENTER_BYTE;
    control->analogButtons[AXIS_RIGHT_Y] = Inp_GetValue(pad, INP_RIGHT_STICK_UP) + STICK_CENTER_BYTE;
    control->analogButtons[AXIS_L2] = Inp_GetValue(pad, INP_L2);
    control->analogButtons[AXIS_R2] = Inp_GetValue(pad, INP_R2);
    if (Inp_IsDown(pad, INP_UP)) {
        control->held |= BUTTON_UP;
    }
    if (Inp_IsDown(pad, INP_DOWN)) {
        control->held |= BUTTON_DOWN;
    }
    if (Inp_IsDown(pad, INP_LEFT)) {
        control->held |= BUTTON_LEFT;
    }
    if (Inp_IsDown(pad, INP_RIGHT)) {
        control->held |= BUTTON_RIGHT;
    }
    if (Inp_IsDown(pad, INP_L1)) {
        control->held |= BUTTON_L1;
    }
    if (Inp_IsDown(pad, INP_R1)) {
        control->held |= BUTTON_R1;
    }
    if (Inp_IsDown(pad, INP_R3) || Inp_IsDown(pad, INP_L3)) {
        control->held |= BUTTON_STICKS;
    }
    if (Inp_IsDown(pad, INP_CROSS)) {
        control->held |= BUTTON_CROSS;
    }
    if (Inp_IsDown(pad, INP_CIRCLE)) {
        control->held |= BUTTON_CIRCLE;
    }
    if (Inp_IsDown(pad, INP_SQUARE)) {
        control->held |= BUTTON_SQUARE;
    }
    if (Inp_IsDown(pad, INP_TRIANGLE)) {
        control->held |= BUTTON_TRIANGLE;
    }
    if (Inp_IsDown(pad, INP_START)) {
        control->held |= BUTTON_START;
    }
    if (Inp_IsDown(pad, INP_SELECT)) {
        control->held |= BUTTON_SELECT;
    }
}
