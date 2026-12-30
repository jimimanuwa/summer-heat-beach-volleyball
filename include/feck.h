// feck.h -- front end: menus built from "Feck\*.dat" files

#ifndef FECK_H
#define FECK_H

#include "camera.h"
#include "object.h"
#include "pool.h"
#include "prim.h"
#include "res.h"
#include "texture.h"
#include "vec.h"

#define FECK_NAME_SIZE          64
#define FECK_TEX_NAME_SIZE      32
#define FECK_MAX_TEXTURES       150
#define FECK_NUM_LANGUAGES      5
#define FECK_NUM_VALUES         163
#define FECK_MAX_LAYERS         20          // of a menu
#define FECK_MAX_ITEMS          300         // of a layer
#define FECK_FIRST_Z            16          // sObject.z of the first layer of a menu, and of what is on it
#define FECK_NONE               (-1)        // ends the lists of the file, and means "no action", "no menu"...

// Names are invented unless noted; "Feck" is from the file names and the allocation tags.

// ---- "Feck Data", the menus of one screen set ----
//
// A screen is a menu together with what its buttons do. A menu is a stack of layers; a layer is a list of
// items: sprites, texts and models. An item moves between its keys, one for each option of the layer.

// What a button does on a screen
typedef struct {
    s16 screen;                     // to open, or FECK_NONE
    s16 function;                   // to call first, or FECK_NONE: an index in g_feckFunctions
} sFeckAction;

typedef struct {
    s16 menu;
    s16 value;                      // the one in g_feckValues that keeps the selected option
    s16 unk4;
    s16 onCross;                    // indices in sFeckData.actions, or FECK_NONE
    s16 onTriangle;
    s16 onStart;
    s16 onSquare;
    s16 onLeft;
    s16 onRight;
    s16 onUp;
    s16 onDown;
    s16 onOption;                   // used instead of onCross: action of the first option, the others follow
} sFeckScreen;

typedef struct {
    s16 info;
    s16 layer;                      // FECK_NONE ends the list
} sFeckLayerRef;

typedef struct {
    u16           type;             // index in g_feckFunctions of what creates it
    s8            activeLayer;      // the one that takes the input
    s8            firstLayer;       // active when the menu opens, or FECK_NONE to keep the last one
    sFeckLayerRef layers[FECK_MAX_LAYERS];
} sFeckMenuDef;

// Position and options of a layer
typedef struct {
    s16 x;
    s16 y;
    u8  unk4[4];
    s16 lastOption;
    s16 option;                     // selected now
    s16 firstOption;                // selected when the menu opens, or FECK_NONE to keep the last one
    u8  unkE[2];
} sFeckLayerInfo;

typedef struct {
    s16 type;                       // index in g_feckFunctions of what creates it
    s8  numTeams;                   // where players are chosen
    s8  teamSize;
    s16 input;                      // index in g_feckFunctions of what reads the buttons, or FECK_NONE
    s16 unk6;
    s16 items[FECK_MAX_ITEMS];
} sFeckLayerDef;

// Something done to an item in every frame
typedef struct {
    s16 function;                   // index in g_feckFunctions, or FECK_NONE
    s8  args[2];
} sFeckEffect;

typedef struct {
    s16         type;               // index in g_feckFunctions of what creates it
    s8          player;             // of a model
    s8          unk3;
    sFeckEffect effect;
    u16         firstKey;
    s16         id;                 // an item found under the same id in the next screen is kept
    u8          flags;              // become the high byte of sObject.flags
    u8          lastKey;
    u16         unkE;
} sFeckItemDef;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} sFeckColor;

// Where an item is and how it looks
typedef struct {
    float x;
    float y;
    s16   look;                     // of a sprite, the image; of a text, the style
    u16   angle;
    union {
        sFeckColor color;
        u32        rgba;
    };
} sFeckKey;

typedef struct {
    float width;
    float height;
    s16   shadow;                   // see sFeckSprite
    s16   texture;
} sFeckImage;

typedef struct {
    float Width;                                // (prototype name)
    float Height;                               // (prototype name)
    u8    Clipped;                              // (prototype name)
    u8    Justify;                              // (prototype name)
    u8    unkA[3];
    s8    scaleX;                   // in hundredths
    s8    scaleY;
    s8    SpacingX;                             // (prototype name)
    s8    SpacingY;                             // (prototype name)
    s8    font;                     // 0 to 2
    s16   string;                   // number of its text. One below sFeckDictionary.firstString gives the
                                    // first text of the dictionary
} sFeckTextStyle;

// The header of the file. Every member is an offset in the file, made a pointer on load.
typedef struct {
    char           *textureNames;   // FECK_TEX_NAME_SIZE bytes each; an empty one ends the list
    sFeckImage     *images;
    sFeckTextStyle *textStyles;
    sFeckKey       *keys;
    sFeckItemDef   *items;
    sFeckLayerDef  *layers;
    sFeckLayerInfo *layerInfos;
    sFeckMenuDef   *menus;
    sFeckAction    *actions;
    sFeckScreen    *screens;
} sFeckData;

// "Dictionary": the strings of one language
typedef struct {
    u16     Language;               // (prototype name)
    u16     numStrings;
    int     firstString;            // number of the first one
    char   *strings[1];             // numStrings of them: offsets in the file, made pointers on load
} sFeckDictionary;

// ---- Objects of the pools ----

typedef struct {
    sObject       object;
    sFeckMenuDef *def;
    float         move;             // of the items to their places: from 1 to 0, and then a screen may open
    float         moveStep;
    s16           screen;
    s16           nextScreen;       // asked for by an action, or FECK_NONE
    s16           lastScreen;
} sFeckMenu;

typedef struct {
    sObject         object;
    sFeckLayerInfo *info;
    sFeckLayerDef  *def;
    int             index;          // in the menu
    float           move;           // as in sFeckMenu. No input until it is 0
    float           moveStep;
    u32             options;        // one bit for each that may be selected
} sFeckLayer;

// What sprites, texts and models start with
typedef struct sFeckItem {
    sObject      object;
    struct sFeckItem *nextDrawn;    // in the list of those to draw
    float        width;
    float        height;
    float        offsetX;
    float        offsetY;
    float        offsetZ;
    u16          angle;
    u16          id;                // of the sFeckItemDef
    float        move;              // from `from` to `to`; goes from 1 to 0
    float        fade;              // 0 is invisible, 1 as the key says
    sFeckKey    *keys;
    sFeckKey    *from;
    sFeckKey    *to;
    u8           lastKey;
    sFeckEffect *effect;
} sFeckItem;

// sObject.flags of items, from sFeckItemDef.flags
#define FECK_ITEM_OWN_KEYS      0x8000      // its keys do not follow the option of the layer

typedef struct {
    sFeckItem item;
    sPrimQuad quad;
    float     Speed;                // the three are for the games of minigame.h (prototype name)
    float     SpeedX;               // (prototype name)
    float     SpeedY;               // (prototype name)
    s16       shadow;               // how far from the sprite it is, or 0
    s16       level;                // of the sprites that FE_UpdateSpectrum() moves
} sFeckSprite;

typedef struct {
    sFeckItem       item;
    char           *string;
    int             stringOffset;   // added to the string of the style
    u32             rgba;
    float           BoxWidth;                   // (prototype name)
    float           BoxHeight;                  // (prototype name)
    sFeckTextStyle *style;
} sFeckText;

typedef struct {
    sFeckItem item;
    sMat33    rotation;
    sVec3     position;
    s16       player;
    s16       character;
    s16       outfit;
    s16       flags;                // sPlayerChoice.flags
} sFeckModel;

// feck.c
extern sPool      g_feckSpritePool;
extern sPool      g_feckTextPool;
extern sPool      g_feckModelPool;
extern void      *g_feckTextures[FECK_MAX_TEXTURES];
extern int        g_feckValues[FECK_NUM_VALUES];
extern sFeckData *g_feckData;
extern sFeckDictionary *g_feckDictionary;   // the language in use
extern sShape    *g_feckShapes[];           // "Question.shp" and "X.shp"
extern void     (*g_feckOnClosed)(void);    // called once, when the last screen has closed and faded out
extern int        g_feckFade;               // brightness of the screen, 0 to 255
extern int        g_FeckDrawImmediate;      // Feck_Draw() draws at once if it is 1, in the front end; in the
                                            // game (0) it adds to the lists of prims (prototype name)

void Feck_Load(const char *dataName, const char *textureArchive, const char *dictionaryArchive,
               const char *modelArchive);
void Feck_Unload(void);
void Feck_Init(void);
void Feck_OpenScreen(int screen);
void Feck_Update(void);
void Feck_CloseScreen(void);
void Feck_SetValue(int screen, int option);
void Feck_ChangeScreen(sFeckMenu *oldMenu, int screen);

// Called by number: these create something, with no items yet
void *Feck_CreateMenu(sObject *parent, void *data, int unused);
void *Feck_CreateLayer(sFeckMenu *menu, sFeckLayerRef *ref, int index);
void *Feck_CreateSprite(sFeckLayer *layer, sFeckItemDef *def);
void *Feck_CreateText(sFeckLayer *layer, sFeckItemDef *def);

// feckdraw.c
void Feck_ClearDrawList(void);
void Feck_QueueItem(sFeckItem *item);
void Feck_Draw(void);
void Feck_PlaceQuad(sFeckSprite *sprite, float x, float y);
void Feck_PlaceTurnedQuad(sFeckSprite *sprite, float x, float y);

// Called by number: inputs of a layer
void Feck_InputUpDown(sFeckLayer *layer);
void Feck_InputLeftRight(sFeckLayer *layer);

// fefuncs.c
extern int   g_feTrack;            // the track that FE_UpdateTrack() shows, or below 0 for none
                                   // (invented name)
extern float g_fePulse;            // goes up and down between 0 and 1
extern float g_fePulseStep;        // its step

// Every function that the files call by number. What they take and return depends on the kind.
typedef void *sFeckFunction();                          // creates something, as a rule
typedef void sFeckInput();                              // input of a layer: sFeckLayerDef.input
extern sFeckFunction *g_feckFunctions[];

#endif
