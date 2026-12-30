// subgame.c -- which kind of game is played: its set-up, its start, and the progress through the tutorials
//
// "Sub game" is from the warning below; the other names are invented unless noted.

#include "alpha.h"
#include "cameras.h"
#include "cheat.h"
#include "common.h"
#include "feck.h"
#include "game.h"
#include "hud.h"
#include "icecourt.h"
#include "igmenu.h"
#include "libc.h"
#include "player.h"
#include "profile.h"
#include "random.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "sway.h"

#define NUM_REWARDS         7
#define FIRST_UNCOUNTED_ID  680         // the front end does not count these among the things to unlock
#define PAD_NONE            0xffffffff

// What a skill unlocks when it is passed
typedef struct {
    int basic[2];
    int advanced[2];
} sReward;

sGameMode *g_subGameModes[NUM_SUB_GAMES] = {
    NULL, &g_tutServeMode, &g_tutMoveMode, &g_tutPassMode, &g_tutSetMode, &g_tutAttackMode, &g_tutBlockMode,
    &g_tutSpikeMode, NULL, &g_bowlsMode, &g_matchMode, &g_nerdSmashMode, NULL
};

// By skill, from TUTORIAL_MOVE. The last skill has two.
static sReward s_rewards[NUM_REWARDS] = {
    { { UNLOCK_NORMAL_SERVE, UNLOCK_ACCESSORY(CHARACTER_ABBY, 0) },
      { UNLOCK_ADVANCED_SERVE, UNLOCK_ACCESSORY(CHARACTER_NICOLE, 0) } },
    { { UNLOCK_NORMAL_PASS, UNLOCK_ACCESSORY(CHARACTER_BRADLEY, 0) },
      { UNLOCK_ADVANCED_PASS, UNLOCK_ACCESSORY(CHARACTER_PIERRE, 0) } },
    { { UNLOCK_NORMAL_SET, UNLOCK_ACCESSORY(CHARACTER_ROXY, 0) },
      { UNLOCK_ADVANCED_SET, UNLOCK_ACCESSORY(CHARACTER_JULIANA, 0) } },
    { { UNLOCK_NORMAL_ATTACK, UNLOCK_ACCESSORY(CHARACTER_LANCE, 0) },
      { UNLOCK_ADVANCED_ATTACK, UNLOCK_ACCESSORY(CHARACTER_PEDRO, 0) } },
    { { UNLOCK_NORMAL_BLOCK, UNLOCK_ACCESSORY(CHARACTER_HAYLEY, 0) },
      { UNLOCK_ADVANCED_BLOCK, UNLOCK_ACCESSORY(CHARACTER_MEGAN, 0) } },
    { { UNLOCK_CHARACTERS + CHARACTER_TINA_GOLDING, UNLOCK_ACCESSORY(CHARACTER_MAX, 0) },
      { UNLOCK_LOCATION_HOUSE, UNLOCK_ACCESSORY(CHARACTER_HANS, 0) } },
    { { UNLOCK_ADVANCED_TRAINING, UNLOCK_ADVANCED_MOVE },
      { -1, -1 } }
};

int g_tutorialLevel;                        // 0 is basic, 1 advanced

static void SubGame_SetUp(eSubGame subGame);
static void SubGame_SetUpTutorial(void);
static void SubGame_SetUpBowls(void);
static void SubGame_SetUpMatch(void);
static void SubGame_SetUpNerdSmash(void);

/* Chooses the machine that runs the game. SUB_GAME_NONE leaves the present one, and SUB_GAME_8 and
   SUB_GAME_12 leave none. A number that is too large gives a warning, and no more: the table is read all the
   same. */
void SubGame_Select(eSubGame subGame) {
    if (subGame == SUB_GAME_NONE) {
        return;
    }
    if (subGame >= NUM_SUB_GAMES) {
        printf("Warning! Unknown sub game selected.\n");
    }
    g_game.gameMode = g_subGameModes[subGame];
}

/* Loads what the sub game needs, and starts it. */
void SubGame_Load(void) {
    VB_Menu_ClearBackground();
    LoadScreen_Set(LOAD_SCREEN_NONE);
    Rdr_BlockUntilIdle();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    Cameras_ForgetPrevious();
    SubGame_SetUp(g_game.subGame);
    Sound_Load(g_setup.levelArchive, SOUND_LOAD_ALL);
    LoadScreen_Set(LOAD_SCREEN_PLAIN);
    VB_Res_LoadFiles(g_levelNames[g_setup.levelArchive], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad,
                     g_umpireToLoad, NULL, NULL, 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    SubGame_Start(g_game.subGame, FALSE);
}

/* Decides what a sub game loads: the level, the players and the balls. The tutorials, Beach Bowls and Nerd
   Smash also turn some of the cheats off. For any other number it only gives a warning. */
static void SubGame_SetUp(eSubGame subGame) {
    switch (subGame) {
        case SUB_GAME_TUT_SERVE:
        case SUB_GAME_TUT_MOVE:
        case SUB_GAME_TUT_PASS:
        case SUB_GAME_TUT_SET:
        case SUB_GAME_TUT_ATTACK:
        case SUB_GAME_TUT_BLOCK:
            SubGame_SetUpTutorial();
            Cheat_TurnOff(CHEAT_HOT | CHEAT_SPACE | CHEAT_ZIPPY | CHEAT_HALEN);
            break;
        case SUB_GAME_BEACH_BOWLS:
            SubGame_SetUpBowls();
            Cheat_TurnOff(CHEAT_SPACE | CHEAT_ZIPPY);
            break;
        case SUB_GAME_MATCH:
            SubGame_SetUpMatch();
            break;
        case SUB_GAME_NERD_SMASH:
            SubGame_SetUpNerdSmash();
            Cheat_TurnOff(CHEAT_SPACE | CHEAT_ZIPPY);
            break;
        default:
            printf("Warning! Unknown sub game selected.\n");
            break;
    }
}

/* Starts the sub game that is loaded, or starts it again. With `isRestart` the effects and the sand are not
   set up anew. */
void SubGame_Start(eSubGame subGame, int isRestart) {
    int numBalls = 1;

    Snd_StopAll();
    Snd_Update(TRUE);
    g_players[0].accessories = g_setup.players[0].accessories;
    g_players[1].accessories = g_setup.players[1].accessories;
    g_players[2].accessories = g_setup.players[2].accessories;
    g_players[3].accessories = g_setup.players[3].accessories;
    VB_Game_DisableReplays();
    Hud_DrawBlack();
    VB_Res_LoadFE();
    Load_LoadLevelPictures(g_levelNames[g_setup.levelArchive]);
    if (SubGame_IsTutorial(subGame)) {
        Load_UnloadTutorial();
        Load_LoadTutorial(g_tutorialNames[g_game.subGame]);
    }
    if (isRestart) {
        Sound_StopVoices();
    }
    VB_Plyr_Init();
    g_game.gameMode->init();
    switch (subGame) {
        case SUB_GAME_BEACH_BOWLS: {
            u32 i;
            u32 j;
            u32 ball = g_setup.numPlayers + 1;

            for (i = 1; i < g_setup.numBowls; i++) {
                for (j = 1; j <= g_setup.numPlayers; j++) {
                    g_balls[ball++].shape = g_balls[j].shape;
                }
            }
            break;
        }
        case SUB_GAME_MATCH: {
            u32 i;

            g_match.numSets = 1;
            IceCourt_Init();
            IceCourt_Reset(g_game.time);
            for (i = 0; i < g_match.numSets; i++) {
                g_match.pointsToWin[i] = 1;
            }
            break;
        }
        case SUB_GAME_NERD_SMASH: {
            sShape *models[3];
            u32 ball = 0;
            u32 i;
            u32 j;

            numBalls = 4;
            // sic: only two models are loaded. And when the game is started again, the first two balls share
            // one already, so that all four of the game get it
            for (i = 0; i < 3; i++) {
                models[i] = g_balls[i].shape;
            }
            for (i = 0; i < 3; i++) {
                for (j = 0; j < 2; j++) {
                    g_balls[ball++].shape = models[i];
                }
            }
            break;
        }
        default:
            g_players[0].padNum = g_setup.players[0].padNum;
            Player_SetComputer(&g_players[1]);
            Player_SetComputer(&g_players[2]);
            Player_SetComputer(&g_players[3]);
            break;
    }
    if (!isRestart) {
        VB_FXInit(numBalls, g_game.time);
    }
    Music_SetChoices(g_setup.levelArchive);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    Sway_SetTime(g_game.systemTime);
    if (!isRestart) {
        Sand_Load();
    }
    g_game.shown |= GAME_SHOWS_MARKS;
    PauseMenu_AllowRestart(FALSE);
    g_game.gameMode->restart();
    VB_Game_StoreState(&g_snapshot);
}

/* One player alone, in the level of the tutorials. Nothing calls this. */
void SubGame_SetUpOnePlayer(void) {
    Setup_ChooseBall();
    g_ballsToLoad[0] = g_ballNames[g_setup.ball];
    g_ballsToLoad[1] = NULL;
    g_setup.players[0].character = CHARACTER_TINA_GOLDING;
    g_playersToLoad[0] = g_playerNames[CHARACTER_TINA_GOLDING];
    g_playersToLoad[1] = NULL;
    g_playersToLoad[2] = NULL;
    g_playersToLoad[3] = NULL;
    g_umpireToLoad = NULL;
    Umpire_SetAbsent();
    Player_SetPresent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    VB_Plyr_SetLOD(&g_players[0], 0);
    g_setup.levelArchive = LEVEL_POOL_PARTY;
    g_game.shown |= GAME_SHOWS_SAND | GAME_SHOWS_NET;
    gDrawChars = TRUE;
}

/* Two players, in the level of the tutorials. Nothing calls this. */
void SubGame_SetUpTwoPlayers(void) {
    Setup_ChooseBall();
    g_ballsToLoad[0] = g_ballNames[g_setup.ball];
    g_ballsToLoad[1] = NULL;
    g_setup.players[0].character = CHARACTER_TINA_GOLDING;
    g_setup.players[1].character = CHARACTER_MANNEQUIN;
    g_playersToLoad[0] = g_playerNames[CHARACTER_TINA_GOLDING];
    g_playersToLoad[1] = g_playerNames[CHARACTER_MANNEQUIN];
    g_playersToLoad[2] = NULL;
    g_playersToLoad[3] = NULL;
    g_umpireToLoad = NULL;
    Umpire_SetAbsent();
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 0);
    g_setup.levelArchive = LEVEL_POOL_PARTY;
    g_game.shown |= GAME_SHOWS_SAND | GAME_SHOWS_NET;
    gDrawChars = TRUE;
}

/* What a tutorial loads: its level, three players who are always the same, no fourth one and no umpire.
   SUB_GAME_TUT_SPIKE never comes here. */
static void SubGame_SetUpTutorial(void) {
    Setup_ChooseBall();
    g_ballsToLoad[0] = g_ballNames[g_setup.ball];
    g_ballsToLoad[1] = NULL;
    g_setup.players[0].character = CHARACTER_TINA_GOLDING;
    g_setup.players[1].character = CHARACTER_MANNEQUIN;
    g_setup.players[2].character = CHARACTER_DUMMY_MAN;
    g_playersToLoad[0] = g_playerNames[CHARACTER_TINA_GOLDING];
    g_playersToLoad[1] = g_playerNames[CHARACTER_MANNEQUIN];
    g_playersToLoad[2] = g_playerNames[CHARACTER_DUMMY_MAN];
    g_playersToLoad[3] = NULL;
    g_umpireToLoad = NULL;
    Umpire_SetAbsent();
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    VB_Plyr_SetLOD(&g_players[0], 0);
    VB_Plyr_SetLOD(&g_players[1], 0);
    VB_Plyr_SetLOD(&g_players[2], 0);
    g_setup.levelArchive = LEVEL_POOL_PARTY;
    g_game.shown |= GAME_SHOWS_SAND | GAME_SHOWS_NET;
    gDrawChars = TRUE;
}

/* Beach Bowls: turns the options of the menu into numbers of bowls and rounds and into the skill of the
   computer, and then says which players and balls to load. There is no umpire. */
static void SubGame_SetUpBowls(void) {
    u8 ball = 0;
    u8 i;

    g_setup.numPlayers = MAX_PLAYERS;
    switch (g_setup.beachBowlsBalls) {
        case 0:
            g_setup.numBowls = 1;
            break;
        case 1:
            g_setup.numBowls = 2;
            break;
        case 2:
            g_setup.numBowls = 3;
            break;
        case 3:
            g_setup.numBowls = 4;
            break;
        case 4:
            g_setup.numBowls = 5;
            break;
        case 5:
            g_setup.numBowls = 6;
            break;
    }
    switch (g_setup.beachBowlsJack) {
        case 0:
            g_setup.isJackRandom = TRUE;
            break;
        case 1:
            g_setup.isJackRandom = FALSE;
            break;
    }
    switch (g_setup.beachBowlsRounds) {
        case 0:
            g_setup.numRounds = 1;
            break;
        case 1:
            g_setup.numRounds = 3;
            break;
        case 2:
            g_setup.numRounds = 5;
            break;
        case 3:
            g_setup.numRounds = 7;
            break;
    }
    switch (g_setup.beachBowlsDifficulty) {
        case 0:
            VB_Game_SetDiffEasy();
            break;
        case 1:
            VB_Game_SetDiffNormal();
            break;
        case 2:
            VB_Game_SetDiffHard();
            break;
        case 3:
            VB_Game_SetDiffVeryHard();
            break;
    }
    g_setup.players[0].ball = 2;
    g_setup.players[1].ball = 3;
    g_setup.players[2].ball = 5;
    g_setup.players[3].ball = 7;
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    g_ballsToLoad[ball++] = g_ballNames[BALL_JACK];
    for (i = 0; i < g_setup.numPlayers; i++) {
        sSetupPlayer *player = &g_setup.players[i];

        g_ballsToLoad[ball++] = g_ballNames[player->ball];
        g_playersToLoad[i] = g_playerNames[player->character];
        g_outfitsToLoad[i] = player->outfit;
        Player_SetPresent(&g_players[i]);
        VB_Plyr_SetLOD(&g_players[i], 0);
    }
    g_ballsToLoad[ball] = NULL;
    g_playersToLoad[i] = NULL;
    Player_SetPad(0, g_setup.players[0].padNum);
    Player_SetPad(1, g_setup.players[1].padNum);
    Player_SetPad(2, g_setup.players[2].padNum);
    Player_SetPad(3, g_setup.players[3].padNum);
    Umpire_SetAbsent();
    g_setup.levelArchive = LEVEL_CREDITS;
    g_game.shown |= GAME_SHOWS_SAND | GAME_SHOWS_NET;
    g_umpireToLoad = NULL;
}

/* The ice court: an ordinary match. */
static void SubGame_SetUpMatch(void) {
    u32 numComputers;
    u32 i;

    g_setup.ball = BALL_ICE_COURT;
    g_ballsToLoad[0] = g_ballNames[g_setup.ball];
    g_ballsToLoad[1] = NULL;
    VB_Crowd_Clear();
    switch (g_setup.iceCourtDifficulty) {
        case 0:
            g_game.aiSkill = 30;
            break;
        case 1:
            g_game.aiSkill = 55;
            break;
        case 2:
            g_game.aiSkill = 80;
            break;
        case 3:
            VB_Game_SetDiffVeryHard();
            break;
    }
    Umpire_SetAbsent();
    g_setup.umpire = Random_GetUnsignedRange(0, NUM_UMPIRES - 1);
    g_umpireToLoad = g_umpireNames[g_setup.umpire];
    g_setup.levelArchive = LEVEL_ICE_COURT;
    g_game.shown &= ~GAME_SHOWS_SAND;
    g_game.shown |= GAME_SHOWS_NET;
    numComputers = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        sSetupPlayer *player = &g_setup.players[i];

        g_playersToLoad[i] = g_playerNames[player->character];
        g_outfitsToLoad[i] = player->outfit;
        Player_SetPresent(&g_players[i]);
        VB_Plyr_SetLOD(&g_players[i], 0);
        if (g_setup.players[i].isComputer) {
            numComputers++;
            g_players[i].flags |= PLAYER_COMPUTER;
            Player_SetPad(i, PAD_NONE);
        } else {
            g_players[i].flags &= ~PLAYER_COMPUTER;
            Player_SetPad(i, g_setup.players[i].padNum);
        }
    }
    // Two against two: not when the computer plays the whole second team (sic: one |)
    if (numComputers < 3
        && (numComputers < 2 || (g_setup.players[0].isComputer | g_setup.players[1].isComputer))) {
        g_match.unkE4 = TRUE;
    } else {
        g_match.unkE4 = FALSE;
    }
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    PauseMenu_AllowRestart(TRUE);
    VB_Game_StoreState(&g_snapshot);
    Court_SetFloor(&g_colSurfArenaFloorIce);
}

/* Nerd Smash: two players, each a person or the computer, two models of ball and no umpire. */
static void SubGame_SetUpNerdSmash(void) {
    u32 i;

    g_ballsToLoad[0] = g_ballNames[BALL_COCONUT];
    g_ballsToLoad[1] = g_ballNames[BALL_BROWN_COCONUT];
    g_ballsToLoad[2] = NULL;
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    g_playersToLoad[0] = NULL;
    g_playersToLoad[1] = NULL;
    g_playersToLoad[2] = NULL;
    g_playersToLoad[3] = NULL;
    for (i = 0; i < NERD_SMASH_PLAYERS; i++) {
        sSetupPlayer *player = &g_setup.players[i];

        g_playersToLoad[i] = g_playerNames[player->character];
        g_outfitsToLoad[i] = player->outfit;
        Player_SetPresent(&g_players[i]);
        VB_Plyr_SetLOD(&g_players[i], 0);
        if (g_setup.players[i].isComputer) {
            g_players[i].flags |= PLAYER_COMPUTER;
            Player_SetPad(i, PAD_NONE);
        } else {
            g_players[i].flags &= ~PLAYER_COMPUTER;
            Player_SetPad(i, g_setup.players[i].padNum);
        }
    }
    Umpire_SetAbsent();
    g_setup.levelArchive = LEVEL_NERD_SMASH;
    g_game.shown |= GAME_SHOWS_SAND | GAME_SHOWS_NET;
    gDrawChars = TRUE;
    g_umpireToLoad = NULL;
}

/* Does nothing. (prototype name) */
void VB_SubGame_Update(void) {
}

/* Is the sub game in play a tutorial? sic: `subGame` is not looked at. SUB_GAME_TUT_SPIKE is not one. */
int SubGame_IsTutorial(eSubGame subGame) {
    int isTutorial = FALSE;

    if (g_game.subGame < SUB_GAME_TUT_SPIKE) {
        if (g_game.subGame != SUB_GAME_NONE) {
            isTutorial = TRUE;
        }
    }
    return isTutorial;
}

/* Is this the sub game that runs? Not while it is paused. While the game changes to another part, it answers
   for the part that comes. */
int SubGame_IsInPlay(eSubGame subGame) {
    if (g_game.nextMode == -1) {
        return (g_game.flags & GAME_SUB_GAME) && g_game.subGame == subGame;
    }
    return (g_game.nextMode & GAME_SUB_GAME) && g_game.subGame == subGame;
}

/* Notes in the profile that a skill was passed, and gives the rewards. */
void Tutorial_SetPassed(int skill) {
    int index = -1;

    switch (skill) {
        case TUTORIAL_MOVE:
            index = 0;
            break;
        case TUTORIAL_SERVE:
            index = 1;
            break;
        case TUTORIAL_PASS:
            index = 2;
            break;
        case TUTORIAL_SET:
            index = 3;
            break;
        case TUTORIAL_ATTACK:
            index = 4;
            break;
        case TUTORIAL_BLOCK:
            index = 5;
            break;
        case 0:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
            break;
    }
    if (index == -1) {
        return;
    }
    if (Tutorial_IsBasic()) {
        gCurrentProfile.passedSkills[0] |= 1 << index;
    } else {
        gCurrentProfile.passedSkills[1] |= 1 << index;
    }
    if (index != NUM_SKILLS - 1) {
        if (Tutorial_IsBasic()) {
            Profile_SetUnlocked(s_rewards[index].basic[0], TRUE);
            Profile_SetUnlocked(s_rewards[index].basic[1], TRUE);
        } else {
            Profile_SetUnlocked(s_rewards[index].advanced[0], TRUE);
            Profile_SetUnlocked(s_rewards[index].advanced[1], TRUE);
        }
    } else {
        if (Tutorial_IsBasic()) {
            Profile_SetUnlocked(s_rewards[5].basic[0], TRUE);
            Profile_SetUnlocked(s_rewards[5].basic[1], TRUE);
            Profile_SetUnlocked(s_rewards[6].basic[0], TRUE);
            Profile_SetUnlocked(s_rewards[6].basic[1], TRUE);
        } else {
            Profile_SetUnlocked(s_rewards[5].advanced[0], TRUE);
            Profile_SetUnlocked(s_rewards[6].advanced[0], TRUE);
            Profile_SetUnlocked(s_rewards[5].advanced[1], TRUE);
            Profile_SetUnlocked(s_rewards[6].advanced[1], TRUE);
        }
    }
}

/* How many things may still be unlocked at a level? The second reward of the last skill does not count. */
int Tutorial_CountLocked(int level) {
    int count = 0;
    u32 i;

    for (i = 0; i < NUM_SKILLS; i++) {
        if (level == 0) {
            if (s_rewards[i].basic[0] < FIRST_UNCOUNTED_ID && !Profile_IsUnlocked(s_rewards[i].basic[0])) {
                count++;
            }
            if (s_rewards[i].basic[1] < FIRST_UNCOUNTED_ID && !Profile_IsUnlocked(s_rewards[i].basic[1])) {
                count++;
            }
        } else {
            if (s_rewards[i].advanced[0] < FIRST_UNCOUNTED_ID
                && !Profile_IsUnlocked(s_rewards[i].advanced[0])) {
                count++;
            }
            if (s_rewards[i].advanced[1] < FIRST_UNCOUNTED_ID
                && !Profile_IsUnlocked(s_rewards[i].advanced[1])) {
                count++;
            }
        }
    }
    return count;
}

/* The sub game that follows a tutorial: moving comes first, then serving, passing... */
int Tutorial_GetNext(eSubGame subGame) {
    int next = SUB_GAME_NONE;

    switch (subGame) {
        case SUB_GAME_TUT_SERVE:
            next = SUB_GAME_TUT_PASS;
            break;
        case SUB_GAME_TUT_MOVE:
            next = SUB_GAME_TUT_SERVE;
            break;
        case SUB_GAME_TUT_PASS:
            next = SUB_GAME_TUT_SET;
            break;
        case SUB_GAME_TUT_SET:
            next = SUB_GAME_TUT_ATTACK;
            break;
        case SUB_GAME_TUT_ATTACK:
            next = SUB_GAME_TUT_BLOCK;
            break;
        case SUB_GAME_TUT_BLOCK:
            next = SUB_GAME_TUT_SPIKE;
            break;
        default:
            break;
    }
    return next;
}

/* Goes on to the next tutorial, of the next level after the last one. Returns whether there is one. */
int Tutorial_SelectNext(void) {
    u32 next = Tutorial_GetNext(g_game.subGame);

    if (next >= SUB_GAME_TUT_SPIKE) {
        if (Tutorial_IsAdvanced()) {
            return FALSE;
        }
        Tutorial_SetAdvanced();
        next = SUB_GAME_TUT_MOVE;
    }
    VB_Game_SetSubGame(next);
    return TRUE;
}

/* The five functions from here to Tutorial_SetDiffVeryHard() set the level of the tutorials, one for each
   difficulty in Setup_Start(): the first two choose the basic level, and the other three the advanced one. */
void Tutorial_SetBasic(void) {
    g_tutorialLevel = 0;
}

void Tutorial_SetDiffEasy(void) {
    g_tutorialLevel = 0;
}

void Tutorial_SetAdvanced(void) {
    g_tutorialLevel = 1;
}

void Tutorial_SetDiffHard(void) {
    g_tutorialLevel = 1;
}

void Tutorial_SetDiffVeryHard(void) {
    g_tutorialLevel = 1;
}

/* The five functions from here to func_00194790() ask for the level of the tutorials: the first two for the
   basic one, and the other three for the advanced one. Only Tutorial_IsBasic() and Tutorial_IsAdvanced() are
   called. guess: one for each difficulty, like the five that set it. */
int func_00194740(void) {
    return g_tutorialLevel == 0;
}

int Tutorial_IsBasic(void) {
    return g_tutorialLevel == 0;
}

int Tutorial_IsAdvanced(void) {
    return g_tutorialLevel == 1;
}

int func_00194778(void) {
    return g_tutorialLevel == 1;
}

int func_00194790(void) {
    return g_tutorialLevel == 1;
}
