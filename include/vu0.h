// vu0.h -- VU0 as a coprocessor: its microcode, its data and what runs it over an array

#ifndef VU0_H
#define VU0_H

#include "common.h"
#include "dma.h"

// Invented names
void Vu0_Reset(void);
void Vu0_LoadMicrocode(const void *microcode);                          // unless it is there already
void Vu0_SetUnpack(sDmaTag *tag, const void *data, u32 num, u32 address);  // from the scratchpad
void Vu0_SetEnd(sDmaTag *tag);
void Vu0_SendChain(sDmaTag *tag);                                       // from the scratchpad; waits for it

// Copies quadwords to the scratchpad in blocks, calls the function for each, and copies them to `dest`,
// where they take 1 / 2^shift of the room.
void Vu0_Transform(void *dest, const void *source, u32 qwc, u32 shift,
                   void (*transform)(void *data, int num));
void Vu0_TransformBlocks(void *dest, const void *source, u32 qwc, u32 shift,
                         void (*transform)(void *data, int num), u32 blockQwc);     // up to 341 quadwords

#endif
