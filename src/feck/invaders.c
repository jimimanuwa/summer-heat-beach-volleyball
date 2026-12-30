// invaders.c -- a game hidden in the menus: aliens in three formations, against a ship that shoots
//
// Every name is invented. The aliens move one at a time: the turn goes from each to the next, and when the
// last has moved they come down a row. Screen 4 of "Feck\House.dat" calls Invaders_Create() by its number in
// g_feckFunctions, but the player cannot get to that screen.

#include "feck.h"
#include "menu.h"
#include "minigame.h"
#include "random.h"
#include "vec.h"

#define SCREEN_BOTTOM       420.0f
#define SCREEN_RIGHT        600
#define ROWS_HEIGHT         180
#define ALIEN_SIZE          40.0f
#define ALIEN_SPEED         10
#define SHIP_SPEED          5.0f
#define NUM_WAVES           3

// Members of the objects of the game, which are all sFeckSprites
#define WAVE(group)         ((group)->item.id)          // the formation
#define STEP(group)         ((group)->SpeedX)           // 1 in the frame where the last alien moves
#define PAUSE(group)        ((group)->SpeedY)
#define SPEED(group)        ((group)->level)            // of the aliens; its sign changes at the edges
#define HAS_TURN(alien)     ((alien)->level)
#define ORBIT(alien)        ((alien)->item.id)          // angle in the circle that it goes round
#define RADIUS(alien)       ((alien)->Speed)
#define ORBIT_SPEED(alien)  ((alien)->SpeedX)
#define TURN(alien)         ((alien)->item.id)          // how fast it turns while it dives
#define DIVE_SPEED(alien)   ((alien)->Speed)
#define HOME_X(alien)       ((alien)->SpeedX)           // its place in the formation
#define HOME_Y(alien)       ((alien)->SpeedY)

static void Invaders_Update(sObject *game);
static void Invaders_CreateAliens(sFeckSprite *game);
static void Invaders_UpdateAliens(sObject *object);
static void Invaders_CreateRows(sFeckSprite *group);
static void Invaders_UpdateRowAlien(sObject *object);
static void Invaders_CreateCircles(sFeckSprite *group);
static void Invaders_UpdateCircleAlien(sObject *object);
static void Invaders_CreateDivers(sFeckSprite *group);
static void Invaders_UpdateDiver(sObject *object);
static void Invaders_Dive(sObject *object);
static void Invaders_CreateShip(sFeckSprite *game);
static void Invaders_UpdateShip(sObject *object);
static void Invaders_Shoot(sFeckSprite *ship);
static void Invaders_UpdateShot(sObject *object);

int g_invadersNextSpeed = ALIEN_SPEED;
sPool g_gamePool;

/* Starts the game on a layer, with a new "Game Pool" that no Pool_Term() frees. Returns the object at the top
   of the game. It also restarts g_randomSeed, which the whole program shares. Nothing here can hit the ship:
   the game lasts as long as the layer. */
void *Invaders_Create(sFeckLayer *layer) {
    sFeckSprite *game;

    Pool_Init(&g_gamePool, sizeof(sFeckSprite), GAME_MAX_SPRITES, "Game Pool");
    Random_SetSeed(GAME_SEED);
    game = Object_CreateChild(&g_gamePool, layer, layer);
    if (game) {
        GAME_PLACE_SPRITE(game, 0.0f, 0.0f, 20.0f, 20.0f);
        game->item.object.flags = 0;
        game->shadow = 0;
        game->level = 10;
        game->item.id = 0;
        game->item.object.life = OBJECT_FOREVER;
        game->item.object.update = Invaders_Update;
        Invaders_CreateAliens(game);
        Invaders_CreateShip(game);
    }
    return game;
}

/* Has the game, and all that is below it, deleted once its layer is going away. Until then it does nothing:
   the aliens and the ship update themselves. */
static void Invaders_Update(sObject *game) {
    sObject *parent = game->parent;

    if (parent->flags & OBJECT_DYING) {
        Game_DeleteChildren(game);
        game->life = 0;
    }
}

/* Deletes everything below an object. */
void Game_DeleteChildren(sObject *object) {
    sObject *child = object->children;

    while (child) {
        child->life = 0;
        if (child->children) {
            Game_DeleteChildren(child);
        }
        child = child->sibling;
    }
}

/* Creates the group that the aliens belong to, which is not drawn, with the first formation. It does not
   reset g_invadersNextSpeed: if an earlier game left it negative, they come down and turn after the first
   step of one. */
static void Invaders_CreateAliens(sFeckSprite *game) {
    sFeckSprite *group = Object_CreateChild(&g_gamePool, game, game);

    if (group) {
        GAME_PLACE_SPRITE(group, 0.0f, 0.0f, 20.0f, 20.0f);
        group->item.object.flags = 0;
        group->shadow = 0;
        SPEED(group) = ALIEN_SPEED;
        WAVE(group) = 0;
        group->item.object.life = OBJECT_FOREVER;
        group->item.object.update = Invaders_UpdateAliens;
        STEP(group) = 0.0f;
        PAUSE(group) = 0.0f;
        Invaders_CreateRows(group);
    }
}

/* Brings the next formation when there are no aliens left. */
static void Invaders_UpdateAliens(sObject *object) {
    sFeckSprite *group = (sFeckSprite *)object;

    if (!group->item.object.children) {
        if (PAUSE(group) == 0.0f) {
            group->item.object.y = 0.0f;
            WAVE(group)++;
            if (WAVE(group) >= NUM_WAVES) {
                WAVE(group) = 0;
            }
            switch (WAVE(group)) {
            case 0:
                Invaders_CreateRows(group);
                break;
            case 1:
                Invaders_CreateCircles(group);
                break;
            case 2:
                Invaders_CreateDivers(group);
                break;
            }
        }
    }
    if (PAUSE(group) != 0.0f) {
        PAUSE(group) -= 1.0f;
    }
    if (STEP(group) == 1.0f) {
        STEP(group) = 0.0f;
        if (PAUSE(group) == 0.0f) {
            PAUSE(group) = 5.0f;
        }
    }
}

/* Creates the first formation, four rows of twelve aliens. The one created last gets the turn, so that the
   one created first is the first to move. */
static void Invaders_CreateRows(sFeckSprite *group) {
    int count = 0;
    sFeckSprite *alien;
    int x, y;

    for (y = 0; y < ROWS_HEIGHT; y += 45) {
        for (x = 0; x < SCREEN_RIGHT; x += 50) {
            alien = Object_CreateChild(&g_gamePool, group, group);
            if (alien) {
                sPrimQuad *quad;

                GAME_PLACE_SPRITE(alien, x, y, ALIEN_SIZE, ALIEN_SIZE);
                alien->item.id = count;
                alien->item.object.flags = OBJECT_VISIBLE | OBJECT_RELATIVE | OBJECT_SPRITE;
                alien->shadow = 0;
                HAS_TURN(alien) = FALSE;
                alien->item.object.life = OBJECT_FOREVER;
                alien->item.object.update = Invaders_UpdateRowAlien;
                quad = &alien->quad;
                GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_PLAYER, GAME_COLOR);
                count++;
            }
        }
    }
    alien = (sFeckSprite *)group->item.object.children;
    if (alien) {
        HAS_TURN(alien) = TRUE;
    }
}

/* Looks for the shot in every frame, but moves only when the next alien of the list has the turn, and takes
   it. The last of the list also brings the formation down and turns it back, if an alien has come to an edge.
   When one is below the bottom, the whole formation goes back to the top. */
static void Invaders_UpdateRowAlien(sObject *object) {
    sFeckSprite *alien = (sFeckSprite *)object;
    sFeckSprite *group = (sFeckSprite *)alien->item.object.parent;
    int isLast = FALSE;
    sFeckSprite *next = (sFeckSprite *)alien->item.object.sibling;
    sFeckSprite *game;
    sFeckSprite *ship;
    sFeckSprite *shot;

    if (!next) {
        next = (sFeckSprite *)group->item.object.children;
        isLast = TRUE;
    }

    // The shot and the alien go if they touch. The ship is the first child of the game, the shot is its own.
    game = (sFeckSprite *)group->item.object.parent;
    ship = (sFeckSprite *)game->item.object.children;
    shot = (sFeckSprite *)ship->item.object.children;
    if (shot) {
        if (shot->item.object.life > 0) {
            if (alien->item.object.y + group->item.object.y + alien->item.height >= shot->item.object.y &&
                shot->item.object.y + shot->item.height >= alien->item.object.y + group->item.object.y) {
                if (alien->item.object.x + alien->item.width >= shot->item.object.x &&
                    shot->item.object.x + shot->item.width >= alien->item.object.x) {
                    shot->item.object.life = 0;
                    shot->item.object.flags = 0;
                    alien->item.object.life = 0;
                    alien->item.object.flags = 0;
                }
            }
        }
    }

    if (group->item.object.y + alien->item.object.y > SCREEN_BOTTOM) {
        group->item.object.y = 0.0f;
    }
    if (HAS_TURN(next) == TRUE) {
        alien->item.object.x += SPEED(group);
        if (alien->item.object.x <= 0.0f) {
            g_invadersNextSpeed = ALIEN_SPEED;
        } else if (alien->item.object.x >= SCREEN_RIGHT) {
            g_invadersNextSpeed = -ALIEN_SPEED;
        }
        if (alien->item.object.life) {
            HAS_TURN(next) = FALSE;
            HAS_TURN(alien) = TRUE;
        }
        if (isLast == TRUE) {
            STEP(group) = 1.0f;
            if (SPEED(group) != g_invadersNextSpeed) {
                SPEED(group) = g_invadersNextSpeed;
                group->item.object.y += 10.0f;
            }
        }
    }
}

/* Creates the second formation: a ring of six aliens, and round it one of twelve that goes the other way with
   twice the angle in each step. */
static void Invaders_CreateCircles(sFeckSprite *group) {
    sFeckSprite *alien;
    int circle;
    int i;

    for (circle = 1; circle < 3; circle++) {
        int count = 0;

        for (i = 0; i < circle * 6; i++) {
            alien = Object_CreateChild(&g_gamePool, group, group);
            if (alien) {
                sPrimQuad *quad;

                alien->item.object.z = 0.0f;
                alien->item.angle = 0;
                alien->item.offsetX = 0.0f;
                alien->item.offsetY = 0.0f;
                alien->item.offsetZ = 0.0f;
                alien->item.width = ALIEN_SIZE;
                alien->item.height = ALIEN_SIZE;
                ORBIT(alien) = count * (0x10000 / (circle * 6));
                alien->item.object.flags = OBJECT_VISIBLE | OBJECT_RELATIVE | OBJECT_SPRITE;
                alien->shadow = 0;
                HAS_TURN(alien) = FALSE;
                alien->item.object.life = OBJECT_FOREVER;
                alien->item.object.update = Invaders_UpdateCircleAlien;
                ORBIT_SPEED(alien) = 512.0f;
                RADIUS(alien) = 100.0f;
                if (!(circle & 1)) {
                    ORBIT_SPEED(alien) = -1024.0f;
                    RADIUS(alien) = 150.0f;
                }
                alien->item.object.x = Angle_Sin(ORBIT(alien)) * RADIUS(alien) + 300.0f;
                alien->item.object.y = 180.0f - Angle_Cos(ORBIT(alien)) * RADIUS(alien);
                quad = &alien->quad;
                GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_ALIEN, GAME_COLOR);
                count++;
            }
        }
    }
    alien = (sFeckSprite *)group->item.object.children;
    if (alien) {
        HAS_TURN(alien) = TRUE;
    }
}

/* Looks for the shot in every frame, but goes on round its ring only when the next alien of the list has the
   turn, and takes it. Nothing here changes g_invadersNextSpeed, so the rings come down once at most. */
static void Invaders_UpdateCircleAlien(sObject *object) {
    sFeckSprite *alien = (sFeckSprite *)object;
    sFeckSprite *group = (sFeckSprite *)alien->item.object.parent;
    int isLast = FALSE;
    sFeckSprite *next = (sFeckSprite *)alien->item.object.sibling;
    sFeckSprite *game;
    sFeckSprite *ship;
    sFeckSprite *shot;

    if (!next) {
        next = (sFeckSprite *)group->item.object.children;
        isLast = TRUE;
    }

    // The shot and the alien go if they touch. The ship is the first child of the game, the shot is its own.
    game = (sFeckSprite *)group->item.object.parent;
    ship = (sFeckSprite *)game->item.object.children;
    shot = (sFeckSprite *)ship->item.object.children;
    if (shot) {
        if (shot->item.object.life > 0) {
            if (alien->item.object.y + group->item.object.y + alien->item.height >= shot->item.object.y &&
                shot->item.object.y + shot->item.height >= alien->item.object.y + group->item.object.y) {
                if (alien->item.object.x + alien->item.width >= shot->item.object.x &&
                    shot->item.object.x + shot->item.width >= alien->item.object.x) {
                    shot->item.object.life = 0;
                    shot->item.object.flags = 0;
                    alien->item.object.life = 0;
                    alien->item.object.flags = 0;
                }
            }
        }
    }

    if (group->item.object.y + alien->item.object.y > SCREEN_BOTTOM) {
        group->item.object.y = 0.0f;
    }
    if (HAS_TURN(next) == TRUE) {
        ORBIT(alien) += (int)ORBIT_SPEED(alien);
        alien->item.object.x = Angle_Sin(ORBIT(alien)) * RADIUS(alien) + 300.0f;
        alien->item.object.y = 180.0f - Angle_Cos(ORBIT(alien)) * RADIUS(alien);
        if (alien->item.object.life) {
            HAS_TURN(next) = FALSE;
            HAS_TURN(alien) = TRUE;
        }
        if (isLast == TRUE) {
            STEP(group) = 1.0f;
            if (SPEED(group) != g_invadersNextSpeed) {
                SPEED(group) = g_invadersNextSpeed;
                group->item.object.y += 10.0f;
            }
        }
    }
}

/* Creates the third formation, four rows of twelve aliens that dive from time to time. */
static void Invaders_CreateDivers(sFeckSprite *group) {
    sFeckSprite *alien;
    int x, y;

    for (y = 0; y < ROWS_HEIGHT; y += 45) {
        for (x = 0; x < SCREEN_RIGHT; x += 50) {
            alien = Object_CreateChild(&g_gamePool, group, group);
            if (alien) {
                sPrimQuad *quad;

                GAME_PLACE_SPRITE(alien, x, y, ALIEN_SIZE, ALIEN_SIZE);
                alien->item.object.flags = OBJECT_VISIBLE | OBJECT_RELATIVE | OBJECT_SPRITE;
                alien->shadow = 0;
                HAS_TURN(alien) = FALSE;
                alien->item.object.life = OBJECT_FOREVER;
                alien->item.object.update = Invaders_UpdateDiver;
                HOME_X(alien) = x;
                HOME_Y(alien) = y;
                quad = &alien->quad;
                GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_ALIEN, GAME_COLOR);
            }
        }
    }
    alien = (sFeckSprite *)group->item.object.children;
    if (alien) {
        HAS_TURN(alien) = TRUE;
    }
}

/* Like the first formation, but from time to time an alien dives. */
static void Invaders_UpdateDiver(sObject *object) {
    sFeckSprite *alien = (sFeckSprite *)object;
    sFeckSprite *group = (sFeckSprite *)alien->item.object.parent;
    int isLast = FALSE;
    sFeckSprite *next = (sFeckSprite *)alien->item.object.sibling;
    sFeckSprite *game;
    sFeckSprite *ship;
    sFeckSprite *shot;

    if (!next) {
        next = (sFeckSprite *)group->item.object.children;
        isLast = TRUE;
    }

    // The shot and the alien go if they touch. The ship is the first child of the game, the shot is its own.
    game = (sFeckSprite *)group->item.object.parent;
    ship = (sFeckSprite *)game->item.object.children;
    shot = (sFeckSprite *)ship->item.object.children;
    if (shot) {
        if (shot->item.object.life > 0) {
            if (alien->item.object.y + group->item.object.y + alien->item.height >= shot->item.object.y &&
                shot->item.object.y + shot->item.height >= alien->item.object.y + group->item.object.y) {
                if (alien->item.object.x + alien->item.width >= shot->item.object.x &&
                    shot->item.object.x + shot->item.width >= alien->item.object.x) {
                    shot->item.object.life = 0;
                    shot->item.object.flags = 0;
                    alien->item.object.life = 0;
                    alien->item.object.flags = 0;
                }
            }
        }
    }

    if (group->item.object.y + alien->item.object.y > SCREEN_BOTTOM) {
        group->item.object.y = 0.0f;
    }
    if (HAS_TURN(next) == TRUE) {
        alien->item.object.x += SPEED(group);
        if (alien->item.object.x <= 0.0f) {
            g_invadersNextSpeed = ALIEN_SPEED;
        } else if (alien->item.object.x >= SCREEN_RIGHT) {
            g_invadersNextSpeed = -ALIEN_SPEED;
        }
        if (alien->item.object.life) {
            if (Random_GetFloat() < 0.05) {
                alien->item.object.update = Invaders_Dive;
                alien->item.object.flags &= ~OBJECT_RELATIVE;
                HOME_X(alien) = alien->item.object.x;
                HOME_Y(alien) = alien->item.object.y;
                DIVE_SPEED(alien) = 6.0f;
                if (alien->item.object.x < 300.0f) {
                    TURN(alien) = 1024;
                } else {
                    TURN(alien) = -1024;
                }
                alien->item.object.y += group->item.object.y;
            }
            HAS_TURN(next) = FALSE;
            HAS_TURN(alien) = TRUE;
        }
        if (isLast == TRUE) {
            STEP(group) = 1.0f;
            if (SPEED(group) != g_invadersNextSpeed) {
                SPEED(group) = g_invadersNextSpeed;
            }
        }
    }
}

/* Goes round until it heads down, then falls to the bottom and comes back to its place. */
static void Invaders_Dive(sObject *object) {
    sFeckSprite *alien = (sFeckSprite *)object;
    sFeckSprite *group = (sFeckSprite *)alien->item.object.parent;
    int isLast = FALSE;
    sFeckSprite *next = (sFeckSprite *)alien->item.object.sibling;
    sFeckSprite *game;
    sFeckSprite *ship;
    sFeckSprite *shot;

    if (!next) {
        next = (sFeckSprite *)group->item.object.children;
        isLast = TRUE;
    }

    // The shot and the alien go if they touch. The ship is the first child of the game, the shot is its own.
    game = (sFeckSprite *)group->item.object.parent;
    ship = (sFeckSprite *)game->item.object.children;
    shot = (sFeckSprite *)ship->item.object.children;
    if (shot) {
        if (shot->item.object.life > 0) {
            if (alien->item.object.y + group->item.object.y + alien->item.height >= shot->item.object.y &&
                shot->item.object.y + shot->item.height >= alien->item.object.y + group->item.object.y) {
                if (alien->item.object.x + alien->item.width >= shot->item.object.x &&
                    shot->item.object.x + shot->item.width >= alien->item.object.x) {
                    shot->item.object.life = 0;
                    shot->item.object.flags = 0;
                    alien->item.object.life = 0;
                    alien->item.object.flags = 0;
                }
            }
        }
    }

    if (alien->item.angle != 0x8000) {
        alien->item.angle += TURN(alien);
    } else if (Random_GetFloat() < 0.005) {
        alien->item.angle += TURN(alien);
    }
    alien->item.object.x += Angle_Sin(alien->item.angle) * DIVE_SPEED(alien);
    alien->item.object.y -= Angle_Cos(alien->item.angle) * DIVE_SPEED(alien);
    if (alien->item.object.y > SCREEN_BOTTOM) {
        alien->item.object.x = HOME_X(alien);
        alien->item.object.y = HOME_Y(alien);
        // BUG: `|=` was probably meant, as HOME_Y is from the place of the group. The flag is clear already.
        // It does not show while the group is at 0.
        alien->item.object.flags &= ~OBJECT_RELATIVE;
        alien->item.object.update = Invaders_UpdateDiver;
        alien->item.angle = 0;
    }
    if (HAS_TURN(next) == TRUE) {
        HOME_X(alien) += SPEED(group);
        if (HOME_X(alien) <= 0.0f) {
            g_invadersNextSpeed = ALIEN_SPEED;
        } else if (HOME_X(alien) >= SCREEN_RIGHT) {
            g_invadersNextSpeed = -ALIEN_SPEED;
        }
        if (alien->item.object.life) {
            HAS_TURN(next) = FALSE;
            HAS_TURN(alien) = TRUE;
        }
        if (isLast == TRUE) {
            STEP(group) = 1.0f;
            if (SPEED(group) != g_invadersNextSpeed) {
                SPEED(group) = g_invadersNextSpeed;
            }
        }
    }
}

/* Creates the ship at the bottom of the screen. It must be the last child that the game gets:
   the aliens take the first of the list as the ship, when they look for its shot. */
static void Invaders_CreateShip(sFeckSprite *game) {
    sFeckSprite *ship = Object_CreateChild(&g_gamePool, game, game);

    if (ship) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(ship, 300.0f, SCREEN_BOTTOM, 40.0f, 40.0f);
        ship->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        ship->shadow = 0;
        ship->level = 0;
        ship->item.object.life = OBJECT_FOREVER;
        ship->item.object.update = Invaders_UpdateShip;
        quad = &ship->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_PLAYER, GAME_COLOR);
    }
}

/* The first controller moves the ship, and CROSS shoots if there is no shot in the air. Nothing stops the
   ship at the edges of the screen. */
static void Invaders_UpdateShip(sObject *object) {
    sFeckSprite *ship = (sFeckSprite *)object;
    sMenuInput *pad = &g_menuPads[0];

    if (pad->held & (MENU_LEFT | MENU_STICK_LEFT | MENU_STICK2_LEFT)) {
        ship->item.object.x -= SHIP_SPEED;
    }
    if (pad->held & (MENU_RIGHT | MENU_STICK_RIGHT | MENU_STICK2_RIGHT)) {
        ship->item.object.x += SHIP_SPEED;
    }
    if (pad->pressed & MENU_CROSS) {
        if (!ship->item.object.children) {
            Invaders_Shoot(ship);
        }
    }
}

/* Creates a shot over the ship, as its child. It lasts for 50 frames at most. The caller sees to it that
   there is only one. */
static void Invaders_Shoot(sFeckSprite *ship) {
    sFeckSprite *shot = Object_CreateChild(&g_gamePool, ship, ship);

    if (shot) {
        sPrimQuad *quad;

        GAME_PLACE_SPRITE(shot, ship->item.object.x + ship->item.width * 0.5f, ship->item.object.y - 10.0f,
                          4.0f, 10.0f);
        shot->item.object.flags = OBJECT_VISIBLE | OBJECT_SPRITE;
        shot->shadow = 0;
        shot->level = 0;
        shot->item.object.life = 50;
        shot->item.object.update = Invaders_UpdateShot;
        quad = &shot->quad;
        GAME_SET_UP_QUAD(quad, GS_STATE_OPAQUE, TEX_GAME_PLAYER, GAME_COLOR);
    }
}

static void Invaders_UpdateShot(sObject *object) {
    sFeckSprite *shot = (sFeckSprite *)object;

    shot->item.object.y -= 8.0f;
}
