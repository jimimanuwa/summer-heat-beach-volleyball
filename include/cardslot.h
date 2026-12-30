// cardslot.h -- the saved file of the game: one block of settings followed by a few saved games

#ifndef CARDSLOT_H
#define CARDSLOT_H

#include "common.h"
#include "mcard.h"

// The prefix and the names SaveGame, SaveConfig, Load and FindSavedGame are from the unit's error strings.
// Every other name is invented.

#define CARDSLOT_PORTS      1
#define CARDSLOT_GAMES      5

// A saved game
typedef struct {
    int  id;                        // random; zero in an unused slot
    char name[16];
    u8   data[908];                 // the caller's
} sSavedGame;

// The settings that all the saved games share
typedef struct {
    int slot;                       // saved game last written
    u8  data[1500];                 // the caller's
} sSavedConfig;

typedef struct {
    int        initialised;
    int        configSize;
    int        gameSize;
    u32        numGames;
    int        size;                // configSize + numGames * gameSize
    u8        *buffer;              // contents of the file: the settings, then the games
    int        status[CARDSLOT_PORTS];  // of each card: MCARD_OK, MCARD_UNUSABLE...; zero until it is known
    int        port;                // card being looked at
    int        looking;             // MCard_GetInfo() is in progress
    sMCardFile file;
} sCardSlot;

extern sCardSlot g_cardSlot;

//
// cardslot.c
//
void        CardSlot_Init(int configSize, int gameSize, int numGames);
void        CardSlot_Shutdown(void);
int         CardSlot_Poll(void);                // result of the command in progress, or zero
int         CardSlot_GetCardStatus(int port);   // looks at the card over and over; to be called every frame
void        CardSlot_FinishLooking(void);       // so that another command can start
int         CardSlot_HasSpace(int port);
void        CardSlot_ClearBuffer(void);

// Each of these starts a command, to be followed with CardSlot_Poll()
int         CardSlot_Delete(int port);
int         CardSlot_FindSavedGame(int port);
int         CardSlot_Format(int port);
int         CardSlot_Unformat(int port);
int         CardSlot_SaveGameWait(int port, int slot, const void *game);
int         CardSlot_SaveGame(int port, int slot, const void *game, const void *config, int dataOnly);
int         CardSlot_Load(int port);
int         CardSlot_SaveConfig(int port, const void *config);

// What CardSlot_Load() has read
int         CardSlot_ReadGame(int port, int slot, void *game);
sSavedGame *CardSlot_GetGame(int port, int slot, int unkArg2);
int         CardSlot_LoadGame(int port, int slot, void *game);
int         CardSlot_GetGameId(int port, int slot);
int         CardSlot_LoadConfig(int port, void *config);

#endif
