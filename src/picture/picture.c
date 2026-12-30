// picture.c -- the pictures and the texts of the screen: where they are, how they move, and what is drawn
//
// Names are invented unless noted. picture.h has the functions that the rest of the game calls.

#include "cameras.h"
#include "common.h"
#include "fnt.h"
#include "game.h"
#include "hud.h"
#include "libc.h"
#include "mem.h"
#include "picture.h"
#include "prim.h"
#include "profile.h"
#include "res.h"
#include "setup.h"
#include "texture.h"
#include "vec.h"

#define FIRST_PICTURE_ON_TOP    PICTURE_WIPE_1         // from here on, they are drawn over the texts
#define FIRST_CHARACTER         0x1a        // of the files of texts. Those before it are separators
#define SHADOW_SIZE             2
#define SCREEN_MARGIN           16.0f       // on each side
#define AREA_REDUCED            0x1         // sScreenArea.flags: pictures and texts are scaled to the area
#define DROP_HEIGHT             64.0f
#define SLIDE_WIDTH             250.0f
#define MAX_BUTTON_MARKS        8
#define BUTTON_MARK_POUND       '\xa3'      // the pound sign

typedef struct {
    eLoad load;                             // what the game loads it for
    char file[32];
    f32  x;
    f32  y;
    u16  flags;                             // LAYOUT_...
} sPictureDef;

typedef struct {
    f32 x;
    f32 y;
    u16 width;                              // with LAYOUT_IN_WINDOW
    u16 height;
    u16 flags;                              // LAYOUT_...
    u16 size;                               // room that it needs, in characters, if its string changes
} sTextDef;

// A picture of a button in a text
typedef struct {
    f32 x;
    f32 y;
    int picture;
} sButtonMark;

// The part of the screen that is used
typedef struct {
    u8  flags;                              // AREA_REDUCED
    f32 width;
    f32 height;
    f32 left;                               // these four are margins
    f32 right;
    f32 top;
    f32 bottom;
    f32 scaleX;
    f32 scaleY;
    f32 textScale;                          // of the first font
    u8  unk28[4];
} sScreenArea;

typedef struct {
    u16         *gameTexts;                 // "unicode_us.txt"
    u16         *unlockTexts;               // "unlockunicode_us.txt"
    const char  *name;                      // "us"
    sResArchive *archive;                   // "misc_us.all"
} sLanguage;

void Pictures_Hide(eLoad load);
void Texts_Hide(void);
void Pictures_SetLayouts(eLoad load);
void Texts_SetUp(void);
void Text_SetScale(sText *text);
void Picture_Draw(int index);
void Text_Draw(int index);
void Picture_DrawNow(int index);
void Text_DrawNow(int index);
void Screen_SetArea(u8 flags, f32 width, f32 height, f32 left, f32 right, f32 top, f32 bottom);
void Picture_Load(int index);
void Picture_FlipX(int index);
void Picture_FlipY(int index);
void Picture_SetAngle(int index, u16 angle);
void Picture_Turn(sPicture *picture);
sText *Text_SetUp(int index);
void Layout_Place(sPictureLayout *layout);
void Quad_SetCorners(sPrimQuad *quad, f32 left, f32 top, f32 width, f32 height);
void Picture_Place(sPicture *picture);
u16 *Text_Find(int id, u16 *file);
int Layout_GetFlag(const char *word);
void Layout_Read(int id, const u8 *text, sPictureLayout *layout);
void Moves_Update(int index, sPictureMove *moves);
int Moves_Find(sPictureMove *moves, fnPictureMove *function);
u8 Moves_FindFree(sPictureMove *moves, u8 first);
u8 Moves_Start(sPictureMove *moves, fnPictureMove *function, u32 length, u8 move);
u8 Text_NoMove(int index, u32 move, u32 time);
u8 Picture_Grow(int index, u32 move, u32 time);
u8 Text_Grow(int index, u32 move, u32 time);
u8 Picture_Shrink(int index, u32 move, u32 time);
u8 Text_Shrink(int index, u32 move, u32 time);
u8 Picture_FadeIn(int index, u32 move, u32 time);
u8 Text_FadeIn(int index, u32 move, u32 time);
u8 Picture_FadeOut(int index, u32 move, u32 time);
u8 Text_FadeOut(int index, u32 move, u32 time);
u8 Picture_FadeOutLate(int index, u32 move, u32 time);
u8 Text_FadeOutLate(int index, u32 move, u32 time);
u8 Picture_FadeInOut(int index, u32 move, u32 time);
u8 Text_FadeInOut(int index, u32 move, u32 time);
u8 Picture_Blink(int index, u32 move, u32 time);
u8 Text_Blink(int index, u32 move, u32 time);
u8 Picture_Pulse(int index, u32 move, u32 time);
u8 Text_Pulse(int index, u32 move, u32 time);
u8 Picture_DropIn(int index, u32 move, u32 time);
u8 Picture_RiseOut(int index, u32 move, u32 time);
u8 Picture_SlideIn(int index, u32 move, u32 time);
u8 Picture_SlideOut(int index, u32 move, u32 time);
u8 Picture_SlideInOut(int index, u32 move, u32 time);
u8 Text_SlideInOut(int index, u32 move, u32 time);
u8 Picture_SlideBoth(int index, u32 move, u32 time);
u8 Text_SlideBoth(int index, u32 move, u32 time);
u8 Picture_Spring(int index, u32 move, u32 time);
u8 Picture_Spin(int index, u32 move, u32 time);
void ButtonMarks_Clear(void);
void ButtonMarks_Draw(void);

sPictureDef g_pictureDefs[NUM_PICTURES] = {
    { LOAD_MATCH, "", 0.0f, 0.0f, LAYOUT_BOTTOM | LAYOUT_MIDDLE_X },
    { LOAD_LEVEL, "pic_256.tex", -16.0f, -16.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_LEVEL, "logo_tr.tex", 5.0f, 35.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "loading_border_tr.tex", -15.0f, -49.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "loading_border_tr.tex", -15.0f, -16.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_LEVEL, "logo_tr.tex", 5.0f, 38.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_ALWAYS, "logo.atx", 0.0f, -7.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_ALWAYS, "white.tex", 200.0f, 200.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "White.tex", -16.0f, -16.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "in_back_tr.tex", 0.0f, 110.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "in_front_tr.tex", 0.0f, 101.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "out_back_tr.tex", 0.0f, 113.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "out_front_tr.tex", 0.0f, 126.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "touched_back_tr.tex", 0.0f, 108.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "touched_front_tr.tex", 0.0f, 117.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "courtchange_back_tr.tex", 70.0f, 11.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "courtchange_front_tr.tex", 0.0f, 40.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "lose_back_tr.tex", 0.0f, 92.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "game_over_tr.tex", 0.0f, 154.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "win_back_tr.tex", 0.0f, 110.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "you_win_tr.tex", 0.0f, 130.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "lose_back_tr.tex", 0.0f, 110.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "lose_front_tr.tex", 0.0f, 101.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "new_chall_back_tr.tex", 0.0f, 87.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "new_chall_front_tr.tex", 38.0f, 175.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "out_back_tr.tex", 0.0f, 93.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "foul_tr.tex", 0.0f, 126.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "4_touch_tr.tex", 0.0f, 206.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "2_touch_tr.tex", 0.0f, 206.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "under_net_tr.tex", 30.0f, 206.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "setpoint_tr.tex", 119.0f, 62.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "matchpoint_front_tr.tex", 119.0f, 62.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "deuce_front_tr.tex", 119.0f, 62.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamA_tr.tex", 114.0f, 250.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamB_tr.tex", 114.0f, 250.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "wins_point_tr.tex", 252.0f, 266.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamA_tr.tex", 114.0f, 250.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamB_tr.tex", 114.0f, 250.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_text_tr.tex", 252.0f, 266.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "congratulations_tr.tex", 7.0f, 10.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamA_tr.tex", 114.0f, 250.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamB_tr.tex", 114.0f, 250.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "wins_match_tr.tex", 252.0f, 266.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "time_out_back_tr.tex", 240.0f, 170.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "time_out_front_tr.tex", 166.0f, 207.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamA_tr.tex", 239.0f, 105.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamB_tr.tex", 239.0f, 105.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_good_tr.tex", 7.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_LANGUAGE, "demo_tr.tex", 0.0f, 0.0f, LAYOUT_BOTTOM | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "new_logo_tr.tex", 0.0f, -30.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "continue_tr.tex", 71.0f, 69.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "counter_tr.tex", 0.0f, 106.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "congratulations_tr.tex", 11.0f, 23.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "unlocked_tr.tex", 0.0f, 85.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "unlock_text_bar_tr.tex", -16.0f, 146.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "unlock_text_bar_tr.tex", -16.0f, 186.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "unlock_text_bar_tr.tex", -16.0f, 226.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "unlock_text_bar_tr.tex", -16.0f, 266.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "unlock_text_bar_tr.tex", -16.0f, 306.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "border_line_tr.tex", -16.0f, -30.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "start_but_tr.tex", 484.0f, 410.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "X_but_tr.tex", 590.0f, 10.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_TUTORIAL, "tut_x_button_tr.atx", 540.0f, 364.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_circle_button_tr.atx", 580.0f, 332.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_square_button_tr.atx", 500.0f, 332.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_tri_button_tr.atx", 540.0f, 300.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_line_tr.tex", 470.0f, 332.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_button_x_tr.tex", 590.0f, 407.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_button_tri_tr.tex", 590.0f, 407.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_button_square_tr.tex", 590.0f, 407.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "", 590.0f, 407.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_AN_up_tr.atx", 540.0f, 364.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_AN_down_tr.atx", 540.0f, 364.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_AN_left_tr.atx", 540.0f, 364.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_AN_right_tr.atx", 540.0f, 364.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_TUTORIAL, "tut_congratulations_tr.tex", 0.0f, 160.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_TUTORIAL, "tut_ok_tr.tex", 0.0f, 160.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_TUTORIAL, "tut_failed_tr.tex", 0.0f, 160.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "tut_box_horizontal_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_horizontal_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_vertical_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_vertical_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_corner_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_corner_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_corner_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_corner_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "tut_box_middle_tr.tex", 0.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "logo_holder_tr.tex", 0.0f, 20.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "", -5.0f, 5.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 369.0f, 150.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 363.0f, 153.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "scoreboard_tr.tex", 233.0f, -41.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "mini_score_tr.tex", 516.0f, 1.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 560.0f, 1.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "hurry_up_tr.tex", 119.0f, 62.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play1+2_borders_tr.tex", 11.0f, 4.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "play3+4_borders_tr.tex", 391.0f, 4.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 20.0f, 42.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bradley_stewart_tr.tex", 46.0f, 10.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "hayley_reid_tr.tex", 428.0f, 42.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "jessica_johansson_tr.tex", 404.0f, 10.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 10.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 36.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 62.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 88.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 573.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 547.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 521.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "set_win_icon_tr.tex", 495.0f, 62.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "serve_frame_tr.tex", 8.0f, 20.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 59.0f, 28.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_2_holder_tr.tex", 59.0f, 28.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_3_holder_tr.tex", 59.0f, 28.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_4_holder_tr.tex", 59.0f, 28.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 65.0f, 35.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "server_tr.atx", 11.0f, 22.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "abby_stats_tr.tex", -40.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "teamA_tr.tex", 7.0f, 0.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "match_results_tr.tex", 218.0f, 3.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "teamB_tr.tex", 472.0f, 0.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 8.0f, 63.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 2.0f, 66.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 150.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 153.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 359.0f, 63.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 353.0f, 66.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 8.0f, 132.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 2.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 150.0f, 102.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 153.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 359.0f, 132.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 353.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 8.0f, 201.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 2.0f, 204.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 150.0f, 171.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 153.0f, 167.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 359.0f, 201.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 353.0f, 204.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 8.0f, 270.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 2.0f, 273.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 150.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 153.0f, 236.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 359.0f, 270.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 353.0f, 273.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 8.0f, 339.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 2.0f, 342.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 150.0f, 309.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 153.0f, 305.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 359.0f, 339.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 353.0f, 342.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "win_back_tr.tex", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 3.0f, 31.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 10.0f, 37.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_2_holder_tr.tex", 3.0f, 214.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 10.0f, 220.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 216.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 216.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 216.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 3.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 182.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 186.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 221.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 225.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 260.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 264.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_3_holder_tr.tex", 306.0f, 31.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 313.0f, 37.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 33.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 29.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 57.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 98.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 135.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 131.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 168.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_4_holder_tr.tex", 306.0f, 214.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 313.0f, 220.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 216.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 216.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 216.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 240.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 281.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 277.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 318.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 314.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 303.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_1_tr.tex", 306.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 485.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 489.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 524.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 528.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "box_tr.tex", 563.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "boxborder_tr.tex", 567.0f, 351.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_vs_tr.tex", 268.0f, 280.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play1+2_borders_tr.tex", 70.0f, 313.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play3+4_borders_tr.tex", 325.0f, 313.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "nicole_slater_tr.tex", 80.0f, 323.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "nicole_slater_tr.tex", 107.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "nicole_slater_tr.tex", 360.0f, 323.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "nicole_slater_tr.tex", 335.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "best_of_tr.tex", 6.0f, 22.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 138.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "sets_tr.tex", 183.0f, 22.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 348.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "points_to_win_tr.tex", 394.0f, 22.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "congratulations_tr.tex", 10.0f, 23.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "completed_tr.tex", 0.0f, 1105.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_1_tr.tex", 0.0f, 83.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_1_tr.tex", 4.0f, 79.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 50.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 4.0f, 46.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "play_shadow_tr.tex", 7.0f, 49.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 11.0f, 45.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 17.0f, 52.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 10.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 36.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 62.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 88.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 114.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 7.0f, 81.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_2_holder_tr.tex", 11.0f, 77.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 17.0f, 84.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 10.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 36.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 62.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 88.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 114.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 417.0f, 49.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_3_holder_tr.tex", 421.0f, 45.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 427.0f, 52.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 579.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 553.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 527.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 501.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 475.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 417.0f, 81.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_4_holder_tr.tex", 421.0f, 77.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 427.0f, 84.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 579.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 553.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 527.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 501.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_icon_tr.tex", 475.0f, 110.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_shadow_tr.tex", 190.0f, 43.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 194.0f, 39.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_shadow_tr.tex", 190.0f, 78.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 194.0f, 74.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_shadow_tr.tex", 361.0f, 43.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 366.0f, 39.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_shadow_tr.tex", 361.0f, 78.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 366.0f, 74.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "death_1_tr.tex", 0.0f, 111.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "death_2_tr.tex", 0.0f, 201.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 13.0f, 41.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 7.0f, 38.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_l3_tr.tex", 15.0f, 46.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 13.0f, 4.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 7.0f, 1.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "button_x_tr.tex", 16.0f, 12.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 13.0f, 41.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 7.0f, 38.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_r3_tr.tex", 15.0f, 47.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 13.0f, 4.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 7.0f, 1.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "button_o_tr.tex", 16.0f, 13.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "serve_frame_tr.tex", 8.0f, 220.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 59.0f, 228.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_2_holder_tr.tex", 59.0f, 228.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_3_holder_tr.tex", 59.0f, 228.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_4_holder_tr.tex", 59.0f, 228.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 65.0f, 235.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "server_tr.atx", 11.0f, 222.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 203.0f, 94.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 207.0f, 90.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 213.0f, 97.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 203.0f, 169.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_2_holder_tr.tex", 207.0f, 165.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 214.0f, 172.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 203.0f, 248.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_3_holder_tr.tex", 207.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 214.0f, 251.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 203.0f, 323.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_4_holder_tr.tex", 207.0f, 319.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 214.0f, 326.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_vs_tr.tex", 274.0f, 120.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_vs_tr.tex", 274.0f, 195.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_vs_tr.tex", 274.0f, 274.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 223.0f, 209.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 227.0f, 205.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 234.0f, 212.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "set_win_text_tr.tex", 203.0f, 248.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "wins_match_tr.tex", 203.0f, 248.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "match_results_tr.tex", 211.0f, 22.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 108.0f, 124.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 112.0f, 120.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 118.0f, 127.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 302.0f, 117.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 296.0f, 120.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 108.0f, 167.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 112.0f, 163.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 118.0f, 170.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 302.0f, 160.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 296.0f, 163.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 108.0f, 210.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 112.0f, 206.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 118.0f, 213.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 302.0f, 203.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 296.0f, 206.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 108.0f, 253.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 112.0f, 249.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 118.0f, 256.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 302.0f, 246.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 296.0f, 249.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 8.0f, 218.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 12.0f, 214.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 18.0f, 221.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 85.0f, 248.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_2_holder_tr.tex", 89.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 95.0f, 251.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 421.0f, 218.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_3_holder_tr.tex", 424.0f, 214.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 430.0f, 221.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 336.0f, 248.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_4_holder_tr.tex", 340.0f, 244.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 346.0f, 251.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_vs_tr.tex", 269.0f, 210.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "bonus_match_tr.tex", 184.0f, 31.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_shadow_tr.tex", 222.0f, 310.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 227.0f, 306.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "of_tr.tex", 288.0f, 306.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_shadow_tr.tex", 331.0f, 310.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "mini_score_tr.tex", 336.0f, 306.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_FRONT_END, "matches_tr.tex", 379.0f, 306.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 17.0f, 359.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 21.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 27.0f, 362.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_shadow_tr.tex", 407.0f, 359.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "play_1_holder_tr.tex", 411.0f, 355.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "abby_beckingham_tr.tex", 417.0f, 362.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_NERD_SMASH, "ready_tr.tex", 0.0f, 140.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_NERD_SMASH, "go_tr.tex", 0.0f, 140.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_NERD_SMASH, "nerd_time_up_tr.tex", 0.0f, 160.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 25.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 27.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "bh_l3_tr.tex", 30.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "bh_r3_tr.tex", 150.0f, 19.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 66.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 68.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "bh_l1r1_tr.tex", 10.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "bh_l2r2_tr.tex", 165.0f, 61.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 25.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 27.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "bh_tri_tr.tex", 9.0f, 32.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_circ_tr.tex", 9.0f, 8.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 43.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 41.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_x_tr.tex", 9.0f, 49.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "next_tr.tex", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "skip_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "skip_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "press_start_continue_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "start_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "next_tr.tex", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "X_skip_tr.tex", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "start_but_tr.tex", 270.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "start_but_tr.tex", 270.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "start_but_tr.tex", 270.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_x_tr.tex", 9.0f, 49.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_x_tr.tex", 9.0f, 49.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicborder_2_tr.tex", 3.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "bh_x_tr.tex", 9.0f, 49.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vicsolid_2_tr.tex", 0.0f, 2.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_ALWAYS, "Black.tex", -16.0f, -16.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "White.tex", -16.0f, -16.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "border_line_tr.tex", -15.0f, -22.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_MATCH, "border_line_tr.tex", -15.0f, -22.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "l1_tr.tex", -42.0f, 0.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "r2_tr.tex", 42.0f, 0.0f, LAYOUT_TOP | LAYOUT_MIDDLE_X },
    { LOAD_MATCH, "analogue_tr.tex", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "dpad_tr.tex", 0.0f, -3.0f, LAYOUT_RIGHT | LAYOUT_TOP },
    { LOAD_LANGUAGE, "start_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "x_skip_tr.tex", 0.0f, 0.0f, LAYOUT_LEFT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "vcr_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_LANGUAGE, "skip_tr.tex", 0.0f, 0.0f, LAYOUT_RIGHT | LAYOUT_BOTTOM },
    { LOAD_MATCH, "ballSwipe_tr.tex", 640.0f, -350.0f, LAYOUT_LEFT | LAYOUT_TOP },
    { LOAD_ALWAYS, "Black.tex", -16.0f, -16.0f, LAYOUT_LEFT | LAYOUT_TOP }
};

sTextDef g_pictureTextDefs[NUM_TEXTS] = {
    { 0.0f, 40.0f, 0, 0, LAYOUT_BOTTOM | LAYOUT_MIDDLE_X, 0 },
    { 277.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM | LAYOUT_CENTERED_X, 4 },
    { 340.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM | LAYOUT_CENTERED_X, 4 },
    { 536.0f, 12.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 4 },
    { 581.0f, 12.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 4 },
    { 25.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 16 },
    { 0.0f, 10.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_TOP, 16 },
    { 30.0f, 80.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 6 },
    { 480.0f, 80.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 6 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 3 },
    { -85.0f, 10.0f, 0, 0, LAYOUT_BOTTOM | LAYOUT_MIDDLE_X, 0 },
    { 85.0f, 10.0f, 0, 0, LAYOUT_BOTTOM | LAYOUT_MIDDLE_X, 0 },
    { 25.0f, 43.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 25.0f, 17.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 25.0f, 43.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 25.0f, 17.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 45.0f, 75.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 0.0f, 35.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_TOP, 0 },
    { 0.0f, 60.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_TOP, 0 },
    { 0.0f, 80.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 0 },
    { 0.0f, 140.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 0 },
    { 0.0f, 80.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 0 },
    { 21.0f, 158.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 224.0f, 158.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 4 },
    { 347.0f, 158.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 550.0f, 158.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 4 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 0.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 40.0f, 10.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_TOP, 32 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 0.0f, 0.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 30.0f, 10.0f, 500, 100, LAYOUT_RIGHT | LAYOUT_BOTTOM | LAYOUT_IN_WINDOW, 0 },
    { 532.0f, 410.0f, 500, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 50.0f, 250.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 200.0f, 32.0f, 350, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW | LAYOUT_HAS_BOX, 0 },
    { 217.0f, 50.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 4 },
    { 217.0f, 85.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 4 },
    { 389.0f, 50.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 4 },
    { 389.0f, 85.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 4 },
    { 52.0f, 47.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 52.0f, 47.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 40.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 40.0f, 10.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 60.0f, 280.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 315.0f, 125.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 315.0f, 168.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 315.0f, 211.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 315.0f, 254.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 243.0f, 316.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 4 },
    { 352.0f, 316.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 4 },
    { -20.0f, 200.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 3 },
    { 0.0f, 158.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 32 },
    { 0.0f, 198.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 32 },
    { 0.0f, 238.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 32 },
    { 0.0f, 278.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 32 },
    { 0.0f, 318.0f, 0, 0, LAYOUT_TOP | LAYOUT_MIDDLE_X, 32 },
    { 160.0f, 72.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 310.0f, 38.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 455.0f, 72.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 160.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 310.0f, 107.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 455.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 160.0f, 210.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 310.0f, 176.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 455.0f, 210.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 160.0f, 279.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 310.0f, 245.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 455.0f, 279.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 16 },
    { 160.0f, 348.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 310.0f, 314.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 455.0f, 348.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 32 },
    { 193.0f, 39.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 232.0f, 39.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 271.0f, 39.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 13.0f, 64.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 67.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 67.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 67.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 13.0f, 101.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 104.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 104.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 104.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 13.0f, 138.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 13.0f, 175.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 178.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 178.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 178.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 193.0f, 223.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 232.0f, 223.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 271.0f, 223.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 13.0f, 248.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 251.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 251.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 251.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 13.0f, 285.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 288.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 288.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 288.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 13.0f, 322.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 325.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 325.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 325.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 13.0f, 359.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 206.0f, 362.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 245.0f, 362.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 284.0f, 362.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 496.0f, 39.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 535.0f, 39.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 574.0f, 39.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 316.0f, 64.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 67.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 67.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 67.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 316.0f, 101.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 104.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 104.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 104.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 316.0f, 138.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 141.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 316.0f, 175.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 178.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 178.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 178.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 496.0f, 223.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 535.0f, 223.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 574.0f, 223.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 316.0f, 248.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 251.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 251.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 251.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 316.0f, 285.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 288.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 288.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 288.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 316.0f, 322.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 325.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 325.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 325.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 316.0f, 359.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 509.0f, 362.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 548.0f, 362.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 587.0f, 362.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 157.0f, 34.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 367.0f, 34.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_CENTERED_X, 0 },
    { 391.0f, 126.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 375.0f, 161.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 32 },
    { 15.0f, 89.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 32 },
    { 15.0f, 56.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 15.0f, 89.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 32 },
    { 15.0f, 56.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 10.0f, 0.0f, 0, 0, LAYOUT_BOTTOM | LAYOUT_MIDDLE_X, 0 },
    { 65.0f, 37.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 220.0f, 37.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 77.0f, 77.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 232.0f, 77.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 35.0f, 37.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_TOP, 0 },
    { 35.0f, 8.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 35.0f, 49.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 },
    { 75.0f, 40.0f, 450, 100, LAYOUT_LEFT | LAYOUT_TOP | LAYOUT_IN_WINDOW, 0 },
    { 35.0f, 8.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 15.0f, 8.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 15.0f, 8.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 15.0f, 8.0f, 0, 0, LAYOUT_RIGHT | LAYOUT_BOTTOM, 0 },
    { 35.0f, 8.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 35.0f, 8.0f, 0, 0, LAYOUT_LEFT | LAYOUT_BOTTOM, 0 },
    { 0.0f, 10.0f, 0, 0, LAYOUT_LEFT | LAYOUT_TOP, 0 }
};

fnPictureMove *g_pictureMoves[NUM_MOVES] = {
    Picture_Grow,
    Picture_FadeIn,
    Picture_FadeOut,
    Picture_FadeOutLate,
    Picture_FadeInOut,
    Picture_RiseOut,
    Picture_DropIn,
    Picture_SlideOut,
    Picture_SlideIn,
    Picture_Blink,
    Picture_Pulse,
    Picture_SlideInOut,
    Picture_SlideBoth,
    Picture_Spring,
    Picture_Spin
};

fnPictureMove *g_pictureTextMoves[NUM_MOVES] = {
    Text_Grow,
    Text_FadeIn,
    Text_FadeOut,
    Text_FadeOutLate,
    Text_FadeInOut,
    Text_NoMove,
    Text_NoMove,
    Text_NoMove,
    Text_NoMove,
    Text_Blink,
    Text_Pulse,
    Text_SlideInOut,
    Text_SlideBoth,
    Text_NoMove,
    Text_NoMove
};

sPicture    g_pictures[NUM_PICTURES];
sText       g_texts[NUM_TEXTS];
sButtonMark g_buttonMarks[MAX_BUTTON_MARKS];
sScreenArea g_screenArea;
sLanguage   g_language;

u32  g_numButtonMarks;
u16 *g_textMemory;
u32  g_textMemorySize;
u16 *g_nextText;

static char s_languageFiles[3][24];

// Turns a corner around a point
static inline void Corner_Turn(sVec3 *position, const sVec2 *middle, f32 sine, f32 cosine) {
    sVec2 corner;
    f32 x;
    f32 y;

    corner.x = position->x - middle->x;
    corner.y = position->y - middle->y;
    x = corner.x * cosine - corner.y * sine;
    y = corner.y * cosine + corner.x * sine;
    corner.x = x;
    corner.y = y;
    position->x = middle->x + corner.x;
    position->y = middle->y + corner.y;
}

static inline void Picture_SetScale(int index, f32 x, f32 y) {
    g_pictures[index].layout.scaleX = x;
    g_pictures[index].layout.scaleY = y;
    Picture_PlaceByIndex(index);
}

static inline void Text_SetLayoutScale(int index, f32 x, f32 y) {
    g_texts[index].layout.scaleX = x;
    g_texts[index].layout.scaleY = y;
    Text_PlaceByIndex(index);
}

static inline void Picture_SetColor(int index, u32 color) {
    g_pictures[index].color = color;
    Quad_SetColor(&g_pictures[index].quad, color);
}

/* Sets the place of a picture, from the edges of its layout, and works its corners out again. The start that
 * the moves count from (startX and startY) stays. */
static inline void Picture_SetPlace(int index, f32 x, f32 y) {
    sPicture *picture = &g_pictures[index];
    sPictureLayout *layout = &picture->layout;

    layout->x = x;
    layout->y = y;
    Picture_Place(picture);
}

/* Starts everything up, and loads what is always in memory. */
void Pictures_Init(void) {
    memset(&g_language, 0, sizeof(g_language));
    memset(&g_screenArea, 0, sizeof(g_screenArea));
    memset(g_pictures, 0, sizeof(g_pictures));
    memset(g_texts, 0, sizeof(g_texts));
    g_screenArea.flags = AREA_REDUCED;
    g_screenArea.width = PRIM_SCREEN_WIDTH;
    g_screenArea.height = PRIM_SCREEN_HEIGHT;
    g_screenArea.left = SCREEN_MARGIN;
    g_screenArea.right = SCREEN_MARGIN;
    g_screenArea.top = SCREEN_MARGIN;
    g_screenArea.bottom = SCREEN_MARGIN;
    g_screenArea.scaleX = 1.0f;
    g_screenArea.scaleY = 1.0f;
    g_screenArea.textScale = Game_GetFontScale(14);
    Pictures_Load(LOAD_ALWAYS);
    Pictures_Load(LOAD_FRONT_END);
}

/* Loads the texts of a language ("us") and the pictures with words, in the place of those before, and gives
 * every text its first string again. Nothing, if it is the same pointer as the last time. */
void Texts_SetLanguage(const char *language) {
    char path[32];
    void *phys;
    u32 i;

    if (language == g_language.name) {
        return;
    }
    Mem_SetHeap(gMemSmallHeap);
    strcpy(path, "\\res\\");
    Res_SetPath(path);
    if (g_language.archive != NULL) {
        Res_FreeArchive(g_language.archive);
        Mem_Free(g_textMemory);
    }
    Mem_MergeFreeBlocks();
    g_language.name = language;
    sprintf(s_languageFiles[0], "misc_%s.all", language);
    sprintf(s_languageFiles[1], "unicode_%s.txt", language);
    sprintf(s_languageFiles[2], "unlockunicode_%s.txt", language);
    g_language.archive = Res_LoadArchive(s_languageFiles[0], NULL, 0);
    g_language.gameTexts = Res_Load(s_languageFiles[1], &g_textMemorySize, 0, &phys, "Unicode Text");
    g_language.unlockTexts = Res_Load(s_languageFiles[2], NULL, 0, &phys, "Unlock Unicode Text");
    Rdr_FntUnicodeConstruct(g_language.gameTexts);
    Rdr_FntUnicodeConstruct(g_language.unlockTexts);
    for (i = 0; i < NUM_TEXTS; i++) {
        g_textMemorySize += g_pictureTextDefs[i].size;     // BUG: these are characters, of two bytes each
    }
    g_nextText = g_textMemory = Mem_Malloc(g_textMemorySize, "unicode mem");
    Texts_SetUp();
    Pictures_Load(LOAD_LANGUAGE);
    Cameras_LoadNames();
}

/* Loads the pictures of a part of the game. */
void Pictures_Load(eLoad load) {
    u32 i;

    for (i = 0; i < NUM_PICTURES; i++) {
        if (load == g_pictureDefs[i].load) {
            Picture_Load(i);
        }
    }
    Pictures_SetLayouts(load);
}

/* Hides the pictures of a part of the game. Nobody calls it. */
void Pictures_Hide(eLoad load) {
    u32 i;

    for (i = 0; i < NUM_PICTURES; i++) {
        if (load == g_pictureDefs[i].load) {
            Picture_Hide(i);
        }
    }
}

/* Hides every text. Nobody calls it. */
void Texts_Hide(void) {
    u32 i;

    for (i = 0; i < NUM_TEXTS; i++) {
        Text_Hide(i);
    }
}

/* Scales the table of HUD_PLAYER_STATS of a player: five rows of three boxes, each with its border, and in
 * all but the first a title, with its bar and its border. Then the texts of the same places. */
static void Pictures_SetPlayerStatsLayouts(int player) {
    u32 i;
    u32 j;
    int offset = player * PICTURES_OF_PLAYER_STATS;
    int index = offset + PICTURE_PLAYER_STATS_BOXES;
    int title = offset + PICTURE_PLAYER_STATS_TITLES;

    for (i = 0; i < 5; i++) {
        for (j = 0; j < 6; j++) {
            Picture_SetScale(index, 1.1875f, 0.6875f);
            index++;
        }
        index += 2;                         // over a title
    }
    index = title;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 2; j++) {
            Picture_SetScale(index, 0.84375f, 0.8125f);
            index++;
        }
        index += 6;
    }
    offset = player * TEXTS_OF_PLAYER_STATS;
    index = offset + TEXT_PLAYER_STATS_FIRST;
    title = offset + TEXT_PLAYER_STATS_TITLES;
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 3; j++) {
            Text_SetLayoutScale(index, 0.6f, 0.6f);
            index++;
        }
        index++;
    }
    index = title;
    for (i = 0; i < 4; i++) {
        Text_SetLayoutScale(index, 0.9f, 0.9f);
        index += 4;
    }
}

/* A button at the edge of the screen: `first` is its bar, and its border and the button come next. The bar
 * and the border are turned the other way and made longer. */
static void Pictures_SetButtonLayouts(int first) {
    Picture_FlipX(first);
    Picture_FlipX(first + 1);
    Picture_SetScale(first, 1.6f, 1.0f);
    Picture_SetScale(first + 1, 1.6f, 1.0f);
    Picture_SetScale(first + 2, 0.8f, 0.8f);
}

/* Sets what g_pictureDefs does not say of the pictures that have just been loaded: scales, turns and colors.
 * Whatever was loaded, it also scales those that hold words to the length that these have in the language. */
void Pictures_SetLayouts(eLoad load) {
    u32 i;
    u32 j;
    int index;

    switch (load) {
    case LOAD_MATCH:
        Picture_FlipY(PICTURE_BOX_BOTTOM);
        Picture_FlipX(PICTURE_BOX_RIGHT);
        Picture_FlipY(PICTURE_BOX_BOTTOM_LEFT);
        Picture_FlipX(PICTURE_BOX_TOP_RIGHT);
        Picture_FlipY(PICTURE_BOX_BOTTOM_RIGHT);
        Picture_FlipX(PICTURE_BOX_BOTTOM_RIGHT);
        Picture_FlipY(PICTURE_REPLAY_TOP);
        g_pictures[PICTURE_REPLAY_TOP].layout.scaleX = 20.0f;
        g_pictures[PICTURE_REPLAY_BOTTOM].layout.scaleX = 20.0f;
        Picture_PlaceByIndex(PICTURE_REPLAY_TOP);
        Picture_PlaceByIndex(PICTURE_REPLAY_BOTTOM);
        g_pictures[PICTURE_MINI_SCORE_A].color = 0x407f7f7f;
        g_pictures[PICTURE_MINI_SCORE_B].color = 0x407f7f7f;
        Quad_SetColor(&g_pictures[PICTURE_MINI_SCORE_A].quad, 0x407f7f7f);
        Quad_SetColor(&g_pictures[PICTURE_MINI_SCORE_B].quad, 0x407f7f7f);
        Picture_PlaceByIndex(PICTURE_MINI_SCORE_A);
        Picture_PlaceByIndex(PICTURE_MINI_SCORE_B);
        g_pictures[PICTURE_WIPE_1].layout.scaleX = 4.3f;
        g_pictures[PICTURE_WIPE_1].layout.scaleY = 4.3f;
        g_pictures[PICTURE_WIPE_2].layout.scaleX = 40.0f;
        g_pictures[PICTURE_WIPE_2].layout.scaleY = 34.0f;
        g_pictures[PICTURE_WIPE_3].layout.scaleX = 40.0f;
        g_pictures[PICTURE_WIPE_3].layout.scaleY = 34.0f;
        g_pictures[PICTURE_MESSAGE_WHITE].layout.scaleX = 40.0f;
        g_pictures[PICTURE_MESSAGE_WHITE].layout.scaleY = 34.0f;
        Picture_SetScale(PICTURE_FADE, 40.0f, 40.0f);
        Picture_FlipX(PICTURE_BOWLS_R3_BAR);
        Picture_FlipX(PICTURE_BOWLS_R3_BORDER);
        Picture_FlipX(PICTURE_BOWLS_CIRCLE_BAR);
        Picture_FlipX(PICTURE_BOWLS_CIRCLE_BORDER);
        Picture_SetScale(PICTURE_POINTS_1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_1 + 1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_2, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_2 + 1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_3, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_3 + 1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_4, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_POINTS_4 + 1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_PLAYERS_VS, 0.7f, 0.7f);
        Picture_SetScale(PICTURE_PLAYERS_VS + 1, 0.7f, 0.7f);
        Picture_SetScale(PICTURE_PLAYERS_VS + 2, 0.7f, 0.7f);
        Picture_SetScale(PICTURE_ARCADE_MATCH_FIRST, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_ARCADE_MATCH_FIRST + 1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_ARCADE_MATCH_LAST - 1, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_ARCADE_MATCH_LAST, 1.2f, 0.8f);
        Picture_SetScale(PICTURE_BOWLS_L3_BAR, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_L3_BORDER, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_CROSS_BAR, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_CROSS_BORDER, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_R3_BAR, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_R3_BORDER, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_CIRCLE_BAR, 1.2f, 1.0f);
        Picture_SetScale(PICTURE_BOWLS_CIRCLE_BORDER, 1.2f, 1.0f);
        Picture_SetAngle(PICTURE_TIE_2, DEGREES(-15));
        Picture_SetColor(PICTURE_TIE_1, 0x407f7f7f);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 1);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 6);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 7);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 12);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 13);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 18);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 19);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 24);
        Picture_FlipX(PICTURE_TEAM_STATS_ROWS + 25);
        index = PICTURE_TEAM_STATS_ROWS + 2;    // the titles
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 2; j++) {
                Picture_SetScale(index, 1.54f, 1.0f);
                index++;
            }
            index += 4;
        }
        Pictures_SetPlayerStatsLayouts(0);
        Pictures_SetPlayerStatsLayouts(1);
        Pictures_SetPlayerStatsLayouts(2);
        Pictures_SetPlayerStatsLayouts(3);
        Picture_SetScale(PICTURE_BEST_PLAYER, 1.8f, 1.8f);
        for (i = PICTURE_UNLOCKED_BARS_FIRST; i <= PICTURE_UNLOCKED_BARS_LAST; i++) {
            Picture_SetScale(i, 40.0f, 1.0f);
        }
        Picture_SetScale(PICTURE_CUP_BAR_1, 1.3f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BORDER_1, 1.3f, 1.0f);
        Picture_SetScale(PICTURE_NEW_CHALLENGER_BACK, 1.5f, 1.5f);
        Picture_SetScale(PICTURE_NEW_CHALLENGER_FRONT, 1.5f, 1.5f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BUTTON, 0.6f, 0.6f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BUTTON, 0.6f, 0.6f);
        Picture_SetScale(PICTURE_INTERACT_BUTTON, 0.6f, 0.6f);
        Picture_FlipX(PICTURE_HOUSE_TRIANGLE_BAR);
        Picture_FlipX(PICTURE_HOUSE_TRIANGLE_BORDER);
        Pictures_SetButtonLayouts(PICTURE_START_SKIP_ALL_BAR);
        Pictures_SetButtonLayouts(PICTURE_START_CONTINUE_BAR);
        Pictures_SetButtonLayouts(PICTURE_START_EXIT_BAR);
        break;
    case LOAD_LEVEL:
        Picture_SetColor(PICTURE_LOADING_BACK, 0x7f282828);
        Picture_SetScale(PICTURE_LOADING_BACK, 2.5f, 2.0f);
        Picture_FlipY(PICTURE_LOADING_TOP);
        Picture_SetScale(PICTURE_LOADING_TOP, 20.0f, 1.2f);
        Picture_SetScale(PICTURE_LOADING_BOTTOM, 20.0f, 1.2f);
        Picture_PlaceByIndex(PICTURE_LOADING_TOP);
        Picture_PlaceByIndex(PICTURE_LOADING_BOTTOM);
        Picture_SetColor(PICTURE_LOADING_LOGO_BACK, 0x107f7f7f);
        Picture_SetScale(PICTURE_LOADING_LOGO_BACK, 1.3f, 1.3f);
        break;
    case LOAD_FRONT_END:
    case LOAD_ALWAYS:
    case LOAD_TUTORIAL:
    case LOAD_NERD_SMASH:
    case LOAD_LANGUAGE:
        break;
    }

    // Words are as long as the language makes them
    switch (gCurrentProfile.language) {
    case LANGUAGE_ENGLISH:
        Picture_SetScale(PICTURE_HOUSE_STICKS_BAR, 1.5f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_STICKS_BORDER, 1.5f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BAR, 1.5f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BORDER, 1.5f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BAR, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BORDER, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BAR, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BORDER, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BAR, 1.0f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BORDER, 1.0f, 1.0f);
        Picture_SetPlace(PICTURE_START_EXIT_BUTTON, 270.0f, 0.0f);
        Picture_SetScale(PICTURE_CUP_BAR_2, 1.5f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BORDER_2, 1.5f, 1.0f);
        break;
    case LANGUAGE_FRENCH:
        Picture_SetScale(PICTURE_HOUSE_STICKS_BAR, 1.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_STICKS_BORDER, 1.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BAR, 1.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BORDER, 1.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BORDER, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BORDER, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BORDER, 0.9f, 1.0f);
        Picture_SetPlace(PICTURE_START_EXIT_BUTTON, 331.0f, 0.0f);
        Picture_SetScale(PICTURE_START_EXIT_BAR, 1.8f, 1.0f);
        Picture_SetScale(PICTURE_START_EXIT_BORDER, 1.8f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BAR_2, 2.1f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BORDER_2, 2.1f, 1.0f);
        Picture_SetScale(PICTURE_VENUE_BAR, 1.22f, 1.0f);
        Picture_SetScale(PICTURE_VENUE_BORDER, 1.22f, 1.0f);
        break;
    case LANGUAGE_GERMAN:
        Picture_SetScale(PICTURE_HOUSE_STICKS_BAR, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_STICKS_BORDER, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BAR, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BORDER, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BAR, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BORDER, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BAR, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BORDER, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BAR, 0.8f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BORDER, 0.8f, 1.0f);
        Picture_SetPlace(PICTURE_START_EXIT_BUTTON, 380.0f, 0.0f);
        Picture_SetScale(PICTURE_START_EXIT_BAR, 2.05f, 1.0f);
        Picture_SetScale(PICTURE_START_EXIT_BORDER, 2.05f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BAR_2, 2.6f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BORDER_2, 2.6f, 1.0f);
        Picture_SetScale(PICTURE_VENUE_BAR, 1.22f, 1.0f);
        Picture_SetScale(PICTURE_VENUE_BORDER, 1.22f, 1.0f);
        break;
    case LANGUAGE_ITALIAN:
        Picture_SetScale(PICTURE_HOUSE_STICKS_BAR, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_STICKS_BORDER, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BAR, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BORDER, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BORDER, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BORDER, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BORDER, 0.9f, 1.0f);
        Picture_SetPlace(PICTURE_START_EXIT_BUTTON, 285.0f, 0.0f);
        Picture_SetScale(PICTURE_START_EXIT_BAR, 1.6f, 1.0f);
        Picture_SetScale(PICTURE_START_EXIT_BORDER, 1.6f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BAR_2, 1.5f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BORDER_2, 1.5f, 1.0f);
        break;
    case LANGUAGE_SPANISH:
        Picture_SetScale(PICTURE_HOUSE_STICKS_BAR, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_STICKS_BORDER, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BAR, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_SHOULDERS_BORDER, 1.7f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_TRIANGLE_BORDER, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_HOUSE_CIRCLE_BORDER, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BAR, 0.9f, 1.0f);
        Picture_SetScale(PICTURE_INTERACT_BORDER, 0.9f, 1.0f);
        Picture_SetPlace(PICTURE_START_EXIT_BUTTON, 330.0f, 0.0f);
        Picture_SetScale(PICTURE_START_EXIT_BAR, 1.8f, 1.0f);
        Picture_SetScale(PICTURE_START_EXIT_BORDER, 1.8f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BAR_2, 2.3f, 1.0f);
        Picture_SetScale(PICTURE_CUP_BORDER_2, 2.3f, 1.0f);
        Picture_SetScale(PICTURE_VENUE_BAR, 1.15f, 1.0f);
        Picture_SetScale(PICTURE_VENUE_BORDER, 1.15f, 1.0f);
        break;
    }
}

/* Gives every text its first string. */
void Texts_SetUp(void) {
    u32 i;

    for (i = 0; i < NUM_TEXTS; i++) {
        Text_SetUp(i);
    }
    Hud_FindUnlockTexts();
}

/* Gives the four corners the same color, from 0 to 255 here: Color_FromBytes() halves it. */
void Quad_SetColorBytes(sPrimQuad *quad, u8 a, u8 r, u8 g, u8 b) {
    quad->vertices[0].color = Color_FromBytes(a, r, g, b);
    quad->vertices[1].color = Color_FromBytes(a, r, g, b);
    quad->vertices[2].color = Color_FromBytes(a, r, g, b);
    quad->vertices[3].color = Color_FromBytes(a, r, g, b);
}

/* Gives the four corners the same color, already packed: see Color_FromBytes. */
void Quad_SetColor(sPrimQuad *quad, u32 color) {
    quad->vertices[0].color = color;
    quad->vertices[1].color = color;
    quad->vertices[2].color = color;
    quad->vertices[3].color = color;
}

/* Gives the current font the scale of a text and of the screen. The first font has a size of its own too. */
void Text_SetScale(sText *text) {
    sPictureLayout *layout = &text->layout;

    if (text->font == &g_game.fonts[0]) {
        Fnt_SetScale(g_screenArea.scaleX * layout->scaleX * g_screenArea.textScale,
                     g_screenArea.scaleY * layout->scaleY * g_screenArea.textScale);
    } else {
        Fnt_SetScale(g_screenArea.scaleX * layout->scaleX, g_screenArea.scaleY * layout->scaleY);
    }
    Fnt_SetLetterSpacing(2);
}

/* Moves a picture, and draws it if it is still shown. */
void Picture_Draw(int index) {
    sPicture *picture = &g_pictures[index];

    if (picture->isShown & 1) {
        Moves_Update(index, picture->moves);
        if (picture->isShown & 1) {
            Prim_AddSprite(&g_pictures[index].quad);
        }
    }
}

/* Moves a text, and draws it if it is still shown: first its shadow, in black, and then the text, SHADOW_SIZE
   pixels up and to the left. LAYOUT_IN_WINDOW breaks it into lines, and LAYOUT_HAS_BOX puts a box behind
   it. */
void Text_Draw(int index) {
    sText *text = &g_texts[index];
    sPictureLayout *layout;
    sTextDef *def;

    if (!(text->isShown & 1)) {
        return;
    }
    Fnt_Set(text->font);
    Fnt_SetLetterSpacing(2);
    Moves_Update(index, text->moves);
    if (!(text->isShown & 1)) {
        return;
    }
    def = &g_pictureTextDefs[index];
    layout = &text->layout;
    if (def->flags & LAYOUT_IN_WINDOW) {
        Fnt_SetColor(text->drawnColor & 0xff000000);
        Fnt_SetPos(layout->left, layout->top);
        Text_SetScale(text);
        Fnt_SetWindow((int)layout->left, (int)layout->top, def->width, def->height, FALSE);
        if (def->flags & LAYOUT_HAS_BOX) {
            int height = Fnt_GetWideStringHeight(text->string, def->width);

            VB_Hud_DrawTextBox((int)text->layout.left, (int)text->layout.top, def->width, height);
        }
        Fnt_DrawWideStringInWindow(FNT_LEFT | FNT_TOP, text->string);
        Fnt_SetColor(text->drawnColor);
        Fnt_SetPos((int)layout->left - SHADOW_SIZE, (int)layout->top - SHADOW_SIZE);
        Fnt_SetWindow((int)layout->left - SHADOW_SIZE, (int)layout->top - SHADOW_SIZE, def->width,
                      def->height, FALSE);
        Fnt_DrawWideStringInWindow(FNT_LEFT | FNT_TOP, text->string);
    } else {
        Fnt_SetColor(text->drawnColor & 0xff000000);
        Fnt_SetPos(layout->left, layout->top);
        Text_SetScale(text);
        if (def->flags & LAYOUT_HAS_BOX) {
            int height = Fnt_GetWideStringHeight(text->string, 640);

            VB_Hud_DrawTextBox((int)text->layout.left, (int)text->layout.top, def->width, height);
        }
        Fnt_DrawWideLine(text->string);
        Fnt_SetColor(text->drawnColor);
        Fnt_SetPos((int)layout->left - SHADOW_SIZE, (int)layout->top - SHADOW_SIZE);
        Fnt_DrawWideLine(text->string);
    }
}

/* Draws everything that is shown. While the game plays itself, only a few pictures. */
void Pictures_Draw(void) {
    u32 i;

    ButtonMarks_Clear();
    if (!g_setup.demoFlags) {
        VB_Hud_Render();
        for (i = 0; i < FIRST_PICTURE_ON_TOP; i++) {
            Picture_Draw(i);
        }
        for (i = 0; i < NUM_TEXTS; i++) {
            Text_Draw(i);
        }
        for (i = FIRST_PICTURE_ON_TOP; i < NUM_PICTURES; i++) {
            Picture_Draw(i);
        }
    } else {
        Picture_Draw(PICTURE_DEMO);
        Picture_Draw(PICTURE_LOGO);
        Picture_Draw(PICTURE_WIPE_2);
        Picture_Draw(PICTURE_WIPE_3);
        Picture_Draw(PICTURE_WIPE_1);
        Picture_Draw(PICTURE_FADE);
    }
    Fnt_Set(&g_game.fonts[0]);
    ButtonMarks_Draw();
}

/* Draws a picture where it is, shown or not. Nobody calls it. */
void Picture_DrawNow(int index) {
    Prim_AddSprite(&g_pictures[index].quad);
}

/* Draws a text where it is, shown or not. Nobody calls it. */
void Text_DrawNow(int index) {
    sText *text = &g_texts[index];
    sPictureLayout *layout = &text->layout;

    Fnt_SetPos(layout->left, layout->top);
    Text_SetScale(text);
    Fnt_DrawWideLine(text->string);
}

/* Sets the part of the screen that is used, and places everything again. Nobody calls it. */
void Screen_SetArea(u8 flags, f32 width, f32 height, f32 left, f32 right, f32 top, f32 bottom) {
    u32 i;

    g_screenArea.flags = flags;
    g_screenArea.width = width;
    g_screenArea.height = height;
    g_screenArea.left = left;
    g_screenArea.right = right;
    g_screenArea.top = top;
    g_screenArea.bottom = bottom;
    if (flags & AREA_REDUCED) {
        g_screenArea.scaleX = (width - left - right) / (PRIM_SCREEN_WIDTH - 2 * SCREEN_MARGIN);
        g_screenArea.scaleY = (height - top - bottom) / (PRIM_SCREEN_HEIGHT - 2 * SCREEN_MARGIN);
    } else {
        g_screenArea.scaleX = 1.0f;
        g_screenArea.scaleY = 1.0f;
    }
    for (i = 0; i < NUM_PICTURES; i++) {
        Picture_PlaceByIndex(i);
    }
    for (i = 0; i < NUM_TEXTS; i++) {
        Text_PlaceByIndex(i);
    }
}

void Picture_Load(int index) {
    Picture_SetFile(index, g_pictureDefs[index].file);
}

void Picture_FlipX(int index) {
    g_pictures[index].layout.flags |= LAYOUT_FLIPPED_X;
    Picture_PlaceByIndex(index);
}

void Picture_FlipY(int index) {
    g_pictures[index].layout.flags |= LAYOUT_FLIPPED_Y;
    Picture_PlaceByIndex(index);
}

void Picture_MoveTo(int index, u16 x, u16 y) {
    g_pictures[index].layout.x = x;
    g_pictures[index].layout.y = y;
    Picture_PlaceByIndex(index);
}

void Picture_SetAngle(int index, u16 angle) {
    g_pictures[index].layout.flags |= LAYOUT_TURNED;
    g_pictures[index].layout.angle = angle;
    Picture_PlaceByIndex(index);
}

/* Turns the corners of a picture around its middle. */
void Picture_Turn(sPicture *picture) {
    sPictureLayout *layout = &picture->layout;
    sPrimQuad *quad = &picture->quad;
    sVec2 middle;
    f32 sine;
    f32 cosine;
    u16 angle = layout->angle;

    if (angle == 0) {
        return;
    }
    middle.x = layout->left + layout->drawnWidth * 0.5f;
    middle.y = layout->top + layout->drawnHeight * 0.5f;
    cosine = Angle_Cos(angle);
    sine = Angle_Sin(angle);
    Corner_Turn(&quad->vertices[0].pos, &middle, sine, cosine);
    Corner_Turn(&quad->vertices[1].pos, &middle, sine, cosine);
    Corner_Turn(&quad->vertices[2].pos, &middle, sine, cosine);
    Corner_Turn(&quad->vertices[3].pos, &middle, sine, cosine);
}

/* Gives a file to a picture, and its first place. NULL if the name is empty. */
sPicture *Picture_SetFile(int index, char *file) {
    sPicture *picture = &g_pictures[index];
    sPictureLayout *layout = &picture->layout;
    void *phys;

    layout->x = g_pictureDefs[index].x;
    layout->y = g_pictureDefs[index].y;
    layout->flags = g_pictureDefs[index].flags;
    layout->scaleX = 1.0f;
    layout->scaleY = 1.0f;
    if (file == NULL || strlen(file) == 0) {
        Picture_PlaceByIndex(index);
        return NULL;
    }
    picture->quad = gPrimBufSpriteIdentity;
    picture->quad.texture = Res_Load(file, NULL, 0, &phys, file);
    Rdr_TexConstruct(picture->quad.texture, phys);
    picture->quad.gsState = GS_STATE_BLEND_NO_DEPTH;
    picture->quad.vertices[0].pos.z = 0.01f;
    picture->quad.vertices[1].pos.z = 0.01f;
    picture->quad.vertices[2].pos.z = 0.01f;
    picture->quad.vertices[3].pos.z = 0.01f;
    picture->color = Color_FromBytes(255, 255, 255, 255);
    Quad_SetColor(&picture->quad, picture->color);
    if (picture->quad.texture->flags & TEXTURE_FLAG_ANIMATED) {
        sRdrTexture *frame = ((sTexAnim *)picture->quad.texture)->frames[0].texture;

        layout->fullWidth = frame->width;
        layout->fullHeight = frame->height;
    } else {
        layout->fullWidth = picture->quad.texture->width;
        layout->fullHeight = picture->quad.texture->height;
    }
    layout->startX = layout->x;
    layout->startY = layout->y;
    Picture_PlaceByIndex(index);
    return picture;
}

/* Gives a text its string, and its first place. */
sText *Text_SetUp(int index) {
    sText *text = &g_texts[index];
    sPictureLayout *layout;
    u16 size = g_pictureTextDefs[index].size;
    u16 *string = Text_GetString(index);

    if (string != NULL) {
        u16 length = 0;
        u16 *end = string;

        while (!Text_IsEnd(end)) {
            length++;
            end++;
        }
        if (length > size) {
            size = length;
        }
        text->string = g_nextText;
        g_nextText += size + 1;
        Text_Copy(text->string, string);
    }
    layout = &text->layout;
    layout->x = g_pictureTextDefs[index].x;
    layout->y = g_pictureTextDefs[index].y;
    layout->flags = g_pictureTextDefs[index].flags;
    layout->scaleX = 1.0f;
    layout->scaleY = 1.0f;
    Text_SetScale(text);
    layout->fullWidth = Fnt_GetWideLineWidth(text->string);
    layout->fullHeight = Fnt_GetLineHeight();
    layout->startX = layout->x;
    layout->startY = layout->y;
    text->color = Color_FromBytes(255, 255, 255, 255);
    text->drawnColor = text->color;
    text->font = &g_game.fonts[0];
    Text_PlaceByIndex(index);
    return text;
}

/* Works out where something is, from the edges of the screen. */
void Layout_Place(sPictureLayout *layout) {
    u32 flags = layout->flags;

    layout->left = layout->x * g_screenArea.scaleX;
    layout->top = layout->y * g_screenArea.scaleY;
    layout->drawnWidth = layout->width * g_screenArea.scaleX;
    layout->drawnHeight = layout->height * g_screenArea.scaleY;
    if (flags & LAYOUT_CENTERED_X) {
        layout->left -= layout->drawnWidth * 0.5f;
    }
    if (flags & LAYOUT_CENTERED_Y) {
        layout->top -= layout->drawnHeight * 0.5f;
    }
    if (flags & LAYOUT_LEFT) {
        layout->left = g_screenArea.left + layout->left;
    } else if (flags & LAYOUT_RIGHT) {
        layout->left = g_screenArea.width - g_screenArea.right - layout->left - layout->drawnWidth;
    } else if (flags & LAYOUT_MIDDLE_X) {
        layout->left = g_screenArea.width * 0.5f + layout->left - layout->drawnWidth * 0.5f;
    }
    if (flags & LAYOUT_TOP) {
        layout->top = g_screenArea.top + layout->top;
    } else if (flags & LAYOUT_BOTTOM) {
        layout->top = g_screenArea.height - g_screenArea.bottom - layout->top - layout->drawnHeight;
    } else if (flags & LAYOUT_MIDDLE_Y) {
        // BUG: it writes `left` with what belongs in `top`, and takes off half of `top`, not of `drawnHeight`
        layout->left = g_screenArea.height * 0.5f + layout->top - layout->top * 0.5f;
    }
}

/* Sets the x and the y of the four corners, clockwise from the top left. The rest of the vertices stays. */
void Quad_SetCorners(sPrimQuad *quad, f32 left, f32 top, f32 width, f32 height) {
    quad->vertices[0].pos.x = left;
    quad->vertices[0].pos.y = top;
    quad->vertices[1].pos.x = width + left;
    quad->vertices[1].pos.y = top;
    quad->vertices[2].pos.x = width + left;
    quad->vertices[2].pos.y = height + top;
    quad->vertices[3].pos.x = left;
    quad->vertices[3].pos.y = height + top;
}

/* Works out the corners of a picture and of its texture: half a texel inside, or the edges would show. */
void Picture_Place(sPicture *picture) {
    sPictureLayout *layout = &picture->layout;
    sPrimQuad *quad;
    f32 halfTexelX = 0.004f;
    f32 halfTexelY = 0.004f;
    f32 repeatX;
    f32 repeatY;

    if (picture->quad.texture != NULL) {
        halfTexelX = 1.0f / (layout->fullWidth * 2.0f);
        halfTexelY = 1.0f / (layout->fullHeight * 2.0f);
        layout->width = layout->scaleX * layout->fullWidth;
        layout->height = layout->scaleY * layout->fullHeight;
    }
    Layout_Place(layout);
    quad = &picture->quad;
    Quad_SetCorners(quad, layout->left, layout->top, layout->drawnWidth, layout->drawnHeight);
    repeatX = (picture->layout.flags & LAYOUT_REPEATED_X) ? layout->scaleX : 1.0f;
    repeatY = (picture->layout.flags & LAYOUT_REPEATED_Y) ? layout->scaleY : 1.0f;
    if (picture->layout.flags & LAYOUT_FLIPPED_X) {
        quad->vertices[0].u = repeatX - halfTexelX;
        quad->vertices[1].u = halfTexelX;
        quad->vertices[2].u = halfTexelX;
        quad->vertices[3].u = repeatX - halfTexelX;
    } else {
        quad->vertices[0].u = halfTexelX;
        quad->vertices[1].u = repeatX - halfTexelX;
        quad->vertices[2].u = repeatX - halfTexelX;
        quad->vertices[3].u = halfTexelX;
    }
    if (layout->flags & LAYOUT_FLIPPED_Y) {
        quad->vertices[0].v = repeatY - halfTexelY;
        quad->vertices[1].v = repeatY - halfTexelY;
        quad->vertices[2].v = halfTexelY;
        quad->vertices[3].v = halfTexelY;
    } else {
        quad->vertices[0].v = halfTexelY;
        quad->vertices[1].v = halfTexelY;
        quad->vertices[2].v = repeatY - halfTexelY;
        quad->vertices[3].v = repeatY - halfTexelY;
    }
    if (layout->flags & LAYOUT_TURNED) {
        Picture_Turn(picture);
    }
}

/* Works out the size of a text, and its place. */
void Text_Place(sText *text) {
    sPictureLayout *layout = &text->layout;
    sRdrFnt *font = Fnt_Get();

    Fnt_Set(text->font);
    Text_SetScale(text);
    layout->width = Fnt_GetWideLineWidth(text->string);
    layout->height = Fnt_GetLineHeight();
    Layout_Place(layout);
    Fnt_Set(font);
}

void Picture_PlaceByIndex(int index) {
    Picture_Place(&g_pictures[index]);
}

void Text_PlaceByIndex(int index) {
    Text_Place(&g_texts[index]);
}

/* Is this the end of a string: a 0, or two '$'? It is TRUE at the last character before a 0 too. */
int Text_IsEnd(const u16 *string) {
    if (string[0] == 0 || string[1] == 0) {
        return TRUE;
    }
    if (string[0] == '$' && string[1] == '$') {
        return TRUE;
    }
    return FALSE;
}

/* Copies a string of bytes into one of 16 bits, with its 0. */
void Text_Widen(u16 *to, const u8 *from) {
    while (*from) {
        *to++ = *from++;
    }
    *to = 0;
}

/* Copies a string of 16 bits into one of bytes, with its 0. The high byte of each character is lost, and two
 * '$' do not end the string here. */
void Text_Narrow(const u16 *from, u8 *to) {
    while (*from) {
        *to++ = *from++;
    }
    *to = 0;
}

/* Copies a string that ends in a 0 or in two '$', and ends the copy with a 0. */
void Text_Copy(u16 *to, const u16 *from) {
    // BUG: Text_IsEnd() is already TRUE at the last character before a 0, so the copy loses it.
    while (!Text_IsEnd(from)) {
        *to++ = *from++;
    }
    *to = 0;
}

/* Copies a text, and returns the index of its last character. */
int Text_CopyAndCount(u16 *to, const u16 *from) {
    int last = -1;

    // BUG: Text_IsEnd() is already TRUE at the last character before a 0, so the copy loses it.
    while (!Text_IsEnd(from)) {
        *to++ = *from++;
        last++;
    }
    *to = 0;
    return last;
}

u16 *Text_GetUnlockString(int id) {
    return Text_Find(id, g_language.unlockTexts);
}

u16 *Text_GetString(int id) {
    return Text_Find(id, g_language.gameTexts);
}

/* Finds the text with a number in a file of texts, or NULL. In each line there are the number, one character
 * below FIRST_CHARACTER, and the text. */
u16 *Text_Find(int id, u16 *file) {
    char digits[20];
    u16 wideDigits[20];
    u32 i;
    int isFound;

    memset(digits, 0, sizeof(digits));
    sprintf(digits, "%d", id);
    for (i = 0; i < strlen(digits); i++) {
        wideDigits[i] = (u8)digits[i];
    }
    file++;                                 // the mark of the order of the bytes
    do {
        isFound = TRUE;
        for (i = 0; i < strlen(digits); i++) {
            if (file[i] != wideDigits[i]) {
                isFound = FALSE;
            }
        }
        if (isFound && file[strlen(digits)] >= FIRST_CHARACTER) {
            isFound = FALSE;
        }
        if (!isFound) {
            while (*file >= FIRST_CHARACTER) {
                file++;
            }
            file++;
        }
    } while (*file && !isFound);
    if (!isFound) {
        return NULL;
    }
    while (*file >= FIRST_CHARACTER) {
        file++;
    }
    return file + 1;
}

/* The flag of a word of "pos.txt". */
int Layout_GetFlag(const char *word) {
    if (strcmp(word, "TOP") == 0) {
        return LAYOUT_TOP;
    } else if (strcmp(word, "BOTTOM") == 0) {
        return LAYOUT_BOTTOM;
    } else if (strcmp(word, "LEFT") == 0) {
        return LAYOUT_LEFT;
    } else if (strcmp(word, "RIGHT") == 0) {
        return LAYOUT_RIGHT;
    } else if (strcmp(word, "MIDX") == 0) {
        return LAYOUT_MIDDLE_X;
    } else if (strcmp(word, "MIDY") == 0) {
        return LAYOUT_MIDDLE_Y;
    } else {
        return 0;
    }
}

/* Reads a place from the text of "pos.txt": "7\t16.0, 20.0, LEFT TOP". Nobody calls it. */
void Layout_Read(int id, const u8 *text, sPictureLayout *layout) {
    const u8 *search = text;
    char horizontal[10];
    char vertical[10];
    int number;
    f32 x;
    f32 y;
    int isFound = FALSE;
    int count;

    do {
        count = sscanf(search, "%d\t%f, %f, %s %s", &number, &x, &y, horizontal, vertical);
        if (number == id && count == 5) {
            layout->x = x;
            layout->y = y;
            layout->flags = Layout_GetFlag(horizontal);
            layout->flags |= Layout_GetFlag(vertical);
            isFound = TRUE;
        }
        while (*search && *search != '\n') {
            search++;
        }
        if (*search) {
            search++;
        } else {
            break;
        }
    } while (!isFound);
    if (!isFound) {
        printf("pos.txt id %d missing\n", id);
    }
}

/* Runs the moves of a picture or a text, and ends those that are over. */
void Moves_Update(int index, sPictureMove *moves) {
    u32 i;

    for (i = 0; i < PICTURE_MOVES; i++) {
        if (moves[i].function != NULL) {
            if (!moves[i].function(index, i, g_game.systemTime)) {
                moves[i].function = NULL;
            }
        }
    }
}

/* The move that has this function, or -1. */
int Moves_Find(sPictureMove *moves, fnPictureMove *function) {
    int i;

    for (i = 0; i < PICTURE_MOVES; i++) {
        if (moves[i].function == function) {
            return i;
        }
    }
    return -1;
}

/* A place for a new move, from `first` on. */
u8 Moves_FindFree(sPictureMove *moves, u8 first) {
    // BUG: if all PICTURE_MOVES places are taken, this never ends.
    while (moves[first].function != NULL) {
        first = (first + 1) & (PICTURE_MOVES - 1);
    }
    return first;
}

/* Starts a move, or starts it again. Returns its index. */
u8 Moves_Start(sPictureMove *moves, fnPictureMove *function, u32 length, u8 move) {
    int found = Moves_Find(moves, function);

    if (found < 0) {
        move = Moves_FindFree(moves, move);
    } else {
        move = found;
    }
    moves[move].function = function;
    moves[move].startTime = g_game.systemTime;
    moves[move].length = length;
    return move;
}

/* Starts a move of a picture, by its kind (MOVE_...). NULL, and it does not start, if the picture is not
 * shown. */
sPictureMove *Picture_StartMove(int index, int kind, u32 length) {
    return Picture_StartFunction(index, g_pictureMoves[kind], length);
}

/* Starts a move of a text, by its kind (MOVE_...). NULL, and it does not start, if the text is not shown. */
sPictureMove *Text_StartMove(int index, int kind, u32 length) {
    return Text_StartFunction(index, g_pictureTextMoves[kind], length);
}

/* Starts a move of a picture, or starts it again if this function runs already. NULL, and it does not start,
 * if the picture is not shown. The caller sets the `data` of what it returns: here it keeps an old value.
 * While four other moves run there is no place for it, and it hangs in Moves_FindFree. */
sPictureMove *Picture_StartFunction(int index, fnPictureMove *function, u32 length) {
    sPicture *picture = &g_pictures[index];

    if (!picture->isShown) {
        return NULL;
    }
    picture->move = Moves_Start(picture->moves, function, length, picture->move);
    return &picture->moves[picture->move];
}

/* Starts a move of a text, or starts it again if this function runs already. NULL, and it does not start, if
 * the text is not shown. The caller sets the `data` of what it returns: here it keeps an old value. While
 * four other moves run there is no place for it, and it hangs in Moves_FindFree. */
sPictureMove *Text_StartFunction(int index, fnPictureMove *function, u32 length) {
    sText *text = &g_texts[index];

    if (!text->isShown) {
        return NULL;
    }
    text->move = Moves_Start(text->moves, function, length, text->move);
    return &text->moves[text->move];
}

/* Hides a picture at once and drops its moves. Its place, its scale and its color stay as the moves left
 * them. */
void Picture_Hide(int index) {
    sPicture *picture = &g_pictures[index];
    u32 i;

    picture->isShown = FALSE;
    for (i = 0; i < PICTURE_MOVES; i++) {
        picture->moves[i].function = NULL;
    }
}

/* Hides a text at once and drops its moves. Its place, its scale and its color stay as the moves left
 * them. */
void Text_Hide(int index) {
    sText *text = &g_texts[index];
    u32 i;

    text->isShown = FALSE;
    for (i = 0; i < PICTURE_MOVES; i++) {
        text->moves[i].function = NULL;
    }
}

/* In the place of the moves that texts do not have: it ends at once. */
u8 Text_NoMove(int index, u32 move, u32 time) {
    return FALSE;
}

/* From here on, the moves. Moves_Update() calls them once per frame, while the picture or the text is shown.
 * They return FALSE at the end; those of MOVE_BLINK and MOVE_PULSE have none. */

/* MOVE_GROW of a picture: over the length, both scales go from 0 to 1, whatever they were before. */
u8 Picture_Grow(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    int isMoving;
    f32 scale;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        scale = part;
        isMoving = TRUE;
    } else {
        isMoving = FALSE;
        scale = 1.0f;
    }
    layout->scaleX = layout->scaleY = scale;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_GROW of a text: over the length, both scales go from 0 to 1, whatever they were before. */
u8 Text_Grow(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &text->layout;
    int isMoving;
    f32 scale;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        scale = part;
        isMoving = TRUE;
    } else {
        isMoving = FALSE;
        scale = 1.0f;
    }
    layout->scaleX = layout->scaleY = scale;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* Over the length, both scales of a picture go from 1 to 0. It is not hidden at the end. Nobody uses it. */
u8 Picture_Shrink(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    int isMoving;
    f32 scale;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        scale = 1.0f - part;
        isMoving = TRUE;
    } else {
        isMoving = FALSE;
        scale = 0.0f;
    }
    layout->scaleX = layout->scaleY = scale;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* Over the length, both scales of a text go from 1 to 0. It is not hidden at the end. Nobody uses it. */
u8 Text_Shrink(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &text->layout;
    int isMoving;
    f32 scale;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        scale = 1.0f - part;
        isMoving = TRUE;
    } else {
        isMoving = FALSE;
        scale = 0.0f;
    }
    layout->scaleX = layout->scaleY = scale;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_IN of a picture: over the length, its alpha goes from 0 to that of sPicture.color. */
u8 Picture_FadeIn(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = picture->color;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        alpha = fullAlpha * part;
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    Quad_SetColor(&picture->quad, color);
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_IN of a text: over the length, its alpha goes from 0 to that of sText.color. */
u8 Text_FadeIn(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = text->color;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        alpha = fullAlpha * part;
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    text->drawnColor = color;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_OUT of a picture: over the length, its alpha goes from that of sPicture.color to 0. Then the
 * picture is hidden, and its quad has the whole color again. */
u8 Picture_FadeOut(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = picture->color;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        alpha = fullAlpha * (1.0f - part);
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
        picture->isShown = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    Quad_SetColor(&picture->quad, color);
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_OUT of a text: over the length, its alpha goes from that of sText.color to 0. Then the text is
 * hidden, and has the whole color again. */
u8 Text_FadeOut(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = text->color;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        alpha = fullAlpha * (1.0f - part);
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
        text->isShown = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    text->drawnColor = color;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_OUT_LATE of a picture: it waits for `data` milliseconds, and fades out in the rest of the length.
 * If the length is not longer than `data`, it goes at once after them, without a fade. While it waits it
 * writes the whole alpha, over a MOVE_FADE_IN that runs before it in the list. At the end the picture is
 * hidden, and its quad has the whole color again. */
u8 Picture_FadeOutLate(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 delay = current->data;
    u32 color = picture->color;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;

    if (elapsed < delay) {
        alpha = fullAlpha;
        isMoving = TRUE;
    } else if (elapsed < length) {
        f32 part = (f32)(elapsed - delay) / (length - delay);

        alpha = fullAlpha * (1.0f - part);
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
        picture->isShown = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    Quad_SetColor(&picture->quad, color);
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_OUT_LATE of a text: it waits for `data` milliseconds, and fades out in the rest of the length. If
 * the length is not longer than `data`, it goes at once after them, without a fade. While it waits it writes
 * the whole alpha, over a MOVE_FADE_IN that runs before it in the list. At the end the text is hidden, and
 * has the whole color again. */
u8 Text_FadeOutLate(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 delay = current->data;
    u32 color = text->color;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;

    if (elapsed < delay) {
        alpha = fullAlpha;
        isMoving = TRUE;
    } else if (elapsed < length) {
        f32 part = (f32)(elapsed - delay) / (length - delay);

        alpha = fullAlpha * (1.0f - part);
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
        text->isShown = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    text->drawnColor = color;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_IN_OUT of a picture: it fades in, stays for `data` milliseconds, and fades out, all within the
 * length. Then the picture is hidden, and its quad has the whole color again. */
u8 Picture_FadeInOut(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 stay = current->data;
    u32 color = picture->color;
    u32 fade = (length - stay) / 2;
    u32 stayEnd = fade + stay;
    u32 end = stayEnd + fade;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;
    f32 part;

    if (elapsed < fade) {
        part = (f32)elapsed / fade;
        alpha = fullAlpha * part;
        isMoving = TRUE;
    } else if (elapsed < stayEnd) {
        alpha = fullAlpha;
        isMoving = TRUE;
    } else if (elapsed < end) {
        part = (f32)(elapsed - stayEnd) / fade;
        alpha = fullAlpha - (int)(fullAlpha * part);
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
        picture->isShown = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    Quad_SetColor(&picture->quad, color);
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_FADE_IN_OUT of a text: it fades in, stays for `data` milliseconds, and fades out, all within the
 * length. Then the text is hidden, and has the whole color again. */
u8 Text_FadeInOut(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 stay = current->data;
    u32 color = text->color;
    u32 fade = (length - stay) / 2;
    u32 stayEnd = fade + stay;
    u32 end = stayEnd + fade;
    u32 fullAlpha = color >> 24;
    u8 alpha;
    int isMoving;
    f32 part;

    if (elapsed < fade) {
        part = (f32)elapsed / fade;
        alpha = fullAlpha * part;
        isMoving = TRUE;
    } else if (elapsed < stayEnd) {
        alpha = fullAlpha;
        isMoving = TRUE;
    } else if (elapsed < end) {
        part = (f32)(elapsed - stayEnd) / fade;
        alpha = fullAlpha - (int)(fullAlpha * part);
        isMoving = TRUE;
    } else {
        alpha = fullAlpha;
        isMoving = FALSE;
        text->isShown = FALSE;
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    text->drawnColor = color;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_BLINK of a picture: the length is a period. It has its color in the first half, and an alpha of 0 in
 * the second. It does not end by itself. */
u8 Picture_Blink(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = picture->color;
    u32 alpha;

    elapsed %= length;
    alpha = elapsed < length / 2 ? color >> 24 : 0;
    color &= 0x00ffffff;
    color |= alpha << 24;
    Quad_SetColor(&picture->quad, color);
    Picture_PlaceByIndex(index);
    return TRUE;
}

/* MOVE_BLINK of a text: the length is a period. It has its color in the first half, and an alpha of 0 in the
 * second. It does not end by itself. */
u8 Text_Blink(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = text->color;
    u32 alpha;

    elapsed %= length;
    alpha = elapsed < length / 2 ? color >> 24 : 0;
    color &= 0x00ffffff;
    color |= alpha << 24;
    text->drawnColor = color;
    Text_PlaceByIndex(index);
    return TRUE;
}

/* MOVE_PULSE of a picture: the length is a period, in which its alpha goes from 0 to that of sPicture.color,
 * and back. It does not end by itself. */
u8 Picture_Pulse(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = picture->color;
    u32 half = length / 2;
    u32 fullAlpha = color >> 24;
    f32 part;
    u8 alpha;

    elapsed %= length;
    part = (f32)elapsed / half;
    if (elapsed < half) {
        alpha = fullAlpha * part;
    } else {
        alpha = fullAlpha - (int)(fullAlpha * (part - 1.0f));
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    Quad_SetColor(&picture->quad, color);
    Picture_PlaceByIndex(index);
    return TRUE;
}

/* MOVE_PULSE of a text: the length is a period, in which its alpha goes from 0 to that of sText.color, and
 * back. It does not end by itself. */
u8 Text_Pulse(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    u32 color = text->color;
    u32 half = length / 2;
    u32 fullAlpha = color >> 24;
    f32 part;
    u8 alpha;

    elapsed %= length;
    part = (f32)elapsed / half;
    if (elapsed < half) {
        alpha = fullAlpha * part;
    } else {
        alpha = fullAlpha - (int)(fullAlpha * (part - 1.0f));
    }
    color &= 0x00ffffff;
    color |= alpha << 24;
    text->drawnColor = color;
    Text_PlaceByIndex(index);
    return TRUE;
}

/* MOVE_DROP_IN: over the length, y goes from DROP_HEIGHT less than startY to startY. That is down, unless its
 * place is from the bottom. */
u8 Picture_DropIn(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        distance = part * DROP_HEIGHT;
        isMoving = TRUE;
    } else {
        isMoving = FALSE;
        distance = DROP_HEIGHT;
    }
    layout->y = layout->startY - DROP_HEIGHT + distance;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_RISE_OUT: over the length, y goes from startY to DROP_HEIGHT less. That is up, unless its place is
 * from the bottom. Then the picture is hidden, and y stays there. */
u8 Picture_RiseOut(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        distance = part * DROP_HEIGHT;
        isMoving = TRUE;
    } else {
        picture->isShown = FALSE;
        distance = DROP_HEIGHT;
        isMoving = FALSE;
    }
    layout->y = layout->startY - distance;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_SLIDE_IN: over the length, x goes from `data` pixels less than startX to startX. That is to the right,
 * unless its place is from the right. */
u8 Picture_SlideIn(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    int elapsed = time - current->startTime;
    u32 distance = current->data;
    sPictureLayout *layout = &picture->layout;
    int isMoving;
    f32 slid;

    if (elapsed < (int)length) {
        f32 part;

        if (elapsed > 0.0f) {
            part = (f32)elapsed / length;
            slid = part * distance;
        } else {
            slid = 0.0f;
        }
        isMoving = TRUE;
    } else {
        isMoving = FALSE;
        slid = distance;
    }
    layout->x = layout->startX - distance + slid;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_SLIDE_OUT: over the length, x goes from startX to SLIDE_WIDTH less. That is to the left, unless its
 * place is from the right. Then the picture is hidden, and x stays there. */
u8 Picture_SlideOut(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        f32 part = (f32)elapsed / length;

        distance = part * SLIDE_WIDTH;
        isMoving = TRUE;
    } else {
        picture->isShown = FALSE;
        distance = SLIDE_WIDTH;
        isMoving = FALSE;
    }
    layout->x = layout->startX - distance;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_SLIDE_IN_OUT of a picture: x comes from `data` pixels less than startX in the first fifth of the
 * length, and goes back there in the last. Then the picture is hidden, and x stays there. */
u8 Picture_SlideInOut(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    u32 fifth = length / 5;
    f32 width = current->data;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        if (elapsed < fifth) {
            distance = width - (f32)elapsed / fifth * width;
        } else if (elapsed > fifth * 4) {
            distance = (f32)(elapsed - fifth * 4) / fifth * width;
        } else {
            distance = 0.0f;
        }
        isMoving = TRUE;
    } else {
        distance = width;
        isMoving = FALSE;
        g_pictures[index].isShown = FALSE;
    }
    layout->x = layout->startX - distance;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_SLIDE_IN_OUT of a text: x comes from `data` pixels less than startX in the first fifth of the length,
 * and goes back there in the last. Then the text is hidden, and x stays there. */
u8 Text_SlideInOut(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &text->layout;
    u32 fifth = length / 5;
    f32 width = current->data;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        if (elapsed < fifth) {
            distance = width - (f32)elapsed / fifth * width;
        } else if (elapsed > fifth * 4) {
            distance = (f32)(elapsed - fifth * 4) / fifth * width;
        } else {
            distance = 0.0f;
        }
        isMoving = TRUE;
    } else {
        distance = width;
        isMoving = FALSE;
        g_texts[index].isShown = FALSE;
    }
    layout->x = layout->startX - distance;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_SLIDE_BOTH of a picture: x comes from `data` pixels more than startX in the first fifth of the length,
 * and goes back there in the last. Then the picture is hidden, with x at startX. */
u8 Picture_SlideBoth(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &picture->layout;
    u32 fifth = length / 5;
    f32 width = current->data;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        if (elapsed < fifth) {
            distance = (f32)elapsed / fifth * width;
        } else if (elapsed > fifth * 4) {
            distance = width - (f32)(elapsed - fifth * 4) / fifth * width;
        } else {
            distance = width;
        }
        isMoving = TRUE;
    } else {
        distance = width;
        isMoving = FALSE;
        g_pictures[index].isShown = FALSE;
    }
    distance = width - distance;
    layout->x = layout->startX + distance;
    Picture_PlaceByIndex(index);
    return isMoving;
}

/* MOVE_SLIDE_BOTH of a text: x comes from `data` pixels more than startX in the first fifth of the length,
 * and goes back there in the last. Then the text is hidden, with x at startX. */
u8 Text_SlideBoth(int index, u32 move, u32 time) {
    sText *text = &g_texts[index];
    sPictureMove *current = &text->moves[move];
    u32 length = current->length;
    u32 elapsed = time - current->startTime;
    sPictureLayout *layout = &text->layout;
    u32 fifth = length / 5;
    f32 width = current->data;
    int isMoving;
    f32 distance;

    if (elapsed < length) {
        if (elapsed < fifth) {
            distance = (f32)elapsed / fifth * width;
        } else if (elapsed > fifth * 4) {
            distance = width - (f32)(elapsed - fifth * 4) / fifth * width;
        } else {
            distance = width;
        }
        isMoving = TRUE;
    } else {
        distance = width;
        isMoving = FALSE;
        g_texts[index].isShown = FALSE;
    }
    distance = width - distance;
    layout->x = layout->startX + distance;
    Text_PlaceByIndex(index);
    return isMoving;
}

/* A spring pulls it to a point. It ends when it is there, and still. */
u8 Picture_Spring(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    sSpring *spring = (sSpring *)current->data;
    sPictureLayout *layout = &picture->layout;
    f32 mass = 20.0f;
    f32 damping = 8.0f;
    f32 seconds;
    sVec2 pull;
    sVec2 velocity;
    sVec2 step;
    sVec2 rest;
    f32 divisor;
    f32 speed;
    f32 distance;

    if (time == spring->time) {
        layout->x = spring->position.x;
        layout->y = spring->position.y;
        Picture_PlaceByIndex(index);
        return TRUE;
    }
    seconds = (time - spring->time) * 0.001f;
    Vec2_Subtract(&pull, &spring->target, &spring->position);
    Vec2_ScaleBy(&pull, 1.0f / seconds);
    Vec2_Scale(&velocity, &spring->velocity, mass);
    Vec2_Offset(&velocity, &pull);
    divisor = mass + 1.0f + damping;
    Vec2_Scale(&spring->velocity, &velocity, 1.0f / divisor);
    Vec2_Scale(&step, &spring->velocity, seconds);
    Vec2_Offset(&spring->position, &step);
    layout->x = spring->position.x;
    layout->y = spring->position.y;
    Picture_PlaceByIndex(index);
    speed = Vec2_GetLength(&spring->velocity);
    Vec2_Subtract(&rest, &spring->position, &spring->target);
    distance = Vec2_GetLength(&rest);
    if (speed < 0.01f && distance < 0.01f) {
        return FALSE;
    } else {
        return TRUE;
    }
}

/* MOVE_SPIN: turns a picture once every `data` milliseconds, for the length. The last angle stays. */
u8 Picture_Spin(int index, u32 move, u32 time) {
    sPicture *picture = &g_pictures[index];
    sPictureMove *current = &picture->moves[move];
    u32 length = current->length;
    int elapsed = time - current->startTime;
    u32 period = current->data;
    f32 turns;
    u16 angle;

    if (elapsed < (int)length) {
        turns = (f32)(elapsed % period) / period;
        angle = turns * 65536.0f;
        Picture_SetAngle(index, angle);
        return TRUE;
    } else {
        return FALSE;
    }
}

/* Hides a text, and the pictures of the box if it has one. It does not drop its moves: they go on if the text
 * is shown again. */
void Text_HideWithBox(int index) {
    g_texts[index].isShown = FALSE;
    if (g_pictureTextDefs[index].flags & LAYOUT_HAS_BOX) {
        VB_Hud_ClearTextBox();
    }
}

/* Sets a quad up with the whole of a texture. */
void Quad_Set(sPrimQuad *quad, f32 left, f32 top, f32 z, f32 width, f32 height) {
    quad->vertices[0].pos.x = left;
    quad->vertices[0].pos.y = top;
    quad->vertices[0].pos.z = z;
    quad->vertices[0].u = 0.0f;
    quad->vertices[0].v = 0.0f;
    quad->vertices[1].pos.x = width + left;
    quad->vertices[1].pos.y = top;
    quad->vertices[1].pos.z = z;
    quad->vertices[1].u = 1.0f;
    quad->vertices[1].v = 0.0f;
    quad->vertices[2].pos.x = width + left;
    quad->vertices[2].pos.y = height + top;
    quad->vertices[2].pos.z = z;
    quad->vertices[2].u = 1.0f;
    quad->vertices[2].v = 1.0f;
    quad->vertices[3].pos.x = left;
    quad->vertices[3].pos.y = height + top;
    quad->vertices[3].pos.z = z;
    quad->vertices[3].u = 0.0f;
    quad->vertices[3].v = 1.0f;
}

void ButtonMarks_Clear(void) {
    g_numButtonMarks = 0;
}

/* Is a character the mark of a button? '&' is one here, but ButtonMarks_Add() has no picture for it. */
int ButtonMarks_IsMark(u8 c) {
    switch ((char)c) {
    case '$':
    case '%':
    case '&':
    case BUTTON_MARK_POUND:
        return TRUE;
    }
    return FALSE;
}

/* A text has the mark of a button here: ButtonMarks_Draw() draws its picture later. Nothing checks that there
 * is a place for it. */
void ButtonMarks_Add(u8 c, u16 x, u16 y) {
    sButtonMark *mark = &g_buttonMarks[g_numButtonMarks];

    switch ((char)c) {
    case '$':
        mark->picture = PICTURE_BUTTON_TRIANGLE;
        break;
    case '%':
        mark->picture = PICTURE_BUTTON_X;
        break;
    case BUTTON_MARK_POUND:
        mark->picture = PICTURE_BUTTON_SQUARE;
        break;
    default:
        return;
    }
    mark->x = x;
    mark->y = y;
    g_numButtonMarks++;
}

/* Draws the pictures of the buttons, over the marks. A text in a window is written twice, first its shadow,
 * and so are its marks: the first half is left out, which is right while only one text has any. */
void ButtonMarks_Draw(void) {
    u32 i;

    for (i = g_numButtonMarks / 2; i < g_numButtonMarks; i++) {
        sButtonMark *mark = &g_buttonMarks[i];
        sPrimQuad *quad = &g_pictures[mark->picture].quad;

        Quad_SetCorners(quad, mark->x - 1.0f, mark->y, quad->texture->width, quad->texture->height);
        Prim_AddSprite(quad);
    }
}
