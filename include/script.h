// script.h -- small scripts: lists of commands that move the players and the cameras between rallies
//
// Names are invented unless noted.

#ifndef SCRIPT_H
#define SCRIPT_H

#include "common.h"
#include "vec.h"

struct sPlayer;

// sScriptCommand.kind, and what it takes
enum {
    SCRIPT_WALK_TO,                             // a place on the court: its x and z are in `x` and `y`
    SCRIPT_RUN_TO,
    SCRIPT_PLAY_ANIM,                           // an animation. The script waits for its end
    SCRIPT_START_ANIM,                          // an animation. It does not
    SCRIPT_WAIT_ANIM,
    SCRIPT_START_LAYER,                         // an animation and what it moves: see
                                                // VB_Plyr_FindSubAnimNodes()
    SCRIPT_PLACE,                               // x, y, z
    SCRIPT_TURN,                                // x: degrees
    SCRIPT_WALK_PATH,                           // a path, by the place of its name; so do the next four
    SCRIPT_RUN_PATH,
    SCRIPT_PLACE_ON_PATH,                       // at its start
    SCRIPT_WALK_TO_PATH,
    SCRIPT_RUN_TO_PATH,
    SCRIPT_SET_HELD_SHAPE,                      // see VB_Plyr_SetAdditionalObject()
    SCRIPT_START_PLAYER,                        // SCRIPT_PLAYER_... and the script that he will follow
    SCRIPT_CAMERA,                              // an eCamera
    SCRIPT_WAIT,                                // milliseconds
    SCRIPT_FILM,                                // a film, its subject, a joint, how many films to choose from
    SCRIPT_CAMERA_POSITION,                     // x, y, z, for CAMERA_POINT
    SCRIPT_CAMERA_TARGET,                       // x, y, z
    SCRIPT_GO_TO,                               // another script, which takes the place of this one
    SCRIPT_END
};

// Who follows a script. Also the subject of a film, which can be an eFilmSubject from 100 on
enum {
    SCRIPT_PLAYER_1 = 1,
    SCRIPT_PLAYER_2,
    SCRIPT_PLAYER_3,
    SCRIPT_PLAYER_4,
    SCRIPT_WINNER_2,                            // of the last rally
    SCRIPT_WINNER_1,
    SCRIPT_LOSER_2,
    SCRIPT_LOSER_1,
    SCRIPT_SERVER,
    SCRIPT_SERVER_PARTNER,
    SCRIPT_OPPONENT_1,                          // of the server
    SCRIPT_OPPONENT_2,
    SCRIPT_FAR_SIDE_1,                          // of the net
    SCRIPT_FAR_SIDE_2,
    SCRIPT_NEAR_SIDE_1,
    SCRIPT_NEAR_SIDE_2
};

typedef struct {
    int kind;                                   // SCRIPT_...
    u32 args[4];                                // an address for SCRIPT_START_PLAYER and SCRIPT_GO_TO
    f32 x;
    f32 y;
    f32 z;
} sScriptCommand;

// A script that runs
typedef struct {
    sScriptCommand *command;                    // NULL when it has ended
    int             data[2];                    // of the command that runs: a place, a path or a time
} sScript;

extern sScript g_sceneScript;                   // what the cameras do; it starts the scripts of the players
extern sScript g_replayScript;                  // of the cameras of a replay

// The players of a match, in their places; then each of the others in turn
extern sScriptCommand g_scriptMatchPlayer1[];
extern sScriptCommand g_scriptMatchPlayer2[];
extern sScriptCommand g_scriptMatchPlayer3[];
extern sScriptCommand g_scriptMatchPlayer4[];
extern sScriptCommand g_scriptMatchRules[];     // in their places, and no film
extern sScriptCommand g_scriptOnePlayer[];      // one to four players of a mini game
extern sScriptCommand g_scriptTwoPlayers[];
extern sScriptCommand g_scriptThreePlayers[];
extern sScriptCommand g_scriptFourPlayers[];
extern sScriptCommand g_scriptPlayer2[];        // then each of the others in turn
extern sScriptCommand g_scriptPlayer3[];
extern sScriptCommand g_scriptPlayer4[];
extern sScriptCommand g_scriptSideChange0[];    // changes of sides
extern sScriptCommand g_scriptSideChange1[];
extern sScriptCommand g_scriptSideChange2[];
extern sScriptCommand g_scriptSideChange3[];
extern sScriptCommand g_scriptTeamALost[];      // the end of a match on the ice court
extern sScriptCommand g_scriptTeamBLost[];

void Script_Init(void);
void VBScript_CheckGameScript(void);
int  Script_GetPlayer(int player);              // the index of a SCRIPT_PLAYER_...
int  Player_HasScript(struct sPlayer *player);
int  Script_IsDone(void);
void Script_Start(sScriptCommand *script);
void Script_StartReplay(sScriptCommand *script);
void Player_UpdateScript(struct sPlayer *player);
void Script_UpdateScene(void);
void Script_UpdateReplay(void);
void Script_Load(sScriptCommand *script, u32 numPlayers);
int  Script_IsLoaded(void);

#endif
