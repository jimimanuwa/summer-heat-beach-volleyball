// readbuf.h -- ring buffer between the disc and the MPEG demultiplexer

#ifndef READBUF_H
#define READBUF_H

#include "common.h"

#define READ_UNIT_SIZE  (64 * 1024)
#define N_READ_UNIT     5

typedef struct {
    u8  data[N_READ_UNIT * READ_UNIT_SIZE];
    int put;                    // offset of the next byte to write
    int count;                  // bytes waiting to be read
    int size;                   // capacity of `data`
} ReadBuf;

void readBufCreate(ReadBuf *b);
void readBufDelete(ReadBuf *b);
int  readBufBeginPut(ReadBuf *b, u8 **ptr);
int  readBufEndPut(ReadBuf *b, int size);
int  readBufBeginGet(ReadBuf *b, u8 **ptr);
int  readBufEndGet(ReadBuf *b, int size);

#endif
