// load.c -- what a level, the players and the menus need from the disc
//
// The names VB_Res_... are those of the prototype; the others are invented, but for those of the files.
// The unit starts at 0x100ef8 at the latest.

#include "common.h"
#include "anim.h"
#include "animevent.h"
#include "animobj.h"
#include "bb.h"
#include "body.h"
#include "cameras.h"
#include "cheat.h"
#include "cloth.h"
#include "court.h"
#include "cr.h"
#include "crowd.h"
#include "effect.h"
#include "fx.h"
#include "game.h"
#include "gamecam.h"
#include "gamedraw.h"
#include "hud.h"
#include "icecourt.h"
#include "igmenu.h"
#include "libc.h"
#include "light.h"
#include "link.h"
#include "marks.h"
#include "mem.h"
#include "nerd.h"
#include "path.h"
#include "pathdraw.h"
#include "picture.h"
#include "planim.h"
#include "player.h"
#include "profile.h"
#include "random.h"
#include "rdrfx.h"
#include "rdrmem.h"
#include "replay.h"
#include "res.h"
#include "resdata.h"
#include "sand.h"
#include "setup.h"
#include "shape.h"
#include "skel.h"
#include "snd.h"
#include "sound.h"
#include "subskel.h"
#include "sway.h"
#include "texture.h"
#include "vbfe.h"
#include "vbpart.h"
#include "vec.h"
#include "wind.h"

#define PATH_SIZE           128
#define PART_CHARACTERS     10                  // after the "_z" of a name: which parts of the house show it
#define MAX_PACKED          100
#define ANIMS_UMPIRE        3                   // in g_anims
#define NUM_UMPIRE_ANIMS    18
#define NUM_SKY_SHAPES      9

// More names in g_playerFileNames, after those of the archives; the first one takes the place of one
#define FILE_SHADOW         7                   // and then the one of what is known of him
#define FILE_SKEL           8                   // and then the one of his sSubSkelSet
#define FILE_BODY           9

int g_isFrontEndLoaded = FALSE;
static int s_areLevelPicturesLoaded = FALSE;
static int s_isTutorialLoaded = FALSE;
u8  g_isLevelReversed = FALSE;              // the cameras of the level look from the other side
u8  g_numGameCams = 0;
int        gFEPlayers = 0;                  // nothing uses it (prototype name)
u32 g_numPackedArchives = 0;

int gVBNumPathAnim;

// An archive that the game may have in memory. Nothing reads the titles, nor the sizes, which look like
// those of a plan of the memory
typedef struct {
    char title[64];
    char name[32];
    u32  size;
} sArchiveDef;

// The shapes of the sky, which the archive of the shapes of a level may have
char g_skyShapeNames[NUM_SKY_SHAPES][30] = {
    "skydomenew.shp", "cloud01.shp", "cloud02.shp", "cloud03.shp", "cloud04.shp", "cloud05.shp",
    "cloud06.shp", "cloud07.shp", "cloud08.shp"
};

sArchiveDef g_levelArchiveDefs[NUM_LEVEL_ARCHIVES] = {
    { "Textures", "tex.all", 0x4af000 },
    { "Prelit Shapes (UW)", "pshpuw.all", 0x400 },
    { "Dynamically lit Shapes (UW)", "dshpuw.all", 0x400 },
    { "Water Shapes", "water.all", 0x400 },
    { "Prelit Shapes", "pshp.all", 0x300000 },
    { "Dynamically lit Shapes", "dshp.all", 0x400 },
    { "Shadow Shapes", "sshp.all", 0x400 },
    { "Skins", "skn.all", 0x400 },
    { "Shadow Skins", "sskn.all", 0x400 },
    { "Skeletons", "skl.all", 0x400 },
    { "Animations", "anm.all", 0x400 },
    { "Splines", "spl.all", 0x400 },
    { "Camera Controllers", "cam.all", 0x25800 },
    { "Cloth particle systems", "cloth.all", 0x64000 },
    { "Trees", "trees.all", 0x96000 },
    { "Path Animations", "panm.all", 0x80000 },
    { "Crowd", "crowd.all", 0x40000 },
    { "Ambient Sound", "sound.all", 0x40000 },
    { "Stats", "stats.all", 0x40000 },
    { "Extra", "extras.all", 0x40000 }
};

sArchiveDef g_animArchiveDefs[NUM_ANIM_ARCHIVES_ALL] = {
    { "Female Animations", "players\\femanim.all", 0x17d000 },
    { "Male Animations", "players\\maleanim.all", 0x17d000 },
    { "Ext Animations", "players\\extanim.all", 0x80000 },
    { "Umpire Animations", "umpires\\umpranim.all", 0x0 }
};

sArchiveDef g_ballArchiveDefs[MAX_BALL_ARCHIVES] = {
    { "Ball", "", 0x96000 }
};

sArchiveDef g_playerArchiveDefs[MAX_PLAYERS] = {
    { "Player 1 Skin", "", 0x1e1000 },
    { "Player 2 Skin", "", 0x1e1000 },
    { "Player 3 Skin", "", 0x1e1000 },
    { "Player 4 Skin", "", 0x1e1000 }
};

// What the beach house shows only once it is unlocked, or until it is
typedef struct {
    char name[64];                              // of the file
    int  unlock;                                // for Profile_IsUnlocked()
    int  isUnlocked;                            // what it has to say
} sHouseFile;

#define NUM_HOUSE_FILES     42

sHouseFile g_houseFiles[NUM_HOUSE_FILES] = {
    { "DYNLIT_Jeep_Z1_.shp", UNLOCK_HOUSE_TRUCK, TRUE },
    { "PRELIT_YJeepWheel_Z01_.shp", UNLOCK_HOUSE_TRUCK, TRUE },
    { "PRELIT_BookEnds_Z1234_.shp", UNLOCK_HOUSE_BOOKENDS, TRUE },
    { "PRELIT_XGRAModel_Z2346_.shp", UNLOCK_HOUSE_XGRA_BIKE, TRUE },
    { "PRELIT_ZZZBubbles_Z14_.shp", UNLOCK_HOUSE_HOT_TUB, TRUE },
    { "PRELIT_ZZZJacuzziCover_Z1246_.shp", UNLOCK_HOUSE_HOT_TUB, FALSE },
    { "PRELIT_ZPhotoAlbum_Z3_.shp", UNLOCK_HOUSE_PHOTO_ALBUM, TRUE },
    { "DYNLIT_PhotoShine_Z13_.shp", UNLOCK_HOUSE_PHOTO_ALBUM, TRUE },
    { "PRELIT_LoungePicture_Z124_.shp", UNLOCK_HOUSE_TEAM_PHOTO, FALSE },
    { "PRELIT_TeamPicture_Z124_.shp", UNLOCK_HOUSE_TEAM_PHOTO, TRUE },
    { "PRELIT_NoticeBoard_Z246_.shp", UNLOCK_HOUSE_NOTICE_BOARD, FALSE },
    { "PRELIT_NoticeBoardTeam_Z246_.shp", UNLOCK_HOUSE_NOTICE_BOARD, TRUE },
    { "PRELIT_BathroomShowerOff_Z45_.shp", UNLOCK_HOUSE_SHOWERING_GIRL, FALSE },
    { "PRELIT_BathroomShowerOn_Z45_.shp", UNLOCK_HOUSE_SHOWERING_GIRL, TRUE },
    { "ANIM_AShowerGirl_Z45_.paf", UNLOCK_HOUSE_SHOWERING_GIRL, TRUE },
    { "PRELIT_DistantCourt_Z01_.shp", 0, TRUE },
    { "PRELIT_ShowerWater01_Z45_.shp", 0, TRUE },
    { "PRELIT_ShowerWater_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamA01_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamA02_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamA04_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamA05_Z245_.shp", 0, TRUE },
    { "PRELIT_SteamA06_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamA07_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamB01_Z45_.shp", 0, TRUE },
    { "PRELIT_SteamB02_Z45_.shp", 0, TRUE },
    { "DYNLIT_ATrophy01_Z24_.shp", UNLOCK_GAME_VIDEO_BURNOUT_2, TRUE },
    { "PRELIT_ATrophyShadow01_Z24_.shp", UNLOCK_GAME_VIDEO_BURNOUT_2, TRUE },
    { "DYNLIT_ATrophy02_Z24_.shp", UNLOCK_ARCADE_HARD, TRUE },
    { "PRELIT_ATrophyShadow02_Z24_.shp", UNLOCK_ARCADE_HARD, TRUE },
    { "DYNLIT_ATrophy03_Z24_.shp", UNLOCK_HOUSE_HOT_TUB, TRUE },
    { "PRELIT_ATrophyShadow03_Z24_.shp", UNLOCK_HOUSE_HOT_TUB, TRUE },
    { "DYNLIT_ATrophy04_Z24_.shp", UNLOCK_LOCATION_MOUNTAIN, TRUE },
    { "PRELIT_ATrophyShadow04_Z24_.shp", UNLOCK_LOCATION_MOUNTAIN, TRUE },
    { "DYNLIT_ATrophy05_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_MANNEQUIN, TRUE },
    { "PRELIT_ATrophyShadow05_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_MANNEQUIN, TRUE },
    { "DYNLIT_ATrophy06_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_DUMMY_MAN, TRUE },
    { "PRELIT_ATrophyShadow06_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_DUMMY_MAN, TRUE },
    { "DYNLIT_ATrophy07_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_ENIGMA, TRUE },
    { "PRELIT_ATrophyShadow07_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_ENIGMA, TRUE },
    { "DYNLIT_ATrophy08_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_INCOGNITO, TRUE },
    { "PRELIT_ATrophyShadow08_Z24_.shp", UNLOCK_CHARACTERS + CHARACTER_INCOGNITO, TRUE }
};

sRdrMemSizes g_loadMemSizes = { 0 };

sResData gVBResMgr;

sAnimEntry   *g_anims[4];
sShape       *g_skyShapes[NUM_SKY_SHAPES];
char          g_playerFileNames[MAX_PLAYERS][12][32];       // the first ones, in the order of PLAYER_MAIN...
char          g_umpireFileNames[4][32];
char          g_ballFileNames[MAX_BALL_ARCHIVES][5][32];
char          g_tutorialArchiveNames[2][32];
char          g_trophyFileNames[2][32];
sAnimArchive *g_packedArchives[MAX_PACKED];     // those that the queue of cr.c unpacks

static char s_loadPath[PATH_SIZE];
static char s_loadRoot[PATH_SIZE];

static void Load_QueueArchive(const char *path, const char *name, sAnimArchive *archive);
static void Load_QueuePackedArchive(const char *path, const char *name, sAnimArchive *archive);
static void Load_LoadInGame(sRdrMemSizes *sizes);
static void VB_Res_ConstructLevel(sRdrMemSizes *sizes, u32 time);
static void VB_Res_ConstructLvlExtras(sRdrMemSizes *sizes);
static void VB_Res_ConstructPlayers(sRdrMemSizes *sizes, char **players, int *outfits);
static void VB_Res_ConstructAnimations(sRdrMemSizes *sizes);
static void Load_MakeLower(char *text);
static void VB_Res_RenameTextures(sTextureNames *names, sResArchive *archive1, sResArchive *archive2);
static void Load_AddHouseParts(const char *name, u32 *flags);
static void VB_Res_FixupMissingPrelitTextures(sShape *shape, const char *shapeName);
void VB_Res_FixupMissingClothTextures(sCloth *cloth, const char *clothName);

/* Clears what is known of the archives, and allocates the buffers of the animations. (prototype name) */
void VB_Res_Init(void) {
    u32 i;
    u32 j;

    for (i = 0; i < NUM_LEVEL_ARCHIVES; i++) {
        gVBResMgr.levelArchives[i].numFiles = 0;
        memcpy(gVBResMgr.levelArchives[i].name, g_levelArchiveDefs[i].name,
               sizeof(gVBResMgr.levelArchives[i].name));
    }
    for (i = 0; i < NUM_ANIM_ARCHIVES_ALL; i++) {
        gVBResMgr.animArchives[i].numFiles = 0;
    }
    gVBResMgr.ballArchives[0].numFiles = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        for (j = 0; j < NUM_PLAYER_ARCHIVES; j++) {
            gVBResMgr.playerArchives[i][j].numFiles = 0;
        }
    }
    for (i = 0; i < NUM_ANIM_BUFFERS; i++) {
        gVBResMgr.animBuffers[i] = Mem_MallocFromHeap(0x10000, "streamed anims", gMemSmallHeap);
    }
}

/* Queues the load of an archive, unless the queue has it already. */
static void Load_QueueArchive(const char *path, const char *name, sAnimArchive *archive) {
    if (!Res_IsQueued(name)) {
        strcpy(archive->name, name);
        archive->request = Res_QueueLoad((void **)&archive->archive, &archive->pPhysMem, name, path, 0, 0,
                                         NULL, NULL, RES_QUEUE_ADD | RES_QUEUE_ARCHIVE);
    } else {
        archive->name[0] = '\0';
        archive->request = 0;
        archive->archive = NULL;
    }
}

/* Queues the load of an archive that is compressed on the disc: "x.all" is in "x.cr". The queue is asked for
   the first name, but it keeps the second: one that waits there already is not found, and goes in again. */
static void Load_QueuePackedArchive(const char *path, const char *name, sAnimArchive *archive) {
    char packedName[PATH_SIZE];

    if (!Res_IsQueued(name)) {
        strcpy(archive->name, name);
        strcpy(packedName, name);
        strcpy(strstr(packedName, ".all"), ".cr");
        archive->request = Res_QueueLoadCompressed((void **)&archive->archive, &archive->pPhysMem,
                                                   (void **)&archive->unpacked, &archive->pPhysFileMem,
                                                   packedName, path, 0, 0, NULL, NULL, RES_QUEUE_ADD);
        g_packedArchives[g_numPackedArchives++] = archive;
    } else {
        archive->name[0] = '\0';
        archive->request = 0;
        archive->archive = NULL;
    }
}

/* Loads all that a level needs, behind the loading screen. The lists end with a NULL; `players` and the names
   may be NULL. `tutorial` is not used: Load_LoadTutorial() loads it. (prototype name) */
void VB_Res_LoadFiles(char *level, char **players, int *outfits, char **balls, char *umpire, char *tutorial,
                      char *trophy, u32 time) {
    int number = 0;
    void *phys;
    void *phys2;
    int hasPlayers = players != NULL;
    char **player;
    sAnimArchive *archive;
    sRdrMemSizes *sizes = &g_loadMemSizes;
    u32 numPlayers = 0;
    u32 i;
    char **ball;
    u32 numBalls;

    g_numPackedArchives = 0;
    g_numGameCams = 0;
    gVBNumPathAnim = 0;
    Snd_StopAll();
    Snd_Update(TRUE);
    Music_ClearChoices();
    Game_SetLanguage(gCurrentProfile.language);
    Mem_SetHeap(gMemMainHeap);
    Res_ResetQueue();
    memset(sizes, 0, sizeof(g_loadMemSizes));
    VB_Res_LoadFE();
    Load_LoadLevelPictures(level);
    Load_LoadInGame(sizes);
    Hud_FadeFromBlack();
    LoadScreen_Draw();
    strcpy(s_loadRoot, "\\res\\");
    LoadScreen_Draw();

    if (g_game.subGame == SUB_GAME_BEACH_BOWLS) {
        Vec3_Set(&g_ballLimits, 9.0f, 0.08528f, 6.0f);
        Vec3_Set(&g_court, 8.0f, 0.0f, 4.0f);
        Vec3_Set(&gOuterCourt, 9.0f, 0.0f, 9.0f);
    } else {
        Vec3_Set(&g_ballLimits, 14.0f, 0.08528f, 9.5f);
        Vec3_Set(&g_court, 8.0f, 0.0f, 4.0f);
        Vec3_Set(&gOuterCourt, 11.0f, 0.0f, 7.0f);
    }
    LoadScreen_Draw();

    if (g_cheats & CHEAT_MILKY) {
        balls[0] = g_ballNames[BALL_BROWN_COCONUT];
    }
    if (g_cheats & CHEAT_GOLEM) {
        balls[0] = g_ballNames[BALL_NERD];
    }

    sprintf(s_loadPath, "%s%s\\", s_loadRoot, level);
    Res_SetPath(s_loadPath);
    archive = &gVBResMgr.levelArchive;
    sprintf(archive->name, "%s.all", level);
    Load_QueuePackedArchive(s_loadPath, archive->name, archive);

    if (hasPlayers) {
        for (i = 0; i < NUM_ANIM_ARCHIVES_ALL; i++) {
            archive = &gVBResMgr.animArchives[i];
            strcpy(archive->name, g_animArchiveDefs[i].name);
            Load_QueueArchive(s_loadRoot, archive->name, archive);
        }
        for (player = players; *player; numPlayers++, player++) {
            char model = '1';
            char variant = 'a';
            int isNew;
            u32 outfit;

            sscanf(*player + 6, "%d\n", &number);
            sprintf(s_loadPath, "%splayers\\%s\\", s_loadRoot, *player);
            archive = &gVBResMgr.playerArchives[numPlayers][PLAYER_MAIN];
            sprintf(g_playerFileNames[numPlayers][PLAYER_MAIN], "p%d.all", number);
            Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_MAIN], archive);
            archive = &gVBResMgr.playerArchives[numPlayers][PLAYER_HEAD];
            sprintf(g_playerFileNames[numPlayers][PLAYER_HEAD], "p%d_h.all", number);
            Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_HEAD], archive);
            archive = &gVBResMgr.playerArchives[numPlayers][PLAYER_LOW];
            sprintf(g_playerFileNames[numPlayers][PLAYER_LOW], "p%d_l.all", number);
            Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_LOW], archive);
            outfit = outfits[numPlayers];
            if (outfit < g_charOutfits[number].numOutfits) {
                model = g_charOutfits[number].outfits[outfit][0];
                variant = g_charOutfits[number].outfits[outfit][1];
            } else {
                model = '1';
                variant = 'a';
            }
            sprintf(g_playerFileNames[numPlayers][PLAYER_MODEL], "p%d_%c.all", number, model);
            sprintf(g_playerFileNames[numPlayers][PLAYER_MODEL_HEAD], "p%d_%c_h.all", number, model);
            sprintf(g_playerFileNames[numPlayers][PLAYER_MODEL_LOW], "p%d_%c_l.all", number, model);
            isNew = TRUE;
            for (i = 0; i < numPlayers; i++) {
                if (strcmp(g_playerFileNames[i][PLAYER_MODEL],
                           g_playerFileNames[numPlayers][PLAYER_MODEL]) == 0) {
                    isNew = FALSE;
                }
            }
            if (isNew) {
                Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_MODEL],
                                        &gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL]);
                Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_MODEL_HEAD],
                                        &gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_HEAD]);
                Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_MODEL_LOW],
                                        &gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_LOW]);
            } else {
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL].name[0] = '\0';
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL].archive = NULL;
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL].numFiles = 0;
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_HEAD].name[0] = '\0';
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_HEAD].archive = NULL;
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_HEAD].numFiles = 0;
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_LOW].name[0] = '\0';
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_LOW].archive = NULL;
                gVBResMgr.playerArchives[numPlayers][PLAYER_MODEL_LOW].numFiles = 0;
            }
            sprintf(g_playerFileNames[numPlayers][PLAYER_VARIANT], "p%d_%c%c.all", number, model, variant);
            Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_VARIANT],
                                    &gVBResMgr.playerArchives[numPlayers][PLAYER_VARIANT]);
            archive = &gVBResMgr.playerArchives[numPlayers][PLAYER_ACCESSORIES];
            sprintf(g_playerFileNames[numPlayers][PLAYER_ACCESSORIES], "p%d_as.all", number);
            Load_QueuePackedArchive(s_loadPath, g_playerFileNames[numPlayers][PLAYER_ACCESSORIES], archive);
        }
    }

    if (umpire) {
        archive = &gVBResMgr.umpireArchive;
        sprintf(s_loadPath, "%sumpires\\", s_loadRoot);
        sprintf(g_umpireFileNames[0], "%s.all", umpire);
        Load_QueueArchive(s_loadPath, g_umpireFileNames[0], archive);
    }

    sprintf(s_loadPath, "%sballs\\", s_loadRoot);
    for (ball = balls, i = 0; *ball; ball++, i++) {
        archive = &gVBResMgr.ballArchives[i];
        sprintf(g_ballFileNames[i][0], "%s.all", *ball);
        Load_QueueArchive(s_loadPath, g_ballFileNames[i][0], archive);
    }
    VB_BallDisableAll();

    if (trophy) {
        archive = &gVBResMgr.trophyArchive;
        sprintf(s_loadPath, "%strophies\\", s_loadRoot);
        sprintf(g_trophyFileNames[0], "%s.all", trophy);
        Load_QueueArchive(s_loadPath, g_trophyFileNames[0], archive);
    }

    while (Cr_Update(0x10000) || !Res_IsQueueEmpty() || !Snd_IsReady()) {
        LoadScreen_Draw();
        Res_Update();
        Sound_Update(TRUE, time);
    }
    LoadScreen_Draw();

    for (i = 0; i < g_numPackedArchives; i++) {
        sResArchive *unpacked = g_packedArchives[i]->unpacked;
        u8 *data;
        u32 j;

        Res_AddArchive(g_packedArchives[i]->name, unpacked, sizeof(sResArchive));
        data = (u8 *)unpacked + ((unpacked->numEntries * sizeof(sResArchiveEntry) + 15) / 16 * 16
                                 + sizeof(sResArchive));
        for (j = 0; j < unpacked->numEntries; j++) {
            u32 k;

            for (k = 0; k < NUM_LEVEL_ARCHIVES; k++) {
                archive = &gVBResMgr.levelArchives[k];
                if (strcasecmp(archive->name, unpacked->entries[j].name) == 0) {
                    archive->archive = (sResArchive *)data;
                    Res_AddArchiveFiles((sResArchive *)data);
                }
            }
            data += unpacked->entries[j].size;
        }
        LoadScreen_Draw();
    }
    LoadScreen_Draw();

    for (i = 0; i < NUM_LEVEL_ARCHIVES; i++) {
        archive = &gVBResMgr.levelArchives[i];
        if (archive->archive) {
            archive->unpacked = archive->archive;
            archive->numFiles = archive->archive->numEntries;
        } else {
            archive->numFiles = 0;
        }
    }
    LoadScreen_Draw();
    VB_Res_ConstructLevel(sizes, time);
    VB_Res_ConstructLvlExtras(sizes);
    if (hasPlayers) {
        VB_Res_ConstructPlayers(sizes, players, outfits);
        VB_Res_ConstructAnimations(sizes);
    }
    LoadScreen_Draw();

    archive = &gVBResMgr.umpireArchive;
    if (archive->archive) {
        sAnimState state;
        sAnimFile *file;
        sAnimEntry *entries;
        sAnim *anim;
        int index;

        sprintf(g_umpireFileNames[1], "%s.skn", umpire);
        gUmpire.skin = Res_Load(g_umpireFileNames[1], NULL, 0, &phys, g_umpireFileNames[1]);
        Skin_Setup(gUmpire.skin, phys);
        Skin_AddSize(gUmpire.skin, sizes);
        sprintf(g_umpireFileNames[2], "%s.skl", umpire);
        gUmpire.skel = Res_Load(g_umpireFileNames[2], NULL, 0, &phys2, g_umpireFileNames[2]);
        file = Res_Load("umpireAnim.eab", NULL, 0, &phys2, "umpireAnim.eab");
        index = 0;                              // sic: his animations take the place of those of the women
        g_anims[ANIMS_UMPIRE] = (sAnimEntry *)((u32)file + file->entries);
        entries = g_anims[ANIMS_UMPIRE];
        for (i = 0; i != NUM_UMPIRE_ANIMS; i++, index++) {
            entries[i].index = index;
            entries[i].data = Res_Load(entries[i].name, NULL, 0, &phys2, entries[i].name);
            gVBResMgr.anims[index] = entries[i].data;
            anim = entries[i].data;
            AnimState_Init(&state, anim, NULL);
            Anim_SetRoot(anim, &g_vec3Zero, &g_mat33Identity);
        }
        Umpire_Init(umpire);
    }
    LoadScreen_Draw();

    for (ball = balls, numBalls = 0; *ball; ball++, numBalls++) {
        char name[PATH_SIZE];
        sShape *shape;

        sprintf(name, "Dynlit_%s.shp", *ball);
        shape = Res_Load(name, NULL, 0, NULL, name);
        Rdr_ShapeConstruct(shape, phys);
        Shape_AddSize(shape, sizes);
        g_balls[numBalls].shape = shape;
        g_balls[numBalls].shadow = Res_Load("shadows_ballshad.dsv", NULL, 0, &phys, "shadows_ballshad.dsv");
        Dsv_Setup(g_balls[numBalls].shadow);
        Dsv_AddSize(g_balls[numBalls].shadow, sizes);
        if (g_game.subGame == SUB_GAME_BEACH_BOWLS && numBalls != 0) {
            u32 j;

            for (j = 0; j < g_setup.numBowls; j++) {
                Dsv_AddSize(g_balls[numBalls].shadow, sizes);
                Shape_AddSize(g_balls[numBalls].shape, sizes);
            }
        }
        if (g_game.subGame == SUB_GAME_NERD_SMASH) {
            u32 j;

            for (j = 0; j < 2; j++) {
                Dsv_AddSize(g_balls[numBalls].shadow, sizes);
                Shape_AddSize(g_balls[numBalls].shape, sizes);
            }
        }
    }
    LoadScreen_Draw();

    archive = &gVBResMgr.trophyArchive;
    if (archive->archive) {
        sprintf(g_trophyFileNames[1], "dynlit_%s.shp", trophy);
        gVBResMgr.trophy = Res_Load(g_trophyFileNames[1], NULL, 0, &phys, g_trophyFileNames[1]);
        Rdr_ShapeConstruct(gVBResMgr.trophy, phys2);
        Shape_AddSize(gVBResMgr.trophy, sizes);
    }
    LoadScreen_Draw();

    if (hasPlayers) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            VB_Plyr_SubSkelAnimSet(&g_players[i], 0, ANIM_LEFT_HAND_RELAX1);
            VB_Plyr_SubSkelAnimSet(&g_players[i], 1, ANIM_RIGHT_HAND_RELAX1);
            VB_Plyr_SubSkelAnimSet(&g_players[i], 2, ANIM_FACE_TEST);
        }
    }
    sizes->numBillboards += 2;
    sizes->numClothPos += 2;
    sizes->numClothNorm += 2;
    sizes->numDsvVertices += 2;
    sizes->numColors += 2;
    sizes->numSkin += 2;
    sizes->numTexGen += 2;
    Rdr_FXAddMemData(sizes, 300, 32, 16, 300, 32, 2);
    LoadScreen_Draw();
    Rdr_MemReInit(sizes);
    Mem_SetHeap(gMemSmallHeap);
    LoadScreen_Draw();
    Hud_Show(HUD_FADE);
    Hud_SetOnDark(NULL);
    while (!Hud_IsDark()) {
        LoadScreen_Draw();
    }
}

/* Loads a file into the caller's buffer, and waits for it. Nothing calls it. (prototype name) */
void *VB_Res_PureLoad(void *buffer, u32 *pAddrPhys, const char *name, u32 *size, u32 *pLenPhys) {
    u32 request = Res_QueueLoadTo(buffer, pAddrPhys, name, Res_GetPath(), 0, 0, size, pLenPhys,
                                  RES_QUEUE_ADD);

    while (!Res_IsRequestDone(request)) {
        LoadScreen_Draw();
        Res_Update();
    }
    return buffer;
}

/* Loads the archive of a tutorial, by its name without ".all", the one that all the tutorials share, and the
   pictures of LOAD_TUTORIAL. Comes back when nothing is left in the queue. With NULL it does nothing.
   (invented name) */
void Load_LoadTutorial(char *tutorial) {
    if (tutorial) {
        sAnimArchive *archive;

        strcpy(s_loadRoot, "\\res\\");
        sprintf(s_loadPath, "%straining\\", s_loadRoot);
        archive = &gVBResMgr.tutorialArchives[0];
        sprintf(g_tutorialArchiveNames[0], "%s.all", g_tutorialNames[0]);
        Load_QueueArchive(s_loadPath, g_tutorialArchiveNames[0], archive);
        archive = &gVBResMgr.tutorialArchives[1];
        sprintf(g_tutorialArchiveNames[1], "%s.all", tutorial);
        Load_QueueArchive(s_loadPath, g_tutorialArchiveNames[1], archive);
        while (!Res_IsQueueEmpty()) {
            Res_FinishRequest();
            Res_Update();
        }
        Pictures_Load(LOAD_TUTORIAL);
        s_isTutorialLoaded = TRUE;
    }
}

/* Frees what Load_LoadTutorial() loaded. (invented name) */
void Load_UnloadTutorial(void) {
    u32 i;

    if (s_isTutorialLoaded) {
        s_isTutorialLoaded = FALSE;
        for (i = 0; i < 2; i++) {
            if (gVBResMgr.tutorialArchives[i].archive) {
                Res_ForgetArchive(gVBResMgr.tutorialArchives[i].archive);
                Res_Forget(gVBResMgr.tutorialArchives[i].name);
                Mem_Free(gVBResMgr.tutorialArchives[i].archive);
                gVBResMgr.tutorialArchives[i].archive = NULL;
            }
        }
    }
}

/* Loads an archive, and waits for it. (prototype name) */
sResArchive *VB_Res_LoadAll(const char *name, u32 *size, u32 *pLenPhys) {
    sResArchive *archive;
    u32 phys;
    u32 request = Res_QueueLoad((void **)&archive, &phys, name, Res_GetPath(), 0, 0, size, pLenPhys,
                                RES_QUEUE_ADD | RES_QUEUE_ARCHIVE);

    while (!Res_IsRequestDone(request)) {
        LoadScreen_Draw();
        Res_Update();
    }
    return archive;
}

/* Gives the renderer the memory that the menus need. (prototype name) */
void VB_Res_SetupFrontEndRdrMem(void) {
    memset(&g_loadMemSizes, 0, sizeof(g_loadMemSizes));
    g_loadMemSizes.numSkin += 46080;
    g_loadMemSizes.numTexGen += 21504;
    g_loadMemSizes.numColors += 51200;
    Rdr_MemReInit(&g_loadMemSizes);
}

/* Loads the textures of a skin, and gives their addresses. (prototype name) */
void VB_Res_RegenerateTextureList(sSkin *skin, sRdrTexture **textures) {
    char (*names)[RES_NAME_SIZE] = skin->textureNames->names;
    u32 i;

    for (i = 0; i < skin->numTextures; i++) {
        textures[i] = Res_Load(names[i], NULL, 0, NULL, "sRdrTexture");
        Rdr_TexConstruct(textures[i], 0);
    }
}

/* Sets up every file of the archives of the level, which are in memory already. The archive says what a file
   is, and its name says when it is shown, which wind moves it... (prototype name) */
static void VB_Res_ConstructLevel(sRdrMemSizes *sizes, u32 time) {
    char name[64];
    void *phys;
    void *phys2;
    int position;
    sAnimArchive *archive;
    sResArchive *files;
    u32 i;
    int wind;

    memset(gVBResMgr.shapeFlags, 0, sizeof(gVBResMgr.shapeFlags));
    memset(gVBResMgr.reflectedFlags, 0, sizeof(gVBResMgr.reflectedFlags));
    memset(gVBResMgr.clothFlags, 0, sizeof(gVBResMgr.clothFlags));
    memset(gVBResMgr.litShapeFlags, 0, sizeof(gVBResMgr.litShapeFlags));
    memset(gVBResMgr.vbSkinFlags, 0, sizeof(gVBResMgr.vbSkinFlags));
    memset(gVBResMgr.animObjectFlags, 0, sizeof(gVBResMgr.animObjectFlags));
    gVBResMgr.numSprites = 0;
    gVBResMgr.numShapes = 0;
    gVBResMgr.numReflectedSprites = 0;
    gVBResMgr.numReflectedShapes = 0;

    archive = &gVBResMgr.levelArchives[LEVEL_REFLECTED];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        char *found;

        if (strstr(files->entries[i].name, ".spr")) {
            gVBResMgr.reflectedSprites[gVBResMgr.numReflectedSprites] =
                Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
            Bb_Setup(gVBResMgr.reflectedSprites[gVBResMgr.numReflectedSprites], phys);
            Bb_AddSize(gVBResMgr.reflectedSprites[gVBResMgr.numReflectedSprites], sizes);
            gVBResMgr.numReflectedSprites++;
        } else {
            gVBResMgr.reflectedShapes[gVBResMgr.numReflectedShapes] =
                Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
            Rdr_ShapeConstruct(gVBResMgr.reflectedShapes[gVBResMgr.numReflectedShapes], phys);
            Shape_AddSize(gVBResMgr.reflectedShapes[gVBResMgr.numReflectedShapes], sizes);
            // sic: the names of the files are taken by the number of shapes, here and below
            if (strstr(files->entries[gVBResMgr.numReflectedShapes].name, "_c_")) {
                gVBResMgr.reflectedFlags[gVBResMgr.numReflectedShapes] |= SHOW_NOT_ON_COURT;
            }
            if (strstr(files->entries[gVBResMgr.numReflectedShapes].name, "_r_")) {
                gVBResMgr.reflectedFlags[gVBResMgr.numReflectedShapes] |= SHOW_ONLY_ON_COURT;
            }
            found = strstr(files->entries[gVBResMgr.numReflectedShapes].name, "_z");
            if (found) {
                Load_AddHouseParts(found, &gVBResMgr.reflectedFlags[gVBResMgr.numReflectedShapes]);
            }
            gVBResMgr.numReflectedShapes++;
        }
    }

    archive = &gVBResMgr.levelArchives[LEVEL_REFLECTED_LIT];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.reflectedLitShapes[i] =
            Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
        Rdr_ShapeConstruct(gVBResMgr.reflectedLitShapes[i], phys);
        Shape_AddSize(gVBResMgr.reflectedLitShapes[i], sizes);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_WATERS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.waters[i] = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
        Rdr_ShapeConstruct(gVBResMgr.waters[i], phys);
        Shape_AddSize(gVBResMgr.waters[i], sizes);
    }

    gVBResMgr.levelStats = Res_Load("lvl.dat", NULL, 0, &phys2, "Level stats");
    for (wind = 0; wind < LEVEL_WINDS; wind++) {
        g_winds[wind].yaw = gVBResMgr.levelStats->winds[wind].yaw;
        g_winds[wind].gustPeriod = gVBResMgr.levelStats->winds[wind].gustPeriod;
        g_winds[wind].maxStrength = gVBResMgr.levelStats->winds[wind].maxStrength;
        g_winds[wind].minStrength = gVBResMgr.levelStats->winds[wind].minStrength;
        g_winds[wind].yawRange = gVBResMgr.levelStats->winds[wind].yawRange;
        g_winds[wind].yawPeriod = gVBResMgr.levelStats->winds[wind].yawPeriod;
        g_winds[wind].pitch = gVBResMgr.levelStats->winds[wind].pitch;
    }
    Vec3_Copy(&g_sun.position, &gVBResMgr.levelStats->sunPosition);
    Vec3_Copy(&g_sun.direction, &gVBResMgr.levelStats->sunPosition);
    Vec3_ScaleBy(&g_sun.direction, -1.0f);
    Vec3_NormalizeFast(&g_sun.direction);
    if (gVBResMgr.levelStats->numOriginators) {
        Crowd_Init(gVBResMgr.levelStats->numOriginators);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_SOUNDS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.sounds[i] = Res_Load(files->entries[i].name, NULL, 0, &phys2, files->entries[i].name);
        LevelSounds_Link(gVBResMgr.sounds[i]);
        Sound_SetLevel(gVBResMgr.sounds[i]);
    }

    g_switches.numTriangles = 0;
    g_switches.largestTriangles = 0;
    g_switches.numStrips = 0;
    g_switches.numTextures = 0;
    g_switches.textureSize = 0;
    archive = &gVBResMgr.levelArchives[LEVEL_SHAPES];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        int isSky = FALSE;
        int sky;

        for (sky = 0; sky < NUM_SKY_SHAPES; sky++) {
            if (strcmp(files->entries[i].name, g_skyShapeNames[sky]) == 0) {
                sShape *shape;

                g_skyShapes[sky] = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
                Rdr_ShapeConstruct(g_skyShapes[sky], phys);
                Shape_AddSize(g_skyShapes[sky], sizes);
                shape = g_skyShapes[sky];
                g_switches.numTriangles += shape->numTriangles;
                g_switches.numStrips += shape->numStrips;
                g_switches.numTextures += shape->numTextures;
                g_switches.textureSize += shape->textureSize;
                if (g_switches.largestTriangles < shape->numTriangles) {
                    g_switches.largestTriangles = shape->numTriangles;
                    strcpy(g_switches.largestName, files->entries[i].name);
                }
                isSky = TRUE;
            }
        }
        if (strstr(files->entries[i].name, "sand_")) {
            sShape *sand = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);

            Rdr_ShapeConstruct(sand, 0);
            Lights_SetColors(gVBResMgr.levelStats->lights);
            Sand_SetColor(sand);
        } else if (!isSky) {
            if (strstr(files->entries[i].name, ".spr")) {
                gVBResMgr.sprites[gVBResMgr.numSprites] =
                    Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
                Bb_Setup(gVBResMgr.sprites[gVBResMgr.numSprites], phys);
                Bb_AddSize(gVBResMgr.sprites[gVBResMgr.numSprites], sizes);
                gVBResMgr.numSprites++;
            } else {
                char *found;
                sShape *shape;

                gVBResMgr.shapes[gVBResMgr.numShapes] =
                    Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
                VB_Res_FixupMissingPrelitTextures(gVBResMgr.shapes[gVBResMgr.numShapes],
                                                  files->entries[i].name);
                Rdr_ShapeConstruct(gVBResMgr.shapes[gVBResMgr.numShapes], phys);
                Shape_AddSize(gVBResMgr.shapes[gVBResMgr.numShapes], sizes);
                shape = gVBResMgr.shapes[gVBResMgr.numShapes];
                g_switches.numTriangles += shape->numTriangles;
                g_switches.numStrips += shape->numStrips;
                g_switches.numTextures += shape->numTextures;
                g_switches.textureSize += shape->textureSize;
                if (strstr(files->entries[i].name, "_c_")) {
                    gVBResMgr.shapeFlags[i] |= SHOW_NOT_ON_COURT;      // sic: by the number of the file
                }
                if (strstr(files->entries[i].name, "_r_")) {
                    gVBResMgr.shapeFlags[i] |= SHOW_ONLY_ON_COURT;
                }
                found = strstr(files->entries[i].name, "_z");
                if (found) {
                    Load_AddHouseParts(found, &gVBResMgr.shapeFlags[gVBResMgr.numShapes]);
                }
                if (g_switches.largestTriangles < gVBResMgr.shapes[gVBResMgr.numShapes]->numTriangles) {
                    g_switches.largestTriangles = gVBResMgr.shapes[gVBResMgr.numShapes]->numTriangles;
                    strcpy(g_switches.largestName, files->entries[i].name);
                }
                gVBResMgr.numShapes++;
            }
        }
    }

    archive = &gVBResMgr.levelArchives[LEVEL_LIT_SHAPES];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        char *found;

        gVBResMgr.litShapes[i] = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
        Rdr_ShapeConstruct(gVBResMgr.litShapes[i], phys);
        Shape_AddSize(gVBResMgr.litShapes[i], sizes);
        if (strstr(files->entries[i].name, "_c_")) {
            gVBResMgr.litShapeFlags[i] |= SHOW_NOT_ON_COURT;
        }
        if (strstr(files->entries[i].name, "_r_")) {
            gVBResMgr.litShapeFlags[i] |= SHOW_ONLY_ON_COURT;
        }
        found = strstr(files->entries[i].name, "_z");
        if (found) {
            Load_AddHouseParts(found, &gVBResMgr.litShapeFlags[i]);
        }
    }

    archive = &gVBResMgr.levelArchives[LEVEL_SHADOW_SHAPES];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.shadowShapes[i] = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
        Rdr_ShapeConstruct(gVBResMgr.shadowShapes[i], phys);
        Shape_AddSize(gVBResMgr.shadowShapes[i], sizes);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_SKINS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.skins[i] = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
        Skin_Setup(gVBResMgr.skins[i], phys);
        Skin_AddSize(gVBResMgr.skins[i], sizes);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_SHADOW_SKINS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.shadowSkins[i] = Res_Load(files->entries[i].name, NULL, 0, &phys, files->entries[i].name);
        Skin_Setup(gVBResMgr.shadowSkins[i], phys);
        Skin_AddSize(gVBResMgr.shadowSkins[i], sizes);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_SKELETONS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.skels[i] = Res_Load(files->entries[i].name, NULL, 0, &phys2, files->entries[i].name);
        Body_Init(NULL, gVBResMgr.skels[i], NULL, TRUE);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_PATHS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        gVBResMgr.paths[i] = Res_Load(files->entries[i].name, NULL, 0, &phys2, files->entries[i].name);
        Path_LinkSet(gVBResMgr.paths[i]);
    }

    archive = &gVBResMgr.levelArchives[LEVEL_CAMERAS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        u32 index = i + g_numGameCams;

        gVBResMgr.gameCams[index] = Res_Load(files->entries[i].name, NULL, 0, &phys2,
                                             files->entries[i].name);
        GameCam_Link(gVBResMgr.gameCams[index]);
    }

    if (g_setup.levelArchive == LEVEL_CREDITS || g_setup.levelArchive == LEVEL_NERD_SMASH) {
        g_isLevelReversed = FALSE;
    } else {
        g_isLevelReversed = Random_GetFloat() < 0.5f;
    }
    VB_Cam_SetInGameSide(g_isLevelReversed);

    archive = &gVBResMgr.levelArchives[LEVEL_STATS];
    files = archive->archive;
    for (i = 0; i < archive->numFiles; i++) {
        if (strstr(files->entries[i].name, "fx_")) {
            Fx_AddFile(Res_Load(files->entries[i].name, NULL, 0, &phys2, files->entries[i].name),
                       files->entries[i].name);
            Fx_SetStrength(1.0f);
        }
    }

    // The first half are the cloths, and the second their particles
    archive = &gVBResMgr.levelArchives[LEVEL_CLOTHS];
    files = archive->archive;
    if (archive->numFiles) {
        for (i = archive->numFiles / 2; i < archive->numFiles; i++) {
            char *found;

            gVBResMgr.cloths[i - archive->numFiles / 2] =
                Res_Load(files->entries[i].name, NULL, 0, NULL, files->entries[i].name);
            if (strstr(files->entries[i].name, "_w")) {
                sscanf(strstr(files->entries[i].name, "_w"), "_w%u",
                       &gVBResMgr.clothWinds[i - archive->numFiles / 2]);
            } else {
                gVBResMgr.clothWinds[i - archive->numFiles / 2] = 0;
            }
            // sic: the names of the cloth, and not of its particles, below
            if (strstr(files->entries[i - archive->numFiles / 2].name, "_c_")) {
                gVBResMgr.clothFlags[i - archive->numFiles / 2] |= SHOW_NOT_ON_COURT;
            }
            if (strstr(files->entries[i - archive->numFiles / 2].name, "_r_")) {
                gVBResMgr.clothFlags[i - archive->numFiles / 2] |= SHOW_ONLY_ON_COURT;
            }
            found = strstr(files->entries[i].name, "_z");
            if (found) {
                Load_AddHouseParts(found, &gVBResMgr.clothFlags[i]);   // sic: by `i`, not by the cloth
            }
        }
        for (i = 0; i < archive->numFiles / 2; i++) {
            sVBParticleSystem *system;

            gVBResMgr.cloths[i]->particles =
                Res_Load(files->entries[i].name, NULL, 0, NULL, files->entries[i].name);
            VBPart_Link(gVBResMgr.cloths[i]->particles);
            VB_Res_FixupMissingClothTextures(gVBResMgr.cloths[i], files->entries[i].name);
            Cloth_Setup(gVBResMgr.cloths[i], gVBResMgr.cloths[i]->particles);
            Cloth_AddSize(gVBResMgr.cloths[i], sizes);
            VBPart_SetTime(gVBResMgr.cloths[i]->particles, time);
            system = gVBResMgr.cloths[i]->particles;
            if (system->flags & VBPART_SWAY_X) {
                Net_SetBall(system);
            } else if (!(system->flags & VBPART_SWAY_Y)) {
                Vec3_Set(&system->gravity.xyz, 0.0f, -9.8f, 0.0f);
            }
        }
    }

    // All the trees, then their particles, skeletons and skins
    archive = &gVBResMgr.levelArchives[LEVEL_TREES];
    files = archive->archive;
    if (archive->numFiles) {
        u32 numTrees = files->numEntries / 4;
        u32 file = 0;

        for (i = 0; i < numTrees; i++, file++) {
            gVBResMgr.vbSkins[i] =
                Res_Load(files->entries[file].name, NULL, 0, &phys2, files->entries[file].name);
            if (strstr(files->entries[file].name, "_w")) {
                sscanf(strstr(files->entries[file].name, "_w"), "_w%u", &gVBResMgr.vbSkinWinds[i]);
            } else {
                gVBResMgr.vbSkinWinds[i] = 0;
            }
            if (strstr(files->entries[file].name, "_c_")) {
                gVBResMgr.vbSkinFlags[file] |= SHOW_NOT_ON_COURT;
            }
            if (strstr(files->entries[file].name, "_r_")) {
                gVBResMgr.vbSkinFlags[file] |= SHOW_ONLY_ON_COURT;
            }
        }
        for (i = 0; i < numTrees; i++) {
            gVBResMgr.vbSkins[i]->system =
                Res_Load(files->entries[file].name, NULL, 0, &phys2, files->entries[file].name);
            VBPart_Link(gVBResMgr.vbSkins[i]->system);
            file++;
        }
        for (i = 0; i < numTrees; i++) {
            gVBResMgr.vbSkins[i]->skel =
                Res_Load(files->entries[file].name, NULL, 0, &phys2, files->entries[file].name);
            file++;
        }
        for (i = 0; i < numTrees; i++) {
            gVBResMgr.vbSkins[i]->skin =
                Res_Load(files->entries[file].name, NULL, 0, &phys2, files->entries[file].name);
            Skin_Setup(gVBResMgr.vbSkins[i]->skin, phys2);
            Skin_AddSize(gVBResMgr.vbSkins[i]->skin, sizes);
            file++;
        }
    }

    archive = &gVBResMgr.levelArchives[LEVEL_ANIM_OBJECTS];
    files = archive->archive;
    {
        u32 first = gVBNumPathAnim;

        for (i = 0; i < archive->numFiles; i++) {
            char *fileName = files->entries[i].name;
            void *file = Res_Load(fileName, NULL, 0, &phys2, fileName);

            if (strstr(fileName, ".paf")) {
                char *found;

                gVBResMgr.animObjects[gVBNumPathAnim] = file;
                AnimObject_Link(file);
                if (strstr(fileName, "_c_")) {
                    gVBResMgr.animObjectFlags[gVBNumPathAnim] |= SHOW_NOT_ON_COURT;
                }
                if (strstr(fileName, "_r_")) {
                    gVBResMgr.animObjectFlags[gVBNumPathAnim] |= SHOW_ONLY_ON_COURT;
                }
                found = strstr(fileName, "_z");
                if (found) {
                    Load_AddHouseParts(found, &gVBResMgr.animObjectFlags[gVBNumPathAnim]);
                }
                gVBNumPathAnim++;
            } else if (strstr(fileName, ".shp")) {
                Rdr_ShapeConstruct(file, phys);
                Shape_AddSize(file, sizes);
            } else if (strstr(fileName, ".skn")) {
                Skin_Setup(file, phys);
                Skin_AddSize(file, sizes);
            }
        }
        for (i = first; i < gVBNumPathAnim; i++) {
            AnimObject_Load(gVBResMgr.animObjects[i]);
            gVBResMgr.animObjects[i]->flags |= ANIM_OBJECT_DRAWN;
        }
    }

    archive = &gVBResMgr.levelArchives[LEVEL_CROWD];
    files = archive->archive;
    if (archive->numFiles) {
        for (i = 0; i < files->numEntries; i++) {
            char *fileName = files->entries[i].name;
            void *file = Res_Load(fileName, NULL, 0, &phys2, fileName);

            if (strstr(fileName, ".skl")) {
                Crowd_SetSkel(file);
            } else if (strstr(fileName, ".skn")) {
                sscanf(fileName, "crowd_skin_%s.skn", name);
                Skin_Setup(file, phys);
                Crowd_AddSkin(file, name);
            } else if (strstr(fileName, ".anm")) {
                Crowd_AddAnim(file);
            } else if (strstr(fileName, ".spr")) {
                sscanf(fileName, "crowd_pos%d_%s.spr", &position, name);
                Bb_Setup(file, phys);
                Crowd_AddSprite(file, name);
            }
        }
        Crowd_FinishLoading();
        Crowd_AddSizes(sizes);
    }
}

/* Loads "loading.all" of a level, after what VB_Res_LoadFE() loaded in memory, and the pictures of
   LOAD_LEVEL: the logo of the level and the back of the loading screen. Does nothing but turn the replays off
   if they are loaded already. (invented name) */
void Load_LoadLevelPictures(char *level) {
    VB_Game_DisableReplays();
    if (!s_areLevelPicturesLoaded) {
        sAnimArchive *archive;

        strcpy(s_loadRoot, "\\res\\");
        sprintf(s_loadPath, "%s%s\\", s_loadRoot, level);
        Res_SetPath(s_loadPath);
        archive = &gVBResMgr.loadingArchive;
        archive->archive =
            (sResArchive *)(((u32)gVBResMgr.frontEndArchive.archive + gVBResMgr.frontEndArchive.size + 15)
                            / 16 * 16);
        strcpy(archive->name, "loading.all");
        archive->numFiles =
            Res_LoadArchiveTo(archive->archive, NULL, archive->name, &archive->size, NULL)->numEntries;
        Pictures_Load(LOAD_LEVEL);
        VB_Hud_LoadSprites(LOAD_LEVEL);
        s_areLevelPicturesLoaded = TRUE;
    }
}

/* Forgets what Load_LoadLevelPictures() loaded. (invented name) */
void Load_UnloadLevelPictures(void) {
    if (s_areLevelPicturesLoaded) {
        Res_ForgetArchive(gVBResMgr.loadingArchive.archive);
        gVBResMgr.inGameArchive.archive = NULL;     // sic: not the one that was forgotten
        s_areLevelPicturesLoaded = FALSE;
    }
}

/* Loads what every match uses, "ingame.all": cameras, objects that move, models and pictures.
   (invented name) */
static void Load_LoadInGame(sRdrMemSizes *sizes) {
    sResArchive *loaded;
    sAnimArchive *archive;
    void *phys;
    u32 i;

    Res_SetPath("\\res\\");
    loaded = Res_LoadArchive("ingame.all", NULL, 0);
    archive = &gVBResMgr.inGameArchive;
    archive->archive = loaded;
    archive->numFiles = loaded->numEntries;
    strcpy(archive->name, "ingame.all");
    for (i = 0; i < loaded->numEntries; i++) {
        const char *name = loaded->entries[i].name;
        void *file = Res_Load(name, NULL, 0, &phys, name);

        if (strstr(name, ".cam")) {
            gVBResMgr.gameCams[g_numGameCams] = file;
            GameCam_Link(file);
            g_numGameCams++;
        }
        if (strstr(name, ".paf")) {
            gVBResMgr.animObjects[gVBNumPathAnim++] = file;
            AnimObject_Link(file);
        } else if (strstr(name, ".shp")) {
            Rdr_ShapeConstruct(file, phys);
            Shape_AddSize(file, sizes);
        } else if (strstr(name, ".skn")) {
            Skin_Setup(file, phys);
            Skin_AddSize(file, sizes);
        }
    }
    Game_LoadFont(1);
    Pictures_Load(LOAD_MATCH);
    VB_Hud_LoadSprites(LOAD_MATCH);
    VB_Hud_Init();
    Marks_Init();
}

/* Loads the pictures of the front end, at the start of the memory that the menus and the level share.
   (prototype name) */
void VB_Res_LoadFE(void) {
    VB_Game_DisableReplays();
    if (!g_isFrontEndLoaded) {
        sAnimArchive *archive;

        Res_SetPath("\\res\\");
        archive = &gVBResMgr.frontEndArchive;
        archive->archive = (sResArchive *)g_replays.states;
        strcpy(archive->name, "fe.all");
        archive->numFiles =
            Res_LoadArchiveTo(archive->archive, NULL, archive->name, &archive->size, NULL)->numEntries;
        Pictures_Load(LOAD_FRONT_END);
        VB_Hud_LoadSprites(LOAD_FRONT_END);
        g_isFrontEndLoaded = TRUE;
    }
}

/* Forgets what VB_Res_LoadFE() loaded. (prototype name) */
void VB_Res_UnloadFE(void) {
    if (g_isFrontEndLoaded) {
        Res_ForgetArchive(gVBResMgr.frontEndArchive.archive);
        gVBResMgr.frontEndArchive.archive = NULL;
        g_isFrontEndLoaded = FALSE;
    }
}

/* Sets up what only some games add to their level: the ice court, the sub games, the credits, and the beach
   house, which shows some of it only once it is unlocked, or only until then. (prototype name) */
static void VB_Res_ConstructLvlExtras(sRdrMemSizes *sizes) {
    char name[PATH_SIZE];
    char fileName[PATH_SIZE];
    char partName[32];
    sRdrMemSizes largest;
    sRdrMemSizes one;
    void *phys;
    sShape *shape;
    u32 i;

    gVBResMgr.numExtraShapes = 0;
    if (g_setup.levelArchive == LEVEL_ICE_COURT) {
        u32 numObjects = gVBNumPathAnim;
        u32 zone;
        const char *letters = "abc";

        for (zone = 0; zone < ICE_ZONES; zone++) {
            u32 part;
            u32 numPieces = 0;

            strcpy(name, "anim_zone");
            sprintf(name, "%s%i", name, zone + 1);
            for (part = 0; part < 3; part++) {
                u32 piece;

                strcpy(partName, name);
                sprintf(partName, "%s%c", partName, letters[part]);
                for (piece = 0; piece < ICE_ZONE_PIECES; piece++) {
                    sAnimObject *object;

                    sprintf(fileName, "%s%02i.paf", partName, piece);
                    if (!Res_IsLoaded(fileName)) {
                        break;
                    }
                    object = Res_Load(fileName, NULL, 0, &phys, fileName);
                    gVBResMgr.animObjects[numObjects] = object;
                    AnimObject_Link(object);
                    g_iceCourt.zones[zone].pieces[numPieces] = numObjects;
                    object->flags |= ANIM_OBJECT_DRAWN;
                    if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
                        strcpy(&fileName[strlen(fileName) - 3], "shp");
                        shape = Res_Load(fileName, NULL, 0, &phys, fileName);
                        object->shape->ctrl.state = PATH_PAUSED;
                        object->shape->position->ctrl->state = PATH_PAUSED;
                        object->shape->rotation->ctrl->state = PATH_PAUSED;
                        object->shape->ctrl.mode = PATH_ONCE;
                        object->shape->position->ctrl->mode = PATH_ONCE;
                        object->shape->rotation->ctrl->mode = PATH_ONCE;
                        object->shape->position->path->closed = FALSE;
                        object->shape->ctrl.flags &= ~PATH_CTRL_CLOSED;
                        Rdr_ShapeConstruct(shape, phys);
                        Shape_AddSize(shape, sizes);
                    }
                    AnimObject_Load(object);
                    numPieces++;
                    numObjects++;
                }
                g_iceCourt.zones[zone].numPieces[part] = piece;
            }
        }
        g_iceCourt.numPieces = numObjects - gVBNumPathAnim;
    }

    if (g_game.subGame != SUB_GAME_NONE) {
        if (g_game.subGame == SUB_GAME_BEACH_BOWLS) {
            g_bowls.court = Res_Load("prelit_zcourt01.shp", NULL, 0, &phys, "prelit_zcourt01.shp");
            Rdr_ShapeConstruct(g_bowls.court, phys);
            Shape_AddSize(g_bowls.court, sizes);
        }
        if (g_game.subGame == SUB_GAME_NERD_SMASH) {
            u32 anim = 0;
            u32 kind;
            u32 index;

            memset(&largest, 0, sizeof(largest));
            gVBResMgr.animObjects[gVBNumPathAnim] =
                Res_Load("anim_shadow02.paf", NULL, 0, &phys, "anim_shadow02.paf");
            AnimObject_Link(gVBResMgr.animObjects[gVBNumPathAnim]);
            if (gVBResMgr.animObjects[gVBNumPathAnim]->flags & ANIM_OBJECT_HAS_SHAPE) {
                sShape *shape = Res_Load("anim_shadow02.shp", NULL, 0, &phys, "anim_shadow02.shp");

                Rdr_ShapeConstruct(shape, phys);
                Shape_AddSize(shape, sizes);
            } else {
                sSkin *skin = Res_Load("anim_shadow02.skn", NULL, 0, &phys, "anim_shadow02.skn");

                Skin_Setup(skin, phys);
                Skin_AddSize(skin, sizes);
            }
            AnimObject_Load(gVBResMgr.animObjects[gVBNumPathAnim]);
            gVBResMgr.animObjects[gVBNumPathAnim]->flags |= ANIM_OBJECT_DRAWN;
            gVBNumPathAnim++;
            g_nerdShared.firstObject = gVBNumPathAnim;
            for (; g_nerdAnimNames[anim][0] != '\0'; anim++) {
                for (kind = 0; g_nerdNames[kind][0] != '\0'; kind++) {
                    memset(&one, 0, sizeof(one));
                    strcpy(name, "anim_");
                    strcat(name, g_nerdNames[kind]);
                    strcat(name, g_nerdAnimNames[anim]);
                    strcat(name, "_dynlit");
                    strcpy(fileName, name);
                    strcat(fileName, ".paf");
                    gVBResMgr.animObjects[gVBNumPathAnim] = Res_Load(fileName, NULL, 0, &phys, fileName);
                    AnimObject_Link(gVBResMgr.animObjects[gVBNumPathAnim]);
                    if (gVBResMgr.animObjects[gVBNumPathAnim]->flags & ANIM_OBJECT_HAS_SHAPE) {
                        if (anim == 1 && !g_nerdKinds[kind].isLooped) {         // "_hit"
                            gVBResMgr.animObjects[gVBNumPathAnim]->shape->ctrl.mode = PATH_ONCE;
                            gVBResMgr.animObjects[gVBNumPathAnim]->shape->position->ctrl->mode = PATH_ONCE;
                            gVBResMgr.animObjects[gVBNumPathAnim]->shape->rotation->ctrl->mode = PATH_ONCE;
                        }
                        strcpy(fileName, name);
                        strcat(fileName, ".shp");
                        shape = Res_Load(fileName, NULL, 0, &phys, fileName);
                        Rdr_ShapeConstruct(shape, phys);
                        shape->flags &= ~(SHAPE_FLAG_EVEN | SHAPE_FLAG_ODD);
                        Shape_AddSize(shape, &one);
                    }
                    if (gVBResMgr.animObjects[gVBNumPathAnim]->flags & ANIM_OBJECT_HAS_SKIN) {
                        sSkin *skin;

                        if (anim == 1 && !g_nerdKinds[kind].isLooped) {         // "_hit"
                            gVBResMgr.animObjects[gVBNumPathAnim]->skinned->mode = PATH_ONCE;
                        }
                        strcpy(fileName, name);
                        strcat(fileName, ".skn");
                        skin = Res_Load(fileName, NULL, 0, &phys, fileName);
                        Skin_Setup(skin, phys);
                        skin->flags &= ~(SHAPE_FLAG_EVEN | SHAPE_FLAG_ODD);
                        Skin_AddSize(skin, &one);
                    }
                    if (largest.numSkin < one.numSkin) {
                        largest.numSkin = one.numSkin;
                    }
                    if (largest.numColors < one.numColors) {
                        largest.numColors = one.numColors;
                    }
                    if (largest.numTexGen < one.numTexGen) {
                        largest.numTexGen = one.numTexGen;
                    }
                    gVBNumPathAnim++;
                }
            }
            sizes->numColors += largest.numColors * NUM_NERDS;
            sizes->numSkin += largest.numSkin * NUM_NERDS;
            sizes->numTexGen += largest.numTexGen * NUM_NERDS;
            for (i = g_nerdShared.firstObject; i < gVBNumPathAnim; i++) {
                AnimObject_Load(gVBResMgr.animObjects[i]);
            }
            Pictures_Load(LOAD_NERD_SMASH);

            index = gVBResMgr.levelArchives[LEVEL_TREES].numFiles / 4;
            gVBResMgr.vbSkins[index] = Res_Load("tree_tree02.tre", NULL, 0, &phys, "tree_tree02.tre");
            gVBResMgr.vbSkinWinds[index] = 0;
            gVBResMgr.vbSkins[index]->system =
                Res_Load("tree_tree02.ptl", NULL, 0, &phys, "tree_tree02.ptl");
            VBPart_Link(gVBResMgr.vbSkins[index]->system);
            gVBResMgr.vbSkins[index]->skel = Res_Load("tree_tree02.skl", NULL, 0, &phys, "tree_tree02.skl");
            gVBResMgr.vbSkins[index]->skin = Res_Load("tree_tree02.skn", NULL, 0, &phys, "tree_tree02.skn");
            Skin_Setup(gVBResMgr.vbSkins[index]->skin, phys);
            Skin_AddSize(gVBResMgr.vbSkins[index]->skin, sizes);
            gVBResMgr.levelArchives[LEVEL_TREES].numFiles += 4;

            for (i = 0; g_nerdShapeNames[i][0] != '\0'; i++) {
                gVBResMgr.shapes[gVBResMgr.numShapes] =
                    Res_Load(g_nerdShapeNames[i], NULL, 0, &phys, g_nerdLevelNames[i]);     // sic: the tag
                Rdr_ShapeConstruct(gVBResMgr.shapes[gVBResMgr.numShapes], phys);
                Shape_AddSize(gVBResMgr.shapes[gVBResMgr.numShapes], sizes);
                gVBResMgr.numShapes++;
            }
        }
        if (g_game.subGame >= SUB_GAME_TUT_SERVE && g_game.subGame <= SUB_GAME_TUT_BLOCK) {
            u32 first = gVBResMgr.numShapes;

            g_tutServe.zone.firstPicture = first;
            g_tutMove.zone.firstPicture = first;
            g_tutMove.unk5C.firstPicture = first;
            g_tutSet.zone.firstPicture = first;
            g_tutAttack.zone.firstPicture = first;
            g_tutAttack.otherZone.firstPicture = first;
            g_tutBlock.zone.firstPicture = first;
            for (i = 0; g_zonePictureNames[i][0] != '\0'; i++) {
                gVBResMgr.shapes[first] =
                    Res_Load(g_zonePictureNames[i], NULL, 0, &phys, g_zonePictureNames[i]);
                Rdr_ShapeConstruct(gVBResMgr.shapes[first], phys);
                Shape_AddSize(gVBResMgr.shapes[first], sizes);
                first++;
            }
        }
    } else {
        if (g_setup.levelArchive == LEVEL_CREDITS) {
            u32 next = gVBResMgr.numShapes;
            sAnimArchive *extras = &gVBResMgr.levelArchives[LEVEL_EXTRAS];
            sResArchive *archive = extras->archive;

            for (i = 0; i < extras->numFiles; i++) {
                if (strcmp("prelit_zcourt01.shp", archive->entries[i].name) != 0) {
                    gVBResMgr.shapes[next] =
                        Res_Load(archive->entries[i].name, NULL, 0, &phys, archive->entries[i].name);
                    Rdr_ShapeConstruct(gVBResMgr.shapes[next], phys);
                    Shape_AddSize(gVBResMgr.shapes[next], sizes);
                    next++;
                    gVBResMgr.numExtraShapes++;
                }
            }
        }
        if (g_setup.levelArchive == LEVEL_NERD_SMASH) {
            for (i = 0; g_nerdLevelNames[i][0] != '\0'; i++) {
                gVBResMgr.shapes[gVBResMgr.numShapes] =
                    Res_Load(g_nerdLevelNames[i], NULL, 0, &phys, g_nerdLevelNames[i]);
                Rdr_ShapeConstruct(gVBResMgr.shapes[gVBResMgr.numShapes], phys);
                Shape_AddSize(gVBResMgr.shapes[gVBResMgr.numShapes], sizes);
                gVBResMgr.numShapes++;
            }
        }
        if (g_setup.levelArchive == LEVEL_BEACH_HOUSE && g_setup.type == SETUP_BEACH_HOUSE) {
            sAnimArchive *extras = &gVBResMgr.levelArchives[LEVEL_EXTRAS];
            sResArchive *archive = extras->archive;
            u32 file;
            u32 j;

            for (file = 0; file < extras->numFiles; file++) {
                for (j = 0; j < NUM_HOUSE_FILES; j++) {
                    if (strcasecmp(g_houseFiles[j].name, archive->entries[file].name) == 0) {
                        if (Profile_IsUnlocked(g_houseFiles[j].unlock) == g_houseFiles[j].isUnlocked) {
                            char *found;                // in the name of the file

                            if (strstr(g_houseFiles[j].name, "ANIM_")) {
                                gVBResMgr.animObjects[gVBNumPathAnim] =
                                    Res_Load(archive->entries[file].name, NULL, 0, &phys,
                                             archive->entries[file].name);
                                AnimObject_Link(gVBResMgr.animObjects[gVBNumPathAnim]);
                                found = strstr(archive->entries[file].name, ".");
                                if (gVBResMgr.animObjects[gVBNumPathAnim]->flags & ANIM_OBJECT_HAS_SHAPE) {
                                    sShape *shape;

                                    strcpy(found, ".shp");
                                    shape = Res_Load(archive->entries[file].name, NULL, 0, &phys,
                                                     archive->entries[file].name);
                                    Rdr_ShapeConstruct(shape, phys);
                                    Shape_AddSize(shape, sizes);
                                } else {
                                    sSkin *skin;

                                    strcpy(found, ".skn");
                                    skin = Res_Load(archive->entries[file].name, NULL, 0, &phys,
                                                    archive->entries[file].name);
                                    Skin_Setup(skin, phys);
                                    Skin_AddSize(skin, sizes);
                                }
                                found = strstr(archive->entries[file].name, "_z");
                                if (found) {
                                    Load_AddHouseParts(found, &gVBResMgr.animObjectFlags[gVBNumPathAnim]);
                                }
                                AnimObject_Load(gVBResMgr.animObjects[gVBNumPathAnim]);
                                gVBResMgr.animObjects[gVBNumPathAnim]->flags |= ANIM_OBJECT_DRAWN;
                                gVBNumPathAnim++;
                            } else {
                                gVBResMgr.shapes[gVBResMgr.numShapes] =
                                    Res_Load(archive->entries[file].name, NULL, 0, &phys,
                                             archive->entries[file].name);
                                Rdr_ShapeConstruct(gVBResMgr.shapes[gVBResMgr.numShapes], phys);
                                Shape_AddSize(gVBResMgr.shapes[gVBResMgr.numShapes], sizes);
                                found = strstr(archive->entries[file].name, "_z");
                                if (found) {
                                    Load_AddHouseParts(found, &gVBResMgr.shapeFlags[gVBResMgr.numShapes]);
                                }
                                gVBResMgr.numShapes++;
                            }
                        }
                        break;
                    }
                }
            }
        }
    }
}

/* Loads the bodies of the players, from the archives that VB_Res_LoadFiles() asked for. (prototype name) */
static void VB_Res_ConstructPlayers(sRdrMemSizes *sizes, char **players, int *outfits) {
    char name[PATH_SIZE];
    char **player;
    int number = 0;
    void *phys;
    void *phys2;
    u32 n = 0;

    for (player = players; *player; n++, player++) {
        sAnimArchive *archive;
        sResArchive *loaded;
        sResArchive *head;
        sResArchive *low;
        sResArchive *variantArchive;
        sResArchive *accessories;
        sBodyDef *body;
        sSubSkelSet *subSkels;
        u32 outfit;
        char model;
        char variant;
        int i;

        sscanf(*player + 6, "%d\n", &number);
        strcpy(s_loadPath, "\\res\\players\\");
        strcat(s_loadPath, *player);
        strcat(s_loadPath, "\\");
        Res_SetPath(s_loadPath);

        archive = &gVBResMgr.playerArchives[n][PLAYER_MAIN];
        sprintf(g_playerFileNames[n][PLAYER_MAIN], "p%d.all", number);
        loaded = Res_Load(g_playerFileNames[n][PLAYER_MAIN], NULL, 0, &phys, "Player Data");
        if (loaded) {
            archive->archive = loaded;
            archive->numFiles = loaded->numEntries;
        }
        archive = &gVBResMgr.playerArchives[n][PLAYER_HEAD];
        sprintf(g_playerFileNames[n][PLAYER_HEAD], "p%d_h.all", number);
        head = Res_Load(g_playerFileNames[n][PLAYER_HEAD], NULL, 0, &phys, "Player Data");
        if (head) {
            archive->archive = head;
            archive->numFiles = head->numEntries;
        }
        archive = &gVBResMgr.playerArchives[n][PLAYER_LOW];
        sprintf(g_playerFileNames[n][PLAYER_LOW], "p%d_l.all", number);
        low = Res_Load(g_playerFileNames[n][PLAYER_LOW], NULL, 0, &phys, "Player Data");
        if (low) {
            archive->archive = low;
            archive->numFiles = low->numEntries;
        }

        accessories = Res_Load(g_playerFileNames[n][PLAYER_ACCESSORIES], NULL, 0, &phys, "Accessories");
        archive = &gVBResMgr.playerArchives[n][PLAYER_ACCESSORIES];
        if (accessories) {
            archive->archive = accessories;
            archive->numFiles = accessories->numEntries;
        }
        if (archive->numFiles) {
            u32 j;
            u32 numShapes = 0;

            for (j = 0; j < accessories->numEntries; j++) {
                char *fileName = accessories->entries[j].name;

                if (strstr(fileName, ".shp")) {
                    gVBResMgr.accessories[n][numShapes] = Res_Load(fileName, NULL, 0, &phys, fileName);
                    Load_RenameShapeTextures(gVBResMgr.accessories[n][numShapes], accessories, NULL);
                    Rdr_ShapeConstruct(gVBResMgr.accessories[n][numShapes], phys);
                    Shape_AddSize(gVBResMgr.accessories[n][numShapes], sizes);
                    numShapes++;
                }
            }
        }

        outfit = outfits[n];
        if (outfit < g_charOutfits[number].numOutfits) {
            model = g_charOutfits[number].outfits[outfit][0];
            variant = g_charOutfits[number].outfits[outfit][1];
        } else {
            model = '1';
            variant = 'a';
        }
        sprintf(g_playerFileNames[n][PLAYER_MODEL], "p%d_%c.all", number, model);
        sprintf(g_playerFileNames[n][PLAYER_MODEL_HEAD], "p%d_%c_h.all", number, model);
        sprintf(g_playerFileNames[n][PLAYER_MODEL_LOW], "p%d_%c_l.all", number, model);
        archive = &gVBResMgr.playerArchives[n][PLAYER_MODEL];
        loaded = Res_Load(g_playerFileNames[n][PLAYER_MODEL], NULL, 0, &phys, "Player Data");
        if (loaded) {
            archive->archive = loaded;
            archive->numFiles = loaded->numEntries;
        }
        archive = &gVBResMgr.playerArchives[n][PLAYER_MODEL_HEAD];
        loaded = Res_Load(g_playerFileNames[n][PLAYER_MODEL_HEAD], NULL, 0, &phys, "Player Data");
        if (loaded) {
            archive->archive = loaded;
            archive->numFiles = loaded->numEntries;
        }
        archive = &gVBResMgr.playerArchives[n][PLAYER_MODEL_LOW];
        loaded = Res_Load(g_playerFileNames[n][PLAYER_MODEL_LOW], NULL, 0, &phys, "Player Data");
        if (loaded) {
            archive->archive = loaded;
            archive->numFiles = loaded->numEntries;
        }
        sprintf(g_playerFileNames[n][PLAYER_VARIANT], "p%d_%c%c.all", number, model, variant);
        archive = &gVBResMgr.playerArchives[n][PLAYER_VARIANT];
        variantArchive = Res_Load(g_playerFileNames[n][PLAYER_VARIANT], NULL, 0, NULL, "Player Data");
        if (variantArchive) {
            archive->archive = variantArchive;
            archive->numFiles = variantArchive->numEntries;
        }

        sprintf(g_playerFileNames[n][PLAYER_VARIANT], "%c_%s.skn", model, *player);
        g_players[n].skins[0] = Res_Load(g_playerFileNames[n][PLAYER_VARIANT], NULL, 0, &phys2,
                                         g_playerFileNames[n][PLAYER_MODEL_HEAD]);
        Load_RenameSkinTextures(g_players[n].skins[0], head, variantArchive);
        Skin_Setup(g_players[n].skins[0], phys2);

        sprintf(name, "%c_%s_low.skn", model, *player);
        g_players[n].skins[1] = Res_Load(name, NULL, 0, &phys2, name);
        if (g_players[n].skins[1]) {
            Load_RenameSkinTextures(g_players[n].skins[1], low, variantArchive);
            Skin_Setup(g_players[n].skins[1], phys2);
            VB_Plyr_SetLOD(&g_players[n], 1);
            Skin_AddLargestSize(g_players[n].skins[0], g_players[n].skins[1], sizes);
        } else {
            Skin_AddSize(g_players[n].skins[0], sizes);
            g_players[n].skins[1] = g_players[n].skins[0];
        }

        sprintf(g_playerFileNames[n][FILE_SHADOW], "%sshad.dsv", *player);
        g_players[n].shadow = Res_Load(g_playerFileNames[n][FILE_SHADOW], NULL, 0, &phys2,
                                       g_playerFileNames[n][PLAYER_MODEL_LOW]);
        Dsv_Setup(g_players[n].shadow);
        Dsv_AddSize(g_players[n].shadow, sizes);

        sprintf(g_playerFileNames[n][FILE_SHADOW], "%sstats.dat", *player);
        g_players[n].character = Res_Load(g_playerFileNames[n][FILE_SHADOW], NULL, 0, &phys,
                                          g_playerFileNames[n][PLAYER_MODEL_HEAD]);
        sprintf(g_playerFileNames[n][FILE_SKEL], "%c_%s.skl", model, *player);
        g_players[n].pExtSkl = Res_Load(g_playerFileNames[n][FILE_SKEL], NULL, 0, &phys,
                                       g_playerFileNames[n][PLAYER_MODEL_HEAD]);
        if (g_players[n].character->sex == SEX_MAN) {
            g_players[n].skel = Res_Load("skel_m_body.skl", NULL, 0, &phys, "skeleton");
        } else {
            g_players[n].skel = Res_Load("skel_f_body.skl", NULL, 0, &phys, "skeleton");
        }
        Player_FindBones(&g_players[n]);

        sprintf(g_playerFileNames[n][FILE_BODY], "%s.col", *player);
        body = Res_Load(g_playerFileNames[n][FILE_BODY], NULL, 0, &phys, g_playerFileNames[n][FILE_SHADOW]);
        Body_Init(body, g_players[n].skel, &g_players[n].body, g_players[n].character->sex == SEX_MAN);
        sprintf(g_playerFileNames[n][FILE_SKEL], "%c_%s.ess", model, *player);
        subSkels = Res_Load(g_playerFileNames[n][FILE_SKEL], NULL, 0, &phys, g_playerFileNames[n][FILE_SKEL]);
        SubSkelSet_Link(subSkels);
        VB_Plyr_AddSkelSet(&g_players[n], subSkels);
        for (i = 0; i < 2; i++) {
            VB_Res_RegenerateTextureList(g_players[n].skins[i], g_players[n].skinTextures[i]);
        }
    }
    g_game.numPlayers = n;
    Players_SetSkills(n);
    gpPlyrSkel[SEX_WOMAN] = Res_Load("skel_f_body.skl", NULL, 0, &phys, "Female skeleton");
    gpPlyrSkel[SEX_MAN] = Res_Load("skel_m_body.skl", NULL, 0, &phys, "Male skeleton");
}

/* Loads the animations of the players. (prototype name) */
static void VB_Res_ConstructAnimations(sRdrMemSizes *sizes) {
    sAnimState state;
    void *phys;
    sAnimFile *file;
    sAnimEntry *entries;
    u32 i;
    int index = 0;

    file = Res_Load("anims.eab", NULL, 0, &phys, "anims.eab");
    g_anims[SEX_WOMAN] = (sAnimEntry *)((u32)file + file->entries);
    gpAnimTriggerList[SEX_WOMAN] = (sAnimEvent *)((u32)file + file->events);
    entries = g_anims[SEX_WOMAN];
    for (i = 0; i != NUM_PLAYER_ANIMS; i++, index++) {
        sAnim *anim;

        entries[i].index = index;
        if (!(entries[i].flags & ANIM_ABSENT)) {
            entries[i].data = Res_Load(entries[i].name, NULL, 0, &phys, entries[i].name);
            gVBResMgr.anims[index] = entries[i].data;
            anim = entries[i].data;
            AnimState_Init(&state, anim, NULL);
            Anim_MoveToOrigin(anim);
            VB_Anim_InitInfo(SEX_WOMAN, &entries[i]);
            if (AnimEntry_Loops(&entries[i])) {
                anim->numFrames--;
            }
            if (AnimEntry_IsInPlace(&entries[i])) {
                Anim_StayInPlace(anim);
            }
        }
    }

    file = Res_Load("male.eab", NULL, 0, &phys, "male.eab");
    g_anims[SEX_MAN] = (sAnimEntry *)((u32)file + file->entries);
    gpAnimTriggerList[SEX_MAN] = (sAnimEvent *)((u32)file + file->events);
    entries = g_anims[SEX_MAN];
    for (i = 0; i != NUM_PLAYER_ANIMS; i++, index++) {
        sAnim *anim;

        entries[i].index = index;
        if (!(entries[i].flags & ANIM_ABSENT)) {
            entries[i].data = Res_Load(entries[i].name, NULL, 0, &phys, entries[i].name);
            gVBResMgr.anims[index] = entries[i].data;
            anim = entries[i].data;
            AnimState_Init(&state, anim, NULL);
            Anim_MoveToOrigin(anim);
            VB_Anim_InitInfo(SEX_MAN, &entries[i]);
            if (AnimEntry_Loops(&entries[i])) {
                anim->numFrames--;
            }
            if (AnimEntry_IsInPlace(&entries[i])) {
                Anim_StayInPlace(anim);
            }
        }
    }

    file = Res_Load("extAnim.eab", NULL, 0, &phys, "extAnim.eab");
    g_anims[EXTRA_ANIMS] = (sAnimEntry *)((u32)file + file->entries);
    entries = g_anims[EXTRA_ANIMS];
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

/* Loads what the whole game uses: the textures that take the place of others, what is known of the
   characters, and a font. (prototype name) */
void VB_Res_LoadMisc(void) {
    char name[64];
    u32 i;
    sResArchive *loaded;
    sAnimArchive *archive;

    Res_SetPath("\\res\\");
    loaded = Res_LoadArchive("misc.all", NULL, 0);
    archive = &gVBResMgr.miscArchive;
    archive->archive = loaded;
    archive->numFiles = loaded->numEntries;
    strcpy(archive->name, "misc.all");
    gpWhiteTexture = Res_Load("white.tex", NULL, 0, NULL, "white.tex");
    Rdr_TexConstruct(gpWhiteTexture, 0);
    gpAlphaTexture = Res_Load("alpha_tr.tex", NULL, 0, NULL, "alpha_tr.tex");
    Rdr_TexConstruct(gpAlphaTexture, 0);
    for (i = 0; i < NUM_CHARACTERS; i++) {
        sprintf(name, "player%dstats.dat", i);
        gVBResMgr.characters[i] = Res_Load(name, NULL, 0, NULL, "Player Stats");
    }
    Game_LoadFont(0);
}

/* Frees everything that was loaded for a level. (prototype name) */
void VB_Res_UnLoadFiles(void) {
    u32 i;
    u32 j;

    LoadScreen_Set(LOAD_SCREEN_NONE);
    LoadScreen_Draw();
    Mem_SetHeap(gMemMainHeap);
    for (i = 0; i < NUM_LEVEL_ARCHIVES; i++) {
        if (gVBResMgr.levelArchives[i].archive) {
            Res_ForgetArchive(gVBResMgr.levelArchives[i].archive);
        }
        gVBResMgr.levelArchives[i].archive = NULL;
        gVBResMgr.levelArchives[i].numFiles = 0;
    }
    for (i = 0; i < g_numPackedArchives; i++) {
        char name[PATH_SIZE];

        if (g_packedArchives[i]->name[0] != '\0') {
            strcpy(name, g_packedArchives[i]->name);
            strcpy(strstr(name, ".all"), ".cr");
            Res_ForgetArchive(g_packedArchives[i]->unpacked);
            Res_Forget(g_packedArchives[i]->name);
            Res_Free(name);
        }
        g_packedArchives[i]->unpacked = NULL;
        g_packedArchives[i]->archive = NULL;
        g_packedArchives[i]->name[0] = '\0';
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        for (j = 0; j < NUM_PLAYER_ARCHIVES; j++) {
            if (gVBResMgr.playerArchives[i][j].archive) {
                if (gVBResMgr.playerArchives[i][j].name[0] != '\0') {
                    Res_ForgetArchive(gVBResMgr.playerArchives[i][j].archive);
                    Res_Forget(gVBResMgr.playerArchives[i][j].name);
                    Mem_Free(gVBResMgr.playerArchives[i][j].archive);
                }
                gVBResMgr.playerArchives[i][j].archive = NULL;
                gVBResMgr.playerArchives[i][j].name[0] = '\0';
            }
        }
    }
    VB_Plyr_FreeAllPtlSys();
    Mem_SetHeap(gMemMainHeap);
    for (i = 0; i < NUM_ANIM_ARCHIVES_ALL; i++) {
        if (gVBResMgr.animArchives[i].archive) {
            Res_ForgetArchive(gVBResMgr.animArchives[i].archive);
            Res_Forget(gVBResMgr.animArchives[i].name);
            Mem_Free(gVBResMgr.animArchives[i].archive);
            gVBResMgr.animArchives[i].archive = NULL;
        }
    }
    for (i = 0; gVBResMgr.ballArchives[i].archive; i++) {
        if (gVBResMgr.ballArchives[i].archive) {
            Res_ForgetArchive(gVBResMgr.ballArchives[i].archive);
            Res_Forget(gVBResMgr.ballArchives[i].name);
            Mem_Free(gVBResMgr.ballArchives[i].archive);
            gVBResMgr.ballArchives[i].archive = NULL;
        }
    }
    if (gVBResMgr.umpireArchive.archive) {
        Res_ForgetArchive(gVBResMgr.umpireArchive.archive);
        Res_Forget(gVBResMgr.umpireArchive.name);
        Mem_Free(gVBResMgr.umpireArchive.archive);
        gVBResMgr.umpireArchive.archive = NULL;
    }
    Load_UnloadTutorial();
    if (gVBResMgr.trophyArchive.archive) {
        Res_ForgetArchive(gVBResMgr.trophyArchive.archive);
        Res_Forget(gVBResMgr.trophyArchive.name);
        Mem_Free(gVBResMgr.trophyArchive.archive);
        gVBResMgr.trophyArchive.archive = NULL;
    }
    VB_Res_UnloadFE();
    Load_UnloadLevelPictures();
    Sound_Unload();
    Fx_Reset();
    VB_FXTerm();
    Rdr_FXCleanUp();
    Mem_SetHeap(gMemMainHeap);
    Mem_ResetHeap();
    Mem_SetHeap(gMemSmallHeap);
}

/* Gives a white texture to what would not find its own in a shape. (prototype name) */
static void VB_Res_FixupMissingPrelitTextures(sShape *shape, const char *shapeName) {
    char (*names)[RES_NAME_SIZE] =
        ((sTextureNames *)((u32)shape + ((u32)shape->textureNames - shape->base)))->names;
    u32 i;

    for (i = 0; i < shape->numTextures; i++) {
        if (!Res_IsLoaded(names[i])) {
            strcpy(names[i], "White.tex");
        }
    }
}

/* Gives a white texture to what would not find its own in a cloth. (prototype name) */
void VB_Res_FixupMissingClothTextures(sCloth *cloth, const char *clothName) {
    sClothTexture *textures = (sClothTexture *)((u32)cloth + (u32)cloth->textures);
    u32 i;

    for (i = 0; i < cloth->numTextures; i++) {
        if (!Res_IsLoaded(textures[i].name)) {
            strcpy(textures[i].name, "White.tex");
        }
    }
}

/* Renames the textures of a skin after the files that hold them, as VB_Res_RenameTextures() says;
   Skin_Setup() may have run or not. Changes only the names, and loads nothing. Either archive may be NULL.
   (invented name) */
void Load_RenameSkinTextures(sSkin *skin, sResArchive *archive1, sResArchive *archive2) {
    sTextureNames *names;

    if (skin->flags & SHAPE_FLAG_READY) {
        names = skin->textureNames;
    } else {
        names = (sTextureNames *)((u32)skin + ((u32)skin->textureNames - skin->base));
    }
    VB_Res_RenameTextures(names, archive1, archive2);
}

/* Renames the textures of a shape after the files that hold them, as VB_Res_RenameTextures() says;
   Rdr_ShapeConstruct() may have run or not. Changes only the names, and loads nothing. Either archive may be
   NULL. (invented name) */
void Load_RenameShapeTextures(sShape *shape, sResArchive *archive1, sResArchive *archive2) {
    sTextureNames *names;

    if (shape->flags & SHAPE_FLAG_READY) {
        names = shape->textureNames;
    } else {
        names = (sTextureNames *)((u32)shape + ((u32)shape->textureNames - shape->base));
    }
    VB_Res_RenameTextures(names, archive1, archive2);
}

/* Gives each texture the name of the file that holds it: the first one, in either archive, with the same name
   after the "~". (prototype name) */
static void VB_Res_RenameTextures(sTextureNames *set, sResArchive *archive1, sResArchive *archive2) {
    int i;
    int j;
    int isFound;
    char (*names)[RES_NAME_SIZE];
    char *name;

    names = set->names;
    for (i = 0; i < set->numUsed; i++) {
        isFound = FALSE;
        Load_MakeLower(names[i]);
        name = strstr(names[i], "~");
        if (name) {
            name++;
        } else {
            name = names[i];
        }
        if (archive1) {
            for (j = 0; j < archive1->numEntries && !isFound; j++) {
                if (strstr(archive1->entries[j].name, name)) {
                    strcpy(names[i], archive1->entries[j].name);
                    isFound = TRUE;
                }
            }
        }
        if (archive2) {
            for (j = 0; j < archive2->numEntries && !isFound; j++) {
                if (strstr(archive2->entries[j].name, name)) {
                    strcpy(names[i], archive2->entries[j].name);
                    isFound = TRUE;
                }
            }
        }
    }
}

/* Turns the capitals of a text into small letters, in place. */
static void Load_MakeLower(char *text) {
    while (*text) {
        if (*text >= 'A' && *text <= 'Z') {
            *text += 'a' - 'A';
        }
        text++;
    }
}

/* Loads the archives of the animations, and those of the women, of the hands and of the faces. An older
   form of VB_Res_ConstructAnimations(): nothing calls it. (prototype name) */
void VB_Res_LoadFEAnims(void) {
    void *phys;
    sAnimFile *file;
    sAnimEntry *entries;
    sAnimArchive *entry;
    sResArchive *archive;
    u32 i;

    Mem_SetHeap(gMemMainHeap);
    strcpy(s_loadPath, "\\res\\");
    Res_SetPath(s_loadPath);
    for (i = 0; i < NUM_ANIM_ARCHIVES_ALL; i++) {
        entry = &gVBResMgr.animArchives[i];
        archive = Res_LoadArchive(g_animArchiveDefs[i].name, NULL, 0);
        if (archive) {
            entry->archive = archive;
            entry->numFiles = archive->numEntries;
        }
    }

    strcpy(s_loadPath, "\\res\\players\\");
    Res_SetPath(s_loadPath);
    {
        int index = 0;
        sAnimState state;

        file = Res_Load("anims.eab", NULL, 0, &phys, "anims.eab");
        g_anims[SEX_WOMAN] = (sAnimEntry *)((u32)file + file->entries);
        gpAnimTriggerList[SEX_WOMAN] = (sAnimEvent *)((u32)file + file->events);
        entries = g_anims[SEX_WOMAN];
        for (i = 0; i != NUM_PLAYER_ANIMS; i++, index++) {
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
        g_anims[EXTRA_ANIMS] = (sAnimEntry *)((u32)file + file->entries);
        entries = g_anims[EXTRA_ANIMS];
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

/* Frees the animations of all the characters. Nothing calls it. (prototype name) */
void VB_Res_UnloadFEAnims(void) {
    sAnimArchive *archive;
    u32 i;

    Mem_SetHeap(gMemMainHeap);
    for (i = 0; i < NUM_ANIM_ARCHIVES_ALL; i++) {
        archive = &gVBResMgr.animArchives[i];
        Res_FreeArchive(archive->archive);
        Mem_Free(archive->archive);         // sic: it is free already
    }
}

/* Adds to `flags` the parts of the house that a "_z..._" in a name lists: a digit for each.
   (invented name) */
static void Load_AddHouseParts(const char *name, u32 *flags) {
    const char *digit;
    u32 parts = 0;

    for (digit = name + 2; digit < name + 2 + PART_CHARACTERS; digit++) {
        if (*digit == '_') {
            *flags |= parts;
            return;
        }
        if (*digit == '\0') {
            return;
        }
        if (*digit >= '0' && *digit <= '9') {
            parts |= 1 << (*digit - '0');
        }
    }
}
