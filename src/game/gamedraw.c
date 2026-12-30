// gamedraw.c -- draws what is on the court: the level, the players, the balls, and what is for debugging
//
// Names are invented unless noted. g_switches says what to show: most of it is for debugging.

#include "accessory.h"
#include "ball.h"
#include "bb.h"
#include "camera.h"
#include "cameras.h"
#include "cheat.h"
#include "cloth.h"
#include "common.h"
#include "court.h"
#include "crowd.h"
#include "dma.h"
#include "dsv.h"
#include "effect.h"
#include "fnt.h"
#include "game.h"
#include "gamedraw.h"
#include "house.h"
#include "icecourt.h"
#include "light.h"
#include "marks.h"
#include "mat.h"
#include "nerd.h"
#include "planim.h"
#include "player.h"
#include "plhold.h"
#include "plserve.h"
#include "prim.h"
#include "quat.h"
#include "rdr.h"
#include "resdata.h"
#include "sand.h"
#include "setup.h"
#include "shape.h"
#include "sound.h"
#include "subskel.h"
#include "texture.h"
#include "vbpart.h"
#include "vec.h"

#define HALF_TURNS          (SHAPE_FLAG_EVEN | SHAPE_FLAG_ODD)

#define ANGLE_90            16383

#define PRIMS_MAX_SIZE      0x4000              // more than a part has: the next triangle starts one
#define SUN_RADIUS          30.0f

static void GameDraw_FinishTriangles(sPrims *prims, u32 half);
static int  GameDraw_IsWaterShown(void);
static void GameDraw_Shadows(void);
static void GameDraw_Cloths(void);
static void GameDraw_Net(void);
static void GameDraw_VBSkins(void);
static void GameDraw_Level(void);
static void GameDraw_Water(void);
static void GameDraw_Players(void);
static void GameDraw_SubGame(void);
static void GameDraw_Nerds(void);
static void GameDraw_Zones(void);
static void Lights_GetColors(sVec3 *colors);
static void GameDraw_PlayerParts(sPlayer *player);
static void GameDraw_PlayerParticles(sPlayer *player);
static void GameDraw_Balls(void);
static void GameDraw_HideBallPowers(void);
static void GameDraw_AnimObjects(void);
static void GameDraw_Umpire(void);
static void GameDraw_Stats(void);
static void GameDraw_Strength(void);
static void LevelSounds_Draw(void);

sVec3 g_defaultLights[MAX_LIGHTS] = {
    { 117.0f, 100.0f, 100.0f },
    { 58.5f, 50.0f, 50.0f },
    { 105.0f, 59.0f, 59.0f },
    { 57.0f, 47.0f, 47.0f }
};
sVec3 g_lightDirection = { 1187.54126f, -8742.47754f, 11133.9609f };
sVec3 g_sunPosition = { -11.8754129f, 87.4247742f, -111.33961f };
sSun g_sun = { { 0 } };
sCamera gGameRdrCam = { { 0 } };

/* Does something that the level has show now? `flags` are SHOW_... */
static inline int Level_IsShown(u32 flags) {
    int isShown = FALSE;

    if (flags & SHOW_HOUSE_PARTS) {
        if (flags & g_switches.houseParts) {
            isShown = TRUE;
        }
    } else if (g_switches.isOnCourt) {
        int isHidden = flags & SHOW_NOT_ON_COURT;

        if (!isHidden || (flags & SHOW_ONLY_ON_COURT)) {
            isShown = TRUE;
        }
    } else if (!(flags & SHOW_ONLY_ON_COURT)) {
        isShown = TRUE;
    }
    return isShown;
}

/* Sets the camera and the lights. */
void GameDraw_Init(void) {
    g_rdr.lights->colors[LIGHT_AMBIENT].x = 51.2f;
    g_rdr.lights->colors[LIGHT_AMBIENT].y = 51.2f;
    g_rdr.lights->colors[LIGHT_AMBIENT].z = 57.6f;
    Vec3_NormalizeFast(&g_lightDirection);
    Camera_Init(&gGameRdrCam);
    Camera_Use(&gGameRdrCam);
    {
        sVec3 direction = { -g_lightDirection.x, -g_lightDirection.y, -g_lightDirection.z };

        Rdr_LightSet(0, &direction, 127, 120, 100);
        Rdr_LightSet(1, &g_lightDirection, 64, 60, 50);
        Vec3_Copy(&g_sun.position, &g_sunPosition);
        Vec3_Copy(&g_sun.direction, &g_lightDirection);
        g_sun.red = 127.0f;
        g_sun.green = 120.0f;
        g_sun.blue = 100.0f;
    }
}

/* Gives the colour of what no light reaches. Nothing calls it. */
void Lights_GetAmbient(u32 *red, u32 *green, u32 *blue) {
    *red = g_rdr.lights->colors[LIGHT_AMBIENT].x;
    *green = g_rdr.lights->colors[LIGHT_AMBIENT].y;
    *blue = g_rdr.lights->colors[LIGHT_AMBIENT].z;
}

/* Sets the colour of what no light reaches. Nothing calls it. */
void Lights_SetAmbient(u32 red, u32 green, u32 blue) {
    g_rdr.lights->colors[LIGHT_AMBIENT].x = red;
    g_rdr.lights->colors[LIGHT_AMBIENT].y = green;
    g_rdr.lights->colors[LIGHT_AMBIENT].z = blue;
}

/* Draws everything of a game. */
void GameDraw_Draw(void) {
    sPrims *prims = &gRdrPrimBufMgr;
    u32 half = g_rdr.frame & 1;
    int isIceCourt = FALSE;                 // is it what is loaded? The sub game is not asked
    u32 i;

    g_switches.houseParts = 1;
    if (g_setup.levelArchive == LEVEL_ICE_COURT) {
        isIceCourt = TRUE;
    }
    if (g_rdr.frame == 0) {
        return;
    }
    Lights_SetColors(gVBResMgr.levelStats->lights);
    Camera_Use(&gGameRdrCam);
    if (GameDraw_IsWaterShown()) {
        GameDraw_Water();
    }
    if ((g_game.shown & GAME_SHOWS_SAND) && g_switches.showSand) {
        Sand_Draw();
    }
    GameDraw_Level();
    if (!isIceCourt) {
        GameDraw_FinishTriangles(prims, half);
    }
    GameDraw_Cloths();
    if (g_switches.showAllShapes) {
        GameDraw_VBSkins();
    }
    GameDraw_SubGame();
    if (isIceCourt) {
        GameDraw_FinishTriangles(prims, half);
    }
    if (gDrawChars) {
        if (g_switches.showShadows) {
            GameDraw_Shadows();
        }
        if (g_game.subGame == SUB_GAME_TUT_MOVE) {
            GameDraw_HideBallPowers();
        } else if (g_switches.showBalls) {
            GameDraw_Balls();
        }
        GameDraw_Players();
        GameDraw_Umpire();
        if (!(g_game.flags & GAME_PAUSE) && (g_game.shown & GAME_SHOWS_MARKS) && g_switches.showMarks) {
            Marks_DrawHeads();
        }
    } else {
        GameDraw_HideBallPowers();
    }
    GameDraw_AnimObjects();
    if (g_switches.showCrowd) {
        Crowd_Draw(&gGameRdrCam.pos, &gGameRdrCam.rot);
    }
    for (i = 0; i < gVBResMgr.numSprites; i++) {
        Bb_Draw(gVBResMgr.sprites[i], &g_mat33Identity, &g_vec3Zero);
    }
    if (g_switches.showSounds) {
        LevelSounds_Draw();
    }
    if (!(g_cheats & CHEAT_HOT)) {
        if (g_switches.showSun && gVBResMgr.levelStats->hasSun) {
            Flare_Draw(&g_sun.position, SUN_RADIUS, 1.0f);
        }
    } else {
        Flare_Draw(&g_balls[0].position, SUN_RADIUS, 0.4f);
    }
    GameDraw_Net();
}

/* Draws the triangles that there are until now, with the marks on the sand, and starts anew. */
static void GameDraw_FinishTriangles(sPrims *prims, u32 half) {
    if (gDrawChars && !(g_game.flags & GAME_PAUSE) && (g_game.shown & GAME_SHOWS_MARKS)
        && g_switches.showMarks && !(g_cheats & CHEAT_WHINE)) {
        Marks_Draw();
    }
    Prim_DrawTriangles();
    Prim_ResetShape(&prims->opaque[half]);
    prims->opaqueSize[half] = PRIMS_MAX_SIZE;
    prims->triangleTexture = NULL;
}

/* Is the water drawn with the level? While the game is on the court, only in the levels that ask for it
   there, and never without `showWater`. The beach house does not ask. */
static int GameDraw_IsWaterShown(void) {
    if (g_switches.isOnCourt) {
        return gVBResMgr.levelStats->isWaterOnCourt && g_switches.showWater;
    }
    return g_switches.showWater;
}

/* Draws the beach house, or the part of it that g_switches.houseParts says. */
void GameDraw_DrawHouse(void) {
    GameDraw_Water();
    GameDraw_Level();
    GameDraw_Cloths();
    GameDraw_AnimObjects();
    if (g_switches.houseParts == 2) {           // of the first view, the only one with the sun
        Flare_Draw(&g_sun.position, SUN_RADIUS, 1.0f);
    }
    GameDraw_Net();
}

/* Nothing calls it. (prototype name) */
void VB_World_Render_poolparty(void) {
    g_switches.houseParts = 1;
    GameDraw_Water();
    GameDraw_Level();
    GameDraw_Cloths();
    GameDraw_AnimObjects();
}

/* Draws the credits over a level. */
void GameDraw_DrawCredits(u32 time) {
    g_switches.houseParts = 1;
    GameDraw_Water();
    GameDraw_Level();
    GameDraw_Cloths();
    GameDraw_AnimObjects();
    Sand_Draw();
    Credits_Draw(time);
}

/* Draws the shadows of the balls and of the players. */
static void GameDraw_Shadows(void) {
    u32 i;

    Camera_Use(&gGameRdrCam);
    Dsv_Begin();
    for (i = 0; i < MAX_BALLS; i++) {
        if (g_balls[i].flags & BALL_ENABLED) {
            Dsv_Draw(g_balls[0].shadow, &g_mat33Identity, &g_balls[i].position, &g_sun.position);
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            Dsv_DrawSkinned(player->shadow, player->anim.pose, player->skel, &g_sun.position);
        }
    }
    Dsv_End();
}

/* Draws the cloths of the level, but not the net. They are lit in turns. */
static void GameDraw_Cloths(void) {
    u32 numCloths = gVBResMgr.levelArchives[LEVEL_CLOTHS].numFiles / 2;
    u32 numLit = 0;
    u32 i;

    Camera_Use(&gGameRdrCam);
    g_rdr.clothTexGenOn = !g_switches.isOnCourt;
    for (i = 0; i < numCloths; i++) {
        if ((i == 0 && g_switches.showNetParticles)
            || (g_switches.showClothParticles && (gVBResMgr.cloths[i]->particles->flags & VBPART_SWAY_Y))) {
            VBPart_Draw(gVBResMgr.cloths[i]->particles);
        }
        if (g_switches.showCloths || i == 0) {
            sCloth *cloth = gVBResMgr.cloths[i];
            int isShown;

            if (cloth->flags & CLOTH_FLAG_LIT) {
                cloth->flags &= ~(CLOTH_FLAG_EVEN | CLOTH_FLAG_ODD);
                if (numLit & 1) {
                    cloth->flags |= CLOTH_FLAG_ODD;
                } else {
                    cloth->flags |= CLOTH_FLAG_EVEN;
                }
                numLit++;
            }
            isShown = Level_IsShown(gVBResMgr.clothFlags[i]);
            if (!(cloth->particles->flags & VBPART_SWAY_X) && isShown) {
                Cloth_Draw(cloth, &g_vec3Zero);
            }
        }
    }
}

/* Draws the net, after everything else. */
static void GameDraw_Net(void) {
    u32 numCloths = gVBResMgr.levelArchives[LEVEL_CLOTHS].numFiles / 2;
    u32 i;

    Camera_Use(&gGameRdrCam);
    g_rdr.clothTexGenOn = !g_switches.isOnCourt;
    for (i = 0; i < numCloths; i++) {
        if (g_switches.showCloths || i == 0) {
            sCloth *cloth = gVBResMgr.cloths[i];

            if ((cloth->particles->flags & VBPART_SWAY_X) && g_switches.showNet
                && (g_game.shown & GAME_SHOWS_NET)) {
                Cloth_Draw(cloth, &g_vec3Zero);
            }
        }
    }
}

/* Draws the trees and the like. */
static void GameDraw_VBSkins(void) {
    u32 numSkins = gVBResMgr.levelArchives[LEVEL_TREES].numFiles / 4;
    u32 i;

    for (i = 0; i < numSkins; i++) {
        if (g_switches.isOnCourt) {
            if (!(gVBResMgr.vbSkinFlags[i] & SHOW_NOT_ON_COURT)
                || (gVBResMgr.vbSkinFlags[i] & SHOW_ONLY_ON_COURT)) {
                VBSkin_Draw(gVBResMgr.vbSkins[i], FALSE);
            }
        } else if (!(gVBResMgr.vbSkinFlags[i] & SHOW_ONLY_ON_COURT)) {
            VBSkin_Draw(gVBResMgr.vbSkins[i], FALSE);
        }
    }
}

/* Empty, in the prototype too, and nothing calls it. (prototype name) */
void VB_World_RenderSkyShapes(void) {
}

/* Draws the court and the shapes of the level, and writes what `showStats` and `showStrength` ask for. */
static void GameDraw_Level(void) {
    u32 i;

    Camera_Use(&gGameRdrCam);
    if (g_switches.showCourt) {
        Court_DrawBowlsArea();
        Court_DrawCourt();
    }
    if (g_switches.showShapes) {
        for (i = 0; i < gVBResMgr.numShapes; i++) {
            if (i == 0 || g_switches.showAllShapes) {
                if (gVBResMgr.shapeFlags[i] & SHOW_HOUSE_PARTS) {
                    if (gVBResMgr.shapeFlags[i] & g_switches.houseParts) {
                        Rdr_ShapeRender(gVBResMgr.shapes[i], &g_mat33Identity, &g_vec3Zero);
                    }
                } else if (g_switches.isOnCourt) {
                    if (!(gVBResMgr.shapeFlags[i] & SHOW_NOT_ON_COURT)
                        || (gVBResMgr.shapeFlags[i] & SHOW_ONLY_ON_COURT)) {
                        Rdr_ShapeRender(gVBResMgr.shapes[i], &g_mat33Identity, &g_vec3Zero);
                    }
                } else if (!(gVBResMgr.shapeFlags[i] & SHOW_ONLY_ON_COURT)) {
                    Rdr_ShapeRender(gVBResMgr.shapes[i], &g_mat33Identity, &g_vec3Zero);
                }
            }
            if (g_switches.showShapeSpheres) {
                Prim_AddSphere(&g_vec3Zero, gVBResMgr.shapes[i]->radius, Color_Pack(255, 255, 0, 0));
            }
        }
    }
    if (g_switches.showLitShapes) {
        for (i = 0; i < gVBResMgr.levelArchives[LEVEL_LIT_SHAPES].numFiles; i++) {
            if (g_switches.showAllShapes) {
                sShape *shape = gVBResMgr.litShapes[i];

                shape->flags &= ~HALF_TURNS;
                if (i & 1) {
                    shape->flags |= SHAPE_FLAG_ODD;
                } else {
                    shape->flags |= SHAPE_FLAG_EVEN;
                }
                // BUG: the parts of the house are tested in the flags of another array
                if (gVBResMgr.reflectedFlags[i] & SHOW_HOUSE_PARTS) {
                    if (gVBResMgr.litShapeFlags[i] & g_switches.houseParts) {
                        Rdr_ShapeRender(shape, &g_mat33Identity, &g_vec3Zero);
                    }
                } else if (g_switches.isOnCourt) {
                    if (!(gVBResMgr.litShapeFlags[i] & SHOW_NOT_ON_COURT)
                        || (gVBResMgr.litShapeFlags[i] & SHOW_ONLY_ON_COURT)) {
                        Rdr_ShapeRender(shape, &g_mat33Identity, &g_vec3Zero);
                    }
                } else if (!(gVBResMgr.litShapeFlags[i] & SHOW_ONLY_ON_COURT)) {
                    Rdr_ShapeRender(shape, &g_mat33Identity, &g_vec3Zero);
                }
            }
            if (g_switches.showLitShapeSpheres) {
                Prim_AddSphere(&g_vec3Zero, gVBResMgr.litShapes[i]->radius, Color_Pack(255, 255, 0, 0));
            }
        }
    }
    if (g_switches.showStats) {
        GameDraw_Stats();
    }
    if (g_switches.showStrength) {
        GameDraw_Strength();
    }
}

#define REFLECTION_FORMAT   SCE_GS_PSMCT16S

sRdrFxColor gLightCol = { 255, 235, 202, 255 };  // nothing uses it, as in the prototype (prototype name)
u32 gSkinFlags = 0;                              // nor does anything use this one (prototype name)
static u32 s_reflectionSize = 256;             // width and height of the texture of the reflection

/* Draws what the water reflects to a texture, the texture where the water is, and the water over it. */
static void GameDraw_Water(void) {
    sRdr *rdr = &g_rdr;
    sDmaList *list = &rdr->dmaList;
    u32 half = rdr->frame & 1;
    sCamera *camera = g_camera;
    u32 i;

    Camera_Use(&gGameRdrCam);
    if ((gVBResMgr.levelArchives[LEVEL_REFLECTED].numFiles
         || gVBResMgr.levelArchives[LEVEL_REFLECTED_LIT].numFiles)
        && gVBResMgr.levelArchives[LEVEL_WATERS].numFiles) {
        u32 size = s_reflectionSize;
        sCamera squareCamera;
        sVec3 corners[4];
        sVec3 screen[4];
        u8 oldAlphaRef;
        sShape *water;
        f32 top;
        f32 bottom;

        Rdr_RenTexStartAll(4, size, size);
        DrawTex_Begin(REFLECTION_FORMAT, size, size, 2, 0, TRUE, 0, 0, 0, 0);
        Camera_SetSquareLens(&squareCamera, 0.01f, 100000.0f, g_camera->lens.fovX, g_camera->lens.fovY, size);
        Camera_SetTransform(&squareCamera, &g_camera->rot, &g_camera->pos);
        Camera_Use(&squareCamera);
        for (i = 0; i < gVBResMgr.numReflectedShapes; i++) {
            if (i == 0 || g_switches.showAllShapes) {
                if (gVBResMgr.reflectedFlags[i] & SHOW_HOUSE_PARTS) {
                    if (gVBResMgr.reflectedFlags[i] & g_switches.houseParts) {
                        Rdr_ShapeRender(gVBResMgr.reflectedShapes[i], &g_mat33Identity, &g_vec3Zero);
                    }
                } else if (g_switches.isOnCourt) {
                    if (!(gVBResMgr.reflectedFlags[i] & SHOW_NOT_ON_COURT)
                        || (gVBResMgr.reflectedFlags[i] & SHOW_ONLY_ON_COURT)) {
                        Rdr_ShapeRender(gVBResMgr.reflectedShapes[i], &g_mat33Identity, &g_vec3Zero);
                    }
                } else if (!(gVBResMgr.reflectedFlags[i] & SHOW_ONLY_ON_COURT)) {
                    Rdr_ShapeRender(gVBResMgr.reflectedShapes[i], &g_mat33Identity, &g_vec3Zero);
                }
            }
        }
        for (i = 0; i < gVBResMgr.numReflectedSprites; i++) {
            if (g_switches.showAllShapes) {
                Bb_Draw(gVBResMgr.reflectedSprites[i], &g_mat33Identity, &g_vec3Zero);
            }
        }
        DrawTex_End();
        Rdr_RenTexEndAll();
        Camera_Use(camera);
        oldAlphaRef = g_rdr.alphaRef;
        g_rdr.alphaRef = 0x6f;
        water = gVBResMgr.waters[0];
        Vec3_Set(&corners[0], water->boxMin.x, water->boxMin.y, water->boxMin.z);
        Vec3_Set(&corners[1], water->boxMin.x, water->boxMin.y, water->boxMax.z);
        Vec3_Set(&corners[2], water->boxMax.x, water->boxMin.y, water->boxMax.z);
        Vec3_Set(&corners[3], water->boxMax.x, water->boxMin.y, water->boxMin.z);
        for (i = 0; i < 4; i++) {
            Camera_Project(&screen[i], &corners[i]);
        }
        bottom = 0.0f;
        top = g_rdr.drawHt;
        // The rows of the screen that the water covers. Camera_Project() gives a z of -2 to a corner far out
        // of the screen, which counts all the same, and of -1 to one behind the camera or nearer than nearZ:
        // the water then goes down to the bottom of the screen. Sic: the first two arms are the same.
        for (i = 0; i < 4; i++) {
            if (screen[i].z > 0.0f) {
                if (screen[i].y < top) {
                    top = screen[i].y;
                }
                if (screen[i].y > bottom) {
                    bottom = screen[i].y;
                }
            } else if (screen[i].z < -1.1f) {
                if (screen[i].y < top) {
                    top = screen[i].y;
                }
                if (screen[i].y > bottom) {
                    bottom = screen[i].y;
                }
            } else {
                bottom = g_rdr.drawHt;
            }
        }
        top = MAX(top, 0.0f);
        bottom = MIN(bottom, (f32)g_rdr.drawHt);
        if (top <= g_rdr.drawHt && bottom >= 0.0f && top < bottom) {
            sQword *packet = &rdr->gsPackets[half][rdr->numGsQwords[half]];
            u32 qwc = Rdr_GifFSWaterRipple(packet->data, &gRdrRenTexMgr.texture,
                                           Color_FromBytes(255, 255, 255, 255), top, bottom, 0.0f, 0.0f,
                                           gVBResMgr.levelStats->waveHeight);

            Dma_AddDirect(list, packet, qwc);
            rdr->numGsQwords[half] += qwc;
        }
        g_rdr.alphaRef = oldAlphaRef;
        for (i = 0; i < gVBResMgr.levelArchives[LEVEL_WATERS].numFiles; i++) {
            if (g_switches.showAllShapes) {
                Rdr_ShapeRender(gVBResMgr.waters[i], &g_mat33Identity, &g_vec3Zero);
            }
        }
    }
}

/* Draws the players, each with the lights of his own, and what one may hold. */
static void GameDraw_Players(void) {
    sVec3 lights[MAX_LIGHTS];
    u32 i = 0;

    Camera_Use(&gGameRdrCam);
    Lights_GetColors(lights);
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            if (g_switches.showPlayers) {
                u32 j;

                Lights_SetColors(player->character->lights);
                Effect_UpdatePlayer(player, g_game.time);
                for (j = 0; j < 2; j++) {
                    sSkin *skin = player->skins[j];

                    skin->flags &= ~HALF_TURNS;
                    if (i & 1) {
                        skin->flags |= SHAPE_FLAG_ODD;
                    } else {
                        skin->flags |= SHAPE_FLAG_EVEN;
                    }
                }
                VB_Plyr_Render(player);
                Player_DrawAccessories(player);
                if (player->heldShape < HELD_SHAPE_NONE
                    && (gVBExtraBoneInfo[player->index].flags & HOLD_ACTIVE)) {
                    sVec3 position;
                    sMat33 rotation;

                    Vec3_Copy(&position, &gVBExtraBoneInfo[player->index].pos);
                    Mat33_Copy(&rotation,
                               &player->anim.pose->rot[gVBExtraBoneInfo[player->index].bone]);
                    Rdr_ShapeRender(gVBResMgr.heldShapes[player->heldShape], &rotation, &position);
                }
            }
            GameDraw_PlayerParts(player);
        }
    }
    Lights_SetColors(lights);
}

/* Draws what only a sub game has. Without one, the shapes that show only behind the credits, and the ice
   court if it is what is loaded. */
static void GameDraw_SubGame(void) {
    u32 i;

    if (g_game.subGame != SUB_GAME_NONE) {
        if (g_game.subGame == SUB_GAME_BEACH_BOWLS) {
            Rdr_ShapeRender(g_bowls.court, &g_mat33Identity, &g_vec3Zero);
        }
        if (g_game.subGame == SUB_GAME_MATCH) {
            IceCourt_Draw();
        }
        if (g_game.subGame == SUB_GAME_NERD_SMASH) {
            GameDraw_Nerds();
        }
        GameDraw_Zones();
    } else {
        if (g_setup.levelArchive == LEVEL_CREDITS) {
            for (i = gVBResMgr.numShapes; i < gVBResMgr.numShapes + gVBResMgr.numExtraShapes; i++) {
                Rdr_ShapeRender(gVBResMgr.shapes[i], &g_mat33Identity, &g_vec3Zero);
            }
        }
        if (g_setup.levelArchive == LEVEL_ICE_COURT) {
            IceCourt_Draw();
        }
    }
}

/* Draws the nerds for which Nerd_IsOut() holds: those that rise, are out, sink or were hit. */
static void GameDraw_Nerds(void) {
    u32 i;

    for (i = 0; i < NUM_NERDS; i++) {
        sNerd *nerd = &g_nerds[i];

        if (Nerd_IsOut(nerd)) {
            sAnimObject *object = nerd->object;

            if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
                sAnimObjectShape *shape = object->shape;
                sMat33 rotation;
                sMat33 whole;
                sVec3 position;

                Mat33_FromQuat(&rotation, &shape->rotation->value);
                Vec3_Add(&position, &shape->position->value, &shape->pos);
                Mat33_Mul(&whole, &rotation, &shape->rot);
                Rdr_ShapeRender(shape->shape, &whole, &position);
            }
            if (object->flags & ANIM_OBJECT_HAS_SKIN) {
                Skin_Draw(object->skinned->skin, &object->skinned->pose, object->skinned->skel);
            }
        }
    }
}

/* Draws the targets of the training. */
static void GameDraw_Zones(void) {
    sZone *zones[2];
    u32 numZones;
    u32 i;

    switch (g_game.subGame) {
    case SUB_GAME_TUT_SERVE:
        zones[0] = &g_tutServe.zone;
        numZones = 1;
        break;

    case SUB_GAME_TUT_MOVE:
        zones[0] = &g_tutMove.zone;
        numZones = 1;
        break;

    case SUB_GAME_TUT_SET:
        zones[0] = &g_tutSet.zone;
        numZones = 1;
        break;

    case SUB_GAME_TUT_ATTACK:
        zones[0] = &g_tutAttack.zone;
        zones[1] = &g_tutAttack.otherZone;
        numZones = 2;
        break;

    case SUB_GAME_TUT_BLOCK:
        zones[0] = &g_tutBlock.zone;
        numZones = 1;
        break;

    default:
        return;
    }
    for (i = 0; i < numZones; i++) {
        sZone *zone = zones[i];

        if (zone->kind != -1 && zone->state != ZONE_HIDDEN) {
            if (zone->picture) {
                Rdr_ShapeRender(zone->picture, &zone->rotation, &zone->position);
            }
        }
    }
}

/* Copies the colours of all the lights, the ambient one too. `colors` has room for MAX_LIGHTS. */
static void Lights_GetColors(sVec3 *colors) {
    sLights *lights = g_rdr.lights;

    memcpy(colors, lights->colors, sizeof(lights->colors));
}

/* Changes the colours of all the lights, the ambient one too. `colors` has MAX_LIGHTS of them. */
void Lights_SetColors(const sVec3 *colors) {
    sLights *lights = g_rdr.lights;

    memcpy(lights->colors, colors, sizeof(lights->colors));
}

/* Draws what the developers looked at of a player. */
static void GameDraw_PlayerParts(sPlayer *player) {
    if (g_switches.showPlayerParticles) {
        GameDraw_PlayerParticles(player);
    }
    if (g_switches.showHittable) {
        if (Ball_MayHit(&g_balls[0], player)) {
            Prim_AddSphere(&player->position, g_balls[0].rad, Color_Pack(127, 0, 127, 0));
        } else {
            Prim_AddSphere(&player->position, g_balls[0].rad, Color_Pack(127, 127, 0, 0));
        }
    }
    if (g_switches.showSkeletons) {
        Prim_AddSkeleton(player->skel, player->anim.pose, Color_Pack(255, 255, 0, 0));
    }
    if (g_switches.showBodies) {
        Body_Draw(&player->body, player->skins[0]->radius + g_balls[0].rad, Color_Pack(255, 0, 255, 0));
    }
    if (g_switches.showPlayerSpheres) {
        Prim_AddSphere(&player->anim.pose->pos[0], player->skins[0]->radius, Color_Pack(255, 255, 0, 0));
    }
    if (g_switches.anm_ExtSkel) {
        Prim_AddSkeleton(player->pExtSkl, player->anim.pose, Color_Pack(255, 255, 0, 0));
    }
    if (g_switches.col2DSphere) {
        VB_Plyr_DrawColSphere(player);
    }
    if (g_switches.anm_StartPos) {
        Prim_AddSphere(&player->anim.layers[0].position, g_balls[0].rad, Color_Pack(127, 0, 0, 127));
    }
    if (g_switches.anm_CurPos) {
        Prim_AddSphere(&player->position, g_balls[0].rad, Color_Pack(127, 0, 127, 0));
    }
    if (g_switches.anm_IdlePos) {
        Prim_AddSphere(&gVBPlyrHit[player->index].dbgIdleStartPos, g_balls[0].rad,
                       Color_Pack(255, 255, 255, 0));
    }
    if (g_switches.anm_PlyrHitPos) {
        Prim_AddSphere(&gVBPlyrHit[player->index].hitPos, g_balls[0].rad, Color_Pack(255, 255, 255, 255));
    }
    if (g_switches.anm_BlendPos) {
        if (PlayerAnim_IsChanging(&player->anim, g_game.nextSetTime)) {
            Prim_AddSphere(&player->anim.layers[1].position, g_balls[0].rad, Color_Pack(127, 127, 0, 0));
        }
    }
    if (g_switches.showHands) {
        u32 hitTime = gVBPlyrHit[player->index].predictedHitTime;

        if (g_game.time > hitTime + 21 && g_game.time < hitTime + 27) {
            Prim_AddSphere(&player->anim.pose->pos[player->leftHand], g_balls[0].rad,
                           Color_Pack(127, 0, 127, 0));
            Prim_AddSphere(&player->anim.pose->pos[player->rightHand], g_balls[0].rad,
                           Color_Pack(127, 0, 127, 0));
        } else {
            Prim_AddSphere(&player->anim.pose->pos[player->leftHand], g_balls[0].rad,
                           Color_Pack(127, 127, 0, 0));
            Prim_AddSphere(&player->anim.pose->pos[player->rightHand], g_balls[0].rad,
                           Color_Pack(127, 127, 0, 0));
        }
    }
    if (g_switches.anm_InfoHitPos) {
        sVec3 hitPosition;

        Vec3_MulMat(&hitPosition, &player->anim.layers[0].anim->hitPos, &player->anim.layers[0].rotation);
        Vec3_RotateY(&hitPosition, ANGLE_90);
        Vec3_Offset(&hitPosition, &player->anim.layers[0].position);
        {
            sPrimLine line = gPrimBufLineIdentity;

            line.vertices[0].color = Color_Pack(255, 255, 0, 255);
            line.vertices[1].color = Color_Pack(255, 255, 0, 255);
            line.vertices[0].pos.x = gVBPlyrHit[player->index].run.to.x;
            line.vertices[0].pos.y = 0.0f;
            line.vertices[0].pos.z = gVBPlyrHit[player->index].run.to.z;
            line.vertices[1].pos.x = hitPosition.x;
            line.vertices[1].pos.y = hitPosition.y;
            line.vertices[1].pos.z = hitPosition.z;
            Prim_AddLine(&line);
            Prim_AddSphere(&hitPosition, g_balls[0].rad, Color_Pack(127, 127, 0, 127));
        }
    }
    if (g_switches.showServeAim) {
        Prim_AddSphere(&gDbgSrvHitPos, g_balls[0].rad, Color_Pack(255, 255, 255, 255));
    }
    if (g_switches.showRuns) {
        sPrimLine line = gPrimBufLineIdentity;

        line.vertices[0].color = Color_Pack(255, 255, 0, 0);
        line.vertices[1].color = Color_Pack(255, 255, 0, 0);
        line.vertices[0].pos.x = gVBPlyrHit[player->index].run.from.x;
        line.vertices[0].pos.y = 0.0f;
        line.vertices[0].pos.z = gVBPlyrHit[player->index].run.from.z;
        line.vertices[1].pos.x = gVBPlyrHit[player->index].run.to.x;
        line.vertices[1].pos.y = 0.0f;
        line.vertices[1].pos.z = gVBPlyrHit[player->index].run.to.z;
        Prim_AddLine(&line);
    }
    if (g_switches.anm_info) {
        VB_Anim_DisplayDbgInfo(&player->anim, 52.0f, player->index * 80 + 40, player->index);
    }
    if (g_switches.showFacing) {
        sPrimLine line;
        sVec3 forward;
        sVec3 direction;

        Vec3_Set(&forward, 0.0f, 0.0f, -1.0f);
        line = gPrimBufLineIdentity;
        line.vertices[0].color = Color_Pack(255, 255, 0, 0);
        line.vertices[1].color = Color_Pack(255, 255, 0, 0);
        line.vertices[0].pos.x = player->position.x;
        line.vertices[0].pos.y = 1.0f;
        line.vertices[0].pos.z = player->position.z;
        Vec3_MulMat(&direction, &forward, &player->anim.pose->rot[0]);
        line.vertices[1].pos.x = line.vertices[0].pos.x + direction.x;
        line.vertices[1].pos.y = line.vertices[0].pos.y + direction.y;
        line.vertices[1].pos.z = line.vertices[0].pos.z + direction.z;
        Prim_AddLine(&line);
        line.vertices[0].color = Color_Pack(255, 0, 255, 0);
        line.vertices[1].color = Color_Pack(255, 0, 255, 0);
        Vec3_MulMat(&direction, &forward, &player->anim.layers[0].rotation);
        line.vertices[1].pos.x = line.vertices[0].pos.x + direction.x;
        line.vertices[1].pos.y = line.vertices[0].pos.y;
        line.vertices[1].pos.z = line.vertices[0].pos.z + direction.z;
        Prim_AddLine(&line);
        line.vertices[0].color = Color_Pack(255, 0, 0, 255);
        line.vertices[1].color = Color_Pack(255, 0, 0, 255);
        Vec3_MulMat(&direction, &forward, &player->anim.layers[1].rotation);
        line.vertices[1].pos.x = line.vertices[0].pos.x + direction.x;
        line.vertices[1].pos.y = line.vertices[0].pos.y;
        line.vertices[1].pos.z = line.vertices[0].pos.z + direction.z;
        Prim_AddLine(&line);
    }
    if (g_switches.showHolds) {
        if (gVBExtraBoneInfo[player->index].flags & HOLD_ACTIVE) {
            Prim_AddSphere(&gVBExtraBoneInfo[player->index].pos, g_balls[0].rad,
                           Color_Pack(127, 127, 0, 127));
            Prim_AddSphere(&player->anim.pose->pos[gVBExtraBoneInfo[player->index].bone], g_balls[0].rad,
                           Color_Pack(127, 0, 127, 127));
        }
    }
    if ((gVBExtraBoneInfo[player->index].flags & HOLD_ACTIVE)
        && VB_SubAnim_Get(&player->anim) == ANIM_DRINK_BOTTLE) {
        sVec3 position;
        sVec3 direction;
        f32 length = 0.1f;

        Vec3_Copy(&direction, &player->anim.pose->rot[gVBExtraBoneInfo[player->index].bone].rows[2]);
        Vec3_Copy(&position, &gVBExtraBoneInfo[player->index].pos);
        Prim_AddCylinder(&position, &direction, length, 0.04f, 0xffff0000);
        Prim_AddCylinder(&position, &direction, -length, 0.04f, 0xffff0000);
    }
}

/* Draws the particles of the hair and the clothes. */
static void GameDraw_PlayerParticles(sPlayer *player) {
    u32 i;

    for (i = 0; i < SUBSKEL_MAX; i++) {
        if (player->subSkels[i].system) {
            VBPart_Draw(player->subSkels[i].system);
        }
    }
}

/* Draws the balls. A ball without a model of its own has that of the first one. */
static void GameDraw_Balls(void) {
    u32 i;

    Camera_Use(&gGameRdrCam);
    for (i = 0; i < MAX_BALLS; i++) {
        continue;                               // it does nothing: what it did is gone
    }
    for (i = 0; i < MAX_BALLS; i++) {
        sBall *ball = &g_balls[i];

        if (ball->flags & BALL_ENABLED) {
            if (i != 0 || !(g_cheats & CHEAT_HOT)) {
                if (g_balls[i].shape) {
                    Rdr_ShapeRender(g_balls[i].shape, &ball->rotation, &g_balls[i].position);
                } else {
                    Rdr_ShapeRender(g_balls[0].shape, &ball->rotation, &g_balls[i].position);
                }
            }
            Effect_UpdateBall(ball, g_game.time);
            if (g_switches.showBallAxes) {
                sPrimLine line = gPrimBufLineIdentity;

                line.vertices[0].color = Color_Pack(255, 255, 0, 0);
                line.vertices[1].color = Color_Pack(255, 255, 0, 0);
                line.vertices[0].pos.x = g_balls[i].position.x;
                line.vertices[0].pos.y = g_balls[i].position.y;
                line.vertices[0].pos.z = g_balls[i].position.z;
                line.vertices[1].pos.x = g_balls[i].position.x - g_balls[i].axisRot.x;
                line.vertices[1].pos.y = g_balls[i].position.y - g_balls[i].axisRot.y;
                line.vertices[1].pos.z = g_balls[i].position.z - g_balls[i].axisRot.z;
                Prim_AddLine(&line);
                line.vertices[0].color = Color_Pack(255, 0, 255, 0);
                line.vertices[1].color = Color_Pack(255, 0, 255, 0);
                line.vertices[1].pos.x = g_balls[i].position.x + g_balls[i].axisRot.x;
                line.vertices[1].pos.y = g_balls[i].position.y + g_balls[i].axisRot.y;
                line.vertices[1].pos.z = g_balls[i].position.z + g_balls[i].axisRot.z;
                Prim_AddLine(&line);
            }
        }
    }
}

/* Hides what a strong hit shows around a ball, for every ball: its strength becomes 0. */
static void GameDraw_HideBallPowers(void) {
    u32 i;

    for (i = 0; i < MAX_BALLS; i++) {
        g_balls[i].power.strength = 0.0f;
    }
}

/* Draws the objects of the level that move by themselves. */
static void GameDraw_AnimObjects(void) {
    u32 i;

    if (!g_switches.showAnimObjects) {
        return;
    }
    Camera_Use(&gGameRdrCam);
    for (i = 0; i < gVBNumPathAnim; i++) {
        sAnimObject *object = gVBResMgr.animObjects[i];

        if ((object->flags & ANIM_OBJECT_DRAWN) && Level_IsShown(gVBResMgr.animObjectFlags[i])) {
            if (object->flags & ANIM_OBJECT_HAS_SHAPE) {
                sAnimObjectShape *shape = object->shape;
                sMat33 rotation;
                sMat33 whole;
                sVec3 position;

                Mat33_FromQuat(&rotation, &shape->rotation->value);
                Vec3_MulMat(&position, &shape->position->value, &shape->rot);
                Vec3_Offset(&position, &shape->pos);
                Mat33_Mul(&whole, &rotation, &shape->rot);
                Rdr_ShapeRender(shape->shape, &whole, &position);
            } else {
                Skin_Draw(object->skinned->skin, &object->skinned->pose, object->skinned->skel);
            }
        }
    }
}

/* Draws the umpire, if there is one and `showUmpire` is on. */
static void GameDraw_Umpire(void) {
    if (!Umpire_IsPresent()) {
        return;
    }
    Camera_Use(&gGameRdrCam);
    if (g_switches.showUmpire) {
        Skin_Draw(gUmpire.skin, gUmpire.anim.pose, gUmpire.skel);
    }
}

/* Writes how large the models of the level are, in white over black. */
static void GameDraw_Stats(void) {
    f32 average = (f32)g_switches.numTriangles / g_switches.numStrips;

    Fnt_SetScale(1.0f, 1.0f);
    Fnt_SetColor(0xff000000);
    Fnt_Printf(52, 22, "%d Prelit tris with %d strips", g_switches.numTriangles, g_switches.numStrips);
    Fnt_Printf(52, 42, "Average tris per strip %5.3f", average);
    Fnt_Printf(52, 62, "%s is biggest with %d tris", g_switches.largestName, g_switches.largestTriangles);
    Fnt_Printf(52, 82, "%d textures", g_switches.numTextures);
    Fnt_SetColor(0xffffffff);
    Fnt_Printf(50, 20, "%d Prelit tris with %d strips", g_switches.numTriangles, g_switches.numStrips);
    Fnt_Printf(50, 40, "Average tris per strip %5.3f", average);
    Fnt_Printf(50, 60, "%s is biggest with %d tris", g_switches.largestName, g_switches.largestTriangles);
    Fnt_Printf(50, 80, "%d textures", g_switches.numTextures);
}

/* Writes what is known of a character, in white over black. Nothing calls it. (prototype name) */
void VB_World_DbgDisplayPlyrStats(u32 x, u32 y, const sCharacterInfo *character) {
    Fnt_SetScale(0.5f, 0.5f);
    Fnt_SetColor(0xff000000);
    Fnt_Printf(x + 2, y + 2, "%s", character->name);
    Fnt_Printf(x + 2, y + 12.0f, "%s", character->country);
    Fnt_Printf(x + 2, y + 22.0f, "%s", character->birthDate);
    Fnt_Printf(x + 2, y + 32.0f, "%s", character->hobbies);
    Fnt_Printf(x + 2, y + 42.0f, "%s", character->music);
    Fnt_Printf(x + 2, y + 52.0f, "%s", character->personality);
    Fnt_SetColor(0xffffffff);
    Fnt_Printf(x, y, "%s", character->name);
    Fnt_Printf(x, y + 10.0f, "%s", character->country);
    Fnt_Printf(x, y + 20.0f, "%s", character->birthDate);
    Fnt_Printf(x, y + 30.0f, "%s", character->hobbies);
    Fnt_Printf(x, y + 40.0f, "%s", character->music);
    Fnt_Printf(x, y + 50.0f, "%s", character->personality);
}

/* Draws two bars, one after the other: how strong the ball is for each team, in percent. */
static void GameDraw_Strength(void) {
    int strength1 = g_balls[0].quality * 100.0f;
    int strength2 = 100 - (int)(g_balls[0].quality * 100.0f);

    if (!(g_balls[0].flags & BALL_QUALITY_OF_TEAM_A)) {
        int swap = strength1;

        strength1 = strength2;
        strength2 = swap;
    }
    {
        f32 width;
        f32 x = 50.0f;
        f32 y = 320.0f;
        f32 height = 10.0f;
        u32 rgb = 0xff0000;
        sPrimQuad quad1;
        sPrimQuad quad2;

        width = strength1 * 4.0f;

        quad1 = gPrimBufSpriteIdentity;
        quad2 = gPrimBufSpriteIdentity;

        quad2.gsState = quad1.gsState = GS_STATE_OPAQUE;
        quad2.texture = quad1.texture = gpWhiteTexture;

        rgb = Color_FromBytes(255, rgb >> 16, rgb >> 8, rgb);

        quad2.vertices[0].u = quad1.vertices[0].u = 0.0f;
        quad2.vertices[0].v = quad1.vertices[0].v = 0.0f;

        quad2.vertices[1].u = quad1.vertices[1].u = 1.0f;
        quad2.vertices[1].v = quad1.vertices[1].v = 0.0f;

        quad2.vertices[2].u = quad1.vertices[2].u = 1.0f;
        quad2.vertices[2].v = quad1.vertices[2].v = 1.0f;

        quad2.vertices[3].u = quad1.vertices[3].u = 0.0f;
        quad2.vertices[3].v = quad1.vertices[3].v = 1.0f;

        quad2.vertices[0].pos.z = quad1.vertices[0].pos.z = 0.01f;
        quad2.vertices[1].pos.z = quad1.vertices[1].pos.z = 0.01f;
        quad2.vertices[2].pos.z = quad1.vertices[2].pos.z = 0.01f;
        quad2.vertices[3].pos.z = quad1.vertices[3].pos.z = 0.01f;

        quad1.vertices[0].pos.x = x;
        quad1.vertices[0].pos.y = y;

        quad1.vertices[1].pos.x = x + width;
        quad1.vertices[1].pos.y = y;

        quad1.vertices[2].pos.x = x + width;
        quad1.vertices[2].pos.y = y + height;

        quad1.vertices[3].pos.x = x;
        quad1.vertices[3].pos.y = y + height;

        quad1.vertices[0].color = rgb;
        quad1.vertices[1].color = rgb;
        quad1.vertices[2].color = rgb;
        quad1.vertices[3].color = rgb;

        Prim_AddSprite(&quad1);

        x += width;
        width = strength2 * 4.0f;

        quad2.vertices[0].pos.x = x;
        quad2.vertices[0].pos.y = y;

        quad2.vertices[1].pos.x = x + width;
        quad2.vertices[1].pos.y = y;

        quad2.vertices[2].pos.x = x + width;
        quad2.vertices[2].pos.y = y + height;

        quad2.vertices[3].pos.x = x;
        quad2.vertices[3].pos.y = y + height;

        rgb = 0x00ff00;
        rgb = Color_FromBytes(255, rgb >> 16, rgb >> 8, rgb);
        quad2.vertices[0].color = rgb;
        quad2.vertices[1].color = rgb;
        quad2.vertices[2].color = rgb;
        quad2.vertices[3].color = rgb;

        Prim_AddSprite(&quad2);
    }
}

static void SoundRegion_Draw(const sSoundRegion *region, u32 color);

/* The inner and the outer region of each sound. Both are white when it is off. */
static void LevelSounds_Draw(void) {
    const sAnimArchive *files = &gVBResMgr.levelArchives[LEVEL_SOUNDS];
    const sSoundEmitter *emitter;
    u32 i;
    u32 j;

    for (i = 0; i < files->numFiles; i++) {
        for (j = 0; j < gVBResMgr.sounds[i]->numEmitters; j++) {
            emitter = &gVBResMgr.sounds[i]->emitters[j];
            if (emitter->flags & EMITTER_FLAG_ON) {
                SoundRegion_Draw(&emitter->inner, Color_Pack(255, 255, 255, 0));
                SoundRegion_Draw(&emitter->outer, Color_Pack(255, 255, 0, 255));
            } else {
                SoundRegion_Draw(&emitter->inner, Color_Pack(255, 255, 255, 255));
                SoundRegion_Draw(&emitter->outer, Color_Pack(255, 255, 255, 255));
            }
        }
    }
}

/* Draws one region of a sound, the inner or the outer one: a sphere, or the twelve edges of a box. */
static void SoundRegion_Draw(const sSoundRegion *region, u32 color) {
    sVec3 corners[9];                           // those of +size.y first. Nothing uses the last one
    sVec3 points[8];
    u32 i;

    switch (region->shape) {
    case REGION_SPHERE:
        Vec3_MulMat43(&corners[0], &g_vec3Zero, &region->mat);
        Prim_AddSphere(&corners[0], region->size.x, color);
        break;

    case REGION_BOX:
        for (i = 0; i < 9; i++) {
            Vec3_Copy(&corners[i], &region->size);
        }
        for (i = 4; i < 8; i++) {
            corners[i].y = -corners[i].y;
        }
        for (i = 2; i < 4; i++) {
            corners[i].z = -corners[i].z;
            corners[i + 4].z = -corners[i + 4].z;
        }
        for (i = 1; i < 3; i++) {
            corners[i].x = -corners[i].x;
            corners[i + 4].x = -corners[i + 4].x;
        }
        for (i = 0; i < 8; i++) {
            Vec3_MulMat43(&points[i], &corners[i], &region->mat);
        }
        Prim_AddLineBetween(&points[0], &points[1], color);
        Prim_AddLineBetween(&points[1], &points[2], color);
        Prim_AddLineBetween(&points[2], &points[3], color);
        Prim_AddLineBetween(&points[3], &points[0], color);
        Prim_AddLineBetween(&points[4], &points[5], color);
        Prim_AddLineBetween(&points[5], &points[6], color);
        Prim_AddLineBetween(&points[6], &points[7], color);
        Prim_AddLineBetween(&points[7], &points[4], color);
        Prim_AddLineBetween(&points[0], &points[4], color);
        Prim_AddLineBetween(&points[1], &points[5], color);
        Prim_AddLineBetween(&points[2], &points[6], color);
        Prim_AddLineBetween(&points[3], &points[7], color);
        break;
    }
}
