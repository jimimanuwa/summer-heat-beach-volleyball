// vbfe.h -- the characters that the front end shows, and what starts and ends the game that g_setup describes
//
// The prefix is from the allocation tags "VB_FE_CharTerm", "VB_FE_Crunch" and "VB_FE_ClearSlot". The types
// take their names from the tags "Char Select Slots", "Char Select Player Info", "Char Select Info" and
// "Crunched Information". The other names are invented unless noted.

#ifndef VBFE_H
#define VBFE_H

#include "common.h"
#include "camera.h"
#include "cr.h"
#include "player.h"
#include "rdrmem.h"
#include "res.h"
#include "resdata.h"
#include "setup.h"
#include "shape.h"
#include "subskel.h"

#define CHAR_MAX_OUTFITS        12
#define CHAR_MAX_VARIANTS       5           // sets of textures for the same model
#define CHAR_MAX_ACCESSORIES    6
#define CHAR_MAX_EXTRAS         3           // animations of some sub skeletons
#define CHAR_SLOT_FILES         16

// An outfit is two characters: a model, '1' or '2', and one of its sets of textures, 'a' to 'e'
typedef struct {
    u8   numOutfits;
    char outfits[CHAR_MAX_OUTFITS][2];
} sCharOutfits;

// sCharSlot.state
enum {
    CHAR_SLOT_IDLE,
    CHAR_SLOT_READING,
    CHAR_SLOT_DECOMPRESSING,
    CHAR_SLOT_NEXT_FILE
};

// sCharSlot.step: what is being loaded and, in the low half, how far it is
#define CHAR_STEP_MASK          0x0000ffff
#define CHAR_STEP_OUTFIT        0x00010000
#define CHAR_STEP_BODY          0x00020000
#define CHAR_STEP_DONE          0x00040000

// Memory for the files of a body or of an outfit. They stay after use, until somebody needs the room.
typedef struct {
    u8         *memory;
    u8         *next;                       // the first free byte
    u32         size;
    int         isLoaded;
    int         numUsers;
    u32         lastUse;
    char        names[CHAR_SLOT_FILES][RES_NAME_SIZE];
    u32         numNames;
    u32         state;                      // CHAR_SLOT_...
    u32         step;                       // CHAR_STEP_...
    u32         request;
    u32         fileSize;
    sCrHeader  *file;                       // that is being decompressed
    int         character;
    int         model;                      // -1 in the slot of a body
} sCharSlot;

// What is in memory of each character. The array of outfits is shorter than VB_FE_CharInit() believes.
typedef struct {
    u8  unk0[0x18];
    int hasBody;
    int hasOutfits[5];                      // for each model
} sCharPlayerInfo;

// sCharSelect.flags: a bit for each of `accessories` that the character wears (invented names)
#define CHAR_ACCESSORY_4        0x10        // brings the next one with it, for some the other of a pair
#define CHAR_ACCESSORY_5        0x20

// The character that a player is choosing
typedef struct {
    sCharSlot   *body;
    sCharSlot   *outfit;
    int          character;                 // -1 if there is none
    s8           model;
    s8           variant;
    u8           flags;
    u8           unkF[0x11];
    sPlayerAnim  anim;
    sSubSkel     subSkels[SUBSKEL_MAX];
    sPlayerAnim  extraAnims[CHAR_MAX_EXTRAS];
    sSkelPose    pose;
    sCharacterInfo *stats;
    sSkel       *mainSkel;
    sSkin       *skin;
    sSkel       *skel;
    sSubSkelSet *subSkelSet;
    sRdrTexture *textures[CHAR_MAX_VARIANTS][32];
    u32          time;                      // of the last time it was asked for, or drawn
    int          newCharacter;              // these take the place of the others when they are loaded
    sCharSlot   *newBody;
    s8           newModel;
    sCharSlot   *newOutfit;
    s8           newVariant;
    int          animIndex;
    u8           newFlags;
    int          isRestarted;               // the sub skeletons have to start again
    u32          loadTime;                  // do not load before
    f32          brightness;                // from 0 to 1
    f32          brightnessStep;            // for each frame
    sShape      *accessories[CHAR_MAX_ACCESSORIES];
    u8           leftHand;                  // numbers of bones, from here on
    u8           rightHand;
    u8           head;
    u8           neck;
    u8           thorax;
    u8           leftHip;
    u8           rightHip;
    u8           rightShoulder;
    u8           leftShoulder;
    u8           leftRadius;
    u8           rightRadius;
    u8           upperBack;
    u8           lowerBack;
    u8           leftHumerus;
    u8           rightHumerus;
} sCharSelect;

extern sCharOutfits g_charOutfits[NUM_CHARACTERS];
extern sCharSelect *gaFEChar;               // one for each player
extern sCamera      gFERdrCam;               // looks at them

void VB_FE_CharInit(void);
void VB_FE_CharTerm(void);
void VB_FE_CharUpdate(u32 time);
void VB_FE_SetChar(int player, int character, u32 outfit, int animIndex, u8 flags, u32 time);
void VB_FE_DrawChar(u32 time, u32 player, const sMat33 *rotation, const sVec3 *position);
void VB_FE_DrawShape(u32 time, sShape *shape, const sMat33 *rotation, const sVec3 *position);
void VB_FE_LoadAnims(void);
void VB_FE_FreeAnims(void);
void VB_FE_PlayAnim(int player, int anim, u32 time, int unkArg3);

// Starts and ends what g_setup describes
void Setup_SetDefaults(void);
void Setup_Start(void);

// Builds the text menus that the front end replaced: see igmenu.h
void Setup_CreateMenus(void);

// Finds the numbers of the bones
void CharSelect_FindBones(sCharSelect *select);

#endif
