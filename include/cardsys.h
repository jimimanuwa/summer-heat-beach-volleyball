// cardsys.h -- front end of the memory card: checks, questions and messages around each save or load

#ifndef CARDSYS_H
#define CARDSYS_H

#include "common.h"
#include "cardslot.h"
#include "sdk/libmc.h"

// The prefix is from the text "CardSys Debug Controls" of the screen that shows this unit's messages. The
// names of operations and states are those of two tables of strings in cardsys.c, except for the last state
// and for CARDSYS_OP_AUTOSAVE, which the tables lack. Every other name is invented.

typedef enum {
    CARDSYS_OP_SAVE,
    CARDSYS_OP_AUTOSAVE,            // a save with its own message
    CARDSYS_OP_LOAD,
    CARDSYS_OP_FIND_FILE,           // is there a saved file, or room for one?
    CARDSYS_OP_UNFORMAT,
    CARDSYS_OP_FORMAT,
    CARDSYS_OP_DELETE
} eCardSysOperation;

typedef enum {
    CARDSYS_IDLE,                   // shows how the last operation ended
    CARDSYS_CHECKING_CARD,          // every operation starts here
    CARDSYS_CHECKING_SPACE,
    CARDSYS_FORMAT_Q,
    CARDSYS_FORMAT_CONFIRM,
    CARDSYS_FORMATTING,
    CARDSYS_UNFORMATTING,
    CARDSYS_DELETE_Q,
    CARDSYS_DELETING,
    CARDSYS_SAVING,
    CARDSYS_LOADING,
    CARDSYS_FIND_FILE,
    CARDSYS_CHOOSE_FILE,
    CARDSYS_OVERWRITE_CONFIRM,
    CARDSYS_OTHER_CARD_Q            // the file is not the one loaded or saved last
} eCardSysState;

// Messages and the names of buttons: entries of the game's dictionary
typedef enum {
    CARDSYS_TEXT_UNKNOWN = -1,
    CARDSYS_TEXT_NONE,
    CARDSYS_TEXT_CHECKING,
    CARDSYS_TEXT_NO_CARD,
    CARDSYS_TEXT_NO_FILE,
    CARDSYS_TEXT_NO_SPACE,
    CARDSYS_TEXT_ASK_FORMAT,
    CARDSYS_TEXT_FORMATTING,
    CARDSYS_TEXT_SAVING,
    CARDSYS_TEXT_LOADING,
    CARDSYS_TEXT_ASK_DELETE,
    CARDSYS_TEXT_DELETING,
    CARDSYS_TEXT_SAVE_FAILED,
    CARDSYS_TEXT_LOAD_FAILED,
    CARDSYS_TEXT_SAVE_ERROR,
    CARDSYS_TEXT_LOAD_ERROR,
    CARDSYS_TEXT_FAILED,
    CARDSYS_TEXT_FORMAT_FAILED,
    CARDSYS_TEXT_DELETE_FAILED,
    CARDSYS_TEXT_NOT_FORMATTED,
    CARDSYS_TEXT_SAVED,
    CARDSYS_TEXT_LOADED,
    CARDSYS_TEXT_ASK_OTHER_CARD,
    CARDSYS_TEXT_FORMATTED,
    CARDSYS_TEXT_DELETED,
    CARDSYS_TEXT_CONTINUE,
    CARDSYS_TEXT_CONTINUE_UNSAVED,
    CARDSYS_TEXT_CANCEL,
    CARDSYS_TEXT_RETRY,
    CARDSYS_TEXT_CONFIRM,
    CARDSYS_TEXT_AUTOSAVE_CARD,     // the warnings about the autosave, by what is in the slot
    CARDSYS_TEXT_AUTOSAVE_NO_SPACE,
    CARDSYS_TEXT_AUTOSAVE_NO_CARD,
    CARDSYS_TEXT_CANCELLED,
    CARDSYS_TEXT_CHOOSE_SLOT,
    CARDSYS_TEXT_CONFIRM_OVERWRITE,
    CARDSYS_TEXT_CONFIRM_FORMAT,
    CARDSYS_TEXT_AUTOSAVING = 101,
    CARDSYS_TEXT_INVALID = 3787     // differs from every message
} eCardSysText;

// Answer to a question
enum {
    CARDSYS_YES = 1,
    CARDSYS_NO
};

// How an operation ended
enum {
    CARDSYS_SUCCEEDED = 1,
    CARDSYS_FAILED
};

typedef struct {
    int               initialised;
    u32               messageTime;      // when the message changed
    eCardSysState     requested;
    eCardSysState     state;
    int               waitFrames;       // CHECKING_CARD: left before the status of the card is believed
    int               fileExists;
    int               present;          // the card could be used when the operation looked at it
    int               autosave;
    eMCardResult      result;           // of the last command
    int               booted;           // the game is past its start; until then FIND_FILE shows no message
    eCardSysOperation operation;
    sSavedGame       *game;
    sSavedConfig     *config;
    int               slot;             // -1 until it is known
    int               answer;
    eCardSysState     previous;         // last state other than CARDSYS_IDLE
    int               outcome;          // CARDSYS_SUCCEEDED, CARDSYS_FAILED or zero
    eCardSysText      crossText;        // what the buttons do; CARDSYS_TEXT_NONE if nothing
    eCardSysText      triangleText;
    eCardSysText      message;
    eCardSysText      lastMessage;
    int               cardReady;        // CHECKING_CARD: MCard_GetInfo() has succeeded
    int               readingDir;       // CHECKING_CARD: sceMcGetDir() is in progress
    int               fileKnown;        // `fileDate` holds
    sceMcStDateTime   fileDate;         // creation of the file last loaded or saved
} sCardSys;

extern const char *g_cardSysStateNames[];
extern const char *g_cardSysOperationNames[];
extern sCardSys g_cardSys;

//
// cardsys.c
//
void         CardSys_Init(void);
void         CardSys_Shutdown(void);
int          CardSys_SetState(eCardSysState state);
int          CardSys_FindFileWait(void);
void         CardSys_Start(eCardSysOperation operation, sSavedGame *game, sSavedConfig *config);
void         CardSys_SetSlot(int slot);
eCardSysText CardSys_GetMessage(void);
eCardSysText CardSys_GetCrossText(void);
eCardSysText CardSys_GetTriangleText(void);
int          CardSys_Update(void);          // to be called every frame; returns the outcome at the end

#endif
