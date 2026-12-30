// script.c -- small scripts: lists of commands that move the players and the cameras between rallies
//
// Names are invented unless noted. The scripts that begin with VB_ can only be reached through g_allScripts,
// which nothing uses: most of them look like tests of cameras and animations.

#include "anim.h"
#include "cameras.h"
#include "common.h"
#include "game.h"
#include "libc.h"
#include "path.h"
#include "player.h"
#include "random.h"
#include "res.h"
#include "resdata.h"
#include "script.h"
#include "vec.h"

#define ANIM_RUN            ANIM_RUN_FORWARD
#define ANIM_WALK           ANIM_WALK_FORWARD
#define ANIM_FIRST_PAIRED   ANIM_PAIRED_ARGUMENT11WEAK1     // from here on, VB_Plyr_GetPairedAnim() chooses

#define WALK_SPEED          0.3f
#define RUN_SPEED           1.0f
#define ARRIVAL_DISTANCE    0.2f

#define PATH_NAME_SIZE      64
#define PATH_NAME_COMPARED  10
#define PATH_STEP           10              // in units of PATH_SCALE
#define PATH_UNITS          100000
#define PATH_SCALE          0.00001f        // 1 / PATH_UNITS

#define SECONDS_PER_MS      0.001f

#define MAX_SCRIPT_ANIMS    16
#define NO_REQUEST          (-1)

// Index into g_scriptFilms
enum {
    FILM_FLYBY,
    FILM_PLAYER,
    FILM_PLAYER_01,
    FILM_PLAYER_02,
    FILM_PLAYER_03,
    FILM_FAR,
    FILM_LOSE_A,
    FILM_LOSE_B,
    FILM_WIN_A,
    FILM_WIN_B
};

// What each kind of command does. They all take the two words that the script keeps for the command, then
// what the command says
typedef void (*ScriptStart)(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                            f32 z);
typedef int (*ScriptUpdate)(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                            f32 z);
typedef void (*ScriptShiftTime)(int *data1, int *data2, int delta, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                                f32 z);

typedef struct {
    ScriptStart     start;
    ScriptUpdate    update;                 // TRUE when it is done
    ScriptShiftTime shiftTime;
} sScriptHandler;

typedef struct {
    u8          player;
    u32         anim;
    u8          isReady;
    int         request;                    // or NO_REQUEST
    sAnimEntry *entry;
} sScriptAnim;

// Loads the animations that a script needs
typedef struct {
    sScriptAnim     anims[MAX_SCRIPT_ANIMS];
    sScriptCommand *command;                // where the search for them is
    u32             player;                 // SCRIPT_PLAYER_...: who follows the script that is searched
    u32             numAnims;
    u32             numAsked;
    int             isLoading;
} sScriptLoader;

char g_scriptPathNames[][PATH_NAME_SIZE] = {
    "Crowd_Stand_01_02",
    "Crowd_Stand_05_01"
};

char g_scriptFilms[][64] = {
    "cam_flyby",
    "cam_plyr",
    "cam_plyr_01",
    "cam_plyr_02",
    "cam_plyr_03",
    "Cam_Far",
    "Cam_LoseA",
    "Cam_LoseB",
    "Cam_WinA",
    "Cam_WinB"
};

sScriptHandler g_scriptHandlers[];          // by sScriptCommand.kind

static int  Script_IsRunning(sScript *script);
static void Script_StartCommand(sScript *script);
static void Script_LoadNextAnim(void);

sScript *g_script;                          // the one whose command runs
sScript g_sceneScript;
sScript g_replayScript;
sScriptLoader g_scriptLoader;

/* Forgets the script of the scene and the one of the replays. The players keep theirs. */
void Script_Init(void) {
    memset(&g_sceneScript, 0, sizeof(g_sceneScript));
    memset(&g_replayScript, 0, sizeof(g_replayScript));
}

/* Nothing uses it. It has the parameters of a ScriptUpdate. (prototype name) */
static int VBScript_testFn_PlyrWait(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x,
                                    f32 y, f32 z) {
    return TRUE;
}

/* Keeps the place to go to, in whole units: the words of a script are integers. `y` is its z. */
static void Script_SetPlace(int *placeX, int *placeZ, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                            f32 z) {
    *placeX = x;
    *placeZ = y;
}

/* One step of g_player, with the animation of a walk also for SCRIPT_RUN_TO: `speed` only changes how far he
   goes. Is he there? */
static int Script_MoveTo(int *placeX, int *placeZ, f32 speed) {
    sVec2 direction;

    direction.x = *placeX - g_player->position.x;
    direction.y = *placeZ - g_player->position.z;
    if (Vec2_GetLength(&direction) < ARRIVAL_DISTANCE) {
        return TRUE;
    }
    Vec2_NormalizeFast(&direction);
    Vec2_ScaleBy(&direction, speed);
    VB_Plyr_MoveNormal(g_player, &direction, LOOK_AHEAD, TRUE);
    return FALSE;
}

/* SCRIPT_WALK_TO, and so on: one function for each thing that a kind of command does. */
static int Script_WalkTo(int *placeX, int *placeZ, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                         f32 z) {
    return Script_MoveTo(placeX, placeZ, WALK_SPEED);
}

static int Script_RunTo(int *placeX, int *placeZ, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                        f32 z) {
    return Script_MoveTo(placeX, placeZ, RUN_SPEED);
}

/* It does nothing: what it reads is not used. The game calls it around each step. (prototype name) */
void VBScript_CheckGameScript(void) {
    Script_IsRunning(&g_sceneScript);       // guess: the original tests the answer, without a body
}

/* Puts another script in the place of the one that runs, and starts its first command. If it is NULL, the
   same script goes on. */
static void Script_GoTo(int *data1, int *data2, u32 address, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                        f32 z) {
    sScriptCommand *script = (sScriptCommand *)address;

    if (script != NULL) {
        g_script->command = script;
        Script_StartCommand(g_script);
    }
}

/* Makes g_player the one that a SCRIPT_PLAYER_... means, and starts a script for him. If it is NULL, he goes
   on with the one that he had. */
static void Script_StartPlayer(int *data1, int *data2, u32 player, u32 address, u32 arg3, u32 arg4, f32 x,
                               f32 y, f32 z) {
    sScriptCommand *script = (sScriptCommand *)address;
    int index;

    index = Script_GetPlayer(player);
    g_player = &g_players[index];
    if (script != NULL) {
        g_player->script.command = script;
        Script_StartCommand(&g_player->script);
    }
}

/* The index of the player that a SCRIPT_PLAYER_... means now. */
int Script_GetPlayer(int player) {
    int index = 0;
    int i;

    switch (player) {
    case SCRIPT_PLAYER_1:
    case SCRIPT_PLAYER_2:
    case SCRIPT_PLAYER_3:
    case SCRIPT_PLAYER_4:
        index = player - 1;
        break;

    case SCRIPT_WINNER_2:
        for (i = 0; i < MAX_PLAYERS; i++) {
            if ((i & PLAYER_TEAM) >> 1 == g_match.winner) {
                index = i;
            }
        }
        break;

    case SCRIPT_WINNER_1:
        for (i = MAX_PLAYERS - 1; i >= 0; i--) {
            if ((i & PLAYER_TEAM) >> 1 == g_match.winner) {
                index = i;
            }
        }
        break;

    case SCRIPT_LOSER_2:
        for (i = 0; i < MAX_PLAYERS; i++) {
            if ((i & PLAYER_TEAM) >> 1 != g_match.winner) {
                index = i;
            }
        }
        break;

    case SCRIPT_LOSER_1:
        for (i = MAX_PLAYERS - 1; i >= 0; i--) {
            if ((i & PLAYER_TEAM) >> 1 != g_match.winner) {
                index = i;
            }
        }
        break;

    case SCRIPT_SERVER:
        index = g_match.server;
        break;

    case SCRIPT_SERVER_PARTNER:
        index = g_match.server ^ PLAYER_PARTNER;
        break;

    case SCRIPT_OPPONENT_1:
        index = g_match.server ^ PLAYER_TEAM;
        break;

    case SCRIPT_OPPONENT_2:
        index = g_match.server ^ (PLAYER_TEAM | PLAYER_PARTNER);
        break;

    case SCRIPT_FAR_SIDE_1:
        if (g_players[0].flags & PLAYER_FAR_SIDE) {
            index = 0;
        } else {
            index = 2;
        }
        break;

    case SCRIPT_FAR_SIDE_2:
        if (g_players[0].flags & PLAYER_FAR_SIDE) {
            index = 1;
        } else {
            index = 3;
        }
        break;

    case SCRIPT_NEAR_SIDE_1:
        if (g_players[0].flags & PLAYER_FAR_SIDE) {
            index = 2;
        } else {
            index = 0;
        }
        break;

    case SCRIPT_NEAR_SIDE_2:
        if (g_players[0].flags & PLAYER_FAR_SIDE) {
            index = 3;
        } else {
            index = 1;
        }
        break;
    }
    return index;
}

/* An animation from ANIM_FIRST_PAIRED on is one of three of the same, so that partners differ. */
static void Script_StartAnim(int *data1, int *data2, u32 anim, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                             f32 z) {
    if (anim >= ANIM_FIRST_PAIRED) {
        anim = VB_Plyr_GetPairedAnim(g_player, anim, -1);
    }
    VB_Plyr_AnimSet(g_player, anim, 0, 0, TRUE, PLAYER_ANIM_RATE);
    PlayerAnim_EndBlend(&g_player->anim);
    Script_LoadNextAnim();
}

/* An animation is over 10 frames before its end, or at once if it is not one of those that block the others.
   Of those that are, the ones of VB_Plyr_AnimHasFollowUp() are never over while they play. */
static int Script_IsAnimOver(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                             f32 z) {
    return !Player_IsAnimBlockingScript(g_player);
}

/* Plays an animation with a part of the body only (SUBANIM_...), or with SUBANIM_NONE ends the one that
   plays. */
static void Script_StartLayer(int *data1, int *data2, u32 anim, u32 part, u32 arg3, u32 arg4, f32 x, f32 y,
                              f32 z) {
    if (part < SUBANIM_NONE) {
        s8 joints[2];

        VB_Plyr_FindSubAnimNodes(part, joints);
        VB_Anim_SubAnimSet(&g_player->anim, &g_anims[Player_GetSex(g_player)][anim], g_game.nextSetTime, 0, 3,
                           1.0f, joints, PLAYER_ANIM_RATE);
    } else {
        VB_Anim_SubAnimStop(&g_player->anim, g_game.nextSetTime, 3);
    }
}

/* Changes what the player holds: `shape` is a HELD_SHAPE_..., or an index in sResData.heldShapes. */
static void Script_SetHeldShape(int *data1, int *data2, u32 shape, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                                f32 z) {
    VB_Plyr_SetAdditionalObject(g_player, shape);
}

/* Keeps the time at which the wait ends: `duration` milliseconds of the game from now. */
static void Script_StartWait(int *endTime, int *data2, u32 duration, u32 arg2, u32 arg3, u32 arg4, f32 x,
                             f32 y, f32 z) {
    *endTime = g_game.time + duration;
}

static int Script_IsWaitOver(int *endTime, int *data2, u32 duration, u32 arg2, u32 arg3, u32 arg4, f32 x,
                             f32 y, f32 z) {
    return g_game.time >= *endTime;
}

/* Moves the end of the wait by `delta`. Only Script_ShiftTime() leads here, and nothing uses that. */
static void Script_ShiftWait(int *endTime, int *data2, int delta, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                             f32 z) {
    *endTime += delta;
}

/* Puts the player somewhere at once, and flags it as a teleport. */
static void Script_PlacePlayer(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                               f32 z) {
    sVec3 position;

    position.x = x;
    position.y = y;
    position.z = z;
    VB_Plyr_SetPos(g_player, &position);
    VB_Plyr_SignalTeleport(g_player);
}

/* Sets where the player faces: 0 degrees is along z, 90 along x. The animation that plays is not turned with
   him: VB_Plyr_SetDirn() does that. */
static void Script_TurnPlayer(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 degrees,
                              f32 y, f32 z) {
    u16 angle = degrees * (65536.0f / 360.0f);

    Vec2_Set(&g_player->facing, Angle_Sin(angle), Angle_Cos(angle));
}

/* Finds a path of the level by its name. Bug: the names differ only after the part that is compared,
   so this is always the first path of the public. */
static void Script_FindPath(int *path, int *distance, u32 name, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                            f32 z) {
    sPathSet *paths = gVBResMgr.paths[1];
    u32 i;

    *distance = 0;
    for (i = 0; i < paths->numPaths; i++) {
        if (strncmp(paths->paths[i].name, g_scriptPathNames[name], PATH_NAME_COMPARED) == 0) {
            *path = i;
            return;
        }
    }
}

/* The place to go to is the start of a path. */
static void Script_SetPlaceOnPath(int *placeX, int *placeZ, u32 name, u32 arg2, u32 arg3, u32 arg4, f32 x,
                                  f32 y, f32 z) {
    sPath *path;
    sVec3 position;

    Script_FindPath(placeX, placeZ, name, arg2, arg3, arg4, x, y, z);
    path = &gVBResMgr.paths[1]->paths[*placeX];
    Path_GetPosition(path, 0.0f, &position);
    *placeX = position.x;
    *placeZ = position.z;
}

/* Follows a path, as far as `anim` goes in one frame. What plays is a walk, also when `anim` is ANIM_RUN. Is
   it the end? */
static int Script_FollowPath(int *path, int *distance, u32 anim, f32 speed) {
    sPath *p = &gVBResMgr.paths[1]->paths[*path];
    sVec3 from;
    sVec3 to;
    sVec2 velocity;
    f32 left;

    VB_Anim_GetVelocityXZ(&g_anims[Player_GetSex(g_player)][anim], &velocity);
    left = Vec2_GetLength(&velocity) * (int)g_game.timeInc * SECONDS_PER_MS;
    while (left > 0.0f) {
        Path_GetPosition(p, *distance * PATH_SCALE, &from);
        *distance += PATH_STEP;
        if (*distance / PATH_UNITS < p->numPoints - 1) {
            Path_GetPosition(p, *distance * PATH_SCALE, &to);
            Vec3_OffsetBack(&to, &from);
            left -= Vec3_GetLength(&to);
        } else {
            Path_GetPosition(p, p->numPoints - 1, &g_player->position);
            Vec3_Copy(&g_player->body.circle.pos, &g_player->position);
            return TRUE;
        }
    }
    Path_GetPosition(p, (*distance - 1) * PATH_SCALE, &from);
    Path_GetPosition(p, *distance * PATH_SCALE, &to);
    Vec3_OffsetBack(&to, &from);
    velocity.x = to.x;
    velocity.y = to.z;
    Vec2_NormalizeFast(&velocity);
    Vec2_ScaleBy(&velocity, speed);
    VB_Plyr_MoveNormal(g_player, &velocity, LOOK_AHEAD, TRUE);
    Path_GetPosition(p, *distance * PATH_SCALE, &g_player->position);
    Vec3_Copy(&g_player->body.circle.pos, &g_player->position);
    return FALSE;
}

static int Script_WalkPath(int *path, int *distance, u32 name, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                           f32 z) {
    return Script_FollowPath(path, distance, ANIM_WALK, WALK_SPEED);
}

static int Script_RunPath(int *path, int *distance, u32 name, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                          f32 z) {
    return Script_FollowPath(path, distance, ANIM_RUN, RUN_SPEED);
}

/* Puts the player at the start of a path, with his back to it. */
static int Script_PlaceOnPath(int *path, int *distance, u32 name, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                              f32 z) {
    sPath *p = &gVBResMgr.paths[1]->paths[*path];
    sVec3 next;
    sVec2 facing;

    Path_GetPosition(p, 0.0f, &g_player->position);
    Vec3_Copy(&g_player->body.circle.pos, &g_player->position);
    Path_GetPosition(p, 0.01f, &next);
    facing.x = g_player->position.x - next.x;
    facing.y = g_player->position.z - next.z;
    Vec2_NormalizeFast(&facing);
    Vec2_Copy(&g_player->facing, &facing);
    return TRUE;
}

/* The camera changes at once, or in the middle of the wipe if there is to be one. The script does not wait
   for it. */
static void Script_SetCamera(int *data1, int *data2, u32 camera, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                             f32 z) {
    Cameras_SelectAfterWipe(camera);
}

/* With more than one film to choose from, the choice is random. No SCRIPT_FILM of the game has more than
   one. */
static void Script_StartFilm(int *data1, int *data2, u32 film, u32 subject, u32 joint, u32 numFilms, f32 x,
                             f32 y, f32 z) {
    u32 choice;

    if (numFilms > 1) {
        f32 random = Random_GetFloat();

        // BUG: the first film has two chances in `numFilms`, and the last one has none: it would take a
        // Random_GetFloat() of 1, and the FPU rounds 32767 * (1 / 32767) down
        choice = film + (u32)(random * numFilms - 1.0f);
    } else {
        choice = film;
    }
    if (subject < FILM_STILL) {
        int player = Script_GetPlayer(subject);

        Cameras_SelectFileAfterWipe(g_scriptFilms[choice], player, joint);
    } else {
        Cameras_SelectFileAfterWipe(g_scriptFilms[choice], subject, joint);
    }
}

/* A SCRIPT_FILM does not wait for the end of the film, but until a wipe that runs is past its middle. One
   that was asked for and has not begun counts as over. */
static int Script_IsWipeOver(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x, f32 y,
                             f32 z) {
    return Wipe_IsOver();
}

static void Script_SetCameraPosition(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x,
                                     f32 y, f32 z) {
    Cameras_SetPosition(x, y, z);
}

static void Script_SetCameraTarget(int *data1, int *data2, u32 arg1, u32 arg2, u32 arg3, u32 arg4, f32 x,
                                   f32 y, f32 z) {
    Cameras_SetTarget(x, y, z);
}

/* Starts the command that a script is at, and makes the script g_script. The next one is not started here:
   see Script_Update(). */
static void Script_StartCommand(sScript *script) {
    sScriptCommand *command = script->command;

    g_script = script;
    if (g_scriptHandlers[command->kind].start != NULL) {
        g_scriptHandlers[command->kind].start(&script->data[0], &script->data[1], command->args[0],
                                        command->args[1], command->args[2], command->args[3], command->x,
                                        command->y, command->z);
    }
}

/* Is the command done? */
static int Script_UpdateCommand(sScript *script) {
    sScriptCommand *command = script->command;

    if (command == NULL) {
        return FALSE;
    }
    if (g_scriptHandlers[command->kind].update == NULL) {
        return TRUE;
    } else {
        return g_scriptHandlers[command->kind].update(&script->data[0], &script->data[1], command->args[0],
                                                command->args[1], command->args[2], command->args[3],
                                                command->x, command->y, command->z);
    }
}

/* The clock has changed by `delta`. Nothing uses it. */
static void Script_ShiftTime(sScript *script, int delta) {
    sScriptCommand *command = script->command;

    if (command != NULL && g_scriptHandlers[command->kind].shiftTime != NULL) {
        g_scriptHandlers[command->kind].shiftTime(&script->data[0], &script->data[1], delta, command->args[1],
                                            command->args[2], command->args[3], command->x, command->y,
                                            command->z);
    }
}

static int Script_IsRunning(sScript *script) {
    return script->command != NULL;
}

int Player_HasScript(sPlayer *player) {
    return Script_IsRunning(&player->script);
}

/* Have the script of the cameras and those of the players ended? */
int Script_IsDone(void) {
    u32 i;

    if (Script_IsRunning(&g_sceneScript)) {
        return FALSE;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (Player_IsPresent(&g_players[i]) && Player_HasScript(&g_players[i])) {
            return FALSE;
        }
    }
    return TRUE;
}

/* Starts the script of a player, or ends it with NULL. (prototype name) */
void VB_Script_PlyrDoScript(sPlayer *player, sScriptCommand *script) {
    g_player = player;
    player->script.command = script;
    if (script != NULL) {
        Script_StartCommand(&player->script);
    }
}

/* Starts the script of the scene, in the place of the one that ran, or ends it with NULL. The scripts that it
   gave to players run on. */
void Script_Start(sScriptCommand *script) {
    g_sceneScript.command = script;
    if (script != NULL) {
        Script_StartCommand(&g_sceneScript);
    }
}

/* Starts the script of a replay, or ends it with NULL. The game only gives it NULL. */
void Script_StartReplay(sScriptCommand *script) {
    g_replayScript.command = script;
    if (script != NULL) {
        Script_StartCommand(&g_replayScript);
    }
}

/* Goes on from each command that is done to the next, until one is not. At SCRIPT_END the script has ended,
   and its command becomes NULL. */
static void Script_Update(sScript *script) {
    if (!Script_IsRunning(script)) {
        return;
    }
    while (Script_UpdateCommand(script) == TRUE) {
        if (script->command->kind == SCRIPT_END) {
            script->command = NULL;
            return;
        }
        script->command++;
        if (script->command->kind == SCRIPT_END) {
            script->command = NULL;
            return;
        }
        Script_StartCommand(script);
    }
}

/* Runs the script of a player. He becomes g_player, whom the commands are about. */
void Player_UpdateScript(sPlayer *player) {
    g_player = player;
    Script_Update(&player->script);
}

void Script_UpdateScene(void) {
    Script_Update(&g_sceneScript);
}

void Script_UpdateReplay(void) {
    Script_Update(&g_replayScript);
}

/* Lists the animations of a script, and of those that it starts. */
static void ScriptLoader_FindAnims(sScriptLoader *loader) {
    int isAdded;
    int kind;

    while (loader->command->kind != SCRIPT_END) {
        kind = loader->command->kind;
        if (kind == SCRIPT_PLAY_ANIM || kind == SCRIPT_START_LAYER || kind == SCRIPT_START_ANIM) {
            loader->anims[loader->numAnims].player = Script_GetPlayer(loader->player);
            loader->anims[loader->numAnims].anim = loader->command->args[0];
            loader->numAnims++;
            isAdded = TRUE;
        } else if (kind == SCRIPT_START_PLAYER) {
            sScriptCommand *command = loader->command;

            loader->player = command->args[0];
            loader->command = (sScriptCommand *)command->args[1];
            ScriptLoader_FindAnims(loader);
            loader->command = command;
            isAdded = TRUE;
        } else if (kind == SCRIPT_GO_TO) {
            sScriptCommand *command = loader->command;

            loader->command = (sScriptCommand *)command->args[0];
            ScriptLoader_FindAnims(loader);
            loader->command = command;
            isAdded = TRUE;
        } else {
            isAdded = FALSE;
        }
        loader->command++;
        if (isAdded && loader->numAnims == MAX_SCRIPT_ANIMS) {
            return;
        }
    }
}

/* Asks for the animations of a script: `numPlayers` of them now, and one more when each starts. */
void Script_Load(sScriptCommand *script, u32 numPlayers) {
    u32 i;

    g_scriptLoader.command = script;
    g_scriptLoader.numAnims = 0;
    g_scriptLoader.numAsked = 0;
    g_scriptLoader.isLoading = TRUE;
    ScriptLoader_FindAnims(&g_scriptLoader);
    for (i = 0; i < numPlayers; i++) {
        Script_LoadNextAnim();
    }
}

/* Prepares the animations that have come since the last call. Returns TRUE once all of them are in memory. */
int Script_IsLoaded(void) {
    int isLoaded = TRUE;
    u32 i;

    for (i = 0; i < g_scriptLoader.numAnims; i++) {
        if (g_scriptLoader.anims[i].request != NO_REQUEST) {
            if (Res_IsRequestDone(g_scriptLoader.anims[i].request)) {
                if (!g_scriptLoader.anims[i].isReady) {
                    sAnimEntry *entry = g_scriptLoader.anims[i].entry;

                    Anim_MoveToOrigin(entry->data);
                    g_scriptLoader.anims[i].isReady = TRUE;
                }
            } else {
                isLoaded = FALSE;
            }
        }
    }
    return isLoaded;
}

/* Asks for the next animation that Script_Load() listed; does nothing after the last. An empty list is not
   noticed: what was left there from before is read. Partners who are next to each other in the list, with the
   same paired animation, get two different ones of it. */
static void Script_LoadNextAnim(void) {
    char path[64];
    sScriptAnim *scriptAnim;
    u8 playerIndex;
    sPlayer *player;
    u32 anim;
    sAnimEntry *entry;
    int partner;
    int isSecond;

    if (!g_scriptLoader.isLoading) {
        return;
    }
    strcpy(path, "\\res\\players\\anims\\");
    scriptAnim = &g_scriptLoader.anims[g_scriptLoader.numAsked];
    playerIndex = scriptAnim->player;
    anim = scriptAnim->anim;
    player = &g_players[playerIndex];
    if (anim >= ANIM_FIRST_PAIRED) {
        partner = playerIndex ^ PLAYER_PARTNER;
        isSecond = g_scriptLoader.numAsked != 0
                   && g_scriptLoader.anims[g_scriptLoader.numAsked - 1].player == partner
                   && g_scriptLoader.anims[g_scriptLoader.numAsked - 1].anim == anim;
        anim = VB_Plyr_GetPairedAnim(&g_players[playerIndex], scriptAnim->anim, isSecond);
    }
    entry = &g_anims[Player_GetSex(player)][anim];
    scriptAnim->entry = entry;
    scriptAnim->request = VB_Anim_StreamAdd(entry, path);
    scriptAnim->isReady = FALSE;
    g_scriptLoader.numAsked++;
    if (g_scriptLoader.numAsked == g_scriptLoader.numAnims) {
        g_scriptLoader.isLoading = FALSE;
    }
}

sScriptCommand VB_ScriptG_Test[];
sScriptCommand VB_ScriptG_PointOver1[];
sScriptCommand VB_ScriptP_Best1[];
sScriptCommand VB_ScriptP_Good1[];
sScriptCommand VB_ScriptP_Worst1[];
sScriptCommand VB_ScriptP_Bad1[];
sScriptCommand VB_ScriptFlyby[];
sScriptCommand g_scriptGreeting1[];
sScriptCommand g_scriptGreeting2[];
sScriptCommand g_scriptGreeting3[];
sScriptCommand g_scriptGreeting4[];
sScriptCommand g_scriptMatchPlace1[];
sScriptCommand g_scriptMatchPlace2[];
sScriptCommand g_scriptMatchPlace3[];
sScriptCommand g_scriptMatchPlace4[];
static sScriptCommand s_rowPlayer1[];
static sScriptCommand s_rowPlayer2[];
static sScriptCommand s_rowPlayer3[];
static sScriptCommand s_rowPlayer4[];
sScriptCommand VB_Script_PlyrExample1[];
sScriptCommand VB_Script_PlyrExample2[];
sScriptCommand VB_Script_GameExample1[];
sScriptCommand VB_Script_Replay1[];
sScriptCommand VB_Script_Replay2[];
sScriptCommand VB_Script_Replay3[];
sScriptCommand VB_Script_Replay4[];
sScriptCommand VB_Script_Replay5[];
sScriptCommand VB_Script_Replay6[];
sScriptCommand VB_Script_Replay7[];
sScriptCommand VB_Script_Replay8[];
sScriptCommand VB_Script_Replay9[];
sScriptCommand VB_Script_Replay10[];
sScriptCommand VB_Script_Replay11[];
sScriptCommand VB_Script_Replay12[];
sScriptCommand VB_Script_Replay13[];
sScriptCommand VB_Script_Replay14[];
sScriptCommand VB_Script_ReplayFinished[];
sScriptCommand VB_Script_Win1[];
sScriptCommand VB_Script_Lose1[];
sScriptCommand VB_ScritpG_TestAllPaired[];
sScriptCommand VB_ScriptP_Argument11weak1[];
sScriptCommand VB_ScriptP_Argument12weak2[];
sScriptCommand VB_ScriptP_Argument13medium1[];
sScriptCommand VB_ScriptP_Argument13medium2[];
sScriptCommand VB_ScriptP_Argument14medium2[];
sScriptCommand VB_ScriptP_Argument15hard1[];
sScriptCommand VB_ScriptP_Argument16hard2[];
sScriptCommand VB_ScriptP_CelebrationCuddle12[];
sScriptCommand VB_ScriptP_CelebrationCuddle13[];
sScriptCommand VB_ScriptP_CelebrationCuddle14[];
sScriptCommand VB_ScriptP_CelebrationCuddle15[];
sScriptCommand VB_ScriptP_ContactClapCentre[];
sScriptCommand VB_ScriptP_ContactClapLeftOneHigh[];
sScriptCommand VB_ScriptP_ContactClapLeftOneLow[];
sScriptCommand VB_ScriptP_ContactClapLeftOneMid[];
sScriptCommand VB_ScriptP_ContactClapLeftTwoHigh[];
sScriptCommand VB_ScriptP_ContactClapLeftTwoLow[];
sScriptCommand VB_ScriptP_ContactClapOneAcrossHigh[];
sScriptCommand VB_ScriptP_ContactClapOneAcrossLow[];
sScriptCommand g_scriptSideChangeA1[];
sScriptCommand g_scriptSideChangeA2[];
sScriptCommand g_scriptSideChangeA3[];
sScriptCommand g_scriptSideChangeA4[];
sScriptCommand g_scriptSideChangeB1[];
sScriptCommand g_scriptSideChangeB2[];
sScriptCommand g_scriptSideChangeB3[];
sScriptCommand g_scriptSideChangeB4[];
sScriptCommand g_scriptSideChangeC1[];
sScriptCommand g_scriptSideChangeC2[];
sScriptCommand g_scriptSideChangeC3[];
sScriptCommand g_scriptSideChangeC4[];
static sScriptCommand s_loser1[];
static sScriptCommand s_loser2[];
static sScriptCommand s_loser3[];
static sScriptCommand s_loser4[];
static sScriptCommand s_winner1[];
static sScriptCommand s_winner2[];
static sScriptCommand s_winner3[];
static sScriptCommand s_winner4[];

sScriptCommand *g_allScripts[] = {
    VB_Script_PlyrExample1,
    VB_Script_PlyrExample2,
    VB_Script_GameExample1,
    VB_Script_Replay1,
    VB_Script_Replay2,
    VB_Script_Replay3,
    VB_Script_Replay4,
    VB_Script_Replay5,
    VB_Script_Replay6,
    VB_Script_Replay7,
    VB_Script_Replay8,
    VB_Script_Replay9,
    VB_Script_Replay10,
    VB_Script_Replay11,
    VB_Script_Replay12,
    VB_Script_Replay13,
    VB_Script_Replay14,
    VB_Script_ReplayFinished,
    VB_Script_Win1,
    VB_Script_Lose1,
    VB_ScriptG_Test,
    VB_ScriptG_PointOver1,
    VB_ScriptP_Best1,
    VB_ScriptP_Good1,
    VB_ScriptP_Worst1,
    VB_ScriptP_Bad1,
    VB_ScriptFlyby,
    g_scriptMatchPlayer1,
    g_scriptMatchPlayer2,
    g_scriptMatchPlayer3,
    g_scriptMatchPlayer4,
    g_scriptGreeting1,
    g_scriptGreeting2,
    g_scriptGreeting3,
    g_scriptGreeting4,
    g_scriptMatchRules,
    g_scriptMatchPlace1,
    g_scriptMatchPlace2,
    g_scriptMatchPlace3,
    g_scriptMatchPlace4,
    g_scriptOnePlayer,
    g_scriptTwoPlayers,
    g_scriptThreePlayers,
    g_scriptFourPlayers,
    g_scriptPlayer2,
    g_scriptPlayer3,
    g_scriptPlayer4,
    s_rowPlayer1,
    s_rowPlayer2,
    s_rowPlayer3,
    s_rowPlayer4,
    VB_ScritpG_TestAllPaired,
    VB_ScriptP_Argument11weak1,
    VB_ScriptP_Argument12weak2,
    VB_ScriptP_Argument13medium1,
    VB_ScriptP_Argument13medium2,
    VB_ScriptP_Argument14medium2,
    VB_ScriptP_Argument15hard1,
    VB_ScriptP_Argument16hard2,
    VB_ScriptP_CelebrationCuddle12,
    VB_ScriptP_CelebrationCuddle13,
    VB_ScriptP_CelebrationCuddle14,
    VB_ScriptP_CelebrationCuddle15,
    VB_ScriptP_ContactClapCentre,
    VB_ScriptP_ContactClapLeftOneHigh,
    VB_ScriptP_ContactClapLeftOneLow,
    VB_ScriptP_ContactClapLeftOneMid,
    VB_ScriptP_ContactClapLeftTwoHigh,
    VB_ScriptP_ContactClapLeftTwoLow,
    VB_ScriptP_ContactClapOneAcrossHigh,
    VB_ScriptP_ContactClapOneAcrossLow,
    g_scriptSideChange0,
    g_scriptSideChange1,
    g_scriptSideChange2,
    g_scriptSideChange3,
    g_scriptSideChangeA1,
    g_scriptSideChangeA2,
    g_scriptSideChangeA3,
    g_scriptSideChangeA4,
    g_scriptSideChangeB1,
    g_scriptSideChangeB2,
    g_scriptSideChangeB3,
    g_scriptSideChangeB4,
    g_scriptSideChangeC1,
    g_scriptSideChangeC2,
    g_scriptSideChangeC3,
    g_scriptSideChangeC4,
    g_scriptTeamBLost,
    g_scriptTeamALost,
    s_loser1,
    s_loser2,
    s_loser3,
    s_loser4,
    s_winner1,
    s_winner2,
    s_winner3,
    s_winner4
};

sScriptHandler g_scriptHandlers[] = {
    { Script_SetPlace, Script_WalkTo, NULL },
    { Script_SetPlace, Script_RunTo, NULL },
    { Script_StartAnim, Script_IsAnimOver, NULL },
    { Script_StartAnim, NULL, NULL },
    { NULL, Script_IsAnimOver, NULL },
    { Script_StartLayer, NULL, NULL },
    { Script_PlacePlayer, NULL, NULL },
    { Script_TurnPlayer, NULL, NULL },
    { Script_FindPath, Script_WalkPath, NULL },
    { Script_FindPath, Script_RunPath, NULL },
    { Script_FindPath, Script_PlaceOnPath, NULL },
    { Script_SetPlaceOnPath, Script_WalkTo, NULL },
    { Script_SetPlaceOnPath, Script_RunTo, NULL },
    { Script_SetHeldShape, NULL, NULL },
    { Script_StartPlayer, NULL, NULL },
    { Script_SetCamera, NULL, NULL },
    { Script_StartWait, Script_IsWaitOver, Script_ShiftWait },
    { Script_StartFilm, Script_IsWipeOver, NULL },
    { Script_SetCameraPosition, NULL, NULL },
    { Script_SetCameraTarget, NULL, NULL },
    { Script_GoTo, NULL, NULL },
    { NULL, NULL, NULL }
};

// Only goes on to VB_ScritpG_TestAllPaired (prototype name)
sScriptCommand VB_ScriptG_Test[] = {
    { SCRIPT_GO_TO, { (u32)VB_ScritpG_TestAllPaired } },
    { SCRIPT_END }
};

// A rally is over: every player reacts, seen from behind player 1 and then player 3 (prototype name)
sScriptCommand VB_ScriptG_PointOver1[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_WINNER_2, (u32)VB_ScriptP_Best1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_WINNER_1, (u32)VB_ScriptP_Good1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_LOSER_2, (u32)VB_ScriptP_Worst1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_LOSER_1, (u32)VB_ScriptP_Bad1 } },
    { SCRIPT_CAMERA, { CAMERA_PLAYER_1 } },
    { SCRIPT_WAIT, { 2000 } },
    { SCRIPT_CAMERA, { CAMERA_PLAYER_3 } },
    { SCRIPT_WAIT, { 500 } },
    { SCRIPT_END }
};

// A gesture with both fists, for SCRIPT_WINNER_2 in VB_ScriptG_PointOver1 (prototype name)
sScriptCommand VB_ScriptP_Best1[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_SIGNAL_BOTHFIST } },
    { SCRIPT_END }
};

// A gesture with both fists, for SCRIPT_WINNER_1 in VB_ScriptG_PointOver1 (prototype name)
sScriptCommand VB_ScriptP_Good1[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_SIGNAL_BOTHFIST } },
    { SCRIPT_END }
};

// Stamps with a foot: SCRIPT_LOSER_2 in VB_ScriptG_PointOver1 (prototype name)
sScriptCommand VB_ScriptP_Worst1[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_DEFEAT_STAMPLEFT } },
    { SCRIPT_END }
};

// Stamps with a foot: SCRIPT_LOSER_1 in VB_ScriptG_PointOver1 (prototype name)
sScriptCommand VB_ScriptP_Bad1[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_DEFEAT_STAMPLEFT } },
    { SCRIPT_END }
};

// sic: not the film of a flyby, but the one that is about player 1 (prototype name)
sScriptCommand VB_ScriptFlyby[] = {
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_1, FILM_JOINT_FLOOR, 1 } },
    { SCRIPT_WAIT, { 50000 } },
    { SCRIPT_END }
};

// All four stand in their places, and the film is about the first
sScriptCommand g_scriptMatchPlayer1[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)g_scriptGreeting1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)g_scriptGreeting2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)g_scriptGreeting3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)g_scriptGreeting4 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

// Then about each of the others
sScriptCommand g_scriptMatchPlayer2[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)g_scriptGreeting2 } },
    { SCRIPT_FILM, { FILM_PLAYER_01, SCRIPT_PLAYER_2, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchPlayer3[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)g_scriptGreeting3 } },
    { SCRIPT_FILM, { FILM_PLAYER_02, SCRIPT_PLAYER_3, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchPlayer4[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)g_scriptGreeting4 } },
    { SCRIPT_FILM, { FILM_PLAYER_03, SCRIPT_PLAYER_4, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptGreeting1[] = {
    { SCRIPT_PLACE, { 0 }, 10.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_GREETMATCHSTART } },
    { SCRIPT_END }
};

sScriptCommand g_scriptGreeting2[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_MATCHSTARTGREETINGS2 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptGreeting3[] = {
    { SCRIPT_PLACE, { 0 }, -6.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_MATCHSTARTGREETINGS3 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptGreeting4[] = {
    { SCRIPT_PLACE, { 0 }, -6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_MATCHSTARTGREETINGS4 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchRules[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)g_scriptMatchPlace1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)g_scriptMatchPlace2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)g_scriptMatchPlace3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)g_scriptMatchPlace4 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchPlace1[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchPlace2[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchPlace3[] = {
    { SCRIPT_PLACE, { 0 }, -6.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

sScriptCommand g_scriptMatchPlace4[] = {
    { SCRIPT_PLACE, { 0 }, -6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

// The mini games: they stand in a row
sScriptCommand g_scriptOnePlayer[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)s_rowPlayer1 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptTwoPlayers[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)s_rowPlayer1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)s_rowPlayer2 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptThreePlayers[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)s_rowPlayer1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)s_rowPlayer2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)s_rowPlayer3 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptFourPlayers[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)s_rowPlayer1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)s_rowPlayer2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)s_rowPlayer3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)s_rowPlayer4 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

// These are about one of them, who goes to his place of a match
sScriptCommand g_scriptPlayer2[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)g_scriptGreeting2 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_2, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptPlayer3[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)g_scriptGreeting3 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_3, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptPlayer4[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)g_scriptGreeting4 } },
    { SCRIPT_FILM, { FILM_PLAYER, SCRIPT_PLAYER_4, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

static sScriptCommand s_rowPlayer1[] = {
    { SCRIPT_PLACE, { 0 }, 8.0f, 2.0f, 3.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_GREETMATCHSTART } },
    { SCRIPT_END }
};

static sScriptCommand s_rowPlayer2[] = {
    { SCRIPT_PLACE, { 0 }, 8.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_MATCHSTARTGREETINGS2 } },
    { SCRIPT_END }
};

static sScriptCommand s_rowPlayer3[] = {
    { SCRIPT_PLACE, { 0 }, 8.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_MATCHSTARTGREETINGS3 } },
    { SCRIPT_END }
};

static sScriptCommand s_rowPlayer4[] = {
    { SCRIPT_PLACE, { 0 }, 8.0f, 2.0f, -4.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_MATCHSTARTGREETINGS4 } },
    { SCRIPT_END }
};

// A player runs to where the first path starts, then does VB_Script_PlyrExample2 (prototype name)
sScriptCommand VB_Script_PlyrExample1[] = {
    { SCRIPT_WAIT, { 500 } },
    { SCRIPT_RUN_TO_PATH, { 0 } },
    { SCRIPT_GO_TO, { (u32)VB_Script_PlyrExample2 } },
    { SCRIPT_END }
};

// A player digs, once (prototype name)
sScriptCommand VB_Script_PlyrExample2[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_DIGUNDER_2H_CENTREMED } },
    { SCRIPT_END }
};

// Five cameras, half a second each; the last one stays (prototype name)
sScriptCommand VB_Script_GameExample1[] = {
    { SCRIPT_CAMERA, { CAMERA_UMPIRE } },
    { SCRIPT_WAIT, { 500 } },
    { SCRIPT_CAMERA, { CAMERA_NET_REVERSE } },
    { SCRIPT_WAIT, { 500 } },
    { SCRIPT_CAMERA, { CAMERA_PLAYER_2 } },
    { SCRIPT_WAIT, { 500 } },
    { SCRIPT_CAMERA, { CAMERA_BOWLS_AREA } },
    { SCRIPT_WAIT, { 500 } },
    { SCRIPT_CAMERA, { CAMERA_CORNER_4 } },
    { SCRIPT_END }
};

// Two cameras of a replay, three seconds each: a corner, and behind player 1 (prototype name)
sScriptCommand VB_Script_Replay1[] = {
    { SCRIPT_CAMERA, { CAMERA_CORNER_2 } },
    { SCRIPT_WAIT, { 3000 } },
    { SCRIPT_CAMERA, { CAMERA_PLAYER_1 } },
    { SCRIPT_WAIT, { 3000 } },
    { SCRIPT_END }
};

// A replay from CAMERA_DYNAMIC_1, as VB_Script_Replay11 (prototype name)
sScriptCommand VB_Script_Replay2[] = {
    { SCRIPT_CAMERA, { CAMERA_DYNAMIC_1 } },
    { SCRIPT_END }
};

// The four corners in a replay, two seconds each; the last one stays (prototype name)
sScriptCommand VB_Script_Replay3[] = {
    { SCRIPT_CAMERA, { CAMERA_CORNER_1 } },
    { SCRIPT_WAIT, { 2000 } },
    { SCRIPT_CAMERA, { CAMERA_CORNER_2 } },
    { SCRIPT_WAIT, { 2000 } },
    { SCRIPT_CAMERA, { CAMERA_CORNER_3 } },
    { SCRIPT_WAIT, { 2000 } },
    { SCRIPT_CAMERA, { CAMERA_CORNER_4 } },
    { SCRIPT_END }
};

// A replay from above (prototype name)
sScriptCommand VB_Script_Replay4[] = {
    { SCRIPT_CAMERA, { CAMERA_ABOVE } },
    { SCRIPT_END }
};

// Two cameras of a replay: behind player 2 for three seconds, the umpire's for two (prototype name)
sScriptCommand VB_Script_Replay5[] = {
    { SCRIPT_CAMERA, { CAMERA_PLAYER_2 } },
    { SCRIPT_WAIT, { 3000 } },
    { SCRIPT_CAMERA, { CAMERA_UMPIRE } },
    { SCRIPT_WAIT, { 2000 } },
    { SCRIPT_END }
};

// A replay from CAMERA_DYNAMIC_3 (prototype name)
sScriptCommand VB_Script_Replay6[] = {
    { SCRIPT_CAMERA, { CAMERA_DYNAMIC_3 } },
    { SCRIPT_END }
};

// Three cameras of a replay: a corner, from above, and CAMERA_DYNAMIC_3, which stays (prototype name)
sScriptCommand VB_Script_Replay7[] = {
    { SCRIPT_CAMERA, { CAMERA_CORNER_3 } },
    { SCRIPT_WAIT, { 2000 } },
    { SCRIPT_CAMERA, { CAMERA_ABOVE } },
    { SCRIPT_WAIT, { 4000 } },
    { SCRIPT_CAMERA, { CAMERA_DYNAMIC_3 } },
    { SCRIPT_END }
};

// A replay from the first corner, as VB_Script_Replay13 (prototype name)
sScriptCommand VB_Script_Replay8[] = {
    { SCRIPT_CAMERA, { CAMERA_CORNER_1 } },
    { SCRIPT_END }
};

// A replay from behind player 1 (prototype name)
sScriptCommand VB_Script_Replay9[] = {
    { SCRIPT_CAMERA, { CAMERA_PLAYER_1 } },
    { SCRIPT_END }
};

// A replay from behind player 3 (prototype name)
sScriptCommand VB_Script_Replay10[] = {
    { SCRIPT_CAMERA, { CAMERA_PLAYER_3 } },
    { SCRIPT_END }
};

// A replay from CAMERA_DYNAMIC_1, as VB_Script_Replay2 (prototype name)
sScriptCommand VB_Script_Replay11[] = {
    { SCRIPT_CAMERA, { CAMERA_DYNAMIC_1 } },
    { SCRIPT_END }
};

// A replay from the umpire's camera (prototype name)
sScriptCommand VB_Script_Replay12[] = {
    { SCRIPT_CAMERA, { CAMERA_UMPIRE } },
    { SCRIPT_END }
};

// A replay from the first corner, as VB_Script_Replay8 (prototype name)
sScriptCommand VB_Script_Replay13[] = {
    { SCRIPT_CAMERA, { CAMERA_CORNER_1 } },
    { SCRIPT_END }
};

// A replay from the fourth corner (prototype name)
sScriptCommand VB_Script_Replay14[] = {
    { SCRIPT_CAMERA, { CAMERA_CORNER_4 } },
    { SCRIPT_END }
};

// After a replay: back to CAMERA_DYNAMIC_2 (prototype name)
sScriptCommand VB_Script_ReplayFinished[] = {
    { SCRIPT_CAMERA, { CAMERA_DYNAMIC_2 } },
    { SCRIPT_END }
};

// A gesture with both fists, as in VB_ScriptP_Best1 (prototype name)
sScriptCommand VB_Script_Win1[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_SIGNAL_BOTHFIST } },
    { SCRIPT_END }
};

// Stamps with a foot, as in VB_ScriptP_Worst1 (prototype name)
sScriptCommand VB_Script_Lose1[] = {
    { SCRIPT_PLAY_ANIM, { ANIM_DEFEAT_STAMPLEFT } },
    { SCRIPT_END }
};

// Players 1 and 2 clap hands in six of the ways below: seven seconds for each, but fourteen for the fourth,
// after which VB_ScriptP_ContactClapLeftTwoLow is missing (prototype name, sic)
sScriptCommand VB_ScritpG_TestAllPaired[] = {
    { SCRIPT_CAMERA, { CAMERA_FREE } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)VB_ScriptP_ContactClapLeftOneHigh } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)VB_ScriptP_ContactClapLeftOneHigh } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)VB_ScriptP_ContactClapLeftOneLow } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)VB_ScriptP_ContactClapLeftOneLow } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)VB_ScriptP_ContactClapLeftOneMid } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)VB_ScriptP_ContactClapLeftOneMid } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)VB_ScriptP_ContactClapLeftTwoHigh } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)VB_ScriptP_ContactClapLeftTwoHigh } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)VB_ScriptP_ContactClapOneAcrossHigh } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)VB_ScriptP_ContactClapOneAcrossHigh } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)VB_ScriptP_ContactClapOneAcrossLow } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)VB_ScriptP_ContactClapOneAcrossLow } },
    { SCRIPT_WAIT, { 7000 } },
    { SCRIPT_END }
};

// The two partners of a paired animation both follow its script, from the same place. No script starts the
// arguments, the cuddles, the clap in the centre and VB_ScriptP_ContactClapLeftTwoLow (prototype names)
sScriptCommand VB_ScriptP_Argument11weak1[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT11WEAK1 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_Argument12weak2[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT12WEAK2 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_Argument13medium1[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT13MEDIUM1 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_Argument13medium2[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT13MEDIUM2 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_Argument14medium2[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT14MEDIUM2 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_Argument15hard1[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT15HARD1 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_Argument16hard2[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_ARGUMENT16HARD2 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_CelebrationCuddle12[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CELEBRATIONCUDDLE12 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_CelebrationCuddle13[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CELEBRATIONCUDDLE13 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_CelebrationCuddle14[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CELEBRATIONCUDDLE14 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_CelebrationCuddle15[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CELEBRATIONCUDDLE15 } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapCentre[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPCENTREBOTHHANDSDOWNWARDS } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapLeftOneHigh[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPLEFTONEHIGH } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapLeftOneLow[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPLEFTONELOW } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapLeftOneMid[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPLEFTONEMID } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapLeftTwoHigh[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPLEFTTWOHIGH } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapLeftTwoLow[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPLEFTTWOLOW } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapOneAcrossHigh[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPONEACROSSHIGH } },
    { SCRIPT_END }
};

sScriptCommand VB_ScriptP_ContactClapOneAcrossLow[] = {
    { SCRIPT_PLACE, { 0 }, 6.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 180.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_PAIRED_CONTACTCLAPONEACROSSLOW } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChange0[] = {
    { SCRIPT_CAMERA, { CAMERA_FIXED } },
    { SCRIPT_WAIT, { 5000 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChange1[] = {
    { SCRIPT_CAMERA, { CAMERA_POINT } },
    { SCRIPT_CAMERA_POSITION, { 0 }, 1.0f, 2.0f, 1.8f },
    { SCRIPT_CAMERA_TARGET, { 0 }, 0.0f, 0.0f, -3.5f },
    { SCRIPT_START_PLAYER, { SCRIPT_FAR_SIDE_1, (u32)g_scriptSideChangeA1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_FAR_SIDE_2, (u32)g_scriptSideChangeB2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_NEAR_SIDE_1, (u32)g_scriptSideChangeA3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_NEAR_SIDE_2, (u32)g_scriptSideChangeA4 } },
    { SCRIPT_WAIT, { 6000 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChange2[] = {
    { SCRIPT_CAMERA, { CAMERA_POINT } },
    { SCRIPT_CAMERA_POSITION, { 0 }, -1.0f, 2.0f, -1.8f },
    { SCRIPT_CAMERA_TARGET, { 0 }, 0.4f, 0.0f, 3.5f },
    { SCRIPT_START_PLAYER, { SCRIPT_FAR_SIDE_1, (u32)g_scriptSideChangeB1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_FAR_SIDE_2, (u32)g_scriptSideChangeB2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_NEAR_SIDE_1, (u32)g_scriptSideChangeB3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_NEAR_SIDE_2, (u32)g_scriptSideChangeC4 } },
    { SCRIPT_WAIT, { 6000 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChange3[] = {
    { SCRIPT_CAMERA, { CAMERA_POINT } },
    { SCRIPT_CAMERA_POSITION, { 0 }, 5.0f, 2.0f, 5.0f },
    { SCRIPT_CAMERA_TARGET, { 0 }, 0.0f, 0.0f, 0.0f },
    { SCRIPT_START_PLAYER, { SCRIPT_FAR_SIDE_1, (u32)g_scriptSideChangeC1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_FAR_SIDE_2, (u32)g_scriptSideChangeC2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_NEAR_SIDE_1, (u32)g_scriptSideChangeC3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_NEAR_SIDE_2, (u32)g_scriptSideChangeC4 } },
    { SCRIPT_WAIT, { 5000 } },
    { SCRIPT_END }
};

// Three animations for a change of sides, each in four places
sScriptCommand g_scriptSideChangeA1[] = {
    { SCRIPT_PLACE, { 0 }, -2.3f, 0.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_0 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeA2[] = {
    { SCRIPT_PLACE, { 0 }, -2.3f, 0.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_0 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeA3[] = {
    { SCRIPT_PLACE, { 0 }, 2.3f, 0.0f, -1.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_0 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeA4[] = {
    { SCRIPT_PLACE, { 0 }, 2.3f, 0.0f, 1.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_0 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeB1[] = {
    { SCRIPT_PLACE, { 0 }, -2.3f, 0.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeB2[] = {
    { SCRIPT_PLACE, { 0 }, -2.3f, 0.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeB3[] = {
    { SCRIPT_PLACE, { 0 }, 2.3f, 0.0f, -1.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeB4[] = {
    { SCRIPT_PLACE, { 0 }, 2.3f, 0.0f, 1.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeC1[] = {
    { SCRIPT_PLACE, { 0 }, -2.3f, 0.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_2 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeC2[] = {
    { SCRIPT_PLACE, { 0 }, -2.3f, 0.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_2 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeC3[] = {
    { SCRIPT_PLACE, { 0 }, 2.3f, 0.0f, -1.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_2 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptSideChangeC4[] = {
    { SCRIPT_PLACE, { 0 }, 2.3f, 0.0f, 1.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_START_ANIM, { ANIM_DUCKUNDERNET_2 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptTeamALost[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)s_loser1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)s_loser2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)s_winner3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)s_winner4 } },
    { SCRIPT_FILM, { FILM_FAR, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_WAIT, { 3000 } },
    { SCRIPT_FILM, { FILM_LOSE_B, SCRIPT_PLAYER_1, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

sScriptCommand g_scriptTeamBLost[] = {
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_1, (u32)s_winner1 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_2, (u32)s_winner2 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_3, (u32)s_loser3 } },
    { SCRIPT_START_PLAYER, { SCRIPT_PLAYER_4, (u32)s_loser4 } },
    { SCRIPT_FILM, { FILM_FAR, SCRIPT_PLAYER_3, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_WAIT, { 3000 } },
    { SCRIPT_FILM, { FILM_LOSE_A, SCRIPT_PLAYER_3, FILM_JOINT_HEAD, 1 } },
    { SCRIPT_END }
};

static sScriptCommand s_loser1[] = {
    { SCRIPT_PLACE, { 0 }, 5.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_ICE_FALL } },
    { SCRIPT_END }
};

static sScriptCommand s_loser2[] = {
    { SCRIPT_PLACE, { 0 }, 5.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_ICE_FALL } },
    { SCRIPT_END }
};

static sScriptCommand s_loser3[] = {
    { SCRIPT_PLACE, { 0 }, -5.0f, 2.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_ICE_FALL } },
    { SCRIPT_END }
};

static sScriptCommand s_loser4[] = {
    { SCRIPT_PLACE, { 0 }, -5.0f, 2.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_PLAY_ANIM, { ANIM_ICE_FALL } },
    { SCRIPT_END }
};

static sScriptCommand s_winner1[] = {
    { SCRIPT_PLACE, { 0 }, 5.0f, 0.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

static sScriptCommand s_winner2[] = {
    { SCRIPT_PLACE, { 0 }, 5.0f, 0.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 270.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

static sScriptCommand s_winner3[] = {
    { SCRIPT_PLACE, { 0 }, -5.0f, 0.0f, 2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};

static sScriptCommand s_winner4[] = {
    { SCRIPT_PLACE, { 0 }, -5.0f, 0.0f, -2.0f },
    { SCRIPT_TURN, { 0 }, 90.0f, 0.0f, 0.0f },
    { SCRIPT_END }
};
