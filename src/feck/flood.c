// flood.c -- a game hidden in the menus: two climbers pile up blocks to get over a line before the water does
//
// Every name is invented. Nothing calls Flood_Create(). Each player has a crane that goes from side to side
// and drops blocks, and a climber who stands on the last one. The game has the line, the line has the water
// and the cranes, each crane has its climber, and each climber his blocks.

#include "feck.h"
#include "menu.h"
#include "minigame.h"
#include "random.h"

#define LINE_Y              60.0f
#define FLOOR_Y             400.0f          // of the climbers and the blocks
#define WATER_BOTTOM        440.0f
#define RIGHT_EDGE          580.0f
#define FRAMES_TO_FLOOD     300             // from the first block
#define FRAMES_TO_BUBBLE    8
#define PAD_1               0               // the first of each port
#define PAD_2               4
#define TEX_BLOCK           16
#define TEX_BUBBLE          27              // and of the cranes
#define WATER_COLOR         Color_FromBytes(127, 31, 31, 191)
#define PLAYER2_COLOR       Color_FromBytes(255, 255, 15, 127)

// Members of the objects of the game
#define SPEED_X(sprite)     ((sprite)->SpeedX)
#define SPEED_Y(sprite)     ((sprite)->SpeedY)
#define WATER_Y(line)       ((line)->Speed)
#define PAD(crane)          ((crane)->level)
#define TIME(sprite)        ((sprite)->level)       // until the water rises, or -1 before the first
                                                    // block; until the next bubble
#define HAS_LANDED(block)   ((block)->item.id)

#define CHILD(sprite)       ((sFeckSprite *)(sprite)->item.object.children)
#define SIBLING(sprite)     ((sFeckSprite *)(sprite)->item.object.sibling)
#define PARENT(sprite)      ((sFeckSprite *)(sprite)->item.object.parent)

static void Flood_Update(sObject *game);
static void Flood_CreateLine(sFeckSprite *game);
static void Flood_UpdateLine(sObject *object);
static void Flood_WaitToRestart(sObject *object);
static void Flood_CreateWater(sFeckSprite *line);
static void Flood_UpdateWater(sObject *object);
static void Flood_CreateCrane(sFeckSprite *line, int padNum);
static void Flood_UpdateCrane(sObject *object);
static void Flood_CreateClimber(sFeckSprite *crane);
static void Flood_Stand(sObject *object);
static void Flood_Win(sObject *object);
static void Flood_Drown(sObject *object);
static void Flood_DropBlock(sFeckSprite *crane);
static void Flood_UpdateBlock(sObject *object);
static void Flood_CreateBubble(sFeckSprite *climber);
static void Flood_UpdateBubble(sObject *object);

/* Starts the game on a layer, with a new "Game Pool" that no Pool_Term() frees. Returns the object at the top
   of the game. It also restarts g_randomSeed, which the whole program shares. */
void *Flood_Create(sFeckLayer *layer) {
    sFeckSprite *game;

    Pool_Init(&g_gamePool, sizeof(sFeckSprite), GAME_MAX_SPRITES, "Game Pool");
    Random_SetSeed(GAME_SEED);
    game = Object_CreateChild(&g_gamePool, layer, layer);
    if (game) {
        GAME_PLACE_SPRITE(game, 0.0f, 0.0f, 20.0f, 20.0f);
        game->item.object.flags = 0;
        game->shadow = 0;
        game->item.id = 0;
        game->item.object.life = OBJECT_FOREVER;
        game->item.object.update = Flood_Update;
        Flood_CreateLine(game);
    }
    return game;
}

/* Has the game, and all that is below it, deleted once its layer is going away. Until then it does nothing:
   the line runs the game. */
static void Flood_Update(sObject *game) {
    sObject *parent = game->parent;

    if (parent->flags & OBJECT_DYING) {
        Game_DeleteChildren(game);
        game->life = 0;
    }
}

/* Creates the line that the climbers have to pass, which is not drawn, with the water and the two cranes as
   its children. Flood_UpdateLine() finds them by the order in which they are created. */
static void Flood_CreateLine(sFeckSprite *game) {
    sFeckSprite *line = Object_CreateChild(&g_gamePool, game, game);

    if (line) {
        GAME_PLACE_SPRITE(line, 0.0f, LINE_Y, 640.0f, 2.0f);
        line->item.object.flags = 0;
        line->shadow = 4;
        line->item.object.life = OBJECT_FOREVER;
        line->item.object.update = Flood_UpdateLine;
        Flood_CreateWater(line);
        Flood_CreateCrane(line, PAD_1);
        Flood_CreateCrane(line, PAD_2);
    }
}

/* Looks for a climber over the line, or under the water. */
static void Flood_UpdateLine(sObject *object) {
    sFeckSprite *line = (sFeckSprite *)object;
    sFeckSprite *crane2 = CHILD(line);
    sFeckSprite *crane1 = SIBLING(crane2);
    sFeckSprite *water = SIBLING(crane1);
    sFeckSprite *climber1 = CHILD(crane1);
    sFeckSprite *climber2 = CHILD(crane2);

    if (climber1->item.object.y < line->item.object.y || climber2->item.object.y < line->item.object.y) {
        if (climber1->item.object.y < line->item.object.y) {
            climber1->item.object.update = Flood_Win;
            climber2->item.object.update = Flood_Drown;
        } else {
            climber2->item.object.update = Flood_Win;
            climber1->item.object.update = Flood_Drown;
        }
        line->item.object.update = Flood_WaitToRestart;
        crane1->item.object.update = NULL;
        crane2->item.object.update = NULL;
    } else {
        if (water->item.object.y < climber1->item.object.y) {
            climber1->item.object.update = Flood_Drown;
            crane1->item.object.update = NULL;
        }
        if (water->item.object.y < climber2->item.object.y) {
            climber2->item.object.update = Flood_Drown;
            crane2->item.object.update = NULL;
        }
        if (water->item.object.y < climber1->item.object.y
            && water->item.object.y < climber2->item.object.y) {
            line->item.object.update = Flood_WaitToRestart;
        }
    }
}

/* Update of the line when the game is over: SQUARE on the first controller deletes the water, the cranes and
   all that hangs from them, and creates new ones. */
static void Flood_WaitToRestart(sObject *object) {
    sFeckSprite *line = (sFeckSprite *)object;
    sMenuInput *pad = &g_menuPads[0];

    if (pad->pressed & MENU_SQUARE) {
        Game_DeleteChildren(&line->item.object);
        Flood_CreateWater(line);
        Flood_CreateCrane(line, PAD_1);
        Flood_CreateCrane(line, PAD_2);
        line->item.object.update = Flood_UpdateLine;
    }
}

/* Creates the water, one unit high at the bottom of the screen. It does not rise yet: Flood_UpdateWater()
   waits for a block first. */
static void Flood_CreateWater(sFeckSprite *line) {
    sFeckSprite *water = Object_CreateChild(&g_gamePool, line, line);

    if (water) {
        sPrimQuad *quad;

        water->item.width = 640.0f;
        water->item.height = 1.0f;
        water->item.object.x = 0.0f;
        water->item.object.y = WATER_BOTTOM - water->item.height;
        water->item.object.z = 0.0f;
        water->item.angle = 0;
        water->item.offsetX = 0.0f;
        water->item.offsetY = 0.0f;
        water->item.offsetZ = 0.0f;
        water->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        water->shadow = 0;
        SPEED_X(water) = 4.0f;
        TIME(water) = -1;
        water->item.id = 0;
        water->item.object.life = OBJECT_FOREVER;
        water->item.object.update = Flood_UpdateWater;
        quad = &water->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_BLEND, 0, WATER_COLOR);
    }
}

/* The water starts to rise FRAMES_TO_FLOOD frames after the first block is dropped, by either player. Its top
   stops at the line, but from there on its height about doubles in every frame. */
static void Flood_UpdateWater(sObject *object) {
    sFeckSprite *water = (sFeckSprite *)object;

    if (TIME(water) == 0) {
        sFeckSprite *line;
        float height = water->item.height + 0.08f;

        water->item.object.y = WATER_BOTTOM - height;
        if (water->item.object.y < LINE_Y) {
            // BUG: this about doubles the height, in every frame from now on. LINE_Y less the y was probably
            // meant, which keeps it at what reaches the line.
            height -= LINE_Y - height;
            water->item.object.y = LINE_Y;
        }
        water->item.height = height;
        line = PARENT(water);
        WATER_Y(line) = water->item.object.y;
    } else if (TIME(water) > 0) {
        TIME(water)--;
    } else {
        sFeckSprite *crane2 = CHILD(PARENT(water));
        sFeckSprite *crane1 = SIBLING(crane2);
        sFeckSprite *climber1 = CHILD(crane1);
        sFeckSprite *climber2 = CHILD(crane2);

        if (CHILD(climber1) || CHILD(climber2)) {
            TIME(water) = FRAMES_TO_FLOOD;
        }
    }
}

/* Creates the crane of a controller, PAD_1 at the left edge and PAD_2 at the right one, with its climber. */
static void Flood_CreateCrane(sFeckSprite *line, int padNum) {
    sFeckSprite *crane = Object_CreateChild(&g_gamePool, line, line);

    if (crane) {
        sPrimQuad *quad;

        crane->item.object.x = 0.0f;
        if (padNum) {
            crane->item.object.x = RIGHT_EDGE;
        }
        crane->item.object.y = 0.0f;
        crane->item.object.z = 0.0f;
        crane->item.angle = 0;
        crane->item.offsetX = 0.0f;
        crane->item.offsetY = 0.0f;
        crane->item.offsetZ = 0.0f;
        crane->item.width = 50.0f;
        crane->item.height = 50.0f;
        crane->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        crane->shadow = 0;
        SPEED_X(crane) = 4.0f;
        crane->item.id = 0;
        crane->item.object.life = OBJECT_FOREVER;
        PAD(crane) = padNum;
        crane->item.object.update = Flood_UpdateCrane;
        quad = &crane->quad;
        GAME_SET_TEXTURE(quad, GS_STATE_OPAQUE, TEX_BUBBLE);
        if (PAD(crane) == PAD_1) {
            GAME_SET_COLOR(quad, GAME_COLOR);
        } else {
            GAME_SET_COLOR(quad, PLAYER2_COLOR);
        }
        GAME_SET_CORNERS(quad);
        Flood_CreateClimber(crane);
    }
}

/* Moves the crane from side to side. CROSS drops a block, if the one before has landed, and in any case makes
   the crane faster, as long as its speed is below 10. */
static void Flood_UpdateCrane(sObject *object) {
    sFeckSprite *crane = (sFeckSprite *)object;
    sMenuInput *pad = &g_menuPads[PAD(crane)];

    if (pad->pressed & MENU_CROSS) {
        sFeckSprite *block = CHILD(CHILD(crane));

        if (!block || HAS_LANDED(block) == TRUE) {
            Flood_DropBlock(crane);
        }
        if (abs(SPEED_X(crane)) < 10) {
            if (SPEED_X(crane) > 0.0f) {
                SPEED_X(crane) += 0.75f;
            } else {
                SPEED_X(crane) -= 0.75f;
            }
        }
    }
    crane->item.object.x += SPEED_X(crane);
    if (crane->item.object.x < 0.0f) {
        crane->item.object.x = -crane->item.object.x;
        SPEED_X(crane) = -SPEED_X(crane);
    } else if (crane->item.object.x > RIGHT_EDGE) {
        crane->item.object.x = RIGHT_EDGE - (crane->item.object.x - RIGHT_EDGE);
        SPEED_X(crane) = -SPEED_X(crane);
    }
}

/* Creates the climber of a crane, on the floor: the first player's to the left of the middle, and the
   second's to the right. Both have the same colour, unlike the cranes and the blocks. */
static void Flood_CreateClimber(sFeckSprite *crane) {
    sFeckSprite *climber = Object_CreateChild(&g_gamePool, crane, crane);

    if (climber) {
        sPrimQuad *quad;

        climber->item.width = 40.0f;
        climber->item.height = 40.0f;
        climber->item.object.x = 290.0 - climber->item.width * 0.5;
        if (PAD(crane) == PAD_1) {
            climber->item.object.x -= climber->item.width;
        } else {
            climber->item.object.x += climber->item.width;
        }
        climber->item.object.y = FLOOR_Y;
        climber->item.object.z = 0.0f;
        climber->item.angle = 0;
        climber->item.offsetX = 0.0f;
        climber->item.offsetY = 0.0f;
        climber->item.offsetZ = 0.0f;
        climber->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        climber->item.object.life = OBJECT_FOREVER;
        climber->item.object.update = Flood_Stand;
        TIME(climber) = 0;
        quad = &climber->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_PLAYER, GAME_COLOR);
    }
}

/* Gets on the last block once it has landed. */
static void Flood_Stand(sObject *object) {
    sFeckSprite *climber = (sFeckSprite *)object;
    sFeckSprite *block = CHILD(climber);

    if (block) {
        if (SPEED_X(block) == 0.0f && SPEED_Y(block) == 0.0f) {
            climber->item.object.x = block->item.object.x;
            climber->item.object.y = block->item.object.y - climber->item.height;
        }
    }
}

/* Update of the climber who has won: goes up until he is all above the line, and then to the right edge. */
static void Flood_Win(sObject *object) {
    sFeckSprite *climber = (sFeckSprite *)object;

    if (climber->item.object.y > LINE_Y - climber->item.height) {
        climber->item.object.y -= 2.0f;
    } else if (climber->item.object.x < RIGHT_EDGE) {
        climber->item.object.x += 2.0f;
    }
}

/* Update of a climber who has lost, or whom the water has reached: sinks to the floor, turns upside down and
   lets out bubbles. His blocks go away, the last one first, one in each frame. */
static void Flood_Drown(sObject *object) {
    sFeckSprite *climber = (sFeckSprite *)object;
    sFeckSprite *block = CHILD(climber);

    if (block) {
        block->item.object.life = 0;
    }
    if (climber->item.object.y < FLOOR_Y) {
        climber->item.object.y += 1.0f;
    }
    if (climber->item.angle != 0x8000) {
        climber->item.angle += 256;
    }
    if (TIME(climber) > 0) {
        TIME(climber)--;
    } else {
        Flood_CreateBubble(climber);
        TIME(climber) = FRAMES_TO_BUBBLE;
    }
}

/* Creates a block where the crane is, with the speed of the crane. It becomes the first child of the climber,
   which is where Flood_Stand() and Flood_UpdateCrane() look for the last block. */
static void Flood_DropBlock(sFeckSprite *crane) {
    sFeckSprite *climber = CHILD(crane);
    sFeckSprite *block = Object_CreateChild(&g_gamePool, climber, climber);

    if (block) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(block, crane->item.object.x, crane->item.object.y, 30.0f, 30.0f);
        block->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        block->shadow = 0;
        SPEED_X(block) = SPEED_X(crane);
        SPEED_Y(block) = 0.0f;
        HAS_LANDED(block) = FALSE;
        block->item.object.life = OBJECT_FOREVER;
        block->item.object.update = Flood_UpdateBlock;
        quad = &block->quad;
        GAME_SET_TEXTURE(quad, GS_STATE_OPAQUE, TEX_BLOCK);
        if (PAD(crane) == PAD_1) {
            GAME_SET_COLOR(quad, GAME_COLOR);
        } else {
            GAME_SET_COLOR(quad, PLAYER2_COLOR);
        }
        GAME_SET_CORNERS(quad);
    }
}

/* A block falls, and bounces off the edges, until it lands: at once on another block, and on the floor when
   it has stopped sliding. */
static void Flood_UpdateBlock(sObject *object) {
    sFeckSprite *block = (sFeckSprite *)object;

    if (!HAS_LANDED(block)) {
        SPEED_Y(block) += 0.25f;
        if (SPEED_Y(block) > 5.0f) {
            SPEED_Y(block) = 5.0f;
        }
        block->item.object.y += SPEED_Y(block);
        block->item.object.x += SPEED_X(block);
        SPEED_X(block) *= 0.98f;
        // BUG: abs() is for integers and cuts off the fraction, so it stops below 1, and not below 0.25
        if (abs(SPEED_X(block)) < 0.25f) {
            SPEED_X(block) = 0.0f;
        }
        if (block->item.object.x < 0.0f) {
            block->item.object.x = -block->item.object.x;
            SPEED_X(block) = -SPEED_X(block);
        } else if (block->item.object.x > RIGHT_EDGE) {
            block->item.object.x = RIGHT_EDGE - (block->item.object.x - RIGHT_EDGE);
            SPEED_X(block) = -SPEED_X(block);
        }

        // The last block of each climber, the first of his children, is left out. For the climber of this
        // block it is this one. BUG: it also falls through the last one of the other player, landed or not
        {
            sFeckSprite *line;
            sFeckSprite *crane;
            sFeckSprite *climber;
            sFeckSprite *other;
            float left = block->item.object.x;
            float right = left + block->item.width;
            float top = block->item.object.y;
            float bottom = top + block->item.height;
            int i;

            climber = PARENT(block);
            crane = PARENT(climber);
            line = PARENT(crane);

            crane = CHILD(line);
            climber = CHILD(crane);
            other = CHILD(climber);
            for (i = 0; i < 2; i++) {
                if (other) {
                    other = SIBLING(other);
                }
                while (other) {
                    if (other->item.object.y <= bottom) {
                        if (top <= other->item.object.y + other->item.height) {
                            if (other->item.object.x <= right) {
                                if (left <= other->item.object.x + other->item.width) {
                                    SPEED_X(block) = 0.0f;
                                    SPEED_Y(block) = 0.0f;
                                    HAS_LANDED(block) = TRUE;
                                    return;
                                }
                            }
                        }
                    }
                    other = SIBLING(other);
                }
                if (i == 0) {
                    crane = SIBLING(crane);
                    climber = CHILD(crane);
                    other = CHILD(climber);
                }
            }
        }

        if (block->item.object.y > FLOOR_Y) {
            SPEED_Y(block) = 0.0f;
            block->item.object.y = FLOOR_Y;
            if (SPEED_X(block) == SPEED_Y(block)) {
                HAS_LANDED(block) = TRUE;
            }
        }
    }
}

/* Creates a bubble where a climber is, with a random speed. It is a child of the water, not of the
   climber. */
static void Flood_CreateBubble(sFeckSprite *climber) {
    sFeckSprite *crane = PARENT(climber);
    sFeckSprite *line = PARENT(crane);
    sFeckSprite *water = SIBLING(SIBLING(CHILD(line)));
    sFeckSprite *bubble = Object_CreateChild(&g_gamePool, water, water);

    if (bubble) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(bubble, climber->item.object.x, climber->item.object.y, 5.0f, 5.0f);
        bubble->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        bubble->shadow = 0;
        SPEED_X(bubble) = Random_GetFloat() * 2.0f - 1.0f;
        SPEED_Y(bubble) = Random_GetFloat() * 3.0f + 2.0f;
        bubble->item.object.life = OBJECT_FOREVER;
        bubble->item.object.update = Flood_UpdateBubble;
        quad = &bubble->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_BUBBLE, GAME_COLOR);
    }
}

/* Goes up to the surface while it grows. */
static void Flood_UpdateBubble(sObject *object) {
    sFeckSprite *bubble = (sFeckSprite *)object;
    sFeckSprite *water = PARENT(bubble);

    bubble->item.object.x += SPEED_X(bubble);
    bubble->item.object.y -= SPEED_Y(bubble);
    SPEED_X(bubble) += Random_GetFloat() * 2.0f - 1.0f;
    if (SPEED_X(bubble) > 2.0f) {
        SPEED_X(bubble) = 2.0f;
    } else if (SPEED_X(bubble) < -2.0f) {
        SPEED_X(bubble) = -2.0f;
    }
    bubble->item.width += 0.25f;
    bubble->item.height += 0.25f;
    if (bubble->item.object.y < water->item.object.y) {
        bubble->item.object.life = 0;
    }
}
