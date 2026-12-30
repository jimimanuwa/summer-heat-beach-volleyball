// debug.h -- development aids

#ifndef DEBUG_H
#define DEBUG_H

// Stops in the debugger (invented name). Assembly in the original too: the compiler emits `break 1` for no C
// construct. Retail has it twice: after the message "Assert fired in %s, line %d", and in StreamOpenFromBank.
#define DEBUG_BREAK()       __asm__("break 1")

#endif
