// sync.h -- memory barrier

#ifndef SYNC_H
#define SYNC_H

// Waits until every load and store before it is done (invented name). Assembly in the original too: no C
// construct gives `sync.l`. It follows the start of a DMA channel.
#define SYNC_MEMORY()       __asm__("sync.l")

#endif
