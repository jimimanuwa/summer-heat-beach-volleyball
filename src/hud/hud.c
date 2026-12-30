// hud.c -- what is drawn over the picture: score, messages, statistics (the name of the unit is invented)
//
// Each element of the screen has a number, HUD_..., and a function that shows or hides what it
// is made of.
//

#include "cameras.h"
#include "fnt.h"
#include "fx.h"
#include "game.h"
#include "house.h"
#include "hud.h"
#include "igmenu.h"
#include "picture.h"
#include "player.h"
#include "profile.h"
#include "rdr.h"
#include "resdata.h"
#include "sound.h"
#include "texture.h"
#include "vec.h"

#define IS_SHOWN(element)       (g_hud.elements[(element) / 32] & (1 << ((element) % 32)))
#define REMEMBER(element)       (g_hud.elements[(element) / 32] |= 1 << ((element) % 32))
#define FORGET(element)         (g_hud.elements[(element) / 32] &= ~(1 << ((element) % 32)))

// Some of the texts: their lines in "unicode_us.txt", which below NUM_TEXTS are their places in g_texts too.
// Named after what they say there, or after the element that has them if that is a number or nothing
// (invented names)
enum {
    TEXT_SCORE_A = 1,                           // HUD_SCORE
    TEXT_SCORE_B = 2,
    TEXT_MINI_SCORE_A = 3,                      // HUD_MINI_SCORE
    TEXT_MINI_SCORE_B = 4,
    TEXT_NERD_SCORE_1 = 5,                      // HUD_NERD_SCORE, with TEXT_TIME_LEFT
    TEXT_NERD_SCORE_2 = 6,
    TEXT_NERD_MULTIPLIER_1 = 7,
    TEXT_NERD_MULTIPLIER_2 = 8,
    TEXT_TIME_LEFT = 9,                         // HUD_COUNTER too
    TEXT_HIGHLIGHTS = 27,                       // HUD_REPLAY, where TEXT_REPLAY can take its place
    TEXT_TUT_CONTINUE = 62,                     // HUD_CONTINUE
    TEXT_TUTORIALS_FIRST = 71,                  // what the tutorials say
    TEXT_DEMO_BOX = 86,                         // two empty ones among them, for HUD_DEMO_TEXT and
    TEXT_TUT_BOX = 99,                          // HUD_TUT_TEXT, which take the strings of the others
    TEXT_TUTORIALS_LAST = 288,
    TEXT_POINTS_1 = 318,                        // HUD_BOWLS_POINTS
    TEXT_POINTS_2 = 319,
    TEXT_POINTS_3 = 320,
    TEXT_POINTS_4 = 321,
    TEXT_BOWLS_CONTROLS_FIRST = 322,            // "AIM PITCH", "CAMERA", "CONFIRM"
    TEXT_BOWLS_CONTROLS_LAST = 325,             // "MARK BOWLS"
    TEXT_BOWLS_LEFT = 326,                      // "5 BOWLS LEFT TO SERVE". HUD_BOWLS_TURN
    TEXT_RESULT_PLAYERS = 327,                  // a line of HUD_RESULT for each player
    TEXT_ARCADE_MATCH_FIRST = 331,              // the two numbers of LoadScreen_SetArcadeMatch()
    TEXT_ARCADE_MATCH_LAST = 332,
    TEXT_COUNT_DOWN = 333,                      // HUD_COUNT_DOWN
    TEXT_UNLOCKED_FIRST = 334,                  // HUD_UNLOCKED
    TEXT_TEAM_STATS_FIRST = 339,                // HUD_TEAM_STATS: in each line A, a title and B
    TEXT_TEAM_POINTS = TEXT_TEAM_STATS_FIRST,   // "FINAL SCORE"
    TEXT_TEAM_STREAK = 342,                     // "WINNING STREAK"
    TEXT_TEAM_ATTACKS_WON = 345,                // "ATTACKS IN"
    TEXT_TEAM_ATTACKS_LOST = 348,               // "ATTACKS OUT"
    TEXT_TEAM_BEST_PLAYER = 351,                // "MOST VALUABLE PLAYER"
    TEXT_TEAM_STATS_LAST = 353,
    TEXT_SERVES_WON = 358,                      // HUD_PLAYER_STATS, from TEXT_PLAYER_STATS_FIRST on
    TEXT_SERVES_LOST = 359,
    TEXT_SERVES = 360,
    TEXT_ATTACKS_WON = 362,
    TEXT_ATTACKS_LOST = 363,
    TEXT_ATTACKS = 364,
    TEXT_BLOCKS_WON = 366,
    TEXT_BLOCKS_LOST = 367,
    TEXT_BLOCKS = 368,
    TEXT_PICK_UPS_WON = 370,
    TEXT_PICK_UPS_LOST = 371,
    TEXT_PICK_UPS = 372,
    TEXT_PLAYER_STATS_LAST = 429,
    TEXT_RULES_SETS = 430,                      // HUD_MATCH_RULES
    TEXT_RULES_POINTS = 431,
    TEXT_RULES_LAST = TEXT_RULES_POINTS,
    TEXT_TEMPERATURE = 432,                     // "86 F". HUD_VENUE
    TEXT_VENUE = 433,                           // see Hud_SetVenueText()
    TEXT_CUP = 434,                             // HUD_CUP
    TEXT_NEXT_DIFFICULTY = 435,                 // "TRY NEXT DIFFICULTY !"
    TEXT_CUP_TOURNAMENT = 436,                  // "TOURNAMENT 00"
    TEXT_NEXT_TOURNAMENT = 437,                 // "GO TO NEXT TOURNAMENT"
    TEXT_NOW_LOADING = 438,
    TEXT_HOUSE_CONTROLS_FIRST = 439,            // "LOOK", "ZOOM", "GOTO", "MOVE"
    TEXT_HOUSE_CONTROLS_LAST = 443,             // "AUTO"
    TEXT_CONTROLS = 444,                        // HUD_HOUSE_BUTTONS
    TEXT_INTERACT = 445,
    TEXT_NEXT = 457,
    TEXT_START_SKIP_ALL = 458,                  // "START BUTTON TO SKIP ALL"
    TEXT_START_CONTINUE = 459,                  // "START BUTTON TO CONTINUE"
    TEXT_START_EXIT = 460,                      // "START BUTTON TO EXIT"
    TEXT_CONTINUE = 461,
    TEXT_SKIP = 462,
    TEXT_DEMO = 463,
    TEXT_THROW_JACK = 735,                      // HUD_BOWLS_TURN, in the place of TEXT_BOWLS_LEFT
    TEXT_REPLAY = 736
};

#define SHORT_STAY              5500            // milliseconds before an element goes by itself
#define WIDEST_SCORE            9999999         // seven digits

char g_hudNamePictureNames[NUM_CHARACTERS][32] = {
    "abby_beckingham_tr.tex",
    "juliano_blanco_tr.tex",
    "roxy_munoz_tr.tex",
    "tia_kajiyama_tr.tex",
    "bradley_stewart_tr.tex",
    "megan_lionello_tr.tex",
    "hayley_reid_tr.tex",
    "nicole_slater_tr.tex",
    "jessica_johansson_tr.tex",
    "lance_wilson_tr.tex",
    "maximillion_lucas_tr.tex",
    "pierre_jonas_tr.tex",
    "pedro_courta_tr.tex",
    "hans_frugel_tr.tex",
    "mannequin_tr.tex",
    "tina_golding_tr.tex",
    "dummy_man_tr.tex",
    "hephaestus_tr.tex",
    "artemis_tr.tex",
    "enigma_tr.tex",
    "incognito_tr.tex"
};

char g_hudStatPictureNames[NUM_CHARACTERS][32] = {
    "abby_stats_tr.tex",
    "juliana_stats_tr.tex",
    "roxy_stats_tr.tex",
    "tia_stats_tr.tex",
    "bradley_stats_tr.tex",
    "megan_stats_tr.tex",
    "hayley_stats_tr.tex",
    "nicole_stats_tr.tex",
    "jessica_stats_tr.tex",
    "lance_stats_tr.tex",
    "maximilion_stats_tr.tex",
    "pierre_stats_tr.tex",
    "pedro_stats_tr.tex",
    "hans_stats_tr.tex",
    "mannequin_stats_tr.tex",
    "tina_stats_tr.tex",
    "dummy_stats_tr.tex",
    "hephaestus_stats_tr.tex",
    "artemis_stats_tr.tex",
    "enigma_stats_tr.tex",
    "incognito_stats_tr.tex"
};

static char holderNames[MAX_PLAYERS][32] = {
    "play_1_holder_tr.tex",
    "play_2_holder_tr.tex",
    "play_3_holder_tr.tex",
    "play_4_holder_tr.tex"
};

static char temperatures[13][8] = {           // of each level
    "95 F", "86 F", "77 F", "82 F", "82 F", "82 F", "69 F", "94 F", "89 F", "32 F", "95 F", "104 F", "89 F"
};

sHud      g_hud;
u32       g_storedElements[HUD_NUM_WORDS];      // g_hud.elements, as VB_Hud_StoreState() found it
                                                // (invented name)
sPrimQuad g_nameQuads[NUM_CHARACTERS];          // the names, written (invented name)
sPrimQuad gPlyrStatsQuad[NUM_CHARACTERS];       // the cards of HUD_STATS: name, country and skills
                                                // (prototype name)
sPrimQuad g_nameHolderQuads[MAX_PLAYERS];       // what holds each name (invented name)
u32       gPlyrColour[NUM_CHARACTERS];          // a colour for each character. Nothing reads them
sSpring   gSprPtM;
sSpring   gHudPtM[4];
char      g_bowlsLeftFormat[32];                // what HUD_BOWLS_TURN says: "%d BOWLS LEFT TO SERVE"
char      g_throwJackString[32];                // and "THROW JACK"
u16      *g_unlockTexts[NUM_UNLOCK_TEXTS];      // what each unlock is called, by its id: see profile.h.
                                                // NULL if the file has no text for it (invented name)

sRdrTexture *gpSetTex;                          // nothing uses it (prototype name)
int        gPlayrStatsCue;                       // the character on HUD_STATS and one, or 0
u16       *g_replayTexts[2];                    // "REPLAY" and "HIGHLIGHTS" (invented name)
static int s_countDownStep = 1000;
static u32 s_countDownTime = 0;
static u32 s_countDown = 10;
static int s_isCountDownSkipped = FALSE;

static void VB_Hud_SetDisplay_Counter(int show);
static void VB_Hud_SetDisplay_Score(int show);
static void VB_Hud_SetDisplay_Sets(int show);
static void VB_Hud_SetDisplay_Names(int show);
static void VB_Hud_SetDisplay_ServePlayer(int show);
static void VB_Hud_SetDisplay_ServeBar(int show);
static void VB_Hud_SetDisplay_Acclaim(int show);
static void VB_Hud_SetDisplay_GameStatus(int show);
static void VB_Hud_SetDisplay_Replay(int show);
static void VB_Hud_SetDisplay_Camera(int show);
static void VB_Hud_SetDisplay_Preview(int show);
static void VB_Hud_SetDisplay_PlyrStats(int show);
static void VB_Hud_SetDisplay_Skip(int show);
static void VB_Hud_SetDisplay_PressStartContinue(int show);
static void VB_Hud_SetDisplay_StartSign(int show);
static void VB_Hud_SetDisplay_Next(int show);
static void func_00140180(int show);
static void func_001401F0(int show);
static void VB_Hud_SetDisplay_StartSkipAll(int show);
static void VB_Hud_SetDisplay_StartContinue(int show);
static void VB_Hud_SetDisplay_StartExit(int show);
static void VB_Hud_SetDisplay_CrossNext(int show);
static void VB_Hud_SetDisplay_CrossContinue(int show);
static void VB_Hud_SetDisplay_CrossSkip(int show);
static void VB_Hud_SetDisplay_PlyrResults(int show);
static void VB_Hud_SetDisplay_TeamResults(int show);
static void VB_Hud_SetDisplay_IntroVS(int show);
static void VB_Hud_SetDisplay_MatchRules(int show);
static void VB_Hud_SetDisplay_MiniScore(int show);
static void VB_Hud_SetDisplay_HurryUp(int show);
static void VB_Hud_SetDisplay_Message(int show);
static void VB_Hud_SetDisplay_SetPoint(int show);
static void VB_Hud_SetDisplay_MatchPoint(int show);
static void VB_Hud_SetDisplay_Deuce(int show);
static void VB_Hud_SetDisplay_BowlsRounds(int show);
static void VB_Hud_SetDisplay_BowlsPoints(int show);
static void VB_Hud_SetDisplay_BowlsTie(int show);
static void VB_Hud_SetDisplay_BowlsTurn(int show);
static void VB_Hud_SetDisplay_BowlsControls(int show);
static void VB_Hud_SetDisplay_Players(int show);
static void VB_Hud_SetDisplay_BowlsWinner(int show);
static void VB_Hud_SetDisplay_Result(int show);
static void VB_Hud_SetDisplay_NerdScore(int show);
static void VB_Hud_SetDisplay_NerdMultiplier1(int show);
static void VB_Hud_SetDisplay_NerdMultiplier2(int show);
static void VB_Hud_SetDisplay_TwoNames(int show);
static void VB_Hud_SetDisplay_Ready(int show);
static void VB_Hud_SetDisplay_Go(int show);
static void VB_Hud_SetDisplay_NerdTimeUp(int show);
static void VB_Hud_SetDisplay_CountDown(int show);
static void VB_Hud_SetDisplay_Cup(int show);
static void VB_Hud_SetDisplay_Unlocked(int show);
static void VB_Hud_SetDisplay_HouseButtons(int show);
static void VB_Hud_SetDisplay_HouseControls(int show);
static void VB_Hud_SetDisplay_TutText(int show);
static void VB_Hud_SetDisplay_DemoText(int show);
static void VB_Hud_SetDisplay_TutOk(int show);
static void VB_Hud_SetDisplay_TutFailed(int show);
static void VB_Hud_SetDisplay_TutCongratulations(int show);
static void VB_Hud_SetDisplay_Continue(int show);
static void VB_Hud_SetDisplay_Demo(int show);
static void VB_Hud_SetDisplay_TutTriangle(int show);
static void VB_Hud_SetDisplay_TutSquare(int show);
static void VB_Hud_SetDisplay_TutCross(int show);
static void VB_Hud_SetDisplay_TutUp(int show);
static void VB_Hud_SetDisplay_TutDown(int show);
static void VB_Hud_SetDisplay_TutLeft(int show);
static void VB_Hud_SetDisplay_TutRight(int show);
static void VB_Hud_SetDisplay_TutLine(int show);
static void VB_Hud_SetDisplay_DemoLogo(int show);
static void VB_Hud_SetDisplay_Fade(int show);
void VB_Hud_Init_Timer(void);
void VB_Hud_Init_Score(void);
void VB_Hud_Init_Sets(void);
void VB_Hud_Init_Names(void);
void VB_Hud_Init_GameStatus(void);
void VB_Hud_Init_Start(void);
void VB_Hud_Init_Replay(void);
void VB_Hud_Init_Preview(void);
void VB_Hud_Init_PlyrStats(void);
void VB_Hud_Init_IntroVS(void);
void Hud_InitMiniScoreTexts(void);
void Hud_InitNerdScoreTexts(void);
void VB_Hud_Init_MiniScore(void);
void VB_Hud_Init_Message(void);
void Hud_InitCountDownText(void);
void Hud_ForgetAll(void);
void VB_Hud_UpdateAllComponents(u8 show);
void Hud_InitTurnStrings(void);
void Quad_LoadTexture(sPrimQuad *quad, char *file);
void VB_Hud_SetSpriteFlingEffect(int picture, u32 index, f32 x, f32 y);
static void Hud_ShowPlayerRounds(u32 picture, u8 count, int show, int isLit);
void VB_Hud_DisplaySprite(u32 picture);
static u8 Hud_UpdateFadeToBlack(int picture, u32 move, u32 time);
static u8 Hud_UpdateFadeFromBlack(int picture, u32 move, u32 time);
u8  Hud_UpdateCountDown(int index, u32 move, u32 time);
void VB_Hud_DisplayString(u32 text);
void LoadScreen_Show(u8 show);
void LoadScreen_ShowText(u8 show);
static void LoadScreen_ShowArcadeMatch(u8 show);
static void LoadScreen_ShowNames(u8 show);
static void LoadScreen_ShowPlain(u8 show);
static void VB_Hud_Update_PlyrStats(int show);

// The next two are inlines of ours: the names are invented

/* Fades a picture in over a second, or hides it at once: the fade out that it asks for does not start,
 * because Picture_Hide() has hidden the picture already. */
static inline void Picture_Fade(u32 picture, int show) {
    Picture_Hide(picture);
    if (show) {
        g_pictures[picture].isShown = TRUE;
        Picture_StartMove(picture, MOVE_FADE_IN, 1000);
    } else {
        Picture_StartMove(picture, MOVE_FADE_OUT, 250);
    }
}

/* Fades a text in over a second, or out in a quarter of one. */
static inline void Text_Fade(u32 text, int show) {
    if (show) {
        g_texts[text].isShown = TRUE;
        Text_StartMove(text, MOVE_FADE_IN, 1000);
    } else {
        Text_StartMove(text, MOVE_FADE_OUT, 250);
    }
}

/* Sets up the elements of the screen. (prototype name) */
void VB_Hud_Init(void) {
    Fnt_SetColor(Color_FromBytes(255, 0, 0, 0));
    VB_Hud_Init_Score();
    VB_Hud_Init_Sets();
    VB_Hud_Init_Names();
    VB_Hud_Init_GameStatus();
    VB_Hud_Init_Replay();
    VB_Hud_Init_Start();
    VB_Hud_Init_Preview();
    VB_Hud_Init_PlyrStats();
    VB_Hud_Init_IntroVS();
    Hud_InitMiniScoreTexts();
    VB_Hud_Init_Message();
    Hud_InitNerdScoreTexts();
    Hud_InitCountDownText();
    Hud_InitTurnStrings();
}

/* Loads the pictures of the characters: of the screen of statistics, or of a match. (prototype name) */
void VB_Hud_LoadSprites(eLoad load) {
    u32 i;

    switch (load) {
    case LOAD_MATCH:
        VB_Hud_Init_MiniScore();
        for (i = 0; i < NUM_CHARACTERS; i++) {
            Quad_LoadTexture(&g_nameQuads[i], g_hudNamePictureNames[i]);
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            Quad_LoadTexture(&g_nameHolderQuads[i], holderNames[i]);
        }
        Picture_SetFile(PICTURE_LOADING_NAME_1, g_hudNamePictureNames[g_hud.characters[0]]);
        Picture_SetFile(PICTURE_LOADING_NAME_2, g_hudNamePictureNames[g_hud.characters[1]]);
        Picture_SetFile(PICTURE_LOADING_NAME_3, g_hudNamePictureNames[g_hud.characters[2]]);
        Picture_SetFile(PICTURE_LOADING_NAME_4, g_hudNamePictureNames[g_hud.characters[3]]);
        break;

    case LOAD_FRONT_END:
        for (i = 0; i < NUM_CHARACTERS; i++) {
            Quad_LoadTexture(&gPlyrStatsQuad[i], g_hudStatPictureNames[i]);
        }
        break;

    case LOAD_LEVEL:
        break;
    }
}

/* Forgets the elements whose pictures have gone, and brings in the statistics that gPlayrStatsCue asks for
 * once the picture is free. (prototype name) */
void VB_Hud_Render(void) {
    static int numFrames = 0;                   // nothing reads it

    if (gPlayrStatsCue) {
        if (!g_pictures[PICTURE_STATS].isShown) {
            g_pictures[PICTURE_STATS].quad.texture = gPlyrStatsQuad[gPlayrStatsCue - 1].texture;
            VB_Hud_Update_PlyrStats(TRUE);
        }
    }
    numFrames++;
    if (!g_pictures[PICTURE_NAMES_FIRST].isShown) {
        FORGET(HUD_NAMES);
    }
    if (!g_pictures[PICTURE_SCORE].isShown) {
        FORGET(HUD_SCORE);
    }
    if (!g_pictures[PICTURE_READY].isShown) {
        FORGET(HUD_READY);
    }
    if (!g_pictures[PICTURE_GO].isShown) {
        FORGET(HUD_GO);
    }
    if (!g_pictures[PICTURE_NERD_TIME_UP].isShown) {
        FORGET(HUD_NERD_TIME_UP);
    }
    if (!g_pictures[PICTURE_HOUSE_CONTROLS_FIRST].isShown) {
        FORGET(HUD_HOUSE_CONTROLS);
    }
    if (!g_texts[TEXT_COUNT_DOWN].isShown) {
        FORGET(HUD_COUNT_DOWN);
        g_pictures[PICTURE_COUNT_DOWN_CONTINUE].isShown = FALSE;
        g_pictures[PICTURE_COUNT_DOWN_COUNTER].isShown = FALSE;
    }
    if (!g_pictures[PICTURE_SETS_A].isShown && !g_pictures[PICTURE_SETS_B].isShown) {
        FORGET(HUD_SETS);
    }
}

/* Is one of the four pictures of HUD_VENUE, or the picture of HUD_STATS, shown? (invented name) */
int Hud_IsVenueOrStatsShown(void) {
    if (g_pictures[PICTURE_VENUE_HOLDER].isShown || g_pictures[PICTURE_VENUE_LOGO].isShown
        || g_pictures[PICTURE_VENUE_BAR].isShown || g_pictures[PICTURE_VENUE_BORDER].isShown
        || g_pictures[PICTURE_STATS].isShown) {
        return TRUE;
    }
    return FALSE;
}

/* Are the pictures of the place and of the statistics gone? (prototype name) */
int VB_Hud_FEdone(void) {
    return !Hud_IsVenueOrStatsShown();
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_Timer(void) {
}

/* Clears the points of the score panel, and gives its two texts the second font. (prototype name) */
void VB_Hud_Init_Score(void) {
    g_hud.points[0] = 0;
    g_hud.points[1] = 0;
    g_texts[TEXT_SCORE_A].font = &g_game.fonts[1];
    g_texts[TEXT_SCORE_B].font = &g_game.fonts[1];
}

/* Clears the sets of the score panel. (prototype name) */
void VB_Hud_Init_Sets(void) {
    g_hud.sets[0] = 0;
    g_hud.sets[1] = 0;
}

/* Sets the first four colors of gPlyrColour. Color_FromBytes() halves each number, so the last bit is a guess
 * where the number is not round. (prototype name) */
void VB_Hud_Init_Names(void) {
    gPlyrColour[0] = Color_FromBytes(255, 0x8a, 0x16, 0x86);
    gPlyrColour[1] = Color_FromBytes(255, 0x40, 0xe2, 0x26);
    gPlyrColour[2] = Color_FromBytes(255, 255, 128, 0);
    gPlyrColour[3] = Color_FromBytes(255, 0x0f, 0x0f, 0x77);
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_ServePlayer(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_ServeBar(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_Acclaim(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_GameStatus(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_Start(void) {
}

/* The two strings that VB_Hud_SetDisplay_Replay() blinks. (prototype name) */
void VB_Hud_Init_Replay(void) {
    g_replayTexts[0] = Text_GetString(TEXT_REPLAY);
    g_replayTexts[1] = Text_GetString(TEXT_HIGHLIGHTS);
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_ButtonIcons(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_Camera(void) {
}

/* The strings that Hud_SetVenueText() puts beside the logo of the place. (prototype name) */
void VB_Hud_Init_Preview(void) {
    u32 i;

    for (i = 0; i < NUM_GAME_NAMES; i++) {
        g_hud.gameNames[i] = Text_GetString(TEXT_ARCADE + i);
    }
}

/* Clears the players' statistics panel. (prototype name) */
void VB_Hud_Init_PlyrStats(void) {
    gPlayrStatsCue = 0;
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_PlyrResults(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_TeamResults(void) {
}

/* Starts the move of gSprPtM toward (235, 160). (prototype name) */
void VB_Hud_Init_IntroVS(void) {
    Vec2_Set(&gSprPtM.position, 0.0f, 0.0f);
    Vec2_Set(&gSprPtM.velocity, 0.0f, 0.0f);
    Vec2_Set(&gSprPtM.start, 0.0f, 0.0f);
    Vec2_Set(&gSprPtM.target, 235.0f, 160.0f);
    gSprPtM.time = g_game.systemTime;
}

/* Gives the two texts of HUD_MINI_SCORE the second font, and a color with less alpha. That is sText.color: it
 * is seen from their next fade on. (invented name) */
void Hud_InitMiniScoreTexts(void) {
    g_texts[TEXT_MINI_SCORE_A].font = &g_game.fonts[1];
    g_texts[TEXT_MINI_SCORE_A].color = Color_FromBytes(128, 255, 255, 255);
    g_texts[TEXT_MINI_SCORE_B].font = &g_game.fonts[1];
    g_texts[TEXT_MINI_SCORE_B].color = Color_FromBytes(128, 255, 255, 255);
}

/* Gives the texts of HUD_NERD_SCORE and of the two multipliers the second font and a green color, and makes
 * the time (TEXT_TIME_LEFT) 1.9 times as large. (invented name) */
void Hud_InitNerdScoreTexts(void) {
    sRdrFnt *font = &g_game.fonts[1];
    u32 color = Color_FromBytes(128, 15, 255, 15);

    g_texts[TEXT_NERD_SCORE_1].font = font;
    g_texts[TEXT_NERD_SCORE_2].font = font;
    g_texts[TEXT_NERD_MULTIPLIER_1].font = font;
    g_texts[TEXT_NERD_MULTIPLIER_2].font = font;
    g_texts[TEXT_TIME_LEFT].font = font;
    g_texts[TEXT_NERD_SCORE_1].color = color;
    g_texts[TEXT_NERD_SCORE_2].color = color;
    g_texts[TEXT_NERD_MULTIPLIER_1].color = color;
    g_texts[TEXT_NERD_MULTIPLIER_2].color = color;
    g_texts[TEXT_TIME_LEFT].color = color;
    g_texts[TEXT_NERD_SCORE_1].drawnColor = color;
    g_texts[TEXT_NERD_SCORE_2].drawnColor = color;
    g_texts[TEXT_NERD_MULTIPLIER_1].drawnColor = color;
    g_texts[TEXT_NERD_MULTIPLIER_2].drawnColor = color;
    g_texts[TEXT_TIME_LEFT].drawnColor = color;
    g_texts[TEXT_TIME_LEFT].layout.scaleX = 1.9f;
    g_texts[TEXT_TIME_LEFT].layout.scaleY = 1.9f;
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_MiniScore(void) {
}

/* Does nothing. (prototype name) */
void VB_Hud_Init_HurryUp(void) {
}

/* Clears the message panel. (prototype name) */
void VB_Hud_Init_Message(void) {
    g_hud.msg_reason_back = -1;
    g_hud.msg_reason_front = -1;
    g_hud.foulPicture = -1;
    g_hud.msg_result_outcome = -1;
    g_hud.msg_result_team = -1;
    g_hud.hasWhite = FALSE;
}

/* Gives the text that counts down in HUD_COUNT_DOWN the second font, at twice the size. (invented name) */
void Hud_InitCountDownText(void) {
    sText *text = &g_texts[TEXT_COUNT_DOWN];

    text->layout.scaleX = 2.0f;
    text->layout.scaleY = 2.0f;
    text->font = &g_game.fonts[1];
}

void func_0013DC90(void) {
}

/* Finds what each unlock is called, in "unlockunicode_us.txt", and ends each text with a zero. (invented
   name) */
void Hud_FindUnlockTexts(void) {
    int i;

    for (i = NUM_UNLOCK_TEXTS - 1; i >= 0; i--) {
        u16 *string = Text_GetUnlockString(i);

        g_unlockTexts[i] = string;
        if (string) {
            while (!Text_IsEnd(string)) {
                string++;
            }
            *string = 0;
        }
    }
}

void func_0013DD28(void) {
}

/* Forgets every element: none counts as shown any more, but nothing is hidden. (invented name) */
void Hud_ForgetAll(void) {
    u32 i;

    for (i = 0; i < HUD_NUM_WORDS; i++) {
        g_hud.elements[i] = 0;
    }
}

/* Hides everything: at once, or in the way that each element goes. (prototype name) */
void VB_Hud_Clear(u8 isAtOnce) {
    u32 i;

    if (isAtOnce) {
        for (i = 0; i < NUM_PICTURES; i++) {
            Picture_Hide(i);
        }
        for (i = 0; i < NUM_TEXTS; i++) {
            Text_Hide(i);
        }
        Hud_ForgetAll();
    } else {
        VB_Hud_UpdateAllComponents(FALSE);
        Hud_ForgetAll();
    }
}

/* Shows or hides again all the elements that are on the screen. (prototype name) */
void VB_Hud_UpdateAllComponents(u8 show) {
    if (IS_SHOWN(HUD_COUNTER)) {
        VB_Hud_SetDisplay_Counter(show);
    }
    if (IS_SHOWN(HUD_SCORE)) {
        VB_Hud_SetDisplay_Score(show);
    }
    if (IS_SHOWN(HUD_SETS)) {
        VB_Hud_SetDisplay_Sets(show);
    }
    if (IS_SHOWN(HUD_NAMES)) {
        VB_Hud_SetDisplay_Names(show);
    }
    if (IS_SHOWN(HUD_SERVE_PLAYER)) {
        VB_Hud_SetDisplay_ServePlayer(show);
    }
    if (IS_SHOWN(HUD_SERVE_BAR)) {
        VB_Hud_SetDisplay_ServeBar(show);
    }
    if (IS_SHOWN(HUD_ACCLAIM)) {
        VB_Hud_SetDisplay_Acclaim(show);
    }
    if (IS_SHOWN(HUD_GAME_STATUS)) {
        VB_Hud_SetDisplay_GameStatus(show);
    }
    if (IS_SHOWN(HUD_REPLAY)) {
        VB_Hud_SetDisplay_Replay(show);
    }
    if (IS_SHOWN(HUD_CAMERA)) {
        VB_Hud_SetDisplay_Camera(show);
    }
    if (IS_SHOWN(HUD_VENUE)) {
        VB_Hud_SetDisplay_Preview(show);
    }
    if (IS_SHOWN(HUD_STATS)) {
        VB_Hud_SetDisplay_PlyrStats(show);
    }
    if (IS_SHOWN(HUD_SKIP)) {
        VB_Hud_SetDisplay_Skip(show);
    }
    if (IS_SHOWN(HUD_PRESS_START_CONTINUE)) {
        VB_Hud_SetDisplay_PressStartContinue(show);
    }
    if (IS_SHOWN(HUD_START_SIGN)) {
        VB_Hud_SetDisplay_StartSign(show);
    }
    if (IS_SHOWN(HUD_NEXT)) {
        VB_Hud_SetDisplay_Next(show);
    }
    if (IS_SHOWN(HUD_17)) {
        func_00140180(show);
    }
    if (IS_SHOWN(HUD_18)) {
        func_001401F0(show);
    }
    if (IS_SHOWN(HUD_START_SKIP_ALL)) {
        VB_Hud_SetDisplay_StartSkipAll(show);
    }
    if (IS_SHOWN(HUD_START_CONTINUE)) {
        VB_Hud_SetDisplay_StartContinue(show);
    }
    if (IS_SHOWN(HUD_START_EXIT)) {
        VB_Hud_SetDisplay_StartExit(show);
    }
    if (IS_SHOWN(HUD_CROSS_NEXT)) {
        VB_Hud_SetDisplay_CrossNext(show);
    }
    if (IS_SHOWN(HUD_CROSS_CONTINUE)) {
        VB_Hud_SetDisplay_CrossContinue(show);
    }
    if (IS_SHOWN(HUD_CROSS_SKIP)) {
        VB_Hud_SetDisplay_CrossSkip(show);
    }
    if (IS_SHOWN(HUD_PLAYER_STATS)) {
        VB_Hud_SetDisplay_PlyrResults(show);
    }
    if (IS_SHOWN(HUD_TEAM_STATS)) {
        VB_Hud_SetDisplay_TeamResults(show);
    }
    if (IS_SHOWN(HUD_MATCH_PLAYERS)) {
        VB_Hud_SetDisplay_IntroVS(show);
    }
    if (IS_SHOWN(HUD_MATCH_RULES)) {
        VB_Hud_SetDisplay_MatchRules(show);
    }
    if (IS_SHOWN(HUD_MINI_SCORE)) {
        VB_Hud_SetDisplay_MiniScore(show);
    }
    if (IS_SHOWN(HUD_HURRY_UP)) {
        VB_Hud_SetDisplay_HurryUp(show);
    }
    if (IS_SHOWN(HUD_MESSAGE)) {
        VB_Hud_SetDisplay_Message(show);
    }
    if (IS_SHOWN(HUD_SET_POINT)) {
        VB_Hud_SetDisplay_SetPoint(show);
    }
    if (IS_SHOWN(HUD_MATCH_POINT)) {
        VB_Hud_SetDisplay_MatchPoint(show);
    }
    if (IS_SHOWN(HUD_DEUCE)) {
        VB_Hud_SetDisplay_Deuce(show);
    }
    if (IS_SHOWN(HUD_BOWLS_ROUNDS)) {
        VB_Hud_SetDisplay_BowlsRounds(show);
    }
    if (IS_SHOWN(HUD_BOWLS_POINTS)) {
        VB_Hud_SetDisplay_BowlsPoints(show);
    }
    if (IS_SHOWN(HUD_BOWLS_TIE)) {
        VB_Hud_SetDisplay_BowlsTie(show);
    }
    if (IS_SHOWN(HUD_BOWLS_TURN)) {
        VB_Hud_SetDisplay_BowlsTurn(show);
    }
    if (IS_SHOWN(HUD_BOWLS_CONTROLS)) {
        VB_Hud_SetDisplay_BowlsControls(show);
    }
    if (IS_SHOWN(HUD_PLAYERS)) {
        VB_Hud_SetDisplay_Players(show);
    }
    if (IS_SHOWN(HUD_BOWLS_WINNER)) {
        VB_Hud_SetDisplay_BowlsWinner(show);
    }
    if (IS_SHOWN(HUD_RESULT)) {
        VB_Hud_SetDisplay_Result(show);
    }
    if (IS_SHOWN(HUD_NERD_SCORE)) {
        VB_Hud_SetDisplay_NerdScore(show);
    }
    if (IS_SHOWN(HUD_NERD_MULTIPLIER_1)) {
        VB_Hud_SetDisplay_NerdMultiplier1(show);
    }
    if (IS_SHOWN(HUD_NERD_MULTIPLIER_2)) {
        VB_Hud_SetDisplay_NerdMultiplier2(show);
    }
    if (IS_SHOWN(HUD_TWO_NAMES)) {
        VB_Hud_SetDisplay_TwoNames(show);
    }
    if (IS_SHOWN(HUD_READY)) {
        VB_Hud_SetDisplay_Ready(show);
    }
    if (IS_SHOWN(HUD_GO)) {
        VB_Hud_SetDisplay_Go(show);
    }
    if (IS_SHOWN(HUD_NERD_TIME_UP)) {
        VB_Hud_SetDisplay_NerdTimeUp(show);
    }
    if (IS_SHOWN(HUD_COUNT_DOWN)) {
        VB_Hud_SetDisplay_CountDown(show);
    }
    if (IS_SHOWN(HUD_CUP)) {
        VB_Hud_SetDisplay_Cup(show);
    }
    if (IS_SHOWN(HUD_UNLOCKED)) {
        VB_Hud_SetDisplay_Unlocked(show);
    }
    if (IS_SHOWN(HUD_HOUSE_BUTTONS)) {
        VB_Hud_SetDisplay_HouseButtons(show);
    }
    if (IS_SHOWN(HUD_HOUSE_CONTROLS)) {
        VB_Hud_SetDisplay_HouseControls(show);
    }
    if (IS_SHOWN(HUD_TUT_TEXT)) {
        VB_Hud_SetDisplay_TutText(show);
    }
    if (IS_SHOWN(HUD_DEMO_TEXT)) {
        VB_Hud_SetDisplay_DemoText(show);
    }
    if (IS_SHOWN(HUD_TUT_OK)) {
        VB_Hud_SetDisplay_TutOk(show);
    }
    if (IS_SHOWN(HUD_TUT_FAILED)) {
        VB_Hud_SetDisplay_TutFailed(show);
    }
    if (IS_SHOWN(HUD_TUT_CONGRATULATIONS)) {
        VB_Hud_SetDisplay_TutCongratulations(show);
    }
    if (IS_SHOWN(HUD_CONTINUE)) {
        VB_Hud_SetDisplay_Continue(show);
    }
    if (IS_SHOWN(HUD_DEMO)) {
        VB_Hud_SetDisplay_Demo(show);
    }
    if (IS_SHOWN(HUD_TUT_TRIANGLE)) {
        VB_Hud_SetDisplay_TutTriangle(show);
    }
    if (IS_SHOWN(HUD_TUT_SQUARE)) {
        VB_Hud_SetDisplay_TutSquare(show);
    }
    if (IS_SHOWN(HUD_TUT_CROSS)) {
        VB_Hud_SetDisplay_TutCross(show);
    }
    if (IS_SHOWN(HUD_TUT_UP)) {
        VB_Hud_SetDisplay_TutUp(show);
    }
    if (IS_SHOWN(HUD_TUT_DOWN)) {
        VB_Hud_SetDisplay_TutDown(show);
    }
    if (IS_SHOWN(HUD_TUT_LEFT)) {
        VB_Hud_SetDisplay_TutLeft(show);
    }
    if (IS_SHOWN(HUD_TUT_RIGHT)) {
        VB_Hud_SetDisplay_TutRight(show);
    }
    if (IS_SHOWN(HUD_TUT_LINE)) {
        VB_Hud_SetDisplay_TutLine(show);
    }
    if (IS_SHOWN(HUD_DEMO_LOGO)) {
        VB_Hud_SetDisplay_DemoLogo(show);
    }
    if (IS_SHOWN(HUD_FADE)) {
        VB_Hud_SetDisplay_Fade(show);
    }
}

/* Shows or hides an element. (prototype name) */
static void VB_Hud_UpdateComponent(u32 element, int show) {
    switch (element) {
    case HUD_COUNTER:
        VB_Hud_SetDisplay_Counter(show);
        break;

    case HUD_SCORE:
        VB_Hud_SetDisplay_Score(show);
        break;

    case HUD_SETS:
        VB_Hud_SetDisplay_Sets(show);
        break;

    case HUD_NAMES:
        VB_Hud_SetDisplay_Names(show);
        break;

    case HUD_SERVE_PLAYER:
        VB_Hud_SetDisplay_ServePlayer(show);
        break;

    case HUD_SERVE_BAR:
        VB_Hud_SetDisplay_ServeBar(show);
        break;

    case HUD_ACCLAIM:
        VB_Hud_SetDisplay_Acclaim(show);
        break;

    case HUD_GAME_STATUS:
        VB_Hud_SetDisplay_GameStatus(show);
        break;

    case HUD_REPLAY:
        VB_Hud_SetDisplay_Replay(show);
        break;

    case HUD_CAMERA:
        VB_Hud_SetDisplay_Camera(show);
        break;

    case HUD_VENUE:
        VB_Hud_SetDisplay_Preview(show);
        break;

    case HUD_STATS:
        VB_Hud_SetDisplay_PlyrStats(show);
        gPlayrStatsCue = 0;
        break;

    case HUD_SKIP:
        VB_Hud_SetDisplay_Skip(show);
        break;

    case HUD_PRESS_START_CONTINUE:
        VB_Hud_SetDisplay_PressStartContinue(show);
        break;

    case HUD_START_SIGN:
        VB_Hud_SetDisplay_StartSign(show);
        break;

    case HUD_NEXT:
        VB_Hud_SetDisplay_Next(show);
        break;

    case HUD_17:
        func_00140180(show);
        break;

    case HUD_18:
        func_001401F0(show);
        break;

    case HUD_START_SKIP_ALL:
        VB_Hud_SetDisplay_StartSkipAll(show);
        break;

    case HUD_START_CONTINUE:
        VB_Hud_SetDisplay_StartContinue(show);
        break;

    case HUD_START_EXIT:
        VB_Hud_SetDisplay_StartExit(show);
        break;

    case HUD_CROSS_NEXT:
        VB_Hud_SetDisplay_CrossNext(show);
        break;

    case HUD_CROSS_CONTINUE:
        VB_Hud_SetDisplay_CrossContinue(show);
        break;

    case HUD_CROSS_SKIP:
        VB_Hud_SetDisplay_CrossSkip(show);
        break;

    case HUD_PLAYER_STATS:
        VB_Hud_SetDisplay_PlyrResults(show);
        break;

    case HUD_TEAM_STATS:
        VB_Hud_SetDisplay_TeamResults(show);
        break;

    case HUD_MATCH_PLAYERS:
        VB_Hud_SetDisplay_IntroVS(show);
        break;

    case HUD_MATCH_RULES:
        VB_Hud_SetDisplay_MatchRules(show);
        break;

    case HUD_MINI_SCORE:
        VB_Hud_SetDisplay_MiniScore(show);
        break;

    case HUD_HURRY_UP:
        VB_Hud_SetDisplay_HurryUp(show);
        break;

    case HUD_MESSAGE:
        VB_Hud_SetDisplay_Message(show);
        break;

    case HUD_SET_POINT:
        VB_Hud_SetDisplay_SetPoint(show);
        break;

    case HUD_MATCH_POINT:
        VB_Hud_SetDisplay_MatchPoint(show);
        break;

    case HUD_DEUCE:
        VB_Hud_SetDisplay_Deuce(show);
        break;

    case HUD_BOWLS_ROUNDS:
        VB_Hud_SetDisplay_BowlsRounds(show);
        break;

    case HUD_BOWLS_POINTS:
        VB_Hud_SetDisplay_BowlsPoints(show);
        break;

    case HUD_BOWLS_TIE:
        VB_Hud_SetDisplay_BowlsTie(show);
        break;

    case HUD_BOWLS_TURN:
        VB_Hud_SetDisplay_BowlsTurn(show);
        break;

    case HUD_BOWLS_CONTROLS:
        VB_Hud_SetDisplay_BowlsControls(show);
        break;

    case HUD_PLAYERS:
        VB_Hud_SetDisplay_Players(show);
        break;

    case HUD_BOWLS_WINNER:
        VB_Hud_SetDisplay_BowlsWinner(show);
        break;

    case HUD_RESULT:
        VB_Hud_SetDisplay_Result(show);
        break;

    case HUD_NERD_SCORE:
        VB_Hud_SetDisplay_NerdScore(show);
        break;

    case HUD_NERD_MULTIPLIER_1:
        VB_Hud_SetDisplay_NerdMultiplier1(show);
        break;

    case HUD_NERD_MULTIPLIER_2:
        VB_Hud_SetDisplay_NerdMultiplier2(show);
        break;

    case HUD_TWO_NAMES:
        VB_Hud_SetDisplay_TwoNames(show);
        break;

    case HUD_READY:
        VB_Hud_SetDisplay_Ready(show);
        break;

    case HUD_GO:
        VB_Hud_SetDisplay_Go(show);
        break;

    case HUD_NERD_TIME_UP:
        VB_Hud_SetDisplay_NerdTimeUp(show);
        break;

    case HUD_COUNT_DOWN:
        VB_Hud_SetDisplay_CountDown(show);
        break;

    case HUD_CUP:
        VB_Hud_SetDisplay_Cup(show);
        break;

    case HUD_UNLOCKED:
        VB_Hud_SetDisplay_Unlocked(show);
        break;

    case HUD_HOUSE_BUTTONS:
        VB_Hud_SetDisplay_HouseButtons(show);
        break;

    case HUD_HOUSE_CONTROLS:
        VB_Hud_SetDisplay_HouseControls(show);
        break;

    case HUD_TUT_TEXT:
        VB_Hud_SetDisplay_TutText(show);
        break;

    case HUD_DEMO_TEXT:
        VB_Hud_SetDisplay_DemoText(show);
        break;

    case HUD_TUT_OK:
        VB_Hud_SetDisplay_TutOk(show);
        break;

    case HUD_TUT_FAILED:
        VB_Hud_SetDisplay_TutFailed(show);
        break;

    case HUD_TUT_CONGRATULATIONS:
        VB_Hud_SetDisplay_TutCongratulations(show);
        break;

    case HUD_CONTINUE:
        VB_Hud_SetDisplay_Continue(show);
        break;

    case HUD_DEMO:
        VB_Hud_SetDisplay_Demo(show);
        break;

    case HUD_TUT_TRIANGLE:
        VB_Hud_SetDisplay_TutTriangle(show);
        break;

    case HUD_TUT_SQUARE:
        VB_Hud_SetDisplay_TutSquare(show);
        break;

    case HUD_TUT_CROSS:
        VB_Hud_SetDisplay_TutCross(show);
        break;

    case HUD_TUT_UP:
        VB_Hud_SetDisplay_TutUp(show);
        break;

    case HUD_TUT_DOWN:
        VB_Hud_SetDisplay_TutDown(show);
        break;

    case HUD_TUT_LEFT:
        VB_Hud_SetDisplay_TutLeft(show);
        break;

    case HUD_TUT_RIGHT:
        VB_Hud_SetDisplay_TutRight(show);
        break;

    case HUD_TUT_LINE:
        VB_Hud_SetDisplay_TutLine(show);
        break;

    case HUD_DEMO_LOGO:
        VB_Hud_SetDisplay_DemoLogo(show);
        break;

    case HUD_FADE:
        VB_Hud_SetDisplay_Fade(show);
        break;

    case 0:
    default:
        break;
    }
}

/* Does nothing. (prototype name) */
void VB_Hud_SetDisplay(int display) {
}

/* Shows an element, HUD_.... Does nothing if it counts as shown already. */
void Hud_Show(u32 element) {
    if (!IS_SHOWN(element)) {
        REMEMBER(element);
        VB_Hud_UpdateComponent(element, TRUE);
    }
}

/* Hides an element, HUD_..., in its own way: some go at once, and others fade or slide out. Does nothing if
 * it does not count as shown. */
void Hud_Hide(u32 element) {
    if (IS_SHOWN(element)) {
        FORGET(element);
        VB_Hud_UpdateComponent(element, FALSE);
    }
}

/* Shows an element if it is hidden, and hides it if it is shown. (invented name) */
void Hud_Toggle(u32 element) {
    if (IS_SHOWN(element)) {
        FORGET(element);
        VB_Hud_UpdateComponent(element, FALSE);
    } else {
        REMEMBER(element);
        VB_Hud_UpdateComponent(element, TRUE);
    }
}

int Hud_IsShown(u32 element) {
    return (g_hud.elements[element / 32] >> (element % 32)) & 1;
}

/* Remembers which elements are shown. (prototype name) */
void VB_Hud_StoreState(void) {
    u32 i;

    for (i = 0; i < HUD_NUM_WORDS; i++) {
        g_storedElements[i] = g_hud.elements[i];
    }
}

/* Goes back to the elements that VB_Hud_StoreState() found, and shows them. An element that was shown since
 * then no longer counts as shown, but it stays on the screen. (prototype name) */
void VB_Hud_RestoreState(void) {
    u32 i;

    for (i = 0; i < HUD_NUM_WORDS; i++) {
        g_hud.elements[i] = g_storedElements[i];
    }
    VB_Hud_UpdateAllComponents(TRUE);
}

/* Writes the points in the texts of HUD_SCORE and HUD_MINI_SCORE: from 20 on they are smaller, because
 * both digits are wide. (prototype name) */
void VB_Hud_SetScore(u32 pointsA, u32 pointsB) {
    char string[32];
    f32 large;
    f32 small;

    g_hud.points[0] = pointsA;
    g_hud.points[1] = pointsB;
    sprintf(string, "%d", pointsA);
    Fnt_Widen(g_texts[TEXT_SCORE_A].string, string);
    Fnt_Widen(g_texts[TEXT_MINI_SCORE_A].string, string);
    sprintf(string, "%d", pointsB);
    Fnt_Widen(g_texts[TEXT_SCORE_B].string, string);
    Fnt_Widen(g_texts[TEXT_MINI_SCORE_B].string, string);
    if (pointsA < 20) {
        large = 0.9f;
        small = 0.55f;
    } else {
        large = 0.7f;
        small = 0.45f;
    }
    g_texts[TEXT_SCORE_A].layout.scaleX = large;
    g_texts[TEXT_SCORE_A].layout.scaleY = large;
    g_texts[TEXT_MINI_SCORE_A].layout.scaleX = small;
    g_texts[TEXT_MINI_SCORE_A].layout.scaleY = small;
    if (pointsB < 20) {
        large = 0.9f;
        small = 0.55f;
    } else {
        large = 0.7f;
        small = 0.45f;
    }
    g_texts[TEXT_SCORE_B].layout.scaleX = large;
    g_texts[TEXT_SCORE_B].layout.scaleY = large;
    g_texts[TEXT_MINI_SCORE_B].layout.scaleX = small;
    g_texts[TEXT_MINI_SCORE_B].layout.scaleY = small;
    Text_PlaceByIndex(TEXT_SCORE_A);
    Text_PlaceByIndex(TEXT_SCORE_B);
    Text_PlaceByIndex(TEXT_MINI_SCORE_A);
    Text_PlaceByIndex(TEXT_MINI_SCORE_B);
}

/* Writes the scores of HUD_NERD_SCORE, in narrower letters from eight digits on. (invented name) */
void Hud_SetNerdScores(int score1, int score2) {
    char string[32];

    sprintf(string, "%d", score1);
    Fnt_Widen(g_texts[TEXT_NERD_SCORE_1].string, string);
    if (score1 > WIDEST_SCORE) {
        g_texts[TEXT_NERD_SCORE_1].layout.scaleX = 0.7f;
    } else {
        g_texts[TEXT_NERD_SCORE_1].layout.scaleX = 1.0f;
    }
    Text_PlaceByIndex(TEXT_NERD_SCORE_1);
    sprintf(string, "%d", score2);
    Fnt_Widen(g_texts[TEXT_NERD_SCORE_2].string, string);
    if (score2 > WIDEST_SCORE) {
        g_texts[TEXT_NERD_SCORE_2].layout.scaleX = 0.7f;
    } else {
        g_texts[TEXT_NERD_SCORE_1].layout.scaleX = 1.0f;       // BUG: TEXT_NERD_SCORE_2 was meant
    }
    Text_PlaceByIndex(TEXT_NERD_SCORE_2);
}

/* Writes the time left in TEXT_TIME_LEFT, which HUD_NERD_SCORE and HUD_COUNTER show. It turns to another
 * colour while the time stands still. Color_FromBytes() halves the numbers, so the 15 is a guess: 14 gives
 * the same color. (invented name) */
void Hud_SetTimeLeft(int seconds, int isFrozen) {
    char string[32];

    if (isFrozen) {
        g_texts[TEXT_TIME_LEFT].drawnColor = Color_FromBytes(128, 15, 15, 255);
    } else {
        g_texts[TEXT_TIME_LEFT].drawnColor = Color_FromBytes(128, 15, 255, 15);
    }
    sprintf(string, "%d", seconds);
    Fnt_Widen(g_texts[TEXT_TIME_LEFT].string, string);
    Text_PlaceByIndex(TEXT_TIME_LEFT);
}

/* Writes the multiplier of a player, "x2" and so on, in the text of HUD_NERD_MULTIPLIER_1 (player 0) or
 * HUD_NERD_MULTIPLIER_2. It does not show it. (invented name) */
void Hud_SetMultiplier(int multiplier, u8 player) {
    char string[32];

    sprintf(string, "x%d", multiplier);
    if (player) {
        Fnt_Widen(g_texts[TEXT_NERD_MULTIPLIER_2].string, string);
        Text_PlaceByIndex(TEXT_NERD_MULTIPLIER_2);
    } else {
        Fnt_Widen(g_texts[TEXT_NERD_MULTIPLIER_1].string, string);
        Text_PlaceByIndex(TEXT_NERD_MULTIPLIER_1);
    }
}

/* Keeps the sets that each team won, for HUD_SETS. (prototype name) */
void VB_Hud_SetSets(u32 setsA, u32 setsB) {
    char string[32];                            // nothing reads it

    string[0] = 0;
    g_hud.sets[0] = setsA;
    g_hud.sets[1] = setsB;
}

/* Puts the names of the players in the pictures that show them. (prototype name) */
void VB_Hud_SetNames(sPlayer *player1, sPlayer *player2, sPlayer *player3, sPlayer *player4) {
    Picture_SetFile(PICTURE_NAMES_1, g_hudNamePictureNames[player1->character->id]);
    Picture_SetFile(PICTURE_NAMES_2, g_hudNamePictureNames[player2->character->id]);
    Picture_SetFile(PICTURE_NAMES_3, g_hudNamePictureNames[player3->character->id]);
    Picture_SetFile(PICTURE_NAMES_4, g_hudNamePictureNames[player4->character->id]);
    Picture_SetFile(PICTURE_MATCH_PLAYERS_NAME_1, g_hudNamePictureNames[player1->character->id]);
    Picture_SetFile(PICTURE_MATCH_PLAYERS_NAME_2, g_hudNamePictureNames[player2->character->id]);
    Picture_SetFile(PICTURE_MATCH_PLAYERS_NAME_3, g_hudNamePictureNames[player3->character->id]);
    Picture_SetFile(PICTURE_MATCH_PLAYERS_NAME_4, g_hudNamePictureNames[player4->character->id]);
    Picture_SetFile(PICTURE_PLAYER_STATS_NAME_1, g_hudNamePictureNames[player1->character->id]);
    Picture_SetFile(PICTURE_PLAYER_STATS_NAME_2, g_hudNamePictureNames[player2->character->id]);
    Picture_SetFile(PICTURE_PLAYER_STATS_NAME_3, g_hudNamePictureNames[player3->character->id]);
    Picture_SetFile(PICTURE_PLAYER_STATS_NAME_4, g_hudNamePictureNames[player4->character->id]);
}

/* Makes a picture come from a side. `index` says which of four records keeps its way. (prototype name) */
void VB_Hud_SetSpriteFlingEffect(int picture, u32 index, f32 x, f32 y) {
    sSpring *way = &gHudPtM[index];
    sPicture *shown = &g_pictures[picture];
    f32 homeX = shown->layout.startX;
    f32 homeY = shown->layout.startY;
    sPictureMove *move;

    Vec2_Set(&way->start, homeX + x, homeY + y);
    Vec2_Copy(&way->position, &way->start);
    Vec2_Set(&way->target, homeX, homeY);
    Vec2_Set(&way->velocity, 0.0f, 0.0f);
    way->time = g_game.systemTime;
    shown->isShown = TRUE;
    move = Picture_StartMove(picture, MOVE_SPRING, 0);
    if (move) {
        move->data = (u32)way;
    }
}

/* The player who serves, for HUD_SERVE_PLAYER. (prototype name) */
void VB_Hud_SetServePlayer(sPlayer *server) {
    g_hud.server = server->index;
    Picture_SetFile(PICTURE_SERVE_NAME, g_hudNamePictureNames[server->character->id]);
}

/* Keeps the power of a serve. Nothing reads it: HUD_SERVE_BAR shows nothing. (prototype name) */
void VB_Hud_SetServeBar(u8 power) {
    g_hud.serveBar = power;
}

/* Does nothing. (prototype name) */
void VB_Hud_SetServeBarCol(u32 col) {
}

/* The name of the camera, for HUD_CAMERA. (prototype name) */
void VB_Hud_SetCamera(const u16 *name, int isManual) {
    sText *text = &g_texts[TEXT_CAMERA_NAME];
    u16 *to = text->string;

    while (*name) {
        *to++ = *name++;
    }
    *to = 0;
    Text_Place(text);
}

/* HUD_COUNTER: shows or hides the time, TEXT_TIME_LEFT, at once. (invented name) */
static void VB_Hud_SetDisplay_Counter(int show) {
    g_texts[TEXT_TIME_LEFT].isShown = show;
}

/* Shows the score panel (PICTURE_SCORE and the two scores) for SHORT_STAY milliseconds, or hides it at once:
 * the fade out that it asks for does not start, because the panel is hidden already. (prototype name) */
static void VB_Hud_SetDisplay_Score(int show) {
    u32 i;
    sPictureMove *move;

    if (show) {
        g_pictures[PICTURE_SCORE].isShown = TRUE;
        Picture_StartMove(PICTURE_SCORE, MOVE_FADE_IN, 100);
        move = Picture_StartMove(PICTURE_SCORE, MOVE_FADE_OUT_LATE, 500);
        if (move) {
            move->data = SHORT_STAY;
        }
        for (i = TEXT_SCORE_A; i <= TEXT_SCORE_B; i++) {
            g_texts[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 100);        // a slip: the pictures with these numbers
            move = Text_StartMove(i, MOVE_FADE_OUT_LATE, 500);
            if (move) {
                move->data = SHORT_STAY;
            }
        }
    } else {
        Picture_Hide(PICTURE_SCORE);
        Picture_StartMove(PICTURE_SCORE, MOVE_FADE_OUT, 250);
        for (i = TEXT_SCORE_A; i <= TEXT_SCORE_B; i++) {
            Text_Hide(i);
            Text_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* HUD_NERD_SCORE: shows the two scores and the time, or hides them and the texts of the multipliers.
 * Both are at once: the fades in are asked of the pictures with the numbers of the texts, and the fades out
 * of texts that are hidden already. (invented name) */
static void VB_Hud_SetDisplay_NerdScore(int show) {
    u32 i;

    if (show) {
        g_texts[TEXT_NERD_SCORE_1].isShown = TRUE;
        g_texts[TEXT_NERD_SCORE_2].isShown = TRUE;
        g_texts[TEXT_TIME_LEFT].isShown = TRUE;
        // a slip: the pictures with these numbers
        Picture_StartMove(TEXT_NERD_SCORE_1, MOVE_FADE_IN, 100);
        Picture_StartMove(TEXT_NERD_SCORE_2, MOVE_FADE_IN, 100);
        Picture_StartMove(TEXT_TIME_LEFT, MOVE_FADE_IN, 100);
    } else {
        for (i = TEXT_NERD_SCORE_1; i <= TEXT_TIME_LEFT; i++) {
            Text_Hide(i);
            Text_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* HUD_NERD_MULTIPLIER_1: fades TEXT_NERD_MULTIPLIER_1 in, or hides it at once. The fade out does not start,
 * because Text_Hide() comes before it. (invented name) */
static void VB_Hud_SetDisplay_NerdMultiplier1(int show) {
    if (show) {
        g_texts[TEXT_NERD_MULTIPLIER_1].isShown = TRUE;
        Text_StartMove(TEXT_NERD_MULTIPLIER_1, MOVE_FADE_IN, 100);
    } else {
        Text_Hide(TEXT_NERD_MULTIPLIER_1);
        Text_StartMove(TEXT_NERD_MULTIPLIER_1, MOVE_FADE_OUT, 500);
    }
}

/* HUD_NERD_MULTIPLIER_2: fades TEXT_NERD_MULTIPLIER_2 in, or hides it at once. The fade out does not start,
 * because Text_Hide() comes before it. (invented name) */
static void VB_Hud_SetDisplay_NerdMultiplier2(int show) {
    if (show) {
        g_texts[TEXT_NERD_MULTIPLIER_2].isShown = TRUE;
        Text_StartMove(TEXT_NERD_MULTIPLIER_2, MOVE_FADE_IN, 100);
    } else {
        Text_Hide(TEXT_NERD_MULTIPLIER_2);
        Text_StartMove(TEXT_NERD_MULTIPLIER_2, MOVE_FADE_OUT, 500);
    }
}

/* HUD_STATS: slides its card out. Showing it does nothing here: VB_Hud_Render() brings the card in.
 * (prototype name) */
static void VB_Hud_SetDisplay_PlyrStats(int show) {
    if (!show) {
        Picture_StartMove(PICTURE_STATS, MOVE_SLIDE_OUT, 200);
    }
}

/* Slides the card of HUD_STATS in or out. (prototype name) */
static void VB_Hud_Update_PlyrStats(int show) {
    if (show) {
        sPictureMove *move;

        g_pictures[PICTURE_STATS].isShown = TRUE;
        move = Picture_StartMove(PICTURE_STATS, MOVE_SLIDE_IN, 500);
        move->data = 250;
    } else {
        Picture_StartMove(PICTURE_STATS, MOVE_SLIDE_OUT, 200);
    }
}

/* Shows the sets that each team won for SHORT_STAY milliseconds, or hides them at once: the fade out that it
 * asks for does not start, because they are hidden already. (prototype name) */
static void VB_Hud_SetDisplay_Sets(int show) {
    u32 i;
    sPictureMove *move;

    if (show) {
        for (i = PICTURE_SETS_A; i < PICTURE_SETS_A + g_hud.sets[0]; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 100);
            move = Picture_StartMove(i, MOVE_FADE_OUT_LATE, 500);
            if (move) {
                move->data = SHORT_STAY;
            }
        }
        for (i = PICTURE_SETS_B; i < PICTURE_SETS_B + g_hud.sets[1]; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 100);
            move = Picture_StartMove(i, MOVE_FADE_OUT_LATE, 500);
            if (move) {
                move->data = SHORT_STAY;
            }
        }
    } else {
        for (i = PICTURE_SETS_A; i < PICTURE_SETS_A + g_hud.sets[0]; i++) {
            Picture_Hide(i);
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
        for (i = PICTURE_SETS_B; i < PICTURE_SETS_B + g_hud.sets[1]; i++) {
            Picture_Hide(i);
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* HUD_NAMES: shows the names of the four players for SHORT_STAY milliseconds, or hides them at once: the fade
 * out that it asks for does not start, because they are hidden already. (prototype name) */
static void VB_Hud_SetDisplay_Names(int show) {
    u32 i;
    sPictureMove *move;

    if (show) {
        for (i = PICTURE_NAMES_FIRST; i <= PICTURE_NAMES_LAST; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 100);
            move = Picture_StartMove(i, MOVE_FADE_OUT_LATE, 500);
            if (move) {
                move->data = SHORT_STAY;
            }
        }
    } else {
        for (i = PICTURE_NAMES_FIRST; i <= PICTURE_NAMES_LAST; i++) {
            Picture_Hide(i);
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* Shows or hides who serves. (prototype name) */
static void VB_Hud_SetDisplay_ServePlayer(int show) {
    if (show) {
        g_pictures[PICTURE_SERVE_FRAME].isShown = TRUE;
        g_pictures[PICTURE_SERVE_HOLDERS + g_hud.server].isShown = TRUE;
        g_pictures[PICTURE_SERVE_NAME].isShown = TRUE;
        g_pictures[PICTURE_SERVE_ANIM].isShown = TRUE;
    } else {
        g_pictures[PICTURE_SERVE_FRAME].isShown = FALSE;
        g_pictures[PICTURE_SERVE_HOLDERS + g_hud.server].isShown = FALSE;
        g_pictures[PICTURE_SERVE_NAME].isShown = FALSE;
        g_pictures[PICTURE_SERVE_ANIM].isShown = FALSE;
    }
}

/* Does nothing. (prototype name) */
static void VB_Hud_SetDisplay_ServeBar(int show) {
}

/* Does nothing. (prototype name) */
static void VB_Hud_SetDisplay_Acclaim(int show) {
}

/* Does nothing. (prototype name) */
static void VB_Hud_SetDisplay_GameStatus(int show) {
}

/* HUD_TUT_TRIANGLE: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutTriangle(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_TRIANGLE);
        Picture_StartMove(PICTURE_TUT_TRIANGLE, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_TRIANGLE, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_SQUARE: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutSquare(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_SQUARE);
        Picture_StartMove(PICTURE_TUT_SQUARE, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_SQUARE, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_CROSS: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutCross(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_CROSS);
        Picture_StartMove(PICTURE_TUT_CROSS, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_CROSS, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_UP: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutUp(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_UP);
        Picture_StartMove(PICTURE_TUT_UP, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_UP, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_DOWN: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutDown(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_DOWN);
        Picture_StartMove(PICTURE_TUT_DOWN, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_DOWN, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_LEFT: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutLeft(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_LEFT);
        Picture_StartMove(PICTURE_TUT_LEFT, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_LEFT, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_RIGHT: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutRight(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_RIGHT);
        Picture_StartMove(PICTURE_TUT_RIGHT, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_RIGHT, MOVE_FADE_OUT, 150);
    }
}

/* HUD_TUT_LINE: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutLine(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_LINE);
        Picture_StartMove(PICTURE_TUT_LINE, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_TUT_LINE, MOVE_FADE_OUT, 150);
    }
}

/* HUD_DEMO: shows TEXT_DEMO, which blinks once a second, or hides it at once. (invented name) */
static void VB_Hud_SetDisplay_Demo(int show) {
    if (show) {
        VB_Hud_DisplayString(TEXT_DEMO);
        Text_StartMove(TEXT_DEMO, MOVE_BLINK, 1000);
    } else {
        Text_HideWithBox(TEXT_DEMO);
    }
}

/* HUD_DEMO_LOGO: shows PICTURE_DEMO, which pulses, and PICTURE_LOGO, which fades in. Hides both at once.
 * (invented name) */
static void VB_Hud_SetDisplay_DemoLogo(int show) {
    if (show) {
        g_pictures[PICTURE_DEMO].isShown = TRUE;
        Picture_StartMove(PICTURE_DEMO, MOVE_PULSE, 2000);
        g_pictures[PICTURE_LOGO].isShown = TRUE;
        Picture_StartMove(PICTURE_LOGO, MOVE_FADE_IN, 250);
    } else {
        g_pictures[PICTURE_DEMO].isShown = FALSE;
        g_pictures[PICTURE_LOGO].isShown = FALSE;
    }
}

/* HUD_REPLAY: in REPLAY_MODE_NORMAL, "REPLAY" or "HIGHLIGHTS" blinks. In REPLAY_MODE_SHUFFLE, two borders
 * drop in, with the buttons that move the replay. (prototype name) */
static void VB_Hud_SetDisplay_Replay(int show) {
    if (show) {
        if (g_hud.replayMode == REPLAY_MODE_NORMAL) {
            if (g_game.flags & GAME_HIGHLIGHTS) {
                g_pictures[PICTURE_REPLAY_CROSS_SKIP].isShown = TRUE;
                g_pictures[PICTURE_REPLAY_SKIP].isShown = TRUE;
                Text_Copy(g_texts[TEXT_HIGHLIGHTS].string, g_replayTexts[1]);
            } else {
                g_pictures[PICTURE_REPLAY_VCR].isShown = TRUE;
                Text_Copy(g_texts[TEXT_HIGHLIGHTS].string, g_replayTexts[0]);
            }
            g_texts[TEXT_HIGHLIGHTS].isShown = TRUE;
            Text_StartMove(TEXT_HIGHLIGHTS, MOVE_BLINK, 1000);
            Text_PlaceByIndex(TEXT_HIGHLIGHTS);
        } else {
            g_texts[TEXT_HIGHLIGHTS].isShown = TRUE;
            g_pictures[PICTURE_REPLAY_TOP].isShown = TRUE;
            g_pictures[PICTURE_REPLAY_BOTTOM].isShown = TRUE;
            g_pictures[PICTURE_REWIND].isShown = TRUE;
            g_pictures[PICTURE_FORWARD].isShown = TRUE;
            g_pictures[PICTURE_REPLAY_STICK].isShown = TRUE;
            g_pictures[PICTURE_REPLAY_DPAD].isShown = TRUE;
            Picture_StartMove(PICTURE_REPLAY_TOP, MOVE_DROP_IN, 500);
            Picture_StartMove(PICTURE_REPLAY_BOTTOM, MOVE_DROP_IN, 500);
            g_pictures[PICTURE_REPLAY_START].isShown = TRUE;
            g_pictures[PICTURE_REPLAY_VCR].isShown = FALSE;
        }
    } else {
        g_texts[TEXT_HIGHLIGHTS].isShown = FALSE;
        if (g_game.flags & GAME_HIGHLIGHTS) {
            g_pictures[PICTURE_REPLAY_CROSS_SKIP].isShown = FALSE;
            g_pictures[PICTURE_REPLAY_SKIP].isShown = FALSE;
        } else {
            g_pictures[PICTURE_REPLAY_VCR].isShown = FALSE;
        }
        if (g_hud.replayMode == REPLAY_MODE_SHUFFLE) {
            g_pictures[PICTURE_REPLAY_TOP].isShown = FALSE;
            g_pictures[PICTURE_REPLAY_BOTTOM].isShown = FALSE;
            g_pictures[PICTURE_REWIND].isShown = FALSE;
            g_pictures[PICTURE_FORWARD].isShown = FALSE;
            g_pictures[PICTURE_REPLAY_STICK].isShown = FALSE;
            g_pictures[PICTURE_REPLAY_DPAD].isShown = FALSE;
            g_pictures[PICTURE_REPLAY_START].isShown = FALSE;
        }
    }
}

/* Fades TEXT_CAMERA_NAME in or out. (prototype name) */
static void VB_Hud_SetDisplay_Camera(int show) {
    if (show) {
        g_texts[TEXT_CAMERA_NAME].isShown = TRUE;
        Text_StartMove(TEXT_CAMERA_NAME, MOVE_FADE_IN, 100);
    } else {
        Text_StartMove(TEXT_CAMERA_NAME, MOVE_FADE_OUT, 250);
    }
}

/* HUD_VENUE: the logo of the place slides in, with a string and the temperature. (prototype name) */
static void VB_Hud_SetDisplay_Preview(int show) {
    u32 i;

    for (i = PICTURE_VENUE_HOLDER; i <= PICTURE_VENUE_BORDER; i++) {
        Picture_Hide(i);
    }
    for (i = TEXT_TEMPERATURE; i <= TEXT_VENUE; i++) {
        Text_Hide(i);
    }
    if (show) {
        Picture_SetFile(PICTURE_VENUE_LOGO, "logo_tr.tex");
        Fnt_Widen(g_texts[TEXT_TEMPERATURE].string, temperatures[g_setup.levelArchive]);
        Text_PlaceByIndex(TEXT_TEMPERATURE);
        for (i = PICTURE_VENUE_HOLDER; i <= PICTURE_VENUE_LOGO; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_SLIDE_IN_OUT, 8000)->data = 250;
            Picture_StartMove(i, MOVE_FADE_IN, 250);
        }
        for (i = PICTURE_VENUE_BAR; i <= PICTURE_VENUE_BORDER; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_SLIDE_BOTH, 8000)->data = 250;
            Picture_StartMove(i, MOVE_FADE_IN, 250);
        }
        for (i = TEXT_TEMPERATURE; i <= TEXT_VENUE; i++) {
            g_texts[i].isShown = TRUE;
            Text_StartMove(i, MOVE_SLIDE_BOTH, 8000)->data = 250;
            Text_StartMove(i, MOVE_FADE_IN, 250);
        }
    } else {
        for (i = PICTURE_VENUE_HOLDER; i <= PICTURE_VENUE_BORDER; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
        for (i = TEXT_TEMPERATURE; i <= TEXT_VENUE; i++) {
            Text_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* HUD_SKIP: fades its picture in over a second, or hides it at once. (invented name) */
static void VB_Hud_SetDisplay_Skip(int show) {
    Picture_Fade(PICTURE_SKIP, show);
}

/* HUD_PRESS_START_CONTINUE: fades "press_start_continue_tr.tex" in over a second, or hides it at once.
 * (invented name) */
static void VB_Hud_SetDisplay_PressStartContinue(int show) {
    Picture_Fade(PICTURE_PRESS_START_CONTINUE, show);
}

/* HUD_START_SIGN: fades "start_tr.tex" in over a second, or hides it at once. (invented name) */
static void VB_Hud_SetDisplay_StartSign(int show) {
    Picture_Fade(PICTURE_START_SIGN, show);
}

/* HUD_NEXT: fades its picture in over a second, or hides it at once. (invented name) */
static void VB_Hud_SetDisplay_Next(int show) {
    Picture_Fade(PICTURE_NEXT, show);
}

/* HUD_17: nothing shows it, and its picture has no file. */
static void func_00140180(int show) {
    Picture_Fade(484, show);
}

/* HUD_18: nothing shows it. Its picture is that of HUD_17. */
static void func_001401F0(int show) {
    Picture_Fade(484, show);
}

/* HUD_START_SKIP_ALL: fades the START button and "START BUTTON TO SKIP ALL" in over a second. When
 * it goes, the pictures are hidden at once, and only the text fades out. (invented name) */
static void VB_Hud_SetDisplay_StartSkipAll(int show) {
    Picture_Fade(PICTURE_START_SKIP_ALL_BUTTON, show);
    Picture_Fade(PICTURE_START_SKIP_ALL_BAR, show);
    Picture_Fade(PICTURE_START_SKIP_ALL_BORDER, show);
    Text_Fade(TEXT_START_SKIP_ALL, show);
}

/* HUD_START_CONTINUE: fades the START button and "START BUTTON TO CONTINUE" in over a second. When
 * it goes, the pictures are hidden at once, and only the text fades out. (invented name) */
static void VB_Hud_SetDisplay_StartContinue(int show) {
    Picture_Fade(PICTURE_START_CONTINUE_BUTTON, show);
    Picture_Fade(PICTURE_START_CONTINUE_BAR, show);
    Picture_Fade(PICTURE_START_CONTINUE_BORDER, show);
    Text_Fade(TEXT_START_CONTINUE, show);
}

/* HUD_START_EXIT: fades the START button and "START BUTTON TO EXIT" in over a second. When it
 * goes, the pictures are hidden at once, and only the text fades out. (invented name) */
static void VB_Hud_SetDisplay_StartExit(int show) {
    Picture_Fade(PICTURE_START_EXIT_BUTTON, show);
    Picture_Fade(PICTURE_START_EXIT_BAR, show);
    Picture_Fade(PICTURE_START_EXIT_BORDER, show);
    Text_Fade(TEXT_START_EXIT, show);
}

/* HUD_CROSS_NEXT: fades the cross button and "NEXT" in over a second. When it goes, the pictures
 * are hidden at once, and only the text fades out. (invented name) */
static void VB_Hud_SetDisplay_CrossNext(int show) {
    Picture_Fade(PICTURE_CROSS_NEXT_BUTTON, show);
    Picture_Fade(PICTURE_CROSS_NEXT_BAR, show);
    Picture_Fade(PICTURE_CROSS_NEXT_BORDER, show);
    Text_Fade(TEXT_NEXT, show);
}

/* HUD_CROSS_CONTINUE: fades the cross button and "CONTINUE" in over a second. When it goes, the
 * pictures are hidden at once, and only the text fades out. (invented name) */
static void VB_Hud_SetDisplay_CrossContinue(int show) {
    Picture_Fade(PICTURE_CROSS_CONTINUE_BUTTON, show);
    Picture_Fade(PICTURE_CROSS_CONTINUE_BAR, show);
    Picture_Fade(PICTURE_CROSS_CONTINUE_BORDER, show);
    Text_Fade(TEXT_CONTINUE, show);
}

/* HUD_CROSS_SKIP: fades the cross button and "SKIP" in over a second. When it goes, the pictures
 * are hidden at once, and only the text fades out. (invented name) */
static void VB_Hud_SetDisplay_CrossSkip(int show) {
    Picture_Fade(PICTURE_CROSS_SKIP_BUTTON, show);
    Picture_Fade(PICTURE_CROSS_SKIP_BAR, show);
    Picture_Fade(PICTURE_CROSS_SKIP_BORDER, show);
    Text_Fade(TEXT_SKIP, show);
}

/* HUD_NERD_TIME_UP: fades its picture in over a second, or out in a quarter of one. (invented name) */
static void VB_Hud_SetDisplay_NerdTimeUp(int show) {
    if (show) {
        g_pictures[PICTURE_NERD_TIME_UP].isShown = TRUE;
        Picture_StartMove(PICTURE_NERD_TIME_UP, MOVE_FADE_IN, 1000);
    } else {
        Picture_StartMove(PICTURE_NERD_TIME_UP, MOVE_FADE_OUT, 250);
    }
}

/* HUD_PLAYER_STATS: the table with the statistics of each player. (prototype name) */
static void VB_Hud_SetDisplay_PlyrResults(int show) {
    u32 i;

    for (i = PICTURE_BEST_PLAYER; i <= PICTURE_PLAYER_STATS_LAST; i++) {
        g_pictures[i].isShown = show;
    }
    if (show) {
        Picture_StartMove(PICTURE_BEST_PLAYER, MOVE_FADE_IN, 1000);
    } else {
        g_pictures[PICTURE_BEST_PLAYER].isShown = FALSE;
    }
    for (i = TEXT_PLAYER_STATS_FIRST; i <= TEXT_PLAYER_STATS_LAST; i++) {
        g_texts[i].isShown = show;
    }
}

/* Shows or hides the pictures and texts of the team statistics. (prototype name) */
static void VB_Hud_SetDisplay_TeamResults(int show) {
    u32 i;

    for (i = PICTURE_TEAM_STATS_FIRST; i <= PICTURE_TEAM_STATS_LAST; i++) {
        g_pictures[i].isShown = show;
    }
    for (i = TEXT_TEAM_STATS_FIRST; i <= TEXT_TEAM_STATS_LAST; i++) {
        g_texts[i].isShown = show;
    }
}

/* HUD_MATCH_PLAYERS: fades the names of the four players in or out, with a "vs" between the two teams.
   (prototype name) */
static void VB_Hud_SetDisplay_IntroVS(int show) {
    u32 i;

    if (show) {
        for (i = PICTURE_MATCH_PLAYERS_FIRST; i <= PICTURE_MATCH_PLAYERS_LAST; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = PICTURE_MATCH_PLAYERS_FIRST; i <= PICTURE_MATCH_PLAYERS_LAST; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* HUD_MATCH_RULES: fades the points to win in or out, and the number of sets with them if Hud_SetRules() got
 * 2 or more. (invented name) */
static void VB_Hud_SetDisplay_MatchRules(int show) {
    u32 i;
    u32 picture;
    u32 text;

    if (g_hud.showsSets) {
        picture = PICTURE_RULES_SETS;
        text = TEXT_RULES_SETS;
    } else {
        picture = PICTURE_RULES_POINTS;
        text = TEXT_RULES_POINTS;
    }
    if (show) {
        for (i = picture; i <= PICTURE_RULES_LAST; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        for (i = text; i <= TEXT_RULES_LAST; i++) {
            g_texts[i].isShown = TRUE;
            Text_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = picture; i <= PICTURE_RULES_LAST; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
        for (i = text; i <= TEXT_RULES_LAST; i++) {
            Text_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* Chooses what TEXT_VENUE says: a line of "unicode_us.txt", from TEXT_ARCADE to TEXT_BLOCKING.
 * Nothing checks the number. BUG: VB_SMGT7Entry_Intro() gives TEXT_SUPER_SPIKE, which reads outside
 * sHud.gameNames; but that tutorial cannot be chosen. (invented name) */
void Hud_SetVenueText(int text) {
    Text_Copy(g_texts[TEXT_VENUE].string, g_hud.gameNames[text - TEXT_ARCADE]);
    Text_PlaceByIndex(TEXT_VENUE);
}

/* Chooses the texts of HUD_CUP for the cup of the arcade: "ARCADE EASY" and so on, by the difficulty (1 to
 * 4), and "TRY NEXT DIFFICULTY !" under it, except after the last one. (invented name) */
void Hud_SetCupArcade(u32 difficulty) {
    u16 *string;

    switch (difficulty) {
    case 1:
        string = g_unlockTexts[UNLOCK_ARCADE_EASY];
        break;

    case 2:
        string = g_unlockTexts[UNLOCK_ARCADE_MEDIUM];
        break;

    case 3:
        string = g_unlockTexts[UNLOCK_ARCADE_HARD];
        break;

    case 4:
        string = g_unlockTexts[UNLOCK_ARCADE_EXPERT];
        break;

    default:
        string = NULL;
        break;
    }
    g_texts[TEXT_CUP].string = string;
    g_hud.cupText = TEXT_CUP;
    if (difficulty != 4) {
        g_hud.cupText2 = TEXT_NEXT_DIFFICULTY;
    } else {
        g_hud.cupText2 = 0;
    }
}

/* Chooses the text of HUD_CUP for the cup of the whole tour: "US TOUR EASY" and so on, by the difficulty (1
 * to 4). (invented name) */
void Hud_SetCupTour(u32 difficulty) {
    u16 *string;

    switch (difficulty) {
    case 1:
        string = g_unlockTexts[UNLOCK_TOUR_EASY];
        break;

    case 2:
        string = g_unlockTexts[UNLOCK_TOUR_MEDIUM];
        break;

    case 3:
        string = g_unlockTexts[UNLOCK_TOUR_HARD];
        break;

    case 4:
        string = g_unlockTexts[UNLOCK_TOUR_EXPERT];
        break;

    default:
        string = NULL;
        break;
    }
    g_texts[TEXT_CUP].string = string;
    g_hud.cupText = TEXT_CUP;
    g_hud.cupText2 = 0;
}

/* Chooses the texts of HUD_CUP for the cup of a tournament: "TOURNAMENT 00", with the number in the place of
 * the last two characters, and "GO TO NEXT TOURNAMENT". (invented name) */
void Hud_SetCupTournament(u32 tournament) {
    char string[16];
    sText *text = &g_texts[TEXT_CUP_TOURNAMENT];
    u16 *end;

    if (tournament < 10) {
        sprintf(string, "%i ", tournament);
    } else {
        sprintf(string, "%i", tournament);
    }
    end = text->string;
    while (*end) {
        end++;
    }
    Text_Widen(end - 2, string);
    Text_Place(text);
    g_hud.cupText = TEXT_CUP_TOURNAMENT;
    g_hud.cupText2 = TEXT_NEXT_TOURNAMENT;
}

/* Shows or hides the small score. (prototype name) */
static void VB_Hud_SetDisplay_MiniScore(int show) {
    u32 i;

    if (show) {
        for (i = PICTURE_MINI_SCORE_A; i <= PICTURE_MINI_SCORE_B; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        for (i = TEXT_MINI_SCORE_A; i <= TEXT_MINI_SCORE_B; i++) {
            g_texts[i].isShown = TRUE;
            Text_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = PICTURE_MINI_SCORE_A; i <= PICTURE_MINI_SCORE_B; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
        for (i = TEXT_MINI_SCORE_A; i <= TEXT_MINI_SCORE_B; i++) {
            Text_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* Fades the hurry-up sign in or out. (prototype name) */
static void VB_Hud_SetDisplay_HurryUp(int show) {
    if (show) {
        g_pictures[PICTURE_HURRY_UP].isShown = TRUE;
        Picture_StartMove(PICTURE_HURRY_UP, MOVE_FADE_IN, 500);
    } else {
        Picture_StartMove(PICTURE_HURRY_UP, MOVE_FADE_OUT, 250);
    }
}

/* HUD_READY: shows its picture for a second, after which it goes by itself without a fade. Hiding it before
 * that fades it out. (invented name) */
static void VB_Hud_SetDisplay_Ready(int show) {
    sPictureMove *move;

    if (show) {
        g_pictures[PICTURE_READY].isShown = TRUE;
        Picture_StartMove(PICTURE_READY, MOVE_FADE_IN, 500);
        move = Picture_StartMove(PICTURE_READY, MOVE_FADE_OUT_LATE, 500);
        if (move) {
            move->data = 1000;
        }
    } else {
        Picture_StartMove(PICTURE_READY, MOVE_FADE_OUT, 250);
    }
}

/* HUD_GO: shows its picture for two seconds, after which it goes by itself without a fade. Hiding it before
 * that fades it out. (invented name) */
static void VB_Hud_SetDisplay_Go(int show) {
    sPictureMove *move;

    if (show) {
        g_pictures[PICTURE_GO].isShown = TRUE;
        Picture_StartMove(PICTURE_GO, MOVE_FADE_IN, 500);
        move = Picture_StartMove(PICTURE_GO, MOVE_FADE_OUT_LATE, 500);
        if (move) {
            move->data = 2000;
        }
    } else {
        Picture_StartMove(PICTURE_GO, MOVE_FADE_OUT, 250);
    }
}

/* HUD_MESSAGE: the reason that VB_Hud_SetMessage() got comes from the sides, and the result fades in. When it
 * goes, all is hidden at once. (prototype name) */
static void VB_Hud_SetDisplay_Message(int show) {
    if (show) {
        if (g_hud.msg_reason_back >= 0) {
            VB_Hud_SetSpriteFlingEffect(g_hud.msg_reason_back, 1, -500.0f, 0.0f);
        }
        if (g_hud.msg_reason_front >= 0) {
            VB_Hud_SetSpriteFlingEffect(g_hud.msg_reason_front, 2, 500.0f, 0.0f);
        }
        if (g_hud.foulPicture >= 0) {
            VB_Hud_SetSpriteFlingEffect(g_hud.foulPicture, 3, 500.0f, 0.0f);
        }
        if (g_hud.msg_result_team >= 0) {
            g_pictures[g_hud.msg_result_team].isShown = TRUE;
            Picture_StartMove(g_hud.msg_result_team, MOVE_FADE_IN, 500);
        }
        if (g_hud.msg_result_outcome >= 0) {
            g_pictures[g_hud.msg_result_outcome].isShown = TRUE;
            Picture_StartMove(g_hud.msg_result_outcome, MOVE_FADE_IN, 500);
        }
        if (g_hud.hasWhite) {
            g_pictures[PICTURE_MESSAGE_WHITE].isShown = TRUE;
            Picture_StartMove(PICTURE_MESSAGE_WHITE, MOVE_FADE_IN, 500);
        }
    } else {
        if (g_hud.msg_reason_back >= 0) {
            Picture_Hide(g_hud.msg_reason_back);
        }
        if (g_hud.msg_reason_front >= 0) {
            Picture_Hide(g_hud.msg_reason_front);
        }
        if (g_hud.foulPicture >= 0) {
            Picture_Hide(g_hud.foulPicture);
        }
        if (g_hud.msg_result_team >= 0) {
            Picture_Hide(g_hud.msg_result_team);
        }
        if (g_hud.msg_result_outcome >= 0) {
            Picture_Hide(g_hud.msg_result_outcome);
        }
        if (g_hud.hasWhite) {
            Picture_Hide(PICTURE_MESSAGE_WHITE);
        }
    }
}

/* Fades the set-point sign in or out. (prototype name) */
static void VB_Hud_SetDisplay_SetPoint(int show) {
    if (show) {
        g_pictures[PICTURE_SET_POINT].isShown = TRUE;
        Picture_StartMove(PICTURE_SET_POINT, MOVE_FADE_IN, 500);
    } else {
        Picture_StartMove(PICTURE_SET_POINT, MOVE_FADE_OUT, 250);
    }
}

/* Fades the match-point sign in or out. (prototype name) */
static void VB_Hud_SetDisplay_MatchPoint(int show) {
    if (show) {
        g_pictures[PICTURE_MATCH_POINT].isShown = TRUE;
        Picture_StartMove(PICTURE_MATCH_POINT, MOVE_FADE_IN, 500);
    } else {
        Picture_StartMove(PICTURE_MATCH_POINT, MOVE_FADE_OUT, 250);
    }
}

/* HUD_DEUCE: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_Deuce(int show) {
    if (show) {
        g_pictures[PICTURE_DEUCE].isShown = TRUE;
        Picture_StartMove(PICTURE_DEUCE, MOVE_FADE_IN, 500);
    } else {
        Picture_StartMove(PICTURE_DEUCE, MOVE_FADE_OUT, 250);
    }
}

/* Shows or hides the part of a player in HUD_BOWLS_ROUNDS: the three pictures of his name, from `picture` on,
 * and a mark for each of the `count` rounds that he has won. They are darker if isLit is 0.
 * (invented name) */
static void Hud_ShowPlayerRounds(u32 picture, u8 count, int show, int isLit) {
    u32 last = picture + 2 + count;
    u32 i;

    if (show) {
        for (i = picture; i <= last; i++) {
            if (isLit) {
                g_pictures[i].color = Color_FromBytes(255, 255, 255, 255);
            } else {
                g_pictures[i].color = Color_FromBytes(255, 128, 128, 128);
            }
            Picture_Hide(i);
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = picture; i <= last; i++) {
            Picture_Hide(i);
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
    }
}

/* HUD_BOWLS_ROUNDS: fades in the name of each player, with a mark for each round that he has won. They are
 * darker for a player who is not in play. When it goes, all is hidden at once. (invented name) */
static void VB_Hud_SetDisplay_BowlsRounds(int show) {
    if (g_hud.numPlayers >= 1) {
        Hud_ShowPlayerRounds(PICTURE_ROUNDS_1, g_hud.roundsWon[0], show, g_hud.inPlay[0]);
    }
    if (g_hud.numPlayers >= 2) {
        Hud_ShowPlayerRounds(PICTURE_ROUNDS_2, g_hud.roundsWon[1], show, g_hud.inPlay[1]);
    }
    if (g_hud.numPlayers >= 3) {
        Hud_ShowPlayerRounds(PICTURE_ROUNDS_3, g_hud.roundsWon[2], show, g_hud.inPlay[2]);
    }
    if (g_hud.numPlayers >= 4) {
        Hud_ShowPlayerRounds(PICTURE_ROUNDS_4, g_hud.roundsWon[3], show, g_hud.inPlay[3]);
    }
}

/* HUD_TWO_NAMES: fades two names in or out, each with its holder and its shadow. Nothing shows this element.
 * (invented name) */
static void VB_Hud_SetDisplay_TwoNames(int show) {
    u32 i;

    if (show) {
        for (i = PICTURE_TWO_NAMES_FIRST; i <= PICTURE_TWO_NAMES_LAST; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = PICTURE_TWO_NAMES_FIRST; i <= PICTURE_TWO_NAMES_LAST; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
    }
}

/* Fades the points of a player in or out: two pictures, from `picture` on, and a text. (invented name) */
static void Hud_ShowPlayerPoints(u32 picture, u32 text, int show) {
    u32 i;

    if (show) {
        for (i = picture; i <= picture + 1; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        g_texts[text].isShown = TRUE;
        Text_StartMove(text, MOVE_FADE_IN, 500);
    } else {
        for (i = picture; i <= picture + 1; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
        Text_StartMove(text, MOVE_FADE_OUT, 500);
    }
}

/* HUD_BOWLS_POINTS: fades the points of each player in or out. (invented name) */
static void VB_Hud_SetDisplay_BowlsPoints(int show) {
    if (g_hud.numPlayers >= 1) {
        Hud_ShowPlayerPoints(PICTURE_POINTS_1, TEXT_POINTS_1, show);
    }
    if (g_hud.numPlayers >= 2) {
        Hud_ShowPlayerPoints(PICTURE_POINTS_2, TEXT_POINTS_2, show);
    }
    if (g_hud.numPlayers >= 3) {
        Hud_ShowPlayerPoints(PICTURE_POINTS_3, TEXT_POINTS_3, show);
    }
    if (g_hud.numPlayers >= 4) {
        Hud_ShowPlayerPoints(PICTURE_POINTS_4, TEXT_POINTS_4, show);
    }
}

/* HUD_BOWLS_TIE: a skull, "death_1_tr.tex", comes from the left, and "SUDDEN DEATH", "death_2_tr.tex", from
 * the right. They fade out when it goes. (invented name) */
static void VB_Hud_SetDisplay_BowlsTie(int show) {
    if (show) {
        VB_Hud_SetSpriteFlingEffect(PICTURE_TIE_1, 1, -500.0f, 0.0f);
        VB_Hud_SetSpriteFlingEffect(PICTURE_TIE_2, 2, 500.0f, 0.0f);
    } else {
        Picture_StartMove(PICTURE_TIE_1, MOVE_FADE_OUT, 250);
        Picture_StartMove(PICTURE_TIE_2, MOVE_FADE_OUT, 250);
    }
}

/* HUD_BOWLS_TURN: fades in or out the name of the player whose turn it is, and what he has to throw. The
 * holder of the name is that of sHud.server: if that changes while the element is shown, the old holder does
 * not go. (invented name) */
static void VB_Hud_SetDisplay_BowlsTurn(int show) {
    u32 picture = PICTURE_TURN_HOLDERS + g_hud.server;

    if (show) {
        g_pictures[PICTURE_TURN_FRAME].isShown = TRUE;
        g_pictures[picture].isShown = TRUE;
        g_pictures[PICTURE_TURN_NAME].isShown = TRUE;
        g_pictures[PICTURE_TURN_ANIM].isShown = TRUE;
        Picture_StartMove(PICTURE_TURN_FRAME, MOVE_FADE_IN, 500);
        Picture_StartMove(picture, MOVE_FADE_IN, 500);
        Picture_StartMove(PICTURE_TURN_NAME, MOVE_FADE_IN, 500);
        Picture_StartMove(PICTURE_TURN_ANIM, MOVE_FADE_IN, 500);
        g_texts[TEXT_BOWLS_LEFT].isShown = TRUE;
        Text_StartMove(TEXT_BOWLS_LEFT, MOVE_FADE_IN, 500);
    } else {
        Picture_StartMove(PICTURE_TURN_FRAME, MOVE_FADE_OUT, 500);
        Picture_StartMove(picture, MOVE_FADE_OUT, 500);
        Picture_StartMove(PICTURE_TURN_NAME, MOVE_FADE_OUT, 500);
        Picture_StartMove(PICTURE_TURN_ANIM, MOVE_FADE_OUT, 500);
        Text_StartMove(TEXT_BOWLS_LEFT, MOVE_FADE_OUT, 500);
    }
}

/* HUD_BOWLS_CONTROLS: fades four buttons in or out, with a text for each. (invented name) */
static void VB_Hud_SetDisplay_BowlsControls(int show) {
    u32 i;

    if (show) {
        for (i = PICTURE_BOWLS_CONTROLS_FIRST; i <= PICTURE_BOWLS_CONTROLS_LAST; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        for (i = TEXT_BOWLS_CONTROLS_FIRST; i <= TEXT_BOWLS_CONTROLS_LAST; i++) {
            g_texts[i].isShown = TRUE;
            Text_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = PICTURE_BOWLS_CONTROLS_FIRST; i <= PICTURE_BOWLS_CONTROLS_LAST; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
        for (i = TEXT_BOWLS_CONTROLS_FIRST; i <= TEXT_BOWLS_CONTROLS_LAST; i++) {
            Text_StartMove(i, MOVE_FADE_OUT, 500);
        }
    }
}

/* Fades the name of a player in or out: three pictures, from `picture` on, for the shadow, the holder and the
 * name. (invented name) */
static void Hud_ShowPlayerName(u32 picture, int show) {
    u32 last = picture + 2;
    u32 i;

    if (show) {
        for (i = picture; i <= last; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = picture; i <= last; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
    }
}

/* HUD_PLAYERS: fades the name of each player in or out, and a "vs" between one and the next.
 * (invented name) */
static void VB_Hud_SetDisplay_Players(int show) {
    u32 picture;                                // between two players
    u32 i;

    if (g_hud.numPlayers >= 1) {
        Hud_ShowPlayerName(PICTURE_PLAYERS_1, show);
    }
    if (g_hud.numPlayers >= 2) {
        Hud_ShowPlayerName(PICTURE_PLAYERS_2, show);
    }
    if (g_hud.numPlayers >= 3) {
        Hud_ShowPlayerName(PICTURE_PLAYERS_3, show);
    }
    if (g_hud.numPlayers >= 4) {
        Hud_ShowPlayerName(PICTURE_PLAYERS_4, show);
    }
    picture = PICTURE_PLAYERS_VS;
    if (show) {
        for (i = 1; i < g_hud.numPlayers; i++, picture++) {
            g_pictures[picture].isShown = TRUE;
            Picture_StartMove(picture, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = 1; i < g_hud.numPlayers; i++, picture++) {
            Picture_StartMove(picture, MOVE_FADE_OUT, 500);
        }
    }
}

/* HUD_BOWLS_WINNER: fades in or out the name that Hud_SetRoundWinner() or Hud_SetGameWinner() chose last,
 * with "set_win_text_tr.tex" for a round, or "wins_match_tr.tex" for the whole game. (invented name) */
static void VB_Hud_SetDisplay_BowlsWinner(int show) {
    u32 picture = PICTURE_WINS_GAME;
    u32 i;

    if (g_hud.isRoundWon) {
        picture = PICTURE_WINS_ROUND;
    }
    if (show) {
        for (i = PICTURE_WINNER_FIRST; i <= PICTURE_WINNER_NAME; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        g_pictures[picture].isShown = TRUE;
        Picture_StartMove(picture, MOVE_FADE_IN, 500);
    } else {
        for (i = PICTURE_WINNER_FIRST; i <= PICTURE_WINNER_NAME; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
        Picture_StartMove(picture, MOVE_FADE_OUT, 500);
    }
}

/* HUD_RESULT: fades the title in or out, and for each player five pictures and a line of text.
 * (invented name) */
static void VB_Hud_SetDisplay_Result(int show) {
    u32 numPictures = 5;                        // of each player
    u32 end = g_hud.numPlayers * numPictures + PICTURE_RESULT_PLAYERS;
    u32 i;

    if (show) {
        for (i = PICTURE_RESULT_TITLE; i < end; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        for (i = 0; i < g_hud.numPlayers; i++) {
            g_texts[TEXT_RESULT_PLAYERS + i].isShown = TRUE;
            Text_StartMove(TEXT_RESULT_PLAYERS + i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = PICTURE_RESULT_TITLE; i < end; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
        for (i = 0; i < g_hud.numPlayers; i++) {
            Text_StartMove(TEXT_RESULT_PLAYERS + i, MOVE_FADE_OUT, 500);
        }
    }
}

/* HUD_COUNT_DOWN: two pictures come from the sides, MUSIC_CONTINUE begins, and a text counts from 9 to 0 (see
 * Hud_UpdateCountDown): the 9 comes after a second and a half. When it goes, all of it fades out in a second.
 * (invented name) */
static void VB_Hud_SetDisplay_CountDown(int show) {
    if (show) {
        VB_Hud_SetSpriteFlingEffect(PICTURE_COUNT_DOWN_CONTINUE, 1, -500.0f, 0.0f);
        VB_Hud_SetSpriteFlingEffect(PICTURE_COUNT_DOWN_COUNTER, 2, 500.0f, 0.0f);
        s_countDownStep = 1000;
        s_countDownTime = 1500;
        s_countDown = 10;
        s_isCountDownSkipped = FALSE;
        g_texts[TEXT_COUNT_DOWN].isShown = TRUE;
        Text_StartFunction(TEXT_COUNT_DOWN, Hud_UpdateCountDown, 0);
        *g_texts[TEXT_COUNT_DOWN].string = 0;
        Music_Set(MUSIC_CONTINUE, 0);
    } else {
        s_countDownStep = 250;
        Picture_StartMove(PICTURE_COUNT_DOWN_CONTINUE, MOVE_FADE_OUT, 1000);
        Picture_StartMove(PICTURE_COUNT_DOWN_COUNTER, MOVE_FADE_OUT, 1000);
        Text_StartMove(TEXT_COUNT_DOWN, MOVE_FADE_OUT, 1000);
    }
}

/* HUD_CUP: fades in or out its pictures, and the one or two texts that Hud_SetCupArcade(), Hud_SetCupTour()
 * or Hud_SetCupTournament() chose. (invented name) */
static void VB_Hud_SetDisplay_Cup(int show) {
    u32 firstText = g_hud.cupText;
    u32 lastText;
    u32 lastPicture;
    u32 i;

    if (g_hud.cupText2) {
        lastText = firstText + 1;
        lastPicture = PICTURE_CUP_LAST_2;
    } else {
        lastText = firstText;
        lastPicture = PICTURE_CUP_LAST;
    }
    if (show) {
        for (i = PICTURE_CUP_FIRST; i <= lastPicture; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        for (i = firstText; i <= lastText; i++) {
            g_texts[i].isShown = TRUE;
            Text_StartMove(i, MOVE_FADE_IN, 500);
        }
    } else {
        for (i = PICTURE_CUP_FIRST; i <= lastPicture; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 500);
        }
        for (i = firstText; i <= lastText; i++) {
            Text_StartMove(i, MOVE_FADE_OUT, 500);
        }
    }
}

/* HUD_UNLOCKED: the announcer speaks, and two pictures fade in, with a bar and a text for each thing that
 * Hud_SetUnlocked() got. When it goes, they fade out. (invented name) */
static void VB_Hud_SetDisplay_Unlocked(int show) {
    u32 end = g_hud.numUnlocked + PICTURE_UNLOCKED_BARS_FIRST;
    u32 text = TEXT_UNLOCKED_FIRST;
    u32 i;

    if (show) {
        Sound_PlayAnnouncer(ANNOUNCER_UNLOCKED, 1);
        for (i = PICTURE_UNLOCKED_FIRST; i < end; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 500);
        }
        for (i = 0; i < g_hud.numUnlocked; i++) {
            g_texts[text].isShown = TRUE;
            Text_StartMove(text, MOVE_FADE_IN, 500);
            text++;
        }
    } else {
        for (i = PICTURE_UNLOCKED_FIRST; i < end; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
        for (i = 0; i < g_hud.numUnlocked; i++) {
            Text_StartMove(text, MOVE_FADE_OUT, 250);
            text++;
        }
    }
}

/* HUD_HOUSE_BUTTONS: shows or hides at once two buttons of the beach house: circle with
 * "CONTROLS", and cross with "INTERACT". The second one begins with an alpha of 0, until
 * Hud_SetInteractAlpha() gives it another. (invented name) */
static void VB_Hud_SetDisplay_HouseButtons(int show) {
    u32 i;

    if (show) {
        for (i = PICTURE_HOUSE_BUTTONS_FIRST; i <= PICTURE_HOUSE_BUTTONS_LAST; i++) {
            g_pictures[i].isShown = TRUE;
        }
        for (i = TEXT_CONTROLS; i < TEXT_INTERACT; i++) {
            g_texts[i].isShown = TRUE;
        }
        Hud_SetInteractAlpha(0);
    } else {
        for (i = PICTURE_HOUSE_BUTTONS_FIRST; i <= PICTURE_HOUSE_BUTTONS_LAST; i++) {
            g_pictures[i].isShown = FALSE;
        }
        for (i = TEXT_CONTROLS; i <= TEXT_INTERACT; i++) {
            g_texts[i].isShown = FALSE;
        }
    }
}

/* HUD_HOUSE_CONTROLS: shows what the pad does in the beach house, "LOOK", "ZOOM", "GOTO", "MOVE" and "AUTO"
 * with their buttons, for SHORT_STAY milliseconds, after which they go by themselves
 * without a fade. Hiding it before that fades them out. (invented name) */
static void VB_Hud_SetDisplay_HouseControls(int show) {
    sPictureMove *move;
    u32 i;

    if (show) {
        for (i = PICTURE_HOUSE_CONTROLS_FIRST; i <= PICTURE_HOUSE_CONTROLS_LAST; i++) {
            g_pictures[i].isShown = TRUE;
            Picture_StartMove(i, MOVE_FADE_IN, 250);
            move = Picture_StartMove(i, MOVE_FADE_OUT_LATE, 500);
            if (move) {
                move->data = SHORT_STAY;
            }
        }
        for (i = TEXT_HOUSE_CONTROLS_FIRST; i <= TEXT_HOUSE_CONTROLS_LAST; i++) {
            g_texts[i].isShown = TRUE;
            Text_StartMove(i, MOVE_FADE_IN, 250);
            move = Text_StartMove(i, MOVE_FADE_OUT_LATE, 500);
            if (move) {
                move->data = SHORT_STAY;
            }
        }
    } else {
        for (i = PICTURE_HOUSE_CONTROLS_FIRST; i <= PICTURE_HOUSE_CONTROLS_LAST; i++) {
            Picture_StartMove(i, MOVE_FADE_OUT, 250);
        }
        for (i = TEXT_HOUSE_CONTROLS_FIRST; i <= TEXT_HOUSE_CONTROLS_LAST; i++) {
            Text_StartMove(i, MOVE_FADE_OUT, 250);
        }
    }
}

/* HUD_DEMO_TEXT: shows TEXT_DEMO_BOX at once, or hides it and its box. Hud_ShowDemoText() chooses what it
 * says. (invented name) */
static void VB_Hud_SetDisplay_DemoText(int show) {
    if (show) {
        VB_Hud_DisplayString(TEXT_DEMO_BOX);
    } else {
        Text_HideWithBox(TEXT_DEMO_BOX);
    }
}

/* Makes the box of HUD_DEMO_TEXT say what another text says. They share the string: it is not copied.
 * (invented name) */
void Hud_SetDemoText(int text) {
    g_texts[TEXT_DEMO_BOX].string = g_texts[text].string;
}

void Hud_ShowDemoText(int text) {
    Hud_Show(HUD_DEMO_TEXT);
    Hud_SetDemoText(text);
}

/* HUD_TUT_TEXT: shows TEXT_TUT_BOX at once, or hides it and its box. Hud_ShowText() chooses what it says.
 * (invented name) */
static void VB_Hud_SetDisplay_TutText(int show) {
    if (show) {
        VB_Hud_DisplayString(TEXT_TUT_BOX);
    } else {
        Text_HideWithBox(TEXT_TUT_BOX);
    }
}

/* Makes the box of HUD_TUT_TEXT say what another text says. They share the string: it is not copied.
 * (invented name) */
void Hud_SetTutText(int text) {
    g_texts[TEXT_TUT_BOX].string = g_texts[text].string;
}

void Hud_ShowText(int text) {
    Hud_Show(HUD_TUT_TEXT);
    Hud_SetTutText(text);
}

/* Tells what to call when HUD_FADE has made the screen dark; NULL for nothing. It stays for the next fades
 * too. (invented name) */
void Hud_SetOnDark(void (*done)(void)) {
    g_hud.onDark = done;
}

/* Has the screen got dark since HUD_FADE was last shown? It stays TRUE when the screen clears again.
 * (invented name) */
int Hud_IsDark(void) {
    return g_hud.isDark;
}

/* The move of PICTURE_FADE when HUD_FADE is shown: the picture gets black. Then all the rest of the screen is
 * hidden, and what Hud_SetOnDark() got is called. (invented name) */
static u8 Hud_UpdateFadeToBlack(int picture, u32 move, u32 time) {
    f32 progress = (f32)(g_rdr.frame - g_hud.fadeStart) / (f32)g_hud.fadeLength;

    Quad_SetColorBytes(&g_pictures[picture].quad, progress * 255.0f, 255, 255, 255);
    if (!g_hud.isDark) {
        if (progress >= 1.0f) {
            sPicture copy;

            g_hud.isDark = TRUE;
            copy = g_pictures[picture];
            VB_Hud_Clear(TRUE);
            g_pictures[picture] = copy;
            REMEMBER(HUD_FADE);
            if (g_hud.onDark) {
                g_hud.onDark();
            }
            return FALSE;
        }
    }
    return TRUE;
}

/* The move of PICTURE_FADE when HUD_FADE is hidden: the picture gets clear. Then it is hidden, and
 * Controls_Read() works again. (invented name) */
static u8 Hud_UpdateFadeFromBlack(int picture, u32 move, u32 time) {
    f32 progress = 1.0f - (f32)(g_rdr.frame - g_hud.fadeStart) / (f32)g_hud.fadeLength;

    Quad_SetColorBytes(&g_pictures[picture].quad, progress * 255.0f, 255, 255, 255);
    if (progress > 0.0f) {
        return TRUE;
    }
    g_canReadControls = TRUE;
    g_pictures[picture].isShown = FALSE;
    return FALSE;
}

/* HUD_FADE: darkens the screen over 16 frames, or clears it again. Controls_Read() does nothing from the
 * start of the first to the end of the second. sHud.isDark is not reset when the screen clears, but when it
 * begins to darken again. (invented name) */
static void VB_Hud_SetDisplay_Fade(int show) {
    g_hud.fadeStart = g_rdr.frame;
    g_hud.fadeLength = 16;
    if (show) {
        g_pictures[PICTURE_FADE].isShown = TRUE;
        g_hud.isDark = FALSE;
        g_canReadControls = FALSE;
        Quad_SetColorBytes(&g_pictures[PICTURE_FADE].quad, 0, 255, 255, 255);
        Picture_StartFunction(PICTURE_FADE, Hud_UpdateFadeToBlack, 0);
    } else {
        Quad_SetColorBytes(&g_pictures[PICTURE_FADE].quad, 255, 255, 255, 255);
        Picture_StartFunction(PICTURE_FADE, Hud_UpdateFadeFromBlack, 0);
    }
}

/* Starts from a dark screen, and clears it. HUD_FADE does not count as shown after it. (invented name) */
void Hud_FadeFromBlack(void) {
    FORGET(HUD_FADE);
    g_pictures[PICTURE_FADE].isShown = TRUE;
    VB_Hud_SetDisplay_Fade(FALSE);
}

/* HUD_TUT_OK: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutOk(int show) {
    if (show) {
        g_pictures[PICTURE_TUT_OK].isShown = TRUE;
        Picture_StartMove(PICTURE_TUT_OK, MOVE_FADE_IN, 250);
    } else {
        Picture_StartMove(PICTURE_TUT_OK, MOVE_FADE_OUT, 250);
    }
}

/* HUD_TUT_FAILED: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutFailed(int show) {
    if (show) {
        g_pictures[PICTURE_TUT_FAILED].isShown = TRUE;
        Picture_StartMove(PICTURE_TUT_FAILED, MOVE_FADE_IN, 250);
    } else {
        Picture_StartMove(PICTURE_TUT_FAILED, MOVE_FADE_OUT, 250);
    }
}

/* HUD_TUT_CONGRATULATIONS: fades its picture in or out. (invented name) */
static void VB_Hud_SetDisplay_TutCongratulations(int show) {
    if (show) {
        VB_Hud_DisplaySprite(PICTURE_TUT_CONGRATULATIONS);
        Picture_StartMove(PICTURE_TUT_CONGRATULATIONS, MOVE_FADE_IN, 250);
    } else {
        Picture_StartMove(PICTURE_TUT_CONGRATULATIONS, MOVE_FADE_OUT, 250);
    }
}

/* HUD_CONTINUE: fades the button, its text and a line in or out. If they were still fading out, they begin
 * again. (invented name) */
static void VB_Hud_SetDisplay_Continue(int show) {
    if (show) {
        Picture_Hide(PICTURE_CONTINUE_LINE);
        Picture_Hide(PICTURE_CONTINUE_CROSS);
        Text_Hide(TEXT_TUT_CONTINUE);
        VB_Hud_DisplaySprite(PICTURE_CONTINUE_LINE);
        VB_Hud_DisplaySprite(PICTURE_CONTINUE_CROSS);
        VB_Hud_DisplayString(TEXT_TUT_CONTINUE);
        g_pictures[PICTURE_CONTINUE_LINE].layout.scaleX = 20.0f;
        Picture_PlaceByIndex(PICTURE_CONTINUE_LINE);
        Picture_StartMove(PICTURE_CONTINUE_LINE, MOVE_FADE_IN, 150);
        Picture_StartMove(PICTURE_CONTINUE_CROSS, MOVE_FADE_IN, 150);
        Text_StartMove(TEXT_TUT_CONTINUE, MOVE_FADE_IN, 150);
    } else {
        Picture_StartMove(PICTURE_CONTINUE_LINE, MOVE_FADE_OUT, 150);
        Picture_StartMove(PICTURE_CONTINUE_CROSS, MOVE_FADE_OUT, 150);
        Text_StartMove(TEXT_TUT_CONTINUE, MOVE_FADE_OUT, 150);
    }
}

/* Shows the text of the cross button of HUD_HOUSE_BUTTONS, "INTERACT", and sets the alpha of the button and
 * of the text, 0 to 255. (invented name) */
void Hud_SetInteractAlpha(u8 alpha) {
    u32 color = Color_FromBytes(alpha, 255, 255, 255);
    u32 i;

    for (i = PICTURE_INTERACT_FIRST; i <= PICTURE_INTERACT_LAST; i++) {
        Quad_SetColor(&g_pictures[i].quad, color);
    }
    g_texts[TEXT_INTERACT].drawnColor = color;
    g_texts[TEXT_INTERACT].isShown = TRUE;
}

/* Always true. (prototype name) */
u8 VB_Hud_ServeBarEffect(u16 picture) {
    return TRUE;
}

/* Chooses what HUD_MESSAGE says: why the rally ended, and who won. (prototype name) */
void VB_Hud_SetMessage(int reason, int result) {
    g_hud.foulPicture = -1;
    g_hud.hasWhite = FALSE;
    switch (reason) {
    case MESSAGE_OUT:
        g_hud.msg_reason_back = PICTURE_OUT_BACK;
        g_hud.msg_reason_front = PICTURE_OUT_FRONT;
        break;

    case MESSAGE_IN:
        g_hud.msg_reason_back = PICTURE_IN_BACK;
        g_hud.msg_reason_front = PICTURE_IN_FRONT;
        break;

    case MESSAGE_TOUCHED:
        g_hud.msg_reason_back = PICTURE_TOUCHED_BACK;
        g_hud.msg_reason_front = PICTURE_TOUCHED_FRONT;
        break;

    case MESSAGE_COURT_CHANGE:
        g_hud.msg_reason_back = PICTURE_COURT_CHANGE_BACK;
        g_hud.msg_reason_front = PICTURE_COURT_CHANGE_FRONT;
        break;

    case MESSAGE_GAME_OVER:
        g_hud.msg_reason_back = PICTURE_GAME_OVER_BACK;
        g_hud.msg_reason_front = PICTURE_GAME_OVER_FRONT;
        g_hud.hasWhite = TRUE;
        break;

    case MESSAGE_YOU_WIN:
        g_hud.msg_reason_back = PICTURE_YOU_WIN_BACK;
        g_hud.msg_reason_front = PICTURE_YOU_WIN_FRONT;
        break;

    case MESSAGE_YOU_LOSE:
        g_hud.msg_reason_back = PICTURE_YOU_LOSE_BACK;
        g_hud.msg_reason_front = PICTURE_YOU_LOSE_FRONT;
        break;

    case MESSAGE_NEW_CHALLENGER:
        g_hud.msg_reason_back = PICTURE_NEW_CHALLENGER_BACK;
        g_hud.msg_reason_front = PICTURE_NEW_CHALLENGER_FRONT;
        break;

    case MESSAGE_FOUL:
        g_hud.msg_reason_back = PICTURE_FOUL_BACK;
        g_hud.msg_reason_front = PICTURE_FOUL_FRONT;
        break;

    case MESSAGE_FOUR_TOUCHES:
        g_hud.msg_reason_back = PICTURE_FOUL_BACK;
        g_hud.msg_reason_front = PICTURE_FOUL_FRONT;
        g_hud.foulPicture = PICTURE_FOUR_TOUCHES;
        break;

    case MESSAGE_TWO_TOUCHES:
        g_hud.msg_reason_back = PICTURE_FOUL_BACK;
        g_hud.msg_reason_front = PICTURE_FOUL_FRONT;
        g_hud.foulPicture = PICTURE_TWO_TOUCHES;
        break;

    case MESSAGE_UNDER_NET:
        g_hud.msg_reason_back = PICTURE_FOUL_BACK;
        g_hud.msg_reason_front = PICTURE_FOUL_FRONT;
        g_hud.foulPicture = PICTURE_UNDER_NET;
        break;

    default:
        g_hud.msg_reason_back = -1;
        g_hud.msg_reason_front = -1;
        g_hud.foulPicture = -1;
        break;
    }
    switch (result) {
    case MESSAGE_A_WINS_POINT:
        g_hud.msg_result_team = PICTURE_TEAM_A_POINT;
        g_hud.msg_result_outcome = PICTURE_WINS_POINT;
        break;

    case MESSAGE_B_WINS_POINT:
        g_hud.msg_result_team = PICTURE_TEAM_B_POINT;
        g_hud.msg_result_outcome = PICTURE_WINS_POINT;
        break;

    case MESSAGE_A_WINS_SET:
        g_hud.msg_result_team = PICTURE_TEAM_A_SET;
        g_hud.msg_result_outcome = PICTURE_WINS_SET;
        break;

    case MESSAGE_B_WINS_SET:
        g_hud.msg_result_team = PICTURE_TEAM_B_SET;
        g_hud.msg_result_outcome = PICTURE_WINS_SET;
        break;

    case MESSAGE_A_WINS_MATCH:
        g_hud.msg_result_team = PICTURE_TEAM_A_MATCH;
        g_hud.msg_result_outcome = PICTURE_WINS_MATCH;
        break;

    case MESSAGE_B_WINS_MATCH:
        g_hud.msg_result_team = PICTURE_TEAM_B_MATCH;
        g_hud.msg_result_outcome = PICTURE_WINS_MATCH;
        break;

    default:
        g_hud.msg_result_team = -1;
        g_hud.msg_result_outcome = -1;
        break;
    }
}

/* Shows the card of a player on HUD_STATS: his name, his country, and how much power, control and speed he
 * has. (prototype name) */
void VB_Hud_SetPlyrStats(sPlayer *player) {
    u8 character = player->character->id;

    if (gPlayrStatsCue) {
        VB_Hud_Update_PlyrStats(FALSE);
    }
    gPlayrStatsCue = character + 1;
}

/* Writes a number in a text, and places the text again. (invented name) */
static inline void Text_PrintNumber(u32 index, int number) {
    char string[16];
    sText *text;

    sprintf(string, "%i", number);
    text = &g_texts[index];
    Text_Widen(text->string, string);
    Text_Place(text);
}

/* Writes the numbers of a player (0 to 3) in the table of HUD_PLAYER_STATS: how many serves, attacks, blocks
 * and pick-ups he won and lost, and how many there were. (invented name) */
void Hud_SetPlyrResults(u8 player, int servesWon, int servesLost, int numServes, int attacksWon,
                        int attacksLost, int numAttacks, int blocksWon, int blocksLost, int numBlocks,
                        int pickUpsWon, int pickUpsLost, int numPickUps) {
    u8 first = player * TEXTS_OF_PLAYER_STATS;

    Text_PrintNumber(first + TEXT_SERVES_WON, servesWon);
    Text_PrintNumber(first + TEXT_SERVES_LOST, servesLost);
    Text_PrintNumber(first + TEXT_SERVES, numServes);
    Text_PrintNumber(first + TEXT_ATTACKS_WON, attacksWon);
    Text_PrintNumber(first + TEXT_ATTACKS_LOST, attacksLost);
    Text_PrintNumber(first + TEXT_ATTACKS, numAttacks);
    Text_PrintNumber(first + TEXT_BLOCKS_WON, blocksWon);
    Text_PrintNumber(first + TEXT_BLOCKS_LOST, blocksLost);
    Text_PrintNumber(first + TEXT_BLOCKS, numBlocks);
    Text_PrintNumber(first + TEXT_PICK_UPS_WON, pickUpsWon);
    Text_PrintNumber(first + TEXT_PICK_UPS_LOST, pickUpsLost);
    Text_PrintNumber(first + TEXT_PICK_UPS, numPickUps);
}

/* Marks the best of the four in HUD_PLAYER_STATS: puts PICTURE_BEST_PLAYER behind his part of the table. The
 * announcer speaks. (invented name) */
void Hud_MarkBestPlayer(u8 player) {
    Sound_PlayAnnouncer(ANNOUNCER_BEST_PLAYER, 1);
    switch (player) {
    case 0:
        Picture_MoveTo(PICTURE_BEST_PLAYER, 19, 3);
        break;

    case 1:
        Picture_MoveTo(PICTURE_BEST_PLAYER, 19, 182);
        break;

    case 2:
        Picture_MoveTo(PICTURE_BEST_PLAYER, 317, 3);
        break;

    case 3:
        Picture_MoveTo(PICTURE_BEST_PLAYER, 317, 182);
        break;
    }
}

/* Writes the column of a team (0 or 1) in HUD_TEAM_STATS: points, with the sets in brackets, the streak,
 * attacks won and lost out of all of them, and the first name of `bestPlayer`, an index of g_players.
 * (invented name) */
void Hud_SetTeamResults(u8 team, int points, int setsWon, int streak, int attacksWon, int attacksLost,
                        int numAttacks, int bestPlayer) {
    char string[32];
    u8 column = team * 2;
    sText *text;
    char *end;

    sprintf(string, "%i  (%i)", points, setsWon);
    text = &g_texts[TEXT_TEAM_POINTS + column];
    Text_Widen(text->string, string);
    Text_Place(text);
    sprintf(string, "%i", streak);
    text = &g_texts[TEXT_TEAM_STREAK + column];
    Text_Widen(text->string, string);
    Text_Place(text);
    sprintf(string, "%i / %i", attacksWon, numAttacks);
    text = &g_texts[TEXT_TEAM_ATTACKS_WON + column];
    Text_Widen(text->string, string);
    Text_Place(text);
    sprintf(string, "%i / %i", attacksLost, numAttacks);
    text = &g_texts[TEXT_TEAM_ATTACKS_LOST + column];
    Text_Widen(text->string, string);
    Text_Place(text);
    strcpy(string, g_players[bestPlayer].character->name);
    end = strstr(string, " ");
    if (end) {
        *end = 0;
    }
    text = &g_texts[TEXT_TEAM_BEST_PLAYER + column];
    Text_Widen(text->string, string);
    Text_Place(text);
}

/* Keeps the team that may win, with HUD_SET_POINT and HUD_MATCH_POINT. Nothing reads it. */
void Hud_SetPointTeam(u8 team) {
    g_hud.setMatchPtTeam = team;
}

/* Puts the names of two players in the pictures of HUD_TWO_NAMES, and in those of HUD_PLAYERS. Nothing calls
 * it. (invented name) */
void Hud_SetTwoNames(sPlayer *players) {
    char *name;

    name = g_hudNamePictureNames[players[0].character->id];
    Picture_SetFile(PICTURE_TWO_NAMES_1, name);
    Picture_SetFile(PICTURE_PLAYERS_NAME_1, name);
    name = g_hudNamePictureNames[players[1].character->id];
    Picture_SetFile(PICTURE_TWO_NAMES_2, name);
    Picture_SetFile(PICTURE_PLAYERS_NAME_2, name);
}

/* Keeps which players are in play, and how many players there are (up to 4), for HUD_BOWLS_ROUNDS. If the
 * element is on the screen, it does not change until it is hidden and shown again. */
void Hud_SetInPlay(u8 *inPlay, u32 numPlayers) {
    u8 i;

    g_hud.numPlayers = numPlayers;
    for (i = 0; i < numPlayers; i++) {
        g_hud.inPlay[i] = inPlay[i];
    }
}

/* The names of the players of Beach Bowls, or of the nerd smash. */
void Hud_SetPlayerNames(sPlayer *players, u8 numPlayers) {
    char *name;

    g_hud.numPlayers = numPlayers;
    if (numPlayers >= 1) {
        name = g_hudNamePictureNames[players[0].character->id];
        Picture_SetFile(PICTURE_ROUNDS_NAME_1, name);
        Picture_SetFile(PICTURE_PLAYERS_NAME_1, name);
    }
    if (numPlayers >= 2) {
        name = g_hudNamePictureNames[players[1].character->id];
        Picture_SetFile(PICTURE_ROUNDS_NAME_2, name);
        Picture_SetFile(PICTURE_PLAYERS_NAME_2, name);
    }
    if (numPlayers >= 3) {
        name = g_hudNamePictureNames[players[2].character->id];
        Picture_SetFile(PICTURE_ROUNDS_NAME_3, name);
        Picture_SetFile(PICTURE_PLAYERS_NAME_3, name);
    }
    if (numPlayers >= 4) {
        name = g_hudNamePictureNames[players[3].character->id];
        Picture_SetFile(PICTURE_ROUNDS_NAME_4, name);
        Picture_SetFile(PICTURE_PLAYERS_NAME_4, name);
    }
}

/* Keeps how many rounds each player has won, and how many players there are (up to 4), for HUD_BOWLS_ROUNDS.
 * If the element is on the screen, it does not change until it is hidden and shown again. */
void Hud_SetRoundsWon(u8 *roundsWon, u8 numPlayers) {
    u8 i;

    g_hud.numPlayers = numPlayers;
    for (i = 0; i < numPlayers; i++) {
        g_hud.roundsWon[i] = roundsWon[i];
    }
}

/* Writes the points of each player in the texts of HUD_BOWLS_POINTS, and keeps how many players there are (up
 * to 4). The texts are not placed again. */
void Hud_SetPoints(u8 *points, u8 numPlayers) {
    char string[32];
    u8 i;

    g_hud.numPlayers = numPlayers;
    for (i = 0; i < numPlayers; i++) {
        sprintf(string, "%d", points[i]);
        Text_Widen(g_texts[TEXT_POINTS_1 + i].string, string);
    }
}

/* Keeps the two strings of HUD_BOWLS_TURN. The first one begins with a number of one digit in the file: "%d"
 * takes its place. */
void Hud_InitTurnStrings(void) {
    u16 string[32];
    u16 *jackString;

    Text_Copy(string, Text_GetString(TEXT_BOWLS_LEFT));
    Text_Narrow(string, &g_bowlsLeftFormat[1]);
    g_bowlsLeftFormat[0] = '%';
    g_bowlsLeftFormat[1] = 'd';
    g_bowlsLeftFormat[2] = ' ';
    jackString = Text_GetString(TEXT_THROW_JACK);
    if (jackString) {
        Text_Copy(string, jackString);
        Text_Narrow(string, g_throwJackString);
    }
}

/* Whose turn it is, and what there is to throw. */
void Hud_SetTurn(sPlayer *player, u8 numBowls, int isJack) {
    char string[32];

    g_hud.server = player->index;
    Picture_SetFile(PICTURE_TURN_NAME, g_hudNamePictureNames[player->character->id]);
    if (!isJack) {
        sprintf(string, g_bowlsLeftFormat, numBowls);
        Text_Widen(g_texts[TEXT_BOWLS_LEFT].string, string);
    } else {
        Text_Widen(g_texts[TEXT_BOWLS_LEFT].string, g_throwJackString);
    }
}

/* Who won a round. */
void Hud_SetRoundWinner(u8 player) {
    g_hud.isRoundWon = TRUE;
    Picture_SetFile(PICTURE_WINNER_HOLDER, holderNames[player]);
    Picture_SetFile(PICTURE_WINNER_NAME, g_hudNamePictureNames[g_players[player].character->id]);
}

/* Who won the game. */
void Hud_SetGameWinner(u8 player) {
    g_hud.isRoundWon = FALSE;
    Picture_SetFile(PICTURE_WINNER_HOLDER, holderNames[player]);
    Picture_SetFile(PICTURE_WINNER_NAME, g_hudNamePictureNames[g_players[player].character->id]);
}

/* Fills the table of HUD_RESULT with the players in `order`, a line for each. */
void Hud_SetResult(u8 *order, char (*lines)[32], u8 numPlayers) {
    int numPictures = 5;                        // of each player
    u8 i;

    g_hud.numPlayers = numPlayers;
    for (i = 0; i < numPlayers; i++) {
        u32 picture = PICTURE_RESULT_HOLDER + i * numPictures;

        Picture_SetFile(picture++, holderNames[order[i]]);
        Picture_SetFile(picture, g_hudNamePictureNames[g_players[order[i]].character->id]);
        Text_Widen(g_texts[TEXT_RESULT_PLAYERS + i].string, lines[i]);
    }
}

/* Gives HUD_UNLOCKED a text for each of the `count` unlocks of `ids`: see profile.h. It has room for five,
 * and nothing checks that. */
void Hud_SetUnlocked(const u16 *ids, u32 count) {
    u32 i;

    g_hud.numUnlocked = count;
    for (i = 0; i < count; i++) {
        g_texts[TEXT_UNLOCKED_FIRST + i].string = g_unlockTexts[ids[i]];
    }
}

/* Writes the numbers of HUD_MATCH_RULES. With fewer than 2 sets, the element shows just the points. */
void Hud_SetRules(u8 numSets, u8 pointsToWin) {
    char string[16];

    if (numSets >= 2) {
        g_hud.showsSets = TRUE;
        sprintf(string, "%d", numSets);
        Fnt_Widen(g_texts[TEXT_RULES_SETS].string, string);
        Text_PlaceByIndex(TEXT_RULES_SETS);
    } else {
        g_hud.showsSets = FALSE;
    }
    sprintf(string, "%d", pointsToWin);
    Fnt_Widen(g_texts[TEXT_RULES_POINTS].string, string);
    Text_PlaceByIndex(TEXT_RULES_POINTS);
}

/* Hides the buttons, the boxes of text, HUD_CONTINUE and the three messages of a tutorial, but not HUD_DEMO.
 * It also sets the effect of the screen to FX_NORMAL. */
void Hud_HideTutorial(void) {
    Fx_Set(FX_NORMAL);
    Hud_HideTutorialButtons();
    Hud_Hide(HUD_CONTINUE);
    Hud_Hide(HUD_DEMO_TEXT);
    Hud_Hide(HUD_TUT_TEXT);
    Hud_Hide(HUD_TUT_OK);
    Hud_Hide(HUD_TUT_FAILED);
    Hud_Hide(HUD_TUT_CONGRATULATIONS);
}

/* Hides the three buttons, the four arrows and the line of a tutorial: HUD_TUT_TRIANGLE to HUD_TUT_LINE. */
void Hud_HideTutorialButtons(void) {
    Hud_Hide(HUD_TUT_TRIANGLE);
    Hud_Hide(HUD_TUT_SQUARE);
    Hud_Hide(HUD_TUT_CROSS);
    Hud_Hide(HUD_TUT_UP);
    Hud_Hide(HUD_TUT_DOWN);
    Hud_Hide(HUD_TUT_LEFT);
    Hud_Hide(HUD_TUT_RIGHT);
    Hud_Hide(HUD_TUT_LINE);
}

/* Hides the texts of the tutorials. */
void Hud_HideTutorialTexts(void) {
    u32 i;

    for (i = TEXT_TUTORIALS_FIRST; i <= TEXT_TUTORIALS_LAST; i++) {
        Text_HideWithBox(i);
    }
}

/* Shows a picture. (prototype name) */
void VB_Hud_DisplaySprite(u32 picture) {
    g_pictures[picture].isShown = TRUE;
}

/* Shows a text, in the usual color. (prototype name) */
void VB_Hud_DisplayString(u32 text) {
    g_texts[text].isShown = TRUE;
    g_texts[text].drawnColor = Color_FromBytes(255, 255, 255, 255);
}

/* Hides a picture. (prototype name) */
void VB_Hud_ClearSprite(u32 picture) {
    g_pictures[picture].isShown = FALSE;
}

/* Draws the box of a text: four corners, four edges and the middle. (prototype name) */
void VB_Hud_DrawTextBox(u16 x, u16 y, u16 width, u16 height) {
    f32 size = g_pictures[PICTURE_BOX_TOP_LEFT].layout.fullWidth;  // of the corners, which are square
    f32 scaleX = width / size;
    f32 scaleY = height / size;

    x -= 16.0f;
    y -= 16.0f;
    Picture_MoveTo(PICTURE_BOX_TOP_LEFT, x - size, y - size);
    Picture_MoveTo(PICTURE_BOX_TOP_RIGHT, x + width, y - size);
    Picture_MoveTo(PICTURE_BOX_BOTTOM_LEFT, x - size, y + height);
    Picture_MoveTo(PICTURE_BOX_BOTTOM_RIGHT, x + width, y + height);
    g_pictures[PICTURE_BOX_TOP].layout.scaleX = scaleX;
    g_pictures[PICTURE_BOX_BOTTOM].layout.scaleX = scaleX;
    g_pictures[PICTURE_BOX_LEFT].layout.scaleY = scaleY;
    g_pictures[PICTURE_BOX_RIGHT].layout.scaleY = scaleY;
    g_pictures[PICTURE_BOX_MIDDLE].layout.scaleX = scaleX;
    g_pictures[PICTURE_BOX_MIDDLE].layout.scaleY = scaleY;
    Picture_MoveTo(PICTURE_BOX_TOP, x, y - size);
    Picture_MoveTo(PICTURE_BOX_BOTTOM, x, y + height);
    Picture_MoveTo(PICTURE_BOX_LEFT, x - size, y);
    Picture_MoveTo(PICTURE_BOX_RIGHT, x + width, y);
    Picture_MoveTo(PICTURE_BOX_MIDDLE, x, y);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_TOP].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_BOTTOM].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_LEFT].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_RIGHT].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_TOP_LEFT].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_TOP_RIGHT].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_BOTTOM_LEFT].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_BOTTOM_RIGHT].quad);
    Prim_AddSprite(&g_pictures[PICTURE_BOX_MIDDLE].quad);
}

/* Hides the box of a text. (prototype name) */
void VB_Hud_ClearTextBox(void) {
    VB_Hud_ClearSprite(PICTURE_BOX_TOP);
    VB_Hud_ClearSprite(PICTURE_BOX_BOTTOM);
    VB_Hud_ClearSprite(PICTURE_BOX_LEFT);
    VB_Hud_ClearSprite(PICTURE_BOX_RIGHT);
    VB_Hud_ClearSprite(PICTURE_BOX_TOP_LEFT);
    VB_Hud_ClearSprite(PICTURE_BOX_TOP_RIGHT);
    VB_Hud_ClearSprite(PICTURE_BOX_BOTTOM_LEFT);
    VB_Hud_ClearSprite(PICTURE_BOX_BOTTOM_RIGHT);
    VB_Hud_ClearSprite(PICTURE_BOX_MIDDLE);
}

/* Sets what a replay lets the player do, and shows it. (prototype name) */
void VB_Hud_SetReplayMode(int mode) {
    g_hud.replayMode = mode;
    VB_Hud_SetDisplay_Replay(TRUE);
}

/* Chooses what the screen shows during a load, LOAD_SCREEN_.... It also hides the menu, sets the effect of
 * the screen to FX_NONE, and makes the cameras forget the previous one. */
void LoadScreen_Set(u32 screen) {
    IgMenu_Hide();
    Fx_Set(FX_NONE);
    Cameras_ForgetPrevious();
    g_hud.hidesText = FALSE;
    switch (screen) {
    case LOAD_SCREEN_TEXT:
        Tex_SetTime(g_pictures[PICTURE_LOADING_ANIM].quad.texture, g_rdr.frame);
        g_hud.showLoading = NULL;
        break;

    case LOAD_SCREEN_ARCADE_MATCH:
        g_hud.showLoading = LoadScreen_ShowArcadeMatch;
        break;

    case LOAD_SCREEN_NAMES:
        g_hud.showLoading = LoadScreen_ShowNames;
        break;

    case LOAD_SCREEN_PLAIN:
        g_hud.showLoading = LoadScreen_ShowPlain;
        break;

    case LOAD_SCREEN_4:
        g_hud.showLoading = LoadScreen_ShowPlain;
        break;

    case LOAD_SCREEN_NONE:
        g_hud.hidesText = TRUE;
        g_hud.showLoading = NULL;
        break;
    }
    g_hud.loadString[0] = 0;
}

/* Keeps a copy of a string, or an empty one for NULL. Nothing calls it, and nothing here reads the string.
 * (invented name) */
void LoadScreen_SetString(const char *string) {
    if (string) {
        strcpy(g_hud.loadString, string);
    } else {
        g_hud.loadString[0] = 0;
    }
}

/* Sets the two numbers of LOAD_SCREEN_ARCADE_MATCH. A bonus match shows PICTURE_BONUS_MATCH in their place.
 * (invented name) */
void LoadScreen_SetArcadeMatch(u8 match, u8 numMatches, int isBonusMatch) {
    char string[16];

    sprintf(string, "%d", match);
    Fnt_Widen(g_texts[TEXT_ARCADE_MATCH_FIRST].string, string);
    sprintf(string, "%d", numMatches);
    Fnt_Widen(g_texts[TEXT_ARCADE_MATCH_LAST].string, string);
    g_hud.isBonusMatch = isBonusMatch;
}

/* Keeps the characters whose names the screen of a load shows. VB_Hud_LoadSprites(LOAD_MATCH) loads them, so
 * this has to come first. */
void LoadScreen_SetCharacters(int character1, int character2, int character3, int character4) {
    g_hud.characters[0] = character1;
    g_hud.characters[1] = character2;
    g_hud.characters[2] = character3;
    g_hud.characters[3] = character4;
}

/* Draws the screen of a load. The first time does it twice, once for each buffer. */
void LoadScreen_Draw(void) {
    static u8 isFirst = TRUE;
    u8 inFrame = g_rdr.inFrame;

    if (inFrame) {
        LoadScreen_Show(TRUE);
        Pictures_Draw();
        g_rdr.textureTime += 16;
        Rdr_EndFrame(0);
        LoadScreen_Show(FALSE);
    }
    Rdr_BeginFrame();
    LoadScreen_Show(TRUE);
    Pictures_Draw();
    g_rdr.textureTime += 16;
    Rdr_EndFrame(0);
    LoadScreen_Show(FALSE);
    if (isFirst) {
        Rdr_BeginFrame();
        LoadScreen_Show(TRUE);
        Pictures_Draw();
        g_rdr.textureTime += 16;
        Rdr_EndFrame(0);
        LoadScreen_Show(FALSE);
    }
    if (inFrame) {
        Rdr_BeginFrame();
    }
    isFirst = FALSE;
}

/* Shows or hides what the screen of a load is made of. */
void LoadScreen_Show(u8 show) {
    if (g_hud.showLoading) {
        g_hud.showLoading(show);
        g_pictures[PICTURE_LOADING_BACK].isShown = show;
        g_pictures[PICTURE_LOADING_TOP].isShown = show;
        g_pictures[PICTURE_LOADING_BOTTOM].isShown = show;
        g_pictures[PICTURE_LOADING_LOGO_BACK].isShown = show;
        g_pictures[PICTURE_LOADING_LOGO].isShown = show;
    }
    if (!g_hud.hidesText) {
        LoadScreen_ShowText(show);
    }
}

/* "Loading", whose brightness comes and goes. */
void LoadScreen_ShowText(u8 show) {
    u8 alpha = Angle_Sin(g_rdr.frame * 1024) * 64.0f + 96.0f;

    g_pictures[PICTURE_LOADING_ANIM].isShown = show;
    g_texts[TEXT_NOW_LOADING].isShown = show;
    g_texts[TEXT_NOW_LOADING].layout.scaleX = 1.5f;
    g_texts[TEXT_NOW_LOADING].layout.scaleY = 1.5f;
    g_texts[TEXT_NOW_LOADING].drawnColor = Color_FromBytes(alpha, 255, 255, 255);
    Text_PlaceByIndex(TEXT_NOW_LOADING);
}

void func_001446C8(void) {
}

/* Shows or hides the pictures from `first` to `last`, the last one too. Their moves stay. (invented name) */
static void Hud_ShowPictures(u32 first, u32 last, u8 show) {
    u32 i;

    for (i = first; i <= last; i++) {
        g_pictures[i].isShown = show;
    }
}

/* Shows or hides the texts from `first` to `last`, the last one too. Their moves stay. (invented name) */
static void Hud_ShowTexts(u32 first, u32 last, u8 show) {
    u32 i;

    for (i = first; i <= last; i++) {
        g_texts[i].isShown = show;
    }
}

/* What LOAD_SCREEN_ARCADE_MATCH is made of: four names with a "vs", and the two numbers of
 * LoadScreen_SetArcadeMatch() or PICTURE_BONUS_MATCH. (invented name) */
static void LoadScreen_ShowArcadeMatch(u8 show) {
    Hud_ShowPictures(PICTURE_LOADING_NAMES_FIRST, PICTURE_LOADING_NAMES_LAST, show);
    if (g_hud.isBonusMatch) {
        g_pictures[PICTURE_BONUS_MATCH].isShown = show;
    } else {
        Hud_ShowPictures(PICTURE_ARCADE_MATCH_FIRST, PICTURE_ARCADE_MATCH_LAST, show);
        Hud_ShowTexts(TEXT_ARCADE_MATCH_FIRST, TEXT_ARCADE_MATCH_LAST, show);
    }
}

/* What LOAD_SCREEN_NAMES is made of: four names with a "vs". (invented name) */
static void LoadScreen_ShowNames(u8 show) {
    Hud_ShowPictures(PICTURE_LOADING_NAMES_FIRST, PICTURE_LOADING_NAMES_LAST, show);
}

/* What LOAD_SCREEN_PLAIN and LOAD_SCREEN_4 are made of: nothing but what LoadScreen_Show() adds.
 * (invented name) */
static void LoadScreen_ShowPlain(u8 show) {
}

void func_00144808(void) {
}

/* Makes the whole screen black for a frame. */
void Hud_DrawBlack(void) {
    u32 color = Color_FromBytes(255, 0, 0, 0);
    sPrimQuad quad = gPrimBufSpriteIdentity;

    quad.texture = gpWhiteTexture;
    quad.gsState = GS_STATE_OPAQUE;
    quad.vertices[0].color = color;
    quad.vertices[1].color = color;
    quad.vertices[2].color = color;
    quad.vertices[3].color = color;
    quad.vertices[0].u = 0.0f;
    quad.vertices[0].v = 0.0f;
    quad.vertices[1].u = 1.0f;
    quad.vertices[1].v = 0.0f;
    quad.vertices[2].u = 1.0f;
    quad.vertices[2].v = 1.0f;
    quad.vertices[3].u = 0.0f;
    quad.vertices[3].v = 1.0f;
    quad.vertices[0].pos.x = -50.0f;
    quad.vertices[0].pos.y = -50.0f;
    quad.vertices[1].pos.x = 700.0f;
    quad.vertices[1].pos.y = -50.0f;
    quad.vertices[2].pos.x = 700.0f;
    quad.vertices[2].pos.y = 550.0f;
    quad.vertices[3].pos.x = -50.0f;
    quad.vertices[3].pos.y = 550.0f;
    quad.vertices[0].pos.z = 0.01f;
    quad.vertices[1].pos.z = 0.01f;
    quad.vertices[2].pos.z = 0.01f;
    quad.vertices[3].pos.z = 0.01f;
    Prim_AddSprite(&quad);
}

/* The move of TEXT_COUNT_DOWN while HUD_COUNT_DOWN is shown: it counts down. */
u8 Hud_UpdateCountDown(int index, u32 move, u32 time) {
    char string[16];
    sText *text = &g_texts[index];
    sPictureMove *thisMove = &text->moves[move];

    if (time - thisMove->startTime > s_countDownTime || s_isCountDownSkipped) {
        s_isCountDownSkipped = FALSE;
        if (s_countDown == 0) {
            text->isShown = FALSE;
            return FALSE;
        }
        s_countDown--;
        s_countDownTime += s_countDownStep;
        Sound_CountDown(s_countDown, TRUE);
        sprintf(string, "%d", s_countDown);
        Fnt_Widen(text->string, string);
        return TRUE;
    }
    return TRUE;
}

/* Sets how long the numbers of HUD_COUNT_DOWN stay, in milliseconds. Does nothing while the count is 8 or
 * more. */
void Hud_SetCountDownStep(int step) {
    if (s_countDown < 8) {
        s_countDownStep = step;
    }
}

/* Makes the count of HUD_COUNT_DOWN go to the next number at once. Does nothing while the count is
 * 8 or more. */
void Hud_SkipCountDown(void) {
    if (s_countDown < 8) {
        s_isCountDownSkipped = TRUE;
    }
}

/* Loads the texture of a quad. */
void Quad_LoadTexture(sPrimQuad *quad, char *file) {
    void *phys;

    quad->texture = Res_Load(file, NULL, 0, &phys, file);
    Rdr_TexConstruct(quad->texture, phys);
    quad->gsState = GS_STATE_BLEND_NO_DEPTH;
    Quad_SetColorBytes(quad, 255, 255, 255, 255);
}
