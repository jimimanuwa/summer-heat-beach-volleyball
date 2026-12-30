// plstate.h -- the states of the players, and the handlers and conditions that their machines share
//
// A handler or a condition works on g_player. The handlers are in ai.c, aicover.c, aihit.c and aiserve.c
// (Ai_...), player.c (Player_...), plhit.c (Hit_...), plblock.c (Block_...), plserve.c (Serve_... and
// Throw_...) and plattack.c (Attack_...).

#ifndef PLSTATE_H
#define PLSTATE_H

#include "common.h"

// One numbering for every player machine: match 0-54, sub games 1 to 7 from 55 to 163, sub game 9 164-174,
// sub game 11 229-240. Nothing uses 175-228, and the table of sub games has no number 8.
//
// The names are invented, from the handlers and the transitions of each state. A state of a sub game that
// does the work of one of the match has the same words, after the name of the game: PSTATE_TUT_SET_FIRST_GO.
// The prototype has these states too, in the same order, all but PSTATE_FACE_UMPIRE. The words MISSED, IDLE,
// COMPLETE and IDLE_WITH_BALL are its own, and so are those of the Beach Bowls but RELEASE. Nothing enters a
// state called MISSED. NONE is the last state of each machine, the one that its players begin in.
typedef enum {
    PSTATE_SERVE_CHOOSE,            // the server chooses his serve
    PSTATE_SERVE_GAUGE,             // the gauge of the serve
    PSTATE_SERVE_SECOND_GAUGE,      // its second gauge
    PSTATE_SERVE_TOSS,              // he throws the ball up
    PSTATE_SERVE_HIT,               // and hits it
    PSTATE_PARTNER_SERVES,          // the partner of the server
    PSTATE_NET_THEIR_FIRST,         // at the net, before the first touch of the other side
    PSTATE_BACK_THEIR_FIRST,        // away from it
    PSTATE_BLOCK_THEIR_FIRST,       // a block
    PSTATE_NET_THEIR_SECOND,        // the same, before their second touch
    PSTATE_BACK_THEIR_SECOND,
    PSTATE_BLOCK_THEIR_SECOND,
    PSTATE_NET_THEIR_THIRD,         // and before their third
    PSTATE_BACK_THEIR_THIRD,
    PSTATE_BLOCK_THEIR_THIRD,
    PSTATE_RECEIVE_SERVE,           // the side that receives the serve
    PSTATE_FIRST_MINE,              // the first touch of his side: the team chose him
    PSTATE_FIRST_PARTNERS,          // it chose his partner
    PSTATE_FIRST_OPEN,              // the ball comes over, and nobody was chosen
    PSTATE_FIRST_GO,                // he goes for the ball
    PSTATE_FIRST_SWING,             // he swings
    PSTATE_FIRST_HIT,               // he hits it
    PSTATE_FIRST_AFTER,             // after the hit
    PSTATE_FIRST_MISSED,            // empty, and no transition leads here
    PSTATE_SECOND_MINE,             // the same for the second touch
    PSTATE_SECOND_PARTNERS,
    PSTATE_SECOND_OPEN,
    PSTATE_SECOND_GO,
    PSTATE_SECOND_SWING,
    PSTATE_SECOND_HIT,
    PSTATE_SECOND_AFTER,
    PSTATE_SECOND_MISSED,           // empty, and no transition leads here
    PSTATE_THIRD_MINE,              // the same for the third touch, that goes over the net
    PSTATE_THIRD_PARTNERS,
    PSTATE_THIRD_GO,
    PSTATE_THIRD_SWING,
    PSTATE_THIRD_HIT,
    PSTATE_THIRD_AFTER,
    PSTATE_THIRD_MISSED,            // no transition leads here
    PSTATE_ATTACK_GO,               // an attack, from any touch: he aims it
    PSTATE_ATTACK_SWING,
    PSTATE_ATTACK_HIT,
    PSTATE_ATTACK_AFTER,
    PSTATE_FOURTH_MINE,             // a fourth touch, that loses the point
    PSTATE_FOURTH_PARTNERS,         // as the other ...PARTNERS; no transition leads here
    PSTATE_FOURTH_GO,
    PSTATE_FOURTH_SWING,
    PSTATE_FOURTH_HIT,
    PSTATE_FOURTH_AFTER,
    PSTATE_COVER,                   // he covers the attack of his partner
    PSTATE_GIVE_UP,                 // he cannot reach the ball
    PSTATE_POINT_OVER,              // the ball is dead: he reacts to the point
    PSTATE_STAND,                   // after the reaction; also where Match_ResetPlayer puts him
    PSTATE_FACE_UMPIRE,             // after PSTATE_POINT_OVER, when g_match.bUseUmpire is set
    PSTATE_MATCH_NONE,              // empty: the first state of a player, and where PlMatch_Reset starts

    // The tutorial on the serve
    PSTATE_TUT_SERVE_CHOOSE,
    PSTATE_TUT_SERVE_TOSS,
    PSTATE_TUT_SERVE_HIT,
    PSTATE_TUT_SERVE_IDLE,          // he has served, and the ball is in play
    PSTATE_TUT_SERVE_COMPLETE,      // the ball is dead
    PSTATE_TUT_SERVE_IDLE_WITH_BALL, // he holds the ball, and no transition leads out
    PSTATE_TUT_SERVE_NONE,

    // The tutorial on movement, where he only runs. NET and BACK are as in the match: near the net, and away
    // from it. Of the rest, players only come to NONE: nothing enters IDLE_WITH_BALL, and only
    // VB_SMGT2Entry_PreMoveServe(), which nothing uses, puts them in SERVE_CHOOSE and PARTNER_SERVES.
    PSTATE_TUT_MOVE_NET,
    PSTATE_TUT_MOVE_BACK,
    PSTATE_TUT_MOVE_SERVE_CHOOSE,
    PSTATE_TUT_MOVE_SERVE_TOSS,
    PSTATE_TUT_MOVE_SERVE_HIT,
    PSTATE_TUT_MOVE_SERVE_IDLE,     // as in the tutorial on the serve
    PSTATE_TUT_MOVE_SERVE_COMPLETE,
    PSTATE_TUT_MOVE_PARTNER_SERVES,
    PSTATE_TUT_MOVE_IDLE_WITH_BALL,
    PSTATE_TUT_MOVE_NONE,

    // The tutorial on passing. Whoever takes the second touch of the team goes through SECOND_..., and
    // whoever takes any other goes through FIRST_...; the one who waits is in FIRST_PARTNERS for the first
    // touch, and in SECOND_PARTNERS for the later ones. Touch number sTutPass.touchesAsked is an attack: his
    // (ATTACK_MINE), or his partner's (ATTACK_PARTNERS). NONE stops what the player was doing: he starts in
    // it, and comes back to it after the attack, or when the first touch goes wrong.
    PSTATE_TUT_PASS_FIRST_MINE, PSTATE_TUT_PASS_FIRST_PARTNERS, PSTATE_TUT_PASS_FIRST_GO,
    PSTATE_TUT_PASS_FIRST_SWING, PSTATE_TUT_PASS_FIRST_HIT, PSTATE_TUT_PASS_FIRST_AFTER,
    PSTATE_TUT_PASS_FIRST_MISSED,
    PSTATE_TUT_PASS_SECOND_MINE, PSTATE_TUT_PASS_SECOND_PARTNERS, PSTATE_TUT_PASS_SECOND_GO,
    PSTATE_TUT_PASS_SECOND_SWING, PSTATE_TUT_PASS_SECOND_HIT, PSTATE_TUT_PASS_SECOND_AFTER,
    PSTATE_TUT_PASS_SECOND_MISSED,
    PSTATE_TUT_PASS_ATTACK_MINE, PSTATE_TUT_PASS_ATTACK_PARTNERS, PSTATE_TUT_PASS_ATTACK_GO,
    PSTATE_TUT_PASS_ATTACK_SWING, PSTATE_TUT_PASS_ATTACK_HIT, PSTATE_TUT_PASS_ATTACK_AFTER,
    PSTATE_TUT_PASS_ATTACK_MISSED,
    PSTATE_TUT_PASS_NONE,

    // The tutorial on setting: the states of the one on passing, with sets for its passes. For when the
    // attack comes, see PlTutSet_AreSetsDone().
    PSTATE_TUT_SET_FIRST_MINE, PSTATE_TUT_SET_FIRST_PARTNERS, PSTATE_TUT_SET_FIRST_GO,
    PSTATE_TUT_SET_FIRST_SWING, PSTATE_TUT_SET_FIRST_HIT, PSTATE_TUT_SET_FIRST_AFTER,
    PSTATE_TUT_SET_FIRST_MISSED,
    PSTATE_TUT_SET_SECOND_MINE, PSTATE_TUT_SET_SECOND_PARTNERS, PSTATE_TUT_SET_SECOND_GO,
    PSTATE_TUT_SET_SECOND_SWING, PSTATE_TUT_SET_SECOND_HIT, PSTATE_TUT_SET_SECOND_AFTER,
    PSTATE_TUT_SET_SECOND_MISSED,
    PSTATE_TUT_SET_ATTACK_MINE, PSTATE_TUT_SET_ATTACK_PARTNERS, PSTATE_TUT_SET_ATTACK_GO,
    PSTATE_TUT_SET_ATTACK_SWING, PSTATE_TUT_SET_ATTACK_HIT, PSTATE_TUT_SET_ATTACK_AFTER,
    PSTATE_TUT_SET_ATTACK_MISSED,
    PSTATE_TUT_SET_NONE,

    // The tutorial on the attack: the third touch and the attack of the match. Nothing enters THIRD_PARTNERS.
    PSTATE_TUT_ATTACK_THIRD_MINE, PSTATE_TUT_ATTACK_THIRD_PARTNERS, PSTATE_TUT_ATTACK_THIRD_GO,
    PSTATE_TUT_ATTACK_THIRD_SWING, PSTATE_TUT_ATTACK_THIRD_HIT, PSTATE_TUT_ATTACK_THIRD_AFTER,
    PSTATE_TUT_ATTACK_THIRD_MISSED,
    PSTATE_TUT_ATTACK_ATTACK_GO, PSTATE_TUT_ATTACK_ATTACK_SWING, PSTATE_TUT_ATTACK_ATTACK_HIT,
    PSTATE_TUT_ATTACK_ATTACK_AFTER,
    PSTATE_TUT_ATTACK_NONE,

    // The tutorial on blocking. NET, BACK and BLOCK are the ..._THEIR_FIRST of the match, but no transition
    // waits for a touch of the other side. Nothing enters FIRST_... or SECOND_..., the touches of his side.
    PSTATE_TUT_BLOCK_NET, PSTATE_TUT_BLOCK_BACK, PSTATE_TUT_BLOCK_BLOCK,
    PSTATE_TUT_BLOCK_FIRST_MINE, PSTATE_TUT_BLOCK_FIRST_PARTNERS, PSTATE_TUT_BLOCK_FIRST_GO,
    PSTATE_TUT_BLOCK_FIRST_SWING, PSTATE_TUT_BLOCK_FIRST_HIT, PSTATE_TUT_BLOCK_FIRST_AFTER,
    PSTATE_TUT_BLOCK_FIRST_MISSED,
    PSTATE_TUT_BLOCK_SECOND_MINE, PSTATE_TUT_BLOCK_SECOND_PARTNERS, PSTATE_TUT_BLOCK_SECOND_GO,
    PSTATE_TUT_BLOCK_SECOND_SWING, PSTATE_TUT_BLOCK_SECOND_HIT, PSTATE_TUT_BLOCK_SECOND_AFTER,
    PSTATE_TUT_BLOCK_SECOND_MISSED,
    PSTATE_TUT_BLOCK_NONE,

    // The tutorial on the super spike: the states of the one on blocking, but from NET he does not go to
    // BACK. Nothing enters FIRST_... or SECOND_... here either.
    PSTATE_TUT_SPIKE_NET, PSTATE_TUT_SPIKE_BACK, PSTATE_TUT_SPIKE_BLOCK,
    PSTATE_TUT_SPIKE_FIRST_MINE, PSTATE_TUT_SPIKE_FIRST_PARTNERS, PSTATE_TUT_SPIKE_FIRST_GO,
    PSTATE_TUT_SPIKE_FIRST_SWING, PSTATE_TUT_SPIKE_FIRST_HIT, PSTATE_TUT_SPIKE_FIRST_AFTER,
    PSTATE_TUT_SPIKE_FIRST_MISSED,
    PSTATE_TUT_SPIKE_SECOND_MINE, PSTATE_TUT_SPIKE_SECOND_PARTNERS, PSTATE_TUT_SPIKE_SECOND_GO,
    PSTATE_TUT_SPIKE_SECOND_SWING, PSTATE_TUT_SPIKE_SECOND_HIT, PSTATE_TUT_SPIKE_SECOND_AFTER,
    PSTATE_TUT_SPIKE_SECOND_MISSED,
    PSTATE_TUT_SPIKE_NONE,

    // The Beach Bowls. The first button ends each choice: in PRIM_DOWN he holds it, and when he lets go the
    // next choice begins, or the throw.
    PSTATE_BOWLS_POS,               // the place that he throws from
    PSTATE_BOWLS_POS_PRIM_DOWN,
    PSTATE_BOWLS_AIM,               // the direction
    PSTATE_BOWLS_AIM_PRIM_DOWN,
    PSTATE_BOWLS_POWER,             // the power, and the pitch with the stick
    PSTATE_BOWLS_POWER_PRIM_DOWN,
    PSTATE_BOWLS_RELEASE,           // he throws the ball
    PSTATE_BOWLS_IDLE,              // the ball has left his hand
    PSTATE_BOWLS_COMPLETE,          // the ball is dead
    PSTATE_BOWLS_IDLE_WITH_BALL,    // he stands as with the ball, until his throw begins
    PSTATE_BOWLS_NONE,

    // No machine has these. The second minigame of the prototype (PLAY_MINI2_SM_STATE_..., with the names of
    // its match) has as many states.
    PSTATE_175, PSTATE_176, PSTATE_177, PSTATE_178, PSTATE_179, PSTATE_180, PSTATE_181, PSTATE_182,
    PSTATE_183, PSTATE_184, PSTATE_185, PSTATE_186, PSTATE_187, PSTATE_188, PSTATE_189, PSTATE_190,
    PSTATE_191, PSTATE_192, PSTATE_193, PSTATE_194, PSTATE_195, PSTATE_196, PSTATE_197, PSTATE_198,
    PSTATE_199, PSTATE_200, PSTATE_201, PSTATE_202, PSTATE_203, PSTATE_204, PSTATE_205, PSTATE_206,
    PSTATE_207, PSTATE_208, PSTATE_209, PSTATE_210, PSTATE_211, PSTATE_212, PSTATE_213, PSTATE_214,
    PSTATE_215, PSTATE_216, PSTATE_217, PSTATE_218, PSTATE_219, PSTATE_220, PSTATE_221, PSTATE_222,
    PSTATE_223, PSTATE_224, PSTATE_225, PSTATE_226, PSTATE_227, PSTATE_228,

    // Nerd Smash: the third touch and the attack of the match. Nothing enters THIRD_PARTNERS.
    PSTATE_NERD_SMASH_THIRD_MINE, PSTATE_NERD_SMASH_THIRD_PARTNERS, PSTATE_NERD_SMASH_THIRD_GO,
    PSTATE_NERD_SMASH_THIRD_SWING, PSTATE_NERD_SMASH_THIRD_HIT, PSTATE_NERD_SMASH_THIRD_AFTER,
    PSTATE_NERD_SMASH_THIRD_MISSED,
    PSTATE_NERD_SMASH_ATTACK_GO, PSTATE_NERD_SMASH_ATTACK_SWING, PSTATE_NERD_SMASH_ATTACK_HIT,
    PSTATE_NERD_SMASH_ATTACK_AFTER,
    PSTATE_NERD_SMASH_NONE
} ePlayerState;

// Handlers
void Ai_StandStill(void);
void Ai_StartWaiting(void);
void Ai_CoverFreeSide(void);
void Ai_Cover(void);
void Ai_WaitForBall(void);
void Ai_WaitForSecondTouch(void);
void Ai_WaitForThirdTouch(void);
void Ai_WaitAtNet(void);
void Ai_WaitToBlockSecondTouch(void);
void Ai_WaitToBlockThirdTouch(void);
void Ai_UpdateFirstTouch(void);
void Ai_UpdateSecondTouch(void);
void Ai_TakeFirstTouch(void);
void Ai_TakeSecondTouch(void);
void Ai_TakeThirdTouch(void);
void Ai_FollowUp(void);
void Ai_RunToAskedPlace(void);
void Ai_ChooseAskedPlace(void);
void Ai_AskAgain(void);
void Ai_HoldShot(void);
void Ai_ClearShot(void);
void Ai_ChooseAim(void);
void Ai_AimAttack(void);
void Ai_ChooseServe(void);
void Ai_GoToServe(void);
void Ai_HoldServe(void);
void Ai_StartPartnerServe(void);
void Ai_WaitPartnerServe(void);
void Ai_GoToThrow(void);
void Ai_ChooseThrowYaw(void);
void Ai_ChooseThrowPitch(void);
void Ai_SteerBowl(void);
void Ai_ReleaseControls(void);
void Player_UpdateTeams(void);
void Player_ChangeStance(void);
void Player_RestartStance(void);
void Block_PlayAnim(void);
void Block_ClearInput(void);
void Block_NoteNetTime(void);
void Block_ClearAction(void);
void Hit_UpdateButton(void);
void VB_PlyrHit_ShowSafePosition(void);
void Hit_GoForFirstTouch(void);
void Hit_GoForSecondTouch(void);
void Hit_GoForReturn(void);
void Hit_Wait(void);
void Hit_GiveUp(void);
void Hit_StartSwing(void);
void Hit_Stop(void);
void Serve_EnterChoose(void);
void Serve_UpdateChoose(void);
void Serve_ExitChoose(void);
void Serve_EnterGauge(void);
void Serve_UpdateGauge(void);
void Serve_UpdateSecondGauge(void);
void Serve_UpdateSwing(void);
void Serve_ExitToss(void);
void Serve_ExitHit(void);
void Serve_EnterToss(void);
void Throw_EnterRelease(void);
void Throw_ExitRelease(void);
void Throw_UpdateAim(void);
void Attack_EnterGo(void);
void Attack_EnterSwing(void);
void Attack_UpdateAim(void);
void Attack_ExitHit(void);
void Attack_UpdateGo(void);

// Conditions

// plcond.c
void PlCond_SetName(const char *name);
void VBStateMachHistoryAdd(u8 state, u8 player);
void VBStateMachHistoryStateDisplay(void);
void VBStateMachHistoryDisplayPlyrState(void);
void VB_SMP_SetDisableAnalog(void);
void VB_SMP_TestDisableAnalog(void);
int PlCond_Never(void);
int PlCond_Always(void);
int PlCond_IsServeChosen(void);
int VB_SMPTransTest_StartPowerBar(void);
int VB_SMPTransTest_EndPowerBar(void);
int PlCond_IsTossed(void);
int PlCond_TouchedLast(void);
int PlCond_HasChosenHit(void);
int PlCond_HasChangedAction(void);
int PlCond_HasChosenAttack(void);
int PlCond_IsSwingTime(void);
int PlCond_HasHit(void);
int PlCond_HasHitSecond(void);
int PlCond_HasHitThird(void);
int PlCond_HasTouched(void);
int PlCond_IsFree(void);
int PlCond_IsFreeToCover(void);
int PlCond_IsFreeForSecond(void);
int PlCond_LeftSecondToPartner(void);
int PlCond_IsFreeForThird(void);
int PlCond_LeftThirdToPartner(void);
int PlCond_IsFreeForFourth(void);
int PlCond_IsFirstNext(void);
int PlCond_IsSecondNext(void);
int PlCond_IsThirdNext(void);
int PlCond_PartnerTouchedLast(void);
int PlCond_IsSecondMine(void);
int PlCond_IsThirdMine(void);
int PlCond_IsFourthMine(void);
int PlCond_IsFreeForSecondMine(void);
int PlCond_IsBallOver(void);
int PlCond_IsBallComing(void);
int PlCond_MustGiveUp(void);
int PlCond_IsBallAway(void);
int PlCond_IsFirstOnSide(void);
int PlCond_IsSecondOnSide(void);
int PlCond_IsThirdOnSide(void);
int VB_SMPTransTest_BallLandingOnWrongSide(void);
int VB_SMPTransTest_InstantReactionPlayed(void);
int PlCond_IsUmpireUsed(void);
int PlCond_HasChosenBlock(void);
int PlCond_IsBlockOver(void);
int PlCond_IsFreeAndBallComing(void);
int PlCond_IsFreeAndBallOver(void);
int PlCond_IsSecondOpenAfterBlock(void);
int PlCond_IsThirdMineAfterBlock(void);
int PlCond_IsSecondMineAfterBlock(void);
int PlCond_MustCover(void);
int VB_SMPTransTest_HesPlayingOverThird(void);
int PlCond_IsServeComing(void);
int PlCond_IsServeOver(void);
int PlCond_IsChosen(void);
int PlCond_IsPartnerChosen(void);
int PlCond_IsNobodyChosen(void);
int PlCond_IsAfterPartner(void);
int PlCond_IsAfterHim(void);
int PlCond_IsTheirSecond(void);
int PlCond_IsTheirThird(void);
int PlCond_IsNearNet(void);
int PlCond_IsAwayFromNet(void);
int PlCond_IsBallDead(void);
int VB_SMPTransTest_NetCrossError(void);
int PlCond_HasTwoTouches(void);
int PlCond_HasFourTouches(void);
int PlCond_HasJustTouched(void);

// Handlers and conditions of the machines of gstate.h
void Tutorial_EnterSave(void);
int Tutorial_IsSaveDone(void);
int Tutorial_IsTimeToSave(void);
int Tutorial_IsTimeToEnd(void);

#endif
