// vbfe.c -- the characters that the front end shows, and what starts and ends the game that g_setup describes
//
// "VB_FE_CharTerm", "VB_FE_Crunch" and "VB_FE_ClearSlot" are allocation tags. The other names are invented,
// or of the prototype: gFE..., gaFE..., gpFE..., VB_FE_CharInit, VB_FE_CharUpdate, VB_FE_SetChar,
// VB_FE_LoadAnims, and what is marked so.
//
// A character is a body and an outfit. Each goes into a slot of its own, which is filled file by file while
// the menu runs. VB_FE_UpdateCrunch() reads the packed files of every character beforehand, as far as memory
// goes.

#include "arcade.h"
#include "replay.h"
#include "vbfe.h"
#include "accessory.h"
#include "anim.h"
#include "cheat.h"
#include "feck.h"
#include "game.h"
#include "gamedraw.h"
#include "hud.h"
#include "house.h"
#include "igmenu.h"
#include "libc.h"
#include "light.h"
#include "mat.h"
#include "mem.h"
#include "profile.h"
#include "random.h"
#include "rdr.h"
#include "resdata.h"
#include "tour.h"
#include "vec.h"

#define MAX_CRUNCHED            210
#define CRUNCHED_SIZE           0x200b20    // of the memory that the packed files may use while the game runs
#define CRUNCHED_STOPPED        100         // sCrunchInfo.character when there is no more room
#define SLOT_SIZE               0xccccc
#define SLOT_KEEP_TIME          1000        // milliseconds in which nobody takes a slot that was in use
#define CHAR_KEEP_TIME          3000
#define CHAR_LOAD_DELAY         500
#define NUM_MODELS_SEEN         10          // sic: sCharPlayerInfo has room for 5
#define FADE_STEP               0.2f
#define NUM_IDLE_ANIMS          3
#define BLEND_FRAMES            20
#define ANIMS_OF_CHARACTERS     6           // in each of two files
#define EXTRA_ANIMS             2           // index in animFiles
#define NUM_ANIM_ARCHIVES       3
#define SAME_FILE_SIZE          100         // what the files that are unpacked here are said to take
#define UNPACK_BYTES            0x40000     // in each update
#define RESTART_TIME            50          // milliseconds without being drawn
#define NUM_SLOT_TYPES          2

typedef struct {
    u32         size;
    u32         count;
    const char *tag;
} sCharSlotType;

// Packed files that are in memory
typedef struct {
    u8          *memory;
    u8          *next;                      // the first free byte
    u8          *end;
    sResArchive *archives[MAX_CRUNCHED];
    char         names[MAX_CRUNCHED][16];
    u32          numArchives;
    u8          *ownMemory;
    u8          *ownMemoryEnd;
    u8           state;                     // CRUNCH_...
    u32          request;
    u32          character;                 // the next one
} sCrunchInfo;

enum {
    CRUNCH_OFF,
    CRUNCH_FIRST,                           // in memory that the game will want back
    CRUNCH_SECOND
};

#define ALL_OUTFITS     { "1a", "1b", "1c", "1d", "1e", "2a", "2b", "2c", "2d", "2e" }

sCharOutfits g_charOutfits[NUM_CHARACTERS] = {
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 10, ALL_OUTFITS },
    { 1, { "1a" } },
    { 1, { "1a" } },
    { 1, { "1a" } },
    { 1, { "1a" } },
    { 1, { "1a" } },
    { 2, { "1a", "2a" } },
    { 2, { "1a", "2a" } }
};

static sCharSlotType slotTypes[NUM_SLOT_TYPES] = {
    { SLOT_SIZE, 5, "Slot: Characters Basic" },
    { SLOT_SIZE, 5, "Slot: Character Costumes" }
};

// VB_FE_CharInit() gives it length 1
sVec3 g_feLightDirection = { 1187.54126f, -8742.47754f, 11133.9609f };
sVec3 gFELightPos = { -11.8754129f, 87.4247742f, -111.33961f };
sFeckColor gFELightCol = { 255, 235, 202, 255 };  // nothing uses it, as in the prototype (prototype name)
static u32 s_forcedAccessories = 0;         // added to sCharSelect.flags when a character is drawn; never
                                            // written: none (invented name)

sSetup g_setup;
sCamera gFERdrCam;
sAnimEntry *gaFEAnimInfo[NUM_ANIM_ARCHIVES];    // animations of women, of men, and of hands and faces
sRdrMemSizes g_charMemSizes;                // of what VB_FE_UpdateSelect() has just loaded (invented name)
sRdrMemSizes g_maxCharMemSizes;             // the largest numSkin, numColors and numTexGen so far, which
                                            // nothing uses (invented name)

sCharSelect *gaFEChar;
u32 g_charUpdateTime;                       // the time that VB_FE_CharUpdate() was given last (invented name)
sCharSlot *gaFESlot;                        // an array of g_numCharSlots, for bodies and outfits
                                            // (prototype name)
sCharPlayerInfo *gaFEPlayer;                // one for each character, and not for each player
                                            // (prototype name)
sCrunchInfo *gpFECrunchedData;              // the packed files that are in memory (prototype name)
u32 g_numCharSlots;                         // the sum of slotTypes[].count (invented name)
sIgMenu *gpTutorialDifficultyMenu;
sIgMenu *gpTutorialMenu;
sIgMenu *gpMiniGameMenu;

static void VB_FE_UpdateCrunch(void);
static void VB_FE_PlayExtraAnim(int player, int anim, int part);
static void VB_FE_ClearSlots(void);
static sCharSlot *VB_FE_FindSlot(int character, int model);
static sCharSlot *VB_FE_TakeSlot(u32 size);
static void VB_FE_Request(u32 time, int character, s8 model, int player);
static void VB_FE_UpdateSelect(int player, u32 time);
static void VB_FE_LoadBody(int character, int player);
static void VB_FE_LoadAccessories(int character, int player);
static void VB_FE_LoadOutfit(int character, s8 model, int player);
static int  VB_FE_ReadCrunched(sCharSlot *slot, const char *name);
static int  VB_FE_ReadFile(sCharSlot *slot, const char *name, const char *path);
static int  VB_FE_UpdateSlot(sCharSlot *slot);
static void VB_FE_ReadBodyFile(int character, const char *name, sCharSlot *slot);
static void VB_FE_ReadOutfitFile(int character, int model, const char *name, sCharSlot *slot);
static void VB_FE_ReadNextFile(sCharSlot *slot);
static int  VB_FE_GetVariant(int character, s8 model, int index);
static void func_001301F8(void);
static void VB_FE_ClearSlot(sCharSlot *slot);
static void VB_FE_SetUpSubSkels(sCharSelect *select, sSubSkelSet *set);
static void VB_FE_PoseSubSkel(u32 time, sSkelPose *pose, sSubSkel *subSkel, int part, int player);
static sIgMenu *Setup_CreateMiniGameMenu(void);
static sIgMenu *Setup_CreateLevelMenu(void);
static sIgMenu *Setup_CreateTrainingMenu(void);

// Not in a `do { } while (0)`: that changes the code of VB_FE_SetChar()
#define RELEASE_SLOT(slot)          \
    if (slot) {                     \
        (slot)->numUsers--;         \
        (slot) = NULL;              \
    }

static inline sMemHeap *Mem_GetHeap(void) {
    return &g_mem.heaps[g_mem.current];
}

/* Takes the memory for the characters of the front end. */
void VB_FE_CharInit(void) {
    // MATCH-PENDING: where the 0 comes from that the search for the largest free block starts with is not
    // known. Retail copies `size` to the index and compares it with numFree: its compiler learned only late
    // that `size` was 0. A plain `size = 0;` is folded too early (97.57%). The bytes ask for one operation
    // whose result is always 0, on a value that one instruction reads: a small global, g_mem.numHeaps or a
    // member of the heap. The stand-in below is such a one, an `if` whose two ways leave 0. The prototype
    // calls Mem_GetFree(NULL, &memFree) here. Its body as an inline does not give the 0 (92.01% at best), and
    // neither does an assertion that is switched off.
    sVec3 pos = { 0.0f, 0.0f, -10.0f };
    sMat33 rot;
    u32 i;
    u32 j;
    u32 slot;
    u32 size;

    memset(&g_maxCharMemSizes, 0, sizeof(g_maxCharMemSizes));
    Mem_SetHeap(gMemMainHeap);
    g_numCharSlots = 0;
    for (i = 0; i < NUM_SLOT_TYPES; i++) {
        g_numCharSlots += slotTypes[i].count;
    }
    gpFECrunchedData = Mem_Malloc(sizeof(sCrunchInfo), "Crunched Information");
    gaFESlot = Mem_Malloc(g_numCharSlots * sizeof(sCharSlot), "Char Select Slots");
    gaFEPlayer = Mem_Malloc(NUM_CHARACTERS * sizeof(sCharPlayerInfo), "Char Select Player Info");
    gaFEChar = Mem_Malloc(MAX_PLAYERS * sizeof(sCharSelect), "Char Select Info");
    memset(gaFEPlayer, 0, NUM_CHARACTERS * sizeof(sCharPlayerInfo));
    memset(gaFEChar, 0, MAX_PLAYERS * sizeof(sCharSelect));

    slot = 0;
    for (i = 0; i < NUM_SLOT_TYPES; i++) {
        sCharSlotType *type = &slotTypes[i];

        for (j = 0; j < type->count; j++) {
            gaFESlot[slot].next = gaFESlot[slot].memory = Mem_Malloc(type->size, type->tag);
            gaFESlot[slot].size = type->size;
            gaFESlot[slot].numUsers = 0;
            gaFESlot[slot].step = 0;
            gaFESlot[slot].state = CHAR_SLOT_IDLE;
            gaFESlot[slot].lastUse = 0;
            gaFESlot[slot].model = -1;
            gaFESlot[slot].character = -1;
            gaFESlot[slot].numNames = 0;
            gaFESlot[slot].isLoaded = FALSE;
            slot++;
        }
    }
    for (i = 0; i < NUM_CHARACTERS; i++) {
        gaFEPlayer[i].hasBody = FALSE;
        for (j = 0; j < NUM_MODELS_SEEN; j++) {
            gaFEPlayer[i].hasOutfits[j] = FALSE;
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        gaFEChar[i].character = -1;
        gaFEChar[i].model = -1;
        gaFEChar[i].variant = -1;
        gaFEChar[i].newCharacter = -1;
        gaFEChar[i].newModel = -1;
        gaFEChar[i].body = NULL;
        gaFEChar[i].outfit = NULL;
        gaFEChar[i].newBody = NULL;
        gaFEChar[i].newOutfit = NULL;
        VB_FE_PlayExtraAnim(i, ANIM_LEFT_HAND_RELAX1, 0);
        VB_FE_PlayExtraAnim(i, ANIM_RIGHT_HAND_RELAX1, 1);
        VB_FE_PlayExtraAnim(i, ANIM_FACE_TEST, 2);
    }
    Mat33_SetIdentity(&rot);
    Camera_Init(&gFERdrCam);
    Camera_SetTransform(&gFERdrCam, &rot, &pos);

    size = 0;
    if (g_mem.numHeaps) {                   // stand-in: see above
        size = 0;
    }
    {
        sMemHeap *heap = Mem_GetHeap();     // the largest free block
        u32 block;

        for (block = size; block < heap->numFree; block++) {
            if (size < heap->free[block].size) {
                size = heap->free[block].size;
            }
        }
    }
    size = (size - 100 + 15) / 16 * 16;
    gpFECrunchedData->ownMemory = Mem_Malloc(size, "Crunched Players (Max Memory)");
    gpFECrunchedData->ownMemoryEnd = gpFECrunchedData->ownMemory + size;
    VB_Res_UnloadFE();
    Load_UnloadLevelPictures();
    gpFECrunchedData->memory = (u8 *)g_replays.states;
    gpFECrunchedData->next = (u8 *)g_replays.states;
    gpFECrunchedData->end = (u8 *)g_replays.states + CRUNCHED_SIZE;
    gpFECrunchedData->state = CRUNCH_FIRST;
    gpFECrunchedData->character = 0;
    gpFECrunchedData->request = 0;
    gpFECrunchedData->numArchives = 0;
    Vec3_NormalizeFast(&g_feLightDirection);
}

/* Reads the packed files of the next character that may be chosen, one at a time. */
static void VB_FE_UpdateCrunch(void) {
    static u32 archiveSize;
    char path[128];

    if (gpFECrunchedData->state == CRUNCH_OFF) {
        return;
    }
    if (gpFECrunchedData->request == 0) {
        u32 size;

        while (gpFECrunchedData->character < NUM_CHARACTERS
               && !((1 << gpFECrunchedData->character) & g_setup.characters)) {
            gpFECrunchedData->character++;
        }
        if (gpFECrunchedData->character >= NUM_CHARACTERS) {
            gpFECrunchedData->state = CRUNCH_OFF;
            gpFECrunchedData->character = CRUNCHED_STOPPED;
            return;
        }
        sprintf(gpFECrunchedData->names[gpFECrunchedData->numArchives], "p%d_fe.all",
                gpFECrunchedData->character);
        sprintf(path, "\\res\\players\\player%d\\", gpFECrunchedData->character);
        size = gpFECrunchedData->end - gpFECrunchedData->next;
        gpFECrunchedData->request = Res_QueueLoadTo(gpFECrunchedData->next, 0,
                                                    gpFECrunchedData->names[gpFECrunchedData->numArchives],
                                                    path, size, 0, &archiveSize, NULL,
                                                    RES_QUEUE_ADD | RES_QUEUE_ARCHIVE);
    } else if (Res_IsRequestDone(gpFECrunchedData->request)) {
        gpFECrunchedData->request = 0;
        if (Res_IsLoaded(gpFECrunchedData->names[gpFECrunchedData->numArchives])) {
            gpFECrunchedData->archives[gpFECrunchedData->numArchives] =
                Res_Load(gpFECrunchedData->names[gpFECrunchedData->numArchives], NULL, 0, NULL,
                         "Crunched Player");
            gaFEPlayer[gpFECrunchedData->character].hasBody = TRUE;
            gaFEPlayer[gpFECrunchedData->character].hasOutfits[0] = TRUE;
            gpFECrunchedData->numArchives++;
            gpFECrunchedData->character++;
            gpFECrunchedData->next += archiveSize;
        } else if (gpFECrunchedData->state == CRUNCH_FIRST) {
            gpFECrunchedData->state = CRUNCH_SECOND;
            gpFECrunchedData->memory = gpFECrunchedData->ownMemory;
            gpFECrunchedData->next = gpFECrunchedData->ownMemory;
            gpFECrunchedData->end = gpFECrunchedData->ownMemoryEnd;
        } else {
            gpFECrunchedData->state = CRUNCH_OFF;
            gpFECrunchedData->character = CRUNCHED_STOPPED;
        }
    }
}

/* Gives back what VB_FE_CharInit() took, but for sCrunchInfo.ownMemory when it was never used: that is for
   Mem_ResetHeap(). (prototype name) */
void VB_FE_CharTerm(void) {
    u32 i;

    if (gaFESlot == NULL) {
        return;
    }
    Res_FinishRequest();
    VB_FE_ClearSlots();
    for (i = 0; i < g_numCharSlots; i++) {
        gaFESlot[i].numUsers = 0;
        VB_FE_ClearSlot(&gaFESlot[i]);
        Mem_Free(gaFESlot[i].memory);
        gaFESlot[i].memory = NULL;
        gaFESlot[i].next = NULL;
    }
    if (gpFECrunchedData->request) {
        Res_WaitStream();
    }
    for (i = 0; i < gpFECrunchedData->numArchives; i++) {
        Res_ForgetArchive(Res_Load(gpFECrunchedData->names[i], NULL, 0, NULL, "VB_FE_CharTerm"));
        Res_Forget(gpFECrunchedData->names[i]);
    }
    if (gpFECrunchedData->memory && gpFECrunchedData->memory != (u8 *)g_replays.states) {
        Mem_Free(gpFECrunchedData->memory);
    }
    gpFECrunchedData->memory = NULL;
    if (gaFESlot) {
        Mem_Free(gaFESlot);
    }
    gaFESlot = NULL;
    if (gaFEPlayer) {
        Mem_Free(gaFEPlayer);
    }
    gaFEPlayer = NULL;
    if (gaFEChar) {
        Mem_Free(gaFEChar);
    }
    gaFEChar = NULL;
    if (gpFECrunchedData) {
        Mem_Free(gpFECrunchedData);
    }
    gpFECrunchedData = NULL;
}

/* Goes on with what is being loaded, and brings in what is ready. (prototype name) */
void VB_FE_CharUpdate(u32 time) {
    u32 i;

    g_charUpdateTime = time;
    if (gaFESlot) {
        Res_Update();
        Cr_Update(UNPACK_BYTES);
        VB_FE_UpdateCrunch();
        for (i = 0; i < g_numCharSlots; i++) {
            VB_FE_UpdateSlot(&gaFESlot[i]);
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            VB_FE_UpdateSelect(i, time);
        }
        func_001301F8();
    }
}

/* Asks for a character, or for none with -1. The one before is drawn until the new one is loaded. (prototype
   name) */
void VB_FE_SetChar(int player, int character, u32 outfit, int animIndex, u8 flags, u32 time) {
    s8 model;
    s8 variant;

    if (character >= 0) {
        outfit %= g_charOutfits[character].numOutfits;
    } else {
        outfit = 0;
    }
    if (flags & CHAR_ACCESSORY_4) {
        flags |= CHAR_ACCESSORY_5;
    }
    model = g_charOutfits[character].outfits[outfit][0];        // sic: also when there is no character
    variant = g_charOutfits[character].outfits[outfit][1];
    if (character == -1) {
        RELEASE_SLOT(gaFEChar[player].newBody);
        RELEASE_SLOT(gaFEChar[player].newOutfit);
        RELEASE_SLOT(gaFEChar[player].body);
        RELEASE_SLOT(gaFEChar[player].outfit);
        gaFEChar[player].character = -1;
        gaFEChar[player].model = -1;
        gaFEChar[player].flags = 0;
        gaFEChar[player].newCharacter = -1;
        gaFEChar[player].newModel = -1;
        gaFEChar[player].newFlags = 0;
    } else {
        if (gaFEChar[player].newCharacter != character) {
            if (gaFEChar[player].newCharacter != -1) {
                RELEASE_SLOT(gaFEChar[player].newBody);
                gaFEChar[player].newCharacter = -1;
                RELEASE_SLOT(gaFEChar[player].newOutfit);
                gaFEChar[player].newModel = -1;
            }
            gaFEChar[player].time = time;
            if (gaFEChar[player].character != character) {
                VB_FE_Request(time, character, -1, player);
            } else {
                RELEASE_SLOT(gaFEChar[player].newBody);
                gaFEChar[player].newCharacter = -1;
                RELEASE_SLOT(gaFEChar[player].newOutfit);
                gaFEChar[player].newModel = -1;
                gaFEChar[player].brightness = 0.0f;
                gaFEChar[player].brightnessStep = FADE_STEP;
            }
        }
        if (gaFEChar[player].newModel != model) {
            if (gaFEChar[player].newModel != -1) {
                RELEASE_SLOT(gaFEChar[player].newOutfit);
            }
            gaFEChar[player].time = time;
            if (gaFEChar[player].model != model || gaFEChar[player].character != character) {
                VB_FE_Request(time, character, model, player);
                gaFEChar[player].newVariant = variant;
                gaFEChar[player].animIndex = animIndex;
                gaFEChar[player].newFlags = flags;
                gaFEChar[player].loadTime = time + CHAR_LOAD_DELAY;
                gaFEChar[player].brightnessStep = -FADE_STEP;
            }
            gaFEChar[player].variant = variant;
            gaFEChar[player].flags = flags;
        }
        func_001301F8();
    }
}

/* Draws the character of a player. Does nothing until its body and its outfit are loaded. */
void VB_FE_DrawChar(u32 time, u32 player, const sMat33 *rotation, const sVec3 *position) {
    sCharSelect *select = &gaFEChar[player];
    sMat33 identity;
    sSkin *skin;
    sSkel *skel;
    u32 i;

    if (select->body == NULL || select->outfit == NULL) {
        return;
    }
    if (select->time < time - RESTART_TIME) {
        select->isRestarted = TRUE;
    }
    select->time = time;
    Camera_Use(&gFERdrCam);
    Mat33_SetIdentity(&identity);
    if (player < MAX_PLAYERS && gaFEChar[player].character >= 0) {
        s8 variant = select->variant;

        if (select->stats) {
            Lights_SetColors(select->stats->lights);
        } else {
            Lights_SetColors(g_defaultLights);
        }
        Vec3_ScaleBy(&g_rdr.lights->colors[0], select->brightness);
        Vec3_ScaleBy(&g_rdr.lights->colors[1], select->brightness);
        Vec3_ScaleBy(&g_rdr.lights->colors[2], select->brightness);
        Vec3_ScaleBy(&g_rdr.lights->colors[3], select->brightness);
        select->body->lastUse = time;
        select->outfit->lastUse = time;
        skin = select->skin;
        skel = select->skel;
        skin->textures = select->textures[variant - 'a'];
        if (gaFEChar[player].anim.layers[0].state.anim == NULL) {
            for (i = 0; i < skel->numBones; i++) {
                Mat33_Copy(&gaFEChar[player].pose.rot[i], rotation);
                Vec3_Add(&gaFEChar[player].pose.pos[i], &skel->bones[i].pos, position);
            }
            gaFEChar[player].pose.numBones = skel->numBones;
        } else {
            VB_Anim_SetRot(&gaFEChar[player].anim, rotation);
            Vec3_Copy(&gaFEChar[player].anim.layers[0].position, position);
            Vec3_Copy(&gaFEChar[player].anim.layers[1].position, position);
            VB_Anim_Output(&gaFEChar[player].anim, time, FALSE, TRUE);
            for (i = 0; i < SUBSKEL_MAX; i++) {
                sSubSkel *subSkel = &gaFEChar[player].subSkels[i];

                if (gaFEChar[player].isRestarted && subSkel->system) {
                    VB_Plyr_ResetPtlSys(subSkel, &gaFEChar[player].pose.pos[subSkel->parentBone],
                                        &gaFEChar[player].pose.rot[subSkel->parentBone], time);
                }
                VB_FE_PoseSubSkel(time, &gaFEChar[player].pose, subSkel, i, player);
            }
            gaFEChar[player].pose.numBones = skel->numBones;
        }
        gaFEChar[player].isRestarted = FALSE;
        Skin_Draw(skin, &gaFEChar[player].pose, skel);
        CharSelect_DrawAccessories(&gaFEChar[player], gaFEChar[player].flags | s_forcedAccessories);
    }
    Lights_SetColors(g_defaultLights);
}

/* Draws a shape with the lights of the front end. */
void VB_FE_DrawShape(u32 time, sShape *shape, const sMat33 *rotation, const sVec3 *position) {
    sVec3 direction = { -g_feLightDirection.x, -g_feLightDirection.y, -g_feLightDirection.z };

    Rdr_LightSet(0, &direction, 127, 120, 100);
    Rdr_LightSet(1, &g_feLightDirection, 64, 60, 50);
    Vec3_Copy(&g_sun.position, &gFELightPos);
    Vec3_Copy(&g_sun.direction, &g_feLightDirection);
    g_sun.red = 127.0f;
    g_sun.green = 120.0f;
    g_sun.blue = 100.0f;
    Camera_Use(&gFERdrCam);
    Rdr_ShapeRender(shape, rotation, position);
}

const char *g_feAnimArchiveNames[NUM_ANIM_ARCHIVES] = { "sfanim.all", "smanim.all", "extanim.all" };

/* Loads the animations of the characters of the front end. */
void VB_FE_LoadAnims(void) {
    char path[128];
    void *phys;
    sAnimFile *file;
    sAnimEntry *entries;
    sAnimArchive *entry;
    sResArchive *archive;
    u32 i;

    Mem_SetHeap(gMemMainHeap);
    strcpy(path, "\\res\\players\\");
    Res_SetPath(path);
    for (i = 0; i < NUM_ANIM_ARCHIVES; i++) {
        entry = &gVBResMgr.animArchives[i];
        archive = Res_LoadArchive(g_feAnimArchiveNames[i], NULL, 0);
        if (archive) {
            entry->archive = archive;
            entry->numFiles = archive->numEntries;
        }
    }

    {
        int index = 0;
        sAnimState state;

        file = Res_Load("selectanims.eab", NULL, 0, &phys, "selectanims.eab");
        gaFEAnimInfo[SEX_WOMAN] = (sAnimEntry *)((u32)file + file->entries);
        entries = gaFEAnimInfo[SEX_WOMAN];
        for (i = 0; i != ANIMS_OF_CHARACTERS; i++, index++) {
            sAnim *anim;

            entries[i].index = index;
            if (!(entries[i].flags & ANIM_ABSENT)) {
                entries[i].data = Res_Load(entries[i].name, NULL, 0, &phys, entries[i].name);
                gVBResMgr.anims[index] = entries[i].data;
                anim = entries[i].data;
                AnimState_Init(&state, anim, NULL);
                Anim_MoveToOrigin(anim);
                if (AnimEntry_IsInPlace(&entries[i])) {
                    Anim_StayInPlace(anim);
                }
            }
        }

        index = 0;                          // sic: the men take the place of the women
        file = Res_Load("selectmale.eab", NULL, 0, &phys, "selectmale.eab");
        gaFEAnimInfo[SEX_MAN] = (sAnimEntry *)((u32)file + file->entries);
        entries = gaFEAnimInfo[SEX_MAN];
        for (i = 0; i != ANIMS_OF_CHARACTERS; i++, index++) {
            sAnim *anim;

            entries[i].index = index;
            if (!(entries[i].flags & ANIM_ABSENT)) {
                entries[i].data = Res_Load(entries[i].name, NULL, 0, &phys, entries[i].name);
                gVBResMgr.anims[index] = entries[i].data;
                anim = entries[i].data;
                AnimState_Init(&state, anim, NULL);
                Anim_MoveToOrigin(anim);
                if (AnimEntry_IsInPlace(&entries[i])) {
                    Anim_StayInPlace(anim);
                }
            }
        }

        file = Res_Load("extAnim.eab", NULL, 0, &phys, "extAnim.eab");
        gaFEAnimInfo[EXTRA_ANIMS] = (sAnimEntry *)((u32)file + file->entries);
        entries = gaFEAnimInfo[EXTRA_ANIMS];
        for (i = 0; i != NUM_EXTRA_ANIMS; i++, index++) {
            sAnim *anim;

            entries[i].index = index;
            if (!(entries[i].flags & ANIM_ABSENT)) {
                entries[i].data = Res_Load(entries[i].name, NULL, 0, &phys, entries[i].name);
                gVBResMgr.anims[index] = entries[i].data;
                anim = entries[i].data;
                AnimState_Init(&state, anim, NULL);
                Anim_SetRoot(anim, &g_vec3Zero, &g_mat33Identity);
            }
        }
    }
}

/* Frees the archives that VB_FE_LoadAnims() loaded; all of them must be loaded. gaFEAnimInfo and
   gVBResMgr.anims still point to what was in them, and the main heap stays in use. */
void VB_FE_FreeAnims(void) {
    sAnimArchive *entry;
    u32 i;

    Mem_SetHeap(gMemMainHeap);
    for (i = 0; i < NUM_ANIM_ARCHIVES; i++) {
        entry = &gVBResMgr.animArchives[i];
        Res_FreeArchive(entry->archive);
        entry->archive = NULL;
    }
}

/* Starts an animation of the character of a player, if it has none. In any case its sub skeletons start
   again. Nobody calls it. */
void VB_FE_PlayAnim(int player, int anim, u32 time, int unkArg3) {
    sMat33 rotation;
    sAnimEntry *entries = gaFEAnimInfo[gaFEChar[player].stats->sex];
    sAnim *data = entries[anim].data;

    Mat33_SetIdentity(&rotation);
    if (gaFEChar[player].anim.layers[0].state.anim == NULL) {
        VB_Anim_Set(&gaFEChar[player].anim, &entries[anim], time, 0, 15, &g_vec3Zero, &rotation,
                    !unkArg3, data->framesPerSecond);       // if not 0, it does not cut into another change
    }
    gaFEChar[player].isRestarted = TRUE;
}

/* Starts an animation of a hand or of the face. */
static void VB_FE_PlayExtraAnim(int player, int anim, int part) {
    gaFEChar[player].extraAnims[part].skel = gaFEChar[player].subSkels[part].skel;
    VB_Anim_Construct(&gaFEChar[player].extraAnims[part], &gaFEAnimInfo[EXTRA_ANIMS][anim], 0);
}

/* Empties every slot that is full. */
static void VB_FE_ClearSlots(void) {
    u32 i;

    if (gaFESlot) {
        for (i = 0; i < g_numCharSlots; i++) {
            if (gaFESlot[i].isLoaded) {
                gaFESlot[i].numUsers = 0;
                VB_FE_ClearSlot(&gaFESlot[i]);
            }
        }
    }
}

/* The slot of a body, if `model` is -1, or of an outfit. NULL if it is in none. */
static sCharSlot *VB_FE_FindSlot(int character, int model) {
    u32 i;

    for (i = 0; i < g_numCharSlots; i++) {
        if (gaFESlot[i].character == character && gaFESlot[i].model == model) {
            return &gaFESlot[i];
        }
    }
    return NULL;
}

/* Empties the slot that has been out of use for longest. Returns NULL if there is none, or if that one was in
   use less than SLOT_KEEP_TIME ago. */
static sCharSlot *VB_FE_TakeSlot(u32 size) {
    sCharSlot *slot = NULL;
    u32 oldest = g_charUpdateTime;
    u32 i;

    for (i = 0; i < g_numCharSlots; i++) {
        if (gaFESlot[i].numUsers == 0 && gaFESlot[i].size == size && gaFESlot[i].lastUse < oldest) {
            oldest = gaFESlot[i].lastUse;
            slot = &gaFESlot[i];
        }
    }
    if (oldest > g_charUpdateTime - SLOT_KEEP_TIME) {
        return NULL;
    }
    if (slot) {
        VB_FE_ClearSlot(slot);
    }
    return slot;
}

/* Asks for an outfit, or for a body if `model` is -1. */
static void VB_FE_Request(u32 time, int character, s8 model, int player) {
    if (model != -1) {
        gaFEChar[player].newModel = model;
    } else {
        gaFEChar[player].newCharacter = character;
    }
    VB_FE_UpdateSelect(player, time);
}

/* Loads what a player asked for, and changes to it when it is ready. A body has to wait while another player
   shows the same character. Lets the character go if it has not been drawn for CHAR_KEEP_TIME, fades it, and
   chooses its next animation when one is ending. */
static void VB_FE_UpdateSelect(int player, u32 time) {
    sCharSelect *select = &gaFEChar[player];
    sRdrMemSizes *sizes = &g_charMemSizes;
    sRdrMemSizes *maxSizes = &g_maxCharMemSizes;
    sAnimEntry *entry;
    u32 i;

    memset(sizes, 0, sizeof(*sizes));
    if (time > CHAR_KEEP_TIME && select->time < time - CHAR_KEEP_TIME
        && (select->character != -1 || select->newCharacter != -1)) {
        RELEASE_SLOT(select->newBody);
        RELEASE_SLOT(select->newOutfit);
        RELEASE_SLOT(select->body);
        RELEASE_SLOT(select->outfit);
        select->character = -1;
        select->model = -1;
        select->flags = 0;
        select->newCharacter = -1;
        select->newModel = -1;
        select->newFlags = 0;
        select->time = time;
    } else {
        if (select->brightnessStep > 0.0f) {
            if (select->brightness + select->brightnessStep < 1.0f) {
                select->brightness += select->brightnessStep;
            } else {
                select->brightness = 1.0f;
                select->brightnessStep = 0.0f;
            }
        }
        if (select->brightnessStep < 0.0f) {
            if (select->brightness + select->brightnessStep > 0.0f) {
                select->brightness += select->brightnessStep;
            } else {
                select->brightness = 0.0f;
                select->brightnessStep = 0.0f;
            }
        }
        if (select->newCharacter != -1 && select->newBody == NULL) {
            if (select->newCharacter >= gpFECrunchedData->character) {
                return;
            }
            for (i = 0; i < MAX_PLAYERS; i++) {
                if (i != player && gaFEChar[i].character == select->newCharacter) {
                    return;
                }
            }
            if (select->loadTime > g_charUpdateTime) {
                return;
            }
            select->newBody = VB_FE_FindSlot(select->newCharacter, -1);
            if (select->newBody == NULL) {
                select->newBody = VB_FE_TakeSlot(SLOT_SIZE);
                if (select->newBody == NULL) {
                    return;
                }
                select->newBody->character = select->newCharacter;
                select->newBody->model = -1;
                select->newBody->step = CHAR_STEP_BODY;
                select->newBody->state = CHAR_SLOT_NEXT_FILE;
            }
            select->newBody->numUsers++;
        }
        if (select->newModel != -1) {
            if (select->newOutfit == NULL) {
                if (select->newCharacter == -1) {
                    select->newOutfit = VB_FE_FindSlot(select->character, select->newModel);
                } else {
                    select->newOutfit = VB_FE_FindSlot(select->newCharacter, select->newModel);
                }
                if (select->newOutfit == NULL) {
                    select->newOutfit = VB_FE_TakeSlot(SLOT_SIZE);
                    if (select->newOutfit == NULL) {
                        return;
                    }
                    select->newOutfit->character = select->newCharacter;
                    if (select->newOutfit->character == -1) {
                        select->newOutfit->character = select->character;
                    }
                    select->newOutfit->model = select->newModel;
                    select->newOutfit->step = CHAR_STEP_OUTFIT;
                    select->newOutfit->state = CHAR_SLOT_NEXT_FILE;
                }
                select->newOutfit->numUsers++;
            } else if (select->newOutfit->isLoaded) {
                if (select->newBody) {
                    if (!select->newBody->isLoaded) {
                        return;
                    }
                    select->newBody->state = CHAR_SLOT_IDLE;
                    select->newBody->step = 0;
                    if (select->body) {
                        select->body->numUsers--;
                    }
                    select->body = select->newBody;
                    select->newBody = NULL;
                    select->character = select->newCharacter;
                    select->newCharacter = -1;
                    VB_FE_LoadBody(select->character, player);
                    VB_FE_LoadAccessories(select->character, player);
                    entry = &gaFEAnimInfo[gaFEChar[player].stats->sex][select->animIndex];
                    gaFEChar[player].anim.skel = gaFEChar[player].mainSkel;
                    gaFEChar[player].anim.pose = &gaFEChar[player].pose;
                    VB_Anim_Construct(&gaFEChar[player].anim, entry, g_charUpdateTime);
                    VB_Anim_ChangeRate(&gaFEChar[player].anim, entry->data->framesPerSecond,
                                       g_charUpdateTime);
                }
                select->newOutfit->state = CHAR_SLOT_IDLE;
                select->newOutfit->step = 0;
                if (select->outfit) {
                    select->outfit->numUsers--;
                }
                select->outfit = select->newOutfit;
                select->newOutfit = NULL;
                select->model = select->newModel;
                select->variant = select->newVariant;
                select->newModel = -1;
                select->newVariant = -1;
                VB_FE_LoadOutfit(select->character, select->model, player);
                select->isRestarted = TRUE;
                select->brightnessStep = 0.1f;
            }
        }
    }
    if (select->character != -1) {
        if (Anim_IsEnding(&gaFEChar[player].anim, g_charUpdateTime, BLEND_FRAMES + 1)) {
            int sex = gaFEChar[player].stats->sex;
            sAnimEntry *current = &gaFEAnimInfo[sex][select->animIndex];
            int anim;

            do {
                anim = Random_GetUnsignedRange(0, NUM_IDLE_ANIMS - 1);
            } while (anim == current->index);
            VB_Anim_Set(&gaFEChar[player].anim, &gaFEAnimInfo[sex][anim], g_charUpdateTime, 0, BLEND_FRAMES,
                        &gaFEChar[player].anim.layers[0].position,
                        &gaFEChar[player].anim.layers[0].rotation, FALSE, PLAYER_ANIM_RATE);
        }
    }
    if (maxSizes->numSkin < sizes->numSkin) {
        maxSizes->numSkin = sizes->numSkin;
    }
    if (maxSizes->numColors < sizes->numColors) {
        maxSizes->numColors = sizes->numColors;
    }
    if (maxSizes->numTexGen < sizes->numTexGen) {
        maxSizes->numTexGen = sizes->numTexGen;
    }
}

/* Finds what the body of a character brought, when all of it is in memory. */
static void VB_FE_LoadBody(int character, int player) {
    sCharSelect *select = &gaFEChar[player];
    char name[128];

    sprintf(name, "player%dstats.dat", character);
    select->stats = Res_Load(name, NULL, 0, NULL, "Construct Players");
    if (select->stats->sex == SEX_MAN) {
        select->mainSkel = Res_Load("skel_m_body.skl", NULL, 0, NULL, "MainSkeleton");
    } else {
        select->mainSkel = Res_Load("skel_f_body.skl", NULL, 0, NULL, "MainSkeleton");
    }
    CharSelect_FindBones(select);
}

/* Finds the shapes that go with a character, and sets them up, when their file is in memory. The files of
   the characters 14 to 20 are empty. */
static void VB_FE_LoadAccessories(int character, int player) {
    sCharSelect *select = &gaFEChar[player];
    char name[128];
    void *phys;
    sRdrMemSizes *sizes = &g_charMemSizes;
    sResArchive *archive;
    u32 num = 0;
    u32 i;

    sprintf(name, "p%d_as.all", character);
    archive = Res_Load(name, NULL, 0, NULL, name);
    if (archive) {
        for (i = 0; i < archive->numEntries; i++) {
            const char *fileName = archive->entries[i].name;

            if (strstr(fileName, ".shp")) {
                select->accessories[num] = Res_Load(fileName, NULL, 0, &phys, fileName);
                Load_RenameShapeTextures(select->accessories[num], archive, NULL);
                Rdr_ShapeConstruct(select->accessories[num], phys);
                Shape_AddSize(select->accessories[num], sizes);
                num++;
            }
        }
        // sic: it goes on from the number of files, and not of shapes, so the last places may keep a shape of
        // the character before
        for (; i < CHAR_MAX_ACCESSORIES - 1; i++) {
            select->accessories[num++] = NULL;
        }
    }
}

/* Finds what an outfit of a character brought (the model, its skeletons and its textures) and sets it up,
   when all of it is in memory. */
static void VB_FE_LoadOutfit(int character, s8 model, int player) {
    sCharSelect *select = &gaFEChar[player];
    char name[64];
    sRdrMemSizes *sizes = &g_charMemSizes;
    sResArchive *headArchive;
    sSubSkelSet *subSkelSet;
    int variant;
    int i;

    sprintf(name, "p%d_h.all", character);
    headArchive = Res_Load(name, NULL, 0, NULL, name);
    sprintf(name, "%c_player%d.skn", model, character);
    select->skin = Res_Load(name, NULL, 0, NULL, name);
    sprintf(name, "%c_player%d.skl", model, character);
    select->skel = Res_Load(name, NULL, 0, NULL, "Extended Skel");
    sprintf(name, "%c_player%d.ess", model, character);
    subSkelSet = Res_Load(name, NULL, 0, NULL, "Sub Skel Set");
    select->subSkelSet = subSkelSet;
    SubSkelSet_Link(subSkelSet);
    VB_FE_SetUpSubSkels(select, subSkelSet);
    i = 0;
    variant = VB_FE_GetVariant(character, model, i);
    while (variant) {
        sResArchive *archive;

        sprintf(name, "p%d_%c%c.all", character, model, variant);
        archive = Res_Load(name, NULL, 0, NULL, name);
        Load_RenameSkinTextures(select->skin, headArchive, archive);
        Skin_Setup(select->skin, 0);
        VB_Res_RegenerateTextureList(select->skin, select->textures[i]);
        i++;
        variant = VB_FE_GetVariant(character, model, i);
    }
    Skin_AddSize(select->skin, sizes);
}

/* Takes a file from the packed files that are in memory, and starts to unpack it. */
static int VB_FE_ReadCrunched(sCharSlot *slot, const char *name) {
    char packedName[256];
    u8 *data;

    strcpy(packedName, name);
    strcpy(strstr(packedName, ".all"), ".cr");
    slot->file = Res_Load(packedName, NULL, 0, NULL, "VB_FE_Crunch");
    data = slot->next;
    slot->next += slot->file->size + 48;        // guess: sizeof(sCrHeader) + 16, though no header is there:
                                                // VB_FE_UpdateSlot() leaves sizeof(sCrFile) + 16
    Cr_Queue(slot->file, data, (u8 *)(slot->file + 1));
    slot->state = CHAR_SLOT_DECOMPRESSING;
    strcpy(slot->names[slot->numNames], packedName);
    return TRUE;
}

/* Starts to read a file from the disc. */
static int VB_FE_ReadFile(sCharSlot *slot, const char *name, const char *path) {
    char packedName[256];

    strcpy(packedName, name);
    strcpy(strstr(packedName, ".all"), ".cr");
    slot->request = Res_QueueLoadTo(slot->next, 0, packedName, path, 0, 0, &slot->fileSize, NULL, 0);
    strcpy(slot->names[slot->numNames], packedName);
    slot->state = CHAR_SLOT_READING;
    return TRUE;
}

/* Goes on with the files of a slot. Always returns FALSE. */
static int VB_FE_UpdateSlot(sCharSlot *slot) {
    sCrFile *file;
    u8 *packed;
    u8 *data;

    switch (slot->state) {
    case CHAR_SLOT_IDLE:
        break;

    case CHAR_SLOT_READING:
        if (!Res_IsRequestDone(slot->request)) {
            break;
        }
        file = (sCrFile *)slot->next;
        packed = file->packed;
        data = file->data;
        slot->file = &file->header;
        slot->next += file->header.size + sizeof(sCrFile) + 16;
        Res_AddFile(slot->names[slot->numNames], file, SAME_FILE_SIZE);
        Cr_Queue(slot->file, data, packed);
        slot->state = CHAR_SLOT_DECOMPRESSING;
        slot->numNames++;
        strcpy(slot->names[slot->numNames], slot->names[slot->numNames - 1]);
        // fall through

    case CHAR_SLOT_DECOMPRESSING:
        if (Cr_IsDone(slot->file) != TRUE) {
            break;
        }
        if (strstr(slot->names[slot->numNames], ".cr")) {
            strcpy(strstr(slot->names[slot->numNames], ".cr"), ".all");
        }
        Res_AddArchive(slot->names[slot->numNames], (sResArchive *)slot->file->data, SAME_FILE_SIZE);
        slot->numNames++;
        slot->state = CHAR_SLOT_NEXT_FILE;
        // fall through

    case CHAR_SLOT_NEXT_FILE:
        VB_FE_ReadNextFile(slot);
        break;
    }
    return FALSE;
}

/* Brings a file of a body to a slot. */
static void VB_FE_ReadBodyFile(int character, const char *name, sCharSlot *slot) {
    if (gaFEPlayer[character].hasBody) {
        VB_FE_ReadCrunched(slot, name);
    } else {
        char path[64];
        char folder[64];

        strcpy(path, "\\res\\players\\");
        sprintf(folder, "player%d\\", character);
        strcat(path, folder);
        VB_FE_ReadFile(slot, name, path);
    }
}

/* Brings a file of an outfit to a slot. */
static void VB_FE_ReadOutfitFile(int character, int model, const char *name, sCharSlot *slot) {
    if (gaFEPlayer[character].hasOutfits[model - '1']) {
        VB_FE_ReadCrunched(slot, name);
    } else {
        char path[64];
        char folder[64];

        strcpy(path, "\\res\\players\\");
        sprintf(folder, "player%d\\", character);
        strcat(path, folder);
        VB_FE_ReadFile(slot, name, path);
    }
}

static inline void CharSlot_SetLoaded(sCharSlot *slot) {
    slot->step = CHAR_STEP_DONE;
    slot->isLoaded = TRUE;
    slot->state = CHAR_SLOT_IDLE;
}

/* Starts with the next file of a slot, or ends it. */
static void VB_FE_ReadNextFile(sCharSlot *slot) {
    char name[128];
    int variant;

    if (slot->step & CHAR_STEP_BODY) {
        switch (slot->step & CHAR_STEP_MASK) {
        case 0:
            sprintf(name, "p%d.all", slot->character);
            VB_FE_ReadBodyFile(slot->character, name, slot);
            break;

        case 1:
            sprintf(name, "p%d_h.all", slot->character);
            VB_FE_ReadBodyFile(slot->character, name, slot);
            break;

        case 2:
            sprintf(name, "p%d_as.all", slot->character);
            VB_FE_ReadBodyFile(slot->character, name, slot);
            break;

        case 3:
            CharSlot_SetLoaded(slot);
            break;
        }
        if (slot->step != CHAR_STEP_DONE) {
            slot->step = ((slot->step & CHAR_STEP_MASK) + 1) | CHAR_STEP_BODY;
        }
    }
    if (slot->step & CHAR_STEP_OUTFIT) {
        switch (slot->step & CHAR_STEP_MASK) {
        case 0:
            sprintf(name, "p%d_%c.all", slot->character, slot->model);
            VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            break;

        case 1:
            sprintf(name, "p%d_%c_h.all", slot->character, slot->model);
            VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            break;

        case 2:
            variant = VB_FE_GetVariant(slot->character, slot->model, 0);
            if (variant) {
                sprintf(name, "p%d_%c%c.all", slot->character, slot->model, variant);
                VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            } else {
                CharSlot_SetLoaded(slot);
            }
            break;

        case 3:
            variant = VB_FE_GetVariant(slot->character, slot->model, 1);
            if (variant) {
                sprintf(name, "p%d_%c%c.all", slot->character, slot->model, variant);
                VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            } else {
                CharSlot_SetLoaded(slot);
            }
            break;

        case 4:
            variant = VB_FE_GetVariant(slot->character, slot->model, 2);
            if (variant) {
                sprintf(name, "p%d_%c%c.all", slot->character, slot->model, variant);
                VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            } else {
                CharSlot_SetLoaded(slot);
            }
            break;

        case 5:
            variant = VB_FE_GetVariant(slot->character, slot->model, 3);
            if (variant) {
                sprintf(name, "p%d_%c%c.all", slot->character, slot->model, variant);
                VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            } else {
                CharSlot_SetLoaded(slot);
            }
            break;

        case 6:
            variant = VB_FE_GetVariant(slot->character, slot->model, 4);
            if (variant) {
                sprintf(name, "p%d_%c%c.all", slot->character, slot->model, variant);
                VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            } else {
                CharSlot_SetLoaded(slot);
            }
            break;

        case 7:
            variant = VB_FE_GetVariant(slot->character, slot->model, 5);
            if (variant) {
                sprintf(name, "p%d_%c%c.all", slot->character, slot->model, variant);
                VB_FE_ReadOutfitFile(slot->character, slot->model, name, slot);
            } else {
                CharSlot_SetLoaded(slot);
            }
            break;

        case 8:
            CharSlot_SetLoaded(slot);
            break;
        }
        if (slot->step != CHAR_STEP_DONE) {
            slot->step = ((slot->step & CHAR_STEP_MASK) + 1) | CHAR_STEP_OUTFIT;
        }
    }
}

/* The letter of one of the sets of textures of a model, or 0 if there are no more. */
static int VB_FE_GetVariant(int character, s8 model, int index) {
    int count = 0;
    u32 i;

    for (i = 0; i < g_charOutfits[character].numOutfits; i++) {
        if (g_charOutfits[character].outfits[i][0] == model) {
            if (count == index) {
                return g_charOutfits[character].outfits[i][1];
            }
            count++;
        }
    }
    return 0;
}

static void func_001301F8(void) {
}

/* Forgets the files of a slot, and stops the one that is on its way. */
static void VB_FE_ClearSlot(sCharSlot *slot) {
    u32 i;

    for (i = 0; i < slot->numNames; i++) {
        sResArchive *archive = Res_Load(slot->names[i], NULL, 0, NULL, "VB_FE_ClearSlot");

        if (strstr(slot->names[i], ".all")) {
            Res_ForgetArchive(archive);
        }
        Res_Forget(slot->names[i]);
    }
    slot->numNames = 0;
    slot->isLoaded = FALSE;
    if (slot->state == CHAR_SLOT_DECOMPRESSING) {
        Cr_Cancel(slot->file);
    }
    if (slot->state == CHAR_SLOT_READING) {
        Res_CancelRequest(slot->request);
    }
    slot->next = slot->memory;
    slot->state = CHAR_SLOT_IDLE;
    slot->lastUse = 0;
    slot->isLoaded = FALSE;
    slot->model = -1;
    slot->character = -1;
    slot->step = 0;
    func_001301F8();
}

/* Puts each sub skeleton of a file in the place that its name gives it. */
static void VB_FE_SetUpSubSkels(sCharSelect *select, sSubSkelSet *set) {
    sSubSkel *subSkel;
    int part;
    u32 i;

    gVBFreeSubSklSlot = FIRST_UNNAMED_SUBSKEL;
    memset(select->subSkels, 0, sizeof(select->subSkels));
    if (!set) {
        return;
    }
    subSkel = set->subSkels;
    for (i = 0; i < set->numSubSkels; i++) {
        part = VB_Plyr_GetSubSkelIdx(subSkel->skel->bones[1].name);
        if (part != -1) {
            select->subSkels[part] = *subSkel;
            if (select->subSkels[part].system) {
                sVBParticleSystem *system = select->subSkels[part].system;

                VBPart_Link(system);
                system->numIterConstraint = 3;
                if (part == SUBSKEL_3 || part == SUBSKEL_4) {
                    Vec3_Set(&system->gravity, 0.0f, -0.02f, 0.0f);
                } else {
                    Vec3_Set(&system->gravity, 0.0f, -5.0f, 0.0f);
                }
            } else {
                select->subSkels[part].skel = subSkel->skel;
            }
        }
        subSkel++;
    }
}

/* Moves the bones of a sub skeleton: with its particles, or else with its animation. */
static void VB_FE_PoseSubSkel(u32 time, sSkelPose *pose, sSubSkel *subSkel, int part, int player) {
    int parentBone = subSkel->parentBone;

    if (subSkel->skel == NULL) {
        return;
    }
    if (subSkel->system) {
        sVec3 pos;
        sVec3 end;
        sVBCollider *collider = subSkel->system->colliders;
        u32 numColliders = ((u32)subSkel->system->particles - (u32)collider) / sizeof(sVBCollider);
        sVBSphere *sphere;                  // these three: what the collider moves, inside the system
        sVBPlane *plane;
        sVBLimb *limb;
        u32 i;

        if (subSkel->system->particles) {
            for (i = 0; i < numColliders; i++, collider++) {
                Vec3_Rotate(&pos, &collider->pos, &pose->quat[collider->bone]);
                Vec3_Offset(&pos, &pose->pos[collider->bone]);
                if (collider->kind == COLLIDER_SPHERE) {
                    sphere = (sVBSphere *)((u32)subSkel->system + collider->target);
                    Vec3_Copy(&sphere->center, &pos);
                } else {
                    Vec3_Rotate(&end, &collider->end, &pose->quat[collider->bone]);
                    if (collider->kind == COLLIDER_PLANE) {
                        plane = (sVBPlane *)((u32)subSkel->system + collider->target);
                        Vec3_Copy(&plane->pos, &pos);
                        Vec3_Copy(&plane->normal, &end);
                    } else {
                        limb = (sVBLimb *)((u32)subSkel->system + collider->target);
                        Vec3_Copy(&limb->pos, &pos);
                        limb->length = Vec3_GetLength(&end);
                        Vec3_Copy(&limb->direction.xyz, &end);
                        limb->direction.w = 0.0f;
                        Vec3_NormalizeFast(&limb->direction.xyz);
                    }
                }
            }
        }
        if (time != subSkel->system->time && part != SUBSKEL_3 && part != SUBSKEL_4) {
            VB_Plyr_ShiftPtlSys(subSkel->system, 0.8f);
        }
        // always 16 milliseconds more, whatever `time` says
        VBPart_UpdateSpr(subSkel->system, &pose->pos[parentBone], &pose->rot[parentBone],
                         subSkel->system->time + 16);
        SubSkel_Pose(subSkel, pose, &pose->rot[parentBone], 0,
                     strstr(subSkel->skel->bones[0].name, "Head") != NULL);
    } else {
        sPlayerAnim *anim = &gaFEChar[player].extraAnims[part];
        sSkelPose partPose;
        int numBones;
        int firstBone = subSkel->firstBone;

        if (anim->layers[0].state.anim) {
            anim->pose = &partPose;
            anim->layers[0].state.skel = subSkel->skel;
            anim->layers[1].state.skel = subSkel->skel;
            VB_Anim_SetStartOrientation(&anim->layers[0], &pose->pos[parentBone], &pose->rot[parentBone]);
            VB_Anim_SetStartOrientation(&anim->layers[1], &pose->pos[parentBone], &pose->rot[parentBone]);
            VB_Anim_Output(anim, time, FALSE, TRUE);
            numBones = subSkel->skel->numBones - 1;
            memcpy(&pose->pos[firstBone], &partPose.pos[1], numBones * sizeof(sVec3));
            memcpy(&pose->rot[firstBone], &partPose.rot[1], numBones * sizeof(sMat33));
            memcpy(&pose->quat[firstBone], &partPose.quat[1], numBones * sizeof(sQuat));
        }
    }
}

/* What the menus show the first time. */
void Setup_SetDefaults(void) {
    Tour_Init();
    g_setup.nerdSmashLength = 1;
    g_setup.nerdSmashDifficulty = 1;
    g_setup.unkE0 = 1;
    g_setup.iceCourtDifficulty = 1;
    g_setup.iceCourtStrength = 1;
    g_setup.beachBowlsRounds = 1;
    g_setup.beachBowlsDifficulty = 1;
    g_setup.beachBowlsBalls = 5;
    g_setup.beachBowlsJack = 0;
    g_setup.camera = 0;
    g_setup.demoFlags = 0;
}

/* Starts what the menus set up. */
void Setup_Start(void) {
    VB_Game_SetSubGame(SUB_GAME_NONE);
    switch (g_setup.difficulty) {
    case 0:
        VB_Game_SetDiffVeryEasy();
        Tutorial_SetBasic();
        break;

    case 1:
        VB_Game_SetDiffEasy();
        Tutorial_SetDiffEasy();
        break;

    case 2:
        VB_Game_SetDiffNormal();
        Tutorial_SetAdvanced();
        break;

    case 3:
        VB_Game_SetDiffHard();
        Tutorial_SetDiffHard();
        break;

    case 4:
        VB_Game_SetDiffVeryHard();
        Tutorial_SetDiffVeryHard();
        if (g_cheats & CHEAT_NAILS) {
            g_game.aiSkill = 100;
        }
        break;
    }
    switch (g_setup.type) {
    case SETUP_EXHIBITION:
        g_setup.umpire = Random_GetUnsignedRange(0, NUM_UMPIRES - 1);
        Setup_ChooseBall();
        StartMenu_LoadMatch();
        break;

    case SETUP_TOUR:
        Tour_StartMatch();
        break;

    case SETUP_ARCADE:
        if (g_setup.launch != 2) {          // nothing sets it to 2
            VB_Arcade_Start();
        }
        VB_Arcade_StartMatch();
        break;

    case SETUP_TRAINING:
        VB_Game_SetMode(GAME_SUB_GAME);
        switch (g_setup.location) {
        case 0:
            VB_Game_SetSubGame(SUB_GAME_TUT_MOVE);
            break;

        case 1:
            VB_Game_SetSubGame(SUB_GAME_TUT_SERVE);
            break;

        case 2:
            VB_Game_SetSubGame(SUB_GAME_TUT_PASS);
            break;

        case 3:
            VB_Game_SetSubGame(SUB_GAME_TUT_SET);
            break;

        case 4:
            VB_Game_SetSubGame(SUB_GAME_TUT_ATTACK);
            break;

        case 5:
            VB_Game_SetSubGame(SUB_GAME_TUT_BLOCK);
            break;

        case 6:
            VB_Game_SetSubGame(SUB_GAME_TUT_SPIKE);
            break;
        }
        SubGame_Load();
        break;

    case SETUP_MINI_GAME:
        VB_Game_SetMode(GAME_SUB_GAME);
        switch (g_setup.location) {
        case MINI_GAME_BEACH_BOWLS:
            VB_Game_SetSubGame(SUB_GAME_BEACH_BOWLS);
            break;

        case MINI_GAME_ICE_COURT:
            VB_Game_SetSubGame(SUB_GAME_MATCH);
            break;

        case MINI_GAME_NERD_SMASH:
            VB_Game_SetSubGame(SUB_GAME_NERD_SMASH);
            break;
        }
        SubGame_Load();
        break;

    case SETUP_HIGHLIGHTS:
        g_setup.location = g_setup.levelArchive;
        StartMenu_LoadMatch();
        break;

    case SETUP_CREDITS:
        Credits_Start(g_game.systemTime);
        break;

    case SETUP_DEMO:
        Demo_Start();
        break;
    }
    g_setup.launch = 0;
}

/* Works out what the end of a match means. Returns OUTCOME_..., for sMatch.outcome. */
u32 Setup_EndMatch(void) {
    u32 points[2];
    u32 sets[2] = { 0 };
    u32 outcome = 0;
    int isLost;
    u32 i;
    u32 j;

    for (i = 0; i < 2; i++) {
        points[i] = 0;
        for (j = 0; j <= g_match.set; j++) {
            g_setup.scores[j][i] = g_match.scores[j].points[i];
            points[i] += g_match.scores[j].points[i];
        }
    }
    for (i = 0; i <= g_match.set; i++) {
        if (g_match.scores[i].points[0] > g_match.scores[i].points[1]) {
            sets[0]++;
        } else {
            sets[1]++;
        }
    }
    isLost = sets[0] <= sets[1];
    switch (g_setup.type) {
    case SETUP_EXHIBITION:
        for (i = 0; i < 2; i++) {
            for (j = 0; j < g_match.set + 1; j++) {
                g_setup.scores[j][i] = g_match.scores[j].points[i];
            }
        }
        return 0;

    case SETUP_TOUR:
        Tour_EndMatch(!isLost, points[0], points[1]);
        Tour_FindNextMatch();
        if (g_setup.tourResult == TOUR_GROUP_WON || g_setup.tourResult == TOUR_TOURNAMENT_WON) {
            outcome = OUTCOME_TOURNAMENT_WON;
        }
        if (g_setup.tourResult == TOUR_WON) {
            outcome |= OUTCOME_TOUR_WON;
        }
        break;

    case SETUP_ARCADE:
        if (!isLost) {
            if (g_setup.arcade.match == ARCADE_MATCHES) {
                VB_Arcade_WinMatch();
                outcome = OUTCOME_ARCADE_WON | OUTCOME_ARCADE_BONUS;
            } else {
                VB_Arcade_WinMatch();
                outcome = OUTCOME_ARCADE_WON;
            }
        } else {
            VB_Arcade_LoseMatch();
            outcome = OUTCOME_ARCADE_LOST;
            if (g_setup.arcade.match >= ARCADE_MATCHES) {
                outcome = OUTCOME_ARCADE_BONUS;
            }
        }
        break;

    case SETUP_TRAINING:
    case SETUP_MINI_GAME:
    case SETUP_BEACH_HOUSE:
    case SETUP_HIGHLIGHTS:
    case SETUP_CREDITS:
    case SETUP_DEMO:
        break;
    }
    VB_Tournament_DisplayState();
    Profile_GetUnlocks(&g_setup);
    if (gUnlockQueueLength) {
        outcome |= OUTCOME_UNLOCKED;
    }
    return outcome;
}

/* Works out what the end of a game means, as Setup_EndMatch() does, but returns no outcome and, except in the
   arcade, goes back to the front end. Only the tutorials call it, when they are left. */
void Setup_EndSubGame(void) {
    u32 points[2];
    u32 sets[2] = { 0 };
    int isLost;
    u32 i;
    u32 j;

    for (i = 0; i < 2; i++) {
        points[i] = 0;
        for (j = 0; j <= g_match.set; j++) {
            g_setup.scores[j][i] = g_match.scores[j].points[i];
            points[i] += g_match.scores[j].points[i];
        }
    }
    for (i = 0; i <= g_match.set; i++) {
        if (g_match.scores[i].points[0] > g_match.scores[i].points[1]) {
            sets[0]++;
        } else {
            sets[1]++;
        }
    }
    isLost = sets[0] <= sets[1];
    switch (g_setup.type) {
    case SETUP_EXHIBITION:
        for (i = 0; i < g_setup.numPlayers; i++) {          // sic: `i` is a team, and there are two
            for (j = 0; j < g_match.set + 1; j++) {
                g_setup.scores[j][i] = g_match.scores[j].points[i];
            }
        }
        Hud_DrawBlack();
        VB_Game_SetMode(GAME_FRONT_END);
        break;

    case SETUP_TOUR:
        Tour_EndMatch(!isLost, points[0], points[1]);
        Tour_FindNextMatch();
        Hud_DrawBlack();
        VB_Game_SetMode(GAME_FRONT_END);
        break;

    case SETUP_ARCADE:
        if (!isLost) {
            VB_Arcade_WinMatch();
        } else {
            VB_Arcade_LoseMatch();
        }
        break;

    case SETUP_TRAINING:
    case SETUP_MINI_GAME:
        Hud_DrawBlack();
        VB_Game_SetMode(GAME_FRONT_END);
        VB_Game_SetSubGame(SUB_GAME_NONE);
        break;

    case SETUP_HIGHLIGHTS:
    case SETUP_CREDITS:
        Hud_DrawBlack();
        VB_Game_SetMode(GAME_FRONT_END);
        break;

    case SETUP_DEMO:
        Hud_DrawBlack();
        VB_Game_SetMode(GAME_FRONT_END);
        break;
    }
    VB_Tournament_DisplayState();
    Profile_GetUnlocks(&g_setup);
}

void Setup_ChooseBall(void) {
    g_setup.ball = Random_GetUnsignedRange(0, 5);
}

/* Builds the menus of text. */
void Setup_CreateMenus(void) {
    sIgMenu *startMenu;

    StartMenu_SetDefaults();
    startMenu = StartMenu_Create();
    gpTutorialMenu = Setup_CreateTrainingMenu();
    gpTutorialDifficultyMenu = Setup_CreateLevelMenu();
    gpMiniGameMenu = Setup_CreateMiniGameMenu();
    gpIntroScreen = IgMenu_Create(494, TRUE, FALSE, 0, "-");
    IgMenu_SetStartItem(IgMenu_AddAction(495, IG_ACTION_CONTINUE, NULL));
    gpMainMenu = IgMenu_Create(494, TRUE, TRUE, 0, "/start");
    IgMenu_AddMenu(496, startMenu, NULL);
    IgMenu_AddAction(610, IG_ACTION_HOUSE, NULL);
    IgMenu_AddMenu(674, gpTutorialDifficultyMenu, NULL);
    IgMenu_AddMenu(498, gpMiniGameMenu, NULL);
    IgMenu_AddNumber(622, 0, 9, 1, &g_setup.highlightNumber, NULL);
    IgMenu_SetStartItem(IgMenu_AddAction(623, IG_ACTION_CLIP, NULL));
    gpSplashScreen = IgMenu_Create(494, TRUE, FALSE, 0, "start");
    IgMenu_SetStartItem(IgMenu_AddAction(495, IG_ACTION_FRONT_END, NULL));
    gpPoolParty = IgMenu_Create(494, TRUE, FALSE, 0, "-");
    IgMenu_SetStartItem(IgMenu_AddAction(495, IG_ACTION_FRONT_END, NULL));
}

/* Builds the menu of the mini games. All three can be chosen, unlocked or not. */
static sIgMenu *Setup_CreateMiniGameMenu(void) {
    sIgMenu *menu = IgMenu_Create(498, TRUE, TRUE, 0, "/start");

    IgMenu_AddAction(675, IG_ACTION_BEACH_BOWLS, NULL);
    IgMenu_AddAction(676, IG_ACTION_ICE_COURT, NULL);
    IgMenu_AddAction(677, IG_ACTION_NERD_SMASH, NULL);
    return menu;
}

/* Builds the menu of the difficulties of the training: each sets the skill of the computer and opens
   gpTutorialMenu, which has to exist already. */
static sIgMenu *Setup_CreateLevelMenu(void) {
    sIgItem *items[3];
    sIgMenu *menu = IgMenu_Create(674, TRUE, TRUE, 0, "/start");

    items[0] = IgMenu_AddMenu(710, gpTutorialMenu, VB_Game_SetDiffEasy);
    items[1] = IgMenu_AddMenu(711, gpTutorialMenu, VB_Game_SetDiffNormal);
    items[2] = IgMenu_AddMenu(712, gpTutorialMenu, VB_Game_SetDiffHard);
    return menu;
}

/* Builds the menu of the skills of the training. The last one, the spike, cannot be chosen. */
static sIgMenu *Setup_CreateTrainingMenu(void) {
    sIgItem *items[7];
    sIgMenu *menu = IgMenu_Create(674, TRUE, TRUE, 0, "/start");

    items[0] = IgMenu_AddAction(64, IG_ACTION_TUT_MOVE, NULL);
    items[1] = IgMenu_AddAction(65, IG_ACTION_TUT_SERVE, NULL);
    items[2] = IgMenu_AddAction(66, IG_ACTION_TUT_PASS, NULL);
    items[3] = IgMenu_AddAction(67, IG_ACTION_TUT_SET, NULL);
    items[4] = IgMenu_AddAction(68, IG_ACTION_TUT_ATTACK, NULL);
    items[5] = IgMenu_AddAction(69, IG_ACTION_TUT_BLOCK, NULL);
    items[6] = IgMenu_AddAction(70, IG_ACTION_TUT_SPIKE, NULL);
    items[0]->isEnabled = TRUE;
    items[1]->isEnabled = TRUE;
    items[2]->isEnabled = TRUE;
    items[3]->isEnabled = TRUE;
    items[4]->isEnabled = TRUE;
    items[5]->isEnabled = TRUE;
    items[6]->isEnabled = FALSE;
    return menu;
}

/* Finds the numbers of the bones that the accessories go with, and those of the hands, the hips and the
   shoulders, which nothing uses. */
void CharSelect_FindBones(sCharSelect *select) {
    sSkel *skel = select->mainSkel;
    int i;

    for (i = 0; i < skel->numBones; i++) {
        if (strcmp("Bone_RightHand", skel->bones[i].name) == 0) {
            select->rightHand = i;
        }
        if (strcmp("Bone_LeftHand", skel->bones[i].name) == 0) {
            select->leftHand = i;
        }
        if (strcmp("Bone_Head", skel->bones[i].name) == 0) {
            select->head = i;
        }
        if (strcmp("Bone_Neck", skel->bones[i].name) == 0) {
            select->neck = i;
        }
        if (strcmp("Bone_Thorax", skel->bones[i].name) == 0) {
            select->thorax = i;
        }
        if (strcmp("Bone_RightHip", skel->bones[i].name) == 0) {
            select->rightHip = i;
        }
        if (strcmp("Bone_LeftHip", skel->bones[i].name) == 0) {
            select->leftHip = i;
        }
        if (strcmp("Bone_RightRadius", skel->bones[i].name) == 0) {
            select->rightRadius = i;
        }
        if (strcmp("Bone_LeftRadius", skel->bones[i].name) == 0) {
            select->leftRadius = i;
        }
        if (strcmp("Bone_RightShoulder", skel->bones[i].name) == 0) {
            select->rightShoulder = i;
        }
        if (strcmp("Bone_LeftShoulder", skel->bones[i].name) == 0) {
            select->leftShoulder = i;
        }
        if (strcmp("Bone_UpperBack", skel->bones[i].name) == 0) {
            select->upperBack = i;
        }
        if (strcmp("Bone_LowerBack", skel->bones[i].name) == 0
            || strcmp("Bone_Lower Back", skel->bones[i].name) == 0) {
            select->lowerBack = i;
        }
        if (strcmp("Bone_LeftHumerous", skel->bones[i].name) == 0) {
            select->leftHumerus = i;
        }
        if (strcmp("Bone_RightHumerous", skel->bones[i].name) == 0) {
            select->rightHumerus = i;
        }
    }
}
