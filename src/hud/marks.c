// marks.c -- what is drawn on the sand and over the players during the game: where the ball comes down, where
// an attack may go to, how strong a player is
//
// Names are invented unless noted. Heights of a few centimetres keep a mark from going through the sand.

#include "ball.h"
#include "camera.h"
#include "cameras.h"
#include "common.h"
#include "game.h"
#include "libc.h"
#include "marks.h"
#include "picture.h"
#include "player.h"
#include "plattack.h"
#include "plhit.h"
#include "prim.h"
#include "random.h"
#include "res.h"
#include "vec.h"

// Sets a quad up with a texture. The function that uses it has the local `phys`: see Res_Load()
#define LOAD_QUAD(quad, file, tag) \
    *(quad) = gPrimBufQuadIdentity; \
    (quad)->texture = Res_Load(file, NULL, 0, &phys, tag); \
    Rdr_TexConstruct((quad)->texture, phys); \
    (quad)->gsState = GS_STATE_BLEND_ON_TOP

// LOAD_QUAD() for a quad whose address is still to be worked out: `address` is read once
#define LOAD_QUAD_AT(address, file, tag) { \
        sPrimQuad *quad = address; \
        LOAD_QUAD(quad, file, tag); \
    }

#define HEAD_MARK_OFFSET    (-160.0f)           // from a head to the number over it, on the screen

// In whole points
typedef struct {
    int x;
    int y;
    int z;
} sScreenPlace;

#define HEAD_LENGTH         2.0f                // of the arrows
#define HEAD_HALF_WIDTH     1.0f
#define TAIL_MIN_LENGTH     0.5f
#define TAIL_MAX_LENGTH     8.0f                // where the texture ends

// The vector of a player, in metres: how far from him it begins, and its length. A scale by 1, as this
// one and the one of HEAD_HALF_WIDTH, leaves only the order of what is around it. The prototype has both.
#define VECTOR_GAP          0.5f
#define VECTOR_LENGTH       1.0f

// How far the place is that it goes to, in metres: red at the least, blue from the most on
#define VECTOR_MIN_DISTANCE 1.0f                // it does not show for less
#define VECTOR_MAX_DISTANCE 5.0f

static void VB_Markers_Init_BallHelper(void);
static void VB_Markers_Init_SpikeHelper(void);
static void Marks_InitBracket(int player);
static void Marks_LoadTarget(void);
static void Marks_InitArrows(void);
static void Marks_InitArrow(u8 index);
static void Marks_InitRing(int player);
static void Marks_InitBallOff(void);
static void Marks_InitPlayersOff(void);
static void Marks_InitVectors(void);
static void Marks_InitThrow(void);
static void Marks_InitJack(void);
static void Marks_InitBowls(void);
static void Marks_InitHeads(void);
static void Marks_FadeArrow(u8 index);
static void VB_Markers_Render_SpikeHelper(void);
static void Marks_DrawTarget(void);
static void Marks_DrawBracket(int player);
static void Marks_DrawRing(int player);
static void Marks_DrawHeadsInOrder(void);
static void Marks_DrawArrows(void);
static void Marks_DrawArrow(u8 index);
static void Marks_DrawVector(u8 player);
static void Marks_DrawHead(u8 player);
static void Marks_DrawPlayersOff(void);
static void Marks_DrawOffArrow(sPrimQuad *arrow, sPrimQuad *number, const sVec3 *position, f32 margin,
                               f32 inset, f32 scale, int isAlways);
static void Marks_DrawThrow(void);
static void Marks_DrawJack(void);
static void Marks_DrawBowls(void);
static void Marks_SetFlags(u32 flags);
static int  Marks_UpdateVector(u8 player);

static char s_playerOffFiles[NUM_MARK_PLAYERS][32] = {
    "play_1_off_arrow_tr.tex",
    "play_2_off_arrow_tr.tex",
    "play_3_off_arrow_tr.tex",
    "play_4_off_arrow_tr.tex"
};

// How thick the arrow of a throw is: a part of its width
f32 g_throwThickness = 0.05f;

sMarks g_marks;

/* Loads the textures, and sets everything up. (invented name) */
void Marks_Init(void) {
    memset(&g_marks, 0, sizeof(g_marks));
    VB_Markers_Init_BallHelper();
    Marks_InitArrows();
    Marks_InitHeads();
    Marks_InitVectors();
    VB_Markers_Init_SpikeHelper();
    Marks_InitBracket(0);
    Marks_InitBracket(1);
    Marks_InitBracket(2);
    Marks_InitBracket(3);
    Marks_InitRing(0);
    Marks_InitRing(1);
    Marks_InitRing(2);
    Marks_InitRing(3);
    Marks_InitBallOff();
    Marks_InitPlayersOff();
    Marks_InitThrow();
    Marks_InitJack();
    Marks_InitBowls();
}

/* Loads the texture of the target of a tutorial. (invented name) */
void Marks_InitTarget(void) {
    Marks_LoadTarget();
}

/* Draws what the flags show (invented name). */
void Marks_Draw(void) {
    if (g_marks.flags & MARKS_SPIKE_HELPER) {
        VB_Markers_Render_SpikeHelper();
    }
    if (g_marks.flags & (MARKS_AIM << 0)) {
        Marks_DrawBracket(0);
    }
    if (g_marks.flags & (MARKS_AIM << 1)) {
        Marks_DrawBracket(1);
    }
    if (g_marks.flags & (MARKS_AIM << 2)) {
        Marks_DrawBracket(2);
    }
    if (g_marks.flags & (MARKS_AIM << 3)) {
        Marks_DrawBracket(3);
    }
    if (g_marks.flags & MARKS_ARROWS) {
        Marks_DrawArrows();
    }
    if (g_marks.flags & (MARKS_STRENGTH << 0)) {
        Marks_DrawRing(0);
    }
    if (g_marks.flags & (MARKS_STRENGTH << 1)) {
        Marks_DrawRing(1);
    }
    if (g_marks.flags & (MARKS_STRENGTH << 2)) {
        Marks_DrawRing(2);
    }
    if (g_marks.flags & (MARKS_STRENGTH << 3)) {
        Marks_DrawRing(3);
    }
    if (g_marks.flags & MARKS_BALL_OFF) {
        Marks_DrawOffArrow(&g_marks.ballOffQuad, NULL, &g_balls[g_ballInPlay].position, 0.0f, 40.0f, 0.25f,
                           FALSE);
    }
    if (g_marks.flags & MARKS_PLAYERS_OFF) {
        Marks_DrawPlayersOff();
    }
    if (g_marks.flags & MARKS_JACK) {
        Marks_DrawJack();
    }
    if (g_marks.flags & MARKS_THROW) {
        Marks_DrawThrow();
    }
    if (g_marks.flags & MARKS_BOWLS) {
        Marks_DrawBowls();
    }
    if (g_marks.flags & MARKS_TARGET) {
        Marks_DrawTarget();
    }
}

/* Draws the numbers over the heads, unless g_switches.freecam_noHud hides them. (invented name) */
void Marks_DrawHeads(void) {
    if (!g_switches.freecam_noHud) {
        Marks_DrawHeadsInOrder();
    }
}

/* Sets the color of the mark of the place that the server aims at. (invented name) */
void Marks_SetServeColor(u8 alpha, u8 red, u8 green, u8 blue) {
    Quad_SetColorBytes(&g_marks.serve.quad, alpha, red, green, blue);
}

/* Sets the color of the vector of a player, from 0 to 255. (invented name) */
void Marks_SetVectorColor(u8 index, u8 alpha, u8 red, u8 green, u8 blue) {
    g_marks.vectorColor[index] = Color_FromBytes(alpha, red, green, blue);
}

/* Sets the color of the mark of the spike helper. Never called. (prototype name) */
void VB_Markers_SetColour_SpikeHelper(u8 alpha, u8 red, u8 green, u8 blue) {
    Quad_SetColorBytes(&g_marks.spikeHelper.quad, alpha, red, green, blue);
}

/* What the ring around the feet of a player shows. (invented name) */
void Marks_SetStrength(u8 player, f32 strength, f32 maxStrength, f32 oldStrength) {
    g_marks.strength[player] = strength;
    g_marks.maxStrength[player] = maxStrength;
    g_marks.oldStrength[player] = oldStrength;
}

/* Shows or hides the vector of a player. (invented name) */
void Marks_ShowVector(u8 player, int isShown) {
    if (isShown) {
        g_marks.flags |= MARKS_VECTOR << player;
    } else {
        g_marks.flags &= ~(MARKS_VECTOR << player);
    }
}

/* Does nothing. (prototype name) */
static void VB_Markers_Init_BallHelper(void) {
}

/* Does nothing. (prototype name) */
static void VB_Markers_Init_SpikeHelper(void) {
}

/* Sets up the bracket around the place that a player can send an attack to (invented name). */
static void Marks_InitBracket(int player) {
    void *phys;

    LOAD_QUAD_AT(&g_marks.middleSolid[0][player], "nbracket_middle_solid_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.middleSolid[1][player], "nbracket_middle_solid_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.middleBorder[0][player], "nbracket_middle_border_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.middleBorder[1][player], "nbracket_middle_border_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.topSolid[0][player], "nbracket_top_solid_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.topSolid[1][player], "nbracket_top_solid_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.topBorder[0][player], "nbracket_top_border_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.topBorder[1][player], "nbracket_top_border_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.bottomSolid[0][player], "nbracket_top_solid_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.bottomSolid[1][player], "nbracket_top_solid_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.bottomBorder[0][player], "nbracket_top_border_tr.tex", "spikeshape");
    LOAD_QUAD_AT(&g_marks.bottomBorder[1][player], "nbracket_top_border_tr.tex", "spikeshape");
    Vec3_Copy(&g_marks.aimFrom[player], &g_vec3Zero);
    Vec3_Copy(&g_marks.aimWay[player], &g_vec3Zero);
    g_marks.aimAngle[player] = 0;
    g_marks.aimAlpha[player] = 192;
    g_marks.aimAlphaStep[player] = 0;
}

/* Sets up the target of a tutorial (invented name). */
static void Marks_LoadTarget(void) {
    void *phys;
    sPrimQuad *quad = &g_marks.targetQuad;

    LOAD_QUAD(quad, "tut_target_tr.tex", "TutTarget");
    quad->vertices[0].color = Color_FromBytes(158, 255, 0, 0);
    quad->vertices[1].color = Color_FromBytes(158, 255, 0, 0);
    quad->vertices[2].color = Color_FromBytes(158, 255, 0, 0);
    quad->vertices[3].color = Color_FromBytes(158, 255, 0, 0);
    g_marks.targetLength = 3.0f;
    g_marks.targetWidth = 2.0f;
}

/* Sets up the two arrows on the sand. (invented name) */
static void Marks_InitArrows(void) {
    u32 i;

    for (i = 0; i < 2; i++) {
        Marks_InitArrow(i);
    }
}

/* Sets up one of the two arrows on the sand: red, and going from nowhere to nowhere. (invented name) */
static void Marks_InitArrow(u8 index) {
    void *phys;
    sMarkArrow *arrow = &g_marks.arrows[index];

    LOAD_QUAD_AT(&arrow->borderHead, "arrow_border_head_tr.tex", "arrowhead");
    LOAD_QUAD_AT(&arrow->borderTail, "arrow_border_tail_tr.tex", "arrowtail");
    LOAD_QUAD_AT(&arrow->solidHead, "arrow_solid_head_tr.tex", "arrowhead");
    LOAD_QUAD_AT(&arrow->solidTail, "arrow_solid_tail_tr.tex", "arrowtail");
    Vec3_Copy(&arrow->from, &g_vec3Zero);
    Vec3_Copy(&arrow->to, &g_vec3Zero);
    Marks_ColorArrow(index, 0);
    arrow->alpha = 192;
    arrow->alphaStep = 0;
}

/* Sets up what goes around the feet of a player (invented name). */
static void Marks_InitRing(int player) {
    void *phys;
    sPrimQuad *ring = &g_marks.ring[player];
    sPrimQuad *disk = &g_marks.disk[player];
    sPrimQuad *maxSolid = &g_marks.maxSolid[player];
    sPrimQuad *maxBorder = &g_marks.maxBorder[player];

    LOAD_QUAD(ring, "target_ring_tr.tex", "quality bar");
    LOAD_QUAD(maxSolid, "max_text_solid_tr.tex", "quality bar");
    LOAD_QUAD(disk, "target_disk_tr.tex", "quality bar");
    LOAD_QUAD(maxBorder, "max_text_border_tr.tex", "quality bar");
}

/* Sets a quad up as a white sprite, with the texture of a file. (invented name) */
static void Marks_LoadSprite(sPrimQuad *quad, char *file) {
    void *phys;

    *quad = gPrimBufSpriteIdentity;
    quad->texture = Res_Load(file, NULL, 0, &phys, file);
    Rdr_TexConstruct(quad->texture, phys);
    quad->gsState = GS_STATE_BLEND_NO_DEPTH;
    Quad_SetColor(quad, Color_FromBytes(255, 255, 255, 255));
}

/* Loads the arrow that shows where the ball is when it is not on the screen. (invented name) */
static void Marks_InitBallOff(void) {
    Marks_LoadSprite(&g_marks.ballOffQuad, "balloff_tr.tex");
}

/* Loads the arrows and the numbers that show where the players are, off the screen. (invented name) */
static void Marks_InitPlayersOff(void) {
    Marks_LoadSprite(&g_marks.playerOffQuads[0][0], "play_1_off_arrow_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[1][0], "play_2_off_arrow_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[2][0], "play_3_off_arrow_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[3][0], "play_4_off_arrow_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[0][1], "play_1_off_marker_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[1][1], "play_2_off_marker_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[2][1], "play_3_off_marker_tr.tex");
    Marks_LoadSprite(&g_marks.playerOffQuads[3][1], "play_4_off_marker_tr.tex");
}

/* Sets up the vectors of the players: blue, and nowhere. (invented name) */
static void Marks_InitVectors(void) {
    u32 i;

    for (i = 0; i < NUM_MARK_PLAYERS; i++) {
        Marks_SetVectorColor(i, 255, 0, 0, 255);
        Vec3_Copy(&g_marks.vectorFrom[i], &g_vec3Zero);
        Vec3_Copy(&g_marks.vectorTo[i], &g_vec3Zero);
        Vec3_Copy(&g_marks.vectorStart[i], &g_vec3Zero);
        Vec3_Copy(&g_marks.vector[i], &g_vec3Zero);
    }
}

/* Loads the arrow of a throw of Beach Bowls. (invented name) */
static void Marks_InitThrow(void) {
    void *phys;
    sPrimQuad *quad;

    quad = &g_marks.throwQuads[0];
    LOAD_QUAD(quad, "arrow_border_head_tr.tex", "arrow_border_head_tr");
    quad = &g_marks.throwQuads[1];
    LOAD_QUAD(quad, "arrow_border_tail_tr.tex", "arrow_border_tail_tr");
    quad = &g_marks.throwQuads[2];
    LOAD_QUAD(quad, "arrow_solid_head_tr.tex", "arrow_solid_head_tr");
    quad = &g_marks.throwQuads[3];
    LOAD_QUAD(quad, "arrow_solid_tail_tr.tex", "arrow_solid_tail_tr");
}

/* Loads the mark of the jack. (invented name) */
static void Marks_InitJack(void) {
    void *phys;
    sPrimQuad *quad = &g_marks.jackQuad;

    LOAD_QUAD(quad, "score_circle_tr.tex", "arrowhead");
}

/* Loads the marks of the bowls: those of each player have his arrow. (invented name) */
static void Marks_InitBowls(void) {
    u8 i;
    u8 j;
    u8 quad;
    u32 numQuads = MAX_MARK_BALLS;

    for (i = 0; i < NUM_MARK_PLAYERS; i++) {
        quad = i * numQuads;
        for (j = 0; j < numQuads; j++) {
            Marks_LoadSprite(&g_marks.bowlQuads[quad++], s_playerOffFiles[i]);
        }
    }
}

/* Loads the number over the head of a player (invented name). */
static void Marks_LoadHead(u8 player) {
    char file[128];
    void *phys;
    sPrimQuad *quad;

    sprintf(file, "play_%d_tr.tex", player + 1);
    quad = &g_marks.headQuads[player];
    *quad = gPrimBufSpriteIdentity;
    quad->texture = Res_Load(file, NULL, 0, &phys, "headMarker");
    Rdr_TexConstruct(quad->texture, phys);
    quad->gsState = GS_STATE_BLEND_NO_DEPTH;
}

/* Loads the numbers over the heads; they all have the size of the first. (invented name) */
static void Marks_InitHeads(void) {
    sPrimQuad *quad;

    Marks_LoadHead(0);
    Marks_LoadHead(1);
    Marks_LoadHead(2);
    Marks_LoadHead(3);
    g_marks.headAlpha = 255;
    g_marks.headAlphaStep = 0;
    quad = &g_marks.headQuads[0];
    g_marks.headWidth = quad->texture->width;
    g_marks.headHeight = quad->texture->height;
    g_marks.headHalfWidth = g_marks.headWidth / 2;
}

/* The alphas of the enabled arrows go on. (invented name) */
static void Marks_FadeArrows(void) {
    u32 i;

    if (!(g_marks.flags & MARKS_ARROWS)) {
        return;
    }
    for (i = 0; i < 2; i++) {
        if (Marks_IsArrowEnabled(i)) {
            Marks_FadeArrow(i);
        }
    }
}

/* The alpha of one arrow goes on, up to 255 or down to 0. (invented name) */
static void Marks_FadeArrow(u8 index) {
    sMarkArrow *arrow = &g_marks.arrows[index];

    if (arrow->alphaStep != 0) {
        if (255 - arrow->alpha < arrow->alphaStep) {
            arrow->alpha = 255;
            arrow->alphaStep = 0;
        } else if (arrow->alpha < -arrow->alphaStep) {
            arrow->alpha = 0;
            arrow->alphaStep = 0;
        } else {
            // sic: a scale of 1. All it does is to take the step to a float and back
            arrow->alpha += (int)(arrow->alphaStep * 1.0f);
        }
    }
}

/* The alpha of the ring of a player goes down. (invented name) */
static void Marks_FadeRing(int player) {
    if (g_marks.ringAlpha[player] < 8) {
        g_marks.ringAlpha[player] = 0;
    } else {
        g_marks.ringAlpha[player] -= 8;
    }
}

/* The alphas of the arrows and of the rings go on. (invented name) */
void Marks_UpdateAlphas(void) {
    Marks_FadeArrows();
    Marks_FadeRing(0);
    Marks_FadeRing(1);
    Marks_FadeRing(2);
    Marks_FadeRing(3);
}

/* Draws the place that the server aims at. Never called (invented name). */
void Marks_DrawServe(void) {
    sPrimQuad *quad = &g_marks.serve.quad;
    f32 size = g_marks.serve.radius * 2.0f;
    f32 x = g_marks.serve.position.x - g_marks.serve.radius;
    f32 y = 0.26f;
    f32 z = g_marks.serve.position.z - g_marks.serve.radius;

    quad->vertices[0].pos.x = x;
    quad->vertices[0].pos.y = y;
    quad->vertices[0].pos.z = size + z;
    quad->vertices[0].u = 0.0f;
    quad->vertices[0].v = 1.0f;
    quad->vertices[1].pos.x = size + x;
    quad->vertices[1].pos.y = y;
    quad->vertices[1].pos.z = size + z;
    quad->vertices[1].u = 1.0f;
    quad->vertices[1].v = 1.0f;
    quad->vertices[2].pos.x = size + x;
    quad->vertices[2].pos.y = y;
    quad->vertices[2].pos.z = z;
    quad->vertices[2].u = 1.0f;
    quad->vertices[2].v = 0.0f;
    quad->vertices[3].pos.x = x;
    quad->vertices[3].pos.y = y;
    quad->vertices[3].pos.z = z;
    quad->vertices[3].u = 0.0f;
    quad->vertices[3].v = 0.0f;
    Prim_AddQuad(quad);
}

/* Draws the mark of the spike helper on the ground. (prototype name) */
static void VB_Markers_Render_SpikeHelper(void) {
    sPrimQuad *quad = &g_marks.spikeHelper.quad;
    f32 size = g_marks.spikeHelper.radius * 2.0f;
    f32 x = g_marks.spikeHelper.position.x - g_marks.spikeHelper.radius;
    f32 y = 0.06f;
    f32 z = g_marks.spikeHelper.position.z - g_marks.spikeHelper.radius;

    quad->vertices[0].pos.x = x;
    quad->vertices[0].pos.y = y;
    quad->vertices[0].pos.z = size + z;
    quad->vertices[0].u = 0.0f;
    quad->vertices[0].v = 1.0f;
    quad->vertices[1].pos.x = size + x;
    quad->vertices[1].pos.y = y;
    quad->vertices[1].pos.z = size + z;
    quad->vertices[1].u = 1.0f;
    quad->vertices[1].v = 1.0f;
    quad->vertices[2].pos.x = size + x;
    quad->vertices[2].pos.y = y;
    quad->vertices[2].pos.z = z;
    quad->vertices[2].u = 1.0f;
    quad->vertices[2].v = 0.0f;
    quad->vertices[3].pos.x = x;
    quad->vertices[3].pos.y = y;
    quad->vertices[3].pos.z = z;
    quad->vertices[3].u = 0.0f;
    quad->vertices[3].v = 0.0f;
    Prim_AddQuad(quad);
}

/* Draws the target of a tutorial (invented name). */
static void Marks_DrawTarget(void) {
    sPrimQuad *quad = &g_marks.targetQuad;
    f32 width = g_marks.targetWidth;
    f32 length = g_marks.targetLength;
    f32 x = g_marks.target.x - width * 0.5f;
    f32 y = 0.06f;
    f32 z = g_marks.target.y - length * 0.5f;

    quad->vertices[0].pos.x = x;
    quad->vertices[0].pos.y = y;
    quad->vertices[0].pos.z = length + z;
    quad->vertices[0].u = 0.0f;
    quad->vertices[0].v = 1.0f;
    quad->vertices[1].pos.x = width + x;
    quad->vertices[1].pos.y = y;
    quad->vertices[1].pos.z = length + z;
    quad->vertices[1].u = 1.0f;
    quad->vertices[1].v = 1.0f;
    quad->vertices[2].pos.x = width + x;
    quad->vertices[2].pos.y = y;
    quad->vertices[2].pos.z = z;
    quad->vertices[2].u = 1.0f;
    quad->vertices[2].v = 0.0f;
    quad->vertices[3].pos.x = x;
    quad->vertices[3].pos.y = y;
    quad->vertices[3].pos.z = z;
    quad->vertices[3].u = 0.0f;
    quad->vertices[3].v = 0.0f;
    Prim_AddQuad(quad);
}

#define BRACKET_PARTS       6                   // for each side, the middle and the two ends
#define BRACKET_WIDTH       1.0f                // of each side, in metres. The first scale leaves no code
#define BRACKET_TREMBLES    0.75f               // Hit_GetHeld(): from here on

/* Draws the bracket around the place that a player can send an attack to. It trembles, more and more, once he
   has held the button for three quarters of the time that he had. (invented name) */
static void Marks_DrawBracket(int player) {
    sVBPlyrSpike *aim = &gVBPlyrSpike[player];
    int green = g_marks.aimGreen[player];
    f32 weight = aim->stage * 0.1f;
    f32 tremble;
    f32 trembleX;
    f32 trembleZ;
    sPrimQuad *quads[2 * BRACKET_PARTS];        // the insides, and then the borders
    sPrimQuad *middle;
    sPrimQuad *end;                             // the one at the top of a side, and then at its bottom
    sVec2 side;
    sVec2 way;
    int i;
    int j;

    g_player = &g_players[player];
    g_playerSkills = Player_GetSkills(g_player);
    tremble = Hit_GetHeld(FALSE) - BRACKET_TREMBLES;
    if (tremble < 0.0f) {
        tremble = 0.0f;
    }
    if (green < 0) {
        green = 0;
    }
    if (g_marks.aimAlphaStep[player] != 0) {
        if (255 - g_marks.aimAlpha[player] < g_marks.aimAlphaStep[player]) {
            g_marks.aimAlpha[player] = 255;
            g_marks.aimAlphaStep[player] = 0;
        } else if (g_marks.aimAlpha[player] < -g_marks.aimAlphaStep[player]) {
            g_marks.aimAlpha[player] = 0;
            g_marks.aimAlphaStep[player] = 0;
        } else {
            g_marks.aimAlpha[player] += (int)(g_marks.aimAlphaStep[player] * g_game.timeScale);
        }
    }
    if (g_marks.aimAlpha[player] == 0) {
        return;
    }
    quads[0] = &g_marks.middleSolid[0][player];
    quads[1] = &g_marks.topSolid[0][player];
    quads[2] = &g_marks.bottomSolid[0][player];
    quads[3] = &g_marks.middleSolid[1][player];
    quads[4] = &g_marks.topSolid[1][player];
    quads[5] = &g_marks.bottomSolid[1][player];
    quads[6] = &g_marks.middleBorder[0][player];
    quads[7] = &g_marks.topBorder[0][player];
    quads[8] = &g_marks.bottomBorder[0][player];
    quads[9] = &g_marks.middleBorder[1][player];
    quads[10] = &g_marks.topBorder[1][player];
    quads[11] = &g_marks.bottomBorder[1][player];
    g_marks.ringAlpha[player] = 0;
    middle = quads[0];
    Aim_GetTarget(aim, -1.0f, -1.0f, &middle->vertices[1].pos.x, &middle->vertices[1].pos.z, weight);
    Aim_GetTarget(aim, -1.0f, 1.0f, &middle->vertices[2].pos.x, &middle->vertices[2].pos.z, weight);
    Aim_GetTarget(aim, 0.0f, -1.0f, &side.x, &side.y, weight);
    side.x -= middle->vertices[1].pos.x;
    side.y -= middle->vertices[1].pos.z;
    way.x = middle->vertices[1].pos.x - middle->vertices[2].pos.x;
    way.y = middle->vertices[1].pos.z - middle->vertices[2].pos.z;
    Vec2_NormalizeFast(&side);
    Vec2_NormalizeFast(&way);
    Vec2_ScaleBy(&side, BRACKET_WIDTH);
    Vec2_ScaleBy(&way, 0.5f);
    middle->vertices[0].pos.x = middle->vertices[1].pos.x + side.x;
    middle->vertices[0].pos.z = middle->vertices[1].pos.z + side.y;
    middle->vertices[3].pos.x = middle->vertices[2].pos.x + side.x;
    middle->vertices[3].pos.z = middle->vertices[2].pos.z + side.y;
    end = quads[1];
    end->vertices[3].pos.x = middle->vertices[0].pos.x;
    end->vertices[3].pos.z = middle->vertices[0].pos.z;
    end->vertices[2].pos.x = middle->vertices[1].pos.x;
    end->vertices[2].pos.z = middle->vertices[1].pos.z;
    end->vertices[0].pos.x = end->vertices[3].pos.x + way.x;
    end->vertices[0].pos.z = end->vertices[3].pos.z + way.y;
    end->vertices[1].pos.x = end->vertices[2].pos.x + way.x;
    end->vertices[1].pos.z = end->vertices[2].pos.z + way.y;
    end = quads[2];
    end->vertices[0].pos.x = middle->vertices[3].pos.x;
    end->vertices[0].pos.z = middle->vertices[3].pos.z;
    end->vertices[1].pos.x = middle->vertices[2].pos.x;
    end->vertices[1].pos.z = middle->vertices[2].pos.z;
    end->vertices[3].pos.x = end->vertices[0].pos.x - way.x;
    end->vertices[3].pos.z = end->vertices[0].pos.z - way.y;
    end->vertices[2].pos.x = end->vertices[1].pos.x - way.x;
    end->vertices[2].pos.z = end->vertices[1].pos.z - way.y;
    middle = quads[3];
    Aim_GetTarget(aim, 1.0f, -1.0f, &middle->vertices[1].pos.x, &middle->vertices[1].pos.z, weight);
    Aim_GetTarget(aim, 1.0f, 1.0f, &middle->vertices[2].pos.x, &middle->vertices[2].pos.z, weight);
    Aim_GetTarget(aim, 0.0f, -1.0f, &side.x, &side.y, weight);
    side.x -= middle->vertices[1].pos.x;
    side.y -= middle->vertices[1].pos.z;
    way.x = middle->vertices[1].pos.x - middle->vertices[2].pos.x;
    way.y = middle->vertices[1].pos.z - middle->vertices[2].pos.z;
    Vec2_NormalizeFast(&side);
    Vec2_NormalizeFast(&way);
    Vec2_ScaleBy(&side, -BRACKET_WIDTH);        // to the other side
    Vec2_ScaleBy(&way, 0.5f);
    middle->vertices[0].pos.x = middle->vertices[1].pos.x + side.x;
    middle->vertices[0].pos.z = middle->vertices[1].pos.z + side.y;
    middle->vertices[3].pos.x = middle->vertices[2].pos.x + side.x;
    middle->vertices[3].pos.z = middle->vertices[2].pos.z + side.y;
    end = quads[4];
    end->vertices[3].pos.x = middle->vertices[0].pos.x;
    end->vertices[3].pos.z = middle->vertices[0].pos.z;
    end->vertices[2].pos.x = middle->vertices[1].pos.x;
    end->vertices[2].pos.z = middle->vertices[1].pos.z;
    end->vertices[0].pos.x = end->vertices[3].pos.x + way.x;
    end->vertices[0].pos.z = end->vertices[3].pos.z + way.y;
    end->vertices[1].pos.x = end->vertices[2].pos.x + way.x;
    end->vertices[1].pos.z = end->vertices[2].pos.z + way.y;
    end = quads[5];
    end->vertices[0].pos.x = middle->vertices[3].pos.x;
    end->vertices[0].pos.z = middle->vertices[3].pos.z;
    end->vertices[1].pos.x = middle->vertices[2].pos.x;
    end->vertices[1].pos.z = middle->vertices[2].pos.z;
    end->vertices[3].pos.x = end->vertices[0].pos.x - way.x;
    end->vertices[3].pos.z = end->vertices[0].pos.z - way.y;
    end->vertices[2].pos.x = end->vertices[1].pos.x - way.x;
    end->vertices[2].pos.z = end->vertices[1].pos.z - way.y;
    quads[0]->vertices[0].u = 1.0f;
    quads[0]->vertices[0].v = 1.0f;
    quads[0]->vertices[1].u = 0.0f;
    quads[0]->vertices[1].v = 1.0f;
    quads[0]->vertices[2].u = 0.0f;
    quads[0]->vertices[2].v = 0.0f;
    quads[0]->vertices[3].u = 1.0f;
    quads[0]->vertices[3].v = 0.0f;
    quads[1]->vertices[0].u = 1.0f;
    quads[1]->vertices[0].v = 0.0f;
    quads[1]->vertices[1].u = 0.0f;
    quads[1]->vertices[1].v = 0.0f;
    quads[1]->vertices[2].u = 0.0f;
    quads[1]->vertices[2].v = 1.0f;
    quads[1]->vertices[3].u = 1.0f;
    quads[1]->vertices[3].v = 1.0f;
    quads[2]->vertices[0].u = 1.0f;
    quads[2]->vertices[0].v = 1.0f;
    quads[2]->vertices[1].u = 0.0f;
    quads[2]->vertices[1].v = 1.0f;
    quads[2]->vertices[2].u = 0.0f;
    quads[2]->vertices[2].v = 0.0f;
    quads[2]->vertices[3].u = 1.0f;
    quads[2]->vertices[3].v = 0.0f;
    quads[3]->vertices[0].u = 0.0f;
    quads[3]->vertices[0].v = 1.0f;
    quads[3]->vertices[1].u = 1.0f;
    quads[3]->vertices[1].v = 1.0f;
    quads[3]->vertices[2].u = 1.0f;
    quads[3]->vertices[2].v = 0.0f;
    quads[3]->vertices[3].u = 0.0f;
    quads[3]->vertices[3].v = 0.0f;
    quads[4]->vertices[0].u = 0.0f;
    quads[4]->vertices[0].v = 0.0f;
    quads[4]->vertices[1].u = 1.0f;
    quads[4]->vertices[1].v = 0.0f;
    quads[4]->vertices[2].u = 1.0f;
    quads[4]->vertices[2].v = 1.0f;
    quads[4]->vertices[3].u = 0.0f;
    quads[4]->vertices[3].v = 1.0f;
    quads[5]->vertices[0].u = 0.0f;
    quads[5]->vertices[0].v = 1.0f;
    quads[5]->vertices[1].u = 1.0f;
    quads[5]->vertices[1].v = 1.0f;
    quads[5]->vertices[2].u = 1.0f;
    quads[5]->vertices[2].v = 0.0f;
    quads[5]->vertices[3].u = 0.0f;
    quads[5]->vertices[3].v = 0.0f;
    for (i = 0; i < BRACKET_PARTS; i++) {
        for (j = 0; j < 4; j++) {
            quads[i]->vertices[j].pos.y = g_marks.aimFrom[player].y;
            memcpy(&quads[i + BRACKET_PARTS]->vertices[j], &quads[i]->vertices[j], sizeof(sPrimVertex));
            quads[i]->vertices[j].color = Color_FromBytes(g_marks.aimAlpha[player] >> 1, 255, green, 0);
            quads[i + BRACKET_PARTS]->vertices[j].color =
                Color_FromBytes(g_marks.aimAlpha[player] >> 1, 255, 255, 255);
        }
    }
    trembleX = tremble * (Random_GetFloat() - 0.5f);
    trembleZ = tremble * (Random_GetFloat() - 0.5f);
    for (i = 0; i < 2 * BRACKET_PARTS; i++) {
        for (j = 0; j < 4; j++) {
            quads[i]->vertices[j].pos.x += trembleX;
            quads[i]->vertices[j].pos.z += trembleZ;
        }
        Prim_AddQuad(quads[i]);
    }
}

/* Does nothing. (prototype name) */
void VB_Markers_Render_ShotsAvailable(u32 player) {
}

#define RING_SCALE          1.4f                // the picture is wider than the ring

/*
 * Draws what goes around the feet of a player: a disk as wide as he is strong in the ring of what he can
 * reach. (invented name)
 */
static void Marks_DrawRing(int player) {
    u32 i;
    sPrimQuad *ring = &g_marks.ring[player];
    sPrimQuad *disk = &g_marks.disk[player];
    sPrimQuad *maxSolid = &g_marks.maxSolid[player];
    sPrimQuad *maxBorder = &g_marks.maxBorder[player];
    sPrimVertex *ringVertices = ring->vertices;
    sPrimVertex *diskVertices = disk->vertices;
    sPrimVertex *maxSolidVertices = maxSolid->vertices;
    sPrimVertex *maxBorderVertices = maxBorder->vertices;
    sVec2 way;
    f32 maxStrength;
    f32 strength;

    maxStrength = g_marks.maxStrength[player] + 0.2f;
    strength = g_marks.strength[player] + 0.2f;
    way.x = g_gameCam->eye.pos.x - g_players[player].position.x;
    way.y = g_gameCam->eye.pos.z - g_players[player].position.z;
    Vec2_NormalizeFast(&way);
    for (i = 0; i < 4; i++) {
        f32 right = (i + 1) % 4 / 2 - 0.5f;
        f32 up = 0.5f - i / 2;
        int green;

        green = (maxStrength - strength) * 800.0f - 40.0f;
        if (green > 230) {
            green = 230;
        }
        if (green < 0) {
            green = 0;
        }
        ringVertices[i].pos.x = g_players[player].position.x + right * RING_SCALE * maxStrength;
        ringVertices[i].pos.z = g_players[player].position.z + up * RING_SCALE * maxStrength;
        ringVertices[i].pos.y = 0.0f;
        ringVertices[i].u = right + 0.5f;
        ringVertices[i].v = up + 0.5f;
        ringVertices[i].color = Color_FromBytes(g_marks.ringAlpha[player] * 2, 255, 255, 255);
        diskVertices[i].pos.x = g_players[player].position.x + right * RING_SCALE * strength;
        diskVertices[i].pos.z = g_players[player].position.z + up * RING_SCALE * strength;
        diskVertices[i].pos.y = 0.0f;
        diskVertices[i].u = right + 0.5f;
        diskVertices[i].v = up + 0.5f;
        if (strength == maxStrength) {
            diskVertices[i].color = Color_FromBytes(g_marks.ringAlpha[player] * 2, 255, 0, 0);
        } else {
            diskVertices[i].color = Color_FromBytes(g_marks.ringAlpha[player] * 2, 255, green, 0);
            maxSolidVertices[i].color = Color_FromBytes(g_marks.ringAlpha[player] * 2, 64, 64, 64);
        }
        if (g_marks.flags & (MARKS_VECTOR << player)) {
            ringVertices[i].color = diskVertices[i].color = maxSolidVertices[i].color =
                Color_FromBytes(g_marks.ringAlpha[player] * 2, 255, 255, 0);
        }
        maxSolidVertices[i].pos.x = g_players[player].position.x + way.x * (maxStrength * 0.7f + 0.15f);
        maxSolidVertices[i].pos.z = g_players[player].position.z + way.y * (maxStrength * 0.7f + 0.15f);
        maxSolidVertices[i].pos.x += way.x * right * 0.3f - way.y * up * 0.6f;
        maxSolidVertices[i].pos.z += way.x * up * 0.6f + way.y * right * 0.3f;
        maxBorderVertices[i].pos.x = maxSolidVertices[i].pos.x;
        maxBorderVertices[i].pos.z = maxSolidVertices[i].pos.z;
        maxBorderVertices[i].pos.y = maxSolidVertices[i].pos.y = 0.0f;
        maxBorderVertices[i].u = maxSolidVertices[i].u = up + 0.5f;
        maxBorderVertices[i].v = maxSolidVertices[i].v = right + 0.5f;
        maxBorderVertices[i].color = Color_FromBytes(g_marks.ringAlpha[player], 255, 255, 255);
    }
    Prim_AddQuad(ring);
    Prim_AddQuad(disk);
    if (strength == maxStrength) {
        if (g_game.time % 96 < 48) {
            maxSolid->vertices[0].color = Color_FromBytes(g_marks.ringAlpha[player], 255, 0, 0);
            maxSolid->vertices[3].color = maxSolid->vertices[2].color = maxSolid->vertices[1].color =
                maxSolid->vertices[0].color;
            Prim_AddQuad(maxSolid);
            Prim_AddQuad(maxBorder);
        }
    }
}

/* Draws the numbers over the heads, from the nearest one to the farthest one, and then moves their alpha one
   step (invented name). */
static void Marks_DrawHeadsInOrder(void) {
    u8 order[NUM_MARK_PLAYERS];
    u8 count = 0;
    u8 i;
    u8 first;

    if ((g_marks.flags & (MARKS_HEAD << 0)) && g_marks.isOnScreen[0]) {
        order[count] = 0;
        count++;
    }
    if ((g_marks.flags & (MARKS_HEAD << 1)) && g_marks.isOnScreen[1]) {
        order[count] = 1;
        count++;
    }
    if ((g_marks.flags & (MARKS_HEAD << 2)) && g_marks.isOnScreen[2]) {
        order[count] = 2;
        count++;
    }
    if ((g_marks.flags & (MARKS_HEAD << 3)) && g_marks.isOnScreen[3]) {
        order[count] = 3;
        count++;
    }
    i = 0;
    while (i < count - 1) {
        if (g_marks.headScreen[order[i]].z < g_marks.headScreen[order[i + 1]].z) {
            first = order[i];
            order[i] = order[i + 1];
            order[i + 1] = first;
            i = 0;
        } else {
            i++;
        }
    }
    for (i = 0; i < count; i++) {
        Marks_DrawHead(order[i]);
    }
    if (g_marks.headAlphaStep != 0) {
        if (255 - g_marks.headAlpha < g_marks.headAlphaStep) {
            g_marks.headAlpha = 255;
            g_marks.headAlphaStep = 0;
        } else if (g_marks.headAlpha < -g_marks.headAlphaStep) {
            g_marks.headAlpha = 0;
            g_marks.isOnScreen[0] = FALSE;
            g_marks.isOnScreen[1] = FALSE;
            g_marks.isOnScreen[2] = FALSE;
            g_marks.isOnScreen[3] = FALSE;
            g_marks.headAlphaStep = 0;
        } else {
            g_marks.headAlpha += (int)(g_marks.headAlphaStep * g_game.timeScale);
        }
    }
}

/* Draws the vectors of the players. Never called (invented name). */
void Marks_DrawVectors(void) {
    u32 i;

    for (i = 0; i < NUM_MARK_PLAYERS; i++) {
        if (g_marks.flags & (MARKS_VECTOR << i)) {
            if (Marks_UpdateVector(i)) {
                Marks_DrawVector(i);
            }
        }
    }
}

/* Draws the enabled arrows. (invented name) */
static void Marks_DrawArrows(void) {
    u32 i;

    for (i = 0; i < 2; i++) {
        if (Marks_IsArrowEnabled(i)) {
            Marks_DrawArrow(i);
        }
    }
}

/* Draws an arrow on the sand: an inside of the colours of the arrow, and a white border (invented name). */
static void Marks_DrawArrow(u8 index) {
    sMarkArrow *arrow = &g_marks.arrows[index];
    sPrimQuad *solid;
    sPrimQuad *border;
    f32 fade;
    f32 length;                             // of the arrow, and then of its tail
    f32 x;
    f32 y;
    f32 z;
    u32 color;
    u32 tailColor;
    u32 white;
    sVec3 way;
    sVec3 side;

    if (arrow->flags & ARROW_HIDDEN) {
        return;
    }
    if (arrow->alpha == 0) {
        return;
    }
    fade = 1.0f;
    Vec3_Subtract(&way, &arrow->from, &arrow->to);
    length = Vec3_GetLength(&way);
    if (length == 0.0f) {
        return;
    }
    Vec3_NormalizeFast(&way);
    side.x = way.z;
    side.z = -way.x;
    Vec3_ScaleBy(&side, HEAD_HALF_WIDTH);       // sic: side.y was never set. Nothing reads it
    if (arrow->flags & ARROW_AIMED) {
        arrow->borderColor[0] = 255;
        arrow->borderColor[2] = 0;
        arrow->tailColor[1] = 255;
        arrow->tailColor[0] = 255;
        arrow->tailColor[2] = 0;
        // Sic: of the first arrow
        if (g_marks.arrows[0].power > 0) {
            arrow->borderColor[1] = g_marks.arrows[0].power;
        } else {
            arrow->borderColor[1] = 0;
        }
    } else if (arrow->flags & ARROW_BLINKS) {
        if (g_game.time % 64 < 32) {
            return;
        }
    }
    x = arrow->to.x;
    y = arrow->to.y;
    z = arrow->to.z;
    solid = &arrow->solidHead;
    solid->vertices[0].pos.x = x - side.x + way.x * HEAD_LENGTH;
    solid->vertices[0].pos.y = y;
    solid->vertices[0].pos.z = z - side.z + way.z * HEAD_LENGTH;
    solid->vertices[0].u = 0.0f;
    solid->vertices[0].v = 0.98f;
    color = Color_FromBytes(arrow->alpha, fade * arrow->borderColor[0], fade * arrow->borderColor[1],
                            fade * arrow->borderColor[2]);
    solid->vertices[0].color = color;
    solid->vertices[1].pos.x = x + side.x + way.x * HEAD_LENGTH;
    solid->vertices[1].pos.y = y;
    solid->vertices[1].pos.z = z + side.z + way.z * HEAD_LENGTH;
    solid->vertices[1].u = 1.0f;
    solid->vertices[1].v = 0.98f;
    solid->vertices[1].color = color;
    solid->vertices[2].pos.x = x + side.x;
    solid->vertices[2].pos.y = y;
    solid->vertices[2].pos.z = z + side.z;
    solid->vertices[2].u = 1.0f;
    solid->vertices[2].v = 0.02f;
    solid->vertices[2].color = color;
    solid->vertices[3].pos.x = x - side.x;
    solid->vertices[3].pos.y = y;
    solid->vertices[3].pos.z = z - side.z;
    solid->vertices[3].u = 0.0f;
    solid->vertices[3].v = 0.02f;
    solid->vertices[3].color = color;
    Prim_AddQuad(solid);
    arrow->borderHead.vertices[0] = arrow->solidHead.vertices[0];
    arrow->borderHead.vertices[1] = arrow->solidHead.vertices[1];
    arrow->borderHead.vertices[2] = arrow->solidHead.vertices[2];
    arrow->borderHead.vertices[3] = arrow->solidHead.vertices[3];
    border = &arrow->borderHead;
    white = Color_FromBytes(arrow->alpha, 255, 255, 255);
    border->vertices[0].color = white;
    border->vertices[3].color = white;
    border->vertices[2].color = white;
    border->vertices[1].color = white;
    Prim_AddQuad(border);
    length -= HEAD_LENGTH;
    if (length <= TAIL_MIN_LENGTH) {
        length = TAIL_MIN_LENGTH;
    }
    if (length > TAIL_MAX_LENGTH) {
        length = TAIL_MAX_LENGTH;
    }
    arrow->solidTail.vertices[3] = arrow->solidHead.vertices[0];
    arrow->solidTail.vertices[2] = arrow->solidHead.vertices[1];
    solid = &arrow->solidTail;
    Vec3_Subtract(&way, &arrow->from, &arrow->to);
    Vec3_NormalizeFast(&way);
    Vec3_ScaleBy(&way, length);
    solid->vertices[0].pos.x = solid->vertices[3].pos.x + way.x;
    solid->vertices[0].pos.y = y;
    solid->vertices[0].pos.z = solid->vertices[3].pos.z + way.z;
    solid->vertices[0].u = 0.0f;
    solid->vertices[0].v = length / TAIL_MAX_LENGTH;
    tailColor = Color_FromBytes(0, fade * arrow->tailColor[0], fade * arrow->tailColor[1],
                                fade * arrow->tailColor[2]);
    solid->vertices[0].color = tailColor;
    solid->vertices[1].pos.x = solid->vertices[2].pos.x + way.x;
    solid->vertices[1].pos.y = y;
    solid->vertices[1].pos.z = solid->vertices[2].pos.z + way.z;
    solid->vertices[1].u = 1.0f;
    solid->vertices[1].v = length / TAIL_MAX_LENGTH;
    solid->vertices[1].color = tailColor;
    solid->vertices[2].u = 1.0f;
    solid->vertices[2].v = 0.02f;
    solid->vertices[3].u = 0.0f;
    solid->vertices[3].v = 0.02f;
    Prim_AddQuad(solid);
    arrow->borderTail.vertices[0] = arrow->solidTail.vertices[0];
    arrow->borderTail.vertices[1] = arrow->solidTail.vertices[1];
    arrow->borderTail.vertices[2] = arrow->solidTail.vertices[2];
    arrow->borderTail.vertices[3] = arrow->solidTail.vertices[3];
    border = &arrow->borderTail;
    white = Color_FromBytes(arrow->alpha, 255, 255, 255);
    border->vertices[3].color = white;
    border->vertices[2].color = white;
    border->vertices[1].color = 0x7f7f7f;
    border->vertices[0].color = 0x7f7f7f;
    Prim_AddQuad(border);
}

/* Draws the vector of a player. (invented name) */
static void Marks_DrawVector(u8 player) {
    Prim_AddVector(&g_marks.vectorStart[player], &g_marks.vector[player],
                   g_marks.vectorColor[player]);
}

/* Draws the number over the head of a player. Its texture is loaded again when a person takes the place of
   the computer, or the other way, but it is the same file for both. (invented name) */
static void Marks_DrawHead(u8 player) {
    u8 isComputer = Player_IsComputer(&g_players[player]);
    sScreenPlace place;
    u32 color;

    if (isComputer != g_marks.isComputer[player]) {
        g_marks.isComputer[player] = isComputer;
        Marks_LoadHead(player);
    }
    place.x = g_marks.headScreen[player].x;
    place.y = g_marks.headScreen[player].y;
    place.z = g_marks.headScreen[player].z;
    color = Color_FromBytes(g_marks.headAlpha, 255, 255, 255);
    Quad_SetColor(&g_marks.headQuads[player], color);
    Quad_Set(&g_marks.headQuads[player], place.x - (f32)g_marks.headHalfWidth, place.y + 70.0f, 0.0f,
             g_marks.headWidth, g_marks.headHeight);
    Prim_AddSprite(&g_marks.headQuads[player]);
}

/* Draws where the ball in play is, when it is not on the screen: what Marks_Draw() does for MARKS_BALL_OFF.
   Never called. (invented name) */
void Marks_DrawBallOff(void) {
    Marks_DrawOffArrow(&g_marks.ballOffQuad, NULL, &g_balls[g_ballInPlay].position, 0.0f, 40.0f, 0.25f,
                       FALSE);
}

/* Draws where a player is, when he is not on the screen. (invented name) */
static void Marks_DrawPlayerOff(sPlayer *player) {
    Marks_DrawOffArrow(&g_marks.playerOffQuads[player->index][0],
                       &g_marks.playerOffQuads[player->index][1],
                       &player->anim.pose->pos[player->head], 0.0f, 30.0f, 0.5f, FALSE);
}

/* Draws where each player who is in the game is, when he is not on the screen. (invented name) */
static void Marks_DrawPlayersOff(void) {
    sPlayer *player;
    u8 i;

    for (i = 0; i < NUM_MARK_PLAYERS; i++) {
        player = &g_players[i];
        if (Player_IsPresent(player)) {
            Marks_DrawPlayerOff(player);
        }
    }
}

/*
 * Draws an arrow at the edge of the screen that shows the way to a place, and over it the number of a player,
 * if there is one. With `isAlways`, the arrow is drawn for a place on the screen too, and it points down at
 * it. (invented name)
 */
static void Marks_DrawOffArrow(sPrimQuad *arrow, sPrimQuad *number, const sVec3 *position, f32 margin,
                               f32 inset, f32 scale, int isAlways) {
    f32 bottom = PRIM_SCREEN_HEIGHT - margin;
    f32 right = PRIM_SCREEN_WIDTH - margin;
    f32 insetBottom = PRIM_SCREEN_HEIGHT - inset;
    f32 insetRight = PRIM_SCREEN_WIDTH - inset;
    u8 numOutside = 2;
    sVec3 screen;
    sVec2 place;
    sVec2 way;
    sVec2 length;
    sVec2 width;
    sVec2 corner0;
    sVec2 corner1;
    sVec2 corner2;
    sVec2 corner3;

    Camera_Project(&screen, position);
    if (screen.x < margin) {
        place.x = inset;
    } else if (screen.x > right) {
        place.x = insetRight;
    } else {
        place.x = screen.x;
        numOutside--;
    }
    if (screen.y < margin) {
        place.y = inset;
    } else if (screen.y > bottom) {
        place.y = insetBottom;
    } else {
        place.y = screen.y;
        numOutside--;
    }
    if (numOutside == 0 && !isAlways) {
        return;
    }
    if (place.x < inset) {
        place.x = inset;
    } else if (place.x > insetRight) {
        place.x = insetRight;
    }
    if (place.y < inset) {
        place.y = inset;
    } else if (place.y > insetBottom) {
        place.y = insetBottom;
    }
    if (numOutside != 0) {
        Vec2_Subtract(&way, &place, (sVec2 *)&screen);
        Vec2_NormalizeFast(&way);
    } else {
        way.x = 0.0f;
        way.y = -1.0f;
    }
    Vec2_Scale(&length, &way, arrow->texture->height * scale);
    width.x = way.y;
    width.y = -way.x;
    Vec2_ScaleBy(&width, arrow->texture->width * scale);
    corner0.x = -width.x - length.x;
    corner0.y = -width.y - length.y;
    corner1.x = width.x - length.x;
    corner1.y = width.y - length.y;
    corner2.x = width.x + length.x;
    corner2.y = width.y + length.y;
    corner3.x = -width.x + length.x;
    corner3.y = -width.y + length.y;
    arrow->vertices[0].pos.x = place.x + corner0.x;
    arrow->vertices[0].pos.y = place.y + corner0.y;
    arrow->vertices[0].u = 0.0f;
    arrow->vertices[0].v = 0.0f;
    arrow->vertices[1].pos.x = place.x + corner1.x;
    arrow->vertices[1].pos.y = place.y + corner1.y;
    arrow->vertices[1].u = 1.0f;
    arrow->vertices[1].v = 0.0f;
    arrow->vertices[2].pos.x = place.x + corner2.x;
    arrow->vertices[2].pos.y = place.y + corner2.y;
    arrow->vertices[2].u = 1.0f;
    arrow->vertices[2].v = 1.0f;
    arrow->vertices[3].pos.x = place.x + corner3.x;
    arrow->vertices[3].pos.y = place.y + corner3.y;
    arrow->vertices[3].u = 0.0f;
    arrow->vertices[3].v = 1.0f;
    Prim_AddSprite(arrow);
    if (number != NULL) {
        f32 numberWidth = number->texture->width;
        f32 numberHeight = number->texture->height;

        Vec2_ScaleBy(&way, 35.0f);
        Vec2_Offset(&place, &way);
        place.x -= numberWidth * 0.5f;
        place.y -= numberHeight * 0.5f;
        Quad_Set(number, place.x, place.y, 0.01f, numberWidth, numberHeight);
        Prim_AddSprite(number);
    }
}

/* Places a quad along a line. `side` is of length 1, at a right angle to it (invented name). */
static void Marks_SetQuadAlong(sPrimQuad *quad, const sVec3 *side, const sVec3 *from, const sVec3 *to,
                               f32 width, u32 color) {
    sVec3 offset;

    Vec3_Scale(&offset, side, width * 0.5f);
    quad->vertices[0].pos.x = from->x - offset.x;
    quad->vertices[0].pos.y = from->y - offset.y;
    quad->vertices[0].pos.z = from->z - offset.z;
    quad->vertices[0].u = 0.02f;
    quad->vertices[0].v = 0.98f;
    quad->vertices[0].color = color;
    quad->vertices[1].pos.x = to->x - offset.x;
    quad->vertices[1].pos.y = to->y - offset.y;
    quad->vertices[1].pos.z = to->z - offset.z;
    quad->vertices[1].u = 0.02f;
    quad->vertices[1].v = 0.02f;
    quad->vertices[1].color = color;
    quad->vertices[2].pos.x = to->x + offset.x;
    quad->vertices[2].pos.y = to->y + offset.y;
    quad->vertices[2].pos.z = to->z + offset.z;
    quad->vertices[2].u = 0.98f;
    quad->vertices[2].v = 0.02f;
    quad->vertices[2].color = color;
    quad->vertices[3].pos.x = from->x + offset.x;
    quad->vertices[3].pos.y = from->y + offset.y;
    quad->vertices[3].pos.z = from->z + offset.z;
    quad->vertices[3].u = 0.98f;
    quad->vertices[3].v = 0.98f;
    quad->vertices[3].color = color;
}

/* Places a quad along a line, as Marks_SetQuadAlong(), and draws it. With `isTwoSided` it does both again
   with `side` the other way. (invented name) */
static void Marks_DrawQuadAlong(sPrimQuad *quad, const sVec3 *side, const sVec3 *from, const sVec3 *to,
                                f32 width, u32 color, int isTwoSided) {
    Marks_SetQuadAlong(quad, side, from, to, width, color);
    Prim_AddQuad(quad);
    if (isTwoSided) {
        sVec3 otherSide;

        Vec3_Scale(&otherSide, side, -1.0f);
        Marks_SetQuadAlong(quad, &otherSide, from, to, width, color);
        Prim_AddQuad(quad);
    }
}

#define THROW_SHADOW_COLOR      0x40282828
#define THROW_LAYER_COLOR       0x407f4040
#define THROW_BORDER_COLOR      0x7f000000
#define THROW_LAYERS            5

/* Draws the arrow of a throw: its shadow on the sand, then its inside once for each layer, each lower than
   the last, to make it thick, and at last its border, on the top. (invented name) */
static void Marks_DrawThrow(void) {
    sPrimQuad *tail;
    sPrimQuad *head;
    sVec3 start;
    sVec3 neck;
    sVec3 end;
    sVec3 shadowStart;
    sVec3 shadowNeck;
    sVec3 shadowEnd;
    sVec3 layerStart;
    sVec3 layerNeck;
    sVec3 layerEnd;
    u8 i;

    Vec3_Copy(&start, &g_marks.throwStart);
    Vec3_Copy(&neck, &g_marks.throwNeck);
    Vec3_Copy(&end, &g_marks.throwEnd);
    tail = &g_marks.throwQuads[3];
    head = &g_marks.throwQuads[2];
    Vec3_Set(&shadowStart, start.x, 0.0f, start.z);
    Vec3_Set(&shadowNeck, neck.x, 0.0f, neck.z);
    Vec3_Set(&shadowEnd, end.x, 0.0f, end.z);
    Marks_SetQuadAlong(tail, &g_marks.throwSide, &shadowStart, &shadowNeck, 1.0f, THROW_SHADOW_COLOR);
    Marks_SetQuadAlong(head, &g_marks.throwSide, &shadowNeck, &shadowEnd, 1.0f, THROW_SHADOW_COLOR);
    tail->vertices[0].pos.y = 0.0f;
    tail->vertices[1].pos.y = 0.0f;
    tail->vertices[2].pos.y = 0.0f;
    tail->vertices[3].pos.y = 0.0f;
    head->vertices[0].pos.y = 0.0f;
    head->vertices[1].pos.y = 0.0f;
    head->vertices[2].pos.y = 0.0f;
    head->vertices[3].pos.y = 0.0f;
    Prim_AddQuad(tail);
    Prim_AddQuad(head);
    Vec3_Copy(&layerStart, &start);
    Vec3_Copy(&layerNeck, &neck);
    Vec3_Copy(&layerEnd, &end);
    for (i = 0; i < THROW_LAYERS; i++) {
        Vec3_Offset(&layerStart, &g_marks.throwDown);
        Vec3_Offset(&layerNeck, &g_marks.throwDown);
        Vec3_Offset(&layerEnd, &g_marks.throwDown);
        Marks_DrawQuadAlong(&g_marks.throwQuads[3], &g_marks.throwSide, &layerStart, &layerNeck, 1.0f,
                            THROW_LAYER_COLOR, TRUE);
        Marks_DrawQuadAlong(&g_marks.throwQuads[2], &g_marks.throwSide, &layerNeck, &layerEnd, 1.0f,
                            THROW_LAYER_COLOR, TRUE);
    }
    Marks_DrawQuadAlong(&g_marks.throwQuads[1], &g_marks.throwSide, &start, &neck, 1.0f, THROW_BORDER_COLOR,
                        TRUE);
    Marks_DrawQuadAlong(&g_marks.throwQuads[0], &g_marks.throwSide, &neck, &end, 1.0f, THROW_BORDER_COLOR,
                        TRUE);
}

/* Draws the mark of the jack. (invented name) */
static void Marks_DrawJack(void) {
    Prim_AddQuad(&g_marks.jackQuad);
}

/* Draws an arrow to each bowl of the players in `bowlers` (invented name). */
static void Marks_DrawBowls(void) {
    u8 i;
    u8 j;
    u32 numQuads = MAX_MARK_BALLS;

    for (i = 0; i < g_marks.numBowlers; i++) {
        u8 player = g_marks.bowlers[i];
        u32 quad = player * numQuads;

        for (j = 1; j < g_bowls.ball; j++) {
            if (g_bowls.throwers[j] == player) {
                sVec3 position;

                Vec3_Copy(&position, &g_balls[j].position);
                position.y += 0.5f;
                Marks_DrawOffArrow(&g_marks.bowlQuads[quad++], NULL, &position, 0.0f, 40.0f, 0.5f, TRUE);
            }
        }
    }
}

/* The alpha of the numbers over the heads, and how it changes in each frame. (invented name) */
void Marks_SetHeadAlpha(u8 alpha, s8 step) {
    g_marks.headAlpha = alpha;
    g_marks.headAlphaStep = step;
}

/* Shows what the flags say (MARKS_...). (invented name) */
void Marks_Show(u32 flags) {
    g_marks.flags |= flags;
    Marks_SetFlags(g_marks.flags);
}

/* Hides what the flags say (MARKS_...). (invented name) */
void Marks_Hide(u32 flags) {
    g_marks.flags &= ~flags;
    Marks_SetFlags(g_marks.flags);
}

/* Which of these flags (MARKS_...) are set: 0 if none is. (invented name) */
int Marks_IsShown(u32 flags) {
    return g_marks.flags & flags;
}

/* Sets all the flags; showing MARKS_SERVE starts its clock. (invented name) */
static void Marks_SetFlags(u32 flags) {
    g_marks.flags = flags;
    if (flags & MARKS_SERVE) {
        g_marks.serve.startTime = g_game.time;
    }
}

/* Sets where the vector of a player starts. Never called. (invented name) */
void Marks_SetVectorFrom(u8 player, const sVec3 *position) {
    Vec3_Set(&g_marks.vectorFrom[player], position->x, 0.1f, position->z);
}

/* Where a player can send an attack to: from where the ball will be, a way, its length and an angle. Never
   called. (invented name) */
void Marks_SetAttackAreaAngle(int player, const sVec2 *from, const sVec2 *way, u16 angle, f32 length) {
    g_marks.aimFrom[player].x = from->x;
    g_marks.aimFrom[player].z = from->y;
    g_marks.aimFrom[player].y = 0.1f;
    g_marks.aimWay[player].x = way->x * length;
    g_marks.aimWay[player].y = 0.0f;
    g_marks.aimWay[player].z = way->y * length;
    g_marks.aimAngle[player] = angle;
}

/* Where a player can send an attack to: from where the ball will be, a way, its length, and the width of the
   area at its two ends. (invented name) */
void Marks_SetAttackArea(int player, const sVec2 *from, const sVec2 *way, f32 length, f32 nearWidth,
                         f32 farWidth) {
    g_marks.aimFrom[player].x = from->x;
    g_marks.aimFrom[player].z = from->y;
    g_marks.aimFrom[player].y = 0.1f;
    g_marks.aimWay[player].x = way->x;
    g_marks.aimWay[player].y = 0.0f;
    g_marks.aimWay[player].z = way->y;
    g_marks.spikeConeLength[player] = length;
    g_marks.spikeConeNearWidth[player] = nearWidth;
    g_marks.spikeConeFarWidth[player] = farWidth;
}

/* The place that a player aims at. (invented name) */
void Marks_SetAim(int player, const sVec2 *place) {
    Vec2_Copy(&g_marks.aimPlace[player], place);
}

/* Sets `vectorTo` of every player: the vectors all point to that place. (invented name) */
void Marks_SetVectorsTo(f32 x, f32 z) {
    u32 i;

    for (i = 0; i < NUM_MARK_PLAYERS; i++) {
        sVec3 *to = &g_marks.vectorTo[i];

        Vec3_Set(to, x, 0.1f, z);
    }
}

/* Sets the size of the target of a tutorial. Never called. (invented name) */
void Marks_SetTargetSize(f32 width, f32 length) {
    g_marks.targetWidth = width;
    g_marks.targetLength = length;
}

/* Sets where the target of a tutorial is. Never called. (invented name) */
void Marks_SetTarget(const sVec2 *place) {
    Vec2_Copy(&g_marks.target, place);
}

/* Sets the color of the target of a tutorial. Never called. (invented name) */
void Marks_SetTargetColor(u8 alpha, u8 red, u8 green, u8 blue) {
    g_marks.targetQuad.vertices[0].color = Color_FromBytes(alpha, red, green, blue);
    g_marks.targetQuad.vertices[1].color = Color_FromBytes(alpha, red, green, blue);
    g_marks.targetQuad.vertices[2].color = Color_FromBytes(alpha, red, green, blue);
    g_marks.targetQuad.vertices[3].color = Color_FromBytes(alpha, red, green, blue);
}

/*
 * Works out the vector of a player: red when the place that it goes to is near, and blue when it is far.
 * FALSE if it is too near to show. (invented name)
 */
static int Marks_UpdateVector(u8 player) {
    sVec3 *from = &g_marks.vectorFrom[player];
    sVec3 *to = &g_marks.vectorTo[player];
    sVec3 *vector = &g_marks.vector[player];
    sVec3 *start = &g_marks.vectorStart[player];
    f32 length;
    f32 far;
    sVec3 offset;

    Vec3_Set(vector, to->x, from->y, to->z);
    Vec3_OffsetBack(vector, from);
    if (Float_Abs(vector->x) < 0.001f && Float_Abs(vector->y) < 0.001f && Float_Abs(vector->z) < 0.001f) {
        return FALSE;
    }
    length = Vec3_GetLength(vector);
    if (length > VECTOR_MAX_DISTANCE) {
        far = 1.0f;
    } else if (length < VECTOR_MIN_DISTANCE) {
        return FALSE;
    } else {
        far = (length - VECTOR_MIN_DISTANCE) / (VECTOR_MAX_DISTANCE - VECTOR_MIN_DISTANCE);
    }
    Marks_SetVectorColor(player, 255, (1.0f - far) * 255.0f, 0, far * 255.0f);
    Vec3_NormalizeFast(vector);
    Vec3_Copy(start, from);
    Vec3_Scale(&offset, vector, VECTOR_GAP);
    Vec3_Offset(start, &offset);
    Vec3_ScaleBy(vector, VECTOR_LENGTH);
    return TRUE;
}

/* Where an arrow on the sand begins. (invented name) */
void Marks_SetArrowFrom(u8 index, f32 x, f32 z) {
    Vec3_Set(&g_marks.arrows[index].from, x, 0.1f, z);
}

/* Where an arrow on the sand ends: its head. (invented name) */
void Marks_SetArrowTo(u8 index, f32 x, f32 z) {
    Vec3_Set(&g_marks.arrows[index].to, x, 0.1f, z);
}

/* The colours of an arrow: green for the first one and blue for the second if the ball can be attacked, or
   else red. One that is ARROW_AIMED keeps its own. The alpha of any of them becomes 224, and its fade stops.
   (invented name) */
void Marks_ColorArrow(u8 index, int isAttackable) {
    sMarkArrow *arrow = &g_marks.arrows[index];

    if (isAttackable) {
        if (!(arrow->flags & ARROW_AIMED)) {
            if (index == 0) {
                arrow->borderColor[0] = 0;
                arrow->borderColor[1] = 255;
                arrow->borderColor[2] = 0;
                arrow->tailColor[0] = 0;
                arrow->tailColor[1] = 255;
                arrow->tailColor[2] = 128;
            } else {
                arrow->borderColor[0] = 0;
                arrow->borderColor[1] = 0;
                arrow->borderColor[2] = 255;
                arrow->tailColor[0] = 0;
                arrow->tailColor[1] = 255;
                arrow->tailColor[2] = 128;
            }
        }
        Marks_SetArrowFade(index, 0);
    } else {
        if (!(arrow->flags & ARROW_AIMED)) {
            arrow->borderColor[0] = 255;
            arrow->borderColor[1] = 0;
            arrow->borderColor[2] = 0;
            arrow->tailColor[0] = 255;
            arrow->tailColor[1] = 255;
            arrow->tailColor[2] = 0;
        }
        Marks_SetArrowFade(index, 0);
    }
    Marks_SetArrowAlpha(index, 224);
}

/* Places the mark of the spike helper. Never called. (prototype name) */
void VB_Markers_SetSpikeHelper(f32 x, f32 z, f32 radius) {
    g_marks.spikeHelper.position.x = x;
    g_marks.spikeHelper.position.z = z;
    g_marks.spikeHelper.radius = radius;
}

/* Places the mark of the place that the server aims at. `serveSide` is not read. (invented name) */
void Marks_PlaceServe(f32 x, f32 z, u8 serveSide, f32 radius) {
    g_marks.serve.position.x = x;
    g_marks.serve.position.z = z;
    g_marks.serve.radius = radius;
}

/* Tells where the head of a player is (invented name). */
void Marks_SetHead(u8 player, const sVec3 *head) {
    sVec3 position;
    sVec3 screen;

    position.x = head->x;
    position.y = head->y + 0.2f;
    position.z = head->z;
    Camera_Project(&screen, &position);
    g_marks.headScreen[player].x = screen.x;
    g_marks.headScreen[player].y = screen.y + HEAD_MARK_OFFSET;
    g_marks.headScreen[player].z = screen.z;
    if (screen.z < 0.0f) {
        g_marks.isOnScreen[player] = FALSE;
    } else {
        g_marks.isOnScreen[player] = TRUE;
    }
}

/*
 * Works out the arrow of a throw: from the hand along the velocity, as far as the place where the ball comes
 * down is from the hand. (invented name)
 */
void Marks_SetThrow(const sVec3 *from, const sVec3 *velocity, const sVec3 *to, f32 power) {
    sVec3 way;
    sVec3 speed;
    sVec2 level;
    f32 scale = 1.0f / power;
    f32 distance;

    Vec3_Subtract(&way, to, from);
    Vec3_Scale(&speed, velocity, scale);
    distance = Vec3_GetLength(&way);
    Vec3_NormalizeFast(&way);
    level.x = speed.x;
    level.y = speed.z;
    Vec2_NormalizeFast(&level);
    distance /= Vec3_Dot(&speed, &way);
    Vec3_Scale(&g_marks.throwEnd, &speed, distance);
    Vec3_Offset(&g_marks.throwEnd, from);
    Vec3_Subtract(&g_marks.throwNeck, &g_marks.throwEnd, &speed);
    g_marks.throwStart = *from;
    g_marks.throwSide.x = level.y;
    g_marks.throwSide.y = 0.0f;
    g_marks.throwSide.z = -level.x;
    Vec3_Cross(&g_marks.throwDown, &speed, &g_marks.throwSide);
    Vec3_ScaleBy(&g_marks.throwDown, g_throwThickness);
}

/* Places the mark of the jack (invented name). */
void Marks_PlaceJack(f32 x, f32 y, f32 z) {
    sPrimQuad *quad = &g_marks.jackQuad;
    f32 halfWidth = 1.2f;

    quad->vertices[0].pos.x = x + halfWidth;
    quad->vertices[0].pos.y = y;
    quad->vertices[0].pos.z = z - halfWidth;
    quad->vertices[0].u = 1.0f;
    quad->vertices[0].v = 0.0f;
    quad->vertices[0].color = Color_FromBytes(255, 255, 255, 255);
    quad->vertices[1].pos.x = x - halfWidth;
    quad->vertices[1].pos.y = y;
    quad->vertices[1].pos.z = z - halfWidth;
    quad->vertices[1].u = 1.0f;
    quad->vertices[1].v = 1.0f;
    quad->vertices[1].color = Color_FromBytes(255, 255, 255, 255);
    quad->vertices[2].pos.x = x - halfWidth;
    quad->vertices[2].pos.y = y;
    quad->vertices[2].pos.z = z + halfWidth;
    quad->vertices[2].u = 0.0f;
    quad->vertices[2].v = 1.0f;
    quad->vertices[2].color = Color_FromBytes(255, 255, 255, 255);
    quad->vertices[3].pos.x = x + halfWidth;
    quad->vertices[3].pos.y = y;
    quad->vertices[3].pos.z = z + halfWidth;
    quad->vertices[3].u = 0.0f;
    quad->vertices[3].v = 0.0f;
    quad->vertices[3].color = Color_FromBytes(255, 255, 255, 255);
}

/* The players whose bowls are marked. (invented name) */
void Marks_SetBowlers(u8 *players, u8 count) {
    u8 i;

    g_marks.numBowlers = count;
    for (i = 0; i < count; i++) {
        g_marks.bowlers[i] = players[i];
    }
}

/* Enables both arrows. (invented name) */
void Marks_EnableArrows(void) {
    u32 i;

    for (i = 0; i < 2; i++) {
        Marks_EnableArrow(i);
    }
}

/* Disables both arrows. (invented name) */
void Marks_DisableArrows(void) {
    u32 i;

    for (i = 0; i < 2; i++) {
        Marks_DisableArrow(i);
    }
}
