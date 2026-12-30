// fsm.c -- table driven state machines: the flow of a game, and what each player is doing
//
// Every function name here is invented.

#include "common.h"
#include "fsm.h"

/* Leaves the current state for `newState`. The handlers of both run whatever `runAi` says. */
void Fsm_SetState(u32 newState, sFsm *fsm, u32 *state, int runAi) {
    if (fsm->states[*state].exitAi) {
        fsm->states[*state].exitAi();
    }
    if (fsm->states[*state].exit) {
        fsm->states[*state].exit();
    }
    *state = newState;
    if (fsm->states[newState].enterAi) {
        fsm->states[newState].enterAi();
    }
    if (fsm->states[newState].enter) {
        fsm->states[newState].enter();
    }
}

/*
 * Takes the first transition whose condition holds, the global ones first. Returns its number, or
 * FSM_NO_TRANSITION. A global transition to the current state is skipped.
 */
int Fsm_CheckTransitions(sFsm *fsm, u32 *state, int runAi) {
    {                                       // the global ones
        u32 i = 0;
        u32 transition = fsm->globalTransitions[i];

        while (transition != FSM_NO_TRANSITION) {
            if (fsm->transitions[transition].condition) {
                if (fsm->transitions[transition].condition()) {
                    if (fsm->transitions[transition].nextState != *state) {
                        // Leaves the current state for the one that the transition leads to
                        if (runAi) {
                            if (fsm->states[*state].exitAi) {
                                fsm->states[*state].exitAi();
                            }
                        }
                        if (fsm->states[*state].exit) {
                            fsm->states[*state].exit();
                        }
                        *state = fsm->transitions[transition].nextState;
                        if (runAi) {
                            if (fsm->states[*state].enterAi) {
                                fsm->states[*state].enterAi();
                            }
                        }
                        if (fsm->states[*state].enter) {
                            fsm->states[*state].enter();
                        }
                        return transition + FSM_GLOBAL_TRANSITION;
                    }
                }
            }
            i++;
            transition = fsm->globalTransitions[i];
        }
    }
    {                                       // those of the state
        u32 i = 0;
        u32 transition = fsm->states[*state].transitions[i];

        while (transition != FSM_NO_TRANSITION) {
            if (fsm->transitions[transition].condition) {
                if (fsm->transitions[transition].condition()) {
                    // Leaves the current state for the one that the transition leads to
                    if (runAi) {
                        if (fsm->states[*state].exitAi) {
                            fsm->states[*state].exitAi();
                        }
                    }
                    if (fsm->states[*state].exit) {
                        fsm->states[*state].exit();
                    }
                    *state = fsm->transitions[transition].nextState;
                    if (runAi) {
                        if (fsm->states[*state].enterAi) {
                            fsm->states[*state].enterAi();
                        }
                    }
                    if (fsm->states[*state].enter) {
                        fsm->states[*state].enter();
                    }
                    return transition;
                }
            }
            i++;
            transition = fsm->states[*state].transitions[i];
        }
    }
    return FSM_NO_TRANSITION;
}

/*
 * Runs the handlers of the current state. With `runAi` only the handler of the A.I. runs, so for a
 * player of the computer a second call is made for the rest. The machine's own handler runs each time.
 */
void Fsm_Update(sFsm *fsm, u32 *state, int runAi) {
    if (runAi && fsm->states[*state].updateAi) {
        fsm->states[*state].updateAi();
    }
    if (fsm->update) {
        fsm->update();
    }
    if (!runAi && fsm->states[*state].update) {
        fsm->states[*state].update();
    }
}
