// zone.c -- the marks on the court that the tutorials aim at
//
// Names are invented unless noted.

#include "common.h"
#include "game.h"
#include "mat.h"
#include "player.h"
#include "resdata.h"

typedef struct {
    f32 length;
    f32 width;
    int picture;
} sZoneKind;

// By ZONE_..._BY_...
static sZoneKind s_zoneKinds[] = {
    { 1.0f, 1.0f, 0 },
    { 1.0f, 2.0f, 1 },
    { 2.0f, 2.0f, 2 },
    { 1.0f, 8.0f, 3 },
    { 4.0f, 4.0f, 4 },
    { 2.0f, 1.0f, 1 },
    { 8.0f, 1.0f, 3 }
};

// In the order of sZoneKind.picture, for each state
char g_zonePictureNames[][32] = {
    "Prelit_Box1BY1.shp", "Prelit_Box2BY1.shp", "Prelit_Box2BY2.shp", "Prelit_Box8BY1.shp",
    "Prelit_Box4BY4.shp", "Prelit_BoxGreen1BY1.shp", "Prelit_BoxGreen2BY1.shp", "Prelit_BoxGreen2BY2.shp",
    "Prelit_BoxGreen8BY1.shp", "Prelit_BoxGreen4BY4.shp", ""
};

/* The pictures of the zones are loaded after the shapes of the level, and numShapes does not count them. */
void Zone_Init(sZone *zone) {
    zone->firstPicture = gVBResMgr.numShapes;
    zone->kind = -1;
}

/* Shows a zone. `state` is ZONE_PLAIN or ZONE_LIT. */
void Zone_Place(sZone *zone, int kind, int state, sVec3 *position) {
    zone->state = state;
    zone->kind = kind;
    zone->length = s_zoneKinds[kind].length;
    zone->width = s_zoneKinds[kind].width;
    Mat33_Copy(&zone->rotation, &g_mat33Identity);
    if (kind >= ZONE_2_BY_1) {
        Mat33_SetRotationY(&zone->rotation, Angle_FromDegrees(90));
    }
    zone->picture = gVBResMgr.shapes[zone->firstPicture + s_zoneKinds[kind].picture
                                     + zone->state * ZONE_PICTURES];
    zone->position = *position;
}

// The next two only change the picture: sZone.state stays as Zone_Place() left it

void Zone_SetHit(sZone *zone) {
    zone->picture = gVBResMgr.shapes[zone->firstPicture + s_zoneKinds[zone->kind].picture
                                     + ZONE_LIT * ZONE_PICTURES];
}

void Zone_SetLit(sZone *zone, int lit) {
    zone->picture = gVBResMgr.shapes[zone->firstPicture + s_zoneKinds[zone->kind].picture
                                     + lit * ZONE_PICTURES];
}

void Zone_Hide(sZone *zone) {
    zone->state = ZONE_HIDDEN;
}

/* Is a point in the zone, seen from above? Its edges count as in. The height of the point does not matter,
   nor whether the zone is hidden. */
int Zone_Contains(sZone *zone, sVec3 *position) {
    if (position->z < zone->position.z - zone->width * 0.5f
        || position->z > zone->position.z + zone->width * 0.5f) {
        return FALSE;
    }
    if (position->x > zone->position.x + zone->length * 0.5f
        || position->x < zone->position.x - zone->length * 0.5f) {
        return FALSE;
    }
    return TRUE;
}
