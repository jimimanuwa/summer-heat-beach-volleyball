// mcmenu.c -- the window of the memory card, over the other menus
//
// Every name is invented, after the tags "McSprite Pool" and "McText Pool". cardsys.c does the work; this
// unit shows its messages. The window is made of the sprites and texts of the two tables below.

#include "mcmenu.h"
#include "cardslot.h"
#include "cardsys.h"
#include "fefuncs.h"
#include "feck.h"
#include "libc.h"
#include "mem.h"
#include "menu.h"
#include "minigame.h"
#include "res.h"

#define TEXT_CARD_MESSAGES  1399            // of the dictionary: eCardSysText is added to it
#define TEXT_CHOOSE_FILE    1432
#define MAX_MC_SPRITES      20
#define MAX_MC_TEXTS        10
#define NUM_SPRITES         9               // of the window
#define NUM_TEXTS           3
#define NONE                (-1)
#define PART_FLAGS          (OBJECT_SPRITE | OBJECT_RELATIVE | OBJECT_VISIBLE)

enum {
    TEXT_TRIANGLE,
    TEXT_CROSS
};

typedef struct {
    s16    x;
    s16    y;
    s16    z;
    s16    width;
    s16    height;
    s16    shadow;
    u16    flags;
    u16    texture;
    u32    rgba;
    void (*update)(sObject *object);
} sMcSpriteDef;

typedef struct {
    s16    x;
    s16    y;
    s16    z;
    u16    flags;
    u32    rgba;
    u16    button;                          // of McMenu_UpdateButtonText()
    u16    style;
    void (*update)(sObject *object);
} sMcTextDef;

static sFeckSprite *McMenu_Open(void);
static void McMenu_UpdatePanel(sObject *object);
static void McMenu_UpdateSprite(sObject *object);
static void McMenu_UpdateCross(sObject *object);
static void McMenu_UpdateTriangle(sObject *object);
static void McMenu_UpdateMessage(sObject *object);
static void McMenu_UpdateButtonText(sObject *object);

static void *textures[4] = { NULL };        // the default one, the memory card, cross and triangle

static sFeckTextStyle styles[NUM_TEXTS] = {
    { 480.0f, 175.0f, 0, 17, { 0, 0, 0 }, 55, 70, 2, 2, 1, 0 },
    { 590.0f, 198.0f, 0, 2, { 0, 0, 0 }, 45, 60, 2, 1, 1, 0 },
    { 540.0f, 198.0f, 0, 34, { 0, 0, 0 }, 45, 60, 2, 1, 1, 0 }
};

static sMcTextDef textDefs[NUM_TEXTS] = {
    { 80, 10, -1, OBJECT_TEXT | OBJECT_RELATIVE, 0x7F7F7F7F, 0, 0, McMenu_UpdateMessage },
    { 90, 10, 0, OBJECT_TEXT | OBJECT_RELATIVE, 0x7F7F7F7F, TEXT_TRIANGLE, 1, McMenu_UpdateButtonText },
    { 10, 10, 0, OBJECT_TEXT | OBJECT_RELATIVE, 0x7F7F7F7F, TEXT_CROSS, 2, McMenu_UpdateButtonText }
};

// The first one is the panel, and the parent of the others
static sMcSpriteDef spriteDefs[NUM_SPRITES] = {
    { 0, 114, 1, 640, 220, 12, OBJECT_SPRITE | OBJECT_VISIBLE, 0, 0x4C490149, McMenu_UpdatePanel },
    { 0, 0, 2, 640, 448, 0, OBJECT_SPRITE | OBJECT_VISIBLE, 0, 0x50000000, McMenu_UpdateSprite },
    { 0, 0, 0, 640, 2, 0, PART_FLAGS, 0, 0x7F7F7F7F, McMenu_UpdateSprite },
    { 0, 218, 0, 640, 2, 0, PART_FLAGS, 0, 0x7F7F7F7F, McMenu_UpdateSprite },
    { -20, 2, 0, 2, 216, 0, PART_FLAGS, 0, 0x7F7F7F7F, McMenu_UpdateSprite },
    { 642, 2, 0, 2, 216, 0, PART_FLAGS, 0, 0x7F7F7F7F, McMenu_UpdateSprite },
    { 270, 50, 0, 100, 200, 12, PART_FLAGS, 1, 0x187F7F7F, McMenu_UpdateSprite },
    { 64, 196, 0, 16, 16, 2, PART_FLAGS, 3, 0x7F7F7F7F, McMenu_UpdateTriangle },
    { 560, 196, 0, 16, 16, 2, PART_FLAGS, 2, 0x7F7F7F7F, McMenu_UpdateCross }
};

sPoolNode    g_mcMenuObjects;
sSavedGame   g_mcMenuGame;
sSavedConfig g_mcMenuConfig;
sPool        g_mcMenuSpritePool;
sPool        g_mcMenuTextPool;
u8           g_mcMenuMessage[512];

// Called when the menu is done, with the layer and with whether it went well
void (*g_mcMenuOnDone)();
sFeckLayer *g_mcMenuDoneLayer;
int g_mcMenuButtonTexts[2];                 // strings of the dictionary, or NONE

/* Creates the pools of the window and loads its textures, those only the first time: nothing clears their
   pointers, not even VB_Res_UnLoadFiles(), which empties the main heap that they are in. It also lets every
   controller work the menus, and leaves the main heap in use. */
void McMenu_Init(void) {
    g_menuPadMask = 0xFF;
    Mem_SetHeap(gMemMainHeap);
    Pool_Init(&g_mcMenuSpritePool, sizeof(sFeckSprite), MAX_MC_SPRITES, "McSprite Pool");
    Pool_Init(&g_mcMenuTextPool, sizeof(sFeckText), MAX_MC_TEXTS, "McText Pool");
    if (!textures[0]) {
        textures[0] = gpWhiteTexture;
    }
    if (!textures[1]) {
        textures[1] = Res_Load("MemCard_tr.tex", NULL, 0, NULL, "MemCard.tex");
        Rdr_TexConstruct(textures[1], 0);
    }
    if (!textures[2]) {
        textures[2] = Res_Load("Button_X_tr.tex", NULL, 0, NULL, "Button_X.tex");
        Rdr_TexConstruct(textures[2], 0);
    }
    if (!textures[3]) {
        textures[3] = Res_Load("Button_Tri_tr.tex", NULL, 0, NULL, "Button_Tri.tex");
        Rdr_TexConstruct(textures[3], 0);
    }
}

void McMenu_Term(void) {
    Pool_Term(&g_mcMenuTextPool);
    Pool_Term(&g_mcMenuSpritePool);
}

/* Opens the window and starts to load the saved games, which CardSlot_GetGame() gives afterwards. At the end
   `done` is called with `layer` and with whether it went well, but not if `layer` is NULL. */
void McMenu_Load(void (*done)(), sFeckLayer *layer) {
    if (McMenu_Open()) {
        g_mcMenuOnDone = done;
        g_mcMenuDoneLayer = layer;
        CardSys_Start(CARDSYS_OP_LOAD, &g_mcMenuGame, &g_mcMenuConfig);
    }
}

/* Opens the window and starts to look for a saved file, or for room for one. At the end `done` is called with
   `layer` and with whether there is either (a card that is not formatted passes too), but not if `layer` is
   NULL. g_cardSys.fileExists tells whether there is a file. */
void McMenu_FindFile(void (*done)(), sFeckLayer *layer) {
    if (McMenu_Open()) {
        g_mcMenuOnDone = done;
        g_mcMenuDoneLayer = layer;
        CardSys_Start(CARDSYS_OP_FIND_FILE, &g_mcMenuGame, &g_mcMenuConfig);
    }
}

/* Opens the window and starts to save a copy of `data` under a name. An autosave is the same with other
   messages. Nobody is told whether it went well, and `size` is not checked against the room in sSavedGame. */
void McMenu_Save(const char *name, const void *data, u32 size, int isAutosave) {
    if (McMenu_Open()) {
        g_mcMenuOnDone = NULL;
        g_mcMenuDoneLayer = NULL;
        strcpy(g_mcMenuGame.name, name);
        memcpy(g_mcMenuGame.data, data, size);
        if (isAutosave) {
            CardSys_Start(CARDSYS_OP_AUTOSAVE, &g_mcMenuGame, &g_mcMenuConfig);
        } else {
            CardSys_Start(CARDSYS_OP_SAVE, &g_mcMenuGame, &g_mcMenuConfig);
        }
    }
}

/* Opens the window and formats the card, without asking first. At the end it would call the `done` of the
   last McMenu_Load() or McMenu_FindFile(), if no McMenu_Save() came after it. Nothing calls it. */
void McMenu_Format(void) {
    if (McMenu_Open()) {
        CardSys_Start(CARDSYS_OP_FORMAT, NULL, NULL);
    }
}

/* Makes the operation go on, and gets what the window says. */
static void McMenu_UpdatePanel(sObject *object) {
    sFeckSprite *panel = (sFeckSprite *)object;
    char **strings;
    char *string;
    int outcome;
    int text;
    u32 i;

    g_mcMenuMessage[0] = '\0';
    g_mcMenuButtonTexts[TEXT_TRIANGLE] = NONE;
    g_mcMenuButtonTexts[TEXT_CROSS] = NONE;

    outcome = CardSys_Update();
    if (outcome) {
        if (g_mcMenuDoneLayer) {
            g_mcMenuOnDone(g_mcMenuDoneLayer, outcome == CARDSYS_SUCCEEDED);
        }
        panel->item.object.life = 0;
        return;
    }

    strings = g_feckDictionary->strings;
    text = CardSys_GetMessage();
    if (text) {
        text += TEXT_CARD_MESSAGES;
        string = strings[text - g_feckDictionary->firstString];
    } else {
        string = " ";
    }
    if (g_cardSys.state == CARDSYS_IDLE && g_cardSys.previous == CARDSYS_IDLE) {
        sprintf(g_mcMenuMessage, "\nCardSys Debug Controls\n"
                                 "----------------------\n"
                                 "X        : SAVE\n"
                                 "Square   : LOAD\n"
                                 "Circle   : FORMAT\n"
                                 "Tri      : SAVE EXISTS\n"
                                 "R1       : UNFORMAT (dev use only)\n"
                                 "R2       : CORRUPT SAVE (dev use only)\n"
                                 "L1       : DELETE (dev use only)\n");
    } else if (g_cardSys.state == CARDSYS_CHOOSE_FILE) {
        strcpy(g_mcMenuMessage, FE_GetString(TEXT_CHOOSE_FILE));
        strcat(g_mcMenuMessage, "\n\n\n");
        for (i = 0; i < g_cardSlot.numGames; i++) {
            sSavedGame *game = CardSlot_GetGame(0, i, 0);

            if (i == g_cardSys.slot) {
                strcat(g_mcMenuMessage, "-+     ");
            }
            if (game->id) {
                strcat(g_mcMenuMessage, game->name);
            } else {
                strcat(g_mcMenuMessage, "(No Name)");
            }
            if (i == g_cardSys.slot) {
                strcat(g_mcMenuMessage, "     +-");
            }
            strcat(g_mcMenuMessage, "\n");
        }
    } else {
        strcpy(g_mcMenuMessage, string);
    }

    text = CardSys_GetTriangleText();
    if (text) {
        text += TEXT_CARD_MESSAGES;
        g_mcMenuButtonTexts[TEXT_TRIANGLE] = text - g_feckDictionary->firstString;
    }
    text = CardSys_GetCrossText();
    if (text) {
        text += TEXT_CARD_MESSAGES;
        g_mcMenuButtonTexts[TEXT_CROSS] = text - g_feckDictionary->firstString;
    }
}

/* Opens the window. Returns NULL if it could not. */
static sFeckSprite *McMenu_Open(void) {
    sFeckSprite *panel = Object_Create(&g_mcMenuSpritePool, &g_mcMenuObjects);

    if (panel) {
        sFeckSprite *sprite = panel;
        int i = 0;

        do {
            sPrimQuad *quad = &sprite->quad;
            u32 rgba;

            *quad = gPrimBufSpriteIdentity;
            rgba = spriteDefs[i].rgba;
            sprite->item.object.x = spriteDefs[i].x;
            sprite->item.object.y = spriteDefs[i].y;
            sprite->item.object.z = spriteDefs[i].z;
            sprite->item.width = spriteDefs[i].width;
            sprite->item.height = spriteDefs[i].height;
            sprite->shadow = spriteDefs[i].shadow;
            sprite->item.object.update = spriteDefs[i].update;
            sprite->item.object.flags = spriteDefs[i].flags;
            quad->texture = textures[spriteDefs[i].texture];
            sprite->item.object.life = OBJECT_FOREVER;
            sprite->item.angle = 0;
            sprite->level = 0;
            sprite->item.offsetX = 0.0f;
            sprite->item.offsetY = 0.0f;
            sprite->item.offsetZ = 0.0f;
            quad->gsState = GS_STATE_BLEND_NO_DEPTH;
            GAME_SET_COLOR(quad, rgba);
            GAME_SET_CORNERS(quad);
            i++;
            if (i >= NUM_SPRITES) {
                break;
            }
            sprite = Object_CreateChild(&g_mcMenuSpritePool, panel, panel);
        } while (sprite);

        for (i = 0; i < NUM_TEXTS; i++) {
            sFeckText *text = Object_CreateChild(&g_mcMenuTextPool, panel, panel);

            if (!text) {
                break;
            }
            text->item.object.x = textDefs[i].x;
            text->item.object.y = textDefs[i].y;
            text->item.object.z = textDefs[i].z;
            text->item.object.flags = textDefs[i].flags;
            text->rgba = textDefs[i].rgba;
            text->stringOffset = textDefs[i].button;
            text->style = &styles[textDefs[i].style];
            text->item.object.update = textDefs[i].update;
            text->item.width = text->style->scaleX * 0.01f;
            text->item.height = text->style->scaleY * 0.01f;
            text->BoxHeight = text->style->Height;
            text->BoxWidth = text->style->Width;
            text->item.object.life = OBJECT_FOREVER;
            text->item.angle = 0;
            text->item.offsetX = 0.0f;
            text->item.offsetY = 0.0f;
            text->item.offsetZ = 0.0f;
        }
    }
    return panel;
}

static void McMenu_UpdateSprite(sObject *object) {
    if (object->parent->flags & OBJECT_DYING) {
        object->life = 0;
    }
}

/* Shows the picture of the cross only while the window has a text for that button. Goes away with the
   panel. */
static void McMenu_UpdateCross(sObject *object) {
    if (object->parent->flags & OBJECT_DYING) {
        object->life = 0;
        return;
    }
    object->flags &= ~OBJECT_VISIBLE;
    if (g_mcMenuButtonTexts[TEXT_CROSS] != NONE) {
        object->flags |= OBJECT_VISIBLE;
    }
}

/* Shows the picture of the triangle only while the window has a text for that button. Goes away with the
   panel. */
static void McMenu_UpdateTriangle(sObject *object) {
    if (object->parent->flags & OBJECT_DYING) {
        object->life = 0;
        return;
    }
    object->flags &= ~OBJECT_VISIBLE;
    if (g_mcMenuButtonTexts[TEXT_TRIANGLE] != NONE) {
        object->flags |= OBJECT_VISIBLE;
    }
}

/* Shows what McMenu_UpdatePanel() has written in g_mcMenuMessage, or nothing if it is empty. Goes away with
   the panel. */
static void McMenu_UpdateMessage(sObject *object) {
    sFeckText *text = (sFeckText *)object;

    if (text->item.object.parent->flags & OBJECT_DYING) {
        text->item.object.life = 0;
        return;
    }
    text->string = g_mcMenuMessage;
    text->item.object.flags |= OBJECT_VISIBLE;
    if (!g_mcMenuMessage[0]) {
        text->item.object.flags &= ~OBJECT_VISIBLE;
    }
}

/* Shows what a button does now, or nothing if it does nothing. Which button is in `stringOffset`. Goes away
   with the panel. */
static void McMenu_UpdateButtonText(sObject *object) {
    sFeckText *text = (sFeckText *)object;
    int index;

    if (text->item.object.parent->flags & OBJECT_DYING) {
        text->item.object.life = 0;
        return;
    }
    text->item.object.flags &= ~OBJECT_VISIBLE;
    index = g_mcMenuButtonTexts[text->stringOffset];
    if (index != NONE) {
        text->string = g_feckDictionary->strings[index];
        text->item.object.flags |= OBJECT_VISIBLE;
    }
}
