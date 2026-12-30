// accessory.h -- the loose pieces of the outfits: glasses, caps, watches... (every name is invented)

#ifndef ACCESSORY_H
#define ACCESSORY_H

#include "common.h"
#include "player.h"
#include "vbfe.h"

void Player_DrawAccessories(sPlayer *player);
void CharSelect_DrawAccessories(sCharSelect *select, u32 accessories);      // one bit for each

#endif
