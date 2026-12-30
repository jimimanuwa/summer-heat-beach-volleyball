// hud.h -- what is drawn over the game: pictures, buttons and text
//
// The names VB_Hud_... of this file are those of the prototype; the others are invented unless noted. An
// element is a group of pictures of the table at 0x2b3ac4 and of lines of "unicode_us.txt"; elements are
// named after the functions that show them, VB_Hud_SetDisplay_..., or after the files of their pictures.

#ifndef HUD_H
#define HUD_H

#include "common.h"
#include "vec.h"

enum {
    HUD_SCORE = 1,
    HUD_SETS = 2,
    HUD_NAMES = 3,
    HUD_SERVE_PLAYER = 4,
    HUD_SERVE_BAR = 5,
    HUD_ACCLAIM = 6,
    HUD_GAME_STATUS = 7,
    HUD_REPLAY = 8,
    HUD_CAMERA = 9,
    HUD_VENUE = 11,                             // "logo_holder_tr.tex", with the temperature
    HUD_STATS = 12,                             // "abby_stats_tr.tex"
    HUD_SKIP = 13,                              // "skip_tr.tex"
    HUD_PRESS_START_CONTINUE = 14,
    HUD_START_SIGN = 15,
    HUD_NEXT = 16,                              // "next_tr.tex"
    HUD_17 = 17,
    HUD_18 = 18,
    HUD_START_SKIP_ALL = 19,
    HUD_START_CONTINUE = 20,
    HUD_START_EXIT = 21,
    HUD_CROSS_NEXT = 22,
    HUD_CROSS_CONTINUE = 23,
    HUD_CROSS_SKIP = 24,
    HUD_PLAYER_STATS = 25,                      // "SERVES", "ATTACKS", "BLOCKS", "PICK UPS"
    HUD_TEAM_STATS = 26,                        // "FINAL SCORE", "WINNING STREAK"...
    HUD_MATCH_PLAYERS = 27,
    HUD_MATCH_RULES = 28,                       // sets and points to win
    HUD_MINI_SCORE = 29,
    HUD_HURRY_UP = 30,
    HUD_MESSAGE = 31,                           // what VB_Hud_SetMessage() chose
    HUD_SET_POINT = 32,                         // "setpoint_tr.tex"
    HUD_MATCH_POINT = 33,                       // "matchpoint_front_tr.tex"
    HUD_DEUCE = 34,                             // "deuce_front_tr.tex"
    HUD_BOWLS_ROUNDS = 35,                      // won by each player
    HUD_BOWLS_POINTS = 36,
    HUD_BOWLS_TIE = 37,
    HUD_BOWLS_TURN = 38,                        // "THROW JACK" or "5 BOWLS LEFT TO SERVE"
    HUD_BOWLS_CONTROLS = 39,                    // "AIM PITCH", "CAMERA", "CONFIRM", "MARK BOWLS"
    HUD_PLAYERS = 40,
    HUD_BOWLS_WINNER = 41,
    HUD_RESULT = 42,
    HUD_NERD_SCORE = 43,                        // of both players, with the time left
    HUD_NERD_MULTIPLIER_1 = 44,                 // "x%d"
    HUD_NERD_MULTIPLIER_2 = 45,
    HUD_TWO_NAMES = 46,
    HUD_READY = 47,                             // "ready_tr.tex"
    HUD_GO = 48,                                // "go_tr.tex"
    HUD_NERD_TIME_UP = 49,                      // "nerd_time_up_tr.tex"
    HUD_COUNT_DOWN = 50,
    HUD_CUP = 51,
    HUD_UNLOCKED = 52,                          // "unlocked_tr.tex"
    HUD_COUNTER = 53,                           // text 9; "counter_tr.tex" is on HUD_COUNT_DOWN
    HUD_HOUSE_BUTTONS = 54,
    HUD_HOUSE_CONTROLS = 55,
    HUD_DEMO_TEXT = 56,                         // the box of Hud_ShowDemoText()
    HUD_TUT_TEXT = 57,                          // the box of Hud_ShowText()
    HUD_CONTINUE = 58,                          // "X_but_tr.tex" and "CONTINUE"
    HUD_TUT_OK = 59,                            // "tut_ok_tr.tex"
    HUD_TUT_FAILED = 60,                        // "tut_failed_tr.tex"
    HUD_TUT_CONGRATULATIONS = 61,               // "tut_congratulations_tr.tex"
    HUD_DEMO = 62,                              // "DEMO"
    HUD_TUT_TRIANGLE = 63,                      // "tut_tri_button_tr.atx", and so on
    HUD_TUT_SQUARE = 64,
    HUD_TUT_CROSS = 65,
    HUD_TUT_UP = 66,
    HUD_TUT_DOWN = 67,
    HUD_TUT_LEFT = 68,
    HUD_TUT_RIGHT = 69,
    HUD_TUT_LINE = 70,
    HUD_DEMO_LOGO = 71,                         // while the game plays itself
    HUD_FADE = 72
};

// What HUD_MESSAGE says, named after the pictures
enum {
    MESSAGE_IN = 10,
    MESSAGE_OUT = 12,
    MESSAGE_TOUCHED = 14,
    MESSAGE_COURT_CHANGE = 16,
    MESSAGE_GAME_OVER = 18,
    MESSAGE_YOU_WIN = 20,
    MESSAGE_YOU_LOSE = 22,
    MESSAGE_NEW_CHALLENGER = 24,
    MESSAGE_FOUL = 26,
    MESSAGE_FOUR_TOUCHES = 27,
    MESSAGE_TWO_TOUCHES = 28,
    MESSAGE_UNDER_NET = 29,
    MESSAGE_A_WINS_POINT = 33,
    MESSAGE_B_WINS_POINT = 34,
    MESSAGE_A_WINS_SET = 36,
    MESSAGE_B_WINS_SET = 37,
    MESSAGE_A_WINS_MATCH = 40,
    MESSAGE_B_WINS_MATCH = 41
};

#define MESSAGE_NONE        (-1)

// What the game loads for. VB_Hud_LoadSprites() and Pictures_Load() take it
typedef enum {
    LOAD_FRONT_END,
    LOAD_MATCH,
    LOAD_ALWAYS,                                // pictures only: Pictures_Init() (invented name)
    LOAD_TUTORIAL,                              // Load_LoadTutorial()
    LOAD_NERD_SMASH,
    LOAD_LEVEL,                                 // Load_LoadLevelPictures()
    LOAD_LANGUAGE                               // pictures with words: Texts_SetLanguage() (invented name)
} eLoad;

// What HUD_REPLAY shows. In the prototype, VB_HUD_REPLAY_NORMAL and VB_HUD_REPLAY_SHUFFLE
enum {
    REPLAY_MODE_NORMAL,
    REPLAY_MODE_SHUFFLE                         // the player moves the replay: REPLAY_MANUAL
};

// What is played: lines of "unicode_us.txt", for Hud_SetVenueText() (invented names)
enum {
    TEXT_SUPER_SPIKE = 70,                      // sic: far from the others. See Hud_SetVenueText()
    TEXT_ARCADE = 723,
    TEXT_TOURNAMENT,
    TEXT_EXHIBITION,
    TEXT_NERD_SMASH,
    TEXT_ICE_COURT,
    TEXT_BEACH_BOWLS,
    TEXT_SERVING,
    TEXT_MOVEMENT,
    TEXT_PASSING,
    TEXT_SETTING,
    TEXT_ATTACKING,
    TEXT_BLOCKING
};

#define NUM_GAME_NAMES      12                  // from TEXT_ARCADE on
#define HUD_NUM_WORDS       3
#define NUM_UNLOCK_TEXTS    694

// What the tutorials say: lines of "unicode_us.txt", for Hud_ShowText() and Hud_ShowDemoText(). Only those
// that a function asks for. The names are the prototype's with the words apart
// (VB_STRING_TUT1_EASY_DEMO1_MOVE_IDX), like those of the states in gstate.h; it spells RECEIVE as RECIEVE.
// Only ..._REACH_SIDE_FAIL is ours. The lines of HARD are empty, but for those on movement: there the
// advanced tutorial shows them, and those of NORMAL are the empty ones.
//
// They name the moment, which is not always what the line is about: TEXT_TUT_SERVE_EASY_DEMO_1_MOVE says
// which serves there are, and the lines on the moves of TEXT_TUT_MOVE_EASY_... speak of the partner. The
// lessons send him to the back of the court in ..._EASY_MOVE_FORWARD, and to the net in ..._EASY_MOVE_BACK.
enum {
    TEXT_TUT_SERVE_EASY_INTRO = 72, TEXT_TUT_SERVE_EASY_DEMO_1_MOVE, TEXT_TUT_SERVE_EASY_DEMO_1_TARGET,
    TEXT_TUT_SERVE_EASY_DEMO_1_AFTER_TOUCH, TEXT_TUT_SERVE_EASY_DEMO_1_CONTACT,
    TEXT_TUT_SERVE_EASY_YOUR_TURN = 78, TEXT_TUT_SERVE_EASY_UNDERARM, TEXT_TUT_SERVE_EASY_UNDERARM_FAIL,
    TEXT_TUT_SERVE_EASY_OVERARM, TEXT_TUT_SERVE_EASY_OVERARM_FAIL, TEXT_TUT_SERVE_EASY_JUMP,
    TEXT_TUT_SERVE_EASY_JUMP_FAIL,
    TEXT_TUT_SERVE_NORMAL_INTRO = 87,
    TEXT_TUT_SERVE_NORMAL_UNDERARM = 92, TEXT_TUT_SERVE_NORMAL_UNDERARM_FAIL, TEXT_TUT_SERVE_NORMAL_OVERARM,
    TEXT_TUT_SERVE_NORMAL_OVERARM_FAIL, TEXT_TUT_SERVE_NORMAL_JUMP, TEXT_TUT_SERVE_NORMAL_JUMP_FAIL,
    TEXT_TUT_SERVE_HARD_INTRO = 100,
    TEXT_TUT_SERVE_HARD_UNDERARM = 110, TEXT_TUT_SERVE_HARD_UNDERARM_FAIL, TEXT_TUT_SERVE_HARD_OVERARM,
    TEXT_TUT_SERVE_HARD_OVERARM_FAIL, TEXT_TUT_SERVE_HARD_JUMP, TEXT_TUT_SERVE_HARD_JUMP_FAIL,

    TEXT_TUT_MOVE_EASY_INTRO = 119, TEXT_TUT_MOVE_EASY_DEMO_1_MOVE_LEFT,
    TEXT_TUT_MOVE_EASY_DEMO_1_MOVE_FORWARD, TEXT_TUT_MOVE_EASY_DEMO_1_MOVE_BACK, TEXT_TUT_MOVE_EASY_YOU_TRY,
    TEXT_TUT_MOVE_EASY_MOVE_RIGHT, TEXT_TUT_MOVE_EASY_MOVE_FORWARD, TEXT_TUT_MOVE_EASY_MOVE_BACK,
    TEXT_TUT_MOVE_NORMAL_MOVE_SERVE = 134,
    TEXT_TUT_MOVE_HARD_INTRO = 139,
    TEXT_TUT_MOVE_HARD_MOVE_MARKERS = 143,

    TEXT_TUT_PASS_EASY_INTRO = 147,
    TEXT_TUT_PASS_EASY_DEMO_1_START = 149, TEXT_TUT_PASS_EASY_DEMO_1_PASS, TEXT_TUT_PASS_EASY_DEMO_3_PASS,
    TEXT_TUT_PASS_EASY_DEMO_3_CONTACT, TEXT_TUT_PASS_EASY_YOUR_TURN, TEXT_TUT_PASS_EASY_PASS_1,
    TEXT_TUT_PASS_EASY_PASS_1_FAIL, TEXT_TUT_PASS_EASY_PASS_1_SUCCESS, TEXT_TUT_PASS_EASY_PASS_2_FAIL,
    TEXT_TUT_PASS_NORMAL_INTRO = 160,
    TEXT_TUT_PASS_NORMAL_PASS_1 = 167,
    TEXT_TUT_PASS_HARD_INTRO = 174,

    TEXT_TUT_SET_EASY_INTRO = 186, TEXT_TUT_SET_EASY_DEMO_1_INTRO, TEXT_TUT_SET_EASY_DEMO_1_TAP,
    TEXT_TUT_SET_EASY_DEMO_1_ARROW, TEXT_TUT_SET_EASY_DEMO_1_WAS_OK,
    TEXT_TUT_SET_EASY_YOUR_TURN = 192, TEXT_TUT_SET_EASY_TAP, TEXT_TUT_SET_EASY_TAP_FAIL,
    TEXT_TUT_SET_EASY_HOLD, TEXT_TUT_SET_EASY_HOLD_FAIL,
    TEXT_TUT_SET_NORMAL_INTRO = 199,
    TEXT_TUT_SET_NORMAL_DO_SET = 205, TEXT_TUT_SET_NORMAL_DO_SET_FAIL, TEXT_TUT_SET_NORMAL_RECEIVE_SET,
    TEXT_TUT_SET_NORMAL_RECEIVE_SET_FAIL,
    TEXT_TUT_SET_HARD_INTRO = 211,

    TEXT_TUT_ATTACK_EASY_INTRO = 219, TEXT_TUT_ATTACK_EASY_DEMO_1_INTRO, TEXT_TUT_ATTACK_EASY_DEMO_1_TARGET,
    TEXT_TUT_ATTACK_EASY_DEMO_1_POWER, TEXT_TUT_ATTACK_EASY_DEMO_1_AIM, TEXT_TUT_ATTACK_EASY_DEMO_RELEASE,
    TEXT_TUT_ATTACK_EASY_YOUR_TURN = 226, TEXT_TUT_ATTACK_EASY_ATTACK_1, TEXT_TUT_ATTACK_EASY_ATTACK_2,
    TEXT_TUT_ATTACK_EASY_ATTACK_3,
    TEXT_TUT_ATTACK_NORMAL_INTRO = 232,
    TEXT_TUT_ATTACK_NORMAL_ATTACK_SPLIT = 238, TEXT_TUT_ATTACK_NORMAL_ATTACK_SIDES,
    TEXT_TUT_ATTACK_NORMAL_ATTACK_FEINT,
    TEXT_TUT_ATTACK_HARD_INTRO = 243,

    TEXT_TUT_BLOCK_EASY_INTRO = 256, TEXT_TUT_BLOCK_EASY_DEMO_1_INTRO, TEXT_TUT_BLOCK_EASY_DEMO_1_SHALLOW,
    TEXT_TUT_BLOCK_EASY_DEMO_1_ARROW,
    TEXT_TUT_BLOCK_EASY_YOU_TRY = 264, TEXT_TUT_BLOCK_EASY_SHALLOW, TEXT_TUT_BLOCK_EASY_DEEP,
    TEXT_TUT_BLOCK_NORMAL_INTRO = 269,
    TEXT_TUT_BLOCK_NORMAL_REACH_OVER = 277, TEXT_TUT_BLOCK_NORMAL_REACH_SIDE,
    TEXT_TUT_BLOCK_NORMAL_REACH_SIDE_FAIL,
    TEXT_TUT_BLOCK_HARD_INTRO = 282
};

typedef struct {
    u32  elements[HUD_NUM_WORDS];               // those that are shown: one bit for each
    u8   unkC[4];
    u32  points[2];                             // of each team
    u32  sets[2];
    u8   server;                                // index of a player
    u8   serveBar;                              // nothing reads it (prototype name)
    u8   unk22[2];
    int  replayMode;                            // REPLAY_MODE_... (prototype name)
    int  msg_reason_front;                      // the pictures of HUD_MESSAGE, or -1 (prototype name)
    int  msg_reason_back;                       // (prototype name)
    int  foulPicture;                           // with the kind of a foul, or -1 (invented name)
    int  msg_result_team;                       // (prototype name)
    int  msg_result_outcome;                    // (prototype name)
    u8   hasWhite;                              // PICTURE_MESSAGE_WHITE is shown with them (invented name)
    u8   setMatchPtTeam;                        // nothing reads it (prototype name)
    u8   numPlayers;                            // of Beach Bowls
    u8   roundsWon[4];
    u8   isRoundWon;                            // HUD_BOWLS_WINNER won a round, not the game (invented name)
    u8   inPlay[4];
    void (*showLoading)(u8 show);               // NULL, or what the screen of a load is made of
    char loadString[128];                       // nothing reads it (invented name)
    int  isBonusMatch;                          // of LOAD_SCREEN_ARCADE_MATCH (invented name)
    u8   characters[4];                         // of each player
    u8   hidesText;                             // LOAD_SCREEN_NONE: a load has no text either (invented name)
    u8   unkD5[3];
    u32  numUnlocked;                           // texts of HUD_UNLOCKED (invented name)
    u8   showsSets;                             // HUD_MATCH_RULES has the number of sets too (invented name)
    u8   unkDD[3];
    u16 *gameNames[NUM_GAME_NAMES];             // from TEXT_ARCADE on, for Hud_SetVenueText() (invented name)
    u32  cupText;                               // of HUD_CUP (invented name)
    u32  cupText2;                              // the next text, or 0 if there is only one (invented name)
    u8   unk118[4];
    void (*onDark)(void);                       // HUD_FADE calls it when the screen is dark
    u8   isDark;
    u8   unk121[3];
    u32  fadeStart;
    u32  fadeLength;
    u8   unk12C[4];
} sHud;

struct sPlayer;

extern sHud g_hud;

void Hud_Show(u32 element);
void Hud_Hide(u32 element);
void Hud_Toggle(u32 element);
void Hud_SetInteractAlpha(u8 alpha);
int  Hud_IsShown(u32 element);
void Hud_ShowDemoText(int text);                // TEXT_..., over the demonstration of a tutorial
void Hud_ShowText(int text);
void Hud_HideTutorial(void);                    // every tutorial element, boxes of text included
void VB_Hud_DrawTextBox(u16 x, u16 y, u16 width, u16 height);  // draws the box of a text
void VB_Hud_ClearTextBox(void);                 // hides it
void Hud_HideTutorialButtons(void);             // HUD_TUT_TRIANGLE to HUD_TUT_LINE

// What the elements show
void Hud_SetPointTeam(u8 team);                 // of HUD_SET_POINT and HUD_MATCH_POINT. Nothing reads it
void Hud_SetRules(u8 numSets, u8 pointsToWin);  // HUD_MATCH_RULES
void Hud_FindUnlockTexts(void);
void VB_Hud_Render(void);
void Hud_SetPlayerNames(struct sPlayer *players, u8 numPlayers);      // of a mini game
void Hud_SetInPlay(u8 *inPlay, u32 numPlayers);
void Hud_SetRoundsWon(u8 *roundsWon, u8 numPlayers);            // HUD_BOWLS_ROUNDS
void Hud_SetPoints(u8 *points, u8 numPlayers);                  // HUD_BOWLS_POINTS
void Hud_SetTurn(struct sPlayer *player, u8 numBowls, int isJack);      // HUD_BOWLS_TURN
void Hud_SetRoundWinner(u8 player);             // HUD_BOWLS_WINNER
void Hud_SetGameWinner(u8 player);              // the same element
void Hud_SetResult(u8 *order, char (*lines)[32], u8 numPlayers);        // HUD_RESULT
void Hud_SetUnlocked(const u16 *ids, u32 count);                // HUD_UNLOCKED
void Hud_SetCountDownStep(int step);            // of the countdown of HUD_COUNT_DOWN: milliseconds
void Hud_SkipCountDown(void);                   // goes to the next number
void Hud_HideTutorialTexts(void);
void VB_Hud_SetReplayMode(int mode);            // REPLAY_MODE_.... Shows HUD_REPLAY
void VB_Hud_SetCamera(const u16 *name, int isManual);           // nothing reads `isManual`
void VB_Hud_SetServeBar(u8 power);
void VB_Hud_SetServeBarCol(u32 col);            // it does nothing. The serve gives it colours
void Hud_DrawBlack(void);                       // over the whole screen, in this frame

// What is shown during a load (invented names)
enum {
    LOAD_SCREEN_TEXT,                           // "NOW LOADING", which the others have too, and nothing else
    LOAD_SCREEN_ARCADE_MATCH,                   // four names, and which match it is
    LOAD_SCREEN_NAMES,
    LOAD_SCREEN_PLAIN,                          // the logo
    LOAD_SCREEN_4,                              // the same. Nothing uses it
    LOAD_SCREEN_NONE                            // not even the text
};

void LoadScreen_Set(u32 screen);
void LoadScreen_SetArcadeMatch(u8 match, u8 numMatches, int isBonusMatch);
void LoadScreen_SetCharacters(int character1, int character2, int character3, int character4);
void LoadScreen_Draw(void);                     // in frames of its own

void Hud_FadeFromBlack(void);
int  Hud_IsDark(void);                          // has it got dark since the last fade out?
void VB_Hud_Init(void);
void VB_Hud_LoadSprites(eLoad load);

#endif
