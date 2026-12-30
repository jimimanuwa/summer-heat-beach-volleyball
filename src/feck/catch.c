// catch.c -- a game hidden in the menus: two players throw a ball at each other's half of the screen
//
// Every name is invented. Nothing calls Catch_Create(). The ball is seen from above: it is drawn displaced
// by its height, which is also how far its shadow is.

#include "feck.h"
#include "libc.h"
#include "menu.h"
#include "minigame.h"
#include "random.h"

#define BALL_COLOR          Color_FromBytes(255, 255, 127, 127)
#define TEXT_COLOR          Color_FromBytes(255, 127, 0, 127)
#define TEX_BALL            24
#define HALF_WIDTH          300
#define THROW_SPEED         11.0f
#define MAX_HEIGHT          150
#define CATCH_HEIGHT        50

// Members of the objects of the game
#define SCORE1(game)        ((game)->SpeedX)
#define SCORE2(game)        ((game)->SpeedY)
#define SCORE(player)       ((player)->item.id)     // to be shown
#define INDEX(player)       ((player)->level)       // of a player; of the ball, who has it
#define HEIGHT(ball)        ((ball)->shadow)
#define SPEED_UP(ball)      ((ball)->Speed)
#define SPEED_X(ball)       ((ball)->SpeedX)
#define SPEED_Y(ball)       ((ball)->SpeedY)

static void Catch_Update(sObject *game);
static void Catch_CreatePlayer(sFeckSprite *game, int index);
static void Catch_UpdatePlayer(sObject *object);
static void Catch_CreateBall(sFeckSprite *game, int index);
static void Catch_UpdateHeldBall(sObject *object);
static void Catch_UpdateFlyingBall(sObject *object);
static void Catch_CreateScore(sFeckSprite *player, int index);
static void Catch_UpdateScore(sObject *object);

sVec2 g_catchStarts[2] = { { 100.0f, 250.0f }, { 500.0f, 250.0f } };
s16 g_catchPads[2] = { 0, 4 };              // the first of each port
char g_catchScoreStrings[2][20] = { { 0 } };

/* Starts the game on a layer, with a new "Game Pool" that no Pool_Term() frees. Returns the object that keeps
   the score, the parent of the players and the ball. It also restarts g_randomSeed, which the whole program
   shares. */
void *Catch_Create(sFeckLayer *layer) {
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
        game->item.object.update = Catch_Update;
        Catch_CreatePlayer(game, 1);
        Catch_CreatePlayer(game, 0);
        Catch_CreateBall(game, 0);
    }
    return game;
}

/* Has the game, and all that is below it, deleted once its layer is going away. Until then it does nothing:
   the players and the ball move by themselves. */
static void Catch_Update(sObject *game) {
    sObject *parent = game->parent;

    if (parent->flags & OBJECT_DYING) {
        Game_DeleteChildren(game);
        game->life = 0;
    }
}

/* Creates a player, in the left half of the screen for 0 and in the right one for 1, with the text of his
   score. */
static void Catch_CreatePlayer(sFeckSprite *game, int index) {
    sFeckSprite *player = Object_CreateChild(&g_gamePool, game, game);

    if (player) {
        sPrimQuad *quad;

        INDEX(player) = index;
        GAME_PLACE_SPRITE(player, g_catchStarts[index].x, g_catchStarts[index].y, 50.0f, 50.0f);
        player->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        player->shadow = 0;
        player->item.object.life = OBJECT_FOREVER;
        player->item.object.update = Catch_UpdatePlayer;
        quad = &player->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_ALIEN, GAME_COLOR);
        Catch_CreateScore(player, index);
    }
}

/* A player turns with the stick, and moves too unless R1 is held. */
static void Catch_UpdatePlayer(sObject *object) {
    sFeckSprite *player = (sFeckSprite *)object;
    sMenuInput *pad = &g_menuPads[g_catchPads[INDEX(player)]];

    player->item.angle = Angle_Get(pad->sticks[0], pad->sticks[1]);
    if (!(pad->held & MENU_R1)) {
        float limit;

        player->item.object.x += pad->sticks[0] * 0.0625;
        limit = INDEX(player) * HALF_WIDTH + 20;
        if (player->item.object.x < limit) {
            player->item.object.x = limit;
        } else {
            limit += 230.0f;
            if (player->item.object.x > limit) {
                player->item.object.x = limit;
            }
        }
        player->item.object.y -= pad->sticks[1] * 0.0625;
        limit = 20.0f;
        if (player->item.object.y < limit) {
            player->item.object.y = limit;
        } else {
            limit = 390.0f;
            if (player->item.object.y > limit) {
                player->item.object.y = limit;
            }
        }
    }
    {
        sFeckSprite *game = (sFeckSprite *)player->item.object.parent;

        if (INDEX(player) == 0) {
            SCORE(player) = SCORE1(game);
        } else {
            SCORE(player) = SCORE2(game);
        }
    }
}

/* Creates the ball in the hands of a player. The two players must exist, 0 created after 1: the ball finds
   them by their order among its siblings. */
static void Catch_CreateBall(sFeckSprite *game, int index) {
    sFeckSprite *ball = Object_CreateChild(&g_gamePool, game, game);

    if (ball) {
        sPrimQuad *quad;

        INDEX(ball) = index;
        GAME_PLACE_SPRITE(ball, g_catchStarts[index].x + 10.0f, g_catchStarts[index].y + 10.0f, 25.0f, 25.0f);
        ball->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        HEIGHT(ball) = 0;
        ball->item.object.life = OBJECT_FOREVER;
        ball->item.object.update = Catch_UpdateHeldBall;
        SPEED_UP(ball) = 0.0f;
        SPEED_X(ball) = 0.0f;
        SPEED_Y(ball) = 0.0f;
        quad = &ball->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_BLEND, TEX_BALL, BALL_COLOR);
    }
}

/* The ball goes with the player who has it, until he throws it. */
static void Catch_UpdateHeldBall(sObject *object) {
    sFeckSprite *ball = (sFeckSprite *)object;
    sFeckSprite *player = (sFeckSprite *)ball->item.object.sibling;
    sMenuInput *pad = &g_menuPads[g_catchPads[INDEX(ball)]];

    if (INDEX(ball)) {
        player = (sFeckSprite *)player->item.object.sibling;
    }
    ball->item.object.x = player->item.object.x + 10.0f;
    ball->item.object.y = player->item.object.y + 10.0f;
    if (pad->held & MENU_CROSS) {
        INDEX(ball) ^= 1;
        SPEED_X(ball) = Angle_Sin(player->item.angle) * THROW_SPEED;
        SPEED_Y(ball) = -Angle_Cos(player->item.angle) * THROW_SPEED;
        SPEED_UP(ball) = 3.0f;
        ball->item.object.update = Catch_UpdateFlyingBall;
    }
}

/* Whoever it touches may throw it again. Where it falls, the player of the other half wins a point. */
static void Catch_UpdateFlyingBall(sObject *object) {
    sFeckSprite *ball = (sFeckSprite *)object;
    sFeckSprite *player;

    ball->item.object.x += HEIGHT(ball);
    ball->item.object.y += HEIGHT(ball);
    player = (sFeckSprite *)ball->item.object.sibling;
    do {
        if (ball->item.object.x <= player->item.object.x + player->item.width &&
            player->item.object.x <= ball->item.object.x + ball->item.width) {
            if (ball->item.object.y <= player->item.object.y + player->item.height &&
                player->item.object.y <= ball->item.object.y + ball->item.height) {
                if (HEIGHT(ball) <= CATCH_HEIGHT) {
                    sMenuInput *pad = &g_menuPads[g_catchPads[INDEX(player)]];

                    if (pad->held & MENU_CROSS) {
                        // He throws it at once
                        SPEED_X(ball) = Angle_Sin(player->item.angle) * THROW_SPEED;
                        SPEED_Y(ball) = -Angle_Cos(player->item.angle) * THROW_SPEED;
                        SPEED_UP(ball) = 3.0f;
                    }
                }
                break;
            }
        }
        player = (sFeckSprite *)player->item.object.sibling;
    } while (player);

    SPEED_UP(ball) -= 0.1f;
    HEIGHT(ball) += (int)SPEED_UP(ball);
    if (HEIGHT(ball) > MAX_HEIGHT) {
        HEIGHT(ball) = MAX_HEIGHT;
    } else if (HEIGHT(ball) <= 0) {
        sFeckSprite *game;

        HEIGHT(ball) = 0;
        SPEED_UP(ball) *= -0.5;
        game = (sFeckSprite *)ball->item.object.parent;
        if (ball->item.object.x + ball->item.width * 0.5f >= HALF_WIDTH) {
            SCORE1(game) += 1.0f;
        } else {
            SCORE2(game) += 1.0f;
        }
        ball->item.object.update = Catch_UpdateHeldBall;
    }

    ball->item.object.x += SPEED_X(ball);
    ball->item.object.y += SPEED_Y(ball);
    SPEED_X(ball) *= 0.97;
    SPEED_Y(ball) *= 0.97;
    if (ball->item.object.x < 20.0f || ball->item.object.x > 580.0f) {
        SPEED_X(ball) = -SPEED_X(ball);
    }
    if (ball->item.object.y < 20.0f || ball->item.object.y > 390.0f) {
        SPEED_Y(ball) = -SPEED_Y(ball);
    }
    ball->item.object.x -= HEIGHT(ball);
    ball->item.object.y -= HEIGHT(ball);
}

/* Creates the text of the score of a player, at the bottom of his half. Its style is not set, and Feck_Draw()
   draws no text without one: only the style that an older text left in the object can make it visible. */
static void Catch_CreateScore(sFeckSprite *player, int index) {
    sFeckText *text = Object_CreateChild(&g_feckTextPool, player, player);

    if (text) {
        GAME_PLACE_SPRITE(text, index * HALF_WIDTH + 150, 400.0f, 1.0f, 1.0f);
        text->item.object.flags = OBJECT_VISIBLE | OBJECT_TEXT;
        text->item.object.life = OBJECT_FOREVER;
        text->item.object.update = Catch_UpdateScore;
        text->string = g_catchScoreStrings[index];
        text->rgba = TEXT_COLOR;
    }
}

/* Writes the points of the player that the text belongs to. */
static void Catch_UpdateScore(sObject *object) {
    sFeckText *text = (sFeckText *)object;
    sFeckSprite *player = (sFeckSprite *)text->item.object.parent;

    sprintf(text->string, "%03d", SCORE(player));
}
