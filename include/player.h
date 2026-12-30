// player.h -- the players on the court
//
// Names are invented unless noted. Unknown ranges are named by their offset.

#ifndef PLAYER_H
#define PLAYER_H

#include "body.h"
#include "common.h"
#include "dsv.h"
#include "fsm.h"
#include "game.h"
#include "mat.h"
#include "path.h"
#include "planim.h"
#include "plpick.h"
#include "plrun.h"
#include "resdata.h"
#include "script.h"
#include "shape.h"
#include "skel.h"
#include "subskel.h"

#define MAX_PLAYERS             4
#define PLAYER_EXTRA_ANIMS      3               // two hands and the face

#define PLAYER_PARTNER          1               // bit of sPlayer.index: which one of the pair
#define PLAYER_TEAM             2               // bit of sPlayer.index: which side of the net

// sPlayer.flags (invented names)
#define PLAYER_FAR_SIDE         0x00000001      // of the net: x is mirrored
#define PLAYER_COMPUTER         0x00000002      // played by the computer
#define PLAYER_RIGHT_HANDED     0x00000008      // he serves and spikes with the right hand
#define PLAYER_INPUT_USED       0x00000040      // what the buttons said has been done
#define PLAYER_ARRIVED          0x00000100u     // he is where Ai_MoveTo() sent him
#define PLAYER_RUNS_TO_BALL     0x00000200      // to where he hits it (sVBPlyrHit.run)
#define PLAYER_ANALOG_DISABLED  0x00000400      // centre his sticks: for two functions that are never called
#define PLAYER_PASSES_PLAYERS   0x00000800      // the other players do not stop him
#define PLAYER_LEAVES_COURT     0x00001000      // and so on: the limits of the court,
#define PLAYER_CROSSES_NET      0x00002000
#define PLAYER_PASSES_CHAIR     0x00004000      // of the umpire, but see VB_Plyr_ColChair()
#define PLAYER_ABSENT           0x00008000      // not in this game: nothing updates it
#define PLAYER_CAN_ATTACK_INSTANT 0x00010000    // he has the time for an ACT_ATTACK_INSTANT, or is at it
#define PLAYER_CAN_ATTACK       0x00020000      // the same, for that or an ACT_ATTACK_POSITIONAL

// Of a player, for the collisions: the shapes of sBody
typedef struct {
    u32 unk0[300];
} sReplayPose;

// sPlayer.action: what he is about to do. Pick_Choose() has lists of animations for each
enum {
    ACT_NONE,
    ACT_SERVE_UNDERARM,
    ACT_SERVE_SKY,
    ACT_SERVE_OVERARM,
    ACT_SERVE_JUMP,
    ACT_BOWL_MIDDLE,
    ACT_BOWL_LEFT,
    ACT_BOWL_RIGHT,
    ACT_BLOCK_SHALLOW,
    ACT_BLOCK_DEEP,
    ACT_DIG_OVER,                               // these two send the ball over the net without an attack, by
    ACT_VOLLEY_OVER,                            // the same lists (the prototype's OVER_DIG, OVER_VOLLEY). The
                                                // first never comes: ACTIONS_PASS_OR_SET
                                                // gives it only in PSTATE_THIRD_MINE and
                                                // PSTATE_FOURTH_MINE, which never have that set
    ACT_ATTACK_POWER,
    ACT_ATTACK_POSITIONAL,
    ACT_ATTACK_INSTANT,                         // in the first touch or the second
    ACT_ATTACK_FEINT,
    ACT_PASS,
    ACT_SET,
    ACT_LAST_CHANCE,                            // instead of what the buttons ask for, when he is late or no
    ACT_LAST_CHANCE_AT_NET,                     // animation will do: he swings at once, without a run, and
                                                // the ball only bounces off him. The second is for just
                                                // after he waited at the net
    ACT_TEST_ATTACK_INSTANT,                    // only for Pick_Choose(): could he do it now? It takes them
    ACT_TEST_ATTACK_POSITIONAL,                 // for passes when it looks for the place to send the ball to
    NUM_ACTIONS
};

// What the buttons ask for. sPlayer has the same members from `action` on
typedef struct {
    u8      action;                             // ACT_...
    u8      buttons;                            // what it was asked with
    u8      unk2;                               // sPlayer.unk21[1]
    u8      flags;                              // PLAYER_ACTION_...
    sVec2   stick;
    u32     unkC;
    u32     held;
    sPick  *unk14;
    f32     unk18;
    f32     unk1C;
} sPlayerAction;

#define PLAYER_ACTION_ATTACKABLE 0x01           // it leaves the ball BALL_ATTACKABLE: an ACT_SET (invented
                                                // name). Goes to sPlayer.unk21[2] too

// sPlayer.skinDetail, beside 0 and 1. In the prototype, VB_PLYR_LOD_DISTANCE and VB_PLYR_LOD_DISTANCESET
#define SKIN_BY_DISTANCE        3               // 1 when he is far from the camera, and 0 when he is near
#define SKIN_UNTIL_FAR          4               // the same, but once he is far it stays 1. Nothing sets it

// How the player moves in his state. In the prototype, VB_PLYR_MODE_..., without the one of the beach bowls:
// that name is ours. Up to MOVEMENT_CPU_CTRL_SERVE he serves, or throws
typedef enum {
    MOVEMENT_SERVE,                             // only to the sides, while he chooses his place
    MOVEMENT_BOWL,                              // he stays where he is: the stick is for the throw
    MOVEMENT_CPU_CTRL_SERVE,                    // from then on until after the hit
    MOVEMENT_RECEIVE,                           // he waits for the serve
    MOVEMENT_NORMAL,
    MOVEMENT_CPU_CTRL,                          // the game takes him to the ball
    MOVEMENT_BLOCK,                             // at the net
    MOVEMENT_NO_CTRL                            // the stick and the buttons do nothing
} eMovement;

typedef struct sPlayer {
    sVec3       position;
    sVec2       facing;
    f32         rate;                           // (prototype name)
    u8          ball;                           // index into g_balls
    u8          movement;                       // MOVEMENT_...
    u16         stance;                         // how he stands still: 0-4, 10, 11, 20, 30, 40
    f32         runSpeed;                       // (prototype name)
    u8          action;                         // ACT_...
    u8          unk21[3];
    sVec2       stick;
    u32         setTime;                        // (prototype name)
    u32         buttons;
    sPick      *pick;                           // how he hits the ball: Sound_PlayHit() goes by its index
    f32         jump;                           // how high he jumps
    f32         timeScale;                      // how long the animation takes: 1 at PLAYER_ANIM_RATE
    u32         netTime;                        // g_game.time when he last waited at the net
    u16         stanceTime;                     // frames in it: past 600 he takes another one. It also
                                                // times the reaction to a point
    s8          padNum;                         // -1 for none
    s8          skillsIndex;                    // into sAiTable.skills (invented name)
    u8          unk48[4];
    sVec3       unk4C;
    u8          unk58[0x30];
    u32         flags;
    int         replayPose;                     // REPLAY_POSE_..., or the one that a replay took it from
    sPathSpring headSpring;                     // where his head turns to, little by little
    sFsm       *fsm;
    u32         state;                          // PSTATE_...
    sScript     script;                         // the one that he follows
    sCharacterInfo *character;
    sBody       body;
    sPlayerAnim anim;
    u8          index;                          // PLAYER_TEAM | PLAYER_PARTNER
    u8          leftHand;                       // "Bone_LeftHand": numbers of bones, from here on
    u8          rightHand;                      // "Bone_RightHand"
    u8          head;
    u8          neck;
    u8          thorax;
    u8          leftHip;
    u8          rightHip;
    u8          rightShoulder;
    u8          leftShoulder;
    u8          leftRadius;
    u8          rightRadius;
    u8          upperBack;
    u8          lowerBack;
    u8          leftHumerus;
    u8          rightHumerus;
    sSkin      *skins[2];                       // the body and the outfit. Sic: see skinDetail
    u8          unk758[4];
    sDsv       *shadow;
    u8          unk760[4];
    sSkel      *skel;
    u32         skinDetail;                     // 0 or 1: one of `skins`; or SKIN_...
    sSkel      *pExtSkl;                        // the one that the skin follows (prototype name)
    sVec3       vTargetPos;                     // where the computer wants him to go (prototype name)
    sVec3       vAimingPos;                     // (prototype name)
    f32         TimeToPosition;                 // (prototype name)
    f32         desiredShotPower;               // (prototype name)
    u32         selectedShot;                   // AI_SHOT_... (prototype name)
    u32         chosenIdealPosition;            // (prototype name)
    u16         aiFlags;                        // AI_WANTS_INSTANT (`flags` in the prototype)
    u8          unk79A[6];
    f32         footprintVel;                   // two numbers at random for each step, from 0 to 1: for the
    f32         footprintRad;                   // speed of the sand, and for its size (prototype names)
    u32         heldShape;                      // index in sResData.heldShapes, or HELD_SHAPE_NONE
    sPlayerAnim extraAnims[PLAYER_EXTRA_ANIMS];
    sSubSkel    subSkels[SUBSKEL_MAX];
    u8          unk3D58[0xC00];
    sRdrFxTrail fxSwipe[4];                     // the trails of the arms (prototype name)
    u32         swipeTime;                      // when he last served or attacked: from then on they go away
    f32         swipeAlpha;                     // how much they show at that time
    sRdrTexture *skinTextures[2][32];           // of each skin. The number is a guess
    int         speechSoundSource;              // what he says now, or -1 (prototype name)
    u32         accessories;                    // that he wears: one bit for each
} sPlayer;

// sPlayer.heldShape, and two more that VB_Plyr_SetAdditionalObject() takes
enum {
    HELD_SHAPE_NONE = 2,
    HELD_SHAPE_ANY,                             // 0 or 1, at random
    HELD_SHAPE_SAME
};

// The parts of the body that an animation may move alone: see VB_Plyr_FindSubAnimNodes() (prototype names)
enum {
    SUBANIM_LEGS,
    SUBANIM_TOPHALF,
    SUBANIM_HEAD,
    SUBANIM_ARMS,
    SUBANIM_LEFTARM,
    SUBANIM_RIGHTARM,
    SUBANIM_LEFTLEG,
    SUBANIM_RIGHTLEG,
    SUBANIM_NONE
};

#define EXTRA_ANIMS             2               // index in g_anims: of the hands and of the face

// What the buttons do, as sPlayerMode.getActionSet says
typedef enum {
    ACTIONS_NONE,
    ACTIONS_BLOCK,
    ACTIONS_PASS_OR_SET,                        // a first or a second touch. Both buttons together:
                                                // an attack, or over the net ("Pass" in the
                                                // prototype)
    ACTIONS_OVER,                               // a third or a fourth touch: over the net, whatever
                                                // he presses ("Feint" in the prototype)
    ACTIONS_ATTACK,
    ACTIONS_SERVE,
    ACTIONS_SERVE_UNDERARM,                     // from here on, what one step of a tutorial allows
    ACTIONS_SERVE_OVERARM,
    ACTIONS_SERVE_JUMP,
    ACTIONS_PASS,
    ACTIONS_SET,
    ACTIONS_ATTACK_POWER,
    ACTIONS_ATTACK_POSITIONAL,
    ACTIONS_ATTACK_FEINT,
    ACTIONS_BLOCK_SHALLOW,
    ACTIONS_BLOCK_DEEP,
    ACTIONS_BOWL
} eActionSet;

// What stops a player, as sPlayerMode.getLimits says
typedef enum {
    LIMITS_SERVE,                               // he only moves to the sides
    LIMITS_COURT,
    LIMITS_AREA,                                // as far as the arena goes. For the chair, see
                                                // VB_Plyr_ColChair()
    LIMITS_NONE
} ePlayerLimits;

// The player machine of one kind of game
typedef struct sPlayerMode {
    void (*init)(sPlayer *player);
    void (*reset)(sPlayer *player, u32 state);
    void (*update)(sPlayer *player, int runAi);  // `runAi`: the handlers of the A.I. too
    eMovement (*getMovement)(sPlayer *player);      // goes to sPlayer.movement
    ePlayerLimits (*getLimits)(sPlayer *player);    // which lines the player may not cross
    int  (*isDependentState)(sPlayer *player);  // his machine runs before the others' (prototype name)
    void (*start)(void);
    eActionSet (*getActionSet)(sPlayer *player);
    int  (*isServing)(sPlayer *player);
    int  (*isAttacking)(sPlayer *player);
} sPlayerMode;

extern sPlayer g_players[MAX_PLAYERS];
extern sAnimEntry  *g_anims[4];                      // of women, of men, EXTRA_ANIMS; 3 is the umpire

extern sFsm g_plMatchFsm;                       // the one that every player begins with

extern sPlayerMode g_plMatchMode;
extern sPlayerMode g_plTutServeMode;
extern sPlayerMode g_plTutMoveMode;
extern sPlayerMode g_plTutPassMode;
extern sPlayerMode g_plTutSetMode;
extern sPlayerMode g_plTutAttackMode;
extern sPlayerMode g_plTutBlockMode;
extern sPlayerMode g_plTutSpikeMode;
extern sPlayerMode g_plBowlsMode;
extern sPlayerMode g_plNerdSmashMode;

// The player being updated. The handlers and conditions of a machine take no arguments; they read these.
extern sPlayer *g_player;
extern sSkills *g_playerSkills;                 // of the player that it was last set for, together with
                                                // g_player. Some places set g_player alone: after them
                                                // this one, like g_playerTeam, may be of another player
                                                // (invented name)
extern sSkel   *gpPlyrSkel[];                   // "Female skeleton", "Male skeleton": from
                                                // VB_Res_ConstructPlayers()
extern sTeam   *g_playerTeam;

// sVBPlyrHit.flags (invented names)
#define HIT_ATTACKED        0x01                // he sent the ball somewhere with an attack: Attack_OnHit()
#define HIT_FLAG_02         0x02                // never set
#define HIT_SENT            0x04                // he sent it somewhere with a pass, a set or a return
#define HIT_SWING_DUE       0x08                // `startHitTime` is past, and he has not swung since
#define HIT_LAST_CHANCE     0x10                // g_pickScore was not above 0: he swings at once, without a
                                                // run, and the ball only bounces off him
#define HIT_UNEXPECTED      0x20                // the ball hit him before he went for it, or not where
                                                // he hits with: Hit_HitUnexpected()
#define HIT_RELEASED        0x40                // he let the button go
#define HIT_TOUCHED         0x80                // the ball met him since he went for it. Nothing reads it

typedef struct {
    u8  flags;                                  // HIT_...
    u8  unk1[3];
    u32 action;                                 // ACT_...: the player's, when this was filled in
    sVec3 target;                               // (prototype name)
    sVec2 dirn;                                 // (prototype name)
    u32 startHitTime;                           // a time, on the clock of sGame.nextSetTime, as all that
                                                // follow
                                                // (prototype name)
    u32 initialPressTime;                       // (prototype name)
    u32 initialReleaseTime;                     // (prototype name)
    u32 predictedHitTime;                       // (prototype name)
    int firstFrame;                             // that the animation begins with: always 0
    sPlayerRun run;                             // to the place where he hits it
    u32 hitGroundTime;                          // value of sBall.landingTime (prototype name)
    sVec3 hitPos;                               // where he touches the ball (prototype name)
    sVec3 dbgIdleStartPos;                      // (prototype name)
} sVBPlyrHit;                                   // prototype name

extern sVBPlyrHit gVBPlyrHit[MAX_PLAYERS];

// How much of the change to his animation is done, for each player: 0 if none goes on (prototype name)
extern f32       gVBPlyrTween[MAX_PLAYERS];
extern sSkelPose gPlyrAnimOut[MAX_PLAYERS];     // where the bones of each player are (prototype name)
extern sSkelPose gSubSkelAnimOut;               // of the part of a body that is being posed

// What swings while a button waits: up to 100 in a second, and down again
typedef struct {
    u32 value;
    u32 startTime;
    u32 endTime;
} sGauge;

// sServe.flags
#define SERVE_TOSSED        0x01                // the frame of the toss (Serve_OnToss)
#define SERVE_HIT           0x04                // the frame of the hit (Serve_OnHit). Nothing reads it
#define SERVE_RELEASED      0x08                // he let the button go: the aim stays where it is
#define SERVE_BOWL_THROWN   0x10                // the ball of bowls leaves the hand (Serve_OnRelease)
#define SERVE_AUTO          0x20                // the time was over: the game pressed the buttons

// The serve
typedef struct {
    sVec2 center;                               // where the aim is pulled back to: SERVE_DISTANCE before him
    sVec2 aim;                                  // the place that he aims at, on the floor
    sVec2 aimSpeed;
    sGauge gauge;
    u8    flags;                                // SERVE_...
    u8    unk25[3];
    int   type;                                 // (prototype name)
    f32   markSize;                             // of the mark on the floor, by the kind of serve
    f32   markRadius;                           // it shrinks until the hit
    f32   hitTime;                              // in seconds: from `rallyTime` to the hit, and once he lets
                                                // the button go, only what was left of it
    u32   rallyTime;                            // when the rally began
    sVec2 unk3C;
    u32   chooseTime;                           // when he took the ball: TIME_TO_SERVE counts from it
} sServe;

extern sServe g_serve;

// Where the hand hits the ball of a serve. Only g_switches.showServeAim uses it, to show the place
// (prototype name)
extern sVec3 gDbgSrvHitPos;

// How a ball of bowls will be thrown
typedef struct {
    sVec3 direction;
    sVec3 start;                                // where the ball leaves the hand
    s8    swing;                                // 1 or -1: the way that the arrow moves
    u8    unk19;
    u16   yaw;
    u16   pitch;
    u8    unk1E[2];
    f32   power;
    u32   lastTime;                             // of the last update
    u8    flags;                                // THROW_YAW_STOPS, THROW_POWER_STOPS (plserve.c)
    u8    unk29[3];
    u32   stopTime;                             // when the button stopped what swings
    sBall ball;                                 // it is thrown to see where it comes down, and never shown
} sBowlThrow;

// The throws that there are, by a player or by the computer
#define THROW_MIN_POWER     6.0f
#define THROW_MAX_POWER     10.5f
#define THROW_YAW_MIDDLE    16384               // straight ahead: towards plus x
#define THROW_YAW_RANGE     12743               // 70 degrees to each side
#define THROW_PITCH_MIDDLE  0xdc71              // 50 degrees up
#define THROW_PITCH_RANGE   5461                // 30 degrees

extern sBowlThrow g_bowlThrow;

typedef struct {
    sVec2 vInitial;                             // the middle of the place that he aims at (prototype name)
    sVec2 target;                               // where he sends the ball to (prototype name)
    sVec2 targetRatio;                          // the stick, added up: from -0.9 to 0.9 (prototype name)
    sVec2 vConeStart;                           // where the ball will be (prototype name)
    f32   fLength;                              // how far from `vInitial` he can aim: along the way of the
                                                // ball (prototype name),
    f32   fNearWidth;                           // and to each side (prototype names)
    f32   fFarWidth;                            // (prototype name)
    f32   fCurrentScale;                        // the weight of the stick, after the first time
                                                // (prototype name)
    sVec2 unk30;                                // the stick, the first time
    u8    xLock;                                // (prototype name)
    u8    yLock;                                // (prototype name)
    u8    stage;                                // frames since the first time, up to 10 (prototype name)
    u8    shot;                                 // from 0, or NO_SHOT (invented name)
} sVBPlyrSpike;                                 // prototype name

extern sVBPlyrSpike gVBPlyrSpike[MAX_PLAYERS];

int   Player_GetSex(sPlayer *player);            // SEX_...
int   Player_GetSexByIndex(u8 index);
int   Player_IsComputer(sPlayer *player);
void  Player_SetComputer(sPlayer *player);
void  Player_ClearInput(sPlayer *player);

void  Player_Place(sPlayer *player, int anim, sVec3 *position, sVec2 *facing);
sSkills *Player_GetSkills(sPlayer *player);
f32   Player_GetRunSpeed(sPlayer *player);
f32   Player_GetReactionSpeed(sPlayer *player);             // how fast he plays what follows a touch
f32   Player_GetAllowedLack(sPlayer *player);               // three ranges of sAiTable, for his skill
f32   Player_GetBlockBonus(sPlayer *player);
f32   Player_GetNoReactionChance(sPlayer *player);
// The time, in seconds, that a player needs to do something at a place. He may stay `margin` away
void  VB_Plyr_TimeToPtRadius(sPlayer *player, const sVec3 *position, f32 *seconds, f32 margin);
f32   VB_Plyr_GetIKMaxTravel(int time, int longest);        // how far he can go in the time
f32   VB_Plyr_GetRunThenIKMaxTravel(int time);
u16   VB_Plyr_GetIKMaxRotation(int time, int longest);      // how much he can turn
f32   Anim_GetJumpBase(const sAnimEntry *entry, f32 frame);  // the height of its root without the jump
int   VB_Plyr_FindDirectionAnim(f32 side, u16 angle);      // an animation for a run that way
void  VB_Plyr_Process(int index, sVec2 *stick, int action);
void  VB_Plyr_Idle(sPlayer *player, int isStopping);
void  VB_Plyr_GetMat(sPlayer *player, sMat33 *rotation);            // of the way that he faces
int   VB_Plyr_AnimSetTest(sPlayer *player, int anim, int firstFrame, int blendFrames, u8 isForced);
int   VB_Plyr_AnimNoStagger(sPlayer *player);
int   VB_Plyr_StandardPlyrColl(int player);
void  VB_Plyr_SetDirn(sPlayer *player, sVec2 *facing);
void  VB_Plyr_Animate(u32 time, int index);
void  VB_Plyr_RemoveAdditionalObject(sPlayer *player);
int   VB_Plyr_WillBallLandOnMyHalfOfCourt(sPlayer *player);
int   VB_Plyr_AnimIsBlocking(sPlayer *player);
int   VB_Plyr_IsSpiking(int player);                 // is he in PSTATE_ATTACK_GO, ..._SWING or ..._HIT?
f32   VB_Plyr_GetNetDirn(sPlayer *player);           // 1, or -1 for the far side
void  VB_Plyr_GetStartPos2(u8 index, sVec3 *position);
int   VB_Plyr_AnimIsBlockingandNotFinishing(sPlayer *player);
int   VB_Plyr_AnimSet(sPlayer *player, int anim, int firstFrame, int blendFrames, u8 isForced,
                      f32 framesPerSecond);
int   VB_Plyr_AnimSetInfo(sPlayer *player, sAnimEntry *entry, int firstFrame, int blendFrames, u8 isForced,
                          f32 framesPerSecond, sVec3 *position, sMat33 *rotation);
void  VB_Plyr_CalcMaxBlendInFrame(int sex, sAnimEntry *entry);
void  VB_Plyr_SubSkelAnimStartBlend(sPlayer *player, int part, int anim, int blendFrames,
                                    int lastframe);  // hands, face
int   VB_Plyr_GetPairedAnim(sPlayer *player, int anim, int which);
void  VB_Ball_ForceBallQuality(sBall *ball, sPlayer *player, f32 strength);
void  VB_Plyr_AnimUpdateBlendFlag(sPlayer *player, u32 time);
void  Player_GetStartPosition(sPlayer *player, sVec3 *position);    // the place the player starts from
void  Player_GetStartFacing(sPlayer *player, sVec2 *facing);        // and the direction
void  Player_GetServePosition(sPlayer *player, sVec3 *position);    // the place for the sub games
void  VB_Script_PlyrDoScript(sPlayer *player, sScriptCommand *script);  // starts it, or ends his with NULL

// Where a player looks while he moves
enum {
    LOOK_NOWHERE,
    LOOK_AT_BALL,
    LOOK_WHERE_BALL_GOES,
    LOOK_AHEAD,
    LOOK_AT_NET,
    LOOK_AT_UMPIRE,
    LOOK_AT_PARTNER
};

// How scripts move the players. Owners not known yet: 0x1552b8-0x15c810
void VB_Plyr_MoveNormal(sPlayer *player, sVec2 *velocity, int look, int alwaysWalks);
int  Player_IsAnimBlockingScript(sPlayer *player);  // does his animation go on? Not in its last ten
                                                    // frames
void VB_Plyr_FindSubAnimNodes(u32 part, s8 *joints);  // SUBANIM_...: where it begins, in g_player's body
void VB_Plyr_SetPos(sPlayer *player, sVec3 *position);              // puts him there
void VB_Plyr_SetAdditionalObject(sPlayer *player, int shape);  // HELD_SHAPE_...

// GameDraw_Players() calls them for each player
void VB_Plyr_DrawColSphere(sPlayer *player);
void VB_Plyr_Render(sPlayer *player);

static inline int Player_IsPresent(sPlayer *player) {
    return (player->flags & PLAYER_ABSENT) == 0;
}

// The next four let him through, the four after them stop him again, and the last four tell which it is
static inline void Player_SetPassesPlayers(sPlayer *player) {
    player->flags |= PLAYER_PASSES_PLAYERS;
}

static inline void Player_SetLeavesCourt(sPlayer *player) {
    player->flags |= PLAYER_LEAVES_COURT;
}

static inline void Player_SetCrossesNet(sPlayer *player) {
    player->flags |= PLAYER_CROSSES_NET;
}

static inline void Player_SetPassesChair(sPlayer *player) {
    player->flags |= PLAYER_PASSES_CHAIR;
}

static inline void Player_SetHitsPlayers(sPlayer *player) {
    player->flags &= ~PLAYER_PASSES_PLAYERS;
}

static inline void Player_SetStaysOnCourt(sPlayer *player) {
    player->flags &= ~PLAYER_LEAVES_COURT;
}

static inline void Player_SetStaysBehindNet(sPlayer *player) {
    player->flags &= ~PLAYER_CROSSES_NET;
}

static inline void Player_SetHitsChair(sPlayer *player) {
    player->flags &= ~PLAYER_PASSES_CHAIR;
}

static inline int Player_HitsPlayers(sPlayer *player) {
    return (player->flags & PLAYER_PASSES_PLAYERS) == 0;
}

static inline int Player_StaysOnCourt(sPlayer *player) {
    return (player->flags & PLAYER_LEAVES_COURT) == 0;
}

static inline int Player_StaysBehindNet(sPlayer *player) {
    return (player->flags & PLAYER_CROSSES_NET) == 0;
}

static inline int Player_HitsChair(sPlayer *player) {
    return (player->flags & PLAYER_PASSES_CHAIR) == 0;
}

// Is he on the far side of the net? Its body has to stay below Player_IsFarSide(): there the compiler has not
// seen it yet, and calls a function. That is why ball.c has a copy, at its end. (prototype name)
static inline int VB_Plyr_IsPlyrOnWestSide(const sPlayer *player);

static inline int Player_IsFarSide(int index) {
    return VB_Plyr_IsPlyrOnWestSide(&g_players[index]);
}

static inline int VB_Plyr_IsPlyrOnWestSide(const sPlayer *player) {
    return player->flags & PLAYER_FAR_SIDE;
}

static inline void Player_SetPresent(sPlayer *player) {
    player->flags &= ~PLAYER_ABSENT;
}

static inline void Player_SetAbsent(sPlayer *player) {
    player->flags |= PLAYER_ABSENT;
}

// Is there one who touched it? `playerLastHitIndex` says which
static inline int Ball_HasPlayer(sBall *ball) {
    return ball->playerLastHitIndex < MAX_PLAYERS;
}

// The team of the player with this index
#define TEAM_FROM_PLAYER(index)         (((index) & PLAYER_TEAM) >> 1)

// The index in g_teams of the team of a player, and of the other one
#define PLAYER_TEAM_INDEX(player)       (((player)->index & PLAYER_TEAM) >> 1)
#define PLAYER_OTHER_TEAM_INDEX(player) ((((player)->index ^ PLAYER_TEAM) & PLAYER_TEAM) >> 1)

static inline sTeam *Player_GetOtherTeam(sPlayer *player) {
    return &g_teams[PLAYER_OTHER_TEAM_INDEX(player)];
}

#endif
