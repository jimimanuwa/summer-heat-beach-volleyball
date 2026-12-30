// fsm.h -- table driven state machines
//
// A machine is constant data: the states, then the transitions they share. The state itself lives with
// whoever runs the machine. Every name here is invented.
//
// The states, and the list of global transitions, name a transition by its index: the number in front of its
// line in the table.

#ifndef FSM_H
#define FSM_H

#include "common.h"

#define FSM_MAX_TRANSITIONS     11      // per state, with the end marker
#define FSM_NO_TRANSITION       (-1)    // ends a list of transitions; also "none was taken"
#define FSM_GLOBAL_TRANSITION   1000    // added to the number of a global transition when it is taken

typedef int (*FsmCondition)(void);
typedef void (*FsmHandler)(void);

typedef struct {
    FsmCondition condition;
    u32          nextState;
} sFsmTransition;

// The first three handlers are the A.I. of a player that the computer plays: they run only with `runAi`.
typedef struct {
    FsmHandler enterAi;
    FsmHandler exitAi;
    FsmHandler updateAi;
    FsmHandler enter;
    FsmHandler exit;
    FsmHandler update;
    u32        transitions[FSM_MAX_TRANSITIONS];    // into sFsm.transitions
} sFsmState;

typedef struct {
    sFsmState      *states;                 // indexed by state: points `firstState` entries before the table
    sFsmTransition *transitions;
    FsmHandler      update;                 // runs in every state
    u32            *globalTransitions;      // tried in every state, before its own
    int             firstState;
    int             lastState;
} sFsm;

void Fsm_SetState(u32 newState, sFsm *fsm, u32 *state, int runAi);
int  Fsm_CheckTransitions(sFsm *fsm, u32 *state, int runAi);
void Fsm_Update(sFsm *fsm, u32 *state, int runAi);

#endif
