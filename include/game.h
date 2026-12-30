// game.h -- what the whole game shares: the clock, the balls, the two teams
//
// Names are invented unless noted. Unknown ranges are named by their offset.

#ifndef GAME_H
#define GAME_H

#include "ballpower.h"
#include "common.h"
#include "controls.h"
#include "court.h"
#include "dsv.h"
#include "setup.h"
#include "fnt.h"
#include "fsm.h"
#include "marks.h"
#include "mat.h"
#include "path.h"
#include "planim.h"
#include "rdrfx.h"
#include "script.h"
#include "shape.h"
#include "shots.h"
#include "skel.h"
#include "vec.h"

#define MAX_BALLS               16
#define NUM_GAME_FONTS          2

struct sPlayer;
struct sPlayerMode;
struct sIgMenu;
struct sIgItem;
struct sAnimObject;

// sGameMode.getPauseMenu and sGame.pauseMenu: the menu of the pause. START opens the first three; those from
// PAUSE_MENU_MATCH_OVER on open by themselves
#define PAUSE_MENU_NONE             0
#define PAUSE_MENU_MATCH            1
#define PAUSE_MENU_TRAINING         2
#define PAUSE_MENU_MINI_GAME        3
#define PAUSE_MENU_NO_PAD           4           // a controller was taken out: Controls_CheckRemoved()
#define PAUSE_MENU_MATCH_OVER       5           // of an exhibition match
#define PAUSE_MENU_TRAINING_OVER    6
#define PAUSE_MENU_MINI_GAME_OVER   7           // and of the ice court
#define PAUSE_MENU_8                8           // nothing returns it. As 6, but with no next skill

// The machine that runs one kind of game
typedef struct {
    void (*init)(void);
    void (*update)(void);
    void (*reset)(void);
    void (*restart)(void);                      // starts what the settings ask for
    int  (*getPauseMenu)(void);                  // the one to open now: PAUSE_MENU_...
    int  unk14;
} sGameMode;

// The kinds of game. "Sub game" is from the log
typedef enum {
    SUB_GAME_NONE,
    SUB_GAME_TUT_SERVE,
    SUB_GAME_TUT_MOVE,
    SUB_GAME_TUT_PASS,
    SUB_GAME_TUT_SET,
    SUB_GAME_TUT_ATTACK,
    SUB_GAME_TUT_BLOCK,
    SUB_GAME_TUT_SPIKE,                         // cannot be chosen
    SUB_GAME_8,
    SUB_GAME_BEACH_BOWLS,
    SUB_GAME_MATCH,                             // on the ice court
    SUB_GAME_NERD_SMASH,
    SUB_GAME_12,
    NUM_SUB_GAMES
} eSubGame;

// sGame.flags (invented names)
// The first ones are the parts of the game. Only one runs: see VB_Game_GetMode(). GAME_REPLAY is not one of
// them: it is set together with the part that runs
#define GAME_PAUSE              0x00000001
#define GAME_FRONT_END          0x00000010
#define GAME_REPLAY             0x00000020      // a clip plays, or the demonstration of a tutorial: the A.I.
                                                // of the players does not run
#define GAME_MATCH              0x00000040
#define GAME_START              0x00000080      // when the machine starts
#define GAME_DEMO               0x00000100
#define GAME_FLAG_200           0x00000200      // never set
#define GAME_HOUSE              0x00000400
#define GAME_SUB_GAME           0x00001000
#define GAME_REPLAYS_OFF        0x00002000      // nothing is recorded for them, or shown
#define GAME_UNPAUSE            0x00004000      // the picture clears after a pause
#define GAME_HIGHLIGHTS         0x00008000      // the replay goes on from clip to clip, to the last one
#define GAME_RAW_STICK          0x00010000      // the camera does not turn the stick: for the throw of bowls
#define GAME_TELEPORTED         0x00100000L     // player 0, and so on: VB_Plyr_SignalTeleport()
#define GAME_ALL_TELEPORTED     (15 * GAME_TELEPORTED)

// sGame.shown: what the game has now. The ice court has no sand, and Beach Bowls no net
#define GAME_SHOWS_SAND         0x00000001
#define GAME_SHOWS_MARKS        0x00000002      // and the numbers over the heads
#define GAME_SHOWS_NET          0x00000004

typedef struct {
    u32                 flags;
    u32                 prevflags;              // the part of the game that was paused (prototype name)
    int                 nextMode;               // the part of the game to change to, or -1 (prototype name)
    u32                 shown;                  // GAME_SHOWS_...
    u32                 tickCount;              // the last time that VB_Game_UpdateTimer() took
                                                // (prototype name)
    u32                 ticksSinceLastFrame;    // and how long after the one before (prototype name)
    u32                 time;                   // in milliseconds
    u32                 fwdTime;                // another time (prototype name)
    u32                 systemTime;             // in milliseconds too (prototype name)
    f32                 timeScale;              // 0 stops the game
    u32                 timeInc;                // how much the step that runs adds to `time` (prototype name)
    int                 gameDeltaT;             // what is left for more steps (prototype name)
    int                 menuDeltaT;             // nothing uses it (prototype name)
    u32                 settime;                // `time` before the step (prototype name)
    u32                 nextSetTime;            // (prototype name)
    u32                 camMode;                // nothing reads it (prototype name)
    u32                 stepCount;              // how many times VB_Game_UpdateLogic() ran (invented name)
    eSubGame            subGame;
    sGameMode          *gameMode;
    struct sPlayerMode *playerMode;             // of the machine that runs each player
    u32                 aiSkill;                // a percentage, set by the difficulty: 10 to 80
    sRdrFnt             fonts[NUM_GAME_FONTS];
    u8                  openingSound;           // the next of openingSounds, of the front end
    u8                  numPlayers;             // that VB_Res_LoadFiles() loaded (invented name)
    u8                  pausePads;              // may use the menu of the pause: one bit for each
                                                // (invented name)
    u8                  unk1AF;
    u32                 pauseMenu;              // PAUSE_MENU_... (invented name)
    int                 needsPress;             // CROSS was not pressed since a text of a tutorial came up:
                                                // letting it go does not close the text yet (invented name)
    u8                  wasReplay;              // was GAME_REPLAY set in the last frame? (invented name)
    u8                  unk1B9[7];
} sGame;

extern sGame g_game;

// How well the computer plays. Each range goes from the worst to the best.
typedef struct {
    f32 worst;
    f32 best;
    f32 unk8;
} sAiRange;

#define AI_FIRST_SKILL          5               // the first range that Ai_GetRangeValue() gives

// What Ai_GetRangeValue() is asked for (invented names). From AI_SKILL_HOLD on there are two ranges of each,
// one after the other: Ai_GetPlayerRangeValue() takes the second for a player whose partner is a person
enum {
    AI_SKILL_STRENGTH,                          // that the ball must have, or he may miss it
    AI_SKILL_HELP,                              // added to how exact the hits of a person are, and half
                                                // of it to those of the computer that plays with him
    AI_SKILL_EXACTNESS,                         // added to those of a computer whose partner is one too
    AI_SKILL_HOLD,                              // how full the gauge of a hit gets
    AI_SKILL_FOLLOW = 5,                        // covers where the attacker first aims (0) or sends it (1)
    AI_SKILL_AIM_TIME = 7,                      // how long before the hit he aims, in ms
    AI_SKILL_BLOCK = 9,                         // the chance that he goes for a block
    AI_SKILL_INSTANT = 11,                      // the chance of AI_WANTS_INSTANT
    AI_SKILL_AIM_LOW = 13,                      // how far from the middle he aims: between these two
    AI_SKILL_AIM_HIGH = 15,
    AI_SKILL_STICK = 17                         // how far he pushes the stick to aim
};

#define NUM_STAT_WEIGHTS        13

typedef struct {
    union {
        sAiRange ranges[24];                    // the first ones are something else
        int      unk0;                          // see Players_SetSkills()
        struct {
            u8  unk0[0xC];
            f32 unkC[5][2];                     // WORST and BEST, for the first numbers of sSkills
            f32 unk34;
            f32 unk38;
        } first;
    } u;
    f32 statWeights[NUM_STAT_WEIGHTS];          // what each number of sPlayerStats is worth
    sShotRange unk154[9];
    sShotRange unk274;
    sShotRange unk294;
    sShotRange unk2B4;
    sShotRange unk2D4;
    sShotRange unk2F4;
    sShotRange unk314;
    sShotRange unk334;
    sShotRange unk354;
    sShotRange unk374;
    sShotRange unk394;
    sShotRange unk3B4;
    sShotRange unk3D4;
    // By sPlayer.skillsIndex. guess: one more than the characters, since 0x180 zero bytes follow the last one
    // in the retail, the size of an entry with its alignment; nothing reaches it
    sSkills    skills[NUM_CHARACTERS + 1];
} sAiTable;

extern sAiTable *g_aiTable;                     // aiTable of game.c: nothing changes it (invented name)

// sBall.flags (invented names)
#define BALL_HITS_NOTHING       0x0001          // until it falls below 0.3 m, or the server can reach it
#define BALL_HELD               0x0002          // in a hand: it does not move by itself, and hits nothing
#define BALL_FOUR_TOUCHES       0x0004          // of one team, in a row
#define BALL_PLAYABLE_0         0x0008          // player 0 may play it: without this it only bounces off him
#define BALL_PLAYABLE_1         0x0010
#define BALL_PLAYABLE_2         0x0020
#define BALL_PLAYABLE_3         0x0040
#define BALL_NET_CROSS_ERROR    0x0080          // a foul: it crossed the net, but not over it
#define BALL_ENABLED            0x0100          // it is in the game: it moves, and is drawn
#define BALL_ATTACKABLE         0x0200
#define BALL_TOUCHED            0x0400          // by a player, in the last Balls_Collide()
#define BALL_QUALITY_OF_TEAM_A  0x0800          // `quality` is the strength for team A, and not for B
#define BALL_ON_FAR_SIDE        0x1000          // of the net: the server's, and then as `hitResult` says when
                                                // it gets to the net. One that goes under it stays as it was
#define BALL_UNDER_NET          0x2000          // how it crossed: set with BALL_NET_CROSS_ERROR. That one is
                                                // cleared if the net then stops the ball, and this one stays
#define BALL_BLOCKED            0x4000          // the last touch was a block
#define BALL_TWO_TOUCHES        0x8000          // of one player, in a row, and the first was not a block
#define BALL_PLAYABLE           (BALL_PLAYABLE_0 | BALL_PLAYABLE_1 | BALL_PLAYABLE_2 | BALL_PLAYABLE_3)
#define BALL_FLAGS_RESET        (BALL_PLAYABLE | BALL_ENABLED)

// sBall.hitResult: where the ball will come down, from the side of the one who hit it last (the prototype's
// BALLHIT_...). North is the side of larger z
enum {
    BALL_OVER_OUT_NORTH,
    BALL_OVER_OUT_SOUTH,
    BALL_OVER_OUT_LONG,                         // past the end of the court
    BALL_OVER_IN,
    BALL_OVER_OUTSIDE_PYLON,                    // nothing gives it
    BALL_SAME_SIDE,                             // it does not get to the other side
    BALL_SAME_SIDE_NET_TOP                      // nor this: it hits the top of the net
};

// sBall.lastHit (invented names)
enum {
    LAST_HIT_NONE,
    LAST_HIT_HELD,                              // Ball_Hold(): it is in a hand
    LAST_HIT_TOSS,                              // of a serve
    LAST_HIT_SERVE,
    LAST_HIT_SPIKE,                             // an attack that Pick_IsSpike() accepts
    LAST_HIT_POKE,                              // an attack that only Pick_IsPoke() accepts
    LAST_HIT_BLOCK,
    LAST_HIT_PASS,                              // to his partner
    LAST_HIT_SET,                               // the same, for a ball that was BALL_ATTACKABLE
    LAST_HIT_RETURN,                            // over the net, and not an attack
    LAST_HIT_BAD                                // it went wrong, or it hit one who did not expect it
};

// sBall.flags2 (invented names)
#define BALL2_THROUGH_PLAYER_0  0x01            // it goes through player 0. << index for the others
#define BALL2_NET_FROM_FAR_SIDE 0x10            // the side that it pushes the net from: see
                                                // Net_PushWithBall()
#define BALL2_SOUND_OF_FORCE    0x20            // this touch has no sound of its own: only the
                                                // one of its force
#define BALL2_RESET_TRAILS      0x40            // once it is in the hand of who holds it

// sBallHit.kind
#define BALL_HIT_NONE           (-1)
#define BALL_HIT_COURT          0               // the ground or a wall
#define BALL_HIT_PLAYER         1
#define BALL_HIT_NET            2
#define BALL_HIT_NERD           3
#define BALL_HIT_BALL           4

// What a ball runs into during a step
typedef struct {
    int          kind;                          // BALL_HIT_...
    int          part;                          // of what it hits
    int          index;                         // of the other ball, or of the player or the nerd, from 1
    f32          timeLeft;                      // of the step, in seconds
    sVec3        position;                      // of the ball
    sVec3        normal;
    sVec3        velocity;                      // against the other
    const sSurface *surface;                    // how much of the speed is kept: along it, and away from it
} sBallHit;

#define BALL_RADIUS             0.1066f         // a volleyball's, in metres

typedef struct {
    sMat33 rotation;
    sVec3 position;
    sVec3 vel;                                  // (prototype name)
    sVec3 prevPos;                              // (prototype name)
    sVec3 prevVel;                              // (prototype name)
    sVec3 f;                                    // the force on it, in newtons: its weight, and the air
                                                // (prototype name)
    sVec3 axisRot;                              // the axis of the spin (prototype name)
    u16 unk6C;                                  // the angle about the axis
    u16 rotSpeed;                               // what is added to it in 16 ms (prototype name)
    sVec3 axisDelta;                            // taken from the axis in the same time (prototype name)
    u32 lastTime;                               // a time (prototype name)
    f32 rad;                                    // the radius (prototype name)
    f32 oneOverM;                               // 1 / its mass, in kilograms (prototype name)
    sVec2 unk88;                                // x and z of where the players go for the ball
    u32 landingTime;                            // a time (prototype name)
    f32 netCrossEstimateY;                      // the height at which it crosses the net (prototype name)
    f32 netCrossEstimateZ;                      // and the z (prototype name)
    sVec2 landing;                              // x and z of where it comes down
    u32 launchTime;                             // a time, on the clock of sGame.nextSetTime (prototype name)
    sVec3 startPosition;                        // at that time
    sVec3 startVelocity;
    u32 playerHitTime;                          // a time: when it last hit a player who may play it
                                                // (invented name)
    sBallHit hit;                               // the first one of the step
    int (*onHit[4])(int time);                  // of each player, when he touches
                                                // the ball: TRUE if it only bounces off him
    u16 flags;                                  // BALL_...
    u8  flags2;                                 // BALL2_...
    u8  lastHit;                                // LAST_HIT_... (invented name)
    u8  boneId;                                 // (prototype name)
    u8  playerLastHitIndex;                     // index of a player (prototype name)
    u8  thisFramesCollisions;                   // what it hit in this step: one bit for each
                                                // BALL_HIT_... (prototype name)
    u8  lastFramesCollisions;                   // the same, in the one before (prototype name)
    u32 netColTime;                             // a time (prototype name)
    sVec3 netColVel;                            // velocity and position at that time (prototype name)
    sVec3 netColPos;                            // (prototype name)
    u32 hitResult;                              // BALL_OVER_... or BALL_SAME_SIDE... (prototype name)
    u32 bPerformNetCollision;                   // (prototype name)
    f32 quality;                                // (prototype name)
    sShape *shape;
    u8  unk140[4];
    sDsv *shadow;
    sBallPower power;
    sRdrFxTrail fxSwipe[3];                     // what it leaves behind (prototype name)
    s8  arrowId;                                // index into sMarks.arrows, or -1 (prototype name)
    u8  unk2EB9[3];
} sBall;

extern sBall g_balls[MAX_BALLS];

#define TEAM_WAITS              0x80            // in sTeam.touches: the other side has the ball
#define TEAM_NO_PLAYER          0xff

// sTeam.flags
#define TEAM_FIRST_HAS_LOWER_Z  0x01
#define TEAM_NEXT_HITTER_LOCKED 0x02            // since a touch (the prototype's words). Nothing reads it

typedef struct {
    u8  player;                                 // index of the one who goes for the ball, or TEAM_NO_PLAYER
    u8  touches;                                // with the next one: 1 when the
                                                // ball comes over, and TEAM_WAITS
    u8  nearNet;                                // index of the one who is nearer
                                                // to the net, or TEAM_NO_PLAYER
    u8  flags;
    f32 distance1;                              // of each player, to where the ball comes down
    f32 distance2;
} sTeam;

extern sTeam g_teams[2];

#define NO_ARROW                (-1)

// sZone.state
#define ZONE_HIDDEN             (-1)
#define ZONE_PLAIN              0
#define ZONE_LIT                1

// sZone.kind: along x and along z, in metres
enum {
    ZONE_1_BY_1,
    ZONE_1_BY_2,
    ZONE_2_BY_2,
    ZONE_1_BY_8,
    ZONE_4_BY_4,
    ZONE_2_BY_1,                                // from here on the picture is turned
    ZONE_8_BY_1
};

// A target on the court
typedef struct {
    int    kind;                                // ZONE_..._BY_..., or -1
    int    state;                               // ZONE_...
    int    firstPicture;
    void  *picture;
    f32    length;
    f32    width;
    sVec3  position;
    sMat33 rotation;
} sZone;

extern char g_zonePictureNames[][32];           // and an empty one at the end

// What the developers could turn on and off. PauseMenu_Create() gives the first values. The names are
// invented, from what each one turns on: most of them, in gamedraw.c
typedef struct {
    int AI;                                     // (prototype name)
    int Replays;                                // (prototype name)
    int showPictures;
    int showCrowd;
    int showMarks;                              // and the numbers over the heads
    int showShapes;                             // of the level
    int showLitShapes;
    int showNet;
    int showAnimObjects;
    int unk24;
    int showSand;
    int unk2C;
    int showPlayers;
    int useFirstSkin;                           // of a player, whatever sPlayer.skinDetail says
    int showBalls;
    int showShadows;
    int showSun;
    int showSkeletons;
    int showBodies;
    int showShapeSpheres;                       // the spheres that hold the shapes of the level
    int showLitShapeSpheres;
    int showPlayerSpheres;
    int showStats;                              // GameDraw_Stats()
    int showAllShapes;                          // without it, only the first shape of each kind
    int isOnCourt;                              // the game is on the court, and not in a flyby of the level
                                                // or the beach house: SHOW_NOT_ON_COURT, SHOW_ONLY_ON_COURT
    int showWater;
    int showUmpire;
    int showCloths;                             // other than the net
    int showSounds;                             // where the sounds of the level are heard
    u32 houseParts;                             // parts of the beach house that are seen: one bit for each
    u8  unk78[0xC];
    struct sIgItem *mi_AI;                      // says which players are people (prototype name)
    int col2DSphere;                            // (prototype name)
    int showHittable;                           // a sphere for whether the ball may hit him
    int showNetParticles;
    int anm_StartPos;                           // (prototype name)
    int anm_CurPos;                             // (prototype name)
    int anm_BlendPos;                           // (prototype name)
    int anm_IdlePos;                            // (prototype name)
    int anm_ExtSkel;                            // (prototype name)
    int anm_PlyrHitPos;                         // (prototype name)
    int anm_InfoHitPos;                         // (prototype name)
    int showServeAim;
    int showRuns;                               // where a player runs from and to
    int showHands;                              // green while they may hit the ball
    int anm_info;                               // (prototype name)
    int showFacing;
    int showHolds;                              // where the hand holds the ball
    int unkC8;
    int unkCC;
    int showBallAxes;                           // what the balls turn about
    int showStrength;                           // GameDraw_Strength()
    u32 freecam_noHud;                          // 1: CAMERA_FREE, and not that of the settings. 2: also no
                                                // pictures: VB_Game_ToggleFreecamNoHud() (prototype name)
    u32 numTriangles;                           // these five: of the level, for GameDraw_Stats()
    u32 numStrips;
    char largestName[32];
    u32 largestTriangles;
    u32 numTextures;
    u32 textureSize;
    int showPlayerParticles;                    // of their sub skeletons
    int showClothParticles;                     // of the cloths that sway up and down
    int isSwaying;                              // do the cloths and the trees of the level sway?
    int showCourt;
} sSwitches;

// Why a rally ended, or what became of a shot of a tutorial. Named after the pictures that tell it:
// "in_front_tr.tex", "4_touch_tr.tex"...
enum {
    RALLY_OUT,
    RALLY_IN,
    RALLY_TOUCHED,                              // it came down on the side of the team that sent it
    RALLY_FOUR_TOUCHES,
    RALLY_TWO_TOUCHES,                          // by one player
    RALLY_PLAYER_UNDER_NET,                     // the prototype's PLAYER_NETFOUL. Nothing sets it
    RALLY_BALL_UNDER_NET,                       // BALL_NET_CROSS_ERROR, with BALL_UNDER_NET (prototype name)
    RALLY_BALL_WIDE_NET                         // the same, without it: never, as the two are set together
                                                // (prototype name)
};

// sMatch.situation: what the next rally may decide
#define SITUATION_SET_POINT_A       0x020
#define SITUATION_MATCH_POINT_A     0x040
#define SITUATION_SET_POINT_B       0x080
#define SITUATION_MATCH_POINT_B     0x100
#define SITUATION_DEUCE             0x200
#define SITUATION_POINT_A           0x400       // none of these: who won the last one
#define SITUATION_POINT_B           0x800

enum {
    COMPUTER_PLAYS_BOTH,
    COMPUTER_PLAYS_B,
    COMPUTER_PLAYS_A,
    COMPUTER_PLAYS_NONE
};

// Index into sMatch.anims: one for each player of the pair
enum {
    ANIMS_WON = 0,
    ANIMS_LOST = 2
};

struct sAnimEntry;

typedef struct {
    struct sAnimEntry *anim;
    u32           request;
} sMatchAnim;

typedef struct {
    u8 points[2];                               // of each team
} sSetScore;

typedef struct {
    f32 all;
    f32 teams[2];
    f32 modifyHappy[2];                         // what the levels of the teams go back to (prototype name)
} sMatchLevels;

#define MAX_SETS                7               // of a match

// sMatch.outcome: what the match means for the tour or the arcade
#define OUTCOME_UNLOCKED        0x01            // something new, whatever the match was
#define OUTCOME_ARCADE_LOST     0x02            // before the bonus match
#define OUTCOME_ARCADE_WON      0x04            // any match, the bonus one too
#define OUTCOME_ARCADE_BONUS    0x08            // the bonus match, won or lost
#define OUTCOME_10              0x10            // never set
#define OUTCOME_TOURNAMENT_WON  0x20
#define OUTCOME_TOUR_WON        0x40
#define OUTCOME_ARCADE          (OUTCOME_ARCADE_LOST | OUTCOME_ARCADE_WON | OUTCOME_ARCADE_BONUS)

// The machine that runs a match. Team A has the players 0 and 1; team B, 2 and 3
typedef struct {
    sFsm       *fsm;
    u32         state;                          // GSTATE_...
    u8          winner;                         // team that won the last rally. It serves
    u8          reason;                         // RALLY_...
    s16         set;                            // from 0
    u8          numSets;
    u8          pointsToWin[MAX_SETS];          // each set
    sSetScore   scores[8];                      // of each set
    u32         startTime;
    u8          lead;                           // that wins a set
    u8          pointsPerSide;                  // the teams change sides after so many
    u8          servingTeam;
    u8          server;                         // index of the player
    u8          serverOfTeam[2];                // which of the pair serves
    u8          unk2E[2];
    u32         endTime;                        // of what is on the screen
    u8          numServes;                      // in a row, by the team that serves
    u8          firstServer;                    // team that served first in the first set
    u8          unk36[2];
    int         isMatchOver;                    // after the last rally, one of these three holds
    int         isSetOver;
    int         isPointOver;
    u32         bPlayingRally;                  // (prototype name)
    u32         bReplayToPlay;                  // is there a replay to show? (prototype name)
    u32         bPlayingReplayRally;            // (prototype name)
    int         isSceneDone;
    int         isSideChange;
    int         hasReaction;                    // does the game show how a team takes the point?
    int         isWipeDone;
    int         isWipeAsked;
    int         isWipeStarted;
    int         wipeKind;
    u32         outcome;                        // OUTCOME_...
    u32         situation;                      // SITUATION_...
    f32         residualInterest;           // (prototype name). From here on, three levels:
                                            // one for all and one for each team
    f32         residualHappy[2];           // (prototype name)
    f32         unk80;
    f32         unk84;
    f32         unk88;
    f32         unk8C;
    sMatchLevels levels;
    u32         bUseUmpire;                 // (prototype name)
    sMatchAnim  anims[4];                       // ANIMS_WON and ANIMS_LOST
    u32         firstAnim;                      // the ones that are played
    u8          animTeam;                       // the team that plays them
    u8          unkCD[3];
    struct sAnimObject *cup;
    sScriptCommand *sideChangeScript;
    u16         sideChangeKind;
    u8          unkDA[2];
    u32         computerTeams;                  // COMPUTER_PLAYS_...
    u8          isOnePerson;                    // does the computer play exactly three players?
    u8          unkE1[3];
    int         unkE4;                          // are there people to play against each other?
    int         isIceCourt;
    u32         noisyObject;                    // index in sResData.animObjects
                                                // of the one that is heard, or -1
                                                // (invented name)
    int         tournament;
} sMatch;

// What a player did. The screen of statistics has a row for each of the four
typedef struct {
    int numServes;
    int servesWon;                              // the rally was won with them
    int servesLost;
    int numBlocks;
    int blocksTouched;                          // the ball touched the hands of the blocker (invented name)
    int blocksWon;
    int blocksLost;
    int numAttacks;
    int attacksWon;
    int attacksLost;
    int numPickUps;
    int pickUpsWon;
    int pickUpsLost;
    int didServe;                               // since Stats_ClearTeamActions() last cleared them
    int didAttack;
    int didBlock;
    int didPickUp;
} sPlayerStats;

// Rallies that a team won in a row
typedef struct {
    int current;
    int longest;
} sStreak;

typedef struct {
    u8           unk0[8];
    sPlayerStats players[4];
    sStreak      streaks[2];
} sStats;

extern sStats g_stats;

typedef struct {
    sFsm *fsm;
    u32   state;                                // GSTATE_...
    u32   startTime;
    u32   judgeTime;                            // the verdict stays on the screen for a while after it
    u32   startPauseTime;                       // a time, on the clock of sGame.systemTime (prototype name)
    u32   serveNo;                              // a count (prototype name)
    u32   numGood;
    u32   result;                               // of the last shot: RALLY_OUT, RALLY_IN or RALLY_BALL_...
    u8    failed;
    sZone zone;
} sTutServe;

typedef struct {
    sFsm *fsm;
    u32   state;
    int   timeLeft;
    u32   startTime;                            // of the introduction, and then of the run (prototype name)
    u32   startPauseTime;                       // a time, on the clock of sGame.systemTime (prototype name)
    sZone zone;
    sZone unk5C;
    u32   unkA4;
    u32   judgeTime;                            // the verdict stays on the screen for a while after it
    u32   arrow;                                // the one on the screen, HUD_TUT_..., or NO_ARROW
    u8    failed;
    u8    numReached;                           // positions
} sTutMove;

typedef struct {
    sFsm *fsm;
    u32   state;
    u32   startTime;
    u32   judgeTime;
    u32   startPauseTime;                       // a time, on the clock of sGame.systemTime (prototype name)
    u32   hitCount;                             // (prototype name)
    u32   touchesAsked;                         // to pass
    u32   launchTime;                           // of the ball
    u8    failed;
} sTutPass;

typedef struct {
    sFsm *fsm;
    u32   state;
    u32   startTime;
    u32   judgeTime;
    u32   touchesAsked;                         // in the marked places, to pass
    u32   launchTime;                           // of the ball
    u8    failed;
    sZone zone;
    u32   lastTouches;
    u32   numReached;                           // marked places
} sTutSet;

typedef struct {
    sFsm *fsm;
    u32   state;
    u32   startTime;
    u32   judgeTime;
    int   launchTime;                           // of the ball, or -1
    u8    failed;
    sZone zone;
    sZone otherZone;
    u32   result;                               // of the last shot: RALLY_OUT, RALLY_IN or RALLY_BALL_...
} sTutAttack;

typedef struct {
    sFsm *fsm;
    u32   state;
    u32   startTime;
    u32   judgeTime;
    int   failed;
    int   launchTime;                           // of the ball, or -1
    u8    wasInZone;                            // player 0, after he touched the ball
    sZone zone;
} sTutBlock;

typedef struct {
    sFsm *fsm;
    u32   state;
    u32   startTime;                            // a time (prototype name)
    u32   passEndTime;                          // a time (prototype name)
} sTutSpike;

// sBowls.next: what follows the judgement of a throw or of a round
enum {
    BOWLS_NEXT_ROUND,
    BOWLS_END_GAME,
    BOWLS_NEXT_THROW,
    BOWLS_END_ROUND
};

typedef struct {
    sFsm           *fsm;
    u32             state;
    u32             startTime;
    u8              points[4];                  // of this round
    u8              total[4];                   // of all rounds
    u8              roundsWon[4];
    s16             round;
    u8              numTied;                    // who play one more round
    u8              inPlay[4];
    u8              turn;                       // index of the player who throws
    u8              ball;                       // the one thrown last. 0 is the jack
    u8              numBalls;
    u8              isJackOut;
    u32             endTime;                    // of what is on the screen
    int             isTurnHidden;
    struct sPlayer *player;                     // the one who throws
    s8              throwers[MAX_BALLS];        // of each ball, or -1
    int             next;                       // BOWLS_...
    u32             Status;                     // 1 in sudden death (prototype name)
    u32             lastState;
    sShape         *court;                      // kept from one game to the next
} sBowls;

#define NERD_SMASH_PLAYERS      2

// sNerdSmash.flags
#define NERD_SMASH_FROZEN       0x01            // the timer is stopped

typedef struct {
    sFsm *fsm;
    u32   state;
    u32   lastTime;                             // of the last update of the timer
    int   timeLeft;
    u32   freezeEnd;
    u32   launchTime[NERD_SMASH_PLAYERS];
    int   score[NERD_SMASH_PLAYERS];
    int   multiplier[NERD_SMASH_PLAYERS];       // of the score
    u8    firstBall[NERD_SMASH_PLAYERS];        // each player has two balls of his own
    u8    flags;                                // NERD_SMASH_...
    u32   enterTime;                            // of the state
    u32   endTime;                              // of what is on the screen
} sNerdSmash;

extern sGameMode g_matchMode;
extern sGameMode g_tutServeMode;
extern sGameMode g_tutMoveMode;
extern sGameMode g_tutPassMode;
extern sGameMode g_tutSetMode;
extern sGameMode g_tutAttackMode;
extern sGameMode g_tutBlockMode;
extern sGameMode g_tutSpikeMode;
extern sGameMode g_bowlsMode;
extern sGameMode g_nerdSmashMode;

extern sMatch g_match;
extern sTutServe g_tutServe;
extern sTutMove g_tutMove;
extern sVec3 g_tutMovePositions[];              // where the player has to go, one after the other
extern sTutPass g_tutPass;
extern sTutSet g_tutSet;
extern sTutAttack g_tutAttack;
extern sTutBlock g_tutBlock;
extern sTutSpike g_tutSpike;
extern sBowls g_bowls;
extern sNerdSmash g_nerdSmash;

static inline int NerdSmash_IsFrozen(void) {
    return g_nerdSmash.flags & NERD_SMASH_FROZEN;
}

#define UMPIRE_ABSENT       1                   // sVBUmpire.flags

// His animations, for Umpire_Play(): their places in "umpireAnim.eab". The names are those of the prototype,
// with UMPIRE_ANIM_ for VB_UMPIRE_ANM_
typedef enum {
    UMPIRE_ANIM_IDLE,
    UMPIRE_ANIM_BALL_IN0,                       // 0: for the team on the far side of the net, and 1:
    UMPIRE_ANIM_BALL_IN1,                       // for the other. So for all the pairs
    UMPIRE_ANIM_BALL_OUT,
    UMPIRE_ANIM_TOUCHED,
    UMPIRE_ANIM_TWO_TOUCH_FOUL,
    UMPIRE_ANIM_FOUR_TOUCH_FOUL,
    UMPIRE_ANIM_BALL_UNDER_NET,
    UMPIRE_ANIM_ANTENNAE_FOUL,
    UMPIRE_ANIM_TEAM_TOSERVE0,
    UMPIRE_ANIM_TEAM_TOSERVE1,
    UMPIRE_ANIM_TEAM_PERMISSION_TOSERVE0,
    UMPIRE_ANIM_TEAM_PERMISSION_TOSERVE1,
    UMPIRE_ANIM_COURT_CHANGE,
    UMPIRE_ANIM_TIMEOUT,                        // nothing plays this one, nor the last two
    UMPIRE_ANIM_END_OF_MATCH,                   // of a set too
    UMPIRE_ANIM_NOD_HEAD,
    UMPIRE_ANIM_SHAKE_HEAD
} eUmpireAnim;

// The umpire
typedef struct {
    sVec3 position;
    sVec3 dirn;                                 // (prototype name)
    sPlayerAnim anim;                           // its pose is `pose`
    sSkelPose pose;
    sSkin *skin;
    sSkel *skel;
    sSkin *pSSkn;                               // (prototype name)
    sDsv  *pDSV;                                // (prototype name)
    sPathSpring look;                           // where he looks, see Head_LookAt()
    u32   time;                                 // (prototype name)
    u32   flags;                                // UMPIRE_ABSENT
    int   source;                               // his voice, or -1
} sVBUmpire;                                    // prototype name

extern sVBUmpire gUmpire;

static inline void Umpire_SetAbsent(void) {
    gUmpire.flags |= UMPIRE_ABSENT;
}

static inline void Umpire_SetPresent(void) {
    gUmpire.flags &= ~UMPIRE_ABSENT;
}

static inline int Umpire_IsPresent(void) {
    return (gUmpire.flags & UMPIRE_ABSENT) == 0;
}

static inline void Ball_SetArrow(sBall *ball, s8 index) {
    ball->arrowId = index;
}

extern int gbVisualsOnly;                       // does the step that runs only show a part of a step?
extern int gDrawChars;                          // are the players, the umpire, the balls and the marks drawn?
                                                // (prototype name)
extern int g_numPicks;                          // how many times in this step Player_StartAction() tried to
                                                // pick an animation. Nothing reads it (invented name)
extern sSwitches g_switches;
extern int g_isSaveMenuOpen;                    // the menu that saves the profile is open, after a match or a
                                                // tutorial (invented name)
extern u32 gBallCurrentIndex;                   // an index that a loop over the balls left as a global
extern int gbPlayerCollisionsDisabled;          // the balls go through the players: in the first 3 frames of
                                                // a replay (prototype name)
extern f32 gPauseResumeStep;                    // how much of FX_PAUSE is still seen in GAME_UNPAUSE: from 1
                                                // to 0 (prototype name)
extern int g_isSaveDone;                        // of the profile
extern int gUnlockQueueLength;                  // how many ids gUnlockQueue has (prototype name)
extern u16 gUnlockQueue[];                      // ids of the last things unlocked, for a message
                                                // (prototype name)
extern int gVBNumPathAnim;                      // how many of gVBResMgr.animObjects there are. The pieces of
                                                // the ice court are after them (prototype name)
extern sSurface   gColSurfArenaFloor_Normal;    // of the floor, but for the two below (prototype name)
extern sSurface   gColSurfArenaFloor_Bowls;     // of the floor of Beach Bowls (prototype name)
extern sSurface   g_colSurfArenaFloorIce;       // of the floor of the ice court (invented name)
extern sSurface *gpColSurfArenaFloor;           // the floor in use: one of those three (prototype name)

// Chooses the floor in use (invented name)
static inline void Court_SetFloor(sSurface *surface) {
    gpColSurfArenaFloor = surface;
}

extern int g_ballInPlay;                        // index into g_balls

// Some of g_ballNames, named after what they are for, or after their textures. An ordinary match takes one
// of the first six at random
#define BALL_ICE_COURT      6                   // the light makes a highlight on it, "BALL7_envs.tex"
#define BALL_JACK           9                   // of Beach Bowls: "miniball.tex"
#define BALL_COCONUT        10                  // these two are those of Nerd Smash
#define BALL_BROWN_COCONUT  11
#define BALL_NERD           12                  // a head

// Names of archives, by number. The ones to load are in lists that end with NULL.
extern char  g_levelNames[][32];                // by sSetup.levelArchive
extern char  g_playerNames[][32];
extern char  g_ballNames[][32];                 // "ball1" to "ball13"
extern char  g_tutorialNames[][32];             // by sub game
extern char  g_umpireNames[][32];
extern char  g_trophyNames[][32];
extern char *g_playersToLoad[];
extern int   g_outfitsToLoad[];
extern char *g_ballsToLoad[];
extern char *g_umpireToLoad;

// match.c
int  Match_WasReleased(int buttons);
int  Match_IsHeld(int buttons);
int  Match_WasButtonPressed(int buttons);          // the same as Match_WasPressed()
int  Match_IsDemoWithout(u32 flags);
void Match_ResetPlayer(u8 index);
void Match_PlayUmpire(void);
void Match_ShowResult(void);
void Players_ClearActions(void);
u8   VB_SMG_GetVisibleCelebTeam(u32 cam);
void VB_SMG_InterestChange(u8 interest, u8 happyA, u8 happyB);
void VB_SMG_SingleTeamHappyChange(u8 happy, u8 team);
void VB_SMG_InterestUp(u8 target);
void VB_SMG_InterestDown(u8 target);
void Match_Restart(void);
void Match_Update(void);

// game.c
f32  Ai_GetRangeValue(int index);
f32  Ai_GetPlayerRangeValue(int index, struct sPlayer *player);
void Game_SetLanguage(int language);
void VB_Game_UpdateTimer(void);
void VB_Game_Update(void);
void VB_Game_SetModeNow(u32 part);
void Game_LoadFont(int font);
f32  Game_GetFontScale(u32 size);
void VB_Game_SetMode(int part);                  // asks for another part of the game
u32  VB_Game_GetMode(void);                      // one of GAME_..., never GAME_REPLAY
void Game_SetFont(u32 size, f32 width, f32 height);
void func_00138C98(void);
void VB_Game_Init(void);                        // sets up the game when the machine starts
void VB_Game_MainGameLoop(void);                // what runs in each frame
void Demo_Quit(void);                           // ends a demonstration
void VB_Game_UpdateBallArrow(sBall *ball, u32 time);
void VB_Game_ToggleFreecamNoHud(void);
int  VB_Game_AreReplaysOn(void);
void VB_Game_UpdateCurrentInputs(void);
int  Players_GetPads(void);                     // the pads of the players that are people: one bit for each
void Level_PlaceNoise(u32 time);
int  Level_IsBeach(u32 levelArchive);
void VB_Game_SetSubGame(int subGame);
eSubGame VB_Game_GetSubGame(void);
void VB_Game_DisableReplays(void);
void VB_Game_EnableReplays(void);
void VB_Game_SetDiffVeryEasy(void);             // these set sGame.aiSkill: 0
void VB_Game_SetDiffEasy(void);                 // 10
void VB_Game_SetDiffNormal(void);               // 20
void VB_Game_SetDiffHard(void);                 // 50
void VB_Game_SetDiffVeryHard(void);             // 80
int  VB_Game_IsDiffVeryEasy(void);              // is sGame.aiSkill below 20?
int  VB_Game_IsDiffEasy(void);                  // is sGame.aiSkill in 20-39?
int  Game_IsNotBowls(void);                     // not Beach Bowls
int  VB_Game_IsDiffNormal(void);                // is it in 40-59?
int  VB_Game_IsDiffHard(void);                  // is it in 60-79?
int  VB_Game_IsDiffVeryHard(void);              // is it 80 or more?
void Game_FadeToQuit(void);                     // out of the match
void Level_FindNoisyObject(void);
void Players_SetSkills(int numPlayers);
// Called when the last screen of a menu has closed, to go...
void VB_Game_FeckMain_Exit(void);               // to the match
void VB_Game_FeckMain_ExitToBeachHouse(void);   // to the beach house
void Game_FadeToNextSkill(void);                // to the next skill of the training
void Game_FadeToSameSkill(void);                // to the same skill again
void Game_FadeToRestart(void);                  // to the same match again
void VB_Game_FeckPause_Resume(void);            // back to the match
void Game_LeaveHouseSpot(void);                 // away from a spot of the beach house

// load.c
void VB_Res_LoadFiles(char *level, char **players, int *outfits, char **balls, char *umpire, char *tutorial,
                      char *trophy, u32 time);
void Load_LoadTutorial(char *tutorial);
void Load_UnloadTutorial(void);
void Load_LoadLevelPictures(char *level);
void Load_UnloadLevelPictures(void);
void VB_Res_LoadFE(void);
void VB_Res_UnloadFE(void);
void VB_Res_LoadMisc(void);
sResArchive *VB_Res_LoadAll(const char *name, u32 *size, u32 *pLenPhys);  // queues an archive, waits for it
void VB_Res_UnLoadFiles(void);
void VB_Res_SetupFrontEndRdrMem(void);
void VB_Res_Init(void);
void VB_Res_RegenerateTextureList(sSkin *skin, sRdrTexture **textures);  // loads its textures
void Load_RenameSkinTextures(sSkin *skin, sResArchive *archive1, sResArchive *archive2);
void Load_RenameShapeTextures(sShape *shape, sResArchive *archive1, sResArchive *archive2);

// aihit.c
void Ai_ChooseShot(int shot);

// ball.c
void Ball_SetMotion(sBall *ball, u32 time, sVec3 *velocity, sVec3 *position);
void Ball_ResetTrails(sBall *ball);
void VB_Ball_FireToGround(sBall *ball, sVec3 *velocity, f32 x, f32 z, f32 height, f32 curveX, f32 curveZ,
                          f32 gravity);
void VB_Ball_RegisterNonPlayerHit(sBall *ball, int isFarSide);
void VB_BallDisableAll(void);
void Ball_ClearArrows(void);
void VB_Ball_StickToPlyrHand(sBall *ball, struct sPlayer *player);
void VB_Balls_Motion(u32 time);
void VB_Ball_Init(sBall *ball, f32 radius, int time);
int  Ball_IsAtRest(sBall *ball);                 // on the sand

// cheat.c
void Cheat_TurnOff(int mask);

// crowd.c
void VB_Crowd_Clear(void);

// effect.c
void VB_FXInit(u32 numBalls, u32 time);
void VB_FXBallReset(u32 numBalls, u32 time);
void VB_FXPlyrReset(struct sPlayer *player, u32 time);
void Effect_ResetAll(u32 numBalls, u32 time);
void Effect_AddBreath(const sVec3 *pos, const sVec3 *dir, u32 time);         // the breath of a player
void Effect_ResetBallTrails(sBall *ball, u32 time);

// hud.c
void VB_Hud_RestoreState(void);
void VB_Hud_SetDisplay(int display);
void VB_Hud_StoreState(void);
int  VB_Hud_FEdone(void);
void VB_Hud_SetScore(u32 pointsA, u32 pointsB);
void VB_Hud_SetSets(u32 setsA, u32 setsB);
void VB_Hud_SetNames(struct sPlayer *player1, struct sPlayer *player2, struct sPlayer *player3,
                     struct sPlayer *player4);
void VB_Hud_SetServePlayer(struct sPlayer *server);
void Hud_SetCupArcade(u32 difficulty);
void Hud_SetCupTour(u32 difficulty);
void Hud_SetCupTournament(u32 tournament);
void Hud_SetOnDark(void (*done)(void));         // HUD_FADE calls it when the screen is dark
int  Hud_IsVenueOrStatsShown(void);
void VB_Hud_Clear(u8 isAtOnce);
void Hud_SetNerdScores(int score1, int score2); // HUD_NERD_SCORE
void Hud_SetTimeLeft(int seconds, int isFrozen);
void Hud_SetMultiplier(int multiplier, u8 player);  // HUD_NERD_MULTIPLIER_1 and 2
void Hud_SetVenueText(int text);         // TEXT_ARCADE and so on: see hud.h
void VB_Hud_SetMessage(int reason, int result);   // chooses the pictures of HUD_MESSAGE
void VB_Hud_SetPlyrStats(struct sPlayer *player);
void Hud_SetPlyrResults(u8 player, int servesWon, int servesLost, int numServes, int attacksWon,
                        int attacksLost, int numAttacks, int blocksWon, int blocksLost, int numBlocks,
                        int pickUpsWon, int pickUpsLost, int numPickUps);  // HUD_PLAYER_STATS, of a player
void Hud_MarkBestPlayer(u8 player);             // and the best of them
void Hud_SetTeamResults(u8 team, int points, int setsWon, int streak, int attacksWon, int attacksLost,
                        int numAttacks, int bestPlayer);  // HUD_TEAM_STATS, of one of the teams

// nerdsmash.c
int  NerdSmash_IsLevel0(void);
int  NerdSmash_IsLevel1(void);

// player.c
void VB_Plyr_AnimateAll(u32 time);
void VB_Plyr_Col(void);
void VB_Plyr_UpdateCol(u32 time);
void VB_Plyr_AnimateAllSubSkels(int elapsed);
void VB_Plyr_Markers(void);
void VB_Plyr_SubSkelAnimSet(struct sPlayer *player, int part, int anim);
void VB_Plyr_FreeAllPtlSys(void);
void VB_Plyr_SignalTeleport(struct sPlayer *player);  // NULL for all of them
void Player_SetPad(u32 player, u32 padNum);      // -1 for none
void VB_Plyr_Init(void);
void Player_FindBones(struct sPlayer *player);
void VB_Plyr_SetLOD(struct sPlayer *player, int detail);     // sPlayer.skinDetail
void VB_Plyr_SetAllPlyrCol(u8 hasLimits);       // FALSE: the players may go anywhere
void VB_Plyrs_ResetToStartState(void);
void VB_Plyr_SwitchSides(void);

// plserve.c
void Throw_TakeBall(void);
void Throw_StartAim(void);

// stats.c
void Ball_ResetFlags(sBall *ball);
void Stats_Clear(void);
void Stats_ClearTeamActions(int team);
void Stats_WriteTeams(void);
void Stats_WritePlayers(void);

// tutset.c
int  TutSet_GetAskedPlace(void);                // where the partner asks for the ball: 0 to 2

// umpire.c
void Umpire_Reset(void);
void Umpire_Init(const char *name);
void Umpire_Update(u32 time);
void Umpire_Play(eUmpireAnim anim);
int  Umpire_IsIdle(void);

// vbfe.c
u32  Setup_EndMatch(void);                      // what the match means for the tour or the arcade:
                                                // sMatch.outcome
void Setup_EndSubGame(void);
void Setup_ChooseBall(void);                    // chooses the ball of the set-up

// zone.c
void Zone_Init(sZone *zone);
void Zone_Place(sZone *zone, int kind, int state, sVec3 *position);
void Zone_Hide(sZone *zone);
void Zone_SetHit(sZone *zone);
int  Zone_Contains(sZone *zone, sVec3 *position);
void Zone_SetLit(sZone *zone, int lit);

// subgame.c
void VB_SubGame_Update(void);
void SubGame_Select(eSubGame subGame);
void SubGame_Load(void);
void SubGame_Start(eSubGame subGame, int isRestart);
int  SubGame_IsTutorial(eSubGame subGame);
int  SubGame_IsInPlay(eSubGame subGame);

// What Tutorial_SetPassed() takes
enum {
    TUTORIAL_MOVE = 1,
    TUTORIAL_SERVE,
    TUTORIAL_PASS,
    TUTORIAL_SET,
    TUTORIAL_ATTACK,
    TUTORIAL_BLOCK
};

void Tutorial_SetPassed(int skill);
int  Tutorial_IsBasic(void);
int  Tutorial_IsAdvanced(void);
int  Tutorial_CountLocked(int level);
int  Tutorial_GetNext(eSubGame subGame);
int  Tutorial_SelectNext(void);
void Tutorial_SetBasic(void);
void Tutorial_SetAdvanced(void);
void Tutorial_SetDiffEasy(void);
void Tutorial_SetDiffHard(void);
void Tutorial_SetDiffVeryHard(void);

#endif
