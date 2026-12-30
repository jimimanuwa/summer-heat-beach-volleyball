// accessory.c -- draws the loose pieces of the outfits, each on its bone (the name of the unit is invented)

#include "accessory.h"
#include "common.h"
#include "player.h"
#include "resdata.h"
#include "shape.h"
#include "vbfe.h"

// Where an accessory goes
typedef enum {
    ON_NOTHING,
    ON_HEAD,
    ON_THORAX,
    ON_LEFT_RADIUS,
    ON_RIGHT_RADIUS,
    ON_UPPER_BACK,
    ON_LOWER_BACK,
    ON_LEFT_HUMERUS,
    ON_RIGHT_HUMERUS,
    ON_NECK
} eAccessoryPlace;

static int Player_GetAccessoryBone(sPlayer *player, u32 accessory);
static int CharSelect_GetAccessoryBone(sCharSelect *select, u32 accessory);

static eAccessoryPlace s_accessoryPlaces[NUM_CHARACTERS][CHAR_MAX_ACCESSORIES] = {
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NECK, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_THORAX, ON_LEFT_RADIUS, ON_UPPER_BACK, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_NECK, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_UPPER_BACK, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_LEFT_HUMERUS, ON_RIGHT_HUMERUS },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_LOWER_BACK },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_RIGHT_RADIUS, ON_LEFT_RADIUS },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_LOWER_BACK, ON_NOTHING },
    { ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_HEAD, ON_NOTHING }
};

/* Draws the accessories that a player of the match wears. One that goes on nothing (ON_NOTHING) ends the
   list: those after it are not drawn. */
void Player_DrawAccessories(sPlayer *player) {
    sSkelPose *pose = player->anim.pose;
    u32 i;

    for (i = 0; i < CHAR_MAX_ACCESSORIES; i++) {
        if (player->accessories & (1 << i)) {
            sShape *shape = gVBResMgr.accessories[player->index][i];
            u32 bone = Player_GetAccessoryBone(player, i);

            if (bone == -1) {
                return;
            }
            Rdr_ShapeRender(shape, &pose->rot[bone], &pose->pos[bone]);
        }
    }
}

/* The bone that an accessory of a player goes on, by his character (s_accessoryPlaces), or -1 if it goes on
   nothing. */
static int Player_GetAccessoryBone(sPlayer *player, u32 accessory) {
    int bone = 0;

    switch (s_accessoryPlaces[player->character->id][accessory]) {
    case ON_HEAD:
        bone = player->head;
        break;
    case ON_THORAX:
        bone = player->thorax;
        break;
    case ON_LEFT_RADIUS:
        bone = player->leftRadius;
        break;
    case ON_UPPER_BACK:
        bone = player->upperBack;
        break;
    case ON_RIGHT_RADIUS:
        bone = player->rightRadius;
        break;
    case ON_LOWER_BACK:
        bone = player->lowerBack;
        break;
    case ON_LEFT_HUMERUS:
        bone = player->leftHumerus;
        break;
    case ON_RIGHT_HUMERUS:
        bone = player->rightHumerus;
        break;
    case ON_NECK:
        bone = player->neck;
        break;
    case ON_NOTHING:
        bone = -1;
        break;
    }
    return bone;
}

/* Draws the accessories of a character of the front end: `accessories` has one bit for each. One that goes on
   nothing (ON_NOTHING) ends the list: those after it are not drawn. */
void CharSelect_DrawAccessories(sCharSelect *select, u32 accessories) {
    sSkelPose *pose = &select->pose;
    u32 i;

    for (i = 0; i < CHAR_MAX_ACCESSORIES; i++) {
        if (accessories & (1 << i)) {
            sShape *shape = select->accessories[i];
            u32 bone = CharSelect_GetAccessoryBone(select, i);

            if (bone == -1) {
                return;
            }
            Rdr_ShapeRender(shape, &pose->rot[bone], &pose->pos[bone]);
        }
    }
}

/* The bone that an accessory goes on in the front end, by the character that is shown there
   (s_accessoryPlaces), or -1 if it goes on nothing. */
static int CharSelect_GetAccessoryBone(sCharSelect *select, u32 accessory) {
    int bone = 0;

    switch (s_accessoryPlaces[select->character][accessory]) {
    case ON_HEAD:
        bone = select->head;
        break;
    case ON_THORAX:
        bone = select->thorax;
        break;
    case ON_LEFT_RADIUS:
        bone = select->leftRadius;
        break;
    case ON_RIGHT_RADIUS:
        bone = select->rightRadius;
        break;
    case ON_UPPER_BACK:
        bone = select->upperBack;
        break;
    case ON_LOWER_BACK:
        bone = select->lowerBack;
        break;
    case ON_LEFT_HUMERUS:
        bone = select->leftHumerus;
        break;
    case ON_RIGHT_HUMERUS:
        bone = select->rightHumerus;
        break;
    case ON_NECK:
        bone = select->neck;
        break;
    case ON_NOTHING:
        bone = -1;
        break;
    }
    return bone;
}
