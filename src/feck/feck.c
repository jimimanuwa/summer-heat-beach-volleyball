// feck.c -- front end: menus built from "Feck\*.dat" files

#include "feck.h"
#include "game.h"
#include "mcmenu.h"
#include "profile.h"
#include "libc.h"
#include "mem.h"
#include "menu.h"
#include "object.h"
#include "pool.h"
#include "res.h"
#include "snd.h"
#include "sound.h"

#define LERP(a, b, t)               ((a) + ((b) - (a)) * (t))
#define RGBA(r, g, b, a)            (((r) & 0xFF) | (((g) & 0xFF) << 8) | (((b) & 0xFF) << 16) | ((a) << 24))
#define RELOCATE(pointer, base)     ((pointer) = (void *)((u32)(pointer) + (u32)(base)))    // invented name

char *g_feckDictionaryNames[FECK_NUM_LANGUAGES] = {
    "Volleyball_Eng.Dct",
    "Volleyball_Fre.Dct",
    "Volleyball_Ger.Dct",
    "Volleyball_Ita.Dct",
    "Volleyball_Spa.Dct"
};

sPool g_feckMenuPool = { 0 };
sPool g_feckLayerPool = { 0 };
sPool g_feckSpritePool = { 0 };
sPool g_feckTextPool = { 0 };
sPool g_feckModelPool = { 0 };
sPoolNode g_feckObjects = { 0 };                                    // the menus, and all that is on them

void                   *g_feckTextures[FECK_MAX_TEXTURES] = { 0 };       // [0] is the default texture
int                     g_feckValues[FECK_NUM_VALUES] = { 0 };      // selected options, or FECK_NONE
sFeckDictionary        *g_feckDictionaries[FECK_NUM_LANGUAGES] = { 0 };
char                   *g_feckDataFile[FECK_NAME_SIZE] = { 0 };     // name of the "Feck Data" file in use
                                                                    // (sic: pointers, and not characters)

sResArchive            *g_feckModelRes = NULL;
sResArchive            *g_feckTextureRes = NULL;
sResArchive            *g_feckDictionaryRes = NULL;
sObject                *g_feckRoot = NULL;                          // parent of the open menu
sFeckData              *g_feckData = NULL;
sFeckDictionary        *g_feckDictionary = NULL;                    // the language in use
int                     g_FeckDrawImmediate = 1;                    // not in the game
int                     g_feckFade = 0;
static int              languageChanged = 0;                        // in this frame

sShape *g_feckShapes[2];
void (*g_feckOnClosed)(void);

static void Feck_UpdateRoot(sObject *object);
static void Feck_CreateScreen(void *parent, int screen);
static void Feck_UpdateMenu(sObject *object);
static void Feck_UpdateLayer(sObject *object);
static void Feck_UpdateSprite(sObject *object);
static void Feck_MoveSprite(sFeckSprite *sprite, float step);
static void Feck_UpdateText(sObject *object);
static void Feck_MoveText(sFeckText *text, float step);
static void *Feck_FindItem(sFeckMenu *menu, s16 id);

/* Loads a screen set: the menus of `dataName`, and the archives with their textures, the dictionaries and, if
   not NULL, the models (invented name). */
void Feck_Load(const char *dataName, const char *textureArchive, const char *dictionaryArchive,
               const char *modelArchive) {
    sFeckData *data;
    const char *name;
    int i;

    McMenu_Init();
    Mem_SetHeap(gMemMainHeap);

    Pool_Init(&g_feckMenuPool, sizeof(sFeckMenu), 7, "Menu Pool");
    Pool_Init(&g_feckLayerPool, sizeof(sFeckLayer), 40, "Layer Pool");
    Pool_Init(&g_feckSpritePool, sizeof(sFeckSprite), 1000, "Sprite Pool");
    Pool_Init(&g_feckTextPool, sizeof(sFeckText), 500, "Text Pool");
    Pool_Init(&g_feckModelPool, sizeof(sFeckModel), 10, "Model Pool");

    Res_SetPath("\\res\\");

    memcpy(g_feckDataFile, dataName, FECK_NAME_SIZE);
    data = g_feckData = Res_Load(dataName, NULL, 0, NULL, "Feck Data");
    RELOCATE(data->textureNames, data);
    RELOCATE(data->images, data);
    RELOCATE(data->textStyles, data);
    RELOCATE(data->keys, data);
    RELOCATE(data->items, data);
    RELOCATE(data->layers, data);
    RELOCATE(data->layerInfos, data);
    RELOCATE(data->menus, data);
    RELOCATE(data->actions, data);
    RELOCATE(data->screens, data);

    g_feckTextureRes = VB_Res_LoadAll(textureArchive, 0, 0);
    g_feckTextures[0] = gpWhiteTexture;
    name = g_feckData->textureNames;
    for (i = 1; i < FECK_MAX_TEXTURES; i++) {
        if (!*name) {
            break;
        }
        g_feckTextures[i] = Res_Load(name, NULL, 0, NULL, "Feck Texture");
        Rdr_TexConstruct(g_feckTextures[i], 0);
        name += FECK_TEX_NAME_SIZE;
    }

    g_feckDictionaryRes = VB_Res_LoadAll(dictionaryArchive, 0, 0);
    for (i = 0; i < FECK_NUM_LANGUAGES; i++) {
        sFeckDictionary *dict;
        char **string;
        int j;

        dict = g_feckDictionaries[i] = Res_Load(g_feckDictionaryNames[i], NULL, 0, NULL, "Dictionary");
        string = dict->strings;
        for (j = 0; j < g_feckDictionaries[i]->numStrings; j++, string++) {
            RELOCATE(*string, dict);
        }
    }
    g_feckDictionary = g_feckDictionaries[0];

    if (modelArchive) {
        g_feckModelRes = VB_Res_LoadAll(modelArchive, 0, 0);
        g_feckShapes[0] = Res_Load("Question.shp", NULL, 0, NULL, "Feck Shape");
        g_feckShapes[1] = Res_Load("X.shp", NULL, 0, NULL, "Feck Shape");
        Rdr_ShapeConstruct(g_feckShapes[0], 0);
        Rdr_ShapeConstruct(g_feckShapes[1], 0);
    }
    g_feckOnClosed = NULL;
}

/* Drops the archives of the screen set, whose memory belongs to someone else, and frees the pools (invented
   name). */
void Feck_Unload(void) {
    int i;

    if (g_feckModelRes) {
        Res_ForgetArchive(g_feckModelRes);
        g_feckModelRes = NULL;
    }
    if (g_feckDictionaryRes) {
        Res_ForgetArchive(g_feckDictionaryRes);
        g_feckDictionaryRes = NULL;
        g_feckDictionary = NULL;
        for (i = 0; i < FECK_NUM_LANGUAGES; i++) {
            g_feckDictionaries[i] = NULL;
        }
    }
    if (g_feckTextureRes) {
        Res_ForgetArchive(g_feckTextureRes);
        g_feckTextureRes = NULL;
        for (i = 0; i < FECK_MAX_TEXTURES; i++) {
            g_feckTextures[i] = NULL;
        }
    }
    if (g_feckDataFile[0]) {
        Res_Forget((char *)g_feckDataFile);
        g_feckDataFile[0] = NULL;
        g_feckData = NULL;
    }

    Pool_Term(&g_feckModelPool);
    Pool_Term(&g_feckTextPool);
    Pool_Term(&g_feckSpritePool);
    Pool_Term(&g_feckLayerPool);
    Pool_Term(&g_feckMenuPool);
    McMenu_Term();
}

/* Forgets every option chosen in the menus (invented name). */
void Feck_Init(void) {
    int i;

    for (i = 0; i < FECK_NUM_VALUES; i++) {
        g_feckValues[i] = FECK_NONE;
    }
    Menu_InitInput();
}

/* Opens the first screen. In the front end it fades in from black (invented name). */
void Feck_OpenScreen(int screen) {
    sObject *object;

    g_feTrack = g_sound.track;
    object = Object_Create(&g_feckMenuPool, &g_feckObjects);
    if (object) {
        object->x = 0.0f;
        object->y = 0.0f;
        object->z = 0.0f;
        object->flags = 0;
        object->life = OBJECT_FOREVER;
        object->update = Feck_UpdateRoot;
        g_feckRoot = object;
        Feck_CreateScreen(object, screen);
        g_feckFade = 0;
    }
}

/* The root lasts as long as a menu is open (invented name). */
static void Feck_UpdateRoot(sObject *object) {
    if (!object->children) {
        object->life = 0;
    }
}

/* Runs the menus for a frame (invented name). */
void Feck_Update(void) {
    if (g_feckDictionary != g_feckDictionaries[Profile_GetLanguage()]) {
        g_feckDictionary = g_feckDictionaries[Profile_GetLanguage()];
        languageChanged = 1;
    } else {
        languageChanged = 0;
    }

    Menu_ReadInput();

    g_fePulse += g_fePulseStep;
    if (g_fePulse <= 0.0 || g_fePulse >= 1.0f) {    // sic: a double and a float
        g_fePulseStep = -g_fePulseStep;
    }

    Feck_ClearDrawList();
    if (g_mcMenuObjects.next) {
        // The memory card menu is open: the others stay on the screen, but still
        Object_QueueList(&g_feckObjects);
        Object_UpdateList(&g_mcMenuObjects);
    } else {
        Object_UpdateList(&g_feckObjects);
    }

    if (VB_Game_GetMode() != GAME_FRONT_END) {
        g_feckFade = 255;
    }
    if ((g_feckObjects.next || g_mcMenuObjects.next) && g_feckFade < 255) {
        g_feckFade += MIN(255 - g_feckFade, MAX(g_feckFade / 10, 8));
    }
    Feck_Draw();

    if (!g_feckObjects.next && !g_mcMenuObjects.next && g_feckOnClosed) {
        void (*closed)(void) = g_feckOnClosed;

        if (VB_Game_GetMode() != GAME_FRONT_END) {
            g_feckFade = 0;
        }
        if (g_feckFade > 0) {
            g_feckFade -= MIN(g_feckFade, MAX((255 - g_feckFade) / 10, 8));
        }
        if (g_feckFade <= 0) {
            g_feckFade = 0;
            g_feckOnClosed = NULL;
            closed();
        }
    }
}

/* Closes the open screen (invented name). */
void Feck_CloseScreen(void) {
    sObject *menu = g_feckRoot->children;

    menu->life = 0;
}

/* Chooses the option that a screen opens with (invented name). */
void Feck_SetValue(int screen, int option) {
    sFeckScreen *def = &g_feckData->screens[screen];

    g_feckValues[def->value] = option;
}

/* Creates the menu of a screen with everything on it (invented name). */
static void Feck_CreateScreen(void *parent, int screen) {
    sFeckScreen *def;
    sFeckMenuDef *menuDef;
    sFeckMenu *menu;
    sFeckFunction *create;

    def = &g_feckData->screens[screen];
    menuDef = &g_feckData->menus[def->menu];
    create = g_feckFunctions[menuDef->type];
    menu = create(parent, menuDef, 0);
    if (menu) {
        sFeckLayerRef *ref;
        int i;

        menu->screen = screen;
        menu->lastScreen = FECK_NONE;
        menu->nextScreen = FECK_NONE;
        ref = menuDef->layers;
        for (i = 0; i < FECK_MAX_LAYERS; i++) {
            sFeckLayerDef *layerDef;
            sFeckLayer *layer;

            if (ref->layer == FECK_NONE) {
                break;
            }
            layerDef = &g_feckData->layers[ref->layer];
            create = g_feckFunctions[layerDef->type];
            layer = create(menu, ref, i);

            if (layer) {
                s16 *item = layerDef->items;

                while (*item != FECK_NONE) {
                    sFeckItemDef *itemDef = &g_feckData->items[*item++];
                    sObject *object;

                    create = g_feckFunctions[itemDef->type];
                    object = create(layer, itemDef, 0);
                    if (!object) {
                        break;
                    }
                    object->flags |= OBJECT_RELATIVE;
                }
            }
            ref++;
        }
    }
}

/* Closes a menu and opens another screen in its place. Items that both have are kept, so that they move from
   one place to the other (invented name). */
void Feck_ChangeScreen(sFeckMenu *oldMenu, int screen) {
    sFeckScreen *def;
    sFeckMenuDef *menuDef;
    sFeckLayerRef *ref;
    sFeckMenu *menu;
    sFeckFunction *create;
    int i;

    if (screen == oldMenu->screen) {
        return;
    }

    def = &g_feckData->screens[screen];
    menuDef = &g_feckData->menus[def->menu];
    create = g_feckFunctions[menuDef->type];
    menu = create(oldMenu->object.parent, menuDef, 0);
    if (!menu) {
        return;
    }
    Pool_MoveAfter(&menu->object.node, &oldMenu->object.node);
    menu->screen = screen;
    menu->lastScreen = oldMenu->screen;
    menu->nextScreen = FECK_NONE;
    for (i = 0, ref = menuDef->layers; i < FECK_MAX_LAYERS; i++, ref++) {
        sFeckLayerDef *layerDef;
        sFeckLayer *layer;

        if (ref->layer == FECK_NONE) {
            break;
        }
        layerDef = &g_feckData->layers[ref->layer];
        create = g_feckFunctions[layerDef->type];
        layer = create(menu, ref, i);
        if (layer) {
            s16 *itemIndex = layerDef->items;

            while (*itemIndex != FECK_NONE) {
                sFeckItemDef *itemDef = &g_feckData->items[*itemIndex++];
                sFeckItem *item = Feck_FindItem(oldMenu, itemDef->id);

                if (!item) {
                    create = g_feckFunctions[itemDef->type];
                    item = create(layer, itemDef, 0);
                } else {
                    Object_SetParent(&item->object, &layer->object);
                    Pool_MoveAfter(&item->object.node, &layer->object.node);
                    item->effect = NULL;
                    if (itemDef->effect.function != FECK_NONE) {
                        item->effect = &itemDef->effect;
                    }
                    item->keys = &g_feckData->keys[itemDef->firstKey];
                    item->object.flags &= ~FECK_ITEM_OWN_KEYS;
                    item->object.flags |= itemDef->flags << 8;
                    item->lastKey = itemDef->lastKey;
                    item->offsetX = 0.0f;
                    item->offsetY = 0.0f;
                    item->offsetZ = 0.0f;
                    item->to = item->keys;
                    if (!(item->object.flags & FECK_ITEM_OWN_KEYS)) {
                        u8 key = layer->info->option;

                        if (item->lastKey < key) {
                            key = item->lastKey;
                        }
                        item->to = &item->keys[key];
                    }
                    if (item->to != item->from) {
                        item->move = 1.0f;
                    }
                    item->object.z = layer->index + FECK_FIRST_Z;
                }
                if (!item) {
                    break;
                }
                item->object.flags |= OBJECT_RELATIVE;
            }
        }
    }
}

/* Creates a menu, empty (invented name). */
void *Feck_CreateMenu(sObject *parent, void *data, int unused) {
    sFeckMenu *menu = Object_CreateChild(&g_feckMenuPool, parent, parent);

    if (menu) {
        sFeckMenuDef *def = data;

        menu->object.update = Feck_UpdateMenu;
        menu->object.flags = 0;
        menu->object.life = OBJECT_FOREVER;
        menu->def = def;
        menu->move = 1.0f;
        menu->moveStep = 0.1f;
        if (def->firstLayer != FECK_NONE) {
            def->activeLayer = def->firstLayer;
        }
    }
    return menu;
}

/* Opens the next screen when an action has asked for one (invented name). */
static void Feck_UpdateMenu(sObject *object) {
    sFeckMenu *menu = (sFeckMenu *)object;

    if (menu->move == 0.0f) {
        if (menu->nextScreen == FECK_NONE) {
            return;
        }
        Feck_ChangeScreen(menu, menu->nextScreen);
        menu->object.life = 0;
    } else {
        menu->move -= menu->moveStep;
        if (menu->move < 0.0f) {
            menu->move = 0.0f;
        }
    }
}

/* Creates a layer, empty. The active one takes up the option that was selected last (invented name). */
void *Feck_CreateLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index) {
    sFeckLayer *layer = Object_CreateChild(&g_feckLayerPool, menu, menu);

    if (layer) {
        sFeckLayerInfo *info;
        sFeckLayerDef *def;
        sFeckScreen *screen;

        info = &g_feckData->layerInfos[ref->info];
        def = &g_feckData->layers[ref->layer];
        layer->move = menu->move;
        layer->moveStep = menu->moveStep;
        layer->object.x = info->x;
        layer->object.y = info->y;
        layer->object.z = index + FECK_FIRST_Z;
        layer->object.update = Feck_UpdateLayer;
        layer->object.flags = 0;
        layer->object.life = OBJECT_FOREVER;
        layer->info = info;
        layer->def = def;
        layer->index = index;
        layer->options = (1 << (info->lastOption + 1)) - 1;

        screen = &g_feckData->screens[menu->screen];
        if (index == menu->def->activeLayer) {
            if (g_feckValues[screen->value] == FECK_NONE) {
                g_feckValues[screen->value] = 0;
                if (info->firstOption != FECK_NONE) {
                    g_feckValues[screen->value] = info->firstOption;
                }
            }
            info->option = g_feckValues[screen->value];
        }
        if (info->firstOption != FECK_NONE) {
            info->option = info->firstOption;
        }
    }
    return layer;
}

/* Has the layer read its options from the buttons, and does the action that the screen gives to a button if
   the layer is the active one. When the menu goes away, the option of the active layer is kept and the layer
   goes away too (invented name). */
static void Feck_UpdateLayer(sObject *object) {
    sFeckLayer *layer = (sFeckLayer *)object;
    sFeckMenu *menu = (sFeckMenu *)layer->object.parent;

    if (menu->object.flags & OBJECT_DYING) {
        if (layer->index == menu->def->activeLayer) {
            sFeckScreen *screen = &g_feckData->screens[menu->screen];

            g_feckValues[screen->value] = layer->info->option;
        }
        layer->object.life = 0;
        return;
    }

    if (layer->def->input != FECK_NONE) {
        sFeckScreen *screen;
        sFeckLayerInfo *info;

        ((sFeckInput *)g_feckFunctions[layer->def->input])(layer);
        screen = &g_feckData->screens[menu->screen];
        info = layer->info;
        if (!((1 << info->option) & layer->options)) {
            g_feckValues[screen->value] = 0;
            info->option = 0;
        }
        g_feckValues[screen->value] = layer->info->option;
    }

    if (layer->move == 0.0f) {
        if (layer->index == menu->def->activeLayer) {
            sFeckLayerInfo *info = layer->info;

            if (g_menuInput.pressed & MENU_ACTIONS) {
                int sound = -1;
                int action = FECK_NONE;
                sFeckScreen *screen = &g_feckData->screens[menu->screen];

                if (g_menuInput.pressed & MENU_CROSS) {
                    action = screen->onCross;
                    if (screen->onOption != FECK_NONE) {
                        action = screen->onOption + info->option;
                    }
                    sound = SND_MENU_SELECT;
                } else if (g_menuInput.pressed & MENU_TRIANGLE) {
                    action = screen->onTriangle;
                    sound = SND_MENU_BACK;
                } else if (g_menuInput.pressed & MENU_START) {
                    action = screen->onStart;
                    sound = SND_MENU_SELECT;
                } else if (g_menuInput.pressed & MENU_SQUARE) {
                    action = screen->onSquare;
                    sound = SND_MENU_SELECT;
                } else if (g_menuInput.pressed & MENU_ANY_LEFT) {
                    action = screen->onLeft;
                    sound = SND_MENU_SELECT;
                } else if (g_menuInput.pressed & MENU_ANY_RIGHT) {
                    action = screen->onRight;
                    sound = SND_MENU_SELECT;
                } else if (g_menuInput.pressed & MENU_ANY_UP) {
                    action = screen->onUp;
                    sound = SND_MENU_SELECT;
                } else if (g_menuInput.pressed & MENU_ANY_DOWN) {
                    action = screen->onDown;
                    sound = SND_MENU_SELECT;
                }

                if (action != FECK_NONE) {
                    sFeckAction *chosen;

                    Snd_PlaySound(0, sound);
                    chosen = &g_feckData->actions[action];
                    if (chosen->function != FECK_NONE) {
                        g_feckFunctions[chosen->function](layer, 0, 0);
                    }
                    if (chosen->screen != FECK_NONE) {
                        menu->nextScreen = chosen->screen;
                    }
                }
            }
        }
    } else {
        layer->move -= layer->moveStep;
        if (layer->move < 0.0f) {
            layer->move = 0.0f;
        }
    }
}

/* Input of a layer whose options are one above the other. Those that may not be selected are passed over
   (invented name). */
void Feck_InputUpDown(sFeckLayer *layer) {
    sFeckMenu *menu;

    if (layer->move != 0.0f) {
        return;
    }
    menu = (sFeckMenu *)layer->object.parent;
    if (layer->index == menu->def->activeLayer) {
        sFeckLayerInfo *info = layer->info;
        int option = info->option;

        if (g_menuInput.pressed & MENU_ANY_UP) {
            do {
                info->option--;
                if (info->option < 0) {
                    info->option = info->lastOption;
                }
            } while (!(layer->options & (1 << info->option)));
        }
        if (g_menuInput.pressed & MENU_ANY_DOWN) {
            do {
                info->option++;
                if (info->option > info->lastOption) {
                    info->option = 0;
                }
            } while (!(layer->options & (1 << info->option)));
        }
        if (info->option != option) {
            Snd_PlaySound(0, SND_MENU_MOVE);
            layer->move = 1.0f;
        }
    }
}

/* Input of a layer whose options are side by side. Those that may not be selected are passed over (invented
   name). */
void Feck_InputLeftRight(sFeckLayer *layer) {
    sFeckMenu *menu;

    if (layer->move != 0.0f) {
        return;
    }
    menu = (sFeckMenu *)layer->object.parent;
    if (layer->index == menu->def->activeLayer) {
        sFeckLayerInfo *info = layer->info;
        int option = info->option;

        if (g_menuInput.pressed & MENU_ANY_LEFT) {
            do {
                info->option--;
                if (info->option < 0) {
                    info->option = info->lastOption;
                }
            } while (!(layer->options & (1 << info->option)));
        }
        if (g_menuInput.pressed & MENU_ANY_RIGHT) {
            do {
                info->option++;
                if (info->option > info->lastOption) {
                    info->option = 0;
                }
            } while (!(layer->options & (1 << info->option)));
        }
        if (info->option != option) {
            Snd_PlaySound(0, SND_MENU_MOVE);
            layer->move = 1.0f;
        }
    }
}

/* Creates a sprite of a layer (invented name). */
void *Feck_CreateSprite(sFeckLayer *layer, sFeckItemDef *def) {
    sFeckSprite *sprite = Object_CreateChild(&g_feckSpritePool, layer, layer);

    if (sprite) {
        sFeckItem *item = &sprite->item;
        sFeckKey *key;
        sFeckImage *image;
        sPrimQuad *quad;

        item->effect = NULL;
        if (def->effect.function != FECK_NONE) {
            item->effect = &def->effect;
        }
        item->keys = &g_feckData->keys[def->firstKey];
        item->id = def->id;
        item->object.flags = (def->flags << 8) | OBJECT_SPRITE | OBJECT_VISIBLE;
        item->lastKey = def->lastKey;
        item->from = item->keys;
        item->to = item->keys;
        if (!(item->object.flags & FECK_ITEM_OWN_KEYS)) {
            u8 option = layer->info->option;

            if (item->lastKey < option) {
                option = item->lastKey;
            }
            item->to = item->from = &item->keys[option];
        }
        item->move = 1.0f;
        item->fade = 0.0f;

        key = item->from;
        image = &g_feckData->images[key->look];
        item->object.x = key->x;
        item->object.y = key->y;
        item->object.z = layer->index + FECK_FIRST_Z;
        item->width = image->width;
        item->height = image->height;
        sprite->shadow = image->shadow;
        item->offsetX = 0.0f;
        item->offsetY = 0.0f;
        item->offsetZ = 0.0f;
        item->angle = key->angle;
        item->object.life = OBJECT_FOREVER;
        item->object.update = Feck_UpdateSprite;
        quad = &sprite->quad;
        *quad = gPrimBufSpriteIdentity;
        quad->texture = g_feckTextures[image->texture];
        quad->gsState = GS_STATE_BLEND_NO_DEPTH;
        quad->vertices[0].pos.z = 0.01f;
        quad->vertices[1].pos.z = 0.01f;
        quad->vertices[2].pos.z = 0.01f;
        quad->vertices[3].pos.z = 0.01f;
        quad->vertices[0].color = key->rgba;
        quad->vertices[1].color = key->rgba;
        quad->vertices[2].color = key->rgba;
        quad->vertices[3].color = key->rgba;
    }
    return sprite;
}

/* Moves a sprite to the key of the selected option, and fades it in, or out when its layer goes away
   (invented name). */
static void Feck_UpdateSprite(sObject *object) {
    sFeckSprite *sprite = (sFeckSprite *)object;
    sFeckItem *item = &sprite->item;
    sFeckLayer *layer = (sFeckLayer *)item->object.parent;

    if (layer->object.flags & OBJECT_DYING) {
        item->fade -= layer->moveStep;
        if (item->fade <= 0.0f || !(item->object.flags & OBJECT_DRAWN)) {
            item->object.life = 0;
            return;
        }
    } else {
        if (item->move == 0.0f) {
            if (item->object.flags & FECK_ITEM_OWN_KEYS) {
                if (item->to != item->from) {
                    item->move = 1.0f;
                }
            } else {
                u8 option = layer->info->option;
                sFeckKey *key;

                if (item->lastKey < option) {
                    option = item->lastKey;
                }
                key = &item->keys[option];
                if (item->to != key) {
                    item->to = key;
                    item->move = 1.0f;
                }
            }
        }
        if (item->move != 0.0f) {
            Feck_MoveSprite(sprite, layer->moveStep);
        }
        if (item->effect) {
            g_feckFunctions[item->effect->function](sprite, item->effect->args[0], item->effect->args[1]);
        }
        item->fade += layer->moveStep;
        if (item->fade > 1.0f) {
            item->fade = 1.0f;
        }
    }

    if (item->fade < 1.0f) {
        u32 rgba = item->from->rgba;
        u8 a = rgba >> 24;

        a *= item->fade;
        rgba = (rgba & 0xFFFFFF) | (a << 24);
        sprite->quad.vertices[0].color = rgba;
        sprite->quad.vertices[1].color = rgba;
        sprite->quad.vertices[2].color = rgba;
        sprite->quad.vertices[3].color = rgba;
    }
}

/* Brings a sprite closer to its key by `step` of the way (invented name). */
static void Feck_MoveSprite(sFeckSprite *sprite, float step) {
    sFeckItem *item = &sprite->item;
    sFeckKey *from;
    sFeckKey *to;
    sFeckImage *fromImage;
    sFeckImage *toImage;
    int r, g, b, a;

    item->move -= step;
    if (item->move <= 0.0f) {
        item->move = 0.0f;
        item->from = item->to;
    }

    from = item->from;
    to = item->to;
    fromImage = &g_feckData->images[from->look];
    toImage = &g_feckData->images[to->look];
    item->width = LERP(toImage->width, fromImage->width, item->move);
    item->height = LERP(toImage->height, fromImage->height, item->move);
    sprite->shadow = LERP(toImage->shadow, fromImage->shadow, item->move);
    sprite->quad.texture = g_feckTextures[toImage->texture];
    item->object.x = LERP(to->x, from->x, item->move);
    item->object.y = LERP(to->y, from->y, item->move);
    item->angle = LERP(to->angle, from->angle, item->move);
    r = LERP(to->color.r, from->color.r, item->move);
    g = LERP(to->color.g, from->color.g, item->move);
    b = LERP(to->color.b, from->color.b, item->move);
    a = LERP(to->color.a, from->color.a, item->move);
    sprite->quad.vertices[0].color = RGBA(r, g, b, a);
    sprite->quad.vertices[1].color = RGBA(r, g, b, a);
    sprite->quad.vertices[2].color = RGBA(r, g, b, a);
    sprite->quad.vertices[3].color = RGBA(r, g, b, a);
}

/* Creates a text of a layer, in the language of the player (invented name). */
void *Feck_CreateText(sFeckLayer *layer, sFeckItemDef *def) {
    sFeckText *text = Object_CreateChild(&g_feckTextPool, layer, layer);

    if (text) {
        sFeckItem *item = &text->item;
        sFeckKey *key;
        sFeckTextStyle *style;
        int index;

        item->effect = NULL;
        if (def->effect.function != FECK_NONE) {
            item->effect = &def->effect;
        }
        item->keys = &g_feckData->keys[def->firstKey];
        item->id = def->id;
        item->object.flags = (def->flags << 8) | OBJECT_TEXT | OBJECT_VISIBLE;
        item->lastKey = def->lastKey;
        text->stringOffset = 0;
        item->from = item->keys;
        item->to = item->keys;
        if (!(item->object.flags & FECK_ITEM_OWN_KEYS)) {
            u8 option = layer->info->option;

            if (item->lastKey < option) {
                option = item->lastKey;
            }
            item->to = item->from = &item->keys[option];
        }
        item->move = 1.0f;
        item->fade = 0.0f;

        key = item->from;
        style = &g_feckData->textStyles[key->look];
        text->BoxWidth = style->Width;
        text->BoxHeight = style->Height;
        text->style = style;
        item->width = style->scaleX * 0.01f;
        item->height = style->scaleY * 0.01f;
        index = 0;
        if (style->string >= g_feckDictionary->firstString) {
            index = style->string - g_feckDictionary->firstString;
        }
        text->string = g_feckDictionary->strings[index];
        item->object.x = key->x;
        item->object.y = key->y;
        item->object.z = layer->index + FECK_FIRST_Z;
        item->offsetX = 0.0f;
        item->offsetY = 0.0f;
        item->offsetZ = 0.0f;
        item->angle = key->angle;
        text->rgba = key->rgba;
        item->object.life = OBJECT_FOREVER;
        item->object.update = Feck_UpdateText;
    }
    return text;
}

/* Moves a text to the key of the selected option, and fades it in, or out when its layer goes away
   (invented name). */
static void Feck_UpdateText(sObject *object) {
    sFeckText *text = (sFeckText *)object;
    sFeckItem *item = &text->item;
    sFeckLayer *layer = (sFeckLayer *)item->object.parent;

    if (layer->object.flags & OBJECT_DYING) {
        item->fade -= layer->moveStep;
        if (item->fade <= 0.0f || !(item->object.flags & OBJECT_DRAWN)) {
            item->object.life = 0;
            return;
        }
    } else {
        if (item->move == 0.0f) {
            if (item->object.flags & FECK_ITEM_OWN_KEYS) {
                if (item->to != item->from) {
                    item->move = 1.0f;
                }
            } else {
                u8 option = layer->info->option;
                sFeckKey *key;

                if (item->lastKey < option) {
                    option = item->lastKey;
                }
                key = &item->keys[option];
                if (item->to != key) {
                    item->to = key;
                    item->move = 1.0f;
                }
            }
        }
        if (item->move != 0.0f) {
            Feck_MoveText(text, layer->moveStep);
        }
        if (item->effect) {
            g_feckFunctions[item->effect->function](text, item->effect->args[0], item->effect->args[1]);
        }
        item->fade += layer->moveStep;
        if (item->fade > 1.0f) {
            item->fade = 1.0f;
        }
    }

    if (item->fade < 1.0f) {
        u32 rgba = item->from->rgba;
        u8 a = rgba >> 24;

        a *= item->fade;
        rgba = (rgba & 0xFFFFFF) | (a << 24);
        text->rgba = rgba;
    }
}

/* Brings a text closer to its key by `step` of the way (invented name). */
static void Feck_MoveText(sFeckText *text, float step) {
    sFeckItem *item = &text->item;
    sFeckKey *from;
    sFeckKey *to;
    sFeckTextStyle *style;
    char **strings;
    int index;

    item->move -= step;
    if (item->move <= 0.0f) {
        item->move = 0.0f;
        item->from = item->to;
    }

    from = item->from;
    to = item->to;
    style = &g_feckData->textStyles[to->look];
    text->BoxWidth = style->Width;
    text->BoxHeight = style->Height;
    text->style = style;
    item->width = style->scaleX * 0.01f;
    item->height = style->scaleY * 0.01f;
    strings = g_feckDictionary->strings;
    index = 0;
    if (style->string >= g_feckDictionary->firstString) {
        index = style->string - g_feckDictionary->firstString;
        index += text->stringOffset;
    }
    text->string = strings[index];
    item->object.x = LERP(to->x, from->x, item->move);
    item->object.y = LERP(to->y, from->y, item->move);
    item->angle = LERP(to->angle, from->angle, item->move);
    text->rgba = (int)LERP(to->color.r, from->color.r, item->move) & 0xFF;
    text->rgba |= ((int)LERP(to->color.g, from->color.g, item->move) & 0xFF) << 8;
    text->rgba |= ((int)LERP(to->color.b, from->color.b, item->move) & 0xFF) << 16;
    text->rgba |= (int)LERP(to->color.a, from->color.a, item->move) << 24;
}

/* Finds an item of a menu by its id; returns NULL if there is none, or if `id` is 0 (invented name). */
static void *Feck_FindItem(sFeckMenu *menu, s16 id) {
    if (id) {
        sObject *layer = menu->object.children;

        while (layer) {
            sFeckItem *item = (sFeckItem *)layer->children;

            while (item) {
                if (item->id == id) {
                    return item;
                }
                item = (sFeckItem *)item->object.sibling;
            }
            layer = layer->sibling;
        }
    }
    return NULL;
}
