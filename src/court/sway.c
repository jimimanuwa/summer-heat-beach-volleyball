// sway.c -- what sways in a level: the cloths, the net among them, and the trees
//
// Names are invented unless noted.

#include "camera.h"
#include "cameras.h"
#include "cloth.h"
#include "common.h"
#include "cull.h"
#include "game.h"
#include "mat.h"
#include "resdata.h"
#include "subskel.h"
#include "sway.h"
#include "vbpart.h"
#include "vec.h"
#include "wind.h"

#define MAX_STEP            60              // of the particles, in milliseconds

static void Sway_Blow(void);

sWind g_winds[NUM_WINDS];

/* Lets the wind blow, and moves the cloths and the trees that show. The others lose the time. `ballTime` is
   that of the ball, which pushes the net. */
void Sway_Update(u32 time, u32 ballTime) {
    u32 numCloths = gVBResMgr.levelArchives[LEVEL_CLOTHS].numFiles / 2;
    u32 numSkins = gVBResMgr.levelArchives[LEVEL_TREES].numFiles / 4;
    u32 i;
    int isShown;

    if (!g_switches.isSwaying) {
        return;
    }
    Camera_Use(&gGameRdrCam);
    Sway_Blow();
    for (i = 0; i < numCloths; i++) {
        sCloth *cloth = gVBResMgr.cloths[i];

        if ((cloth->particles->flags & VBPART_SWAY_X) && (g_game.shown & GAME_SHOWS_NET)) {
            Net_PushWithBall(cloth->particles, ballTime);
        }
        isShown = FALSE;
        if (g_switches.isOnCourt) {
            int isHidden = gVBResMgr.clothFlags[i] & SHOW_NOT_ON_COURT;

            if (!isHidden || (gVBResMgr.clothFlags[i] & SHOW_ONLY_ON_COURT)) {
                isShown = TRUE;
            }
        } else if (!(gVBResMgr.clothFlags[i] & SHOW_ONLY_ON_COURT)) {
            isShown = TRUE;
        }
        if (isShown && Cull_TestSphere(&cloth->center, cloth->radius)) {
            if (cloth->particles->time < time - MAX_STEP) {
                // What is lost of a long step is not worked out
                cloth->particles->time = time - MAX_STEP;
            }
            VBPart_UpdateSpr(cloth->particles, &g_vec3Zero, &g_mat33Identity, time);
        } else {
            cloth->particles->time = time;
        }
    }
    for (i = 0; i < numSkins; i++) {
        sVBSkin *vbSkin = gVBResMgr.vbSkins[i];
        sSkin *skin = vbSkin->skin;
        sVBParticleSystem *system = vbSkin->system;
        int root = vbSkin->particles[0].particle;
        sVBParticle *particles = system->particles;
        sVec3 center;

        isShown = FALSE;
        Vec3_Add(&center, &skin->center, &particles[root].pos[system->current].xyz);
        if (g_switches.isOnCourt) {
            int isHidden = gVBResMgr.vbSkinFlags[i] & SHOW_NOT_ON_COURT;

            if (!isHidden || (gVBResMgr.vbSkinFlags[i] & SHOW_ONLY_ON_COURT)) {
                isShown = TRUE;
            }
        } else if (!(gVBResMgr.vbSkinFlags[i] & SHOW_ONLY_ON_COURT)) {
            isShown = TRUE;
        }
        if (isShown && Cull_TestSphere(&center, skin->radius)) {
            if (system->time < time - MAX_STEP) {
                system->time = time - MAX_STEP;
            }
            VBPart_UpdateSpr(system, &g_vec3Zero, &g_mat33Identity, time);
        } else {
            system->time = time;
        }
    }
}

/* Works out the winds, and pushes each system with the one of its own, except the cloths that go up and down
   (VBPART_SWAY_Y). */
static void Sway_Blow(void) {
    u32 numCloths = gVBResMgr.levelArchives[LEVEL_CLOTHS].numFiles / 2;
    u32 numSkins = gVBResMgr.levelArchives[LEVEL_TREES].numFiles / 4;
    sVec3 forces[NUM_WINDS];
    u32 i;

    for (i = 0; i < NUM_WINDS; i++) {
        Wind_Update(&g_winds[i], &forces[i]);
    }
    for (i = 0; i < numCloths; i++) {
        if (!(gVBResMgr.cloths[i]->particles->flags & VBPART_SWAY_Y)) {
            Wind_PushParticles(&forces[gVBResMgr.clothWinds[i]], gVBResMgr.cloths[i]->particles, TRUE);
        }
    }
    for (i = 0; i < numSkins; i++) {
        Wind_PushParticles(&forces[gVBResMgr.vbSkinWinds[i]], gVBResMgr.vbSkins[i]->system, TRUE);
    }
}

/* Sets the time that the cloths and the trees count their next step from. */
void Sway_SetTime(u32 time) {
    u32 numCloths = gVBResMgr.levelArchives[LEVEL_CLOTHS].numFiles / 2;
    u32 numSkins = gVBResMgr.levelArchives[LEVEL_TREES].numFiles / 4;
    u32 i;
    sVBParticleSystem *system;

    for (i = 0; i < numSkins; i++) {
        system = gVBResMgr.vbSkins[i]->system;
        VBPart_SetTime(system, time);
    }
    for (i = 0; i < numCloths; i++) {
        system = gVBResMgr.cloths[i]->particles;
        VBPart_SetTime(system, time);
    }
}
