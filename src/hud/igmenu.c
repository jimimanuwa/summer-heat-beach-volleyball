// igmenu.c -- the menus of text that the game had before the front end
//
// Names are invented unless noted. The menus of the pause and a few others are still built, but the front end
// has its own.
//
// What plays the videos is in the same unit: in the retail its strings start at a multiple of 16, as only
// those of a unit with the table of a switch do.

#include "alpha.h"
#include "arcade.h"
#include "cameras.h"
#include "common.h"
#include "controls.h"
#include "feck.h"
#include "fnt.h"
#include "game.h"
#include "hud.h"
#include "igmenu.h"
#include "libc.h"
#include "mem.h"
#include "movie.h"
#include "mpegmain.h"
#include "picture.h"
#include "player.h"
#include "prim.h"
#include "profile.h"
#include "rdr.h"
#include "replay.h"
#include "res.h"
#include "sand.h"
#include "sdk/libgraph.h"
#include "setup.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "sway.h"
#include "tour.h"
#include "vbfe.h"

#define MAX_LINES           33              // the title, and the items on the screen

// How many there is room for. IgMenu_AddAction() and the others do not test it. In April the original still
// had two tests in each, whose bodies left no code: they show only in the labels of the prototype.
#define MAX_MENUS           60
#define MAX_ITEMS           250
#define MAX_ACTIONS         60
#define MAX_TARGETS         40
#define MAX_ACTION_MENUS    150
#define MAX_SWITCHES        60
#define MAX_NUMBERS         80
#define MAX_CHOICES         80
#define MAX_DEPTH           20
#define VALUE_OFFSET        8               // in characters, from the end of a text to the next one

#define TEXT_ON             464             // these two are after the last text of the screen
#define TEXT_OFF            465

// The texts and the picture of the screen that the menu takes
#define FIRST_TEXT          29
#define NUM_SCREEN_TEXTS    32
#define PICTURE_CURSOR      7

#define NUM_MENU_OUTFITS    8

#define BUTTONS_DIRECTION   (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT)

typedef struct {
    int isFloat;                            // which one of `value`
    union {
        f32 *f;
        u32 *u;
    } value;
    f32 high;
    f32 low;
    f32 step;
} sIgNumber;

typedef struct {
    u32 *value;                             // is added to the number of the string
    u32  high;
    u32  low;
    u32  step;
} sIgChoice;

static void VB_Menu_setSplashScreen(const char *path, int flg, u8 brigtness);
static void IgMenu_ShowItems(void);
static void IgMenu_ShowSwitch(u8 index);
static void IgMenu_ShowNumber(u8 index);
static void IgMenu_ShowChoice(u8 index);
static void IgMenu_ShowTitle(void);
static void IgMenu_ShowCursor(void);
static sIgItem *IgMenu_GetSelected(sIgMenu *menu);
static void IgMenu_Draw(sIgMenu *menu, u8 alpha, u8 depth);
static void IgMenu_DrawNumber(f32 x, f32 y, u8 alpha, f32 *value, f32 low, f32 high);
static void IgMenu_LoadSubGame(eSubGame subGame);
static void IgMenu_LoadHouse(void);
static void IgMenu_SetPeople(void);
static void IgMenu_SetLine(u16 *to, u16 text, u16 line);

int g_movieToPlay = 0;

// The first five are music videos, and the others those of other games (invented name)
static char *s_movieFiles[] = {
    "pink.pss",
    "kylie2.pss",
    "kylie1.pss",
    "monkey.pss",
    "sum41.pss",
    "kings.pss",
    "vexx.pss",
    "bo2.pss",
    "asb.pss",
    "atv.pss",
    "xgra.pss"
};

u16       g_igLineBuffer[64 * MAX_LINES];
u16      *g_igLines[MAX_LINES];
u16       g_igTextOn[64];
u16       g_igTextOff[64];
u16       g_igLineLengths[MAX_LINES];
sIgMenu  *g_igOpenMenus[MAX_DEPTH];         // from the first one to the one on the screen
sIgMenu   g_igMenus[MAX_MENUS];
sIgItem   g_igItems[MAX_ITEMS];
u16       g_igActions[MAX_ACTIONS];         // the next six are what sIgItem.data points to
sIgMenu  *g_igTargets[MAX_TARGETS];
sIgActionAndMenu g_igActionMenus[MAX_ACTION_MENUS];
sIgSwitch g_igSwitches[MAX_SWITCHES];
sIgNumber g_igNumbers[MAX_NUMBERS];
sIgChoice g_igChoices[MAX_CHOICES];

sIgMenu *gpMainMenu;
sIgMenu *gpPauseMenu;
sIgMenu *gpDebugMenu;                       // never used (prototype name)
sIgMenu *gpSplashScreen;
sIgMenu *gpIntroScreen;
sIgMenu *g_igMenu;                          // the one on the screen
sRdrTexture *g_offTexture;                  // of a controller: these four are all "white.tex"
sRdrTexture *g_onTexture;
sRdrTexture *g_boxTexture;
sRdrTexture *g_barTexture;
u16 g_igMenuDepth;                          // index in g_igOpenMenus
u16 g_numMenus;
u16 g_numItems;
u16 g_numActions;
u16 g_numTargets;
u16 g_numActionMenus;
u16 g_numSwitches;
u16 g_numNumbers;
u16 g_numChoices;

/* If a video was asked for, fades the music out, plays the video with the graphics shut down, and starts the
   music again. */
void Movie_PlayAsked(void) {
    int volume = Profile_GetMusicVolume();

    if (g_movieToPlay == 0) {
        return;
    }
    for (volume -= 2; volume >= 0; volume -= 2) {
        Sound_SetMusicVolume(volume);
        Snd_Update(TRUE);
        sceGsSyncV(0);
    }
    if (g_sound.musicSource != -1) {
        Snd_Stop(g_sound.musicSource);
        Snd_ReleaseSource(g_sound.musicSource, SND_RELEASE_NOW);
        g_sound.musicSource = -1;
        Snd_Update(TRUE);
    }
    if (g_movieToPlay != 0) {
        char path[64];

        Rdr_GifClearVram();
        Rdr_Term();
        sceGsSyncV(0);
        Mem_SetHeap(gMemMainHeap);
        sprintf(path, "cdrom0:\\res\\movies\\ntsc\\%s", s_movieFiles[g_movieToPlay - 1]);
        Mpeg_Play(path, TRUE, 0, gCurrentProfile.screenX, gCurrentProfile.screenY);
        Rdr_ResetGraph(640, 224, SCE_GS_NTSC, 16);
        sceGsSyncV(0);
        Rdr_GifClearVram();
        g_movieToPlay = 0;
    }
    Snd_ResetVols();
    Snd_Update(TRUE);
    Sound_SetMusicVolume(Profile_GetMusicVolume());
    Music_Start();
    Sound_Update(FALSE, g_game.time);
}

/* Drops every menu and item, and loads what the menus draw with. It also gives g_setup its first characters
 * (0 to 3 for the four players) and its three volumes. Of the counts, g_numChoices is not set to 0. */
void IgMenu_Init(void) {
    u16 *string;

    g_numMenus = 0;
    g_numItems = 0;
    g_numActions = 0;
    g_numTargets = 0;
    g_numActionMenus = 0;
    g_numSwitches = 0;
    g_numNumbers = 0;
    g_igMenuDepth = 0;
    string = Text_GetString(TEXT_ON);
    Text_Copy(g_igTextOn, string);
    string = Text_GetString(TEXT_OFF);
    Text_Copy(g_igTextOff, string);
    g_setup.players[0].character = CHARACTER_ABBY;
    g_setup.players[1].character = CHARACTER_JULIANA;
    g_setup.players[2].character = CHARACTER_ROXY;
    g_setup.players[3].character = CHARACTER_TIA;
    g_setup.speechVolume = 50;
    g_setup.effectsVolume = 40;
    g_setup.musicVolume = 20;
    g_offTexture = Res_Load("white.tex", NULL, 0, NULL, "white.tex");
    Rdr_TexConstruct(g_offTexture, 0);
    g_onTexture = Res_Load("white.tex", NULL, 0, NULL, "white.tex");
    Rdr_TexConstruct(g_onTexture, 0);
    g_boxTexture = Res_Load("white.tex", NULL, 0, NULL, "white.tex");
    Rdr_TexConstruct(g_boxTexture, 0);
    g_barTexture = Res_Load("white.tex", NULL, 0, NULL, "white.tex");
    Rdr_TexConstruct(g_barTexture, 0);
}

/* Puts the menu on the screen, with the texts and the picture that it takes. */
void IgMenu_Show(void) {
    if (g_igMenu->hasBox) {
        return;
    }
    if (g_igMenu->path[0] == 0) {
        IgMenu_ShowTitle();
        IgMenu_ShowItems();
        IgMenu_ShowCursor();
    } else if (g_igMenu->path[0] != '-') {
        if (g_igMenu->path[0] == '/') {
            IgMenu_ShowTitle();
            IgMenu_ShowItems();
            IgMenu_ShowCursor();
            VB_Menu_setSplashScreen(g_igMenu->path + 1, 1, 64);
        } else {
            VB_Menu_setSplashScreen(g_igMenu->path, 1, 255);
        }
    }
}

/* Shows nothing behind the menu, through VB_Menu_setSplashScreen(), which is empty. (prototype name) */
void VB_Menu_ClearBackground(void) {
    VB_Menu_setSplashScreen(NULL, 0, 255);
}

/* Empty. It got the name of something to show behind the menu. (prototype name) */
static void VB_Menu_setSplashScreen(const char *path, int flg, u8 brigtness) {
}

/* Puts the items of g_igMenu in the texts of the screen after the title, with the values of the switches and
 * the numbers, and hides the texts that are left. With more than 10 items, those from the tenth on make a
 * second column. */
static void IgMenu_ShowItems(void) {
    sIgItem *item = g_igMenu->items;
    int i;

    for (i = 1; i <= g_igMenu->numItems; i++) {
        IgMenu_SetLine(g_igLines[i - 1] + g_igLineLengths[i - 1] + VALUE_OFFSET, item->text, i);
        g_texts[FIRST_TEXT + i].string = g_igLines[i];
        g_texts[FIRST_TEXT + i].isShown = TRUE;
        if (g_igMenu->numItems > 10 && i >= 10) {
            g_texts[FIRST_TEXT + i].layout.x = (i - 10) * 5.0f + 285.0f;
            g_texts[FIRST_TEXT + i].layout.y = (i - 10) * 20.0f + 100.0f;
        } else {
            g_texts[FIRST_TEXT + i].layout.x = (i - 1) * 5.0f + 85.0f;
            g_texts[FIRST_TEXT + i].layout.y = (i - 1) * 20.0f + 90.0f;
        }
        Text_PlaceByIndex(FIRST_TEXT + i);
        Text_StartMove(FIRST_TEXT + i, MOVE_GROW, 300);
        if (item->isEnabled) {
            g_texts[FIRST_TEXT + i].drawnColor = Color_FromBytes(255, 255, 255, 255);
        } else {
            g_texts[FIRST_TEXT + i].drawnColor = Color_FromBytes(128, 0, 255, 255);
        }
        switch (item->kind) {
            case IG_ITEM_SWITCH:
                IgMenu_ShowSwitch(i - 1);
                break;
            case IG_ITEM_NUMBER:
                IgMenu_ShowNumber(i - 1);
                break;
            case IG_ITEM_CHOICE:
                IgMenu_ShowChoice(i - 1);
                break;
        }
        item++;
    }
    for (; i < NUM_SCREEN_TEXTS; i++) {
        g_texts[FIRST_TEXT + i].isShown = FALSE;
    }
}

/* Writes what the switch says in its line, from the last character of its text on. */
static void IgMenu_ShowSwitch(u8 index) {
    sIgItem *item = &g_igMenu->items[index];

    if (&g_igLines[index + 1][g_igLineLengths[index + 1]]) {
        if (*((sIgSwitch *)item->data)->value) {
            Text_Copy(&g_igLines[index + 1][g_igLineLengths[index + 1]], g_igTextOn);
        } else {
            Text_Copy(&g_igLines[index + 1][g_igLineLengths[index + 1]], g_igTextOff);
        }
    }
}

/* Writes the value of an item in its line, from the last character of its text on, with a '\n' at the end and
 * no 0. Only VALUE_OFFSET characters fit before the text of the next item, and a number with a fraction does
 * not fit in `text` either; no menu has one. */
static void IgMenu_ShowNumber(u8 index) {
    char text[8];
    sIgItem *item = &g_igMenu->items[index];
    u16 *to;
    char *from;

    if (((sIgNumber *)item->data)->isFloat) {
        sprintf(text, "%3f\n", *((sIgNumber *)item->data)->value.f);
    } else {
        sprintf(text, "%3u\n", *((sIgNumber *)item->data)->value.u);
    }
    from = text;
    to = &g_igLines[index + 1][g_igLineLengths[index + 1]];
    do {
        *to++ = *from++;
    } while (*from != 0);
}

/* Looks up the string of the value that an item has now. Only the menus with a box read it: the text of the
 * screen does not change. */
static void IgMenu_ShowChoice(u8 index) {
    sIgItem *item = &g_igMenu->items[index];
    u16 text = item->text + *((sIgChoice *)item->data)->value;

    item->string = Text_GetString(text);
}

/* Puts the title of g_igMenu in the first of its texts of the screen, and makes it grow. The scale of 1.5
 * does not last: MOVE_GROW ends at 1. */
static void IgMenu_ShowTitle(void) {
    IgMenu_SetLine(g_igLineBuffer, g_igMenu->title, 0);
    g_texts[FIRST_TEXT].string = g_igLines[0];
    g_texts[FIRST_TEXT].isShown = TRUE;
    g_texts[FIRST_TEXT].drawnColor = Color_FromBytes(255, 255, 255, 255);
    g_texts[FIRST_TEXT].layout.x = 50.0f;
    g_texts[FIRST_TEXT].layout.y = 50.0f;
    g_texts[FIRST_TEXT].layout.scaleX = 1.5f;
    g_texts[FIRST_TEXT].layout.scaleY = 1.5f;
    Text_StartMove(FIRST_TEXT, MOVE_GROW, 300);
    Text_PlaceByIndex(FIRST_TEXT);
}

/* Puts the cursor to the left of the item that is selected. */
static void IgMenu_ShowCursor(void) {
    sPicture *cursor = &g_pictures[PICTURE_CURSOR];

    cursor->layout.x = g_texts[FIRST_TEXT + 1 + g_igMenu->selected].layout.x;
    cursor->layout.y = g_texts[FIRST_TEXT + 1 + g_igMenu->selected].layout.y;
    cursor->layout.x -= 20.0f;
    Picture_PlaceByIndex(PICTURE_CURSOR);
}

/* Goes to a menu, and shows it: after the ones that are open if it is nested, or as the first one. Does
 * nothing if it is on the screen already. */
static void IgMenu_Open(sIgMenu *menu) {
    if (menu != g_igMenu) {
        g_igMenu = menu;
        IgMenu_Show();
        if (g_igMenu->isNested) {
            g_igMenuDepth++;
        } else {
            g_igMenuDepth = 0;
        }
        if (g_igMenuDepth < MAX_DEPTH) {
            g_igOpenMenus[g_igMenuDepth] = g_igMenu;
        }
    }
}

/* Opens a menu as the first one. */
void IgMenu_OpenFirst(sIgMenu *menu) {
    g_igMenu = menu;
    IgMenu_Show();
    g_igMenuDepth = 0;
    g_igOpenMenus[0] = g_igMenu;
}

/* Is none of the buttons held on any controller, when one was at the last reading? */
static int IgMenu_WasReleased(u16 buttons) {
    if (Controls_WasReleased(&gAllPads, buttons)) {
        return TRUE;
    }
    return FALSE;
}

/* Which of the buttons are held: at once, and then every 16 frames (`delay` is always 15). */
static u16 IgMenu_GetRepeated(u16 buttons) {
    static u32 delay = 15;
    static u32 time = 0;
    static u32 lastHeld;

    if (lastHeld != gAllPads.held) {
        lastHeld = gAllPads.held;
        delay = 15;
    }
    if (gAllPads.held & buttons) {
        time++;
        if (time > delay) {
            time = 0;
            if (delay > 250) {
                delay -= 250;
            }
            return gAllPads.held & buttons;
        } else {
            return 0;
        }
    } else {
        time = 15;
        return 0;
    }
}

/* Reads the controllers of all the players, and all of them together in gAllPads, where the left stick also
 * counts as the buttons of direction. */
static void IgMenu_ReadControls(void) {
    u8 i;

    for (i = 0; i < NUM_CONTROLS; i++) {
        Controls_Read(i, i);
    }
    VB_Inp_ProcessMenu();
}

/* Does what the buttons say. Returns the number of the action to do, or 0. */
static u16 IgMenu_Update(sIgMenu *menu) {
    u32 held;
    sIgItem *item;

    IgMenu_ReadControls();
    if (menu == gAIMenu) {
        StartMenu_CountPads();
    }
    held = IgMenu_GetRepeated(BUTTONS_DIRECTION);
    if (held & BUTTON_DOWN) {
        if (menu->hasSounds & 1) {
            Sound_PlayMenu(SND_MENU_MOVE);
        }
        do {
            if (menu->selected == menu->numItems - 1) {
                menu->selected = 0;
            } else {
                menu->selected++;
            }
            item = &menu->items[menu->selected];
        } while (!item->isEnabled);
    } else if (held & BUTTON_UP) {
        if (menu->hasSounds & 1) {
            Sound_PlayMenu(SND_MENU_MOVE);
        }
        do {
            if (menu->selected == 0) {
                menu->selected = menu->numItems - 1;
            } else {
                menu->selected--;
            }
            item = &menu->items[menu->selected];
        } while (!item->isEnabled);
    }
    if (held & (BUTTON_LEFT | BUTTON_RIGHT)) {
        sIgItem *item = IgMenu_GetSelected(menu);
        sIgNumber *number;
        sIgChoice *choice;

        if (item->isEnabled) {
            switch (item->kind) {
                case IG_ITEM_NUMBER:
                    number = item->data;
                    if (held & BUTTON_LEFT) {
                        if (number->isFloat) {
                            if (*number->value.f > number->low) {
                                *number->value.f -= number->step;
                            }
                        } else if (*number->value.u > (u32)number->low) {
                            *number->value.u -= (u32)number->step;
                        }
                    } else {
                        if (number->isFloat) {
                            if (*number->value.f < number->high) {
                                *number->value.f += number->step;
                            }
                        } else if (*number->value.u < (u32)number->high) {
                            *number->value.u += (u32)number->step;
                        }
                    }
                    IgMenu_ShowNumber(menu->selected);
                    if (menu->hasSounds & 1) {
                        Sound_PlayMenu(SND_MENU_MOVE);
                    }
                    if (item->onChange) {
                        item->onChange();
                    }
                    break;
                case IG_ITEM_CHOICE:
                    choice = item->data;
                    if (held & BUTTON_LEFT) {
                        if (*choice->value > choice->low) {
                            *choice->value -= choice->step;
                        }
                    } else {
                        if (*choice->value < choice->high) {
                            *choice->value += choice->step;
                        }
                    }
                    IgMenu_ShowChoice(menu->selected);
                    if (menu->hasSounds & 1) {
                        Sound_PlayMenu(SND_MENU_MOVE);
                    }
                    if (item->onChange) {
                        item->onChange();
                    }
                    break;
            }
        }
    }
    if (IgMenu_WasReleased(BUTTON_CROSS) || IgMenu_WasReleased(BUTTON_START)) {
        sIgItem *item;

        if (IgMenu_WasReleased(BUTTON_START)) {
            item = menu->startItem;
            if (item == NULL) {
                item = IgMenu_GetSelected(menu);
            }
        } else {
            if (menu->hasSounds & 1) {
                Sound_PlayMenu(SND_MENU_SELECT);
            }
            item = IgMenu_GetSelected(menu);
        }
        if (item != NULL && item->isEnabled) {
            switch (item->kind) {
                case IG_ITEM_ACTION:
                    if (item->onChange) {
                        item->onChange();
                    }
                    return *(u16 *)item->data;
                case IG_ITEM_MENU:
                    IgMenu_Open(*(sIgMenu **)item->data);
                    break;
                case IG_ITEM_ACTION_AND_MENU:
                    IgMenu_Open(((sIgActionAndMenu *)item->data)->menu);
                    return ((sIgActionAndMenu *)item->data)->action;
                case IG_ITEM_SWITCH:
                    *((sIgSwitch *)item->data)->value = !*((sIgSwitch *)item->data)->value;
                    IgMenu_ShowSwitch(menu->selected);
                    break;
                case IG_ITEM_NUMBER:            // only LEFT and RIGHT change it
                    break;
                case IG_ITEM_FUNCTION:
                    (*(void (**)(void))item->data)();
                    break;
            }
        }
        if (item->onChange) {
            item->onChange();
        }
    }
    if (IgMenu_WasReleased(BUTTON_TRIANGLE)) {
        if (menu->hasSounds & 1) {
            Sound_PlayMenu(SND_MENU_BACK);
        }
        return IG_ACTION_BACK;
    }
    return 0;
}

static sIgItem *IgMenu_GetSelected(sIgMenu *menu) {
    sIgItem *items = menu->items;

    return &items[menu->selected];
}

/* Draws the menus that are open, each one less transparent than the one before it, and hides the texts and
 * the cursor of the other way to show them. Nobody calls it. */
void IgMenu_DrawAll(f32 fade) {
    u32 i;
    u8 alpha;

    if (g_igMenuDepth > 5) {
        i = g_igMenuDepth - 5;
        alpha = 95;
    } else {
        i = 0;
        alpha = 255 - g_igMenuDepth * 32;
    }
    for (; i < g_igMenuDepth; i++) {
        IgMenu_Draw(g_igOpenMenus[i], alpha * fade, i);
        alpha += 32;
    }
    IgMenu_Draw(g_igOpenMenus[i], fade * 255.0f, g_igMenuDepth);
    {
        int text;

        for (text = 0; text < NUM_SCREEN_TEXTS; text++) {
            g_texts[FIRST_TEXT + text].isShown = FALSE;
        }
        g_pictures[PICTURE_CURSOR].isShown = FALSE;
    }
}

/* Draws a menu that has a box. */
static void IgMenu_Draw(sIgMenu *menu, u8 alpha, u8 depth) {
    static sPrimQuad quad;
    u16 text[64];
    u16 *string;
    u8 dark = alpha * 0.75f;
    f32 x;
    f32 y;
    u32 color;
    u32 i;

    if (menu->hasBox != TRUE) {
        return;
    }
    if (menu->left != menu->right) {
        quad.vertices[0].pos.x = menu->left;
        quad.vertices[0].pos.y = menu->top;
        quad.vertices[1].pos.x = menu->right;
        quad.vertices[1].pos.y = menu->top;
        quad.vertices[2].pos.x = menu->right;
        quad.vertices[2].pos.y = menu->bottom;
        quad.vertices[3].pos.x = menu->left;
        quad.vertices[3].pos.y = menu->bottom;
    } else {
        quad.vertices[0].pos.x = depth * 20.0f + 100.0f;
        quad.vertices[0].pos.y = depth * 20.0f + 100.0f;
        quad.vertices[1].pos.x = depth * 20.0f + 250.0f;
        quad.vertices[1].pos.y = depth * 20.0f + 100.0f;
        quad.vertices[2].pos.x = depth * 20.0f + 250.0f;
        quad.vertices[2].pos.y = depth * 20.0f + 200.0f;
        quad.vertices[3].pos.x = depth * 20.0f + 100.0f;
        quad.vertices[3].pos.y = depth * 20.0f + 200.0f;
    }
    quad.vertices[0].u = 0.0f;
    quad.vertices[0].v = 0.0f;
    quad.vertices[1].u = 1.0f;
    quad.vertices[1].v = 0.0f;
    quad.vertices[2].u = 1.0f;
    quad.vertices[2].v = 1.0f;
    quad.vertices[3].u = 0.0f;
    quad.vertices[3].v = 1.0f;
    quad.gsState = GS_STATE_BLEND_ON_TOP;
    quad.texture = g_boxTexture;
    quad.vertices[0].color = Color_FromBytes(dark, 0xff, 0xff, 0);
    quad.vertices[0].pos.z = 0.01f;
    quad.vertices[1].color = Color_FromBytes(alpha, 0xff, 0xff, 0);
    quad.vertices[1].pos.z = 0.01f;
    quad.vertices[2].color = Color_FromBytes(alpha, 0xff, 0x80, 0);
    quad.vertices[2].pos.z = 0.01f;
    quad.vertices[3].color = Color_FromBytes(alpha, 0xff, 0x80, 0);
    quad.vertices[3].pos.z = 0.01f;
    Prim_AddSprite(&quad);

    // The title, over its shadow
    Fnt_SetColor(Color_FromBytes(alpha, 0, 0, 0));
    Fnt_SetPos(menu->left + 6.0f, menu->top + 6.0f);
    Fnt_SetScale(1.0f, 1.0f);
    if (menu->string) {
        string = menu->string;
    } else {
        string = menu->string = Text_GetString(menu->title);
    }
    Text_Copy(text, string);
    Fnt_DrawWideLine(text);
    Fnt_SetColor(Color_FromBytes(alpha, 0xff, 0xff, 0xff));
    Fnt_SetPos(menu->left + 4.0f, menu->top + 4.0f);
    Fnt_SetLetterSpacing(1);
    Fnt_DrawWideLine(text);

    x = menu->left + 15.0f;
    y = menu->top + 50.0f;
    for (i = 0; i < menu->numItems; i++) {
        if (menu->items[i].draw) {
            if (i == menu->selected) {
                menu->items[i].draw(x, y, alpha, TRUE);
            } else {
                menu->items[i].draw(x, y, alpha, FALSE);
            }
        } else {
            if (menu->items[i].isEnabled) {
                if (i == menu->selected) {
                    color = Color_FromBytes(alpha, 0xff, 0xff, 0xff);
                } else {
                    color = Color_FromBytes(alpha, 0x40, 0x40, 0x80);
                }
            } else {
                color = Color_FromBytes(dark, 0, 0, 0);
            }
            Fnt_SetColor(color);
            Fnt_SetPos(x, y);
            Fnt_SetScale(0.8f, 0.8f);
            if (menu->items[i].string) {
                string = menu->items[i].string;
            } else {
                string = menu->items[i].string = Text_GetString(menu->items[i].text);
            }
            switch (menu->items[i].kind) {
                case IG_ITEM_SWITCH: {
                    sIgSwitch *option = menu->items[i].data;

                    IgMenu_DrawSwitch(x - 10.0f, y, alpha, *option->value);
                    break;
                }
                case IG_ITEM_NUMBER: {
                    sIgNumber *number = menu->items[i].data;

                    if (number->isFloat) {
                        IgMenu_DrawNumber(x, y, alpha, number->value.f, number->low, number->high);
                    } else {
                        f32 value = *number->value.u;

                        IgMenu_DrawNumber(x, y, alpha, &value, number->low, number->high);
                    }
                    break;
                }
                case IG_ITEM_CHOICE: {
                    sIgChoice *choice = menu->items[i].data;

                    string = Text_GetString(menu->items[i].text + *choice->value);
                    break;
                }
            }
            Text_Copy(text, string);
            Fnt_DrawWideLine(text);
            y += 16.0f;
            if (y >= menu->bottom - 16.0f) {
                x = 250.0f;
                y = menu->top + 50.0f;
            }
        }
    }
}

/* Draws a small square, for a controller or a switch that is on or not. */
void IgMenu_DrawSwitch(f32 x, f32 y, u8 alpha, int isOn) {
    static sPrimQuad quad;

    Quad_SetColor(&quad, Color_FromBytes(alpha, 255, 255, 255));
    quad.gsState = GS_STATE_BLEND_ON_TOP;
    quad.vertices[0].pos.z = 0.01f;
    quad.vertices[0].pos.x = x;
    quad.vertices[0].pos.y = y;
    quad.vertices[0].u = 0.0f;
    quad.vertices[0].v = 0.0f;
    quad.vertices[1].pos.z = 0.01f;
    quad.vertices[1].pos.x = x + 12.0f;
    quad.vertices[1].pos.y = y;
    quad.vertices[1].u = 1.0f;
    quad.vertices[1].v = 0.0f;
    quad.vertices[2].pos.z = 0.01f;
    quad.vertices[2].pos.x = x + 12.0f;
    quad.vertices[2].pos.y = y + 12.0f;
    quad.vertices[2].u = 1.0f;
    quad.vertices[2].v = 1.0f;
    quad.vertices[3].pos.z = 0.01f;
    quad.vertices[3].pos.x = x;
    quad.vertices[3].pos.y = y + 12.0f;
    quad.vertices[3].u = 0.0f;
    quad.vertices[3].v = 1.0f;
    if (isOn) {
        quad.texture = g_onTexture;
    } else {
        quad.texture = g_offTexture;
    }
    Prim_AddSprite(&quad);
}

/* Draws a number as a bar. */
static void IgMenu_DrawNumber(f32 x, f32 y, u8 alpha, f32 *value, f32 low, f32 high) {
    static sPrimQuad quad;
    f32 part = (*value - low) / (high - low);
    f32 width = part * 150.0f;

    Quad_SetColor(&quad, Color_FromBytes(alpha, 255, 255, 255));
    quad.gsState = GS_STATE_BLEND_ON_TOP;
    quad.vertices[0].pos.z = 0.01f;
    quad.vertices[0].pos.x = x;
    quad.vertices[0].pos.y = y;
    quad.vertices[0].u = 0.0f;
    quad.vertices[0].v = 0.0f;
    quad.vertices[1].pos.z = 0.01f;
    quad.vertices[1].pos.x = x + width;
    quad.vertices[1].pos.y = y;
    quad.vertices[1].u = part;
    quad.vertices[1].v = 0.0f;
    quad.vertices[2].pos.z = 0.01f;
    quad.vertices[2].pos.x = x + width;
    quad.vertices[2].pos.y = y + 12.0f;
    quad.vertices[2].u = part;
    quad.vertices[2].v = 1.0f;
    quad.vertices[3].pos.z = 0.01f;
    quad.vertices[3].pos.x = x;
    quad.vertices[3].pos.y = y + 12.0f;
    quad.vertices[3].u = 0.0f;
    quad.vertices[3].v = 1.0f;
    quad.texture = g_barTexture;
    Prim_AddSprite(&quad);
}

/* One frame of the menus, with what their actions do. Nobody calls it. */
void IgMenu_Run(void) {
    u16 action;

    Cameras_Update(g_game.systemTime, 16);
    Cameras_Apply();
    action = IgMenu_Update(g_igMenu);
    switch (action) {
        case IG_ACTION_BACK:
            if (g_igMenu->isNested && g_igMenuDepth) {
                g_igMenuDepth--;
                g_igMenu = g_igOpenMenus[g_igMenuDepth];
            }
            IgMenu_Show();
            break;
        case IG_ACTION_UNPAUSE:
            VB_Hud_RestoreState();
            VB_Game_SetMode(GAME_UNPAUSE);
            break;
        case IG_ACTION_QUIT:
            Hud_DrawBlack();
            // fall through
        case IG_ACTION_FRONT_END:
            VB_Game_SetMode(GAME_FRONT_END);
            break;
        case IG_ACTION_FIRST_LOCATION:
        case IG_ACTION_FIRST_LOCATION + 1:
        case IG_ACTION_FIRST_LOCATION + 2:
            g_setup.location = (u8)(action - IG_ACTION_FIRST_LOCATION);
            break;
        case IG_ACTION_CHARACTER_1 ... IG_ACTION_CHARACTER_1 + NUM_CHARACTERS - 1:
            g_setup.players[0].character = action - IG_ACTION_CHARACTER_1;
            StartMenu_EnableOutfits();
            IgMenu_Show();
            break;
        case IG_ACTION_CHARACTER_2 ... IG_ACTION_CHARACTER_2 + NUM_CHARACTERS - 1:
            g_setup.players[1].character = action - IG_ACTION_CHARACTER_2;
            StartMenu_EnableOutfits();
            IgMenu_Show();
            break;
        case IG_ACTION_CHARACTER_3 ... IG_ACTION_CHARACTER_3 + NUM_CHARACTERS - 1:
            g_setup.players[2].character = action - IG_ACTION_CHARACTER_3;
            StartMenu_EnableOutfits();
            IgMenu_Show();
            break;
        case IG_ACTION_CHARACTER_4 ... IG_ACTION_CHARACTER_4 + NUM_CHARACTERS - 1:
            g_setup.players[3].character = action - IG_ACTION_CHARACTER_4;
            StartMenu_EnableOutfits();
            IgMenu_Show();
            break;
        case IG_ACTION_OUTFIT_1 ... IG_ACTION_OUTFIT_1 + NUM_MENU_OUTFITS - 1:
            g_setup.players[0].outfit = action - IG_ACTION_OUTFIT_1;
            break;
        case IG_ACTION_OUTFIT_2 ... IG_ACTION_OUTFIT_2 + NUM_MENU_OUTFITS - 1:
            g_setup.players[1].outfit = action - IG_ACTION_OUTFIT_2;
            break;
        case IG_ACTION_OUTFIT_3 ... IG_ACTION_OUTFIT_3 + NUM_MENU_OUTFITS - 1:
            g_setup.players[2].outfit = action - IG_ACTION_OUTFIT_3;
            break;
        case IG_ACTION_OUTFIT_4 ... IG_ACTION_OUTFIT_4 + NUM_MENU_OUTFITS - 1:
            g_setup.players[3].outfit = action - IG_ACTION_OUTFIT_4;
            break;
        case IG_ACTION_ARCADE:
            VB_Arcade_Init();
            break;
        case IG_ACTION_NEXT_MATCH:
        case IG_ACTION_NEXT_MATCH_2:
            VB_Arcade_StartMatch();
            break;
        case IG_ACTION_FIRST_CHARACTER:
        case IG_ACTION_FIRST_CHARACTER + 1:
            g_setup.players[0].character = action - IG_ACTION_FIRST_CHARACTER;
            break;
        case IG_ACTION_SECOND_LOCATION:
        case IG_ACTION_SECOND_LOCATION + 1:
            g_setup.location = (u8)(action - IG_ACTION_SECOND_LOCATION);
            break;
        case IG_ACTION_EXHIBITION:
            VB_Menu_ClearBackground();
            g_setup.type = SETUP_EXHIBITION;
            Setup_Start();
            break;
        case IG_ACTION_START:
            Setup_Start();
            break;
        case IG_ACTION_TOUR_START:
            VB_Menu_ClearBackground();
            Tour_StartMatch();
            break;
        case IG_ACTION_TOUR_NEXT:
            Tour_FindNextMatch();
            break;
        case IG_ACTION_FIRST_BEACH:
            g_setup.location = 0;
            VB_Game_SetMode(GAME_MATCH);
            break;
        case IG_ACTION_CONTINUE:
            IgMenu_Hide();
            VB_Game_SetMode(GAME_MATCH);
            VB_Menu_ClearBackground();
            break;
        case IG_ACTION_RESTART:
            if (g_setup.levelArchive != LEVEL_ICE_COURT) {
                g_game.shown |= GAME_SHOWS_SAND;
            } else {
                g_game.shown &= ~GAME_SHOWS_SAND;
            }
            g_game.shown |= GAME_SHOWS_NET;
            Sand_Load();
            g_game.gameMode->init();
            VB_FXInit(1, g_game.time);
            VB_Game_StoreState(&g_snapshot);
            g_switches.freecam_noHud = 2;
            VB_Game_ToggleFreecamNoHud();
            VB_Game_SetMode(GAME_START);
            break;
        case IG_ACTION_LOCATION ... IG_ACTION_LOCATION + 9:
            g_setup.location = action - IG_ACTION_LOCATION;
            break;
        case IG_ACTION_PEOPLE:
            g_switches.AI = (g_switches.AI + 1) % 3;
            IgMenu_SetPeople();
            IgMenu_ShowItems();
            VB_Game_SetMode(GAME_MATCH);
            break;
        case IG_ACTION_NO_PEOPLE:
            g_setup.players[0].isComputer = TRUE;
            g_setup.players[1].isComputer = TRUE;
            g_setup.players[2].isComputer = TRUE;
            g_setup.players[3].isComputer = TRUE;
            break;
        case IG_ACTION_1_PERSON:
            g_setup.players[0].isComputer = FALSE;
            g_setup.players[1].isComputer = TRUE;
            g_setup.players[2].isComputer = TRUE;
            g_setup.players[3].isComputer = TRUE;
            break;
        case IG_ACTION_2_OPPONENTS:
            g_setup.players[0].isComputer = FALSE;
            g_setup.players[1].isComputer = TRUE;
            g_setup.players[2].isComputer = FALSE;
            g_setup.players[3].isComputer = TRUE;
            break;
        case IG_ACTION_2_PARTNERS:
            g_setup.players[0].isComputer = FALSE;
            g_setup.players[1].isComputer = FALSE;
            g_setup.players[2].isComputer = TRUE;
            g_setup.players[3].isComputer = TRUE;
            break;
        case IG_ACTION_3_PEOPLE:
            g_setup.players[0].isComputer = FALSE;
            g_setup.players[1].isComputer = FALSE;
            g_setup.players[2].isComputer = FALSE;
            g_setup.players[3].isComputer = TRUE;
            break;
        case IG_ACTION_4_PEOPLE:
            g_setup.players[0].isComputer = FALSE;
            g_setup.players[1].isComputer = FALSE;
            g_setup.players[2].isComputer = FALSE;
            g_setup.players[3].isComputer = FALSE;
            break;
        case IG_ACTION_TUT_SERVE:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_SERVE);
            break;
        case IG_ACTION_TUT_MOVE:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_MOVE);
            break;
        case IG_ACTION_TUT_PASS:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_PASS);
            break;
        case IG_ACTION_TUT_SET:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_SET);
            break;
        case IG_ACTION_TUT_ATTACK:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_ATTACK);
            break;
        case IG_ACTION_TUT_BLOCK:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_BLOCK);
            break;
        case IG_ACTION_TUT_SPIKE:
            g_setup.type = SETUP_TRAINING;
            IgMenu_LoadSubGame(SUB_GAME_TUT_SPIKE);
            break;
        case IG_ACTION_HOUSE:
            g_setup.type = SETUP_MINI_GAME;
            IgMenu_LoadHouse();
            break;
        case IG_ACTION_BEACH_BOWLS:
            g_setup.type = SETUP_MINI_GAME;
            IgMenu_LoadSubGame(SUB_GAME_BEACH_BOWLS);
            break;
        case IG_ACTION_ICE_COURT:
            g_setup.type = SETUP_MINI_GAME;
            IgMenu_LoadSubGame(SUB_GAME_MATCH);
            break;
        case IG_ACTION_NERD_SMASH:
            g_setup.type = SETUP_MINI_GAME;
            IgMenu_LoadSubGame(SUB_GAME_NERD_SMASH);
            break;
        case IG_ACTION_DIFFICULTY:
            StartMenu_NextDifficulty();
            break;
        case IG_ACTION_CLIP:
            VB_Menu_ClearBackground();
            g_setup.type = SETUP_HIGHLIGHTS;
            if (Clip_LoadFile(g_setup.highlightNumber)) {
                Setup_Start();
            }
            break;
        case IG_ACTION_CAMERA:
            switch (g_setup.camera) {
                case CAMERA_DYNAMIC_2:
                    gCameraMenuItem->text = 671;
                    gCameraMenuItem->string = NULL;
                    break;
                case CAMERA_DYNAMIC_1:
                case CAMERA_DYNAMIC_3:
                    gCameraMenuItem->text = 672;
                    gCameraMenuItem->string = NULL;
                    break;
                case CAMERA_BASELINE:
                    g_setup.camera = CAMERA_DYNAMIC_2;
                    gCameraMenuItem->string = NULL;
                    break;
            }
            Cameras_SelectAfterWipe(g_setup.camera);
            IgMenu_Show();
            break;
    }
    if (VB_Game_GetMode() & (GAME_PAUSE | GAME_FRONT_END | GAME_FLAG_200)) {
        IgMenu_ShowCursor();
    }
}

static void IgMenu_LoadSubGame(eSubGame subGame) {
    VB_Game_SetMode(GAME_SUB_GAME);
    VB_Game_SetSubGame(subGame);
    SubGame_Load();
}

/* Loads the pool party, with nobody in it, and shows it as the beach house (GAME_HOUSE). */
static void IgMenu_LoadHouse(void) {
    g_igMenu = gpPoolParty;
    VB_Menu_ClearBackground();
    VB_Game_SetMode(GAME_HOUSE);
    Rdr_BlockUntilIdle();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    Cameras_ForgetPrevious();
    g_playersToLoad[0] = NULL;
    g_playersToLoad[1] = NULL;
    g_playersToLoad[2] = NULL;
    g_playersToLoad[3] = NULL;
    Snd_StopAll();
    Snd_Update(TRUE);
    Sound_Load(LEVEL_POOL_PARTY, SOUND_LOAD_LEVEL);
    LoadScreen_Set(LOAD_SCREEN_PLAIN);
    VB_Res_LoadFiles(g_levelNames[LEVEL_POOL_PARTY], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad,
                     g_umpireToLoad, NULL, NULL, 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Music_SetChoices(LEVEL_POOL_PARTY);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    Sway_SetTime(g_game.systemTime);
}

/* Which players are people, by the number that IG_ACTION_PEOPLE changes: nobody, the first, the first two or
   all. The snapshot has to say the same. */
static void IgMenu_SetPeople(void) {
    switch (g_switches.AI) {
        case 0:
            g_snapshot.players[0].flags = g_players[0].flags |= PLAYER_COMPUTER;
            g_snapshot.players[1].flags = g_players[1].flags |= PLAYER_COMPUTER;
            g_snapshot.players[2].flags = g_players[2].flags |= PLAYER_COMPUTER;
            g_snapshot.players[3].flags = g_players[3].flags |= PLAYER_COMPUTER;
            g_switches.mi_AI->text = 605;
            g_switches.mi_AI->string = NULL;
            break;
        case 1:
            g_snapshot.players[0].flags = g_players[0].flags &= ~PLAYER_COMPUTER;
            g_snapshot.players[1].flags = g_players[1].flags |= PLAYER_COMPUTER;
            g_snapshot.players[2].flags = g_players[2].flags |= PLAYER_COMPUTER;
            g_snapshot.players[3].flags = g_players[3].flags |= PLAYER_COMPUTER;
            g_switches.mi_AI->text = 606;
            g_switches.mi_AI->string = NULL;
            break;
        case 2:
            g_snapshot.players[0].flags = g_players[0].flags &= ~PLAYER_COMPUTER;
            g_snapshot.players[1].flags = g_players[1].flags &= ~PLAYER_COMPUTER;
            g_snapshot.players[2].flags = g_players[2].flags |= PLAYER_COMPUTER;
            g_snapshot.players[3].flags = g_players[3].flags |= PLAYER_COMPUTER;
            g_switches.mi_AI->text = 604;
            g_switches.mi_AI->string = NULL;
            break;
        case 3:
            g_snapshot.players[0].flags = g_players[0].flags &= ~PLAYER_COMPUTER;
            g_snapshot.players[1].flags = g_players[1].flags &= ~PLAYER_COMPUTER;
            g_snapshot.players[2].flags = g_players[2].flags &= ~PLAYER_COMPUTER;
            g_snapshot.players[3].flags = g_players[3].flags &= ~PLAYER_COMPUTER;
            g_switches.mi_AI->text = 628;
            g_switches.mi_AI->string = NULL;
            break;
    }
    g_snapshot.players[0].padNum = g_players[0].padNum;
    g_snapshot.players[1].padNum = g_players[1].padNum;
    g_snapshot.players[2].padNum = g_players[2].padNum;
    g_snapshot.players[3].padNum = g_players[3].padNum;
}

/* Shows the menu again when a level is loaded. */
void IgMenu_ShowAfterLoading(void) {
    if (Res_IsLoaded("cam_flyby")) {
        IgMenu_Show();
    }
}

/* Hides the texts and the picture of the menu. Their moves are not dropped. */
void IgMenu_Hide(void) {
    int i;

    for (i = 0; i < NUM_SCREEN_TEXTS; i++) {
        g_texts[FIRST_TEXT + i].isShown = FALSE;
    }
    g_pictures[PICTURE_CURSOR].isShown = FALSE;
}

/* Loads a match, and starts it. `pAI` is not used. Nobody calls it. */
void IgMenu_LoadMatch(u8 *characters, int *pAI, u8 level, u8 ball) {
    Rdr_BlockUntilIdle();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    Cameras_ForgetPrevious();
    g_ballsToLoad[0] = g_ballNames[ball];
    g_playersToLoad[0] = g_playerNames[characters[0]];
    g_playersToLoad[1] = g_playerNames[characters[1]];
    g_playersToLoad[2] = g_playerNames[characters[2]];
    g_playersToLoad[3] = g_playerNames[characters[3]];
    g_umpireToLoad = g_umpireNames[0];
    Umpire_SetPresent();
    Snd_StopAll();
    Snd_Update(TRUE);
    Sound_Load(level, SOUND_LOAD_ALL);
    LoadScreen_Set(LOAD_SCREEN_PLAIN);
    VB_Res_LoadFiles(g_levelNames[level], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad, g_umpireToLoad,
                     NULL, NULL, 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    VB_Plyr_Init();
    Music_SetChoices(level);
    Sway_SetTime(g_game.systemTime);
    IgMenu_SetPeople();
    if (g_setup.levelArchive != LEVEL_ICE_COURT) {
        g_game.shown |= GAME_SHOWS_SAND;
    } else {
        g_game.shown &= ~GAME_SHOWS_SAND;
    }
    g_game.shown |= GAME_SHOWS_NET;
    Sand_Load();
    g_game.gameMode->init();
    VB_FXInit(1, g_game.time);
    VB_Game_StoreState(&g_snapshot);
    VB_Game_SetMode(GAME_MATCH);
}

/* Copies a text to `to`, which becomes the line of that number, and keeps its length. */
static void IgMenu_SetLine(u16 *to, u16 text, u16 line) {
    const u16 *string = Text_GetString(text);

    g_igLineLengths[line] = Text_CopyAndCount(to, string);
    g_igLines[line] = to;
}

/* Starts a menu, which keeps up to 7 characters of `path`. What is added next goes to it. */
sIgMenu *IgMenu_Create(u16 title, int isNested, int hasSounds, u16 selected, const char *path) {
    g_igMenus[g_numMenus].title = title;
    g_igMenus[g_numMenus].string = NULL;
    g_igMenus[g_numMenus].numItems = 0;
    g_igMenus[g_numMenus].items = &g_igItems[g_numItems];
    g_igMenus[g_numMenus].startItem = NULL;
    g_igMenus[g_numMenus].isNested = isNested;
    g_igMenus[g_numMenus].hasSounds = hasSounds;
    g_igMenus[g_numMenus].selected = selected;
    g_igMenus[g_numMenus].hasBox = FALSE;
    if (path == NULL) {
        g_igMenus[g_numMenus].path[0] = 0;
    } else {
        strcpy(g_igMenus[g_numMenus].path, path);
    }
    g_numMenus++;
    return &g_igMenus[g_numMenus - 1];
}

/* Has IgMenu_Draw() draw the menu, in a box, in the place of the texts of the screen. */
void IgMenu_SetBox(sIgMenu *menu, u16 top, u16 left, u16 bottom, u16 right) {
    menu->hasBox = TRUE;
    menu->top = top;
    menu->left = left;
    menu->right = right;
    menu->bottom = bottom;
}

/* Adds an item that does an action to the last menu. */
sIgItem *IgMenu_AddAction(u16 text, u16 action, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_ACTION;
    g_igItems[g_numItems].data = &g_igActions[g_numActions];
    g_igActions[g_numActions] = action;
    g_numItems++;
    g_numActions++;
    return &g_igItems[g_numItems - 1];
}

/* Adds an item that goes to another menu. */
sIgItem *IgMenu_AddMenu(u16 text, sIgMenu *menu, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_MENU;
    g_igItems[g_numItems].data = &g_igTargets[g_numTargets];
    g_igTargets[g_numTargets] = menu;
    g_numItems++;
    g_numTargets++;
    return &g_igItems[g_numItems - 1];
}

/* Adds an item that goes to another menu and does an action. */
sIgItem *IgMenu_AddActionAndMenu(u16 text, u16 action, sIgMenu *menu, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_ACTION_AND_MENU;
    g_igItems[g_numItems].data = &g_igActionMenus[g_numActionMenus];
    g_igActionMenus[g_numActionMenus].menu = menu;
    g_igActionMenus[g_numActionMenus].action = action;
    g_numItems++;
    g_numActionMenus++;
    return &g_igItems[g_numItems - 1];
}

/* Adds an item that turns `value` on and off. Nobody calls it. */
sIgItem *IgMenu_AddSwitch(u16 text, int *value, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_SWITCH;
    g_igItems[g_numItems].data = &g_igSwitches[g_numSwitches];
    g_igSwitches[g_numSwitches].value = value;
    g_numItems++;
    g_numSwitches++;
    return &g_igItems[g_numItems - 1];
}

/* Adds an item that changes a number with a fraction. LEFT works above `low` and RIGHT below `high`, but the
   step may go past them. Nobody calls it. */
sIgItem *IgMenu_AddFloat(u16 text, f32 low, f32 high, f32 step, f32 *value, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_NUMBER;
    g_igItems[g_numItems].data = &g_igNumbers[g_numNumbers];
    g_igNumbers[g_numNumbers].isFloat = TRUE;
    g_igNumbers[g_numNumbers].high = high;
    g_igNumbers[g_numNumbers].low = low;
    g_igNumbers[g_numNumbers].step = step;
    g_igNumbers[g_numNumbers].value.f = value;
    g_numItems++;
    g_numNumbers++;
    return &g_igItems[g_numItems - 1];
}

/* Adds an item that changes a whole number. LEFT works above `low` and RIGHT below `high`, but the step may
   go past them. */
sIgItem *IgMenu_AddNumber(u16 text, u32 low, u32 high, u32 step, u32 *value, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_NUMBER;
    g_igItems[g_numItems].data = &g_igNumbers[g_numNumbers];
    g_igNumbers[g_numNumbers].isFloat = FALSE;
    g_igNumbers[g_numNumbers].high = high;
    g_igNumbers[g_numNumbers].low = low;
    g_igNumbers[g_numNumbers].step = step;
    g_igNumbers[g_numNumbers].value.u = value;
    g_numItems++;
    g_numNumbers++;
    return &g_igItems[g_numItems - 1];
}

/* Adds an item that changes a whole number and shows a string for each value: `text` is that of 0. The limits
   and the step go through a float, as if they were those of a sIgNumber. */
sIgItem *IgMenu_AddChoice(u16 text, u32 low, u32 high, u32 step, u32 *value, void (*onChange)(void)) {
    g_igMenus[g_numMenus - 1].numItems++;
    g_igItems[g_numItems].onChange = onChange;
    g_igItems[g_numItems].draw = NULL;
    g_igItems[g_numItems].text = text;
    g_igItems[g_numItems].string = Text_GetString(text);
    g_igItems[g_numItems].isEnabled = TRUE;
    g_igItems[g_numItems].kind = IG_ITEM_CHOICE;
    g_igItems[g_numItems].data = &g_igChoices[g_numChoices];
    g_igChoices[g_numChoices].high = (f32)high;
    g_igChoices[g_numChoices].low = (f32)low;
    g_igChoices[g_numChoices].step = (f32)step;
    g_igChoices[g_numChoices].value = value;
    g_numItems++;
    g_numChoices++;
    return &g_igItems[g_numItems - 1];
}

/* START does what this item does, in the menu that was started last. */
void IgMenu_SetStartItem(sIgItem *item) {
    g_igMenus[g_numMenus - 1].startItem = item;
}

void IgItem_SetDraw(sIgItem *item, void (*draw)(f32 x, f32 y, u8 alpha, int isSelected)) {
    item->draw = draw;
}

/* Hides the item that was added last: only START does it. */
void IgMenu_HideLastItem(void) {
    g_igMenus[g_numMenus - 1].numItems--;
}
