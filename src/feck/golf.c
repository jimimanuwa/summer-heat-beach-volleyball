// golf.c -- a game hidden in the menus: miniature golf
//
// Every name is invented. Nothing calls Golf_Create(). The objects hang one from another: the game has the
// hole, the hole has the ball, the ball has the club, and the club has the meter of the strength.

#include "feck.h"
#include "libc.h"
#include "menu.h"
#include "minigame.h"
#include "random.h"

#define TEX_BALL            24
#define TEX_HOLE            27
#define BALL_COLOR          Color_FromBytes(255, 255, 127, 127)
#define METER_RED           Color_FromBytes(255, 255, 0, 0)
#define METER_GREEN         Color_FromBytes(255, 0, 255, 0)
#define CLUB_DISTANCE       35.0f           // from the ball
#define MAX_SPEED_TO_FALL   1.5f            // faster than that, the ball only turns
#define FRAMES_TO_MOVE      100

// Members of the objects of the game
#define SPEED(ball)         ((ball)->Speed)
#define STRENGTH(club)      ((club)->Speed)     // of the stroke: the ball takes it
#define STEP_X(hole)        ((hole)->SpeedX)    // of the way to its next place
#define STEP_Y(hole)        ((hole)->SpeedY)
#define FRAMES_LEFT(hole)   ((hole)->level)

static void Golf_Update(sObject *game);
static void Golf_CreateHole(sFeckSprite *game);
static void Golf_UpdateHole(sObject *object);
static void Golf_CreateBall(sFeckSprite *hole);
static void Golf_UpdateBall(sObject *object);
static void Golf_CreateClub(sFeckSprite *ball);
static void Golf_UpdateClub(sObject *object);
static void Golf_CreateMeter(sFeckSprite *club);
static void Golf_UpdateMeter(sObject *object);

/* Starts the game on a layer, with a new "Game Pool" that no Pool_Term() frees. Returns the object at the top
   of the game. It also restarts g_randomSeed, which the whole program shares. */
void *Golf_Create(sFeckLayer *layer) {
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
        game->item.object.update = Golf_Update;
        Golf_CreateHole(game);
    }
    return game;
}

/* Has the game, and all that is below it, deleted once its layer is going away. Until then it does nothing:
   the hole, the ball and the club update themselves. */
static void Golf_Update(sObject *game) {
    sObject *parent = game->parent;

    if (parent->flags & OBJECT_DYING) {
        Game_DeleteChildren(game);
        game->life = 0;
    }
}

/* Creates the hole, with the ball. It restarts g_randomSeed, so that both are in the same places in every
   game. */
static void Golf_CreateHole(sFeckSprite *game) {
    sFeckSprite *hole;

    Random_SetSeed(GAME_SEED);
    hole = Object_CreateChild(&g_gamePool, game, game);
    if (hole) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(hole, Random_GetFloat() * 560.0f + 40.0f, Random_GetFloat() * 360.0f + 60.0f, 20.0f,
                          20.0f);
        hole->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        hole->shadow = 0;
        FRAMES_LEFT(hole) = 0;
        hole->item.object.life = OBJECT_FOREVER;
        hole->item.object.update = Golf_UpdateHole;
        quad = &hole->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_HOLE, GAME_COLOR);
        Golf_CreateBall(hole);
    }
}

/* After each ball the hole moves to another place. */
static void Golf_UpdateHole(sObject *object) {
    sFeckSprite *hole = (sFeckSprite *)object;

    if (FRAMES_LEFT(hole) > 0) {
        FRAMES_LEFT(hole)--;
        hole->item.object.x += STEP_X(hole);
        hole->item.object.y += STEP_Y(hole);
    }
}

/* Creates the ball in a random place, with the club. Its speed is not set: it is 0 because the pool is
   new. */
static void Golf_CreateBall(sFeckSprite *hole) {
    sFeckSprite *ball = Object_CreateChild(&g_gamePool, hole, hole);

    if (ball) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(ball, Random_GetFloat() * 600.0f + 20.0f, Random_GetFloat() * 400.0f + 20.0f, 5.0f,
                          5.0f);
        ball->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        ball->shadow = 0;
        ball->level = 0;
        ball->item.object.life = OBJECT_FOREVER;
        ball->item.object.update = Golf_UpdateBall;
        quad = &ball->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_BALL, BALL_COLOR);
        Golf_CreateClub(ball);
    }
}

/* A ball at rest waits for the strength of the club, and leaves in the direction away from it. One that moves
   slows down until it stops. If it leaves the field, it stops in a random place. Over the hole a slow one
   stops, and sends the hole to another place; a fast one turns by up to 45 degrees in each frame. */
static void Golf_UpdateBall(sObject *object) {
    sFeckSprite *ball = (sFeckSprite *)object;

    if (SPEED(ball) == 0.0f) {
        sFeckSprite *club = (sFeckSprite *)ball->item.object.children;

        if (STRENGTH(club) != 0.0f) {
            SPEED(ball) = STRENGTH(club);
            ball->item.angle = club->item.angle + 0x8000;
            STRENGTH(club) = 0.0f;
        }
    } else {
        sFeckSprite *hole;

        ball->item.object.x += Angle_Sin(ball->item.angle) * SPEED(ball);
        ball->item.object.y -= Angle_Cos(ball->item.angle) * SPEED(ball);
        if (ball->item.object.x < 20.0f || ball->item.object.x > 620.0f || ball->item.object.y < 20.0f ||
            ball->item.object.y > 450.0f) {
            ball->item.object.x = Random_GetFloat() * 600.0f + 20.0f;
            ball->item.object.y = Random_GetFloat() * 420.0f + 20.0f;
            SPEED(ball) = 0.0f;
            return;
        }

        hole = (sFeckSprite *)ball->item.object.parent;
        if (ball->item.object.x <= hole->item.object.x + hole->item.width &&
            hole->item.object.x <= ball->item.object.x + ball->item.width) {
            if (ball->item.object.y <= hole->item.object.y + hole->item.height &&
                hole->item.object.y <= ball->item.object.y + ball->item.height) {
                if (SPEED(ball) <= MAX_SPEED_TO_FALL) {
                    SPEED(ball) = 0.0f;
                    STEP_X(hole) = (Random_GetFloat() * 600.0f + 20.0f - hole->item.object.x)
                                   / FRAMES_TO_MOVE;
                    STEP_Y(hole) = (Random_GetFloat() * 400.0f + 20.0f - hole->item.object.y)
                                   / FRAMES_TO_MOVE;
                    FRAMES_LEFT(hole) = FRAMES_TO_MOVE;
                    return;
                } else {
                    ball->item.angle += Random_GetFloat() * 16384.0f - 8192.0f;
                }
            }
        }
        SPEED(ball) *= 0.95;
        if (SPEED(ball) < 0.025) {
            SPEED(ball) = 0.0f;
        }
    }
}

/* Creates the club, with the meter. Golf_UpdateClub() moves it to its place beside the ball. */
static void Golf_CreateClub(sFeckSprite *ball) {
    sFeckSprite *club = Object_CreateChild(&g_gamePool, ball, ball);

    if (club) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(club, ball->item.object.x, ball->item.object.y, 50.0f, 50.0f);
        club->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        club->shadow = 0;
        club->level = 0;
        club->item.object.life = OBJECT_FOREVER;
        club->item.object.update = Golf_UpdateClub;
        quad = &club->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_PLAYER, GAME_COLOR);
        Golf_CreateMeter(club);
    }
}

/* The left stick takes the club around the ball; the right one sets the strength, and R1 strikes. */
static void Golf_UpdateClub(sObject *object) {
    sFeckSprite *club = (sFeckSprite *)object;
    sFeckSprite *ball = (sFeckSprite *)club->item.object.parent;

    if (SPEED(ball) == 0.0f) {
        sMenuInput *pad = &g_menuPads[0];

        club->item.angle = Angle_Get(pad->sticks[0], pad->sticks[1]);
        club->item.object.x = ball->item.object.x + ball->item.width * 0.5f - club->item.width * 0.5f;
        club->item.object.y = ball->item.object.y + ball->item.height * 0.5f - club->item.height * 0.5f;
        club->item.object.x += Angle_Sin(club->item.angle) * CLUB_DISTANCE;
        club->item.object.y -= Angle_Cos(club->item.angle) * CLUB_DISTANCE;
        if (pad->pressed & MENU_R1) {
            int power = pad->sticks[2];

            if (power) {
                if (power < 0) {
                    power = -power;
                }
                STRENGTH(club) = power * 0.165;
            }
        }
    }
}

/* Creates the bar at the top left of the screen that shows the strength. Its size is fixed: only the colours
   of its corners change. */
static void Golf_CreateMeter(sFeckSprite *club) {
    sFeckSprite *meter = Object_CreateChild(&g_gamePool, club, club);

    if (meter) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(meter, 10.0f, 10.0f, 256.0f, 16.0f);
        meter->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        meter->shadow = 0;
        meter->level = 0;
        meter->item.object.life = OBJECT_FOREVER;
        meter->item.object.update = Golf_UpdateMeter;
        quad = &meter->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, 0, METER_RED);
    }
}

/* Half of the strength fills the meter from the left, and the other half from the right. In its half,
   each side goes from red to green: a color is a byte, so in the second half `power * 4` starts again. */
static void Golf_UpdateMeter(sObject *object) {
    sFeckSprite *meter = (sFeckSprite *)object;
    sPrimQuad *quad = &meter->quad;
    sMenuInput *input = &g_menuPads[0];
    int power = input->sticks[2];
    u32 color;

    if (power < 0) {
        power = -power;
    }
    if (power < 64) {
        color = Color_FromBytes(255, 255 - power * 4, power * 4, 0);
    } else {
        color = METER_GREEN;
    }
    quad->vertices[0].color = color;
    quad->vertices[3].color = color;
    if (power < 64) {
        color = METER_RED;
    } else {
        color = Color_FromBytes(255, 255 - power * 4, power * 4, 0);
    }
    quad->vertices[1].color = color;
    quad->vertices[2].color = color;
}
