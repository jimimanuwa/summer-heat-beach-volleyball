// marks.h -- what is drawn on the sand and over the players during the game: where the ball comes down, where
// an attack may go to, how strong a player is
//
// Names are invented unless noted, but for the words that the files of the textures give.

#ifndef MARKS_H
#define MARKS_H

#include "common.h"
#include "prim.h"
#include "vec.h"

#define NUM_MARK_PLAYERS        4
#define MAX_MARK_BALLS          4               // that each player of Beach Bowls has

// sMarks.flags
#define MARKS_SERVE             0x00000001      // each of these shows something
#define MARKS_HEAD              0x00000002      // the number over the head of player 0, and so on
#define MARKS_ALL_HEADS         (15 * MARKS_HEAD)
#define MARKS_FLAG_20           0x00000020      // the serve shows it, but no function reads it
#define MARKS_VECTOR            0x00000040      // of player 0, and so on
#define MARKS_ALL_VECTORS       (15 * MARKS_VECTOR)
#define MARKS_SPIKE_HELPER      0x00000400      // the prototype's word. Nothing shows it
#define MARKS_ARROWS            0x00000800      // `arrows`
#define MARKS_AIM               0x00001000      // of player 0, and so on
#define MARKS_ALL_AIMS          (15 * MARKS_AIM)
#define MARKS_BALL_OFF          0x00010000      // where the ball is, when it is not on the screen
#define MARKS_STRENGTH          0x00100000      // of player 0, and so on
#define MARKS_ALL_STRENGTHS     (15 * MARKS_STRENGTH)
#define MARKS_PLAYERS_OFF       0x01000000
#define MARKS_THROW             0x02000000      // of Beach Bowls
#define MARKS_JACK              0x04000000
#define MARKS_BOWLS             0x08000000
#define MARKS_TARGET            0x10000000      // of a tutorial

// A square on the sand
typedef struct {
    sVec3     position;
    u32       startTime;
    sPrimQuad quad;
    f32       radius;                           // half of its side
} sFloorMark;

// sMarkArrow.flags (invented names)
#define ARROW_ENABLED           0x01
#define ARROW_BLINKS            0x02            // somebody can attack the ball: PLAYER_CAN_ATTACK
#define ARROW_AIMED             0x04            // from who serves or attacks to where he aims, and `power` is
                                                // its green. The others: from the ball to where it lands
#define ARROW_HIDDEN            0x08            // the team that touched the ball last has no touch left

// An arrow along the sand, for the ball of each half of the screen
typedef struct {
    u8        borderColor[3];                   // red, green, blue, from 0 to 255
    u8        tailColor[3];
    u8        flags;                            // ARROW_...
    u8        unk7;
    sVec3     from;                             // it goes from here
    sVec3     to;                               // to here
    u8        alpha;                            // its alpha
    s8        alphaStep;                        // added to it in each frame
    s16       power;                            // its green: 220 less the power of a hit (prototype name)
    sPrimQuad borderHead;
    sPrimQuad borderTail;
    sPrimQuad solidHead;
    sPrimQuad solidTail;
} sMarkArrow;

typedef struct {
    u32        flags;                           // MARKS_...
    sFloorMark serve;                           // the place that the server aims at
    sFloorMark spikeHelper;                     // the prototype's spikeHelper... members
    u8         isOnScreen[NUM_MARK_PLAYERS];    // the heads
    sVec3      headScreen[NUM_MARK_PLAYERS];    // the places over the heads
    u16        headTxtId[NUM_MARK_PLAYERS][8];  // (prototype name)
    sPrimQuad  headQuads[NUM_MARK_PLAYERS];
    u32        headTxtShiftX[NUM_MARK_PLAYERS]; // (prototype name)
    u32        headHalfWidth;
    u32        headWidth;
    u32        headHeight;
    u8         isComputer[NUM_MARK_PLAYERS];    // that the textures of `headQuads` were loaded for
    u32        headColour[NUM_MARK_PLAYERS];    // (prototype name)
    u8         headAlpha;
    s8         headAlphaStep;
    u8         unk342[2];
    // A vector for each player, to the place that the serve aims at
    sVec3      vectorFrom[NUM_MARK_PLAYERS];
    sVec3      vectorTo[NUM_MARK_PLAYERS];      // the same for all: Marks_SetVectorsTo()
    sVec3      vectorStart[NUM_MARK_PLAYERS];   // past a gap from `vectorFrom`
    sVec3      vector[NUM_MARK_PLAYERS];        // from there, as long as it is drawn
    u32        vectorColor[NUM_MARK_PLAYERS];
    sMarkArrow arrows[2];
    // Where each player can send an attack to, and how far it is
    sVec3      aimFrom[NUM_MARK_PLAYERS];       // where the ball will be
    sVec3      aimWay[NUM_MARK_PLAYERS];        // from there to the middle
    u16        aimAngle[NUM_MARK_PLAYERS];      // of Marks_SetAttackAreaAngle
    u8         aimAlpha[NUM_MARK_PLAYERS];      // of the bracket; 0 hides it
    s8         aimAlphaStep[NUM_MARK_PLAYERS];  // added to it in each frame
    u8         spikeConeXLock[NUM_MARK_PLAYERS];        // (prototype name)
    u8         spikeConeYLock[NUM_MARK_PLAYERS];        // (prototype name)
    u8         spikeConeColR[NUM_MARK_PLAYERS]; // (prototype name)
    u8         spikeConeColG[NUM_MARK_PLAYERS]; // (prototype name)
    u8         spikeConeColB[NUM_MARK_PLAYERS]; // (prototype name)
    s16        aimGreen[NUM_MARK_PLAYERS];      // the green of the bracket
    f32        spikeConeLength[NUM_MARK_PLAYERS];       // (prototype name)
    f32        spikeConeNearWidth[NUM_MARK_PLAYERS];    // (prototype name)
    f32        spikeConeFarWidth[NUM_MARK_PLAYERS];     // (prototype name)
    sVec2      aimPlace[NUM_MARK_PLAYERS];      // the place that he aims at
    u32        aimStartTime[NUM_MARK_PLAYERS];  // g_game.time when he began to aim
    // The bracket around it: the middle, and the two corners
    sPrimQuad  middleSolid[2][NUM_MARK_PLAYERS];
    sPrimQuad  middleBorder[2][NUM_MARK_PLAYERS];
    sPrimQuad  topSolid[2][NUM_MARK_PLAYERS];
    sPrimQuad  topBorder[2][NUM_MARK_PLAYERS];
    sPrimQuad  bottomSolid[2][NUM_MARK_PLAYERS];
    sPrimQuad  bottomBorder[2][NUM_MARK_PLAYERS];
    // Around the feet of each player: how strong his next hit is
    sPrimQuad  ring[NUM_MARK_PLAYERS];          // "target_ring_tr.tex"
    sPrimQuad  disk[NUM_MARK_PLAYERS];          // "target_disk_tr.tex"
    sPrimQuad  maxSolid[NUM_MARK_PLAYERS];      // "max_text_solid_tr.tex"
    sPrimQuad  maxBorder[NUM_MARK_PLAYERS];     // "max_text_border_tr.tex"
    u8         ringAlpha[NUM_MARK_PLAYERS];     // 0 to 127: of `ring`, `disk` and the two of `max`
    f32        strength[NUM_MARK_PLAYERS];
    f32        oldStrength[NUM_MARK_PLAYERS];   // before the hit; nothing reads it
    f32        maxStrength[NUM_MARK_PLAYERS];
    sPrimQuad  ballOffQuad;
    sPrimQuad  playerOffQuads[NUM_MARK_PLAYERS][2];     // an arrow, and the number
    // The way of a throw of Beach Bowls
    sVec3      throwEnd;                        // the three corners of the head of the arrow
    sVec3      throwNeck;
    sVec3      throwStart;
    sVec3      throwSide;                       // level, and at a right angle to the way
    sVec3      throwDown;                       // from the top of the arrow to its first layer, and so on
    sPrimQuad  throwQuads[4];               // the head and the tail of the border, then those of the inside
    sPrimQuad  bowlQuads[NUM_MARK_PLAYERS * MAX_MARK_BALLS];
    u8         bowlers[5];                      // the players that want to see their bowls
    u8         numBowlers;
    sPrimQuad  jackQuad;
    sPrimQuad  targetQuad;
    sVec2      target;
    f32        targetLength;
    f32        targetWidth;
} sMarks;

extern sMarks g_marks;

void Marks_Init(void);                          // loads the textures
void Marks_InitTarget(void);                    // and the one of `targetQuad`
void Marks_Draw(void);                          // draws what g_marks.flags shows
void Marks_DrawHeads(void);                     // draws the numbers over the heads
void Marks_SetServeColor(u8 alpha, u8 red, u8 green, u8 blue);  // the colour of `serve`
void Marks_SetVectorColor(u8 index, u8 alpha, u8 red, u8 green, u8 blue);
void VB_Markers_SetColour_SpikeHelper(u8 alpha, u8 red, u8 green, u8 blue);
void Marks_SetStrength(u8 player, f32 strength, f32 maxStrength, f32 oldStrength);
void Marks_ShowVector(u8 player, int isShown);  // MARKS_VECTOR
void Marks_UpdateAlphas(void);                  // the alphas of the arrows and of the rings go on
void Marks_SetHeadAlpha(u8 alpha, s8 step);     // of the numbers over the heads
void Marks_Show(u32 flags);                     // sets flags of g_marks
void Marks_Hide(u32 flags);                     // clears them
int  Marks_IsShown(u32 flags);                  // is one of them set?
void Marks_SetAttackArea(int player, const sVec2 *from, const sVec2 *way, f32 length, f32 nearWidth,
                         f32 farWidth);
void Marks_SetAim(int player, const sVec2 *place);
void Marks_SetVectorsTo(f32 x, f32 z);
void Marks_SetArrowFrom(u8 index, f32 x, f32 z);        // these two place one of sMarks.arrows
void Marks_SetArrowTo(u8 index, f32 x, f32 z);
void Marks_ColorArrow(u8 index, int isAttackable);     // green or blue, or else red
void Marks_PlaceServe(f32 x, f32 z, u8 serveSide, f32 radius);   // places `serve`
void Marks_SetHead(u8 player, const sVec3 *head);
// Shows the way of a throw of Beach Bowls
void Marks_SetThrow(const sVec3 *from, const sVec3 *velocity, const sVec3 *to, f32 power);
void Marks_PlaceJack(f32 x, f32 y, f32 z);      // places `jackQuad`
void Marks_SetBowlers(u8 *players, u8 count);   // whose bowls are marked
void Marks_EnableArrows(void);                  // these two are for ARROW_ENABLED, of both
void Marks_DisableArrows(void);

// Never called
void Marks_DrawServe(void);
void VB_Markers_Render_ShotsAvailable(u32 player);
void Marks_DrawVectors(void);
void Marks_DrawBallOff(void);
void Marks_SetVectorFrom(u8 player, const sVec3 *position);
void Marks_SetAttackAreaAngle(int player, const sVec2 *from, const sVec2 *way, u16 angle, f32 length);
void Marks_SetTargetSize(f32 width, f32 length);
void Marks_SetTarget(const sVec2 *place);
void Marks_SetTargetColor(u8 alpha, u8 red, u8 green, u8 blue);
void VB_Markers_SetSpikeHelper(f32 x, f32 z, f32 radius);

static inline void Marks_EnableArrow(u8 index) {
    g_marks.arrows[index].flags |= ARROW_ENABLED;
}

static inline void Marks_DisableArrow(u8 index) {
    g_marks.arrows[index].flags &= ~ARROW_ENABLED;
}

static inline int Marks_IsArrowEnabled(u8 index) {
    return (g_marks.arrows[index].flags & ARROW_ENABLED) != 0;
}

static inline void Marks_SetRingAlpha(int player, u8 alpha) {
    g_marks.ringAlpha[player] = alpha;
}

static inline void Marks_SetArrowAlpha(u8 index, u8 alpha) {
    g_marks.arrows[index].alpha = alpha;
}

static inline void Marks_SetArrowFade(u8 index, s8 change) {
    g_marks.arrows[index].alphaStep = change;
}

static inline void Marks_SetAimAlpha(u8 player, u8 alpha) {
    g_marks.aimAlpha[player] = alpha;
}

static inline void Marks_SetAimFade(u8 player, s8 change) {
    g_marks.aimAlphaStep[player] = change;
}

#endif
