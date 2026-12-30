// readbuf.c -- ring buffer between the disc and the MPEG demultiplexer
//
// From the Sony SDK `mpegstr` sample, which the movie player is built on; names are the sample's.

#include "mpegdefs.h"
#include "readbuf.h"

#define BUFF_SIZE       (N_READ_UNIT * READ_UNIT_SIZE)

/* Empties the buffer and sets its capacity. */
void readBufCreate(ReadBuf *b) {
    b->put = b->count = 0;
    b->size = BUFF_SIZE;
}

/* Nothing to release: the storage belongs to the caller. */
void readBufDelete(ReadBuf *b) {
}

/* Returns the free byte count and, if there is any, where to write. */
int readBufBeginPut(ReadBuf *b, u8 **ptr) {
    int size = b->size - b->count;

    if (size) {
        *ptr = b->data + b->put;
    }
    return size;
}

/* Commits up to `size` written bytes; returns how many were accepted. */
int readBufEndPut(ReadBuf *b, int size) {
    int size_ok = min(b->size - b->count, size);

    b->put = (b->put + size_ok) % b->size;
    b->count += size_ok;

    return size_ok;
}

/* Returns the waiting byte count and, if there is any, where to read. */
int readBufBeginGet(ReadBuf *b, u8 **ptr) {
    if (b->count) {
        *ptr = b->data + (b->put - b->count + b->size) % b->size;
    }
    return b->count;
}

/* Releases up to `size` read bytes; returns how many were released. */
int readBufEndGet(ReadBuf *b, int size) {
    int size_ok = min(b->count, size);

    b->count -= size_ok;

    return size_ok;
}
