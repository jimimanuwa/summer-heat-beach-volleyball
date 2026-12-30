// origasm.h -- what the functions that were written in assembly have around them: see ORIGINAL-ASM in
// docs/conventions.md
//
// Every name is invented.

#ifndef ORIGASM_H
#define ORIGASM_H

#define ASM_FUNCTION(name) \
    ".text\n" \
    ".align 3\n" \
    ".globl " name "\n" \
    ".set noreorder\n" \
    name ":\n"


#define ASM_END \
    ".set reorder\n"

#endif
