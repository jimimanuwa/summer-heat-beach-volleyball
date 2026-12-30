// cheat.h -- cheat codes (every name is invented)

#ifndef CHEAT_H
#define CHEAT_H

#include "common.h"
#include "game.h"
#include "vec.h"

// Bits of g_cheats. The names are the words that turn them on
#define CHEAT_WHINE         0x0001          // there are no marks on the sand (Marks_Draw())
#define CHEAT_HOT           0x0002          // the first ball is the sun, and the level has none
#define CHEAT_GOLEM         0x0004          // the ball is BALL_NERD
#define CHEAT_MILKY         0x0008          // or BALL_BROWN_COCONUT
#define CHEAT_SPACE         0x0010          // made for a ball that falls slowly, but by itself it does what
                                            // CHEAT_ZIPPY does: see the BUG in Cheat_Toggle()
#define CHEAT_ZIPPY         0x0020          // the ball falls fast
#define CHEAT_EXOSZ         0x0040          // the heads of the players go round
#define CHEAT_MOUSE         0x0080          // their voices are high
#define CHEAT_HORSE         0x0100          // or low
#define CHEAT_HALEN         0x0200          // they jump 5 times as high
#define CHEAT_BARE_LEVEL    0x0400          // no word turns it on: named after what it does. The shapes, the
                                            // cloths, the crowd and the water of the level are not drawn; the
                                            // sand, the trees, the net and the sun still are
#define CHEAT_1HEAD         0x0800          // CAMERA_HEAD, if one person plays against the computer
#define CHEAT_BIRDS         0x1000          // CAMERA_ABOVE
#define CHEAT_NAILS         0x2000          // the opponents of the last difficulty play better

extern u32 g_cheats;
extern f32 g_cheatScale;                    // 5 with CHEAT_HALEN, or else 1

void Cheat_Enter(const s8 *word);           // tries a word of five letters, as the menus number them
int  Cheat_WinTour(void);

#endif
