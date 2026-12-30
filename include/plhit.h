// plhit.h -- how a player goes for the ball and hits it (every name is invented)
//
// plstate.h has the ones that the state machines of the players call.

#ifndef PLHIT_H
#define PLHIT_H

#include "common.h"
#include "game.h"
#include "player.h"
#include "vec.h"

// Hit_GetArea(): a piece of the court. Where the ball is also counts
enum {
    AREA_PARTNER,                               // by one of the places of the partner
    AREA_RETURN,                                // this and the next two: on the other side
    AREA_ATTACK,
    AREA_FEINT,                                 // close to the net
    AREA_OWN_BACK,                              // 4 to 8: where a block sends the ball to
    AREA_OTHER_BACK,
    AREA_OTHER_OUT,                             // past the end of the court. Nothing asks for it
    AREA_OTHER_FRONT,                           // by the net
    AREA_OWN_FRONT,
    AREA_POSITIONAL,                            // on the other side too
    AREA_OF_CHOICE = 100                        // added to one of these: see Hit_GetArea()
};

int  Block_HitBall(int time);                   // sBall.onHit: he blocks the ball (plblock.c)
// The part of the court where the ball of an action may go to: see Hit_GetAreaKind(), which gives `kind`
void Hit_GetArea(int player, u32 kind, f32 weight, u32 choice, f32 *minX, f32 *maxX, f32 *minZ,
                 f32 *maxZ);
u32  Hit_GetAreaKind(u8 action);
void Hit_AddStrength(int isHit);                // adds to the strength of the ball, and shows it
f32  Hit_GetHeld(int isHit);                    // how long g_player held the button, from 0 to 1
void Hit_FindAnimContact(int sex, sAnimEntry *entry); // works out sAnimEntry.jumpStartPos to timeToHit
// Where and when he can hit the ball with the animation of g_pickAnim: FALSE if he cannot. The second is for
// a jump
int  Hit_FindReach(sVec3 *place, sVec3 *contact, u32 *time, u32 *hitTime);
int  Hit_FindJumpReach(sVec3 *place, sVec3 *contact, u32 *time, u32 *hitTime, f32 height);
// Where he has to be, for the ball to be at `contact` when it is at `place` from him
void Hit_GetPlaceForContact(const sVec2 *facing, const sVec3 *place, const sVec3 *contact, sVec3 *position);
void Hit_GetPlaceForRoot(sPlayerAnim *anim, sVec3 *out, u32 time, const sVec3 *target); // never called
void Hit_SlowBall(sBall *ball);                 // slows a ball that is too hard for the way he hits it
void Hit_SetAttackable(sBall *ball, int isAttackable);      // after a touch
void Hit_CountPickUp(void);                     // he gets to an attack of the other team
int  Hit_HitUnexpected(int time);               // sBall.onHit: he did not expect the ball
void Hit_PassToPartner(void);                   // a pass to his partner
void Hit_SendHigh(int isFree);                  // sends the ball high, over the net or not
void Hit_MarkLanding(int index);                // never called
void Hit_ClearOtherTeam(void);                  // the other team has nobody who goes for the ball

#endif
