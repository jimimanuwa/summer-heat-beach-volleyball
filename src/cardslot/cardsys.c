// cardsys.c -- front end of the memory card: checks, questions and messages around each save or load
//
// CardSys_Start() begins an operation and CardSys_Update() takes it from state to state. What the player sees
// is in `message`, `crossText` and `triangleText`. Every function name here is invented.

#include "common.h"
#include "cardslot.h"
#include "cardsys.h"
#include "libc.h"
#include "mcard.h"
#include "mem.h"
#include "menu.h"
#include "snd.h"
#include "timer.h"
#include "sdk/libgraph.h"
#include "sdk/libmc.h"

#define WAIT_FRAMES         3           // the status of the card is ignored for this long at first
#define MESSAGE_TIME        1200        // shortest time, in milliseconds, that a message stays
#define SYNC_POLL           1           // sceMcSync() mode
#define MENU_BANK           0           // of sounds
#define LAST_FILE_ERROR     (-9)        // sceMcGetDir() results below this one are faults of the card

// Seconds, minutes and hour of a sceMcStDateTime, read as one word. A file made at midnight looks like none.
#define HAS_TIME(date)      (*(int *)&(date) != 0)

// Nothing reads these two tables. They are older than CARDSYS_OTHER_CARD_Q and CARDSYS_OP_AUTOSAVE.
const char *g_cardSysStateNames[] = {
    "IDLE",
    "CHECKING CARD",
    "CHECKING SPACE",
    "FORMAT Q",
    "FORMAT CONFIRM",
    "FORMATTING",
    "UNFORMATTING",
    "DELETE Q",
    "DELETING",
    "SAVING",
    "LOADING",
    "FIND FILE",
    "CHOOSE FILE",
    "OVERWRITE CONFIRM"
};

const char *g_cardSysOperationNames[] = {
    "SAVE",
    "LOAD",
    "FIND FILE",
    "UNFORMAT",
    "FORMAT",
    "DELETE"
};

sCardSys g_cardSys = { 0 };

static void CardSys_RequestState(eCardSysState state);

/* Starts the memory card modules. */
void CardSys_Init(void) {
    sCardSys *cardSys = &g_cardSys;

    memset(cardSys, 0, sizeof(*cardSys));
    cardSys->initialised = TRUE;
    cardSys->lastMessage = CARDSYS_TEXT_INVALID;
    Mem_SetHeap(gMemSmallHeap);
    MCard_Init();
    CardSlot_Init(sizeof(sSavedConfig), sizeof(sSavedGame), CARDSLOT_GAMES);
    cardSys->outcome = 0;
    cardSys->fileKnown = FALSE;
}

/* Stops the memory card modules. Nothing calls it. */
void CardSys_Shutdown(void) {
    g_cardSys.initialised = FALSE;
    CardSlot_Shutdown();
    MCard_Shutdown();
}

/* Asks for a state, which CardSys_Update() enters. */
static void CardSys_RequestState(eCardSysState state) {
    g_cardSys.requested = state;
}

/* Enters a state and starts its command; returns zero if the last message has to stay longer. */
int CardSys_SetState(eCardSysState state) {
    sCardSys *cardSys = &g_cardSys;
    u32 now = Timer_GetTime();
    int id;
    u32 i;

    if (cardSys->previous != CARDSYS_DELETE_Q && cardSys->previous != CARDSYS_IDLE &&
        cardSys->previous != CARDSYS_FORMAT_Q && cardSys->previous != CARDSYS_CHOOSE_FILE &&
        cardSys->previous != CARDSYS_OVERWRITE_CONFIRM && cardSys->previous != CARDSYS_FORMAT_CONFIRM) {
        if (now < cardSys->messageTime + MESSAGE_TIME) {
            return FALSE;
        }
    }

    switch (state) {
    case CARDSYS_IDLE:
        break;

    case CARDSYS_CHECKING_CARD:
        cardSys->waitFrames = WAIT_FRAMES;
        cardSys->readingDir = FALSE;
        cardSys->cardReady = FALSE;
        break;

    case CARDSYS_FIND_FILE:
        if (CardSlot_FindSavedGame(0) != MCARD_OK) {
            cardSys->result = MCARD_FAILED;
            cardSys->outcome = CARDSYS_FAILED;
            state = CARDSYS_IDLE;
        }
        break;

    case CARDSYS_LOADING:
        if (CardSlot_Load(0) != MCARD_OK) {
            cardSys->result = MCARD_FAILED;
            cardSys->outcome = CARDSYS_FAILED;
            state = CARDSYS_IDLE;
        }
        break;

    case CARDSYS_SAVING:
        if (cardSys->slot == -1) {
            if (cardSys->fileExists && cardSys->game) {
                // Look for the game, and then for an unused slot. With neither, the player has to choose
                id = cardSys->game->id;
                while (cardSys->slot == -1) {
                    for (i = 0; i < g_cardSlot.numGames; i++) {
                        if (CardSlot_GetGame(0, i, 0)->id == id) {
                            cardSys->slot = i;
                            break;
                        }
                    }
                    if (cardSys->slot == -1) {
                        if (id == 0) {
                            cardSys->answer = 0;
                            state = CARDSYS_CHOOSE_FILE;
                            break;
                        }
                        id = 0;
                    }
                }
            } else {
                cardSys->slot = 0;
            }
        }
        if (cardSys->slot >= 0) {
            if (cardSys->game->id == 0) {
                cardSys->game->id = Timer_GetTime() * rand();
            }
            cardSys->config->slot = cardSys->slot;
            if (CardSlot_SaveGame(0, cardSys->slot, cardSys->game, cardSys->config, cardSys->fileExists) !=
                MCARD_OK) {
                cardSys->result = MCARD_FAILED;
                cardSys->outcome = CARDSYS_FAILED;
                state = CARDSYS_IDLE;
            }
        }
        break;

    case CARDSYS_FORMATTING:
        if (CardSlot_Format(0) != MCARD_OK) {
            cardSys->result = MCARD_UNFORMATTED;
            cardSys->outcome = CARDSYS_FAILED;
            state = CARDSYS_IDLE;
        }
        break;

    case CARDSYS_UNFORMATTING:
        if (CardSlot_Unformat(0) != MCARD_OK) {
            cardSys->result = MCARD_FAILED;
            cardSys->outcome = CARDSYS_FAILED;
            state = CARDSYS_IDLE;
        }
        break;

    case CARDSYS_DELETING:
        cardSys->fileExists = FALSE;
        CardSlot_ClearBuffer();
        if (CardSlot_Delete(0) != MCARD_OK) {
            cardSys->result = MCARD_FAILED;
            cardSys->outcome = CARDSYS_FAILED;
            state = CARDSYS_IDLE;
        }
        break;

    case CARDSYS_FORMAT_Q:
    case CARDSYS_FORMAT_CONFIRM:
    case CARDSYS_DELETE_Q:
    case CARDSYS_CHOOSE_FILE:
    case CARDSYS_OVERWRITE_CONFIRM:
    case CARDSYS_OTHER_CARD_Q:
        cardSys->answer = 0;
        break;

    default:
        break;
    }

    if (cardSys->state == CARDSYS_IDLE) {
        cardSys->previous = state;
    } else {
        cardSys->previous = cardSys->state;
    }
    cardSys->state = state;
    cardSys->requested = state;
    return TRUE;
}

/* Looks for the saved file, or for room for one, and waits for the outcome. Nothing calls it. */
int CardSys_FindFileWait(void) {
    sCardSys *cardSys = &g_cardSys;

    CardSys_Start(CARDSYS_OP_FIND_FILE, NULL, NULL);
    while (!CardSys_Update()) {
        Timer_Update();
        sceGsSyncV(0);
    }
    if (cardSys->outcome != CARDSYS_SUCCEEDED) {
        printf("[CARD] Memory Card INValid\n");
    }
    cardSys->booted = TRUE;
    return cardSys->outcome;
}

/* Begins an operation. Only the saves use `game` and `config`, and write the id and the slot to them. */
void CardSys_Start(eCardSysOperation operation, sSavedGame *game, sSavedConfig *config) {
    sCardSys *cardSys = &g_cardSys;

    cardSys->operation = operation;
    cardSys->autosave = operation == CARDSYS_OP_AUTOSAVE;
    cardSys->game = game;
    cardSys->config = config;
    cardSys->slot = -1;
    cardSys->fileExists = FALSE;
    cardSys->outcome = 0;
    cardSys->readingDir = FALSE;
    cardSys->cardReady = FALSE;
    cardSys->message = CARDSYS_TEXT_NONE;
    cardSys->crossText = CARDSYS_TEXT_NONE;
    cardSys->triangleText = CARDSYS_TEXT_NONE;
    cardSys->answer = 0;
    cardSys->messageTime = 0;
    CardSys_SetState(CARDSYS_CHECKING_CARD);
}

/* Chooses where the next save goes. Nothing calls it. */
void CardSys_SetSlot(int slot) {
    g_cardSys.slot = slot;
}

/* Waits for the player to dismiss the outcome. Starts again on request, and also if the card changes: after
   CARDSYS_OP_FIND_FILE, or while he may ask for it. */
static void CardSys_UpdateIdle(void) {
    sCardSys *cardSys = &g_cardSys;

    if ((g_menuInput.pressed & MENU_TRIANGLE) && cardSys->triangleText == CARDSYS_TEXT_RETRY) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        CardSys_Start(cardSys->operation, cardSys->game, cardSys->config);
    }
    if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        cardSys->crossText = CARDSYS_TEXT_NONE;
    }
    if (cardSys->triangleText != CARDSYS_TEXT_NONE || cardSys->operation == CARDSYS_OP_FIND_FILE) {
        CardSlot_GetCardStatus(0);
        if (cardSys->present != g_mcard.card[0].present) {
            CardSys_SetState(CARDSYS_CHECKING_CARD);
        }
    }
}

/* Looks at the card and at the directory of the game, and chooses the next state by what is there. */
static void CardSys_UpdateCheckingCard(void) {
    sCardSys *cardSys = &g_cardSys;
    int error;

    if (!cardSys->cardReady) {
        cardSys->result = CardSlot_GetCardStatus(0);
        if (--cardSys->waitFrames > 0) {
            cardSys->result = 0;
            return;
        }
        if (cardSys->result == 0) {
            return;
        }
        if (cardSys->result == MCARD_OK) {
            cardSys->cardReady = TRUE;
            cardSys->result = 0;
            return;
        }
        cardSys->readingDir = FALSE;
        memset(&g_mcard.card[0].dir._Create, 0, sizeof(sceMcStDateTime));
    } else if (!cardSys->readingDir) {
        CardSlot_FinishLooking();
        if (sceMcGetDir(0, 0, MCARD_GAME_DIR, 0, 1, &g_mcard.card[0].dir) >= 0) {
            cardSys->result = 0;
            cardSys->readingDir = TRUE;
            return;
        }
        memset(&g_mcard.card[0].dir._Create, 0, sizeof(sceMcStDateTime));
        cardSys->result = MCARD_FAILED;
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        return;
    } else {
        if (!sceMcSync(SYNC_POLL, NULL, &error)) {
            return;
        }
        if (error >= 0) {
            cardSys->result = MCARD_OK;
        } else if (error < LAST_FILE_ERROR) {
            cardSys->result = MCARD_UNUSABLE;
        } else if (error == sceMcResNoFormat) {
            cardSys->result = MCARD_UNFORMATTED;
        } else {
            cardSys->result = MCARD_FAILED;
        }
    }

    cardSys->present = cardSys->result != MCARD_UNUSABLE;
    switch (cardSys->operation) {
    case CARDSYS_OP_FORMAT:
        if (cardSys->result == MCARD_OK || cardSys->result == MCARD_UNK14 || cardSys->result == MCARD_UNK5 ||
            cardSys->result == MCARD_UNFORMATTED) {
            CardSys_RequestState(CARDSYS_FORMATTING);
        } else {
            cardSys->outcome = CARDSYS_FAILED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;

    case CARDSYS_OP_SAVE:
    case CARDSYS_OP_AUTOSAVE:
        if (cardSys->fileKnown && HAS_TIME(g_mcard.card[0].dir._Create) && HAS_TIME(cardSys->fileDate) &&
            cardSys->game && cardSys->game->id &&
            memcmp(&cardSys->fileDate, &g_mcard.card[0].dir._Create, sizeof(cardSys->fileDate))) {
            CardSys_RequestState(CARDSYS_OTHER_CARD_Q);
        } else if (cardSys->result == MCARD_OK) {
            CardSys_RequestState(CARDSYS_FIND_FILE);
        } else if (cardSys->result == MCARD_UNFORMATTED) {
            CardSys_RequestState(CARDSYS_FORMAT_Q);
        } else {
            cardSys->outcome = CARDSYS_FAILED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;

    case CARDSYS_OP_FIND_FILE:
        if (cardSys->result == MCARD_OK) {
            CardSys_RequestState(CARDSYS_FIND_FILE);
        } else if (cardSys->result == MCARD_UNFORMATTED) {
            cardSys->outcome = CARDSYS_SUCCEEDED;
            CardSys_RequestState(CARDSYS_IDLE);
            cardSys->result = MCARD_OK;
        } else {
            cardSys->outcome = CARDSYS_FAILED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;

    case CARDSYS_OP_LOAD:
    case CARDSYS_OP_DELETE:
        if (cardSys->result == MCARD_OK) {
            CardSys_RequestState(CARDSYS_FIND_FILE);
        } else if (cardSys->result == MCARD_UNUSABLE) {
            cardSys->outcome = CARDSYS_FAILED;
            CardSys_RequestState(CARDSYS_IDLE);
        } else {
            CardSys_RequestState(CARDSYS_IDLE);
            cardSys->outcome = CARDSYS_FAILED;
            cardSys->result = MCARD_NO_FILE;
        }
        break;

    case CARDSYS_OP_UNFORMAT:
        if (cardSys->result == MCARD_OK) {
            CardSys_RequestState(CARDSYS_UNFORMATTING);
        } else if (cardSys->result == MCARD_UNFORMATTED) {
            CardSys_RequestState(CARDSYS_IDLE);
            cardSys->outcome = CARDSYS_SUCCEEDED;
            cardSys->result = MCARD_OK;
        } else {
            cardSys->outcome = CARDSYS_FAILED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;
    }
}

/* Finds out whether the card holds the saved file. A save loads it first, to keep the other games. */
static void CardSys_UpdateFindFile(void) {
    sCardSys *cardSys = &g_cardSys;

    cardSys->result = CardSlot_Poll();
    cardSys->fileExists = FALSE;
    switch (cardSys->result) {
    case 0:
        break;

    case MCARD_OK:
        cardSys->fileExists = TRUE;
        // fall through
    case MCARD_NO_FILE:
        if (cardSys->operation == CARDSYS_OP_DELETE) {
            CardSlot_ClearBuffer();
            if (cardSys->fileExists) {
                CardSys_RequestState(CARDSYS_DELETE_Q);
            } else {
                CardSys_RequestState(CARDSYS_IDLE);
                cardSys->outcome = CARDSYS_FAILED;
            }
        } else if (cardSys->operation == CARDSYS_OP_FIND_FILE) {
            if (cardSys->fileExists) {
                CardSys_RequestState(CARDSYS_IDLE);
                cardSys->outcome = CARDSYS_SUCCEEDED;
            } else {
                CardSys_RequestState(CARDSYS_CHECKING_SPACE);
            }
        } else if (cardSys->operation == CARDSYS_OP_LOAD) {
            CardSlot_ClearBuffer();
            if (cardSys->fileExists) {
                CardSys_RequestState(CARDSYS_LOADING);
            } else {
                CardSys_RequestState(CARDSYS_IDLE);
                cardSys->outcome = CARDSYS_FAILED;
            }
        } else if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE) {
            CardSlot_ClearBuffer();
            if (cardSys->fileExists) {
                CardSys_RequestState(CARDSYS_LOADING);
            } else {
                CardSys_RequestState(CARDSYS_CHECKING_SPACE);
            }
        }
        break;

    default:
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        break;
    }
}

/* Finds out whether a new file would fit in the card. */
static void CardSys_UpdateCheckingSpace(void) {
    sCardSys *cardSys = &g_cardSys;

    if (CardSlot_HasSpace(0)) {
        cardSys->result = MCARD_OK;
    } else {
        cardSys->result = MCARD_NO_SPACE;
    }

    switch (cardSys->result) {
    case 0:
        break;

    case MCARD_OK:
        if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE) {
            CardSys_RequestState(CARDSYS_SAVING);
        } else {
            cardSys->outcome = CARDSYS_SUCCEEDED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;

    case MCARD_NO_SPACE:
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        break;

    default:
        printf("Space check failed\n");
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        break;
    }
}

/* Waits for a load; a corrupt file is replaced by the save that asked for it. */
static void CardSys_UpdateLoading(void) {
    sCardSys *cardSys = &g_cardSys;

    cardSys->result = CardSlot_Poll();
    switch (cardSys->result) {
    case 0:
        break;

    case MCARD_OK:
        if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE) {
            CardSys_RequestState(CARDSYS_SAVING);
        } else {
            cardSys->fileKnown = TRUE;
            memcpy(&cardSys->fileDate, &g_mcard.card[0].dir._Create, sizeof(cardSys->fileDate));
            cardSys->outcome = CARDSYS_SUCCEEDED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;

    case MCARD_CORRUPT:
        if (cardSys->operation == CARDSYS_OP_LOAD) {
            cardSys->outcome = CARDSYS_FAILED;
            CardSys_RequestState(CARDSYS_IDLE);
        } else {
            CardSys_RequestState(CARDSYS_DELETING);
        }
        break;

    default:
        printf("Loading Failed\n");
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        break;
    }
}

/* Waits for a save, and remembers the date of its file. */
static void CardSys_UpdateSaving(void) {
    sCardSys *cardSys = &g_cardSys;

    cardSys->result = CardSlot_Poll();
    switch (cardSys->result) {
    case 0:
        break;

    case MCARD_OK:
        cardSys->fileKnown = TRUE;
        memcpy(&cardSys->fileDate, &g_mcard.card[0].dir._Create, sizeof(cardSys->fileDate));
        cardSys->outcome = CARDSYS_SUCCEEDED;
        CardSys_RequestState(CARDSYS_IDLE);
        break;

    default:
        printf("Saving Failed\n");
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        break;
    }
}

/* Asks whether to save to a card that is not the one last loaded from or saved to. */
static void CardSys_UpdateOtherCardQ(void) {
    sCardSys *cardSys = &g_cardSys;

    if (g_menuInput.pressed & MENU_TRIANGLE) {
        Snd_PlaySound(MENU_BANK, SND_MENU_BACK);
        cardSys->answer = CARDSYS_NO;
    } else if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->answer = CARDSYS_YES;
    }

    if (cardSys->answer == CARDSYS_NO) {
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        cardSys->result = MCARD_FAILED;
    } else if (cardSys->answer == CARDSYS_YES) {
        cardSys->fileKnown = FALSE;
        CardSys_RequestState(CARDSYS_CHECKING_CARD);
    }

    CardSlot_GetCardStatus(0);
    if (cardSys->present != g_mcard.card[0].present) {
        CardSys_SetState(CARDSYS_CHECKING_CARD);
    }
}

/* Asks whether to format the card. The buttons are the other way round from the other questions. */
static void CardSys_UpdateFormatQ(void) {
    sCardSys *cardSys = &g_cardSys;

    if (g_menuInput.pressed & MENU_TRIANGLE) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->answer = CARDSYS_YES;
    } else if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_BACK);
        cardSys->answer = CARDSYS_NO;
    }

    if (cardSys->answer == CARDSYS_NO) {
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        cardSys->result = MCARD_UNFORMATTED;
    } else if (cardSys->answer == CARDSYS_YES) {
        CardSys_RequestState(CARDSYS_FORMAT_CONFIRM);
    }

    if (CardSlot_GetCardStatus(0) == MCARD_UNUSABLE) {
        CardSys_SetState(CARDSYS_CHECKING_CARD);
    }
}

/* Asks again whether to format the card. */
static void CardSys_UpdateFormatConfirm(void) {
    sCardSys *cardSys = &g_cardSys;

    if (g_menuInput.pressed & MENU_TRIANGLE) {
        Snd_PlaySound(MENU_BANK, SND_MENU_BACK);
        cardSys->answer = CARDSYS_NO;
    } else if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->answer = CARDSYS_YES;
    }

    if (cardSys->answer == CARDSYS_NO) {
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        cardSys->result = MCARD_UNFORMATTED;
    } else if (cardSys->answer == CARDSYS_YES) {
        cardSys->fileExists = FALSE;
        CardSlot_ClearBuffer();
        CardSys_RequestState(CARDSYS_FORMATTING);
    }

    if (CardSlot_GetCardStatus(0) == MCARD_UNUSABLE) {
        CardSys_SetState(CARDSYS_CHECKING_CARD);
    }
}

/* Waits for CARDSYS_FORMATTING or CARDSYS_UNFORMATTING. */
static void CardSys_UpdateFormatting(void) {
    sCardSys *cardSys = &g_cardSys;

    cardSys->result = CardSlot_Poll();
    switch (cardSys->result) {
    case 0:
        break;

    case MCARD_OK:
        if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE) {
            CardSys_RequestState(CARDSYS_SAVING);
        } else {
            cardSys->outcome = CARDSYS_SUCCEEDED;
            CardSys_RequestState(CARDSYS_IDLE);
        }
        break;

    default:
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        break;
    }
}

/* Asks whether to delete the saved file. Only CARDSYS_OP_DELETE comes here, and nobody starts it. */
static void CardSys_UpdateDeleteQ(void) {
    sCardSys *cardSys = &g_cardSys;

    if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->answer = CARDSYS_YES;
    } else if (g_menuInput.pressed & MENU_TRIANGLE) {
        Snd_PlaySound(MENU_BANK, SND_MENU_BACK);
        cardSys->answer = CARDSYS_NO;
    }

    if (cardSys->answer == CARDSYS_NO) {
        cardSys->outcome = CARDSYS_FAILED;
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->result = MCARD_CORRUPT;
    } else if (cardSys->answer == CARDSYS_YES) {
        CardSys_RequestState(CARDSYS_DELETING);
    }

    if (CardSlot_GetCardStatus(0) == MCARD_UNUSABLE) {
        CardSys_SetState(CARDSYS_CHECKING_CARD);
    }
}

/* Waits for a delete. After that of a corrupt file that a save has to replace, the save starts; after any
   other, or if it fails, the work is over. */
static void CardSys_UpdateDeleting(void) {
    sCardSys *cardSys = &g_cardSys;

    cardSys->result = CardSlot_Poll();
    switch (cardSys->result) {
    case 0:                                 // still running
        break;

    case MCARD_OK:
        if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE) {
            CardSys_RequestState(CARDSYS_SAVING);
        } else {
            CardSys_RequestState(CARDSYS_IDLE);
            cardSys->outcome = CARDSYS_SUCCEEDED;
        }
        break;

    default:
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        break;
    }
}

/* Lets the player choose the saved game to overwrite. */
static void CardSys_UpdateChooseFile(void) {
    sCardSys *cardSys = &g_cardSys;

    if (cardSys->slot < 0) {
        cardSys->slot = 0;
    }
    if (cardSys->slot >= g_cardSlot.numGames) {
        cardSys->slot = g_cardSlot.numGames - 1;
    }

    if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->answer = CARDSYS_YES;
    } else if (g_menuInput.pressed & MENU_TRIANGLE) {
        Snd_PlaySound(MENU_BANK, SND_MENU_BACK);
        cardSys->answer = CARDSYS_NO;
    } else if (g_menuInput.pressed & MENU_DOWN) {
        if (cardSys->slot < (int)g_cardSlot.numGames - 1) {
            Snd_PlaySound(MENU_BANK, SND_MENU_MOVE);
            cardSys->slot++;
        } else {
            Snd_PlaySound(MENU_BANK, SND_MENU_REFUSE);
        }
    } else if (g_menuInput.pressed & MENU_UP) {
        if (cardSys->slot > 0) {
            Snd_PlaySound(MENU_BANK, SND_MENU_MOVE);
            cardSys->slot--;
        } else {
            Snd_PlaySound(MENU_BANK, SND_MENU_REFUSE);
        }
    }

    if (cardSys->answer == CARDSYS_NO) {
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        cardSys->result = MCARD_FAILED;
    } else if (cardSys->answer == CARDSYS_YES) {
        CardSys_RequestState(CARDSYS_OVERWRITE_CONFIRM);
    }

    if (CardSlot_GetCardStatus(0) == MCARD_UNUSABLE) {
        CardSys_SetState(CARDSYS_CHECKING_CARD);
    }
}

/* Asks whether to overwrite the saved game. Up and down still change it, as in CardSys_UpdateChooseFile(). */
static void CardSys_UpdateOverwriteConfirm(void) {
    sCardSys *cardSys = &g_cardSys;

    if (cardSys->slot < 0) {
        cardSys->slot = 0;
    }
    if (cardSys->slot >= g_cardSlot.numGames) {
        cardSys->slot = g_cardSlot.numGames - 1;
    }

    if (g_menuInput.pressed & MENU_CROSS) {
        Snd_PlaySound(MENU_BANK, SND_MENU_SELECT);
        cardSys->answer = CARDSYS_YES;
    } else if (g_menuInput.pressed & MENU_TRIANGLE) {
        Snd_PlaySound(MENU_BANK, SND_MENU_BACK);
        cardSys->answer = CARDSYS_NO;
    } else if (g_menuInput.pressed & MENU_DOWN) {
        if (cardSys->slot < (int)g_cardSlot.numGames - 1) {
            Snd_PlaySound(MENU_BANK, SND_MENU_MOVE);
            cardSys->slot++;
        } else {
            Snd_PlaySound(MENU_BANK, SND_MENU_REFUSE);
        }
    } else if (g_menuInput.pressed & MENU_UP) {
        if (cardSys->slot > 0) {
            Snd_PlaySound(MENU_BANK, SND_MENU_MOVE);
            cardSys->slot--;
        } else {
            Snd_PlaySound(MENU_BANK, SND_MENU_REFUSE);
        }
    }

    if (cardSys->answer == CARDSYS_NO) {
        CardSys_RequestState(CARDSYS_IDLE);
        cardSys->outcome = CARDSYS_FAILED;
        cardSys->result = MCARD_FAILED;
    } else if (cardSys->answer == CARDSYS_YES) {
        CardSys_RequestState(CARDSYS_SAVING);
    }

    if (CardSlot_GetCardStatus(0) == MCARD_UNUSABLE) {
        CardSys_SetState(CARDSYS_CHECKING_CARD);
    }
}

/* Returns the message that tells how the operation ended, and sets what the buttons do with it. The tests for
   CARDSYS_OP_FIND_FILE at the end are never true: it has returned by then. */
static eCardSysText CardSys_ChooseOutcomeText(void) {
    sCardSys *cardSys = &g_cardSys;
    eCardSysText success;
    eCardSysText failure;
    eCardSysText text;

    switch (cardSys->operation) {
    case CARDSYS_OP_SAVE:
    case CARDSYS_OP_AUTOSAVE:
        if (cardSys->result == MCARD_NO_SPACE) {
            failure = CARDSYS_TEXT_NO_SPACE;
        } else if (cardSys->result == MCARD_UNUSABLE) {
            failure = CARDSYS_TEXT_NO_CARD;
        } else {
            failure = CARDSYS_TEXT_SAVE_FAILED;
        }
        success = CARDSYS_TEXT_SAVED;
        break;

    case CARDSYS_OP_LOAD:
        if (cardSys->result == MCARD_NO_FILE) {
            failure = CARDSYS_TEXT_NO_FILE;
        } else if (cardSys->result == MCARD_UNUSABLE) {
            failure = CARDSYS_TEXT_NO_CARD;
        } else {
            failure = CARDSYS_TEXT_LOAD_FAILED;
        }
        success = CARDSYS_TEXT_LOADED;
        break;

    case CARDSYS_OP_FIND_FILE:
        if (cardSys->result == MCARD_UNUSABLE) {
            failure = CARDSYS_TEXT_AUTOSAVE_NO_CARD;
        } else if (cardSys->result == MCARD_NO_SPACE) {
            failure = CARDSYS_TEXT_AUTOSAVE_NO_SPACE;
        } else {
            failure = CARDSYS_TEXT_AUTOSAVE_CARD;
        }
        success = CARDSYS_TEXT_AUTOSAVE_CARD;
        break;

    case CARDSYS_OP_UNFORMAT:
        failure = CARDSYS_TEXT_FAILED;
        success = CARDSYS_TEXT_FORMATTED;
        break;

    case CARDSYS_OP_FORMAT:
        if (cardSys->result == MCARD_NO_FILE) {
            failure = CARDSYS_TEXT_NO_FILE;
        } else if (cardSys->result == MCARD_UNUSABLE) {
            failure = CARDSYS_TEXT_NO_CARD;
        } else {
            failure = CARDSYS_TEXT_FORMAT_FAILED;
        }
        success = CARDSYS_TEXT_FORMATTED;
        break;

    case CARDSYS_OP_DELETE:
        if (cardSys->result == MCARD_NO_FILE) {
            failure = CARDSYS_TEXT_NO_FILE;
        } else if (cardSys->result == MCARD_UNUSABLE) {
            failure = CARDSYS_TEXT_NO_CARD;
        } else {
            failure = CARDSYS_TEXT_DELETE_FAILED;
        }
        success = CARDSYS_TEXT_DELETED;
        break;

    default:
        failure = CARDSYS_TEXT_UNKNOWN;
        success = CARDSYS_TEXT_UNKNOWN;
        break;
    }

    if (cardSys->operation == CARDSYS_OP_FIND_FILE) {
        if (!cardSys->booted) {
            cardSys->crossText = CARDSYS_TEXT_NONE;
            cardSys->triangleText = CARDSYS_TEXT_NONE;
            return CARDSYS_TEXT_NONE;
        }
        if (cardSys->outcome == CARDSYS_SUCCEEDED) {
            cardSys->crossText = CARDSYS_TEXT_CONTINUE;
            cardSys->triangleText = CARDSYS_TEXT_NONE;
            return success;
        }
        cardSys->crossText = CARDSYS_TEXT_CONTINUE_UNSAVED;
        cardSys->triangleText = CARDSYS_TEXT_RETRY;
        return failure;
    }

    switch (cardSys->previous) {
    case CARDSYS_IDLE:
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        text = CARDSYS_TEXT_NONE;
        break;

    case CARDSYS_FORMAT_Q:
    case CARDSYS_FORMAT_CONFIRM:
        cardSys->crossText = CARDSYS_TEXT_CONTINUE_UNSAVED;
        cardSys->triangleText = CARDSYS_TEXT_RETRY;
        text = CARDSYS_TEXT_NOT_FORMATTED;
        break;

    case CARDSYS_FORMATTING:
        cardSys->crossText = CARDSYS_TEXT_CONTINUE_UNSAVED;
        cardSys->triangleText = CARDSYS_TEXT_RETRY;
        text = CARDSYS_TEXT_FORMAT_FAILED;
        break;

    case CARDSYS_CHOOSE_FILE:
    case CARDSYS_OVERWRITE_CONFIRM:
    case CARDSYS_OTHER_CARD_Q:
        cardSys->crossText = CARDSYS_TEXT_CONTINUE_UNSAVED;
        cardSys->triangleText = CARDSYS_TEXT_RETRY;
        text = CARDSYS_TEXT_CANCELLED;
        break;

    case CARDSYS_DELETING:
        if (cardSys->operation == CARDSYS_OP_LOAD) {
            if (cardSys->result == MCARD_OK) {
                cardSys->crossText = CARDSYS_TEXT_CONTINUE;
                cardSys->triangleText = CARDSYS_TEXT_RETRY;
                text = CARDSYS_TEXT_DELETED;
            } else {
                cardSys->crossText = CARDSYS_TEXT_CONTINUE_UNSAVED;
                cardSys->triangleText = CARDSYS_TEXT_RETRY;
                text = CARDSYS_TEXT_DELETE_FAILED;
            }
            break;
        }
        // fall through
    default:
        if (cardSys->result == MCARD_OK) {
            text = success;
            if (cardSys->operation == CARDSYS_OP_LOAD || cardSys->operation == CARDSYS_OP_FIND_FILE) {
                cardSys->crossText = CARDSYS_TEXT_NONE;
                cardSys->triangleText = CARDSYS_TEXT_NONE;
            } else {
                cardSys->crossText = CARDSYS_TEXT_CONTINUE;
                cardSys->triangleText = CARDSYS_TEXT_NONE;
            }
        } else {
            text = failure;
            if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE ||
                cardSys->operation == CARDSYS_OP_FIND_FILE) {
                cardSys->crossText = CARDSYS_TEXT_CONTINUE_UNSAVED;
            } else {
                cardSys->crossText = CARDSYS_TEXT_CONTINUE;
            }
            cardSys->triangleText = CARDSYS_TEXT_RETRY;
        }
        break;
    }
    return text;
}

/* Returns the message to show. */
eCardSysText CardSys_GetMessage(void) {
    return g_cardSys.message;
}

/* Returns what the cross button does. */
eCardSysText CardSys_GetCrossText(void) {
    return g_cardSys.crossText;
}

/* Returns what the triangle button does. */
eCardSysText CardSys_GetTriangleText(void) {
    return g_cardSys.triangleText;
}

/* Enters the state requested and works on it; returns the outcome once the player has dismissed it. */
int CardSys_Update(void) {
    sCardSys *cardSys = &g_cardSys;

    if (cardSys->requested != cardSys->state) {
        if (!CardSys_SetState(cardSys->requested)) {
            if (cardSys->state != CARDSYS_CHECKING_CARD) {
                return 0;
            }
            // The message has to stay longer: check the card again in the meantime
            cardSys->previous = CARDSYS_IDLE;
            CardSys_SetState(CARDSYS_CHECKING_CARD);
        }
    }
    if (cardSys->lastMessage != cardSys->message) {
        cardSys->lastMessage = cardSys->message;
        cardSys->messageTime = Timer_GetTime();
    }

    switch (cardSys->state) {
    case CARDSYS_IDLE:
        cardSys->message = CardSys_ChooseOutcomeText();
        CardSys_UpdateIdle();
        break;

    case CARDSYS_CHECKING_CARD:
        cardSys->message = CARDSYS_TEXT_CHECKING;
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        CardSys_UpdateCheckingCard();
        break;

    case CARDSYS_CHECKING_SPACE:
        cardSys->message = CARDSYS_TEXT_CHECKING;
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        CardSys_UpdateCheckingSpace();
        break;

    case CARDSYS_FIND_FILE:
        cardSys->message = CARDSYS_TEXT_CHECKING;
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        CardSys_UpdateFindFile();
        break;

    case CARDSYS_FORMAT_Q:
        cardSys->message = CARDSYS_TEXT_ASK_FORMAT;
        cardSys->crossText = CARDSYS_TEXT_CANCEL;
        cardSys->triangleText = CARDSYS_TEXT_CONFIRM;
        CardSys_UpdateFormatQ();
        break;

    case CARDSYS_FORMAT_CONFIRM:
        cardSys->message = CARDSYS_TEXT_CONFIRM_FORMAT;
        cardSys->crossText = CARDSYS_TEXT_CONFIRM;
        cardSys->triangleText = CARDSYS_TEXT_CANCEL;
        CardSys_UpdateFormatConfirm();
        break;

    case CARDSYS_FORMATTING:
    case CARDSYS_UNFORMATTING:
        cardSys->message = CARDSYS_TEXT_FORMATTING;
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        CardSys_UpdateFormatting();
        break;

    case CARDSYS_SAVING:
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        if (cardSys->autosave) {
            cardSys->message = CARDSYS_TEXT_AUTOSAVING;
        } else {
            cardSys->message = CARDSYS_TEXT_SAVING;
        }
        CardSys_UpdateSaving();
        break;

    case CARDSYS_LOADING:
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        if (cardSys->operation == CARDSYS_OP_SAVE || cardSys->operation == CARDSYS_OP_AUTOSAVE) {
            cardSys->message = CARDSYS_TEXT_CHECKING;
        } else {
            cardSys->message = CARDSYS_TEXT_LOADING;
        }
        CardSys_UpdateLoading();
        break;

    case CARDSYS_DELETE_Q:
        cardSys->crossText = CARDSYS_TEXT_CONFIRM;
        cardSys->triangleText = CARDSYS_TEXT_CANCEL;
        cardSys->message = CARDSYS_TEXT_ASK_DELETE;
        CardSys_UpdateDeleteQ();
        break;

    case CARDSYS_DELETING:
        cardSys->crossText = CARDSYS_TEXT_NONE;
        cardSys->triangleText = CARDSYS_TEXT_NONE;
        if (cardSys->operation == CARDSYS_OP_LOAD) {
            cardSys->message = CARDSYS_TEXT_DELETING;
        } else if (cardSys->autosave) {
            cardSys->message = CARDSYS_TEXT_AUTOSAVING;
        } else {
            cardSys->message = CARDSYS_TEXT_SAVING;
        }
        CardSys_UpdateDeleting();
        break;

    case CARDSYS_CHOOSE_FILE:               // mcmenu.c writes its message
        cardSys->crossText = CARDSYS_TEXT_CONFIRM;
        cardSys->triangleText = CARDSYS_TEXT_CANCEL;
        CardSys_UpdateChooseFile();
        break;

    case CARDSYS_OVERWRITE_CONFIRM:
        cardSys->message = CARDSYS_TEXT_CONFIRM_OVERWRITE;
        cardSys->crossText = CARDSYS_TEXT_CONFIRM;
        cardSys->triangleText = CARDSYS_TEXT_CANCEL;
        CardSys_UpdateOverwriteConfirm();
        break;

    case CARDSYS_OTHER_CARD_Q:
        cardSys->message = CARDSYS_TEXT_ASK_OTHER_CARD;
        cardSys->crossText = CARDSYS_TEXT_CONFIRM;
        cardSys->triangleText = CARDSYS_TEXT_CANCEL;
        CardSys_UpdateOtherCardQ();
        break;
    }

    if (cardSys->state == CARDSYS_IDLE && cardSys->crossText == CARDSYS_TEXT_NONE &&
        cardSys->triangleText == CARDSYS_TEXT_NONE) {
        return cardSys->outcome;
    }
    return 0;
}
