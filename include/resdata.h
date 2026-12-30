// resdata.h -- what has been loaded and is kept by pointer
//
// Names are invented, but for the ones marked (prototype name). Unknown ranges are named by their offset.

#ifndef RESDATA_H
#define RESDATA_H

#include "common.h"
#include "vec.h"
#include "anim.h"
#include "mat.h"
#include "path.h"
#include "res.h"
#include "setup.h"
#include "shape.h"
#include "bb.h"
#include "cloth.h"
#include "gamecam.h"
#include "light.h"
#include "subskel.h"

#define ZONE_PICTURES       5                   // for each state of a zone
#define MAX_ANIMS_LOADED    1024
#define MAX_BALL_ARCHIVES   16
#define NUM_ANIM_ARCHIVES_ALL   4               // the selection screens load only three
#define NUM_ANIM_BUFFERS    6

#define HANDEDNESS_RIGHT    1                   // sCharacterInfo.handedness: 0 is left-handed

// sCharacterInfo.sex, and the index of what there is one of for each sex (g_anims, gpPlyrSkel)
#define SEX_WOMAN           0
#define SEX_MAN             1

// A character of the game: the file "player%dstats.dat"
typedef struct {
    u8   sex;                       // SEX_...
    u8   handedness;                // (prototype name)
    u8   power;                     // the three go from 0 to 10
    u8   control;
    u8   speed;
    u8   other;                     // 0 in every file (prototype name)
    char name[32];                  // first and last
    char country[32];
    char birthDate[32];
    char hobbies[32];               // (prototype name)
    char music[128];                // that he likes, in a sentence or two (prototype name)
    char personality[512];          // (prototype name)
    sVec3 lights[MAX_LIGHTS];       // colors
    u8   id;                        // (prototype name)
} sCharacterInfo;

// An archive that is loaded or that the queue is loading, and what is known of it
typedef struct {
    sResArchive *archive;
    u32          pPhysMem;                      // (prototype name)
    sResArchive *unpacked;                      // in the file, if it was compressed, or the same one
    u32          pPhysFileMem;                  // (prototype name)
    u32          size;
    u32          unk14;
    u32          numFiles;
    u32          request;                       // of the queue of res.c
    u32          unk20;
    char         name[32];                      // of the file. Empty if it was there before
} sAnimArchive;

// An object of the level that moves is one of these two: a shape that goes along a path
typedef struct {
    sPathPosTrack       *position;
    sPathPackedRotTrack *rotation;
    sPathPlayCtrl        ctrl;                  // of both tracks
    sVec3                pos;                   // added to the position of the track (prototype name)
    sMat33               rot;                   // the same for the rotation (prototype name)
    sShape              *shape;
} sAnimObjectShape;

// Or a skin that has an animation
typedef struct {
    sSkin     *skin;
    sSkel     *skel;
    sAnimState state;
    sSkelPose  pose;
    sVec3      position;
    sMat33     rotation;
    ePathMode  mode;                            // PATH_ONCE stops at the end, and all the others go on
    ePathState playState;
} sAnimObjectSkinned;

#define ANIM_OBJECT_LINKED      0x01            // the offsets are pointers
#define ANIM_OBJECT_HAS_SHAPE   0x02
#define ANIM_OBJECT_HAS_SKIN    0x04
#define ANIM_OBJECT_DRAWN       0x08            // it is on the screen, and moves

typedef struct sAnimObject {
    sAnimObjectShape   *shape;
    sAnimObjectSkinned *skinned;
    char                name[32];
    u32                 flags;                  // ANIM_OBJECT_...
} sAnimObject;

struct sLevelSounds;

#define MAX_ANIM_OBJECTS    128
#define MAX_CLOTHS          128
#define MAX_REFLECTED       128
#define MAX_WATERS          128
#define MAX_SHAPES          256
#define MAX_LIT_SHAPES      128
#define MAX_VBSKINS         128

// sResData.clothFlags and the ones like it, from the names of the files: when an object of the level is
// shown. "On court" is sSwitches.isOnCourt
#define SHOW_HOUSE_PARTS    0x0000ffff          // "_z12_": the parts of the beach house that show it
#define SHOW_NOT_ON_COURT   0x00010000          // "_c_"
#define SHOW_ONLY_ON_COURT  0x00020000          // "_r_"

// A wind of the level, as "lvl.dat" has it. The names are those of the members of sWind that take them
typedef struct {
    int yaw;
    int gustPeriod;
    int maxStrength;
    int minStrength;
    int yawRange;
    int yawPeriod;
    int pitch;
} sLevelWind;

#define LEVEL_WINDS         5

// "lvl.dat" of the level; its tag is "Level stats"
typedef struct {
    u8    unk0[0x22];
    u8    hasSun;
    u8    unk23[5];
    sVec3 sunPosition;
    sVec3 lights[MAX_LIGHTS];                   // colors
    u8    sandColor[3];
    u8    unk73;
    u32   numOriginators;                       // see Crowd_Init()
    f32   waveHeight;                           // of what the water reflects
    sLevelWind winds[LEVEL_WINDS];
    u8    isWaterOnCourt;
} sLevelStats;

// sResData.levelArchives, in the order of g_levelArchiveDefs, which names them
enum {
    LEVEL_TEXTURES,                             // "tex.all"
    LEVEL_REFLECTED,                            // "pshpuw.all": shapes and sprites that the water reflects
    LEVEL_REFLECTED_LIT,                        // "dshpuw.all": the same, but nothing draws them
    LEVEL_WATERS,                               // "water.all"
    LEVEL_SHAPES,                               // "pshp.all"
    LEVEL_LIT_SHAPES,                           // "dshp.all"
    LEVEL_SHADOW_SHAPES,                        // "sshp.all"
    LEVEL_SKINS,                                // "skn.all"
    LEVEL_SHADOW_SKINS,                         // "sskn.all"
    LEVEL_SKELETONS,                            // "skl.all"
    LEVEL_ANIMS,                                // "anm.all"
    LEVEL_PATHS,                                // "spl.all"
    LEVEL_CAMERAS,                              // "cam.all"
    LEVEL_CLOTHS,                               // "cloth.all": the cloths, and then the particles of each
    LEVEL_TREES,                                // "trees.all": all the .tre, then .ptl, .skl and .skn
    LEVEL_ANIM_OBJECTS,                         // "panm.all"
    LEVEL_CROWD,                                // "crowd.all"
    LEVEL_SOUNDS,                               // "sound.all"
    LEVEL_STATS,                                // "stats.all": effects
    LEVEL_EXTRAS,                               // "extras.all": see VB_Res_ConstructLvlExtras()
    NUM_LEVEL_ARCHIVES
};

// sResData.playerArchives: of each player
enum {
    PLAYER_MAIN,                                // "p%d.all"
    PLAYER_HEAD,                                // "p%d_h.all"
    PLAYER_LOW,                                 // "p%d_l.all"
    PLAYER_MODEL,                               // "p%d_%c.all": these three: the same, of the outfit
    PLAYER_MODEL_HEAD,
    PLAYER_MODEL_LOW,
    PLAYER_VARIANT,                             // "p%d_%c%c.all"
    PLAYER_ACCESSORIES,                         // "p%d_as.all"
    NUM_PLAYER_ARCHIVES
};

typedef struct {
    sAnimArchive    levelArchives[NUM_LEVEL_ARCHIVES];
    sAnimArchive    miscArchive;                        // "misc.all"
    sAnimArchive    inGameArchive;                      // "ingame.all"
    sAnimArchive    unk5D8;
    sAnimArchive    loadingArchive;                     // "loading.all", of the level
    sAnimArchive    frontEndArchive;                    // "fe.all"
    u8              unk6A4[0x40];
    sShape         *reflectedShapes[MAX_REFLECTED];
    sShape         *reflectedLitShapes[64];
    sShape         *waters[MAX_WATERS];
    sShape         *shapes[MAX_SHAPES];                 // those of the level first, and then of the sub games
    sShape         *litShapes[MAX_LIT_SHAPES];
    sShape         *shadowShapes[128];
    sShape         *heldShapes[2];                      // what a player may have in his hand
    sSkin          *skins[128];
    sSkin          *shadowSkins[128];
    sSkel          *skels[128];
    sAnim          *anims[MAX_ANIMS_LOADED];            // by sAnimEntry.index
    sGameCam       *gameCams[16];                       // those of the match first, and then of the level
    sCloth         *cloths[MAX_CLOTHS];                 // of the level
    sVBSkin        *vbSkins[MAX_VBSKINS];
    sAnimArchive    animArchives[NUM_ANIM_ARCHIVES_ALL];   // of women, of men, of hands and faces, of umpires
    sAnimArchive    ballArchives[MAX_BALL_ARCHIVES];
    sAnimArchive    playerArchives[4][10];            // two are not used
    sPathSet       *paths[128];                         // of the level. The scripts use the second one
    struct sLevelSounds *sounds[3];                     // of the level; the size is a guess
    sAnimObject    *animObjects[MAX_ANIM_OBJECTS];      // gVBNumPathAnim of them
    sAnimArchive    umpireArchive;
    sAnimArchive    tutorialArchives[2];
    sLevelStats    *levelStats;
    sAnimArchive    trophyArchive;
    sShape         *trophy;
    sAnimArchive    levelArchive;                       // the one that holds the others
    sBbSet         *sprites[10];
    sBbSet         *reflectedSprites[5];
    u32             reflectedFlags[MAX_REFLECTED];      // SHOW_..., as the ones that follow
    u32             shapeFlags[128];
    u32             litShapeFlags[MAX_LIT_SHAPES];
    u32             vbSkinFlags[MAX_VBSKINS];
    u32             clothFlags[MAX_CLOTHS];
    u32             animObjectFlags[MAX_ANIM_OBJECTS];
    u32             numSprites;
    u32             numReflectedSprites;
    u32             numShapes;                          // of the level
    u32             numReflectedShapes;
    u32             numExtraShapes;                     // the next ones: they show only behind the credits
    sAnim          *animBuffers[NUM_ANIM_BUFFERS];      // for those that are loaded when they are needed
    int             clothWinds[MAX_CLOTHS];             // index of the one that moves it: "_w%u" in its name
    int             vbSkinWinds[MAX_VBSKINS];
    sShape         *accessories[4][6];                  // of each player
    sCharacterInfo *characters[NUM_CHARACTERS];
} sResData;

extern sResData gVBResMgr;

struct sPlayer;

void VB_Plyr_AddSkelSet(struct sPlayer *player, sSubSkelSet *set);

#endif
