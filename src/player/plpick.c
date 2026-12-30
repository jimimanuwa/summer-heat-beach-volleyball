// plpick.c -- how a player picks the animation that he hits the ball with
//
// Names are invented unless noted.
//
// Each action has lists of animations. Those that the player can be in time for get a score, and the best one
// wins. A list is only tried when nothing of the ones before it will do.

#include "anim.h"
#include "cheat.h"
#include "common.h"
#include "game.h"
#include "libc.h"
#include "planim.h"
#include "player.h"
#include "plhit.h"
#include "plpick.h"
#include "random.h"
#include "vec.h"

#define MAX_LISTS           20

#define PICK_END            NO_PLAYER_ANIM      // sPick.index: the end of a list
#define ANY_ANGLE           (-0x8000)           // sPick.incomingDirRange, outgoingDirRange: no angle is wrong
#define PICK_KINDS          3

// Scores below 0. Their digits tell them apart in a debugger. Pick_Choose() starts at -1000, so the first two
// rule an animation out. With the third it may still be the best one, but Player_StartAction() does not use
// it: the computer does nothing, and anybody else gets an ACT_LAST_CHANCE. For that action the search starts
// at -1000000: any will do
#define SCORE_TOO_FAR       (-234567)           // he would have to run there or turn first, or the ball is
                                                // too near the net (Pick_AvoidNet)
#define SCORE_WRONG_ANGLE   (-345678)
#define SCORE_LATE          (-123)              // too far even for a run

#define NO_DIRECTION        100000.0f           // g_pickBallWay.x: the ball hardly moves over the court, so
                                                // any angle will do

static void Pick_PreferForward(int *score);
static void Pick_PreferBack(int *score);
static void Pick_PreferLeft(int *score);
static void Pick_PreferRight(int *score);
static void Pick_AvoidFar(int *score);
static void Pick_AvoidNetToo(int *score);
static void Pick_AvoidNet(int *score);
static int  Pick_IsNotKind0(void);
static int  Pick_IsNotKind1(void);
static int  Pick_IsNotKind2(void);
static int  Pick_IsKind0(void);
static int  Pick_IsKind2(void);
static int  Pick_IsFastOrNotKind0(void);
static int  Pick_IsFarPlace(void);
static int  Pick_IsNearPlace(void);
static int  Pick_IsSpikeLeftOut(void);
static int  Pick_IsPokeLeftOut(void);
static int  Pick_IsSlowOrKind0(void);
static int  Pick_IsSlowOrKind1(void);
static int  Pick_IsSlowOrKind2(void);
static int  Pick_IsBallFlat(void);
static int  Pick_IsDiveLeftOut(void);
static int  Pick_IsWoman(void);
static int  Pick_IsMan(void);

// The lists. A serve, a bowl, a spike or a poke has an animation for each hand, and here is that of the left:
// see Pick_GetAnim().
// The second line of a record has incomingDirRange and incomingDirOffset, outgoingDirRange and
// outgoingDirOffset, clockwiseIK and anticlockwiseIK, maxIKTime, and in some lists fTopHeight,
// fHeightPowerMultiplier and fLegKickRatio

sPick g_lastChancePicks[] = {
    { ANIM_DIGREFLEX_2H_CENTRE, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_FLIPPER_RH_RIGHT, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_FLIPPER_LH_LEFT, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_FLIPPER_RH_CENTRE, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_2H_RIGHTMED, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_2H_LEFTMED, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_LH_BACKLEFT, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_RH_BACKRIGHT, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTRELOWFAST, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGREFLEX_2H_LEFT, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGREFLEX_2H_RIGHT, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGREFLEX_LH_LEFT, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGREFLEX_RH_RIGHT, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { PICK_END }
};

// For the first touch, by a player who waited at the net less than 0.8 seconds ago
static sPick s_lastChanceAtNetPicks[] = {
    { ANIM_BLOCKSHAL_2H_BACKWARDGOOD, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { PICK_END }
};

sPick g_underarmServePicks[] = {
    { ANIM_SERVEUNDER_LH_RHARD, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 6.0f, 3.0f, 0.0f },
    { PICK_END }
};

sPick g_skyServePicks[] = {
    { ANIM_SERVESKY_LH, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 6.0f, -4.0f, 0.0f },
    { PICK_END }
};

sPick g_overarmServePicks[] = {
    { ANIM_SERVEFLOAT_LH_RHARD, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 3.7f, 1.0f, 0.0f },
    { PICK_END }
};

sPick g_bowlMiddlePicks[] = {
    { ANIM_BEACHBOWLMIDDLE_LH, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 6.0f, 3.0f, 0.0f },
    { PICK_END }
};

sPick g_bowlLeftPicks[] = {
    { ANIM_BEACHBOWL_LEFT_LH, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 6.0f, 3.0f, 0.0f },
    { PICK_END }
};

sPick g_bowlRightPicks[] = {
    { ANIM_BEACHBOWL_RIGHT_LH, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 6.0f, 3.0f, 0.0f },
    { PICK_END }
};

sPick g_jumpServePicks[] = {
    { ANIM_SERVETOPJMP_LH_LHARD, NEXT_NONE, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 3.3f, 0.6f, 0.0f },
    { PICK_END }
};

sPick g_tomCrocPicks[] = {
    { ANIM_TOM_2H_OVERHEAD, NEXT_HIT_REACT_HIGH, Pick_AvoidNet, Pick_IsSlowOrKind1,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_TOM_2H_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind1,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_TOM_2H_LEFTMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind1,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_TOM_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind1,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_CROC_2H_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind0,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_CROC_2H_LEFTMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind0,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_CROC_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind0,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_CHIC_RH_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind2,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_CHIC_LH_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsSlowOrKind2,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { PICK_END }
};

sPick g_setPicks[] = {
    { ANIM_SETSTAND_2H_BACKMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0x8000, 0x2000, 0xe000, 250 },
    { ANIM_SETSTAND_2H_LEFTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_SETSTAND_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_SETSTAND_2H_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsFarPlace,
      0, 0x8000, 0x1000, 0, 0x8000, 0x8000, 250 },
    { ANIM_SETSTAND_2H_FORWARDMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsNearPlace,
      0, 0x8000, 0x1000, 0, 0x8000, 0x8000, 250 },
    { ANIM_SETCROUCH_2H_BACKMED, NEXT_HIT_REACT_HIGH, Pick_AvoidFar, NULL,
      ANY_ANGLE, 0, 0x1000, 0x8000, 0x2000, 0xe000, 250 },
    { ANIM_SETCROUCH_2H_LEFTMED, NEXT_HIT_REACT_HIGH, Pick_AvoidFar, NULL,
      ANY_ANGLE, 0, 0x1000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_SETCROUCH_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, Pick_AvoidFar, NULL,
      ANY_ANGLE, 0, 0x1000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_SETCROUCH_2H_CENTREMED, NEXT_HIT_REACT_HIGH, Pick_AvoidFar, Pick_IsFarPlace,
      0, 0x8000, 0x1000, 0, 0x2000, 0xe000, 250 },
    { ANIM_SETCROUCH_2H_FORWARDMED, NEXT_HIT_REACT_HIGH, Pick_AvoidFar, Pick_IsNearPlace,
      0, 0x8000, 0x1000, 0, 0x2000, 0xe000, 250 },
    { ANIM_SETBUMP_2H_BACKMED, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0x8000, 0x2000, 0xe000, 250 },
    { ANIM_SETBUMP_2H_LEFTMED, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_SETBUMP_2H_RIGHTMED, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_SETBUMP_2H_CENTREMED, NEXT_DIG_CUSHION, NULL, Pick_IsFarPlace,
      0, 0x8000, 0x1000, 0, 0x4000, 0xc000, 250 },
    { ANIM_SETBUMP_2H_FORWARDMED, NEXT_DIG_CUSHION, NULL, Pick_IsNearPlace,
      0, 0x8000, 0x1000, 0, 0x4000, 0xc000, 250 },
    { PICK_END }
};

sPick g_pokeyPassPicks[] = {
    { ANIM_POKEYPASS_LH_FORWARD, NEXT_HIT_REACT_HIGH, Pick_AvoidNetToo, Pick_IsFastOrNotKind0,
      0x1000, 0, 0x1000, 0, 0x2000, 0xe000, 250 },
    { ANIM_POKEYPASS_LH_LEFT, NEXT_HIT_REACT_HIGH, Pick_AvoidNetToo, Pick_IsFastOrNotKind0,
      0x1000, 0, 0x1000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_POKEYPASS_LH_RIGHT, NEXT_HIT_REACT_HIGH, Pick_AvoidNetToo, Pick_IsFastOrNotKind0,
      0x1000, 0, 0x1000, 0x3000, 0x2000, 0xe000, 250 },
    { PICK_END }
};

sPick g_digPicks[] = {
    { ANIM_DIGUNDER_2H_CENTREMED, NEXT_DIG_CUSHION, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x8000, 0x8000, 250 },
    { ANIM_DIGUNDER_2H_RIGHTMED, NEXT_DIG_CUSHION, NULL, NULL,
      0x4000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDER_2H_LEFTMED, NEXT_DIG_CUSHION, NULL, NULL,
      0x4000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGCROUCH_2H_CENTRE, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGCROUCH_2H_RIGHT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGCROUCH_2H_LEFT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGREV_2H_CENTREHIGH, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, 0x2000, 0x8000, 0x0800, 0xf800, 250 },
    { ANIM_DIGREV_2H_LEFTHIGH, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, 0x2000, 0x6000, 0x2000, 0xf800, 250 },
    { ANIM_DIGREV_2H_RIGHTHIGH, NEXT_DIG_CUSHION, NULL, NULL,
      ANY_ANGLE, 0, 0x2000, 0xa000, 0x0800, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTREHIGH, NEXT_DIG_CUSHION, NULL, Pick_IsNotKind2,
      0x2000, 0, 0x3000, 0, 0x4000, 0xc000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTRELOW, NEXT_DIG_CUSHION, NULL, Pick_IsNotKind2,
      0x1000, 0, 0x6000, 0, 0x8000, 0x8000, 250 },
    { ANIM_DIGUNDERLNG_2H_LEFTLOW, NEXT_DIG_CUSHION, NULL, Pick_IsNotKind2,
      0x1000, 0, 0x3000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_RIGHTLOW, NEXT_DIG_CUSHION, NULL, Pick_IsNotKind2,
      0x1000, 0, 0x3000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTREMED, NEXT_DIG_CUSHION, NULL, Pick_IsNotKind2,
      0x1000, 0, 0x3000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGREV_2H_CENTREMED, NEXT_NONE, NULL, Pick_IsBallFlat,
      ANY_ANGLE, 0, ANY_ANGLE, 0x8000, 0x0800, 0xf800, 250 },
    { ANIM_DIGOVERHEAD_2H, NEXT_NONE, NULL, Pick_IsWoman,
      ANY_ANGLE, 0, 0x2000, 0x8000, 0x0800, 0xf800, 250 },
    { ANIM_DIGOVERHEAD_2H_RIGHT, NEXT_NONE, NULL, Pick_IsWoman,
      ANY_ANGLE, 0, 0x2000, 0x6000, 0, 0xe000, 250 },
    { ANIM_DIGOVERHEAD_2H_LEFT, NEXT_NONE, NULL, Pick_IsWoman,
      ANY_ANGLE, 0, 0x2000, 0xa000, 0x2000, 0, 250 },
    { ANIM_DIGOVERHEAD_2H, NEXT_NONE, NULL, Pick_IsMan,
      ANY_ANGLE, 0, 0x2000, 0, 0x0800, 0xf800, 250 },
    { ANIM_DIGOVERHEAD_2H_RIGHT, NEXT_NONE, NULL, Pick_IsMan,
      ANY_ANGLE, 0, 0x2000, 0x3000, 0, 0xe000, 250 },
    { ANIM_DIGOVERHEAD_2H_LEFT, NEXT_NONE, NULL, Pick_IsMan,
      ANY_ANGLE, 0, 0x2000, 0xd000, 0x2000, 0, 250 },
    { ANIM_DIGKNEEBOTH_2H_CENTRE, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEEBOTH_2H_RIGHT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEEBOTH_2H_LEFT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEEBOTH_RH_RIGHT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEEBOTH_LH_LEFT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind0,
      0x2000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEERIGHT_2H_CENTRE, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind1,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEELEFT_2H_CENTRE, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind1,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEERIGHT_2H_RIGHT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind1,
      0x2000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEELEFT_2H_LEFT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind1,
      0x2000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEERIGHT_RH_RIGHT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind1,
      0x2000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGKNEELEFT_LH_LEFT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsNotKind1,
      0x2000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { PICK_END }
};

// The digs that g_pickKind left out of g_digPicks, but for those on the knees.
// BUG: the end of this list is missing in the original, so it goes on with the records of the next one
sPick g_otherDigPicks[] = {
    { ANIM_DIGCROUCH_2H_CENTRE, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsKind0,
      0x2000, 0, 0x2000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGCROUCH_2H_RIGHT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsKind0,
      0x2000, 0, 0x2000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGCROUCH_2H_LEFT, NEXT_DIG_CUSHION, Pick_AvoidFar, Pick_IsKind0,
      0x2000, 0, 0x2000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTREHIGH, NEXT_DIG_CUSHION, NULL, Pick_IsKind2,
      0x2000, 0, 0x3000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTRELOW, NEXT_DIG_CUSHION, NULL, Pick_IsKind2,
      0x1000, 0, 0x3000, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_LEFTLOW, NEXT_DIG_CUSHION, NULL, Pick_IsKind2,
      0x1000, 0, 0x3000, 0x3000, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_RIGHTLOW, NEXT_DIG_CUSHION, NULL, Pick_IsKind2,
      0x1000, 0, 0x3000, 0xd000, 0x2000, 0xe000, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTREMED, NEXT_DIG_CUSHION, NULL, Pick_IsKind2,
      0x1000, 0, 0x3000, 0, 0x2000, 0xe000, 250 }
};

sPick g_jumpingDigPicks[] = {
    { ANIM_DIGREVJMP_2H_CENTREMID, NEXT_NONE, NULL, Pick_IsNotKind2,
      0x2000, 0, 0x2000, 0, 0x0800, 0xf800, 250 },
    { ANIM_DIGREVJMP_2H_LEFTMID, NEXT_NONE, NULL, Pick_IsNotKind1,
      0x2000, 0x3000, 0x2000, 0, 0, 0xe000, 250 },
    { ANIM_DIGREVJMP_2H_RIGHTMID, NEXT_NONE, NULL, Pick_IsNotKind1,
      0x2000, 0xd000, 0x2000, 0, 0x2000, 0, 250 },
    { ANIM_DIGREVJMP_2H_CENTREHIGH, NEXT_NONE, NULL, Pick_IsNotKind2,
      0x2000, 0, 0x2000, 0, 0x0800, 0xf800, 250 },
    { ANIM_DIGREVJMP_2H_LEFTHIGH, NEXT_NONE, NULL, Pick_IsNotKind0,
      0x2000, 0x3000, 0x2000, 0, 0, 0xe000, 250 },
    { ANIM_DIGREVJMP_2H_RIGHTHIGH, NEXT_NONE, NULL, Pick_IsNotKind0,
      0x2000, 0xd000, 0x2000, 0, 0x2000, 0, 250 },
    { PICK_END }
};

sPick g_divePicks[] = {
    { ANIM_DIGDIVE_2H_RIGHTMED, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_2H_LEFTMED, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_2H_CENTREMED, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_2H_CENTREFAST, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_RH_BACKRIGHT, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_LH_BACKLEFT, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_FLIPPER_RH_RIGHT, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_FLIPPER_LH_LEFT, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_DIGDIVE_LH_CENTRE, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { ANIM_FLIPPER_RH_CENTRE, NEXT_NONE, NULL, Pick_IsDiveLeftOut,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250 },
    { PICK_END }
};

// For a ball that comes too soon for the lists before: up to 75 frames per second, but 30 for the computer
sPick g_reflexDigPicks[] = {
    { ANIM_DIGREFLEX_2H_CENTRE, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEX_2H_LEFT, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEX_2H_RIGHT, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEX_LH_LEFT, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEX_RH_RIGHT, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEXTURN_RH_BACKRIGHT, NEXT_NONE, NULL, NULL,
      0x4000, 0x6000, 0x4000, 0x4000, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEXTURN_LH_BACKLEFT, NEXT_NONE, NULL, NULL,
      0x4000, 0xa000, 0x4000, 0xc000, 0x4000, 0xc000, 250 },
    { ANIM_DIGREFLEX_RH_BACKRIGHT, NEXT_NONE, NULL, NULL,
      0x2000, 0xa000, ANY_ANGLE, 0, 0x0800, 0xf800, 250 },
    { ANIM_DIGREFLEX_LH_BACKLEFT, NEXT_NONE, NULL, NULL,
      0x2000, 0x6000, ANY_ANGLE, 0, 0x0800, 0xf800, 250 },
    { ANIM_DIGUNDERLNG_2H_CENTRELOWFAST, NEXT_DIG_CUSHION, NULL, NULL,
      0x2000, 0, 0x2000, 0, 0x4000, 0xc000, 250 },
    { PICK_END }
};

// As g_tomCrocPicks, for a ball that comes too soon: up to 50 frames per second, but 30 for the computer
sPick g_reflexTomCrocPicks[] = {
    { ANIM_TOM_2H_OVERHEAD, NEXT_HIT_REACT_HIGH, Pick_AvoidNet, NULL,
      ANY_ANGLE, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_TOM_2H_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_TOM_2H_LEFTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_TOM_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_CROC_2H_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_CROC_2H_LEFTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_CROC_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_CHIC_RH_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { ANIM_CHIC_LH_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      0x4000, 0, 0x4000, 0, 0x4000, 0xc000, 250 },
    { PICK_END }
};

sPick g_powerAttackPicks[] = {
    { ANIM_SPIKE_LH_CENTREFAST, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.4f },
    { ANIM_SPIKE_LH_CENTREPOWER, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.4f },
    { ANIM_SPIKE_LH_CENTRESLOW, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.4f },
    { ANIM_SPIKENEW_LH_CENTRE, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.2f },
    { ANIM_SPIKE_LH_CENTREJUMPONSPOT, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTRESTANDING, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTRELEANBACK, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTRESTEPBACK, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { PICK_END }
};

sPick g_positionalAttackPicks[] = {
    { ANIM_SPIKE_LH_CENTREPOSITIONAL, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.2f },
    { ANIM_SPIKE_LH_CENTRESLOW, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.2f },
    { ANIM_SPIKENEW_LH_CENTRE, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTREJUMPONSPOT, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTRESTEPBACK, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTRELEANBACK, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { ANIM_SPIKE_LH_CENTRESTANDING, NEXT_NONE, NULL, Pick_IsSpikeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 1.5f, 0.0f, 0.0f },
    { PICK_END }
};

// A poke, for a feint
sPick g_feintPicks[] = {
    { ANIM_POKEYATTACK_LH_CENTRE, NEXT_NONE, NULL, Pick_IsPokeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0, 0x4000, 0xc000, 250, 0.0f, 0.0f, 0.2f },
    { ANIM_POKEYATTACK_LH_LEFT, NEXT_NONE, NULL, Pick_IsPokeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0xd000, 0x4000, 0xc000, 250, 0.0f, 0.0f, 0.2f },
    { ANIM_POKEYATTACK_LH_RIGHT, NEXT_NONE, NULL, Pick_IsPokeLeftOut,
      ANY_ANGLE, 0, 0x2000, 0x3000, 0x4000, 0xc000, 250, 0.0f, 0.0f, 0.2f },
    { PICK_END }
};

// The sets that he feints with when no poke will do
sPick g_feintSetPicks[] = {
    { ANIM_SETSTAND_2H_BACKMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0x8000, 0x4000, 0xc000, 250 },
    { ANIM_SETSTAND_2H_LEFTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0xd000, 0x4000, 0xc000, 250 },
    { ANIM_SETSTAND_2H_RIGHTMED, NEXT_HIT_REACT_HIGH, NULL, NULL,
      ANY_ANGLE, 0, 0x1000, 0x3000, 0x4000, 0xc000, 250 },
    { ANIM_SETSTAND_2H_CENTREMED, NEXT_HIT_REACT_HIGH, NULL, Pick_IsFarPlace,
      0, 0x8000, 0x1000, 0, 0x4000, 0xc000, 250 },
    { PICK_END }
};

sPick g_shallowBlockPicks[] = {
    { ANIM_BLOCKSHAL_2H_FORWARDGOOD, NEXT_BLOCK_REACT, Pick_PreferForward, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.2f, 0.0f },
    // BUG: in the file of the women this animation lacks ANIM_NET_BLOCK, so Pick_Choose() never takes it for
    // one of them
    { ANIM_BLOCKSHAL_2H_BACKWARDGOOD, NEXT_BLOCK_REACT, Pick_PreferBack, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 0.8f, 0.0f },
    { ANIM_BLOCKSHAL_2H_LEFTGOOD, NEXT_BLOCK_REACT, Pick_PreferLeft, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.0f, 0.0f },
    { ANIM_BLOCKSHAL_2H_RIGHTGOOD, NEXT_BLOCK_REACT, Pick_PreferRight, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.0f, 0.0f },
    { ANIM_BLOCKSHAL_2H_CENTREGOOD, NEXT_BLOCK_REACT, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.0f, 0.0f },
    { PICK_END }
};

sPick g_deepBlockPicks[] = {
    { ANIM_BLOCKDEEP_2H_FORWARDGOOD, NEXT_BLOCK_REACT, Pick_PreferForward, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.4f, 0.0f },
    { ANIM_BLOCKDEEP_2H_BACKWARDGOOD, NEXT_BLOCK_REACT, Pick_PreferBack, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 0.6f, 0.0f },
    { ANIM_BLOCKDEEP_2H_LEFTGOOD, NEXT_BLOCK_REACT, Pick_PreferLeft, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.0f, 0.0f },
    { ANIM_BLOCKDEEP_2H_RIGHTGOOD, NEXT_BLOCK_REACT, Pick_PreferRight, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.0f, 0.0f },
    { ANIM_BLOCKDEEP_2H_CENTREGOOD, NEXT_BLOCK_REACT, NULL, NULL,
      ANY_ANGLE, 0, ANY_ANGLE, 0, 0x2000, 0xe000, 250, 0.0f, 1.0f, 0.0f },
    { PICK_END }
};

sPick g_noPicks[] = {
    { PICK_END }
};

// The lists to try for each ACT_..., the best ones first
sPick *g_pickLists[NUM_ACTIONS][MAX_LISTS] = {
    { g_noPicks },
    { g_underarmServePicks, g_noPicks },
    { g_skyServePicks, g_noPicks },
    { g_overarmServePicks, g_noPicks },
    { g_jumpServePicks, g_noPicks },
    { g_bowlMiddlePicks, g_noPicks },
    { g_bowlLeftPicks, g_noPicks },
    { g_bowlRightPicks, g_noPicks },
    { g_shallowBlockPicks, g_noPicks },
    { g_deepBlockPicks, g_noPicks },
    { g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_powerAttackPicks,
      g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_positionalAttackPicks,
      g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_positionalAttackPicks, g_setPicks,
      g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_feintPicks, g_feintSetPicks,
      g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_tomCrocPicks, g_pokeyPassPicks,
      g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_setPicks, g_pokeyPassPicks, g_tomCrocPicks,
      g_jumpingDigPicks, g_digPicks, g_otherDigPicks, g_reflexDigPicks, g_reflexTomCrocPicks, g_divePicks,
      g_noPicks },
    { g_lastChancePicks, g_noPicks },
    { s_lastChanceAtNetPicks, g_noPicks },
    { g_positionalAttackPicks, g_noPicks },
    { g_positionalAttackPicks, g_noPicks }
};

sVec3 g_pickPlace;                              // where the ball is when he hits it, from himself: see
                                                // sAnimEntry.hitPos
sVec3 g_pickContact;                            // and on the court. Its y is not set
sVBPlyrHit g_pickTrial;                         // what the animation that is tried gives

int g_pickTime;                                 // the time to the best one
int g_pickScore;                                // its score
f32 g_pickTimeScale;                            // the one that is tried: what its times are multiplied by
f32 g_pickBestTimeScale;                        // and the best one
f32 g_pickMargin;                               // a margin, in metres
sAnimEntry *g_pickAnim;                         // the animation of the one that is tried
sPick *g_pick;                                  // the one that is tried
sVec2 g_pickBallWay;                            // of the ball over the court, or NO_DIRECTION
sVec2 g_pickGoalWay;                            // to the middle of the place that he should send it to
sVec2 g_pickGoal;                               // the same, in metres: g_pickGoalWay has a length of 1
sVec2 g_pickPlaceWay;                           // meant to go from him to the ball: see Pick_Choose()
u16 gBallOutAngle;                              // of g_pickGoalWay (prototype name)
u16 g_pickBallAngle;                            // of g_pickBallWay
u16 g_pickPlaceAngle;                           // of g_pickPlaceWay
u16 g_pickFacingAngle;                          // of the player now
u16 g_pickTurn;                                 // how far he turns from it to the angle that is tried
int g_pickTrialTime;                            // the time to the one that is tried: see Pick_RateAngle()
u32 gCurrentMaxIKTime;                          // sPick.maxIKTime of the one that is tried (prototype name)
sVec2 g_pickWay;                                // from him to where he has to be
int g_pickKind;                                 // at random for each choice, below PICK_KINDS: many of the
                                                // isLeftOut go by it (guess: so that he does not always hit
                                                // the ball in the same way)

static int Pick_IsNotKind0(void) {
    return g_pickKind != 0;
}

static int Pick_IsNotKind1(void) {
    return g_pickKind != 1;
}

static int Pick_IsNotKind2(void) {
    return g_pickKind != 2;
}

static int Pick_IsKind0(void) {
    return g_pickKind == 0;
}

/* Nothing uses it. */
int Pick_IsKind1(void) {
    return g_pickKind == 1;
}

static int Pick_IsKind2(void) {
    return g_pickKind == 2;
}

/* For sPick.isLeftOut: is the ball faster than 15 metres per second, or is the kind drawn by lot not 0? */
static int Pick_IsFastOrNotKind0(void) {
    if (Vec3_GetLength(&g_balls[g_player->ball].vel) > 15.0f) {
        return TRUE;
    }
    return Pick_IsNotKind0();
}

/* For sPick.isLeftOut: is the middle of the area that he should send the ball to 6 metres away, or more? */
static int Pick_IsFarPlace(void) {
    return Float_Sqrt(g_pickGoal.x * g_pickGoal.x + g_pickGoal.y * g_pickGoal.y) >= 6.0f;
}

/* For sPick.isLeftOut: is the middle of the area that he should send the ball to less than 6 metres away? */
static int Pick_IsNearPlace(void) {
    return Float_Sqrt(g_pickGoal.x * g_pickGoal.x + g_pickGoal.y * g_pickGoal.y) < 6.0f;
}

// For sPick.isLeftOut of the spikes and of the pokes: never. In the prototype, when the strength of the ball
// is below 0.25 and 0.15
static int Pick_IsSpikeLeftOut(void) {
    return FALSE;
}

static int Pick_IsPokeLeftOut(void) {
    return FALSE;
}

/* For sPick.isLeftOut: is the ball slower than 11 metres per second, or is the kind drawn by lot 0? */
static int Pick_IsSlowOrKind0(void) {
    if (Vec3_GetLength(&g_balls[g_player->ball].vel) < 11.0f) {
        return TRUE;
    }
    return g_pickKind == 0;
}

/* For sPick.isLeftOut: is the ball slower than 11 metres per second, or is the kind drawn by lot 1? */
static int Pick_IsSlowOrKind1(void) {
    if (Vec3_GetLength(&g_balls[g_player->ball].vel) < 11.0f) {
        return TRUE;
    }
    return g_pickKind == 1;
}

/* For sPick.isLeftOut: is the ball slower than 15 metres per second (not 11, as for the kinds 0 and 1), or is
   the kind drawn by lot 2? */
static int Pick_IsSlowOrKind2(void) {
    if (Vec3_GetLength(&g_balls[g_player->ball].vel) < 15.0f) {
        return TRUE;
    }
    return g_pickKind == 2;
}

/* For sPick.isLeftOut: did the ball start more along the ground than up? */
static int Pick_IsBallFlat(void) {
    return g_balls[g_player->ball].startVelocity.y * g_balls[g_player->ball].startVelocity.y * 1.5f
           < g_balls[g_player->ball].startVelocity.x * g_balls[g_player->ball].startVelocity.x
             + g_balls[g_player->ball].startVelocity.z * g_balls[g_player->ball].startVelocity.z;
}

/* For sPick.isLeftOut of g_divePicks: TRUE for the first touch, if the computer plays the whole team and
   sGame.aiSkill is below 60. The dives of g_lastChancePicks do not ask it. */
static int Pick_IsDiveLeftOut(void) {
    if (g_teams[g_player->index >> 1].touches >= 2) {
        return FALSE;
    }
    if (!Player_IsComputer(g_player)) {
        return FALSE;
    }
    if (!Player_IsComputer(&g_players[g_player->index ^ PLAYER_PARTNER])) {
        return FALSE;
    }
    if (VB_Game_IsDiffHard() || VB_Game_IsDiffVeryHard()) {
        return FALSE;
    }
    return TRUE;
}

static int Pick_IsWoman(void) {
    return Player_GetSex(g_player) != SEX_MAN;
}

static int Pick_IsMan(void) {
    return Player_GetSex(g_player) == SEX_MAN;
}

// The next four turn the stick to how the player sees the court when he faces the net: minus x is towards the
// net, and minus y to his left

/* Adds 10 to the score while he pushes the stick towards the net: more than 70 that way, and less than 70 to
   either side. */
static void Pick_PreferForward(int *score) {
    f32 x = -g_player->stick.x * VB_Plyr_GetNetDirn(g_player);
    f32 y = -g_player->stick.y * VB_Plyr_GetNetDirn(g_player);

    if (Float_Abs(y) < 70.0f && x < -70.0f) {
        *score += 10;
    }
}

/* Adds 10 to the score while he pushes the stick away from the net: more than 70 that way, and less than 70
   to either side. */
static void Pick_PreferBack(int *score) {
    f32 x = -g_player->stick.x * VB_Plyr_GetNetDirn(g_player);
    f32 y = -g_player->stick.y * VB_Plyr_GetNetDirn(g_player);

    if (Float_Abs(y) < 70.0f && x > 70.0f) {
        *score += 10;
    }
}

/* Adds 10 to the score while he pushes the stick more than 70 to his left, facing the net. How far it is
   pushed towards the net or away from it does not matter. */
static void Pick_PreferLeft(int *score) {
    f32 y = -g_player->stick.y * VB_Plyr_GetNetDirn(g_player);

    if (y < -70.0f) {
        *score += 10;
    }
}

/* Adds 10 to the score while he pushes the stick more than 70 to his right, facing the net. How far it is
   pushed towards the net or away from it does not matter. */
static void Pick_PreferRight(int *score) {
    f32 y = -g_player->stick.y * VB_Plyr_GetNetDirn(g_player);

    if (y > 70.0f) {
        *score += 10;
    }
}

static void Pick_AvoidFar(int *score) {
    if (Vec2_GetLength(&g_pickWay) > 0.2f) {
        *score -= 10000;
    }
}

static void Pick_AvoidNetToo(int *score) {
    if (Float_Abs(g_pickContact.x) < 0.4f) {
        *score = SCORE_TOO_FAR;
    }
}

static void Pick_AvoidNet(int *score) {
    if (Float_Abs(g_pickContact.x) < 0.4f) {
        *score = SCORE_TOO_FAR;
    }
}

/* Is what he picked done neither crouched nor on his knees? TRUE for the dives too. (invented name) */
int Pick_IsNotCrouched(sPlayer *player) {
    switch (player->pick->index) {
    case ANIM_SETCROUCH_2H_CENTREMED:
    case ANIM_SETCROUCH_2H_LEFTMED:
    case ANIM_SETCROUCH_2H_RIGHTMED:
    case ANIM_SETCROUCH_2H_BACKMED:
    case ANIM_SETCROUCH_2H_FORWARDMED:
    case ANIM_DIGCROUCH_2H_CENTRE:
    case ANIM_DIGCROUCH_2H_LEFT:
    case ANIM_DIGCROUCH_2H_RIGHT:
    case ANIM_DIGKNEEBOTH_2H_CENTRE:
    case ANIM_DIGKNEEBOTH_2H_LEFT:
    case ANIM_DIGKNEEBOTH_2H_RIGHT:
    case ANIM_DIGKNEEBOTH_LH_LEFT:
    case ANIM_DIGKNEEBOTH_RH_RIGHT:
    case ANIM_DIGKNEELEFT_2H_CENTRE:
    case ANIM_DIGKNEERIGHT_2H_CENTRE:
    case ANIM_DIGKNEELEFT_2H_LEFT:
    case ANIM_DIGKNEERIGHT_2H_RIGHT:
    case ANIM_DIGKNEELEFT_LH_LEFT:
    case ANIM_DIGKNEERIGHT_RH_RIGHT:
        return FALSE;
    default:
        return TRUE;
    }
}

/* The number in g_anims of the animation of a pick. From 1 to 62 they are in pairs, one for each hand: a
   right-handed player gets the second. (invented name) */
int Pick_GetAnim(sPlayer *player, const sPick *pick) {
    if (player->flags & PLAYER_RIGHT_HANDED) {
        if (pick->index <= ANIM_BEACHBOWL_RIGHT_RH) {
            return pick->index + 1;
        }
    }
    return pick->index;
}

/* Is it a spike? (invented name) */
int Pick_IsSpike(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_SPIKE_LH_CENTRESLOW:
        case ANIM_SPIKE_LH_CENTREFAST:
        case ANIM_SPIKENEW_LH_CENTRE:
        case ANIM_SPIKE_LH_CENTREPOWER:
        case ANIM_SPIKE_LH_CENTREPOSITIONAL:
        case ANIM_SPIKE_LH_CENTRESTANDING:
        case ANIM_SPIKE_LH_CENTRELEANBACK:
        case ANIM_SPIKE_LH_CENTRESTEPBACK:
        case ANIM_SPIKE_LH_CENTREJUMPONSPOT:
            return TRUE;
        }
    }
    return FALSE;
}

/* Is it a poke over the net? FALSE for ANIM_POKEYPASS_... (invented name) */
int Pick_IsPoke(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_POKEYATTACK_LH_CENTRE:
        case ANIM_POKEYATTACK_LH_RIGHT:
        case ANIM_POKEYATTACK_LH_LEFT:
            return TRUE;
        }
    }
    return FALSE;
}

/* Is it a dive? (invented name) */
int Pick_IsDive(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_DIGDIVE_2H_RIGHTMED:
        case ANIM_DIGDIVE_2H_LEFTMED:
        case ANIM_DIGDIVE_2H_CENTREMED:
        case ANIM_DIGDIVE_2H_CENTREFAST:
        case ANIM_DIGDIVE_LH_BACKLEFT:
        case ANIM_DIGDIVE_RH_BACKRIGHT:
        case ANIM_DIGDIVE_LH_CENTRE:
        case ANIM_FLIPPER_RH_CENTRE:
        case ANIM_FLIPPER_RH_RIGHT:
        case ANIM_FLIPPER_LH_LEFT:
            return TRUE;
        }
    }
    return FALSE;
}

/* Is it a reflex dig with one arm? (invented name) */
int Pick_IsOneArmReflex(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_DIGREFLEX_LH_LEFT:
        case ANIM_DIGREFLEX_RH_RIGHT:
        case ANIM_DIGREFLEX_LH_BACKLEFT:
        case ANIM_DIGREFLEX_RH_BACKRIGHT:
        case ANIM_DIGREFLEXTURN_LH_BACKLEFT:
        case ANIM_DIGREFLEXTURN_RH_BACKRIGHT:
            return TRUE;
        }
    }
    return FALSE;
}

/* Is it one of ANIM_TOM_...? (invented name) */
int Pick_IsTom(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_TOM_2H_CENTREMED:
        case ANIM_TOM_2H_LEFTMED:
        case ANIM_TOM_2H_RIGHTMED:
        case ANIM_TOM_2H_OVERHEAD:
            return TRUE;
        }
    }
    return FALSE;
}

/* Is it one of ANIM_CROC_...? (invented name) */
int Pick_IsCroc(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_CROC_2H_LEFTMED:
        case ANIM_CROC_2H_RIGHTMED:
        case ANIM_CROC_2H_CENTREMED:
            return TRUE;
        }
    }
    return FALSE;
}

/* Is it one of ANIM_CHIC_...? (invented name) */
int Pick_IsChicken(const sPick *pick) {
    if (pick) {
        switch (pick->index) {
        case ANIM_CHIC_RH_CENTREMED:
        case ANIM_CHIC_LH_CENTREMED:
            return TRUE;
        }
    }
    return FALSE;
}

/* What the animation that is tried is worth. */
static int Pick_GetValue(void) {
    if (Pick_IsDive(g_pick)) {
        return 900;
    }
    switch (g_pick->index) {
    case ANIM_SPIKE_LH_CENTRESLOW:
    case ANIM_SPIKE_LH_CENTREFAST:
    case ANIM_SPIKE_LH_CENTREPOWER:
    case ANIM_SPIKE_LH_CENTREPOSITIONAL:
    case ANIM_DIGREVJMP_2H_LEFTHIGH:
    case ANIM_DIGREVJMP_2H_CENTREHIGH:
    case ANIM_DIGREVJMP_2H_LEFTMID:
    case ANIM_DIGREVJMP_2H_CENTREMID:
        return 4000;
    case ANIM_SPIKENEW_LH_CENTRE:
        return 3980;
    case ANIM_SPIKE_LH_CENTREJUMPONSPOT:
        return 3970;
    case ANIM_SPIKE_LH_CENTRESTANDING:
    case ANIM_SPIKE_LH_CENTRELEANBACK:
    case ANIM_SPIKE_LH_CENTRESTEPBACK:
        return 3960;
    case ANIM_SETSTAND_2H_CENTREMED:
    case ANIM_SETSTAND_2H_LEFTMED:
    case ANIM_SETSTAND_2H_RIGHTMED:
    case ANIM_SETSTAND_2H_FORWARDMED:
        return 2000;
    case ANIM_SETSTAND_2H_BACKMED:
        return 1950;
    case ANIM_POKEYPASS_LH_FORWARD:
    case ANIM_POKEYPASS_LH_LEFT:
    case ANIM_POKEYPASS_LH_RIGHT:
        return 1500;
    case ANIM_DIGREFLEX_2H_CENTRE:
    case ANIM_DIGREFLEX_2H_LEFT:
    case ANIM_DIGREFLEX_2H_RIGHT:
        return 800;
    case ANIM_DIGREFLEX_LH_LEFT:
    case ANIM_DIGREFLEX_RH_RIGHT:
        return 700;
    default:
        return 1000;
    }
}

/* What it is worth to hit the ball facing that way, or a score below 0: SCORE_WRONG_ANGLE also if he would be
   41 cm from the net or less, or beyond it. Unless it is that one, leaves where he has to be in g_pickTrial,
   the way there in g_pickWay, and the time for it, less 300 ms, in g_pickTrialTime. */
static int Pick_RateAngle(u16 angle) {
    sVBPlyrHit *trial = &g_pickTrial;
    sVec2 *facing = &trial->dirn;
    sPlayer *player = g_player;
    f32 x;
    int time;

    if (g_pick->outgoingDirRange >= 0) {
        u16 wrong = gBallOutAngle - angle - g_pick->outgoingDirOffset;

        if (wrong > 0x8000) {
            wrong = -wrong;
        }
        if (wrong > (u16)g_pick->outgoingDirRange) {
            return SCORE_WRONG_ANGLE;
        }
    }
    if (g_pick->incomingDirRange >= 0 && g_pickBallWay.x < NO_DIRECTION) {
        u16 wrong = g_pickBallAngle - angle - g_pick->incomingDirOffset;

        if (wrong > 0x8000) {
            wrong = -wrong;
        }
        if (0x8000 - wrong > (u16)g_pick->incomingDirRange) {
            return SCORE_WRONG_ANGLE;
        }
    }
    Vec2_SetDirection(facing, angle);
    Hit_GetPlaceForContact(facing, &g_pickPlace, &g_pickContact, &trial->target);
    x = trial->target.x;
    if (!(player->flags & PLAYER_FAR_SIDE)) {
        x = -x;
    }
    if (x > 0.41f) {
        // how long he may go on moving after the animation starts: until 50 ms before he jumps, or before he
        // hits the ball if he does not
        int overlap = g_pickAnim->leaveGndFrame * g_pickTimeScale - 50.0f;

        g_pickWay.x = trial->target.x - player->position.x;
        g_pickWay.y = trial->target.z - player->position.z;
        time = MIN(overlap, 300) + trial->startHitTime - g_game.time;
        g_pickTrialTime = time - 300;
        if (Vec2_GetLength(&g_pickWay) > VB_Plyr_GetIKMaxTravel(time, gCurrentMaxIKTime) ||
            g_pickTurn > VB_Plyr_GetIKMaxRotation(time, gCurrentMaxIKTime)) {
            if (Vec2_GetLength(&g_pickWay) > VB_Plyr_GetRunThenIKMaxTravel(time)) {
                return SCORE_LATE - (int)(Vec2_GetLength(&g_pickWay) * 20.0f);
            }
            return SCORE_TOO_FAR - (int)(Vec2_GetLength(&g_pickWay) * 20.0f);
        }
        return Pick_GetValue() + Vec2_Dot(&player->facing, facing) * 100.0f
               - (int)(Vec2_GetLength(&g_pickWay) * 40.0f);
    }
    return SCORE_WRONG_ANGLE;
}

/* What it is worth to face that way for ACT_LAST_CHANCE and ACT_LAST_CHANCE_AT_NET: only how far he has to go
   counts. It is always below 0, and SCORE_WRONG_ANGLE if the place is 30 cm from the net or less, or beyond
   it. */
static int Pick_RateAngleFast(u16 angle) {
    sVBPlyrHit *trial = &g_pickTrial;
    sVec2 *facing = &trial->dirn;
    sPlayer *player = g_player;
    f32 x;

    Vec2_SetDirection(facing, angle);
    Hit_GetPlaceForContact(facing, &g_pickPlace, &g_pickContact, &trial->target);
    x = trial->target.x;
    if (!(player->flags & PLAYER_FAR_SIDE)) {
        x = -x;
    }
    if (x > 0.3f) {
        g_pickWay.x = trial->target.x - player->position.x;
        g_pickWay.y = trial->target.z - player->position.z;
        return SCORE_TOO_FAR - (int)(Vec2_GetLength(&g_pickWay) * 20.0f);
    }
    return SCORE_WRONG_ANGLE;
}

/* What the animation that is tried is worth if he faces `angle`, or a score below 0 if it will not do: he
   would have to turn too far, Pick_RateAngle() rules it out, or `adjust` does (the Pick_Avoid... ones).
   `adjust` runs only on a score above 0. */
static int Pick_Rate(u16 angle) {
    int score;

    g_pickTurn = angle - g_pickFacingAngle;
    if (g_pickTurn > g_pick->clockwiseIK && g_pickTurn < g_pick->anticlockwiseIK) {
        return SCORE_WRONG_ANGLE;
    }
    if (g_pickTurn > 0x8000) {
        g_pickTurn = -g_pickTurn;
    }
    if ((score = Pick_RateAngle(angle)) > 0) {
        if (g_pick->adjust) {
            g_pick->adjust(&score);
        }
    }
    return score;
}

/* The score of the animation that is tried if he faces `angle`: the farther he has to go, the lower, and
   lower still if the place is 30 cm from the net or less, or beyond it. It is always below 0 (see
   Pick_RateAngleFast), so `adjust` never runs. */
static int Pick_RateFast(u16 angle) {
    int score;

    if ((score = Pick_RateAngleFast(angle)) > 0) {
        if (g_pick->adjust) {
            g_pick->adjust(&score);
        }
    }
    return score;
}

/*
 * Picks the animation for an action: NULL if none will do. It may be one that he is late for: g_pickScore is
 * then below 0. For the hits (ACT_DIG_OVER to ACT_SET) it also fills in gVBPlyrHit, with when and where he
 * hits the ball; for ACT_LAST_CHANCE and ACT_LAST_CHANCE_AT_NET only the direction and the start, which is
 * now; for the others nothing. From ACT_BLOCK_SHALLOW on, `player` becomes g_player. (invented name)
 */
sPick *Pick_Choose(sPlayer *player, u8 action) {
    int list;
    sPick *best = NULL;
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[player->index];
    sBall *ball = &g_balls[player->ball];
    f32 minX;
    f32 maxX;
    f32 minZ;
    f32 maxZ;
    f32 x;
    int score;
    u16 angle;
    int i;

    g_pickTime = 0;
    if (action == ACT_NONE) {
        return NULL;
    }
    if (action < ACT_BLOCK_SHALLOW) {
        g_pickTime = 0;
        g_pickScore = 1000;
        return g_pickLists[action][0];
    }
    g_pickScore = -1000;
    g_pickKind = Random_GetMatchRange(0, PICK_KINDS - 1);
    g_pickBallWay.x = ball->vel.x;
    g_pickBallWay.y = ball->vel.z;
    if (Vec2_GetLength(&g_pickBallWay) < 1.0f
        || Vec2_GetLength(&g_pickBallWay) / Float_Abs(ball->startVelocity.y) < 0.25) {
        g_pickBallAngle = 0;
        g_pickBallWay.x = NO_DIRECTION;
    } else {
        Vec2_NormalizeFast(&g_pickBallWay);
        g_pickBallAngle = Angle_Get(g_pickBallWay.x, g_pickBallWay.y);
    }
    Hit_GetArea(player->index, Hit_GetAreaKind(action), 1.0f,
                g_players[player->index ^ PLAYER_PARTNER].chosenIdealPosition, &minX, &maxX, &minZ, &maxZ);
    g_pickGoalWay.x = (maxX - minX) * 0.5f + minX - player->position.x;
    g_pickGoalWay.y = (maxZ - minZ) * 0.5f + minZ - player->position.z;
    if (Float_Abs(g_pickGoalWay.x) > 0.0f || Float_Abs(g_pickGoalWay.y) > 0.0f) {
        Vec2_Copy(&g_pickGoal, &g_pickGoalWay);
        Vec2_NormalizeFast(&g_pickGoalWay);
    } else {
        Vec2_Set(&g_pickGoalWay, VB_Plyr_GetNetDirn(player), 0.0f);
        Vec2_Copy(&g_pickGoal, &g_pickGoalWay);
    }
    gBallOutAngle = Angle_Get(g_pickGoalWay.x, g_pickGoalWay.y);
    g_player = player;
    g_pickFacingAngle = Angle_Get(player->facing.x, player->facing.y);
    for (list = 0; list < MAX_LISTS; list++) {
        g_pick = g_pickLists[action][list];
        if (g_pick->index == PICK_END) {
            return best;
        }
        if (action == ACT_LAST_CHANCE || action == ACT_LAST_CHANCE_AT_NET) {
            x = ball->unk88.x;
            if (!(player->flags & PLAYER_FAR_SIDE)) {
                x = -x;
            }
            g_pickTimeScale = PLAYER_ANIM_RATE / 40.0f;
            gCurrentMaxIKTime = 250;
            g_pickScore = -1000000;
            if (x > 0.3f) {
                do {
                    g_pickAnim = &g_anims[Player_GetSexByIndex(g_player->index)]
                                         [Pick_GetAnim(g_player, g_pick)];
                    Hit_FindReach(&g_pickPlace, &g_pickContact, &g_pickTrial.startHitTime,
                                  &g_pickTrial.predictedHitTime);
                    for (i = -1; i < 2; i++) {
                        int value = Pick_RateFast(g_pickFacingAngle + (i << 12));

                        if (value > g_pickScore) {
                            g_pickScore = value;
                            // BUG: g_pickTrialTime is that of the last animation that was tried for another
                            // action
                            g_pickTime = g_pickTrialTime;
                            g_pickBestTimeScale = g_pickTimeScale;
                            Vec2_Copy(&pPlyrHit->dirn, &g_pickTrial.dirn);
                            pPlyrHit->startHitTime = g_game.time;
                            best = g_pick;
                        }
                    }
                    g_pick++;
                } while (g_pick->index != PICK_END);
                return best;
            }
            g_pickAnim = &g_anims[Player_GetSexByIndex(g_player->index)][Pick_GetAnim(g_player, g_pick)];
            Hit_FindReach(&g_pickPlace, &g_pickContact, &g_pickTrial.startHitTime,
                          &g_pickTrial.predictedHitTime);
            g_pickTime = g_pickTrialTime;       // BUG: not of this animation, but of one tried before
            g_pickBestTimeScale = g_pickTimeScale;
            Vec2_Copy(&pPlyrHit->dirn, &player->facing);
            pPlyrHit->startHitTime = g_game.time;
            best = g_pick;
            break;
        }
        if (g_pick == g_reflexDigPicks) {
            g_pickTimeScale = PLAYER_ANIM_RATE / 75.0f;
            g_pickMargin = 0.5f;
        } else if (g_pick == g_reflexTomCrocPicks) {
            g_pickTimeScale = PLAYER_ANIM_RATE / 50.0f;
            g_pickMargin = 0.3f;
        } else {
            g_pickTimeScale = 1.0f;
            g_pickMargin = 0.2f;
        }
        if (Player_IsComputer(g_player)) {
            g_pickTimeScale = 1.0f;
            g_pickMargin = 0.1f;
        }
        while (g_pick->index != PICK_END) {
            g_pickAnim = &g_anims[Player_GetSexByIndex(g_player->index)][Pick_GetAnim(g_player, g_pick)];
            if (g_pick->isLeftOut == NULL || !g_pick->isLeftOut()) {
                if (g_pickAnim->hitPos.y == 0.0f) {
                    if (g_pickAnim->flags & ANIM_NET_BLOCK) {
                        score = 100;
                        g_pickTrialTime = 0;
                        if (g_pick->adjust) {
                            g_pick->adjust(&score);
                        }
                        if (score > g_pickScore) {
                            g_pickScore = score;
                            g_pickTime = g_pickTrialTime;
                            g_pickBestTimeScale = g_pickTimeScale;
                            best = g_pick;
                        }
                    }
                } else if (Hit_FindReach(&g_pickPlace, &g_pickContact, &g_pickTrial.startHitTime,
                                         &g_pickTrial.predictedHitTime)) {
                    angle = gBallOutAngle - g_pick->outgoingDirOffset;
                    gCurrentMaxIKTime = g_pick->maxIKTime;
                    // BUG: g_pickPlace counts from the player, and g_pickContact is the one on the court:
                    // this is not the way to the ball
                    g_pickPlaceWay.x = g_pickPlace.x - player->position.x;
                    g_pickPlaceWay.y = g_pickPlace.z - player->position.z;
                    if (g_pickPlaceWay.x != 0.0f || g_pickPlaceWay.y != 0.0f) {
                        Vec2_NormalizeFast(&g_pickPlaceWay);
                    } else {
                        Vec2_Set(&g_pickPlaceWay, VB_Plyr_GetNetDirn(player), 0.0f);
                    }
                    g_pickPlaceAngle = Angle_Get(g_pickPlaceWay.x, g_pickPlaceWay.y);
                    for (i = 0; i < 16; i++) {
                        score = Pick_Rate(angle) - (8 - abs(8 - i)) * 10;
                        if (score > g_pickScore) {
                            g_pickScore = score;
                            best = g_pick;
                            if (action < ACT_TEST_ATTACK_INSTANT) {
                                // The best so far: the player gets what was tried
                                Vec3_Copy(&pPlyrHit->target, &g_pickTrial.target);
                                pPlyrHit->startHitTime = g_pickTrial.startHitTime;
                                pPlyrHit->predictedHitTime = g_pickTrial.predictedHitTime;
                                Vec2_Copy(&pPlyrHit->dirn, &g_pickTrial.dirn);
                                pPlyrHit->hitGroundTime = ball->landingTime;
                                pPlyrHit->hitPos.x = g_pickContact.x;
                                pPlyrHit->hitPos.y = g_pickPlace.y;
                                pPlyrHit->hitPos.z = g_pickContact.z;
                                Vec3_Copy(&pPlyrHit->dbgIdleStartPos, &pPlyrHit->target);
                                pPlyrHit->dbgIdleStartPos.y = 0.0f;
                                g_pickTime = g_pickTrialTime;
                                g_pickBestTimeScale = g_pickTimeScale;
                            }
                        }
                        angle += 0x1000;
                    }
                    score = Pick_Rate(g_pickPlaceAngle) - 20;
                    if (score > g_pickScore) {
                        g_pickScore = score;
                        best = g_pick;
                        if (action < ACT_TEST_ATTACK_INSTANT) {
                            Vec3_Copy(&pPlyrHit->target, &g_pickTrial.target);
                            pPlyrHit->startHitTime = g_pickTrial.startHitTime;
                            pPlyrHit->predictedHitTime = g_pickTrial.predictedHitTime;
                            Vec2_Copy(&pPlyrHit->dirn, &g_pickTrial.dirn);
                            pPlyrHit->hitGroundTime = ball->landingTime;
                            pPlyrHit->hitPos.x = g_pickContact.x;
                            pPlyrHit->hitPos.y = g_pickPlace.y;
                            pPlyrHit->hitPos.z = g_pickContact.z;
                            Vec3_Copy(&pPlyrHit->dbgIdleStartPos, &pPlyrHit->target);
                            pPlyrHit->dbgIdleStartPos.y = 0.0f;
                            g_pickTime = g_pickTrialTime;
                            g_pickBestTimeScale = g_pickTimeScale;
                        }
                    }
                }
            }
            g_pick++;
        }
        if (g_pickScore > 0) {
            break;
        }
    }
    return best;
}

/* How high he jumps for this animation, or 0 if he cannot hit the ball. The highest jump goes first. If he
   can, it also fills in gVBPlyrHit, g_pickScore and g_pickTime; `player` becomes g_player in any case.
   (invented name) */
f32 Pick_FindJump(sPick *pick, sPlayer *player, f32 power) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[player->index];
    sBall *ball = &g_balls[player->ball];
    u8 *frame;                                  // a sAnimFrame: sAnim.frameSize says how many bytes it takes
    f32 highest;
    f32 jump;
    int number;
    int score;
    u16 angle;
    int i;

    g_pickKind = Random_GetMatchRange(0, PICK_KINDS - 1);
    g_pickTimeScale = g_pickBestTimeScale;
    g_player = player;
    g_pick = pick;
    highest = g_playerSkills->unk0[5] * power * g_cheatScale;
    g_pickAnim = &g_anims[Player_GetSexByIndex(g_player->index)][Pick_GetAnim(g_player, g_pick)];
    frame = (u8 *)g_pickAnim->data->frames;
    number = g_pickAnim->timeToHit / MS_PER_FRAME;
    frame += number * g_pickAnim->data->frameSize;
    angle = Angle_Get(pPlyrHit->dirn.x, pPlyrHit->dirn.y);
    for (i = 10; i > 0; i--) {
        jump = highest * i / 10;
        // BUG: Anim_GetJumpBase() counts from jumpStartFrame, and `number` from the start of the animation:
        // the height that it gives is that of jumpStartFrame frames later
        if (Hit_FindJumpReach(&g_pickPlace, &g_pickContact, &g_pickTrial.startHitTime,
                              &g_pickTrial.predictedHitTime,
                              jump * (((sAnimFrame *)frame)->rootPos.y
                                      - Anim_GetJumpBase(g_pickAnim, number)))) {
            score = Pick_Rate(angle);
            if (score > 0) {
                g_pickScore = score;
                // The player gets what was tried
                Vec3_Copy(&pPlyrHit->target, &g_pickTrial.target);
                pPlyrHit->startHitTime = g_pickTrial.startHitTime;
                pPlyrHit->predictedHitTime = g_pickTrial.predictedHitTime;
                Vec2_Copy(&pPlyrHit->dirn, &g_pickTrial.dirn);
                pPlyrHit->hitGroundTime = ball->landingTime;
                pPlyrHit->hitPos.x = g_pickContact.x;
                pPlyrHit->hitPos.y = g_pickPlace.y;
                pPlyrHit->hitPos.z = g_pickContact.z;
                Vec3_Copy(&pPlyrHit->dbgIdleStartPos, &pPlyrHit->target);
                pPlyrHit->dbgIdleStartPos.y = 0.0f;
                g_pickTime = g_pickTrialTime;
                g_pickBestTimeScale = g_pickTimeScale;
                return jump;
            }
        }
    }
    return 0.0f;
}

/* What the times of this animation have to be multiplied by for him to hit the ball, or g_pickBestTimeScale
   if he cannot. `slowest` is a speed in frames per second; it goes first, and then 5 more each time. If he
   can, it also fills in gVBPlyrHit, g_pickScore and g_pickTime; `player` becomes g_player in any case.
   (invented name) */
f32 Pick_FindSpeed(sPick *pick, sPlayer *player, f32 slowest) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[player->index];
    sBall *ball = &g_balls[player->ball];
    u8 *frame;                                  // a sAnimFrame: sAnim.frameSize says how many bytes it takes
    f32 speed = slowest;
    f32 fastest;
    int number;
    int score;
    u16 angle;

    g_pickTimeScale = g_pickBestTimeScale;
    g_pick = pick;
    g_pickKind = Random_GetMatchRange(0, PICK_KINDS - 1);
    g_player = player;
    fastest = PLAYER_ANIM_RATE / g_pickTimeScale;
    g_pickAnim = &g_anims[Player_GetSexByIndex(g_player->index)][Pick_GetAnim(g_player, g_pick)];
    frame = (u8 *)g_pickAnim->data->frames;
    number = g_pickAnim->timeToHit / MS_PER_FRAME;
    frame += number * g_pickAnim->data->frameSize;
    angle = Angle_Get(pPlyrHit->dirn.x, pPlyrHit->dirn.y);
    while (speed < fastest) {
        g_pickTimeScale = PLAYER_ANIM_RATE / speed;
        // BUG: Anim_GetJumpBase() counts from jumpStartFrame, and `number` from the start of the animation:
        // the height that it gives is that of jumpStartFrame frames later
        if (Hit_FindJumpReach(&g_pickPlace, &g_pickContact, &g_pickTrial.startHitTime,
                              &g_pickTrial.predictedHitTime,
                              player->jump * (((sAnimFrame *)frame)->rootPos.y
                                              - Anim_GetJumpBase(g_pickAnim, number)))) {
            score = Pick_Rate(angle);
            if (score > 0) {
                g_pickScore = score;
                // The player gets what was tried
                Vec3_Copy(&pPlyrHit->target, &g_pickTrial.target);
                pPlyrHit->startHitTime = g_pickTrial.startHitTime;
                pPlyrHit->predictedHitTime = g_pickTrial.predictedHitTime;
                Vec2_Copy(&pPlyrHit->dirn, &g_pickTrial.dirn);
                pPlyrHit->hitGroundTime = ball->landingTime;
                pPlyrHit->hitPos.x = g_pickContact.x;
                pPlyrHit->hitPos.y = g_pickPlace.y;
                pPlyrHit->hitPos.z = g_pickContact.z;
                Vec3_Copy(&pPlyrHit->dbgIdleStartPos, &pPlyrHit->target);
                pPlyrHit->dbgIdleStartPos.y = 0.0f;
                g_pickTime = g_pickTrialTime;
                g_pickBestTimeScale = g_pickTimeScale;
                return g_pickTimeScale;
            }
        }
        speed += 5.0f;
    }
    return g_pickBestTimeScale;
}

/* How exact his hit is, from 0 to 1: the farther he had to run to the ball, the less, and in proportion to
   `held`, how long he held the button (Hit_GetHeld()). Ai_GetRangeValue() adds to it. (invented name) */
f32 Pick_GetExactness(sPlayer *player, f32 held) {
    sVBPlyrHit *pPlyrHit = &gVBPlyrHit[player->index];
    sVec3 way;
    f32 exactness;

    Vec3_Subtract(&way, &pPlyrHit->run.to, &pPlyrHit->run.from);
    exactness = 1.1f - Vec3_GetLength(&way) * (2.0f / 3.0f);
    if (exactness < 0.3f) {
        exactness = 0.3f;
    }
    exactness = held * 1.2f * exactness;
    if (!Player_IsComputer(player)) {
        exactness += Ai_GetRangeValue(AI_SKILL_HELP);
    } else if (!Player_IsComputer(&g_players[player->index ^ PLAYER_PARTNER])) {
        exactness += Ai_GetRangeValue(AI_SKILL_HELP) * 0.5f;
    } else {
        exactness += Ai_GetRangeValue(AI_SKILL_EXACTNESS);
    }
    if (exactness < 0.0f) {
        exactness = 0.0f;
    }
    if (exactness > 1.0f) {
        exactness = 1.0f;
    }
    return exactness;
}

/* The longest time, in seconds, that a hit of g_player gives to the ball: less for the dives and the awkward
   digs. (invented name) */
f32 Pick_GetLongestHitTime(void) {
    if (Pick_IsDive(g_player->pick)) {
        return 1.2f;
    }
    if (Pick_IsOneArmReflex(g_player->pick)) {
        return 1.7f;
    }
    if (Pick_IsTom(g_player->pick)) {
        return 2.0f;
    }
    if (Pick_IsCroc(g_player->pick)) {
        return 1.8f;
    }
    if (Pick_IsChicken(g_player->pick)) {
        return 1.6f;
    }
    return 2.3f;
}

/* How far he can send the ball with this animation, in metres. (invented name) */
f32 Pick_GetLongestSend(const sPick *pick) {
    if (Pick_IsDive(pick)) {
        return 3.0f;
    }
    if (Pick_IsOneArmReflex(pick)) {
        return 3.5f;
    }
    return 5.5f;
}

/* Is he on the ground? FALSE in the frames of the jump of his animation (ANIM_EVENT_JUMP). The digs do not
   tell theirs, so one who jumps for a dig counts as on the ground. (invented name) */
static int Pick_IsOnGround(void) {
    sAnimEntry *entry = g_player->anim.layers[0].anim;

    if (entry->jumpEndFrame > entry->jumpStartFrame
        && g_player->anim.layers[0].state.frame >= entry->jumpStartFrame
        && g_player->anim.layers[0].state.frame <= entry->jumpEndFrame) {
        return FALSE;
    }
    return TRUE;
}

/* g_player goes on with `next`, mostly the sPick.next of what he picked. In the middle of a jump nothing
   happens, but for NEXT_BLOCK_REACT: there `reaction` (0, 1 or more) picks the animation, and the new
   jump goes on from as far as the old one was. (invented name) */
void Pick_PlayNext(int reaction, ePickNext next) {
    sAnimEntry *from;
    sAnimEntry *to;
    u32 playing;
    int anim;
    int frame;
    int first = 0;
    f32 speed;

    switch (next) {
    case NEXT_HARD_BALL_AT_HEAD:
        if (Pick_IsOnGround()) {
            VB_Plyr_AnimSet(g_player, NEXT_HARD_BALL_AT_HEAD, 0, 2, TRUE,
                            Player_GetReactionSpeed(g_player) * PLAYER_ANIM_RATE);
        }
        break;
    case NEXT_DIG_CUSHION:
        if (Pick_IsOnGround()) {
            VB_Plyr_AnimSet(g_player, g_player->pick->next, 10, 5, TRUE,
                            Player_GetReactionSpeed(g_player) * 42.0f);
        }
        break;
    case NEXT_HIT_REACT_HIGH:
        if (Pick_IsOnGround()) {
            if (Player_GetSex(g_player) == SEX_MAN) {
                VB_Plyr_AnimSet(g_player, g_player->pick->next, 0, 5, TRUE,
                                Player_GetReactionSpeed(g_player) * 51.0f);
            } else {
                VB_Plyr_AnimSet(g_player, g_player->pick->next, 2, 5, TRUE,
                                Player_GetReactionSpeed(g_player) * 45.0f);
            }
        }
        break;
    case NEXT_BLOCK_REACT:
        if (reaction == 0) {
            anim = ANIM_BLOCKSHAL_2H_BACKBAD;
            speed = Player_GetReactionSpeed(g_player) * 1.1f;
        } else if (reaction == 1) {
            anim = ANIM_BLOCKREACT;
            speed = Player_GetReactionSpeed(g_player) * 1.6f;
        } else {
            anim = ANIM_BLOCKBIGREACT;
            speed = Player_GetReactionSpeed(g_player) * 1.5f;
        }
        playing = VB_Anim_Get(&g_player->anim);
        frame = g_player->anim.layers[0].state.frame;
        from = &g_anims[Player_GetSex(g_player)][playing];
        to = &g_anims[Player_GetSex(g_player)][anim];
        if (from->jumpEndFrame != 0) {
            if (frame < from->jumpStartFrame) {
                first = to->jumpStartFrame;
            } else if (frame > from->jumpEndFrame) {
                first = to->jumpEndFrame;
            } else {
                first = (frame - from->jumpStartFrame) * (to->jumpEndFrame - to->jumpStartFrame)
                        / (from->jumpEndFrame - from->jumpStartFrame)
                        + to->jumpStartFrame;
            }
        }
        VB_Plyr_AnimSet(g_player, anim, first, 5, TRUE, speed * PLAYER_ANIM_RATE);
        break;
    }
}
