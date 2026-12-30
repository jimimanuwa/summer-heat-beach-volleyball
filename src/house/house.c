// house.c -- the beach house, the credits and the demonstration
//
// Every name is invented.

#include "animobj.h"
#include "alpha.h"
#include "cameras.h"
#include "fx.h"
#include "house.h"
#include "feck.h"
#include "fefuncs.h"
#include "fnt.h"
#include "game.h"
#include "gamedraw.h"
#include "gamecam.h"
#include "hud.h"
#include "igmenu.h"
#include "menu.h"
#include "player.h"
#include "random.h"
#include "sand.h"
#include "setup.h"
#include "snapshot.h"
#include "snd.h"
#include "sound.h"
#include "sway.h"

#define ARRAY_COUNT(array)  (sizeof(array) / sizeof((array)[0]))

#define CREDITS_FONT        17

#define DEMO_LENGTH         90000           // in milliseconds
#define DEMO_CHARACTERS     25
#define DEMO_OUTFITS        10

#define FRAME_TIME          16
#define HOUSE_SOUNDS        30              // number of a bank
#define HOUSE_SPEED         0.02f           // of the camera, in each frame
#define MARK_FADE           10
#define WAY_END_LENGTH      1.0f            // from each end of the way to a spot to the point that steers it

// When the camera, which goes round the house, is in front of each spot. In milliseconds
#define TIME_TROPHIES       11838
#define TIME_TV             49606
#define TIME_CD_PLAYER      52166
#define TIME_COMPUTER       93994

// Screens of "Feck\House.dat": the one that each spot opens
enum {
    HOUSE_SCREEN_COMPUTER = 10,
    HOUSE_SCREEN_TROPHIES = 13,
    HOUSE_SCREEN_TV = 17,
    HOUSE_SCREEN_CD_PLAYER = 19
};

// Sounds of HOUSE_SOUNDS, as the camera goes to a spot and as it leaves
enum {
    HOUSE_SOUND_CD_PLAYER = 18,             // both ways
    HOUSE_SOUND_LEAVE_COMPUTER = 21,
    HOUSE_SOUND_COMPUTER = 22,
    HOUSE_SOUND_LEAVE_TV = 29,
    HOUSE_SOUND_TV = 30
};

typedef struct {
    u32   start;                            // in milliseconds
    u32   end;
    int   x;
    int   y;
    u8    alpha;
    u8    red;
    u8    green;
    u8    blue;
    char *text;
    f32   width;
    f32   height;
} sCredit;

#define TITLE_COLOR         255, 255, 255, 255
#define NAME_COLOR          255, 255, 0, 255                // seen as yellow: see Credits_Draw()

sCredit g_credits[] = {
    { 50, 6050, 100, 100, TITLE_COLOR, "DEVELOPED BY ", 1.0f, 1.5f },
    { 150, 5150, 100, 130, NAME_COLOR, "ACCLAIM STUDIOS - CHELTENHAM", 1.0f, 1.0f },
    { 5000, 9000, 280, 200, TITLE_COLOR, "LEAD PROGRAMMER", 1.0f, 1.5f },
    { 5100, 11100, 280, 230, NAME_COLOR, "MARIO D'ONOFRIO", 1.0f, 1.0f },
    { 8000, 12000, 100, 100, TITLE_COLOR, "PROGRAMMERS", 1.0f, 1.5f },
    { 8100, 14100, 100, 130, NAME_COLOR, "JOE BAMFORD", 1.0f, 1.0f },
    { 8150, 14150, 100, 150, NAME_COLOR, "CHRIS MAJOR", 1.0f, 1.0f },
    { 8200, 14200, 100, 170, NAME_COLOR, "NEIL PATERSON", 1.0f, 1.0f },
    { 8250, 14250, 100, 190, NAME_COLOR, "JOHNNY TRAINOR", 1.0f, 1.0f },
    { 11000, 15000, 280, 200, TITLE_COLOR, "ADDITIONAL PROGRAMMING", 1.0f, 1.5f },
    { 11100, 17100, 280, 230, NAME_COLOR, "PAUL BRAIN", 1.0f, 1.0f },
    { 11150, 17150, 280, 250, NAME_COLOR, "EWAN BROWN", 1.0f, 1.0f },
    { 11200, 17200, 280, 270, NAME_COLOR, "MICHAEL PERCY", 1.0f, 1.0f },
    { 11250, 17250, 280, 290, NAME_COLOR, "IAIN WALLINGTON", 1.0f, 1.0f },
    { 14000, 18000, 100, 100, TITLE_COLOR, "LEAD ARTIST", 1.0f, 1.5f },
    { 14100, 20100, 100, 130, NAME_COLOR, "ED THOMAS", 1.0f, 1.0f },
    { 17000, 21000, 100, 150, TITLE_COLOR, "ARTISTS", 1.0f, 1.5f },
    { 17100, 23100, 100, 180, NAME_COLOR, "NEIL BOUSEFIELD", 1.0f, 1.0f },
    { 17150, 23150, 100, 200, NAME_COLOR, "TOM DICKEN", 1.0f, 1.0f },
    { 17200, 23200, 100, 220, NAME_COLOR, "KEITH DUNNE", 1.0f, 1.0f },
    { 17250, 23250, 100, 240, NAME_COLOR, "DAN EDWARDS", 1.0f, 1.0f },
    { 17300, 23300, 100, 260, NAME_COLOR, "JOHN GOLDING", 1.0f, 1.0f },
    { 17350, 23350, 100, 280, NAME_COLOR, "CHU-CHU KENCHENTEN", 1.0f, 1.0f },
    { 17400, 23400, 100, 300, NAME_COLOR, "JOHN NASH", 1.0f, 1.0f },
    { 17450, 23450, 100, 320, NAME_COLOR, "TREV SLATER", 1.0f, 1.0f },
    { 17500, 23500, 100, 340, NAME_COLOR, "JACK WIKELEY", 1.0f, 1.0f },
    { 20000, 24000, 280, 100, TITLE_COLOR, "LEAD DESIGNER", 1.0f, 1.5f },
    { 20100, 26100, 280, 130, NAME_COLOR, "MAT THOMAS", 1.0f, 1.0f },
    { 23000, 27000, 100, 200, TITLE_COLOR, "PRODUCER", 1.0f, 1.5f },
    { 23100, 29100, 100, 230, NAME_COLOR, "DAVE SEMMENS", 1.0f, 1.0f },
    { 26000, 30000, 280, 100, TITLE_COLOR, "LEAD ANIMATOR", 1.0f, 1.5f },
    { 26100, 32100, 280, 130, NAME_COLOR, "GRANT WALLIS", 1.0f, 1.0f },
    { 29000, 33000, 100, 200, TITLE_COLOR, "ANIMATION GROUP", 1.0f, 1.5f },
    { 29100, 35100, 100, 230, NAME_COLOR, "DES DUGGAN", 1.0f, 1.0f },
    { 29150, 35150, 100, 250, NAME_COLOR, "CIARAN WRIGHT", 1.0f, 1.0f },
    { 32000, 36000, 280, 100, TITLE_COLOR, "AUDIO", 1.0f, 1.5f },
    { 32100, 38100, 280, 130, NAME_COLOR, "STUART DUFFIELD", 1.0f, 1.0f },
    { 32150, 38150, 280, 150, NAME_COLOR, "ROBIN STOUT", 1.0f, 1.0f },
    { 35000, 39000, 100, 200, TITLE_COLOR, "ART DIRECTOR", 1.0f, 1.5f },
    { 35100, 41100, 100, 230, NAME_COLOR, "MIKE MUSKETT", 1.0f, 1.0f },
    { 38000, 42000, 280, 100, TITLE_COLOR, "AUDIO DIRECTOR", 1.0f, 1.5f },
    { 38100, 44100, 280, 130, NAME_COLOR, "STUART DUFFIELD", 1.0f, 1.0f },
    { 41000, 45000, 100, 200, TITLE_COLOR, "CREATIVE DIRECTOR", 1.0f, 1.5f },
    { 41100, 47100, 100, 230, NAME_COLOR, "NICK HARPER", 1.0f, 1.0f },
    { 44000, 48000, 280, 100, TITLE_COLOR, "DEVELOPMENT DIRECTOR", 1.0f, 1.5f },
    { 44100, 50100, 280, 130, NAME_COLOR, "PAUL WEAVER", 1.0f, 1.0f },
    { 47000, 51000, 100, 200, TITLE_COLOR, "TECHNICAL DIRECTOR", 1.0f, 1.5f },
    { 47100, 53100, 100, 230, NAME_COLOR, "PAUL BRAIN", 1.0f, 1.0f },
    { 50000, 56000, 280, 100, TITLE_COLOR, "UK QUALITY ASSURANCE", 1.0f, 1.5f },
    { 50100, 56100, 280, 130, NAME_COLOR, "MARK BRIDGES", 1.0f, 1.0f },
    { 50150, 56150, 280, 150, NAME_COLOR, "ALEX JOHNSON", 1.0f, 1.0f },
    { 50200, 56200, 280, 170, NAME_COLOR, "MARTIN RILEY", 1.0f, 1.0f },
    { 53000, 59000, 100, 100, TITLE_COLOR, "US QUALITY ASSURANCE", 1.0f, 1.5f },
    { 53100, 59100, 100, 130, NAME_COLOR, "BRIAN REGAN", 1.0f, 1.0f },
    { 53150, 59150, 100, 150, NAME_COLOR, "BILL HANDWORTH", 1.0f, 1.0f },
    { 53200, 59200, 100, 170, NAME_COLOR, "MATTHEW CANONICO", 1.0f, 1.0f },
    { 53250, 59250, 100, 190, NAME_COLOR, "JAMES ACKERMANN", 1.0f, 1.0f },
    { 53300, 59300, 100, 210, NAME_COLOR, "MARTIN GLANTZ", 1.0f, 1.0f },
    { 53350, 59350, 100, 230, NAME_COLOR, "LLOYD THOMPSON", 1.0f, 1.0f },
    { 53400, 59400, 100, 250, NAME_COLOR, "DAN SCIARRINO", 1.0f, 1.0f },
    { 53450, 59450, 100, 270, NAME_COLOR, "TRAVIS PIJUT", 1.0f, 1.0f },
    { 53450, 59450, 100, 290, NAME_COLOR, "KEITH BISHOP", 1.0f, 1.0f },
    { 53500, 59500, 100, 310, NAME_COLOR, "BRIAN PAPA", 1.0f, 1.0f },
    { 56000, 62000, 230, 100, TITLE_COLOR, "EUROPEAN BRAND MANAGER", 1.0f, 1.5f },
    { 56100, 62100, 230, 130, NAME_COLOR, "NED BROWNING", 1.0f, 1.0f },
    { 59000, 65000, 100, 200, TITLE_COLOR, "DIRECTOR, BRAND / SPORTS", 1.0f, 1.5f },
    { 59100, 65100, 100, 230, NAME_COLOR, "DAVID KNIES", 1.0f, 1.0f },
    { 62000, 68000, 280, 100, TITLE_COLOR, "MUSIC LICENSING", 1.0f, 1.5f },
    { 62050, 68050, 280, 130, NAME_COLOR, "CHRISTIE ATKINS", 1.0f, 1.0f },
    { 65000, 71000, 100, 200, TITLE_COLOR, "MOTION CAPTURE BY", 1.0f, 1.5f },
    { 65100, 71100, 100, 230, NAME_COLOR, "CENTROID MOTION CAPTURE", 1.0f, 1.0f },
    { 68000, 74000, 280, 100, TITLE_COLOR, "VOLLEYBALL PLAYERS", 1.0f, 1.5f },
    { 68100, 74100, 280, 130, NAME_COLOR, "DENISE AUSTIN", 1.0f, 1.0f },
    { 68150, 74150, 280, 150, NAME_COLOR, "NICK AUSTIN", 1.0f, 1.0f },
    { 68200, 74200, 280, 170, NAME_COLOR, "MO GLOVER", 1.0f, 1.0f },
    { 68250, 74250, 280, 190, NAME_COLOR, "CLAYTON LUCAS", 1.0f, 1.0f },
    { 71000, 77000, 100, 100, TITLE_COLOR, "FAT LIP", 1.0f, 1.5f },
    { 71100, 77100, 100, 130, NAME_COLOR, "PERFORMED BY SUM 41", 1.0f, 1.0f },
    { 71150, 77150, 100, 150, NAME_COLOR, "COURTESY OF ISLAND RECORDS", 1.0f, 1.0f },
    { 71200, 77200, 100, 170, NAME_COLOR, "AND UNIVERSAL MUSIC ENTERPRISES", 1.0f, 1.0f },
    { 74000, 80000, 200, 100, TITLE_COLOR, "LOVE AT FIRST SIGHT", 1.0f, 1.5f },
    { 74100, 80100, 200, 130, NAME_COLOR, "PERFORMED BY KYLIE MINOGUE", 1.0f, 1.0f },
    { 74150, 80150, 200, 150, NAME_COLOR, "COURTESY OF EMI RECORDS", 1.0f, 1.0f },
    { 77000, 83000, 100, 200, TITLE_COLOR, "GET THE PARTY STARTED", 1.0f, 1.5f },
    { 77100, 83100, 100, 230, NAME_COLOR, "PERFORMED BY PINK", 1.0f, 1.0f },
    { 77150, 83150, 100, 250, NAME_COLOR, "COURTESY OF ARISTA RECORDS", 1.0f, 1.0f },
    { 77200, 83200, 100, 270, NAME_COLOR, "AND BMG SPECIAL PRODUCTS", 1.0f, 1.0f },
    { 80000, 86000, 180, 100, TITLE_COLOR, "GOOD TIMES", 1.0f, 1.5f },
    { 80100, 86100, 180, 130, NAME_COLOR, "PERFORMED BY SPRUNG MONKEY", 1.0f, 1.0f },
    { 80150, 86150, 180, 150, NAME_COLOR, "COURTESY OF SURFDOG RECORDS", 1.0f, 1.0f },
    { 83000, 89000, 100, 200, TITLE_COLOR, "HAWAIIAN SHIRT DAY", 1.0f, 1.5f },
    { 83100, 89100, 100, 230, NAME_COLOR, "PERFORMED BY FRESHMAKA", 1.0f, 1.0f },
    { 83150, 89150, 100, 250, NAME_COLOR, "COURTESY OF DREAMWORKS RECORDS", 1.0f, 1.0f },
    { 86000, 92000, 280, 100, TITLE_COLOR, "VOICE TALENT", 1.0f, 1.5f },
    { 86100, 92100, 280, 130, NAME_COLOR, "GARRICK HAGON", 1.0f, 1.0f },
    { 86150, 92150, 280, 150, NAME_COLOR, "JULES DE JONGH", 1.0f, 1.0f },
    { 86200, 92200, 280, 170, NAME_COLOR, "TOM CLARKE-HILL", 1.0f, 1.0f },
    { 86250, 92250, 280, 190, NAME_COLOR, "JOANNE MCQUINN", 1.0f, 1.0f },
    { 86300, 92300, 280, 210, NAME_COLOR, "DAVID MENKIN", 1.0f, 1.0f },
    { 86350, 92350, 280, 230, NAME_COLOR, "SHELLEY ATKINSON", 1.0f, 1.0f },
    { 86400, 92400, 280, 250, NAME_COLOR, "ERIC MEYERS", 1.0f, 1.0f },
    { 86450, 92450, 280, 270, NAME_COLOR, "RUSSELL BENTLEY", 1.0f, 1.0f },
    { 86500, 92500, 280, 290, NAME_COLOR, "ELLEN VERENIECKS", 1.0f, 1.0f },
    { 89000, 95000, 100, 100, TITLE_COLOR, "THANKS TO", 1.0f, 1.5f },
    { 89100, 95100, 100, 130, NAME_COLOR, "GRETCHEN EICHINGER", 1.0f, 1.0f },
    { 89150, 95150, 100, 150, NAME_COLOR, "STEPHANIE BAGLEY", 1.0f, 1.0f },
    { 89200, 95200, 100, 170, NAME_COLOR, "DAVID COLLINS", 1.0f, 1.0f },
    { 89250, 95250, 100, 190, NAME_COLOR, "DEBORAH LENNARD", 1.0f, 1.0f },
    { 89300, 95300, 100, 210, NAME_COLOR, "ROBERT NASHAK", 1.0f, 1.0f },
    { 89350, 95350, 100, 230, NAME_COLOR, "ERIC HENDRICKSON", 1.0f, 1.0f },
    { 89400, 95400, 100, 250, NAME_COLOR, "DAREN CHENCINSKI", 1.0f, 1.0f },
    { 89450, 95450, 100, 270, NAME_COLOR, "SCOTT JENKINS", 1.0f, 1.0f },
    { 89500, 95500, 100, 290, NAME_COLOR, "ALAN LEWIS", 1.0f, 1.0f },
    { 89550, 95550, 100, 310, NAME_COLOR, "BRIAN SHIELDS", 1.0f, 1.0f },
    { 92000, 98000, 280, 100, TITLE_COLOR, "THANKS TO", 1.0f, 1.5f },
    { 92100, 98100, 280, 130, NAME_COLOR, "RICK FOX", 1.0f, 1.0f },
    { 92150, 98150, 280, 150, NAME_COLOR, "BARRY JAFRATO", 1.0f, 1.0f },
    { 92200, 98200, 280, 170, NAME_COLOR, "DAMIAN FINN", 1.0f, 1.0f },
    { 92250, 98250, 280, 190, NAME_COLOR, "SHAUN WHITE", 1.0f, 1.0f },
    { 92300, 98300, 280, 210, NAME_COLOR, "SIMON SMITH-WRIGHT", 1.0f, 1.0f },
    { 92350, 98350, 280, 230, NAME_COLOR, "ROD COUSENS", 1.0f, 1.0f },
    { 92400, 98400, 280, 250, NAME_COLOR, "GREG FISCHBACH", 1.0f, 1.0f },
    { 92450, 98450, 280, 270, NAME_COLOR, "DORIAN REHFIELD", 1.0f, 1.0f },
    { 92500, 98500, 280, 290, NAME_COLOR, "SIMON HOSKEN", 1.0f, 1.0f },
    { 92550, 98550, 280, 310, NAME_COLOR, "MATTHEW SCHLOSBERG", 1.0f, 1.0f },
    { 95000, 101000, 100, 100, TITLE_COLOR, "THANKS TO", 1.0f, 1.5f },
    { 95100, 101100, 100, 130, NAME_COLOR, "TARA SCHIRALDI", 1.0f, 1.0f },
    { 95150, 101150, 100, 150, NAME_COLOR, "LESLEY ZINN", 1.0f, 1.0f },
    { 95200, 101200, 100, 170, NAME_COLOR, "KATHLEEN BYRNE", 1.0f, 1.0f },
    { 95250, 101250, 100, 190, NAME_COLOR, "MARC METIS", 1.0f, 1.0f },
    { 95300, 101300, 100, 210, NAME_COLOR, "EVAN STEIN", 1.0f, 1.0f },
    { 95350, 101350, 100, 230, NAME_COLOR, "JAMES DIMA", 1.0f, 1.0f },
    { 95400, 101400, 100, 250, NAME_COLOR, "KEVIN DUPUY", 1.0f, 1.0f },
    { 95450, 101450, 100, 270, NAME_COLOR, "CHRISTIAN ROBER", 1.0f, 1.0f },
    { 95500, 101500, 100, 290, NAME_COLOR, "HARVEY ELLIOTT", 1.0f, 1.0f }
};

sHouse g_house = { { { 0.0f } } };

static u32 startTime = 0;                   // of the credits
static u32 numDemos = 0;
int g_areButtonsReleased;                   // nobody has held a button since the credits began

/* Draws the credits, from the first again after the last. Each line comes and goes, with a shadow. It also
   moves g_game.time on, by FRAME_TIME. */
void Credits_Draw(u32 time) {
    u32 i;

    time = (time - startTime) % g_credits[ARRAY_COUNT(g_credits) - 1].end;
    i = 0;
    while (i < ARRAY_COUNT(g_credits) && g_credits[i].start < time) {
        sCredit *credit = &g_credits[i];

        if (time < credit->end) {
            f32 shown = (f32)(time - credit->start) / (f32)(credit->end - credit->start);
            f32 sine = Angle_Sin(shown * 32768.0f);
            u8 alpha = sine * sine * sine * credit->alpha;
            // sic: the green and the blue change places
            u32 color = Color_FromBytes(alpha, credit->red, credit->blue, credit->green);

            Game_SetFont(CREDITS_FONT, credit->width, credit->height);
            Fnt_SetLetterSpacing(4);
            Fnt_SetColor(color & 0xFF000000);
            Fnt_SetPos(credit->x + 1, credit->y + 1);
            Fnt_DrawLine(credit->text);
            Fnt_SetColor(color);
            Fnt_SetPos(credit->x - 1, credit->y - 1);
            Fnt_DrawLine(credit->text);
        }
        i++;
    }
    g_game.time += FRAME_TIME;
}

static void Credits_Quit(void) {
    Hud_Hide(HUD_FADE);
    VB_Game_SetMode(GAME_FRONT_END);
}

/* Any button ends the credits. */
void Credits_Update(void) {
    Controls_ReadAll();
    if (g_areButtonsReleased) {
        if (gAllPads.held) {
            Hud_SetOnDark(Credits_Quit);
            Hud_Show(HUD_FADE);
        }
    } else if (!gAllPads.held) {
        g_areButtonsReleased = TRUE;
    }
}

/* Unloads the level and the menus, loads the level of the credits and starts them, in the mode GAME_DEMO.
   `time` has to be of the clock that Credits_Draw() gets, g_game.systemTime. All four players are absent. */
void Credits_Start(int time) {
    u32 i;

    g_ballsToLoad[0] = g_ballNames[4];
    g_ballsToLoad[1] = NULL;
    startTime = time;
    g_areButtonsReleased = FALSE;
    Rdr_BlockUntilIdle();
    Snd_StopAll();
    Snd_Update(TRUE);
    Cameras_ForgetPrevious();
    VB_Crowd_Clear();
    Feck_Unload();
    VB_Res_UnLoadFiles();
    Umpire_SetPresent();
    g_playersToLoad[0] = NULL;
    g_umpireToLoad = g_umpireNames[0];
    g_setup.type = SETUP_CREDITS;
    g_setup.levelArchive = LEVEL_CREDITS;
    g_setup.location = LEVEL_CREDITS;
    Sound_Load(LEVEL_CREDITS, SOUND_LOAD_ALL);
    LoadScreen_Set(LOAD_SCREEN_TEXT);
    VB_Res_LoadFiles(g_levelNames[g_setup.levelArchive], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad,
                     g_umpireToLoad, NULL, NULL, 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Wipe_Reset();
    g_game.shown = GAME_SHOWS_SAND;
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    VB_Plyr_Init();
    Music_SetChoices(g_setup.levelArchive);
    Music_Set(MUSIC_HOUSE_INTRO, g_setup.levelArchive);
    Sway_SetTime(g_game.systemTime);
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (!(g_players[i].flags & PLAYER_COMPUTER)) {
            g_players[i].flags |= PLAYER_COMPUTER;
        }
    }
    PauseMenu_AllowRestart(FALSE);
    VB_Game_StoreState(&g_snapshot);
    VB_Game_SetMode(GAME_DEMO);
    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectFileAfterWipe("cam_flyby", FILM_PLACE, 0);
    PauseMenu_AllowRestart(FALSE);
    VB_Game_StoreState(&g_snapshot);
    VB_Game_SetMode(GAME_DEMO);
}

/* Chooses four different players, each with an outfit that he may wear. A search starts at a random number
   and goes on to the next one that is in the set; an empty set gives the number itself. A character with only
   outfits from DEMO_OUTFITS on would never end it. */
static inline void Demo_ChoosePlayers(void) {
    u32 characters = g_setup.characters;
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        u32 n;                              // where the search is, in the characters and then in the outfits
        u32 character;
        u16 outfits;

        n = Random_GetRange(0, DEMO_CHARACTERS - 1);
        while ((~characters & (1 << n)) && characters) {
            n = (n + 1) % 32;
        }
        character = n;
        g_playersToLoad[i] = g_playerNames[character];
        characters &= ~(1 << character);
        outfits = g_setup.outfits[character];
        n = Random_GetRange(0, DEMO_OUTFITS - 1);
        while ((~outfits & (1 << n)) && outfits) {
            n = (n + 1) % DEMO_OUTFITS;
        }
        g_outfitsToLoad[i] = n;
    }
}

/* Starts a match that the computer plays, on one beach of three and with any players. */
void Demo_Start(void) {
    u32 choice;
    u32 level;
    u32 i;

    numDemos++;
    choice = numDemos % 3;
    switch (choice) {
        case 0:
            level = 1;
            break;
        case 1:
            level = 3;
            break;
        case 2:
        default:
            level = 7;
            break;
    }
    g_ballsToLoad[0] = g_ballNames[4];
    g_ballsToLoad[1] = NULL;
    Rdr_BlockUntilIdle();
    Snd_StopAll();
    Snd_Update(TRUE);
    Cameras_ForgetPrevious();
    VB_Crowd_Clear();
    VB_Res_UnLoadFiles();
    Demo_ChoosePlayers();
    Umpire_SetPresent();
    g_umpireToLoad = g_umpireNames[g_setup.umpire];
    g_setup.levelArchive = level;
    Sound_Load(level, SOUND_LOAD_ALL);
    LoadScreen_Set(LOAD_SCREEN_PLAIN);
    VB_Res_LoadFiles(g_levelNames[level], g_playersToLoad, g_outfitsToLoad, g_ballsToLoad, g_umpireToLoad,
                     NULL, NULL, 0);
    Feck_Load("Feck\\Pause.dat", "Feck\\TxPause.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Wipe_Reset();
    Sway_SetTime(g_game.systemTime);
    if (level != LEVEL_ICE_COURT) {
        g_game.shown |= GAME_SHOWS_SAND;
    } else {
        g_game.shown &= ~GAME_SHOWS_SAND;
    }
    g_game.shown |= GAME_SHOWS_NET;
    Sand_Load();
    g_setup.demoFlags = 4;
    if (numDemos & 1) {
        g_setup.demoFlags = 5;
    }
    g_game.gameMode = &g_matchMode;
    g_game.gameMode->init();
    VB_FXInit(1, g_game.time);
    Player_SetPresent(&g_players[0]);
    Player_SetPresent(&g_players[1]);
    Player_SetPresent(&g_players[2]);
    Player_SetPresent(&g_players[3]);
    VB_Plyr_Init();
    Music_SetChoices(g_setup.levelArchive);
    Music_Set(MUSIC_LEVEL, g_setup.levelArchive);
    Sway_SetTime(g_game.systemTime);
    for (i = 0; i < MAX_PLAYERS; i++) {
        g_players[i].flags |= PLAYER_COMPUTER;
    }
    g_match.pointsToWin[0] = 100;
    VB_Game_StoreState(&g_snapshot);
    VB_Game_SetMode(GAME_MATCH);
    g_setup.demoEndTime = g_game.systemTime + DEMO_LENGTH;
    if (g_setup.demoFlags & 1) {
        Fx_Set(FX_FLYBY);
    } else {
        Fx_Set(FX_NORMAL);
    }
}

// Keeps where the camera is as the place in front of a spot
#define HOUSE_SET_SPOT(spot, spotWidth, spotReach, parts)                   \
    {                                                                       \
        g_house.spotPos[spot] = gGameRdrCam.pos;                             \
        g_house.targets[spot].pos = gGameRdrCam.pos;                         \
        Quat_FromMat33(&g_house.spotRot[spot], &gGameRdrCam.rot);           \
        g_house.spotFov[spot] = g_gameCam->fov;                             \
        Vec3_Copy(&g_house.spotForward[spot], &gGameRdrCam.rot.rows[2]);     \
        g_house.targets[spot].width = (spotWidth);                          \
        g_house.targets[spot].reach = (spotReach);                          \
        g_house.spotParts[spot] = (parts);                                  \
    }

/* Unloads the level and the menus, loads the beach house and starts the camera that goes round it. A film for
   each spot is run first, to keep where the camera stands in front of it. The caller sets the mode,
   GAME_HOUSE. */
void House_Start(int time) {
    g_ballsToLoad[0] = g_ballNames[4];
    g_ballsToLoad[1] = NULL;
    g_switches.isOnCourt = 0;
    startTime = time;
    Rdr_BlockUntilIdle();
    Snd_StopAll();
    Snd_Update(TRUE);
    Cameras_ForgetPrevious();
    VB_Crowd_Clear();
    Feck_Unload();
    VB_Res_UnLoadFiles();
    Umpire_SetPresent();
    g_umpireToLoad = g_umpireNames[0];
    g_setup.type = SETUP_BEACH_HOUSE;
    g_setup.levelArchive = LEVEL_BEACH_HOUSE;
    g_setup.location = LEVEL_BEACH_HOUSE;
    Sound_Load(LEVEL_BEACH_HOUSE, SOUND_LOAD_ALL);
    LoadScreen_Set(LOAD_SCREEN_PLAIN);
    VB_Res_LoadFiles(g_levelNames[g_setup.levelArchive], NULL, g_outfitsToLoad, g_ballsToLoad, NULL, NULL,
                     NULL, 0);
    Feck_Load("Feck\\House.dat", "Feck\\TxHouse.all", "Feck\\DictsUS.all", NULL);
    g_FeckDrawImmediate = 0;
    Wipe_Reset();
    Player_SetAbsent(&g_players[0]);
    Player_SetAbsent(&g_players[1]);
    Player_SetAbsent(&g_players[2]);
    Player_SetAbsent(&g_players[3]);
    g_game.shown = GAME_SHOWS_SAND | GAME_SHOWS_NET;
    VB_Plyr_Init();
    Music_SetChoices(g_setup.levelArchive);
    Music_Set(MUSIC_HOUSE, g_setup.levelArchive);
    Sway_SetTime(g_game.systemTime);
    Controls_SetCameraPads(ALL_PADS);
    Wipe_SetKind(WIPE_NONE);
    g_house.progress = 0.0f;
    g_house.direction = 0;

    Cameras_SelectFileAfterWipe("cam_com", FILM_PLACE, 0);
    Cameras_Update(time, 0);
    Cameras_Apply();
    HOUSE_SET_SPOT(HOUSE_COMPUTER, 3.0f, 4.0f, 64);
    Cameras_SelectFileAfterWipe("cam_tv", FILM_PLACE, 0);
    Cameras_Update(time, 0);
    Cameras_Apply();
    HOUSE_SET_SPOT(HOUSE_TV, 1.5f, 6.0f, 4);
    Cameras_SelectFileAfterWipe("cam_cd", FILM_PLACE, 0);
    Cameras_Update(time, 0);
    Cameras_Apply();
    HOUSE_SET_SPOT(HOUSE_CD_PLAYER, 5.0f, 15.0f, 2);
    Cameras_SelectFileAfterWipe("cam_trophy", FILM_PLACE, 0);
    Cameras_Update(time, 0);
    Cameras_Apply();
    HOUSE_SET_SPOT(HOUSE_TROPHIES, 2.5f, 7.0f, 4);

    g_house.views[0].limit = 1.15f;
    g_house.views[0].parts = 2;
    g_house.views[1].limit = 1.18f;
    g_house.views[1].parts = 16;
    g_house.views[2].limit = 1.22f;
    g_house.views[2].parts = 4;
    g_house.views[3].limit = 1.25f;
    g_house.views[3].parts = 8;
    g_house.views[4].limit = 1.29f;
    g_house.views[4].parts = 32;
    g_house.views[5].limit = 1.32f;
    g_house.views[5].parts = 64;
    g_house.views[6].limit = 1.5f;
    g_house.views[6].parts = 1;

    Wipe_SetKind(WIPE_NONE);
    Cameras_SelectAfterWipe(CAMERA_HOUSE);
    PauseMenu_AllowRestart(FALSE);
    VB_Game_StoreState(&g_snapshot);
    VB_Hud_Clear(0);
    Hud_Show(HUD_HOUSE_BUTTONS);
    Hud_Show(HUD_START_EXIT);
    Hud_Hide(HUD_HOUSE_CONTROLS);
}

/* Returns how far a spot is, along the way that the camera looks; a negative number if it looks elsewhere. */
static f32 House_FindSpot(const sVec3 *pos, const sVec3 *forward, int spot) {
    if (g_house.spotParts[spot] & g_switches.houseParts) {
        sVec3 offset;
        f32 reachSquared = g_house.targets[spot].reach * g_house.targets[spot].reach;
        f32 widthSquared = g_house.targets[spot].width * g_house.targets[spot].width;
        f32 lengthSquared;

        Vec3_Subtract(&offset, &g_house.targets[spot].pos, pos);
        lengthSquared = Vec3_GetLengthSquared(&offset);
        if (lengthSquared < reachSquared) {
            f32 distance = Vec3_Dot(&offset, forward);

            if (distance > 0.0f && lengthSquared - distance * distance <= widthSquared) {
                return distance;
            }
        }
    }
    return -1.0f;
}

static int House_GetNearestSpot(const sVec3 *pos, const sVec3 *forward, int unused);
static void House_Quit(void);

/* Moves the camera: round the house, or to a spot and back. */
void House_Update(u32 time) {
    if (g_house.progress >= 1.0f) {
        Hud_Hide(HUD_HOUSE_BUTTONS);
        Hud_Hide(HUD_START_EXIT);
        Hud_Hide(HUD_HOUSE_CONTROLS);
        GameDraw_DrawHouse();
        Feck_Update();
    } else if (g_house.progress > 0.0f) {
        sVec3 fromVelocity;
        sVec3 toVelocity;
        sVec3 pos;
        sQuat rot;
        f32 t;
        f32 t2;
        f32 t3;
        f32 fromWeight;
        f32 toWeight;
        f32 fromVelocityWeight;
        f32 toVelocityWeight;

        if (g_house.direction > 0) {
            if (g_house.progress < 1.0f - HOUSE_SPEED) {
                g_house.progress += HOUSE_SPEED;
            } else {
                g_house.progress = 1.0f;
                g_house.direction = 0;
            }
        } else {
            if (g_house.progress > HOUSE_SPEED) {
                g_house.progress -= HOUSE_SPEED;
            } else {
                g_house.progress = 0.0f;
                g_house.direction = 0;
            }
        }
        Vec3_Subtract(&fromVelocity, &g_house.afterPos, &g_house.fromPos);
        Vec3_Subtract(&toVelocity, &g_house.beforePos, &g_house.toPos);
        Vec3_ScaleBy(&fromVelocity, 2.0f);
        Vec3_ScaleBy(&toVelocity, 2.0f);
        t = g_house.progress;
        t2 = t * t;
        t3 = t2 * t;
        fromWeight = 2.0f * t * t * t - 3.0f * t * t + 1.0f;
        toWeight = 3.0f * t * t - 2.0f * t * t * t;
        fromVelocityWeight = t3 - 2.0f * t * t + t;
        toVelocityWeight = t3 - t2;
        pos.x = g_house.fromPos.x * fromWeight + g_house.toPos.x * toWeight
                  + fromVelocity.x * fromVelocityWeight - toVelocity.x * toVelocityWeight;
        pos.y = g_house.fromPos.y * fromWeight + g_house.toPos.y * toWeight
                  + fromVelocity.y * fromVelocityWeight - toVelocity.y * toVelocityWeight;
        pos.z = g_house.fromPos.z * fromWeight + g_house.toPos.z * toWeight
                  + fromVelocity.z * fromVelocityWeight - toVelocity.z * toVelocityWeight;
        Quat_Slerp(&rot, &g_house.fromRot, &g_house.toRot, t);
        Mat33_FromQuat(&g_gameCam->rot, &rot);
        g_gameCam->fov = g_house.fromFov + (g_house.toFov - g_house.fromFov) * t;
        Camera_SetTransform(&gGameRdrCam, &g_gameCam->rot, &pos);
        Camera_SetLens(&gGameRdrCam, 0.01f, 1200.0f, g_gameCam->fov, g_gameCam->fov);
        GameDraw_DrawHouse();
    } else {
        u32 i = 0;
        f32 position;
        int spot;

        Controls_ReadAll();
        Controls_ReadCameraPads();
        Cameras_Update(time, FRAME_TIME);
        Hud_Show(HUD_HOUSE_BUTTONS);
        Hud_Show(HUD_START_EXIT);
        position = g_gameCam->anim.fov->keys[(u32)g_gameCam->anim.fov->ctrl->position];
        while (g_house.views[i].limit < position && i < NUM_HOUSE_VIEWS) {
            i++;
        }
        g_switches.houseParts = g_house.views[i].parts;
        spot = House_GetNearestSpot(&g_gameCam->eye.pos, &g_gameCam->rot.rows[2], 0);
        if (spot == HOUSE_TROPHIES) {
            int frame = g_gameCam->anim.pos->ctrl->key;

            if (frame >= 615 && frame < 708) {
                spot = -1;
            }
        }
        if (spot >= 0) {
            if (g_house.markAlpha < 255 - MARK_FADE) {
                g_house.markAlpha += MARK_FADE;
            } else {
                g_house.markAlpha = 255;
            }
            if (Controls_IsHeld(&gAllPads, BUTTON_CROSS)) {
                switch (spot) {
                    case HOUSE_COMPUTER:
                        Feck_OpenScreen(HOUSE_SCREEN_COMPUTER);
                        Menu_SetPads(ALL_PADS);
                        Snd_PlaySound(HOUSE_SOUNDS, HOUSE_SOUND_COMPUTER);
                        break;
                    case HOUSE_TV:
                        Feck_OpenScreen(HOUSE_SCREEN_TV);
                        Menu_SetPads(ALL_PADS);
                        Snd_PlaySound(HOUSE_SOUNDS, HOUSE_SOUND_TV);
                        break;
                    case HOUSE_CD_PLAYER:
                        Feck_OpenScreen(HOUSE_SCREEN_CD_PLAYER);
                        Menu_SetPads(ALL_PADS);
                        Snd_PlaySound(HOUSE_SOUNDS, HOUSE_SOUND_CD_PLAYER);
                        break;
                    case HOUSE_TROPHIES:
                        Feck_OpenScreen(HOUSE_SCREEN_TROPHIES);
                        Menu_SetPads(ALL_PADS);
                        break;
                }
                g_house.spot = spot;
                g_house.direction = 1;
                g_house.progress = HOUSE_SPEED;
                g_house.fromFov = g_gameCam->fov;
                g_house.toFov = g_house.spotFov[spot];
                Vec3_Copy(&g_house.fromPos, &gGameRdrCam.pos);
                Vec3_Copy(&g_house.toPos, &g_house.spotPos[spot]);
                Quat_FromMat33(&g_house.fromRot, &gGameRdrCam.rot);
                Quat_Copy(&g_house.toRot, &g_house.spotRot[spot]);
                // The way is a curve, steered by a point behind its start and one beyond its end. Sic: above,
                // the one beyond the end steers the start, and the one behind the start steers the end. A
                // length of 1 leaves no instruction. The registers of the retail code show that something was
                // done to all of afterPos here; the scale of beforePos makes no difference to the code, and
                // is here because the two are made alike
                Vec3_Copy(&g_house.beforePos, &gGameRdrCam.rot.rows[2]);
                Vec3_ScaleBy(&g_house.beforePos, WAY_END_LENGTH);
                Vec3_Subtract(&g_house.beforePos, &gGameRdrCam.pos, &g_house.beforePos);
                Vec3_Copy(&g_house.afterPos, &g_house.spotForward[spot]);
                Vec3_ScaleBy(&g_house.afterPos, WAY_END_LENGTH);
                Vec3_Offset(&g_house.afterPos, &g_house.spotPos[spot]);
            }
        } else if (g_house.markAlpha >= MARK_FADE) {
            g_house.markAlpha -= MARK_FADE;
        } else {
            g_house.markAlpha = 0;
        }
        if (Controls_IsHeld(&gAllPads, BUTTON_START)) {
            Hud_SetOnDark(House_Quit);
            Hud_Show(HUD_FADE);
        }
        if (Controls_WasPressed(&gAllPads, BUTTON_CIRCLE)) {
            Hud_Toggle(HUD_HOUSE_CONTROLS);
        }
        {
            f32 alpha = g_house.markAlpha;

            if (alpha > 0.0f) {
                Hud_SetInteractAlpha(alpha * (1.0f - g_house.progress));
            }
        }
        g_game.fwdTime += FRAME_TIME;
        g_game.time += FRAME_TIME;
        Sway_Update(g_game.fwdTime, g_game.time);
        AnimObjects_Update(gVBResMgr.animObjects, gVBNumPathAnim, g_game.time);
        Cameras_Apply();
        GameDraw_DrawHouse();
    }
}

static void House_Quit(void) {
    VB_Game_SetMode(GAME_FRONT_END);
    Hud_Hide(HUD_FADE);
}

/* Returns the nearest spot that a camera at `pos` looks at, HOUSE_..., or -1 if there is none. Only the spots
   in the parts of the house that are seen now count. */
static int House_GetNearestSpot(const sVec3 *pos, const sVec3 *forward, int unused) {
    int nearest = -1;
    f32 nearestDistance = 10000.0f;
    u32 i;

    for (i = 0; i < NUM_HOUSE_SPOTS; i++) {
        f32 distance = House_FindSpot(pos, forward, i);

        if (distance > 0.0f && distance < nearestDistance) {
            nearestDistance = distance;
            nearest = i;
        }
    }
    return nearest;
}

/* Returns the spot that comes after a moment of the way round the house, or before it. */
int House_GetNextSpot(int time, int isForward) {
    if (isForward) {
        if (time < TIME_TROPHIES) {
            return HOUSE_TROPHIES;
        }
        if (time < TIME_TV) {
            return HOUSE_TV;
        }
        if (time < TIME_CD_PLAYER) {
            return HOUSE_CD_PLAYER;
        }
        if (time < TIME_COMPUTER) {
            return HOUSE_COMPUTER;
        }
        return HOUSE_TROPHIES;
    }
    if (time > TIME_COMPUTER) {
        return HOUSE_COMPUTER;
    }
    if (time > TIME_CD_PLAYER) {
        return HOUSE_CD_PLAYER;
    }
    if (time > TIME_TV) {
        return HOUSE_TV;
    }
    if (time > TIME_TROPHIES) {
        return HOUSE_TROPHIES;
    }
    return HOUSE_COMPUTER;
}

/* Starts the way of the camera back from the spot where it is, with a sound except at the trophies. */
void House_LeaveSpot(void) {
    g_house.progress = 1.0f - HOUSE_SPEED;
    g_house.direction = -1;
    switch (g_house.spot) {
        case HOUSE_COMPUTER:
            Snd_PlaySound(HOUSE_SOUNDS, HOUSE_SOUND_LEAVE_COMPUTER);
            break;
        case HOUSE_TV:
            Snd_PlaySound(HOUSE_SOUNDS, HOUSE_SOUND_LEAVE_TV);
            break;
        case HOUSE_CD_PLAYER:
            Snd_PlaySound(HOUSE_SOUNDS, HOUSE_SOUND_CD_PLAYER);
            break;
    }
}
