// vobuf.c -- queue of decoded pictures between the decoder thread and the display interrupts
//
// From the Sony SDK `mpegstr` sample; names are the sample's.

#include "vobuf.h"
#include "sdk/eekernel.h"

/* Starts an empty queue on the caller's storage. */
void voBufCreate(VoBuf *f, VoData *data, VoTag *tag, int size) {
    int i;

    f->data = data;
    f->tag = tag;
    f->size = size;
    f->count = 0;
    f->write = 0;

    for (i = 0; i < size; i++) {
        f->tag[i].status = VOBUF_STATUS_;
    }
}

/* Nothing to release: the storage belongs to the caller. */
void voBufDelete(VoBuf *f) {
}

/* Drops every picture. */
void voBufReset(VoBuf *f) {
    f->count = 0;
    f->write = 0;
}

int voBufIsFull(VoBuf *f) {
    return f->count == f->size;
}

/* Queues the picture just decoded. */
void voBufIncCount(VoBuf *f) {
    DI();
    f->tag[f->write].status = VOBUF_STATUS_FULL;
    f->count++;
    f->write = (f->write + 1) % f->size;
    EI();
}

/* Where to decode the next picture; NULL while the queue is full. */
VoData *voBufGetData(VoBuf *f) {
    return voBufIsFull(f) ? NULL : f->data + f->write;
}

int voBufIsEmpty(VoBuf *f) {
    return f->count == 0;
}

/* The oldest picture in the queue; NULL if there is none. */
VoTag *voBufGetTag(VoBuf *f) {
    return voBufIsEmpty(f) ? NULL : f->tag + (f->write - f->count + f->size) % f->size;
}

/* Releases the oldest picture. */
void voBufDecCount(VoBuf *f) {
    if (f->count > 0) {
        f->count--;
    }
}
