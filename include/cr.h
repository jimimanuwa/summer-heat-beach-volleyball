// cr.h -- compression of .cr files: LZ77 with an escape byte, read from the end to the start

#ifndef CR_H
#define CR_H

#include "common.h"

typedef struct {
    u32       size;                 // bytes after decompression
    u32       packedSize;           // bytes after compression, without this header
    u32       checksum;             // of the decompressed data
    u8        escape;               // byte that announces a match
    u8        pad[3];               // never touched (prototype name)
    // state of a decompression by Cr_Continue; zero in the file
    const u8 *packed;
    u8       *data;
    const u8 *in;                   // next byte to read; both pointers move down
    u8       *out;
} sCrHeader;

#define CR_GAP              2048

// A .cr file being decompressed in memory. The file is read at the start of the block; the data goes CR_GAP
// bytes further on, so that writing it from the end never reaches a packed byte that is still needed.
typedef struct {
    sCrHeader header;
    u8        packed[CR_GAP];       // the rest of the file, which runs on into `data`
    u8        data[0];              // the decompressed file
} sCrFile;

// cr.c: invented names; the prefix is the file extension
void Cr_Compress(sCrHeader *header, u8 *packed, const u8 *data, u32 window);
void Cr_Decompress(const sCrHeader *header, u8 *data, const u8 *packed);
void Cr_DecompressInPlace(const sCrHeader *header, u8 *data);
void Cr_Start(sCrHeader *header, u8 *data, const u8 *packed);
int  Cr_Continue(sCrHeader *header, u32 maxBytes);
int  Cr_IsDone(const sCrHeader *header);
int  Cr_Queue(sCrHeader *header, u8 *data, const u8 *packed);
int  Cr_Cancel(sCrHeader *header);
int  Cr_Update(u32 maxBytes);
void Cr_SetChecksum(sCrHeader *header, const u8 *data);
int  Cr_Verify(sCrHeader *header, const u8 *data);

#endif
