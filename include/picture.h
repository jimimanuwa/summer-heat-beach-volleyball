// picture.h -- the pictures and the texts of the screen (names are invented unless noted)

#ifndef PICTURE_H
#define PICTURE_H

#include "common.h"
#include "fnt.h"
#include "hud.h"
#include "prim.h"
#include "vec.h"

#define NUM_PICTURES        518
#define NUM_TEXTS           464
#define TEXT_CAMERA_NAME    28                  // in g_texts: what HUD_CAMERA shows. See hud.c for the others
// HUD_PLAYER_STATS, for each player: three texts at the top, and then four rows of a title and three texts;
// a holder, a name, and the pictures of the table (PICTURE_PLAYER_STATS_...)
#define TEXT_PLAYER_STATS_FIRST     354
#define TEXT_PLAYER_STATS_TITLES    357
#define TEXTS_OF_PLAYER_STATS       19
#define PICTURES_OF_PLAYER_STATS    40
#define PICTURE_MOVES       4                   // that a picture or a text can have at a time

// Some of the pictures, named after their files, which are in g_pictureDefs, or after the element that has
// them, HUD_...
enum {
    // The screen of a load
    PICTURE_LOADING_BACK = 1,               // "pic_256.tex"
    PICTURE_LOADING_LOGO_BACK = 2,          // "logo_tr.tex", larger and faint
    PICTURE_LOADING_TOP = 3,                // "loading_border_tr.tex", twice
    PICTURE_LOADING_BOTTOM = 4,
    PICTURE_LOADING_LOGO = 5,               // "logo_tr.tex"
    PICTURE_LOADING_ANIM = 6,               // "logo.atx"
    // HUD_MESSAGE, and among its pictures those of HUD_SET_POINT, HUD_MATCH_POINT and HUD_DEUCE
    PICTURE_MESSAGE_WHITE = 8,              // "White.tex", with those of GAME_OVER
    PICTURE_IN_BACK = 9,
    PICTURE_IN_FRONT = 10,
    PICTURE_OUT_BACK = 11,
    PICTURE_OUT_FRONT = 12,
    PICTURE_TOUCHED_BACK = 13,
    PICTURE_TOUCHED_FRONT = 14,
    PICTURE_COURT_CHANGE_BACK = 15,
    PICTURE_COURT_CHANGE_FRONT = 16,
    PICTURE_GAME_OVER_BACK = 17,
    PICTURE_GAME_OVER_FRONT = 18,
    PICTURE_YOU_WIN_BACK = 19,
    PICTURE_YOU_WIN_FRONT = 20,
    PICTURE_YOU_LOSE_BACK = 21,
    PICTURE_YOU_LOSE_FRONT = 22,
    PICTURE_NEW_CHALLENGER_BACK = 23,
    PICTURE_NEW_CHALLENGER_FRONT = 24,
    PICTURE_FOUL_BACK = 25,
    PICTURE_FOUL_FRONT = 26,
    PICTURE_FOUR_TOUCHES = 27,              // the kind of a foul, as the next two
    PICTURE_TWO_TOUCHES = 28,
    PICTURE_UNDER_NET = 29,
    PICTURE_SET_POINT = 30,
    PICTURE_MATCH_POINT = 31,
    PICTURE_DEUCE = 32,
    PICTURE_TEAM_A_POINT = 33,              // "teamA_tr.tex", with WINS_POINT
    PICTURE_TEAM_B_POINT = 34,
    PICTURE_WINS_POINT = 35,
    PICTURE_TEAM_A_SET = 36,
    PICTURE_TEAM_B_SET = 37,
    PICTURE_WINS_SET = 38,
    PICTURE_TEAM_A_MATCH = 40,
    PICTURE_TEAM_B_MATCH = 41,
    PICTURE_WINS_MATCH = 42,
    PICTURE_DEMO = 48,                      // these two are of HUD_DEMO_LOGO
    PICTURE_LOGO = 49,
    PICTURE_COUNT_DOWN_CONTINUE = 50,       // "continue_tr.tex"
    PICTURE_COUNT_DOWN_COUNTER = 51,        // "counter_tr.tex"
    PICTURE_UNLOCKED_FIRST = 52,            // "congratulations_tr.tex", "unlocked_tr.tex"
    PICTURE_UNLOCKED_BARS_FIRST = 54,       // one for each thing
    PICTURE_UNLOCKED_BARS_LAST = 58,
    PICTURE_CONTINUE_LINE = 59,             // these two are of HUD_CONTINUE
    PICTURE_CONTINUE_CROSS = 61,            // "X_but_tr.tex"
    // The tutorials
    PICTURE_TUT_CROSS = 62,
    PICTURE_TUT_SQUARE = 64,
    PICTURE_TUT_TRIANGLE = 65,
    PICTURE_TUT_LINE = 66,
    PICTURE_BUTTON_X = 67,                  // in a text, as the next two
    PICTURE_BUTTON_TRIANGLE = 68,
    PICTURE_BUTTON_SQUARE = 69,
    PICTURE_TUT_UP = 71,
    PICTURE_TUT_DOWN = 72,
    PICTURE_TUT_LEFT = 73,
    PICTURE_TUT_RIGHT = 74,
    PICTURE_TUT_CONGRATULATIONS = 75,
    PICTURE_TUT_OK = 76,
    PICTURE_TUT_FAILED = 77,
    // The box of a text: its edges, its corners and the middle
    PICTURE_BOX_TOP = 78,
    PICTURE_BOX_BOTTOM = 79,
    PICTURE_BOX_LEFT = 80,
    PICTURE_BOX_RIGHT = 81,
    PICTURE_BOX_TOP_LEFT = 82,
    PICTURE_BOX_BOTTOM_LEFT = 83,
    PICTURE_BOX_TOP_RIGHT = 84,
    PICTURE_BOX_BOTTOM_RIGHT = 85,
    PICTURE_BOX_MIDDLE = 86,
    // A match
    PICTURE_VENUE_HOLDER = 87,              // "logo_holder_tr.tex"
    PICTURE_VENUE_LOGO = 88,
    PICTURE_VENUE_BAR = 89,                 // "vicsolid_2_tr.tex"
    PICTURE_VENUE_BORDER = 90,              // "vicborder_2_tr.tex"
    PICTURE_SCORE = 91,
    PICTURE_MINI_SCORE_A = 92,
    PICTURE_MINI_SCORE_B = 93,
    PICTURE_HURRY_UP = 95,
    PICTURE_NAMES_FIRST = 96,
    PICTURE_NAMES_1 = 98,
    PICTURE_NAMES_2 = 99,
    PICTURE_NAMES_3 = 100,
    PICTURE_NAMES_4 = 101,
    PICTURE_NAMES_LAST = 101,
    PICTURE_SETS_A = 102,                   // four marks for each team
    PICTURE_SETS_B = 106,
    PICTURE_SERVE_FRAME = 110,
    PICTURE_SERVE_HOLDERS = 111,            // one for each player
    PICTURE_SERVE_NAME = 115,
    PICTURE_SERVE_ANIM = 116,               // "server_tr.atx"
    PICTURE_STATS = 117,
    PICTURE_TEAM_STATS_FIRST = 118,
    PICTURE_TEAM_STATS_ROWS = 121,          // five, of six pictures: a bar and its border for team A, for the
                                            // title and for team B
    PICTURE_TEAM_STATS_LAST = 150,
    PICTURE_BEST_PLAYER = 151,              // "win_back_tr.tex", under his part of the table
    PICTURE_PLAYER_STATS_NAME_1 = 153,
    PICTURE_PLAYER_STATS_BOXES = 154,       // of the first player: three boxes with their borders, and then
    PICTURE_PLAYER_STATS_TITLES = 160,      // four rows of the bar of a title, its border, and three boxes
    PICTURE_PLAYER_STATS_NAME_2 = 193,
    PICTURE_PLAYER_STATS_NAME_3 = 233,
    PICTURE_PLAYER_STATS_NAME_4 = 273,
    PICTURE_PLAYER_STATS_LAST = 311,        // BEST_PLAYER is the first
    PICTURE_MATCH_PLAYERS_FIRST = 312,      // "mini_vs_tr.tex"
    PICTURE_MATCH_PLAYERS_NAME_1 = 315,
    PICTURE_MATCH_PLAYERS_NAME_2 = 316,
    PICTURE_MATCH_PLAYERS_NAME_3 = 317,
    PICTURE_MATCH_PLAYERS_NAME_4 = 318,
    PICTURE_MATCH_PLAYERS_LAST = 318,
    PICTURE_RULES_SETS = 319,               // "best_of_tr.tex", and two more
    PICTURE_RULES_POINTS = 322,
    PICTURE_RULES_LAST = 323,               // "points_to_win_tr.tex"
    PICTURE_CUP_FIRST = 324,
    PICTURE_CUP_BAR_1 = 326,                // for each of its texts
    PICTURE_CUP_BORDER_1 = 327,
    PICTURE_CUP_LAST = 327,                 // when it has one text
    PICTURE_CUP_BAR_2 = 328,
    PICTURE_CUP_BORDER_2 = 329,
    PICTURE_CUP_LAST_2 = 329,               // when it has two
    // Beach Bowls and the nerd smash
    PICTURE_ROUNDS_1 = 330,                 // for each player a shadow, a holder, his name and five marks
    PICTURE_ROUNDS_NAME_1 = 332,
    PICTURE_ROUNDS_2 = 338,
    PICTURE_ROUNDS_NAME_2 = 340,
    PICTURE_ROUNDS_3 = 346,
    PICTURE_ROUNDS_NAME_3 = 348,
    PICTURE_ROUNDS_4 = 354,
    PICTURE_ROUNDS_NAME_4 = 356,
    PICTURE_POINTS_1 = 362,                 // for each player a shadow and a red square
    PICTURE_POINTS_2 = 364,
    PICTURE_POINTS_3 = 366,
    PICTURE_POINTS_4 = 368,
    PICTURE_TIE_1 = 370,                    // "death_1_tr.tex"
    PICTURE_TIE_2 = 371,
    PICTURE_BOWLS_CONTROLS_FIRST = 372,     // for each button a bar, its border and the button
    PICTURE_BOWLS_L3_BAR = 372,
    PICTURE_BOWLS_L3_BORDER = 373,
    PICTURE_BOWLS_CROSS_BAR = 375,
    PICTURE_BOWLS_CROSS_BORDER = 376,
    PICTURE_BOWLS_R3_BAR = 378,
    PICTURE_BOWLS_R3_BORDER = 379,
    PICTURE_BOWLS_CIRCLE_BAR = 381,
    PICTURE_BOWLS_CIRCLE_BORDER = 382,
    PICTURE_BOWLS_CONTROLS_LAST = 383,
    PICTURE_TURN_FRAME = 384,
    PICTURE_TURN_HOLDERS = 385,             // one for each player
    PICTURE_TURN_NAME = 389,
    PICTURE_TURN_ANIM = 390,                // "server_tr.atx"
    PICTURE_PLAYERS_1 = 391,                // for each player a shadow, a holder and his name
    PICTURE_PLAYERS_NAME_1 = 393,
    PICTURE_PLAYERS_2 = 394,
    PICTURE_PLAYERS_NAME_2 = 396,
    PICTURE_PLAYERS_3 = 397,
    PICTURE_PLAYERS_NAME_3 = 399,
    PICTURE_PLAYERS_4 = 400,
    PICTURE_PLAYERS_NAME_4 = 402,
    PICTURE_PLAYERS_VS = 403,               // "mini_vs_tr.tex", three times
    PICTURE_WINNER_FIRST = 406,
    PICTURE_WINNER_HOLDER = 407,
    PICTURE_WINNER_NAME = 408,
    PICTURE_WINS_ROUND = 409,               // "set_win_text_tr.tex"
    PICTURE_WINS_GAME = 410,                // "wins_match_tr.tex"
    PICTURE_RESULT_TITLE = 411,             // "match_results_tr.tex"
    PICTURE_RESULT_PLAYERS = 412,           // for each a shadow, a holder, his name, a bar and its border
    PICTURE_RESULT_HOLDER = 413,            // of the first one
    // The screen of a load again
    PICTURE_LOADING_NAMES_FIRST = 432,
    PICTURE_LOADING_NAME_1 = 434,
    PICTURE_LOADING_NAME_2 = 437,
    PICTURE_LOADING_NAME_3 = 440,
    PICTURE_LOADING_NAME_4 = 443,
    PICTURE_LOADING_NAMES_LAST = 444,       // "mini_vs_tr.tex"
    PICTURE_BONUS_MATCH = 445,
    PICTURE_ARCADE_MATCH_FIRST = 446,       // a shadow and a red square, "OF", and two more
    PICTURE_ARCADE_MATCH_LAST = 450,        // nothing shows the next one, "matches_tr.tex"
    // Signs, and the buttons at the edges of the screen, whose bar and border are "vicsolid_2_tr.tex" and
    // "vicborder_2_tr.tex"
    PICTURE_TWO_NAMES_FIRST = 452,
    PICTURE_TWO_NAMES_1 = 454,
    PICTURE_TWO_NAMES_2 = 457,
    PICTURE_TWO_NAMES_LAST = 457,
    PICTURE_READY = 458,
    PICTURE_GO = 459,
    PICTURE_NERD_TIME_UP = 460,
    PICTURE_HOUSE_CONTROLS_FIRST = 461,
    PICTURE_HOUSE_STICKS_BAR = 461,         // with L3 and R3
    PICTURE_HOUSE_STICKS_BORDER = 462,
    PICTURE_HOUSE_SHOULDERS_BAR = 465,      // with L1, R1, L2 and R2
    PICTURE_HOUSE_SHOULDERS_BORDER = 466,
    PICTURE_HOUSE_TRIANGLE_BAR = 469,
    PICTURE_HOUSE_TRIANGLE_BORDER = 470,
    PICTURE_HOUSE_TRIANGLE_BUTTON = 471,
    PICTURE_HOUSE_CONTROLS_LAST = 471,
    PICTURE_HOUSE_BUTTONS_FIRST = 472,
    PICTURE_HOUSE_CIRCLE_BAR = 472,         // "CONTROLS"
    PICTURE_HOUSE_CIRCLE_BORDER = 473,
    PICTURE_HOUSE_CIRCLE_BUTTON = 474,
    PICTURE_INTERACT_FIRST = 475,
    PICTURE_INTERACT_BAR = 475,
    PICTURE_INTERACT_BORDER = 476,
    PICTURE_INTERACT_BUTTON = 477,
    PICTURE_INTERACT_LAST = 477,
    PICTURE_HOUSE_BUTTONS_LAST = 477,
    PICTURE_SKIP = 480,
    PICTURE_PRESS_START_CONTINUE = 481,
    PICTURE_START_SIGN = 482,
    PICTURE_NEXT = 483,
    PICTURE_START_SKIP_ALL_BAR = 486,
    PICTURE_START_SKIP_ALL_BORDER = 487,
    PICTURE_START_SKIP_ALL_BUTTON = 488,
    PICTURE_START_CONTINUE_BAR = 489,
    PICTURE_START_CONTINUE_BORDER = 490,
    PICTURE_START_CONTINUE_BUTTON = 491,
    PICTURE_START_EXIT_BAR = 492,
    PICTURE_START_EXIT_BORDER = 493,
    PICTURE_START_EXIT_BUTTON = 494,
    PICTURE_CROSS_NEXT_BAR = 495,
    PICTURE_CROSS_NEXT_BORDER = 496,
    PICTURE_CROSS_NEXT_BUTTON = 497,
    PICTURE_CROSS_CONTINUE_BAR = 498,
    PICTURE_CROSS_CONTINUE_BORDER = 499,
    PICTURE_CROSS_CONTINUE_BUTTON = 500,
    PICTURE_CROSS_SKIP_BORDER = 501,
    PICTURE_CROSS_SKIP_BUTTON = 502,
    PICTURE_CROSS_SKIP_BAR = 503,
    // What a wipe shows, HUD_REPLAY and HUD_FADE
    PICTURE_WIPE_2 = 504,                   // "Black.tex"
    PICTURE_WIPE_3 = 505,                   // "White.tex"
    PICTURE_REPLAY_TOP = 506,               // "border_line_tr.tex", twice
    PICTURE_REPLAY_BOTTOM = 507,
    PICTURE_REWIND = 508,                   // "l1_tr.tex"
    PICTURE_FORWARD = 509,                  // "r2_tr.tex"
    PICTURE_REPLAY_STICK = 510,             // "analogue_tr.tex"
    PICTURE_REPLAY_DPAD = 511,
    PICTURE_REPLAY_START = 512,
    PICTURE_REPLAY_CROSS_SKIP = 513,
    PICTURE_REPLAY_VCR = 514,
    PICTURE_REPLAY_SKIP = 515,
    PICTURE_WIPE_1 = 516,                   // "ballSwipe_tr.tex"
    PICTURE_FADE = 517                      // "Black.tex"
};

// sPictureLayout.flags: the edge that the place is from, and so on
#define LAYOUT_LEFT         0x0001
#define LAYOUT_RIGHT        0x0002
#define LAYOUT_TOP          0x0004
#define LAYOUT_BOTTOM       0x0008
#define LAYOUT_MIDDLE_X     0x0010
#define LAYOUT_MIDDLE_Y     0x0020
#define LAYOUT_IN_WINDOW    0x0040              // a text of several lines
#define LAYOUT_FLIPPED_Y    0x0080
#define LAYOUT_FLIPPED_X    0x0100
#define LAYOUT_HAS_BOX      0x0200              // the text is in a box, which grows with it
#define LAYOUT_REPEATED_X   0x0400              // the scale repeats the texture, and does not stretch it
#define LAYOUT_REPEATED_Y   0x0800
#define LAYOUT_TURNED       0x1000
#define LAYOUT_CENTERED_X   0x2000              // around its place
#define LAYOUT_CENTERED_Y   0x4000

// One step of a move: `index` is of the picture or of the text, `move` of its sPictureMove. It returns 0 when
// the move has ended
typedef u8 fnPictureMove(int index, u32 move, u32 time);

// A way that a picture or a text moves now
typedef struct {
    u32            startTime;
    u32            length;
    fnPictureMove *function;                    // NULL if there is none
    u32            data;                        // milliseconds, pixels or a sSpring *: see MOVE_...
                                                // (prototype name)
} sPictureMove;

// Where it is on the screen
typedef struct {
    u32 flags;                                  // LAYOUT_...
    f32 scaleX;
    f32 scaleY;
    f32 x;                                      // from the edge, as it is now
    f32 y;
    u16 angle;                                  // with LAYOUT_TURNED
    f32 width;
    f32 height;
    f32 left;                                   // these four are in pixels of the screen
    f32 top;
    f32 drawnWidth;
    f32 drawnHeight;
    f32 fullWidth;                              // without the scale
    f32 fullHeight;
    f32 startX;                                 // where it goes back to
    f32 startY;
} sPictureLayout;

typedef struct {
    u8             isShown;
    sPictureLayout layout;
    sPrimQuad      quad;
    u32            color;                       // without the fades
    u8             move;                        // the last one that began
    sPictureMove   moves[PICTURE_MOVES];
} sPicture;

// A line of text on the screen
typedef struct {
    u8             isShown;
    sPictureLayout layout;
    u16           *string;
    u32            color;                       // without the fades
    u32            drawnColor;                  // and with them: the one that is drawn
    sRdrFnt       *font;
    u8             move;                        // the last one that began
    sPictureMove   moves[PICTURE_MOVES];
} sText;

// What MOVE_SPRING needs, by sPictureMove.data
typedef struct {
    sVec2 position;
    sVec2 velocity;
    sVec2 start;
    sVec2 target;
    u32   time;                                 // of the last step, on the clock of sGame.systemTime
} sSpring;

extern sPicture g_pictures[NUM_PICTURES];
extern sText    g_texts[NUM_TEXTS];

// How a picture or a text moves: an index into g_pictureMoves and g_pictureTextMoves
enum {
    MOVE_GROW,
    MOVE_FADE_IN,
    MOVE_FADE_OUT,
    MOVE_FADE_OUT_LATE,                         // it waits for data milliseconds
    MOVE_FADE_IN_OUT,                           // it stays for data milliseconds in the middle
    MOVE_RISE_OUT,
    MOVE_DROP_IN,
    MOVE_SLIDE_OUT,                             // to the left, as the next ones
    MOVE_SLIDE_IN,                              // from data pixels away
    MOVE_BLINK,
    MOVE_PULSE,
    MOVE_SLIDE_IN_OUT,
    MOVE_SLIDE_BOTH,                            // the same to the other side
    MOVE_SPRING,
    MOVE_SPIN,                                  // a turn takes data milliseconds
    NUM_MOVES
};

void Pictures_Init(void);
void Pictures_Draw(void);                       // and the texts
void Texts_SetLanguage(const char *language);   // "us"...
void Quad_SetColorBytes(sPrimQuad *quad, u8 a, u8 r, u8 g, u8 b);
void Quad_SetColor(sPrimQuad *quad, u32 color);

void Quad_Set(sPrimQuad *quad, f32 left, f32 top, f32 z, f32 width, f32 height);

void          Pictures_Load(eLoad load);
// A picture, by its number
sPicture     *Picture_SetFile(int index, char *file);       // NULL if the name is empty
void          Picture_MoveTo(int index, u16 x, u16 y);
void          Picture_PlaceByIndex(int index);              // after its scale or its place changes
void          Picture_Hide(int index);                      // at once
sPictureMove *Picture_StartMove(int index, int kind, u32 length);       // MOVE_...
sPictureMove *Picture_StartFunction(int index, fnPictureMove *function, u32 length);

// A text
void          Text_Place(sText *text);                      // after its scale or its string changes
void          Text_PlaceByIndex(int index);
void          Text_Hide(int index);
void          Text_HideWithBox(int index);
sPictureMove *Text_StartMove(int index, int kind, u32 length);
sPictureMove *Text_StartFunction(int index, fnPictureMove *function, u32 length);

// Strings of 16 bits. A 0 ends them, or two '$'
int  Text_IsEnd(const u16 *string);
u16 *Text_GetString(int id);                    // of the game, by its number
u16 *Text_GetUnlockString(int id);              // what an unlock is called, by its id: see profile.h
void Text_Copy(u16 *to, const u16 *from);
int  Text_CopyAndCount(u16 *to, const u16 *from);    // returns the index of the last character, or -1
void Text_Widen(u16 *to, const u8 *from);
void Text_Narrow(const u16 *from, u8 *to);

// The marks of the buttons in a text, for fnt.c
int  ButtonMarks_IsMark(u8 c);
void ButtonMarks_Add(u8 c, u16 x, u16 y);

#endif
