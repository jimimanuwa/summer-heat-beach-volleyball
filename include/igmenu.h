// igmenu.h -- the menus of text that the game had before the front end, and still builds
//
// Names are invented unless noted.

#ifndef IGMENU_H
#define IGMENU_H

#include "common.h"
#include "texture.h"

typedef struct sIgMenu sIgMenu;

// sIgItem.kind
enum {
    IG_ITEM_ACTION,                         // `data` is a u16 *: the number of the action
    IG_ITEM_MENU,                           // a sIgMenu **: the menu to go to
    IG_ITEM_ACTION_AND_MENU,                // a sIgActionAndMenu *
    IG_ITEM_SWITCH,                         // a sIgSwitch *
    IG_ITEM_NUMBER,                         // a sIgNumber *
    IG_ITEM_FUNCTION,                       // a void (**)(void). Only in the menus of the arcade
    IG_ITEM_CHOICE                          // a sIgChoice *
};

typedef struct sIgItem {
    u8    kind;                             // IG_ITEM_...
    u8    unk1;
    u16   text;                             // number of the string
    u16  *string;                           // NULL to look it up again
    int   isEnabled;
    void (*onChange)(void);
    void (*draw)(f32 x, f32 y, u8 alpha, int isSelected);        // in place of the usual way
    void *data;                             // what depends on the kind
} sIgItem;

struct sIgMenu {
    sIgItem *items;
    sIgItem *startItem;                     // what START does
    u16      title;                         // number of the string
    u16     *string;                        // of the title, or NULL until it is looked up
    u8       isNested;                      // it can go back to the menu before it
    u8       selected;
    u8       numItems;
    u8       hasSounds;
    u8       hasBox;                        // IgMenu_Draw() draws it. The others are texts of the screen
    u8       unk15;
    char     path[8];                       // "-" shows nothing, and "/..." the texts
    u16      top;                           // of the box
    u16      left;
    u16      bottom;
    u16      right;
};

typedef struct {
    u16      action;                        // IG_ACTION_...
    sIgMenu *menu;
} sIgActionAndMenu;

typedef struct {
    int     *value;                         // 0 or 1
} sIgSwitch;

// What an item makes the game do: IgMenu_Run() has them all. Where several values follow each other, the
// name is that of the first one.
enum {
    IG_ACTION_NONE = 0,
    IG_ACTION_FRONT_END = 1,
    IG_ACTION_BACK = 2,                     // to the menu before
    IG_ACTION_START = 3,                    // what the set-up says
    IG_ACTION_UNPAUSE = 4,
    IG_ACTION_QUIT = 5,
    IG_ACTION_FIRST_LOCATION = 6,           // the same as IG_ACTION_LOCATION, for three of them
    IG_ACTION_CHARACTER_1 = 14,             // of each player
    IG_ACTION_CHARACTER_2 = 35,
    IG_ACTION_CHARACTER_3 = 56,
    IG_ACTION_CHARACTER_4 = 77,
    IG_ACTION_OUTFIT_1 = 98,
    IG_ACTION_OUTFIT_2 = 106,
    IG_ACTION_OUTFIT_3 = 114,
    IG_ACTION_OUTFIT_4 = 122,
    IG_ACTION_ARCADE = 130,
    IG_ACTION_NEXT_MATCH = 131,             // of the arcade
    IG_ACTION_NEXT_MATCH_2 = 132,           // the same
    IG_ACTION_FIRST_CHARACTER = 133,        // the same as IG_ACTION_CHARACTER_1, for two of them
    IG_ACTION_SECOND_LOCATION = 135,        // and as IG_ACTION_LOCATION
    IG_ACTION_EXHIBITION = 137,
    IG_ACTION_TOUR_START = 139,             // the next match of the tour
    IG_ACTION_TOUR_NEXT = 140,              // looks for whom to meet in it
    IG_ACTION_FIRST_BEACH = 151,            // a match there
    IG_ACTION_CONTINUE = 152,               // from the film of the beach to the match
    IG_ACTION_RESTART = 153,
    IG_ACTION_LOCATION = 154,
    IG_ACTION_PEOPLE = 168,                 // changes who plays, during the match
    IG_ACTION_NO_PEOPLE = 169,
    IG_ACTION_1_PERSON = 170,
    IG_ACTION_2_OPPONENTS = 171,
    IG_ACTION_2_PARTNERS = 172,
    IG_ACTION_3_PEOPLE = 173,
    IG_ACTION_4_PEOPLE = 174,
    IG_ACTION_HOUSE = 175,
    IG_ACTION_TUT_SERVE = 176,
    IG_ACTION_TUT_MOVE = 177,
    IG_ACTION_TUT_PASS = 178,
    IG_ACTION_TUT_SET = 179,
    IG_ACTION_TUT_ATTACK = 180,
    IG_ACTION_TUT_BLOCK = 181,
    IG_ACTION_TUT_SPIKE = 182,
    IG_ACTION_BEACH_BOWLS = 184,
    IG_ACTION_ICE_COURT = 185,
    IG_ACTION_NERD_SMASH = 186,
    IG_ACTION_DIFFICULTY = 187,             // the next one, as the next
    IG_ACTION_CAMERA = 188,
    IG_ACTION_CLIP = 189                    // shows the one that sSetup.highlightNumber says
};

void     IgMenu_Init(void);

// The menu on the screen
void     IgMenu_Show(void);
void     IgMenu_ShowAfterLoading(void);
void     IgMenu_Hide(void);
void     IgMenu_OpenFirst(sIgMenu *menu);
void     VB_Menu_ClearBackground(void);     // calls an empty function

// Building them. Every item goes to the menu that was created last. `text` and `title` are numbers of
// strings.
sIgMenu *IgMenu_Create(u16 title, int isNested, int hasSounds, u16 selected, const char *path);
void     IgMenu_SetBox(sIgMenu *menu, u16 top, u16 left, u16 bottom, u16 right);
sIgItem *IgMenu_AddAction(u16 text, u16 action, void (*onChange)(void));
sIgItem *IgMenu_AddMenu(u16 text, sIgMenu *menu, void (*onChange)(void));           // goes to a menu
sIgItem *IgMenu_AddActionAndMenu(u16 text, u16 action, sIgMenu *menu, void (*onChange)(void));
sIgItem *IgMenu_AddNumber(u16 text, u32 low, u32 high, u32 step, u32 *value, void (*onChange)(void));
sIgItem *IgMenu_AddChoice(u16 text, u32 low, u32 high, u32 step, u32 *value, void (*onChange)(void));
void     IgItem_SetDraw(sIgItem *item, void (*draw)(f32 x, f32 y, u8 alpha, int isSelected));
void     IgMenu_SetStartItem(sIgItem *item);
void     IgMenu_HideLastItem(void);         // only START does it

void     IgMenu_DrawSwitch(f32 x, f32 y, u8 alpha, int isOn);

// pausemenu.c
void     PauseMenu_Create(void);
void     PauseMenu_AllowRestart(int isEnabled);       // may the match be started again?

// startmenu.c
void     StartMenu_SetDefaults(void);
void     VB_Exhibition_Start(void);         // empty, like the next two
void     VB_Exhibition_WinMatch(void);
void     VB_Exhibition_LoseMatch(void);
void     StartMenu_StartMatch(int isRestart);
void     StartMenu_LoadMatch(void);
sIgMenu *StartMenu_Create(void);
void     StartMenu_EnableOutfits(void);
void     StartMenu_NextDifficulty(void);
void     StartMenu_CountPads(void);

extern sIgMenu *gAIMenu;                    // the first menu
extern sIgMenu *gExhibition_menu_PlayAgain; // nothing uses it (prototype name)
extern sIgMenu *gpPoolParty;                // of the beach house: only START
extern sIgMenu *gpMainMenu;                 // what can be played
extern sIgMenu *gpPauseMenu;                // of the pause (prototype name)
extern sIgMenu *gpDebugMenu;                // never used (prototype name)
extern sIgMenu *gpSplashScreen;             // when the machine starts: only START
extern sIgMenu *gpIntroScreen;              // during the film of a beach: only START
extern sIgItem *gCameraMenuItem;            // changes the camera; of pausemenu.c (prototype name)
extern sIgItem *gResumeItem;

#endif
