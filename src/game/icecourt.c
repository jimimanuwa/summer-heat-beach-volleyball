// icecourt.c -- the ice court: the ice breaks where the ball comes down
//
// The names are invented. Each half of the court has four squares of ice. A square breaks in stages, and each
// stage moves more of the pieces that the models "anim_zone..." are made of. The rally counts when a square
// breaks for good.

#include "animobj.h"
#include "common.h"
#include "game.h"
#include "icecourt.h"
#include "mat.h"
#include "path.h"
#include "player.h"
#include "prim.h"
#include "quat.h"
#include "resdata.h"
#include "setup.h"
#include "shape.h"
#include "sound.h"
#include "vec.h"

sVec2 g_iceZoneCorners[ICE_ZONES] = {           // a corner of each square, x and z (invented name)
    { -4.0f, 0.0f }, { -4.0f, -4.0f }, { 0.0f, 0.0f }, { 0.0f, -4.0f },
    { 4.0f, 0.0f }, { 4.0f, -4.0f }, { 8.0f, 0.0f }, { 8.0f, -4.0f }
};
sIceCourt g_iceCourt;

static sVec2 s_zoneSize = { -4.0f, 4.0f };       // from the corner

static void IceCourt_DrawBreath(u32 time);
static void IceCourt_PlaceHelicopter(u32 time);
static void IceCourt_BreakZone(u32 index, u32 time);
static void IceCourt_ShowStage(sIceZone *zone, u32 part, int frame, u32 time);

/* Sets up the squares, all whole, and looks for the helicopter among the objects of the level: -1 if there is
   none. The pieces of the ice stay as they are: IceCourt_Reset() puts them back. */
void IceCourt_Init(void) {
    sIceCourt *court = &g_iceCourt;
    u32 i;

    for (i = 0; i < ICE_ZONES; i++) {
        sIceZone *zone = &court->zones[i];

        zone->corner = &g_iceZoneCorners[i];
        zone->state = ICE_ZONE_WHOLE;
    }
    court->helicopter = -1;
    court->isBroken = FALSE;
    for (i = 0; i < gVBNumPathAnim; i++) {
        if (strcmp("anim_chopper_dynlit.shp", gVBResMgr.animObjects[i]->name) == 0) {
            court->helicopter = i;
        }
    }
}

/* Makes the ice whole again. */
void IceCourt_Reset(u32 time) {
    sIceCourt *court = &g_iceCourt;
    u32 i;

    for (i = 0; i < ICE_ZONES; i++) {
        court->zones[i].state = ICE_ZONE_WHOLE;
    }
    for (i = 0; i < g_iceCourt.numPieces; i++) {
        sAnimObject *object = gVBResMgr.animObjects[gVBNumPathAnim + i];

        object->flags |= ANIM_OBJECT_DRAWN;
        object->shape->ctrl.state = PATH_PAUSED;
        object->shape->position->ctrl->state = PATH_PAUSED;
        object->shape->rotation->ctrl->state = PATH_PAUSED;
        Path_PlayCtrl_SetFrame(&object->shape->ctrl, 0, time);
        AnimObject_Update(object, time);
    }
    court->isBroken = FALSE;
}

/* The ice of one side falls: the first half of the pieces if `team` is 0, and the second if not. The game
   passes the team that won, whose number picks the half of the losers. */
void IceCourt_StartFall(u32 time, int team) {
    u32 half = g_iceCourt.numPieces / 2;
    u32 first = gVBNumPathAnim;
    u32 i;

    if (team) {
        first += half;
    }
    for (i = first; i < first + half; i++) {
        sAnimObject *object = gVBResMgr.animObjects[i];

        object->shape->ctrl.state = PATH_PLAYING;
        object->shape->position->ctrl->state = PATH_PLAYING;
        object->shape->rotation->ctrl->state = PATH_PLAYING;
        Path_PlayCtrl_SetFrame(&object->shape->ctrl, 5, time);
        AnimObject_Update(object, time);
    }
}

/* Stops drawing the ice of one side: the first half of the pieces if `team` is 0, and the second if not. The
   game passes the team that won, whose number picks the half of the losers. IceCourt_Reset() shows the ice
   again. */
void IceCourt_Hide(int team) {
    u32 half = g_iceCourt.numPieces / 2;
    u32 first = gVBNumPathAnim;
    u32 i;

    if (team) {
        first += half;
    }
    for (i = first; i < first + half; i++) {
        gVBResMgr.animObjects[i]->flags &= ~ANIM_OBJECT_DRAWN;
    }
}

/* Shows the state of each square by a color. Nothing calls it. */
void IceCourt_DrawZones(void) {
    sIceCourt *court = &g_iceCourt;
    sVec3 corner;
    sVec3 size;
    u32 color;
    u32 i;

    for (i = 0; i < ICE_ZONES; i++) {
        sIceZone *zone = &court->zones[i];

        corner.x = zone->corner->x + 0.2f;
        corner.y = 0.0f;
        corner.z = zone->corner->y + 0.2f;
        size.x = s_zoneSize.x + 0.4f;
        size.y = 0.5f;
        size.z = s_zoneSize.y - 0.4f;
        switch (zone->state) {
        case ICE_ZONE_WHOLE:
            color = 0xff00ffff;
            break;

        case 1:
            color = 0xff0000ff;
            break;

        case 2:
            color = 0xff00ff00;
            break;

        case 3:
            color = 0xffff0000;
            break;

        default:
            color = 0xff000000;
            break;
        }
        Prim_AddBox(&corner, &size, color);
    }
}

/* Moves the pieces of the ice and draws the breath of the players. The noise of the helicopter follows it in
   SUB_GAME_MATCH only. The very first call, and no later one, also puts the pieces at frame 0. */
void IceCourt_Update(u32 time) {
    static int isFirst = TRUE;
    u32 i;

    for (i = 0; i < g_iceCourt.numPieces; i++) {
        sAnimObject *object = gVBResMgr.animObjects[gVBNumPathAnim + i];

        if (isFirst) {
            Path_PlayCtrl_SetFrame(&object->shape->ctrl, 0, time);
        }
        AnimObject_Update(object, time);
    }
    isFirst = FALSE;
    if (g_game.subGame == SUB_GAME_MATCH) {
        IceCourt_PlaceHelicopter(time);
    }
    IceCourt_DrawBreath(time);
}

/* The breath of the players. */
static void IceCourt_DrawBreath(u32 time) {
    sVec3 direction;
    const sVec3 forward = { 0.0f, 0.0f, -1.0f };
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &g_players[i];

        if (Player_IsPresent(player)) {
            sSkelPose *pose = player->anim.pose;

            Vec3_MulMat(&direction, &forward, &pose->rot[0]);
            Effect_AddBreath(&pose->pos[player->head], &direction, time);
        }
    }
}

/* Puts the noise of the helicopter where its model is, and starts it if it is not playing. Does nothing in a
   level without a helicopter. */
static void IceCourt_PlaceHelicopter(u32 time) {
    sAnimObject *object = gVBResMgr.animObjects[g_iceCourt.helicopter];
    sVec3 position;

    if (g_iceCourt.helicopter != -1) {
        Vec3_Add(&position, &object->shape->position->value, &object->shape->pos);
        Sound_PlaceHelicopter(&position, time);
    }
}

/* Draws the pieces of the ice that are not hidden, where their paths have them. The other objects of the
   level are not drawn here. */
void IceCourt_Draw(void) {
    u32 i;

    for (i = 0; i < g_iceCourt.numPieces; i++) {
        sAnimObject *object = gVBResMgr.animObjects[gVBNumPathAnim + i];

        if (object->flags & ANIM_OBJECT_DRAWN) {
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
        }
    }
}

/* Returns the square that a point is in, or -1. */
static int IceCourt_FindZone(const sVec2 *position) {
    u32 i;

    for (i = 0; i < ICE_ZONES; i++) {
        sVec2 *corner = g_iceCourt.zones[i].corner;

        if (position->x <= corner->x && position->x > corner->x + s_zoneSize.x && position->y >= corner->y
            && position->y < corner->y + s_zoneSize.y) {
            return i;
        }
    }
    return -1;
}

/* Breaks the other squares of a side. Nothing calls it. */
void IceCourt_BreakOthers(u32 index, u32 time) {
    u32 first = index < 5 ? 0 : 4;              // sic: 4 is of the other side
    u32 i;

    for (i = first; i < first + 4; i++) {
        if (i != index) {
            IceCourt_BreakZone(i, time);
        }
    }
}

/* Breaks a square one stage more. A whole one goes to stage 3, 2 or 1, for a g_setup.iceCourtStrength of 0, 1
   or 2. */
static void IceCourt_BreakZone(u32 index, u32 time) {
    sIceCourt *court = &g_iceCourt;
    sIceZone *zone = &court->zones[index];

    if (zone->state == ICE_ZONE_WHOLE) {
        switch (g_setup.iceCourtStrength) {
        case 0:
            zone->state = 2;
            break;

        case 1:
            zone->state = 1;
            break;

        case 2:
            break;
        }
    }
    zone->state++;
    if (zone->state > ICE_ZONE_BROKEN) {
        zone->state = ICE_ZONE_BROKEN;
    }
    switch (zone->state) {
    case 1:
        IceCourt_ShowStage(zone, 0, 1, time);
        break;

    case 2:
        IceCourt_ShowStage(zone, 0, 2, time);
        IceCourt_ShowStage(zone, 1, 1, time);
        break;

    case 3:
        IceCourt_ShowStage(zone, 0, 3, time);
        IceCourt_ShowStage(zone, 1, 2, time);
        IceCourt_ShowStage(zone, 2, 1, time);
        break;

    case ICE_ZONE_BROKEN:
        court->isBroken = TRUE;
        break;
    }
}

/* Puts the pieces of one of the three parts of a square at a frame of their animations. */
static void IceCourt_ShowStage(sIceZone *zone, u32 part, int frame, u32 time) {
    u32 first;
    u32 end;
    u32 i;

    switch (part) {
    case 0:
        first = 0;
        end = zone->numPieces[0];
        break;

    case 1:
        first = zone->numPieces[0];
        end = first + zone->numPieces[1];
        break;

    case 2:
        first = zone->numPieces[0] + zone->numPieces[1];
        end = first + zone->numPieces[2];
        break;

    default:
        return;
    }
    for (i = first; i < end; i++) {
        Path_PlayCtrl_SetFrame(&gVBResMgr.animObjects[zone->pieces[i]]->shape->ctrl, frame, time);
    }
}

/* The ball has come down: the square that it hits, if it hits one, breaks one stage more, and cracks. */
void IceCourt_HitByBall(sBall *ball, u32 time) {
    sIceCourt *court = &g_iceCourt;
    sVec2 position;
    u32 zone;

    position.x = ball->prevPos.x;
    position.y = ball->prevPos.z;
    zone = IceCourt_FindZone(&position);
    if (zone != -1) {
        IceCourt_BreakZone(zone, time);
        Sound_PlayIceCrack(&ball->prevPos, court->zones[zone].state);
    }
}
