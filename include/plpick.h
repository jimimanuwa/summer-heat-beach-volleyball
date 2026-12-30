// plpick.h -- how a player picks the animation that he hits the ball with (names are invented unless noted)

#ifndef PLPICK_H
#define PLPICK_H

#include "animlist.h"
#include "common.h"

struct sPlayer;

// What an animation goes on with: numbers of animations (anims.eab), but for NEXT_BLOCK_REACT
typedef enum {
    NEXT_NONE,
    NEXT_DIG_CUSHION = ANIM_DIGREACT,           // "DigUnderCushCentre", after the digs
    NEXT_HIT_REACT_HIGH = ANIM_VOLLEYREACT,     // "HitReactHigh", after the sets and the overhead digs
    NEXT_BLOCK_REACT = ANIM_BLOCKREACT,         // after the blocks: one of three, see Pick_PlayNext()
    NEXT_HARD_BALL_AT_HEAD = ANIM_OTHERREACT    // "ReactToHardBallAtHead"
} ePickNext;

// An animation that a player may pick, and when. A list of them ends with PICK_END
typedef struct sPick {
    u32  index;                                 // of the animation: see Pick_GetAnim()
    ePickNext next;                             // what follows it: NEXT_..., for Pick_PlayNext()
    void (*adjust)(int *score);                 // NULL, or what changes its score
    int  (*isLeftOut)(void);                    // NULL, or whether it cannot be picked now
    s16  incomingDirRange;                      // two angles, and how far from each one may be
                                                // (prototype name)
    u16  incomingDirOffset;                     // (prototype name)
    s16  outgoingDirRange;                      // (prototype name)
    u16  outgoingDirOffset;                     // (prototype name)
    u16  clockwiseIK;                           // a range of angles (prototype name)
    u16  anticlockwiseIK;                       // (prototype name)
    u32  maxIKTime;                             // a time (prototype name)
    f32  fTopHeight;                            // (prototype name)
    f32  fHeightPowerMultiplier;                // (prototype name)
    f32  fLegKickRatio;                         // (prototype name)
} sPick;

// The best one that he tried, and the one that he is trying
extern int g_pickTime;                          // the time to the best one
extern int g_pickScore;                         // its score: below 0 if he will be late
extern f32 g_pickTimeScale;                     // of the one that is tried: its times are multiplied by it
extern f32 g_pickBestTimeScale;                 // and of the best one
extern f32 g_pickMargin;                        // a margin, in metres
extern struct sAnimEntry *g_pickAnim;           // the one that is tried

// Picks the animation for an action, and for a hit also when and where. NULL if none will do
sPick *Pick_Choose(struct sPlayer *player, u8 action);
f32 Pick_FindJump(sPick *pick, struct sPlayer *player, f32 power);          // how high he jumps
f32 Pick_FindSpeed(sPick *pick, struct sPlayer *player, f32 slowest);       // how fast it goes

int Pick_GetAnim(struct sPlayer *player, const sPick *pick);        // the animation, for his hand
int Pick_IsSpike(const sPick *pick);                                // is it one of these kinds?
int Pick_IsPoke(const sPick *pick);
int Pick_IsDive(const sPick *pick);
int Pick_IsOneArmReflex(const sPick *pick);
f32  Pick_GetExactness(struct sPlayer *player, f32 held);            // how exact his hit is, from 0 to 1
f32  Pick_GetLongestSend(const sPick *pick);    // how far he can send the ball, in metres
f32  Pick_GetLongestHitTime(void);              // the longest time that a hit of g_player gives to the ball
void Pick_PlayNext(int reaction, ePickNext next);       // goes on with the animation that follows
int  Pick_IsNotCrouched(struct sPlayer *player);   // FALSE if what he picked is crouched or on his knees

#endif
