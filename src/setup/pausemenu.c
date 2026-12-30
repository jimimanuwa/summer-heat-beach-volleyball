// pausemenu.c -- the menus of text of the pause: the sound, and starting again
//
// Names are invented, but for gCameraMenuItem and gResumeItem, which are of the prototype. The switches for
// the developers get their first values here too.

#include "controls.h"
#include "fnt.h"
#include "game.h"
#include "igmenu.h"
#include "inp.h"
#include "picture.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "sound.h"
#include "sway.h"
#include "vibrate.h"

// The numbers of the strings, and the actions of the menus. What they say is not known: the file of text has
// an "X" for each of them.
#define TEXT_VIBRATION      685

#define NO_PAD              0xffffffff

static void PauseMenu_ChangeSpeechVolume(void);
static void PauseMenu_ChangeEffectsVolume(void);
static void PauseMenu_ChangeMusicVolume(void);
static void PauseMenu_ChangeTrack(void);
static void PauseMenu_SwitchVibration(void);
static void PauseMenu_DrawVibration(f32 x, f32 y, u8 alpha, int isSelected);
static void PauseMenu_Restart(void);

sSwitches g_switches;

sIgItem *gCameraMenuItem;
sIgItem *gResumeItem;                       // starts again

/* Builds the menus, and gives the switches for the developers their first values. */
void PauseMenu_Create(void) {
    sIgMenu *soundMenu;
    sIgMenu *restartMenu;

    g_switches.AI = 1;
    g_switches.Replays = TRUE;
    g_switches.showPictures = TRUE;
    g_switches.showCrowd = TRUE;
    g_switches.showMarks = TRUE;
    g_switches.showShapes = TRUE;
    g_switches.showLitShapes = TRUE;
    g_switches.showAnimObjects = TRUE;
    g_switches.unk24 = 1;
    g_switches.showSand = TRUE;
    g_switches.showNet = TRUE;
    g_switches.unk2C = 0;
    g_switches.showPlayers = TRUE;
    g_switches.useFirstSkin = FALSE;
    g_switches.showBalls = TRUE;
    g_switches.showShadows = TRUE;
    g_switches.showSun = TRUE;
    g_switches.showPlayerSpheres = FALSE;
    g_switches.showShapeSpheres = FALSE;
    g_switches.showLitShapeSpheres = FALSE;
    g_switches.showStats = FALSE;
    g_switches.showAllShapes = TRUE;
    g_switches.showWater = TRUE;
    g_switches.isOnCourt = FALSE;
    g_switches.showUmpire = TRUE;
    g_switches.showCloths = TRUE;
    g_switches.showSounds = FALSE;
    g_switches.col2DSphere = FALSE;
    g_switches.showHittable = FALSE;
    g_switches.anm_StartPos = FALSE;
    g_switches.anm_CurPos = FALSE;
    g_switches.anm_BlendPos = FALSE;
    g_switches.anm_IdlePos = FALSE;
    g_switches.anm_ExtSkel = FALSE;
    g_switches.anm_PlyrHitPos = FALSE;
    g_switches.anm_InfoHitPos = FALSE;
    g_switches.showServeAim = FALSE;
    g_switches.showRuns = FALSE;
    g_switches.showHands = FALSE;
    g_switches.anm_info = FALSE;
    g_switches.showFacing = FALSE;
    g_switches.unkC8 = 0;
    g_switches.unkCC = 0;
    g_switches.showStrength = FALSE;
    g_switches.showNetParticles = FALSE;
    g_switches.showPlayerParticles = FALSE;
    g_switches.showClothParticles = FALSE;
    g_switches.isSwaying = TRUE;
    g_switches.showCourt = FALSE;
    soundMenu = IgMenu_Create(686, TRUE, TRUE, 0, NULL);
    IgMenu_SetBox(soundMenu, 150, 120, 320, 280);
    IgMenu_AddNumber(678, 1, 100, 10, &g_setup.speechVolume, PauseMenu_ChangeSpeechVolume);
    IgMenu_AddNumber(679, 1, 100, 10, &g_setup.effectsVolume, PauseMenu_ChangeEffectsVolume);
    IgMenu_AddNumber(680, 1, 100, 10, &g_setup.musicVolume, PauseMenu_ChangeMusicVolume);
    gCameraMenuItem = IgMenu_AddAction(672, IG_ACTION_CAMERA, NULL);
    IgItem_SetDraw(IgMenu_AddAction(TEXT_VIBRATION, IG_ACTION_NONE, PauseMenu_SwitchVibration),
                   PauseMenu_DrawVibration);
    IgMenu_SetStartItem(IgMenu_AddAction(495, IG_ACTION_BACK, NULL));
    IgMenu_HideLastItem();
    restartMenu = IgMenu_Create(681, TRUE, TRUE, 0, NULL);
    IgMenu_SetBox(restartMenu, 150, 70, 280, 540);
    IgMenu_AddAction(682, IG_ACTION_QUIT, NULL);
    IgMenu_AddAction(683, IG_ACTION_BACK, NULL);
    gResumeItem = IgMenu_AddAction(607, IG_ACTION_NONE, PauseMenu_Restart);
    IgMenu_SetStartItem(IgMenu_AddAction(495, IG_ACTION_NONE, NULL));
    IgMenu_HideLastItem();
    gpPauseMenu = IgMenu_Create(602, TRUE, TRUE, 0, NULL);
    IgMenu_SetBox(gpPauseMenu, 50, 50, 200, 450);
    IgMenu_AddChoice(687, 0, 4, 1, &g_sound.track, PauseMenu_ChangeTrack);
    IgMenu_AddMenu(686, soundMenu, NULL);
    IgMenu_AddMenu(526, restartMenu, NULL);
    IgMenu_SetStartItem(IgMenu_AddAction(603, IG_ACTION_UNPAUSE, NULL));
}

static void PauseMenu_ChangeSpeechVolume(void) {
    Sound_SetSpeechVolume(g_setup.speechVolume);
}

static void PauseMenu_ChangeEffectsVolume(void) {
    Sound_SetEffectsVolume(g_setup.effectsVolume);
}

static void PauseMenu_ChangeMusicVolume(void) {
    Sound_SetMusicVolume(g_setup.musicVolume);
}

static void PauseMenu_ChangeTrack(void) {
    Music_Start();
}

/* Whoever presses the button lets his controller vibrate, or not. */
static void PauseMenu_SwitchVibration(void) {
    u32 pad = NO_PAD;
    u32 i;

    for (i = 0; i < INP_MAX_PADS; i++) {
        if (VB_Inp_PressedPad(i, BUTTON_CROSS) > 0) {
            pad = i;
        }
    }
    if (pad != NO_PAD) {
        if (g_padVibrations[pad].isAllowed) {
            g_padVibrations[pad].isAllowed = FALSE;
        } else {
            g_padVibrations[pad].isAllowed = TRUE;
        }
    }
}

/* Draws the item of the vibration, with a picture for each controller. */
static void PauseMenu_DrawVibration(f32 x, f32 y, u8 alpha, int isSelected) {
    u16 text[64];
    u32 numPads = 0;
    f32 step = 150.0f;
    f32 padX = x;
    u32 i;

    for (i = 0; i < INP_MAX_PADS; i++) {
        if (Inp_IsConnected(i)) {
            numPads++;
        }
    }
    if (numPads == 0) {
        return;
    }
    step -= numPads * 20.0f;
    step /= numPads;
    for (i = 0; i < INP_MAX_PADS; i++) {
        if (Inp_IsConnected(i)) {
            IgMenu_DrawSwitch(padX, y + 15.0f, alpha, g_padVibrations[i].isAllowed);
            padX += step;
        }
    }
    if (isSelected) {
        Fnt_SetColor(Color_FromBytes(alpha, 255, 255, 255));
    } else {
        Fnt_SetColor(Color_FromBytes(alpha, 0x40, 0x40, 0x80));
    }
    Fnt_SetPos(x, y);
    Fnt_SetScale(0.8f, 0.8f);
    Text_Copy(text, Text_GetString(TEXT_VIBRATION));
    Fnt_DrawWideLine(text);
}

/* May the match be started again? */
void PauseMenu_AllowRestart(int isEnabled) {
    gResumeItem->isEnabled = isEnabled;
}

/* Starts the match again, with the same rules. */
static void PauseMenu_Restart(void) {
    u8 rules[1 + MAX_SETS];                 // the sets, and the points that win each
    u8 i;

    if (g_game.prevflags & GAME_MATCH) {
        Sway_SetTime(g_game.systemTime);
        if (g_setup.levelArchive != LEVEL_ICE_COURT) {
            g_game.shown |= GAME_SHOWS_SAND;
        } else {
            g_game.shown &= ~GAME_SHOWS_SAND;
        }
        g_game.shown |= GAME_SHOWS_NET;
        Sand_Load();
        rules[0] = g_match.numSets;
        for (i = 0; i < MAX_SETS; i++) {
            rules[i + 1] = g_match.pointsToWin[i];
        }
        g_game.gameMode->init();
        VB_FXInit(1, g_game.time);
        VB_Game_StoreState(&g_snapshot);
        VB_Game_SetMode(GAME_MATCH);
        VB_Res_LoadFE();
        g_match.numSets = rules[0];
        for (i = 0; i < MAX_SETS; i++) {
            g_match.pointsToWin[i] = rules[i + 1];
        }
    }
}
