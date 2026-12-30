// feckdraw.c -- draws the sprites, texts and models of the menus
//
// Every name is invented. The objects that are visible put themselves in a list in each frame
// (Feck_QueueItem()); here it is sorted by depth and drawn.

#include "camera.h"
#include "feck.h"
#include "game.h"
#include "fefuncs.h"
#include "fnt.h"
#include "rdr.h"
#include "vbfe.h"
#include "vec.h"

#define GET_A(rgba)         ((u8)((rgba) >> 24))

// Multiplies the alpha of a color by the brightness of the screen
#define FADE(rgba)          (((rgba) & 0x00FFFFFF) + ((((rgba) & 0xFF000000) >> 24) * g_feckFade / 255 << 24))

sFeckItem *g_feckDrawList;

static u8 fonts[] = { 17, 28, 38 };

void Feck_ClearDrawList(void) {
    g_feckDrawList = NULL;
}

void Feck_QueueItem(sFeckItem *item) {
    item->nextDrawn = g_feckDrawList;
    g_feckDrawList = item;
}

/* Sorts the list by depth, those that are further away first. Only one parent counts in the z of an item. */
static void Feck_SortDrawList(void) {
    if (g_feckDrawList) {
        sFeckItem *item = g_feckDrawList->nextDrawn;

        g_feckDrawList->nextDrawn = NULL;
        while (item) {
            sFeckItem **link = &g_feckDrawList;
            sFeckItem *other = g_feckDrawList;
            sFeckItem *next;

            do {
                float itemZ;
                float otherZ;

                itemZ = item->object.z;
                if (item->object.flags & OBJECT_RELATIVE) {
                    itemZ += item->object.parent->z;
                }
                otherZ = other->object.z;
                if (other->object.flags & OBJECT_RELATIVE) {
                    otherZ += other->object.parent->z;
                }
                if (itemZ >= otherZ) {
                    break;
                }
                link = &other->nextDrawn;
                other = other->nextDrawn;
            } while (other);
            next = item->nextDrawn;
            item->nextDrawn = *link;
            *link = item;
            item = next;
        }
    }
}

#define SET_TEXTURE_CORNERS(quad, left, top, right, bottom)                 \
    (quad).vertices[0].u = left;                                            \
    (quad).vertices[0].v = top;                                             \
    (quad).vertices[1].u = right;                                           \
    (quad).vertices[1].v = top;                                             \
    (quad).vertices[2].u = right;                                           \
    (quad).vertices[2].v = bottom;                                          \
    (quad).vertices[3].u = left;                                            \
    (quad).vertices[3].v = bottom;

// Draws a quad with the whole of its texture. When it is drawn later, half a texel is left out all round, or
// the edges would show a little of the other side.
#define DRAW_QUAD(quad)                                                     \
    if (g_FeckDrawImmediate == 1) {                                         \
        float u = 0.0f;                                                     \
        float v = 0.0f;                                                     \
                                                                            \
        SET_TEXTURE_CORNERS(quad, u, v, 1.0f - u, 1.0f - v)                 \
        Prim_DrawSpriteNow(&(quad));                                        \
    } else {                                                                \
        float u = 0.5f / (quad).texture->width;                             \
        float v = 0.5f / (quad).texture->height;                            \
                                                                            \
        SET_TEXTURE_CORNERS(quad, u, v, 1.0f - u, 1.0f - v)                 \
        Prim_AddSprite(&(quad));                                            \
    }

/* Draws the objects of the list that are on the screen. */
void Feck_Draw(void) {
    sFeckItem *item;

    TexMan_SetClamp(TRUE);
    Feck_SortDrawList();
    if (g_FeckDrawImmediate == 1) {
        Prim_BeginImmediate();
    }
    for (item = g_feckDrawList; item; item = item->nextDrawn) {
        float x = item->object.x + item->offsetX;
        float y = item->object.y + item->offsetY;
        float left;
        float right;
        float top;
        float bottom;

        if (item->object.flags & OBJECT_RELATIVE) {
            x += item->object.parent->x;
            y += item->object.parent->y;
        }
        left = x;
        right = x;
        if (item->width >= 0.0f) {
            right += item->width;
        } else {
            left += item->width;
        }
        top = y;
        bottom = y;
        if (item->height >= 0.0f) {
            bottom += item->height;
        } else {
            top += item->height;
        }
        if (left < PRIM_SCREEN_WIDTH && right >= 0.0f && top < PRIM_SCREEN_HEIGHT && bottom >= 0.0f) {
            if (item->object.flags & (OBJECT_SPRITE | OBJECT_TEXT)) {
                switch (item->object.flags & OBJECT_KIND) {
                case OBJECT_SPRITE: {
                    sFeckSprite *sprite = (sFeckSprite *)item;
                    sPrimQuad quad;
                    sPrimQuad shadow;
                    int i;

                    if (g_feckFade < 255) {
                        quad = sprite->quad;
                        for (i = 0; i < 4; i++) {
                            quad.vertices[i].color = FADE(quad.vertices[i].color);
                        }
                    }
                    if (item->angle == 0) {
                        Feck_PlaceQuad(sprite, x, y);
                    } else {
                        Feck_PlaceTurnedQuad(sprite, x, y);
                    }
                    if (sprite->shadow) {
                        if (g_feckFade < 255) {
                            memcpy(&shadow, &quad, sizeof(shadow));
                        } else {
                            shadow = sprite->quad;
                        }
                        for (i = 3; i >= 0; i--) {
                            u8 alpha = GET_A(shadow.vertices[i].color);

                            alpha -= alpha >> 2;
                            shadow.vertices[i].color = Color_FromBytes(alpha, 0, 0, 0);
                            if (shadow.vertices[i].pos.x > 0.0f) {
                                shadow.vertices[i].pos.x += sprite->shadow;
                            }
                            if (shadow.vertices[i].pos.y > 0.0f) {
                                shadow.vertices[i].pos.y += sprite->shadow;
                            }
                            shadow.gsState = GS_STATE_BLEND_NO_DEPTH;
                        }
                        DRAW_QUAD(shadow);
                    }
                    if (g_feckFade < 255) {
                        DRAW_QUAD(quad);
                    } else {
                        DRAW_QUAD(sprite->quad);
                    }
                    break;
                }

                case OBJECT_TEXT: {
                    sFeckText *text = (sFeckText *)item;
                    sFeckTextStyle *style = text->style;

                    if (style) {
                        Fnt_SetColor(g_feckFade < 255 ? FADE(text->rgba) : text->rgba);
                        Game_SetFont(fonts[style->font], item->width, item->height);
                        Fnt_SetLetterSpacing(style->SpacingX);
                        if (style->font < 2) {
                            Fnt_SetLineSpacing(style->SpacingY + 2);
                        } else {
                            Fnt_SetLineSpacing(style->SpacingY);
                        }
                        Fnt_SetWindow(x, y, text->BoxWidth, text->BoxHeight, style->Clipped);
                        Fnt_DrawStringInWindow(style->Justify, text->string, g_FeckDrawImmediate);
                    }
                    break;
                }
                }
            } else {
                sFeckModel *model = (sFeckModel *)item;

                if (g_FeckDrawImmediate == 1) {
                    Prim_EndImmediate();
                }
                switch (item->object.flags & OBJECT_KIND) {
                case OBJECT_MODEL:
                    TexMan_SetClamp(FALSE);
                    VB_FE_DrawChar(g_game.systemTime, model->player, &model->rotation, &model->position);
                    TexMan_SetClamp(TRUE);
                    break;

                case OBJECT_SHAPE:
                    Camera_Use(&gFERdrCam);
                    TexMan_SetClamp(FALSE);
                    VB_FE_DrawShape(g_game.systemTime, g_feckShapes[0], &model->rotation, &model->position);
                    TexMan_SetClamp(TRUE);
                    break;
                }
                if (g_FeckDrawImmediate == 1) {
                    Prim_BeginImmediate();
                }
            }
            item->object.flags |= OBJECT_DRAWN;
        }
    }
    if (g_FeckDrawImmediate == 1) {
        Prim_EndImmediate();
    }
    TexMan_SetClamp(FALSE);
}

/* Puts the corners of a sprite in their places. */
void Feck_PlaceQuad(sFeckSprite *sprite, float x, float y) {
    sPrimVertex *vertices = sprite->quad.vertices;

    vertices[0].pos.x = x;
    vertices[0].pos.y = y;
    vertices[1].pos.x = x + sprite->item.width;
    vertices[1].pos.y = y;
    vertices[2].pos.x = x + sprite->item.width;
    vertices[2].pos.y = y + sprite->item.height;
    vertices[3].pos.x = x;
    vertices[3].pos.y = y + sprite->item.height;
}

/* Puts the corners of a sprite in their places, turned around its centre by its angle. */
void Feck_PlaceTurnedQuad(sFeckSprite *sprite, float x, float y) {
    float halfWidth = sprite->item.width * 0.5f;
    float halfHeight = sprite->item.height * 0.5f;
    float sine = Angle_Sin(sprite->item.angle);
    float cosine = Angle_Cos(sprite->item.angle);
    // Each side of the sprite, from its centre, by the sine and by the cosine: a corner takes two sides
    float sinRight = sine * halfWidth;
    float cosRight = cosine * halfWidth;
    float sinBottom = sine * halfHeight;
    float cosBottom = cosine * halfHeight;
    float sinLeft = sine * -halfWidth;
    float cosLeft = cosine * -halfWidth;
    float sinTop = sine * -halfHeight;
    float cosTop = cosine * -halfHeight;
    sPrimVertex *vertices = sprite->quad.vertices;

    x += halfWidth;
    y += halfHeight;
    vertices[0].pos.x = x + (cosLeft - sinTop);
    vertices[0].pos.y = y + (sinLeft + cosTop);
    vertices[1].pos.x = x + (cosRight - sinTop);
    vertices[1].pos.y = y + (sinRight + cosTop);
    vertices[2].pos.x = x + (cosRight - sinBottom);
    vertices[2].pos.y = y + (sinRight + cosBottom);
    vertices[3].pos.x = x + (cosLeft - sinBottom);
    vertices[3].pos.y = y + (sinLeft + cosBottom);
}
