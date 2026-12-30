// mcmenu.h -- the window of the memory card (invented names, after the tag "McSprite Pool")

#ifndef MCMENU_H
#define MCMENU_H

#include "cardsys.h"
#include "feck.h"

extern sPoolNode    g_mcMenuObjects;        // empty when the window is closed
extern sSavedGame   g_mcMenuGame;           // the saved game in use
extern sSavedConfig g_mcMenuConfig;

void McMenu_Init(void);
void McMenu_Term(void);

// Each opens the window. McMenu_Load() and McMenu_FindFile() call `done` at the end, with `layer` and with
// whether it went well, but not if `layer` is NULL. Nobody is told how McMenu_Save() ends.
void McMenu_Load(void (*done)(), sFeckLayer *layer);
void McMenu_FindFile(void (*done)(), sFeckLayer *layer);
void McMenu_Save(const char *name, const void *data, u32 size, int isAutosave);

#endif
