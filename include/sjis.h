// sjis.h -- text conversion between ASCII and Shift JIS

#ifndef SJIS_H
#define SJIS_H

#include "common.h"

// sjis.c: invented names. Shift JIS text holds two bytes per character, lead byte first.
void Sjis_ToAscii(const u16 *sjis, char *ascii, int size);              // `size` is in characters
void Sjis_FromAsciiPadded(const char *ascii, u16 *sjis, int length);    // filled with spaces, not terminated
void Sjis_FromAscii(const char *ascii, u16 *sjis, int length);          // terminated if there is room

#endif
