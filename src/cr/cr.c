// cr.c -- compression of .cr files
//
// The packed data is LZ77 and is read backwards, from its last byte: data is also written from the end, so it
// can be decompressed over itself. Each item, in the order the decompressor meets it:
//
//     b                            the byte b, unless it is the escape byte
//     esc 0                        the escape byte itself
//     esc 0ooooooo                 3 bytes from `o` bytes further on
//     esc 1ooooooo 0lllpppp        l + 4 bytes from op + 1 bytes further on
//     esc 1ooooooo 1lllpppp m      lm + 12 bytes from op + 1 bytes further on
//
// Function names are invented; only the extension ".cr" is known.

#include "common.h"
#include "cr.h"
#include "libc.h"

#define NUM_BYTE_VALUES     256

#define MIN_MATCH           3
#define MIN_MEDIUM_MATCH    4
#define MIN_LONG_MATCH      12
#define MAX_MATCH           2048

#define MAX_SHORT_OFFSET    127

#define LONG_OFFSET         0x80            // in the byte after the escape byte
#define OFFSET_MASK         0x7f
#define LONG_LENGTH         0x8             // in the length bits of the next one
#define LENGTH_MASK         0x7

#define BUFFER_SIZE         1024

#define MAX_JOBS            32

sCrHeader *g_crJobs[MAX_JOBS];              // decompressions that Cr_Update shares its time between
u32        g_crCounts[NUM_BYTE_VALUES];
u8         g_crBuffer[BUFFER_SIZE];         // piece of the packed data, for Cr_DecompressInPlace

// where Cr_DecompressInPlace reads
int        g_crIndex;                       // in g_crBuffer
int        g_crOffset;                      // of the piece that comes next, below 0 after the last one
const u8  *g_crPacked;

/* Compresses `data`; `window` limits how far on a match is looked for. Never called: the files come
   compressed. */
void Cr_Compress(sCrHeader *header, u8 *packed, const u8 *data, u32 window) {
    const u8 *in;
    u8 *out;
    const u8 *end;
    const u8 *search;
    const u8 *limit;
    const u8 *p;
    u32 matchLength;
    const u8 *match;
    u32 length;
    u32 offset;
    u8 escape;
    u32 minCount;
    u32 i;

    header->packed = NULL;
    header->data = NULL;
    header->in = NULL;
    header->out = NULL;
    Cr_SetChecksum(header, data);
    end = data + header->size;

    // the rarest byte is the escape byte
    memset(g_crCounts, 0, sizeof(g_crCounts));
    in = data;
    while (in < end) {
        g_crCounts[*in]++;
        in++;
    }
    escape = 0;
    minCount = g_crCounts[0];
    for (i = 1; i < NUM_BYTE_VALUES; i++) {
        if (g_crCounts[i] < minCount) {
            escape = i;
            minCount = g_crCounts[i];
        }
    }
    header->escape = escape;

    in = data;
    out = packed;
    while (in < end) {
        matchLength = 0;
        match = NULL;
        search = in + 1;
        limit = in + window + 1;
        if (limit > end) {
            limit = end;
        }
        while (search < limit) {
            length = 0;
            p = search;
            while (p < end && *p == in[length]) {
                p++;
                length++;
            }
            if (length > matchLength) {
                matchLength = length;
                match = search;
            }
            if (p != search) {
                search = p;
            } else {
                search++;
            }
        }

        if (matchLength < MIN_MATCH) {
            if (*in == escape) {
                *out = 0;
                out++;
            }
            *out = *in;
            out++;
            in++;
        } else {
            offset = match - in;
            if (matchLength == MIN_MATCH) {
                if (offset > MAX_SHORT_OFFSET) {
                    if (*in == escape) {
                        *out = 0;
                        out++;
                    }
                    *out = *in;
                    out++;
                    in++;
                } else {
                    *out = offset;
                    out++;
                    *out = escape;
                    out++;
                    in += MIN_MATCH;
                }
            } else {
                offset--;
                if (matchLength < MIN_LONG_MATCH) {
                    in += matchLength;
                    matchLength -= MIN_MEDIUM_MATCH;
                    matchLength &= LENGTH_MASK;
                    *out = (matchLength << 4) | (offset & 0xf);
                    out++;
                    *out = (offset >> 4) | LONG_OFFSET;
                    out++;
                    *out = escape;
                    out++;
                } else {
                    if (matchLength > MAX_MATCH) {
                        matchLength = MAX_MATCH;
                    }
                    in += matchLength;
                    matchLength -= MIN_LONG_MATCH;
                    *out = matchLength;
                    out++;
                    *out = ((matchLength >> 4) & 0xf0) | (LONG_LENGTH << 4) | (offset & 0xf);
                    out++;
                    *out = (offset >> 4) | LONG_OFFSET;
                    out++;
                    *out = escape;
                    out++;
                }
            }
        }
    }
    header->packedSize = out - packed;
}

/* Decompresses `packed` into `data`, all at once. Never called. */
void Cr_Decompress(const sCrHeader *header, u8 *data, const u8 *packed) {
    const u8 *in = packed + header->packedSize - 1;
    u8 *out = data + header->size - 1;
    u8 escape = header->escape;
    const u8 *from;
    u32 offset;
    u32 length;

    while (in >= packed) {
        if (*in != escape) {
            *out-- = *in--;
        } else {
            in--;
            offset = *in;
            if (offset == 0) {
                *out-- = escape;
                in--;
            } else if (!(offset & LONG_OFFSET)) {
                from = out + offset;
                *out-- = *from--;
                *out-- = *from--;
                *out-- = *from--;
                in--;
            } else {
                in--;
                offset &= OFFSET_MASK;
                offset <<= 4;
                offset |= *in & 0xf;
                offset++;
                length = *in >> 4;
                if (length & LONG_LENGTH) {
                    in--;
                    length &= LENGTH_MASK;
                    length <<= 8;
                    length |= *in;
                    length += MIN_LONG_MATCH;
                } else {
                    length += MIN_MEDIUM_MATCH;
                }
                in--;
                from = out + offset;
                while (length) {
                    *out-- = *from--;
                    length--;
                }
            }
        }
    }
}

/* Puts the last piece of the packed data in g_crBuffer, and returns its last byte: it is read backwards.
   (invented name) */
static inline const u8 *Cr_StartBuffer(const sCrHeader *header, const u8 *packed) {
    g_crPacked = packed;
    g_crOffset = header->packedSize / BUFFER_SIZE * BUFFER_SIZE;
    g_crIndex = header->packedSize - g_crOffset - 1;
    memcpy(g_crBuffer, packed + g_crOffset, header->packedSize - g_crOffset);
    if (g_crOffset > 0) {
        g_crOffset -= BUFFER_SIZE;
    }
    return &g_crBuffer[g_crIndex];
}

/* Steps back one byte in the packed data, reading the piece before it when needed; NULL at the start. */
static inline const u8 *Cr_PreviousByte(void) {
    g_crIndex--;
    if (g_crIndex < 0) {
        if (g_crOffset >= 0) {
            memcpy(g_crBuffer, g_crPacked + g_crOffset, BUFFER_SIZE);
            g_crIndex = BUFFER_SIZE - 1;
            g_crOffset -= BUFFER_SIZE;
        } else {
            return NULL;
        }
    }
    return &g_crBuffer[g_crIndex];
}

/*
 * Decompresses the packed data that is at the start of `data`, over itself.
 *
 * Bug: packed data smaller than BUFFER_SIZE leaves g_crOffset at 0, so the same piece is read again and items
 * are written below `data`. When the size is a multiple of BUFFER_SIZE, the first byte read is the one before
 * g_crBuffer.
 */
void Cr_DecompressInPlace(const sCrHeader *header, u8 *data) {
    const u8 *in;
    u8 *out;
    u8 escape;
    const u8 *from;
    u32 offset;
    u32 length;

    in = Cr_StartBuffer(header, data);
    out = data + header->size - 1;
    escape = header->escape;
    while (in) {
        if (*in != escape) {
            *out-- = *in;
            in = Cr_PreviousByte();
        } else {
            in = Cr_PreviousByte();
            offset = *in;
            if (offset == 0) {
                *out-- = escape;
                in = Cr_PreviousByte();
            } else if (!(offset & LONG_OFFSET)) {
                from = out + offset;
                *out-- = *from--;
                *out-- = *from--;
                *out-- = *from--;
                in = Cr_PreviousByte();
            } else {
                offset &= OFFSET_MASK;
                offset <<= 4;
                in = Cr_PreviousByte();
                offset |= *in & 0xf;
                offset++;
                length = *in >> 4;
                if (length & LONG_LENGTH) {
                    in = Cr_PreviousByte();
                    length &= LENGTH_MASK;
                    length <<= 8;
                    length |= *in;
                    length += MIN_LONG_MATCH;
                } else {
                    length += MIN_MEDIUM_MATCH;
                }
                in = Cr_PreviousByte();
                from = out + offset;
                while (length) {
                    *out-- = *from--;
                    length--;
                }
            }
        }
    }
}

/* Prepares a decompression by Cr_Continue. */
void Cr_Start(sCrHeader *header, u8 *data, const u8 *packed) {
    header->packed = packed;
    header->data = data;
    header->in = packed + header->packedSize - 1;
    header->out = data + header->size - 1;
}

/* Decompresses about `maxBytes` more; returns TRUE at the end. */
int Cr_Continue(sCrHeader *header, u32 maxBytes) {
    const u8 *packed = header->packed;
    const u8 *in = header->in;
    u8 *out = header->out;
    u8 *limit = out - maxBytes;
    u8 escape = header->escape;
    const u8 *from;
    u32 offset;
    u32 length;

    while (in >= packed && out > limit) {
        if (*in != escape) {
            *out = *in;
            out--;
            in--;
        } else {
            in--;
            offset = *in;
            if (offset == 0) {
                *out = escape;
                out--;
                in--;
            } else if (!(offset & LONG_OFFSET)) {
                from = out + offset;
                *out = *from;
                out--;
                from--;
                *out = *from;
                out--;
                from--;
                *out = *from;
                out--;
                from--;
                in--;
            } else {
                in--;
                offset &= OFFSET_MASK;
                offset <<= 4;
                offset |= *in & 0xf;
                offset++;
                length = *in >> 4;
                if (length & LONG_LENGTH) {
                    in--;
                    length &= LENGTH_MASK;
                    length <<= 8;
                    length |= *in;
                    length += MIN_LONG_MATCH;
                } else {
                    length += MIN_MEDIUM_MATCH;
                }
                in--;
                from = out + offset;
                while (length) {
                    *out = *from;
                    out--;
                    from--;
                    length--;
                }
            }
        }
    }

    header->in = in;
    header->out = out;
    if (in < packed) {
        return TRUE;
    }
    return FALSE;
}

/* Has a decompression by Cr_Continue ended? */
int Cr_IsDone(const sCrHeader *header) {
    return header->in < header->packed;
}

/* Hands a decompression to Cr_Update; returns FALSE if there are too many. */
int Cr_Queue(sCrHeader *header, u8 *data, const u8 *packed) {
    int i;

    for (i = 0; i < MAX_JOBS; i++) {
        if (!g_crJobs[i]) {
            g_crJobs[i] = header;
            Cr_Start(header, data, packed);
            return TRUE;
        }
    }
    return FALSE;
}

/* Takes a decompression back from Cr_Update; returns FALSE if it did not have it. */
int Cr_Cancel(sCrHeader *header) {
    int i;

    for (i = 0; i < MAX_JOBS; i++) {
        if (g_crJobs[i] == header) {
            g_crJobs[i] = NULL;
            return TRUE;
        }
    }
    return FALSE;
}

/* Decompresses about `maxBytes`, split between the jobs; returns FALSE if there are none. Once per frame. */
int Cr_Update(u32 maxBytes) {
    u32 numJobs = 0;
    u32 bytesPerJob;
    int i;

    for (i = 0; i < MAX_JOBS; i++) {
        if (g_crJobs[i]) {
            numJobs++;
        }
    }
    if (numJobs == 0) {
        return FALSE;
    }
    bytesPerJob = maxBytes / numJobs;
    for (i = 0; i < MAX_JOBS; i++) {
        if (g_crJobs[i]) {
            if (Cr_Continue(g_crJobs[i], bytesPerJob)) {
                g_crJobs[i] = NULL;
            }
        }
    }
    return TRUE;
}

/* Stores the checksum of the decompressed data in the header. */
void Cr_SetChecksum(sCrHeader *header, const u8 *data) {
    u32 i;

    header->checksum = 0;
    for (i = 0; i < header->size; i++) {
        header->checksum ^= data[i] << ((i & 3) * 8);
    }
}

/* Is the decompressed data right? Never called. */
int Cr_Verify(sCrHeader *header, const u8 *data) {
    u32 checksum = header->checksum;
    int isRight;

    Cr_SetChecksum(header, data);
    isRight = header->checksum == checksum;
    header->checksum = checksum;
    return isRight;
}
