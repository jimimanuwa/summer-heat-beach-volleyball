// minigame.h -- the small games hidden in the menus
//
// Every name is invented, after the tag "Game Pool". The disc has four of them, each in its file. In the
// April prototype they are Volley Invaders, Volley Tennis (catch.c), Volley Golf and Volley Blox (flood.c).
// Only the first is called, by screen 4 of "Feck\House.dat", and the player cannot get to that screen.
// All are made of sFeckSprites without keys.

#ifndef MINIGAME_H
#define MINIGAME_H

#include "feck.h"

#define GAME_MAX_SPRITES    200
#define GAME_SEED           300
#define GAME_COLOR          Color_FromBytes(255, 255, 255, 255)
#define GAME_DEPTH          0.01f           // of the corners of the sprites

// Textures of the menus. The numbers, as those of each game, do not fit the "Feck\House.dat" of the disc,
// where 1 is the picture of a button and 15 that of a film
#define TEX_GAME_PLAYER     1
#define TEX_GAME_ALIEN      15

extern sPool g_gamePool;

void Game_DeleteChildren(sObject *object);

void *Invaders_Create(sFeckLayer *layer);
void *Catch_Create(sFeckLayer *layer);
void *Golf_Create(sFeckLayer *layer);
void *Flood_Create(sFeckLayer *layer);

#define GAME_PLACE_SPRITE(sprite, left, top, w, h)                          \
    (sprite)->item.object.x = (left);                                       \
    (sprite)->item.object.y = (top);                                        \
    (sprite)->item.object.z = 0.0f;                                         \
    (sprite)->item.angle = 0;                                               \
    (sprite)->item.offsetX = 0.0f;                                          \
    (sprite)->item.offsetY = 0.0f;                                          \
    (sprite)->item.offsetZ = 0.0f;                                          \
    (sprite)->item.width = (w);                                             \
    (sprite)->item.height = (h)

// The picture of a sprite is the whole of a texture of the menus, in one colour
#define GAME_SET_TEXTURE(quad, state, textureIndex)                         \
    *(quad) = gPrimBufSpriteIdentity;                                                   \
    (quad)->gsState = (state);                                              \
    (quad)->texture = g_feckTextures[textureIndex]

#define GAME_SET_COLOR(quad, rgba)                                          \
    (quad)->vertices[0].color = (rgba);                                     \
    (quad)->vertices[1].color = (rgba);                                     \
    (quad)->vertices[2].color = (rgba);                                     \
    (quad)->vertices[3].color = (rgba)

#define GAME_SET_CORNERS(quad)                                              \
    (quad)->vertices[0].u = 0.0f;                                           \
    (quad)->vertices[0].v = 0.0f;                                           \
    (quad)->vertices[1].u = 1.0f;                                           \
    (quad)->vertices[1].v = 0.0f;                                           \
    (quad)->vertices[2].u = 1.0f;                                           \
    (quad)->vertices[2].v = 1.0f;                                           \
    (quad)->vertices[3].u = 0.0f;                                           \
    (quad)->vertices[3].v = 1.0f;                                           \
    (quad)->vertices[0].pos.z = GAME_DEPTH;                                 \
    (quad)->vertices[1].pos.z = GAME_DEPTH;                                 \
    (quad)->vertices[2].pos.z = GAME_DEPTH;                                 \
    (quad)->vertices[3].pos.z = GAME_DEPTH

#define GAME_SET_UP_QUAD(quad, state, textureIndex, rgba)                   \
    GAME_SET_TEXTURE(quad, state, textureIndex);                            \
    GAME_SET_COLOR(quad, rgba);                                             \
    GAME_SET_CORNERS(quad)

#endif
