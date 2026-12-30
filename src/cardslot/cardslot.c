// cardslot.c -- the saved file of the game, kept in a buffer and moved to and from a memory card

#include "common.h"
#include "cardslot.h"
#include "libc.h"
#include "mcard.h"
#include "mem.h"

#define GAME_ID             "BASLUS-20634"
#define FILE_KB             74          // the icon files, the saved file and their directory

sCardSlot g_cardSlot = { 0 };

/* Allocates the buffer (invented name). */
void CardSlot_Init(int configSize, int gameSize, int numGames) {
    sCardSlot *cardSlot = &g_cardSlot;
    u32 i;

    cardSlot->initialised = TRUE;
    cardSlot->configSize = configSize;
    cardSlot->gameSize = gameSize;
    cardSlot->numGames = numGames;
    cardSlot->size = gameSize * numGames + configSize;
    for (i = 0; i < CARDSLOT_PORTS; i++) {
        cardSlot->status[i] = 0;
    }
    cardSlot->looking = FALSE;
    cardSlot->port = 0;
    cardSlot->buffer = NULL;
    cardSlot->buffer = Mem_Malloc(cardSlot->size + MCARD_CHECKSUM_SIZE, "Card Slot Buffer");
    memset(cardSlot->buffer, 0, cardSlot->size + MCARD_CHECKSUM_SIZE);
}

/* Releases the buffer (invented name). BUG: it came from Mem_Malloc(), not from malloc(). */
void CardSlot_Shutdown(void) {
    free(g_cardSlot.buffer);
    g_cardSlot.initialised = FALSE;
}

/* Starts deleting the saved file (invented name). If it could not, it returns 0, and not MCARD_FAILED. */
int CardSlot_Delete(int port) {
    sCardSlot *cardSlot = &g_cardSlot;
    sMCardFile *file = &cardSlot->file;

    CardSlot_FinishLooking();
    file->port = port;
    file->data = NULL;
    file->dataSize = 0;
    file->name[0] = '\0';
    file->dir[0] = '\0';
    strcat(file->name, GAME_ID);
    strcat(file->dir, GAME_ID);
    return MCard_Delete(file, NULL);
}

/* Empties the settings and every saved game (invented name). */
void CardSlot_ClearBuffer(void) {
    memset(g_cardSlot.buffer, 0, g_cardSlot.size);
}

/* Returns the result of the current command, or zero while it runs (invented name). */
int CardSlot_Poll(void) {
    int result;

    if (!MCard_Poll(&result)) {
        result = 0;
    }
    return result;
}

/* Starts looking at a card, or files its status if that has ended; returns the status (invented name). */
int CardSlot_GetCardStatus(int port) {
    sCardSlot *cardSlot = &g_cardSlot;
    int result;

    if (cardSlot->looking) {
        if (MCard_Poll(&result)) {
            cardSlot->status[cardSlot->port] = result;
            cardSlot->looking = FALSE;
        }
    } else {
        cardSlot->port = port;
        if (MCard_GetInfo(port, NULL)) {
            cardSlot->looking = TRUE;
            cardSlot->status[cardSlot->port] = 0;
        }
    }
    return cardSlot->status[port];
}

/* Starts finding out whether a card holds the saved file. */
int CardSlot_FindSavedGame(int port) {
    sCardSlot *cardSlot = &g_cardSlot;
    sMCardFile *file;

    CardSlot_FinishLooking();
    file = &cardSlot->file;
    file->port = port;
    file->data = cardSlot->buffer;
    file->dataSize = cardSlot->size;
    strcpy(file->dir, GAME_ID);
    strcpy(file->name, GAME_ID);
    if (MCard_FindFile(file, NULL)) {
        return MCARD_OK;
    }
    printf("CardSlot: FindSavedGame Coundn't Start\n");
    return MCARD_FAILED;
}

/* Returns nonzero if the saved file would fit in a card (invented name). */
int CardSlot_HasSpace(int port) {
    if (g_mcard.card[port].free > FILE_KB) {
        return TRUE;
    }
    return FALSE;
}

/* Starts formatting a card (invented name). */
int CardSlot_Format(int port) {
    CardSlot_FinishLooking();
    if (MCard_Format(port, NULL)) {
        return MCARD_OK;
    }
    return MCARD_FAILED;
}

/* Starts removing the format of a card (invented name). */
int CardSlot_Unformat(int port) {
    CardSlot_FinishLooking();
    if (MCard_Unformat(port, NULL)) {
        return MCARD_OK;
    }
    return MCARD_FAILED;
}

/* Copies a saved game out of the buffer (invented name). Nothing calls it. */
int CardSlot_ReadGame(int port, int slot, void *game) {
    memcpy(game, &g_cardSlot.buffer[slot * g_cardSlot.gameSize + g_cardSlot.configSize], g_cardSlot.gameSize);
    return MCARD_OK;
}

/* Returns a saved game in the buffer (invented name). */
sSavedGame *CardSlot_GetGame(int port, int slot, int unkArg2) {
    return (sSavedGame *)&g_cardSlot.buffer[slot * g_cardSlot.gameSize + g_cardSlot.configSize];
}

/* Starts saving a game, after finding out whether the file exists (invented name). Nothing calls it. */
int CardSlot_SaveGameWait(int port, int slot, const void *game) {
    sCardSlot *cardSlot = &g_cardSlot;
    sMCardFile *file = &cardSlot->file;
    int result;

    CardSlot_FinishLooking();
    memcpy(&cardSlot->buffer[slot * cardSlot->gameSize + cardSlot->configSize], game, cardSlot->gameSize);
    file->port = port;
    file->data = cardSlot->buffer;
    file->dataSize = cardSlot->size;
    if (CardSlot_FindSavedGame(port) == MCARD_FAILED) {
        file->dataOnly = FALSE;
        return MCARD_FAILED;
    }
    do {
        result = CardSlot_Poll();
    } while (!result);
    if (result == MCARD_OK) {
        file->dataOnly = TRUE;
    } else {
        file->dataOnly = FALSE;
    }
    strcpy(file->dir, GAME_ID);
    strcpy(file->name, GAME_ID);
    if (MCard_Save(file, NULL)) {
        return MCARD_OK;
    }
    printf("CardSlot: SaveGame Couldn't Start \n");
    return MCARD_FAILED;
}

/* Starts saving a game, the settings, or both. `dataOnly` is for a file that exists: its icons are kept. */
int CardSlot_SaveGame(int port, int slot, const void *game, const void *config, int dataOnly) {
    sCardSlot *cardSlot = &g_cardSlot;
    sMCardFile *file;
    u8 *dest;

    CardSlot_FinishLooking();
    if (config) {
        memcpy(cardSlot->buffer, config, cardSlot->configSize);
    }
    dest = &cardSlot->buffer[slot * cardSlot->gameSize + cardSlot->configSize];
    if (game) {
        memcpy(dest, game, cardSlot->gameSize);
    }
    file = &cardSlot->file;
    file->port = port;
    file->data = cardSlot->buffer;
    file->dataSize = cardSlot->size;
    file->dataOnly = dataOnly;
    strcpy(file->dir, GAME_ID);
    strcpy(file->name, GAME_ID);
    if (MCard_Save(file, NULL)) {
        return MCARD_OK;
    }
    printf("CardSlot: SaveGame Couldn't Start \n");
    return MCARD_FAILED;
}

/* Starts reading the saved file into the buffer. */
int CardSlot_Load(int port) {
    sCardSlot *cardSlot = &g_cardSlot;
    sMCardFile *file;

    CardSlot_FinishLooking();
    file = &cardSlot->file;
    file->port = port;
    file->data = cardSlot->buffer;
    file->dataSize = cardSlot->size;
    strcpy(file->dir, GAME_ID);
    strcpy(file->name, GAME_ID);
    if (MCard_Load(file, NULL)) {
        return MCARD_OK;
    }
    printf("CardSlot: Load Coundn't Start \n");
    return MCARD_FAILED;
}

/* Copies a saved game out of the buffer, like CardSlot_ReadGame() (invented name). Nothing calls it. */
int CardSlot_LoadGame(int port, int slot, void *game) {
    memcpy(game, &g_cardSlot.buffer[slot * g_cardSlot.gameSize + g_cardSlot.configSize], g_cardSlot.gameSize);
    return MCARD_OK;
}

/* Returns the id of a saved game, zero if the slot is unused (invented name). Nothing calls it. */
int CardSlot_GetGameId(int port, int slot) {
    return ((sSavedGame *)&g_cardSlot.buffer[slot * g_cardSlot.gameSize + g_cardSlot.configSize])->id;
}

/* Starts saving the settings with the games that the buffer has. `dataOnly` stays as the last save left it.
   Nothing calls it. */
int CardSlot_SaveConfig(int port, const void *config) {
    sCardSlot *cardSlot = &g_cardSlot;
    sMCardFile *file;

    CardSlot_FinishLooking();
    memcpy(cardSlot->buffer, config, cardSlot->configSize);
    file = &cardSlot->file;
    file->port = port;
    file->data = cardSlot->buffer;
    file->dataSize = cardSlot->size;
    strcpy(file->dir, GAME_ID);
    strcpy(file->name, GAME_ID);
    if (MCard_Save(file, NULL)) {
        return MCARD_OK;
    }
    printf("CardSlot: SaveConfig Coundn't Start\n");
    return MCARD_FAILED;
}

/* Copies the settings out of the buffer (invented name). */
int CardSlot_LoadConfig(int port, void *config) {
    memcpy(config, g_cardSlot.buffer, g_cardSlot.configSize);
    return MCARD_OK;
}

/* Waits for the MCard_GetInfo() in progress, if any, so that another command can start (invented name). */
void CardSlot_FinishLooking(void) {
    sCardSlot *cardSlot = &g_cardSlot;
    int result;

    if (cardSlot->looking) {
        while (!MCard_Poll(&result)) {
        }
        cardSlot->looking = FALSE;
    }
}
