/* link.c -- link the compiled objects into the executable, as the original linker did.
 *
 * usage: link -r <retail elf> -s <symbols.txt> -d <object dir> [-u <sources>] [-o <file>] [-m <map>] <link.txt>
 *
 * The file is made from nothing: headers, sections and tables. link.txt has first the sections, in the order of their
 * headers, and then the link order. Its lines:
 *   base <address>                          where the first section goes
 *   section <name> [<alignment> [<size>]]   with an alignment, the section takes the next addresses that it allows.
 *                                           With a size too, it reserves them, and nothing is loaded there: what comes
 *                                           after it is another segment. Without one, it is a table of the file only
 *   gp <section> <offset>                   the value of $gp, counted from where a section starts
 *   library entry <address>                 what the headers say because of Sony's objects, which we do not have: where
 *   library align <section> <alignment>     the program starts, the largest alignment in a section, and the registers
 *   library registers <mask>                that only their code uses
 *   <unit>                                  the sections of <object dir>/<unit>.o, each at the next address that its
 *                                           alignment allows
 *   overlay <path> <line>                   for each part of the VU programs of the unit above, in their order: the
 *                                           source file and the line where the part began in the original
 *   block <section> <start> <end> <kind> [what]
 *                                           the bytes of the retail executable from <start>, where what comes before
 *                                           has to end (EDGE), up to <end>. The kinds are `library` (Sony's, linked
 *                                           ready-made), `picture` (images, which are not source) and `missing` (the
 *                                           game's own, not in our source yet)
 * A unit is a .c file, or a .dsm file with VU programs, whose only section is .vutext. <sources> lists the files of
 * the source, one a line: each has to be in link.txt (LEFT), and each unit there (NOFILE).
 * No address of the retail is used to place or relocate a unit, except the end of a block. symbols.txt gives the
 * address of a name that no unit defines. It has to be outside the bytes of the units and the memory of the VUs
 * (STRAY): inside them, the name is one that a unit has as `static`, or does not have. For a name that a unit defines,
 * symbols.txt is only compared with the result (MOVED, NOADDR).
 * What the link cannot see: an object that is too short, or missing, when the alignment of what follows hides it. The
 * bytes left are zero either way, and count as `alignment`.
 *
 * The parts of the VU programs: the assembler cuts a program into parts of 256 pairs, and for each one makes an empty
 * section .DVP.overlay, as big as the part, and a line of .DVP.ovlytab. The labels of the program are symbols of that
 * section, with their addresses in the memory of the VU. Its name has the address of the part there, a hash of the path
 * of the source file, the line and a number. Our assembler is another version, which makes another hash, and our source
 * has other lines: that is why link.txt gives the path and the line.
 *
 * The hash of the file proves nothing by itself, since blocks are copies: read it with the table, which says where each
 * byte comes from. The kind of a block is the one that link.txt says. `linker` is what is made here, and the sections
 * .DVP.overlay, which the assembler makes with nothing but zeros. `given` are the bytes of headers and names that are
 * the retail's word as they are (`library` lines, and the lines of `overlay`), and `alignment` the zeros in between.
 * Two things are the retail's word and do not show there: the other numbers of link.txt, out of which `linker` bytes
 * are made, and the addresses of Sony's names in symbols.txt, which are in the `source` bytes that use them.
 *
 * Exit status: 0 the file is the retail's, 1 it is not, 2 usage or input error.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

typedef struct {
    u8 ident[16];
    u16 type, machine;
    u32 version, entry, phoff, shoff, flags;
    u16 ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
} ElfHeader;
typedef struct { u32 type, offset, vaddr, paddr, filesz, memsz, flags, align; } ProgramHeader;
typedef struct { u32 name, type, flags, addr, offset, size, link, info, align, entsize; } Section;
typedef struct { u32 name, value, size; u8 info, other; u16 shndx; } ElfSym;
typedef struct { u32 offset, info; } Rel;
typedef struct { u32 registers, coprocessors[4], gp; } RegInfo;                /* .reginfo */
typedef struct { u32 name, lma, vma; } OverlayEntry;                           /* .DVP.ovlytab */

enum { ET_EXEC = 2, EM_MIPS = 8, PT_LOAD = 1 };
enum { PF_X = 1, PF_W = 2, PF_R = 4 };
enum { SHT_SYMTAB = 2, SHT_STRTAB = 3, SHT_RELA = 4, SHT_NOBITS = 8, SHT_REL = 9 };
enum { SHT_REGINFO = 0x70000006, SHT_OVERLAY_TABLE = 0x7ffff420, SHT_OVERLAY = 0x7ffff421 };
enum { SHF_WRITE = 1, SHF_ALLOC = 2, SHF_EXEC = 4 };
enum { SHN_COMMON = 0xfff2, SHN_SCOMMON = 0xff03 };
enum { STB_GLOBAL = 1, STT_SECTION = 3 };
enum { R_32 = 2, R_26 = 4, R_HI16 = 5, R_LO16 = 6, R_GPREL16 = 7, R_LITERAL = 8 };
enum { R_DVP_U15_S3 = 123 };                          /* of the assembler of the VU: R_MIPS_DVP_U15_S3 in ee-objdump */

enum { PAGE = 0x1000 };                               /* a segment starts at a multiple of it in the file */
enum { CAPACITY = 0x800000 };                         /* more than the file has */
enum { VU_MEMORY = 0x4000 };                          /* the bytes of VU1 for programs. VU0 has less */

#define NOWHERE         0xffffffff                    /* the address of a section that is not loaded */
#define OVERLAYS        ".DVP.overlay"                /* in link.txt, all the sections whose names start so */

typedef struct {
    char name[64];
    u8 *file;
    Section *sections;
    int numSections;
    ElfSym *syms;
    int numSyms;
    const char *strings;
    u32 *place;                                       /* the address of each section, or NOWHERE. An overlay is at 0:
                                                         its symbols have the whole address */
    u32 gp;                                           /* the $gp that the assembler assumed */
    int numOverlays;                                  /* the `overlay` lines of link.txt */
    int hasSource;
} Object;

typedef struct {
    char name[24];
    u32 startAlign, reserved;                         /* the two numbers of link.txt */
    u32 libraryAlign;
    u32 start, next;                                  /* addresses */
    u32 at, end;                                      /* in the file */
    u32 type, flags, align;                           /* what the units say, for the header */
    int header;                                       /* its number */
} Output;

typedef struct { u32 start, end, at, flags; } Segment;
typedef struct { Object *unit; Output *out; u32 start, end; int from; char what[64]; } Entry;    /* a unit or a block */
typedef struct {
    const Object *unit;
    const OverlayEntry *entry;
    int shndx;
    char name[64];
    int lineAt, lineDigits;                           /* where the name has the line */
} Overlay;
typedef struct { char *name; u32 addr; const Object *owner; } Name;
typedef struct { char text[4096]; u32 size; } Strings;                         /* a table of names. The first is "" */

/* A part of the file. What a unit put there has an address, an owner and the number of the section in it. */
typedef struct { u32 at, end, addr; const char *section, *name; const Object *owner; int shndx; } Piece;

/* Where a byte of the file comes from. */
enum { FROM_NOTHING, FROM_SOURCE, FROM_LINKER, FROM_LIBRARY, FROM_PICTURE, FROM_MISSING, FROM_GIVEN, NUM_ORIGINS };
static const char *const originNames[NUM_ORIGINS] = { "alignment", "source", "linker", "library", "picture", "missing",
                                                      "given" };

static u8 *retail;
static u32 retailSize;
static u8 image[CAPACITY], origin[CAPACITY];          /* the file that is made */
static u32 imageSize;
static Object objects[1024];
static int numObjects;
static Entry entries[1024];
static int numEntries;
static Overlay overlays[32];
static int numOverlays;
static Output outputs[32];
static int numOutputs;
static Segment segments[4];
static int numSegments;
static Section headers[80];
static int numHeaders;
static int firstOverlay;                              /* the header of the first overlay. The others come after it */
static Strings sectionNames, overlayNames;            /* .shstrtab and .DVP.ovlystrtab */
static OverlayEntry overlayTable[sizeof overlays / sizeof *overlays];
static u32 base, entryPoint, libraryRegisters, gp, gpOffset;
static const Output *gpSection;
static const Object linkOrder = { "link.txt" };       /* the owner of `_gp` */
static Name *known, *defined;                         /* symbols.txt, and what the units define */
static int numKnown, numDefined, capDefined;
static Piece *pieces;
static int numPieces, capPieces;
static FILE *map;
static int errors;

static void Die(const char *what, const char *arg) {
    fprintf(stderr, "link: %s %s\n", what, arg);
    exit(2);
}

/* Prints a problem that leaves the file wrong but lets the link go on. */
static void Complain(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    errors++;
}

static u32 Align(u32 value, u32 align) {
    return align > 1 ? (value + align - 1) & ~(align - 1) : value;
}

static u8 *LoadFile(const char *path, u32 *size) {
    FILE *f = fopen(path, "rb");
    u8 *p;
    if (!f) Die("cannot open", path);
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    rewind(f);
    p = calloc(*size + 4, 1);
    if (!p || fread(p, 1, *size, f) != *size) Die("cannot read", path);
    fclose(f);
    if (*size < sizeof(ElfHeader) || memcmp(p, "\177ELF", 4)) Die("not an ELF file:", path);
    return p;
}

/* The bytes of the retail from an address to another, for a block. */
static const u8 *RetailBytes(u32 start, u32 end) {
    const ElfHeader *elf = (const ElfHeader *)retail;
    const ProgramHeader *ph = (const ProgramHeader *)(retail + elf->phoff);
    int i;
    for (i = 0; i < elf->phnum; i++)
        if (ph[i].type == PT_LOAD && start >= ph[i].vaddr && end <= ph[i].vaddr + ph[i].filesz)
            return retail + ph[i].offset + (start - ph[i].vaddr);
    return NULL;
}

/* The place in the file of an address that is loaded, or -1. */
static long FileOffset(u32 addr) {
    int i;
    for (i = 0; i < numSegments; i++)
        if (addr >= segments[i].start && addr < segments[i].end) return segments[i].at + (addr - segments[i].start);
    return -1;
}

static int CompareNames(const void *a, const void *b) {
    return strcmp(((const Name *)a)->name, ((const Name *)b)->name);
}

static const Name *Find(const Name *names, int count, const char *name) {
    Name key;
    key.name = (char *)name;
    return count ? bsearch(&key, names, count, sizeof key, CompareNames) : NULL;
}

static void LoadKnown(const char *path) {
    char line[512], name[256];
    u32 addr;
    int cap = 0;
    FILE *f = fopen(path, "r");
    if (!f) Die("cannot open", path);
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, " %255[^ =] = 0x%x", name, &addr) != 2 || name[0] == '/') continue;
        if (numKnown == cap) known = realloc(known, (cap = cap * 2 + 4096) * sizeof *known);
        known[numKnown].name = strdup(name);
        known[numKnown].owner = NULL;
        known[numKnown++].addr = addr;
    }
    fclose(f);
    qsort(known, numKnown, sizeof *known, CompareNames);
}

static Output *FindOutput(const char *name) {
    int i;
    for (i = 0; i < numOutputs; i++)
        if (!strcmp(outputs[i].name, name)) return &outputs[i];
    return NULL;
}

static const char *SectionName(const Object *o, int i) {
    return (const char *)o->file + o->sections[((const ElfHeader *)o->file)->shstrndx].offset + o->sections[i].name;
}

static Object *LoadObject(const char *dir, const char *unit) {
    char path[512];
    u32 size;
    int i;
    Object *o = &objects[numObjects];
    for (i = 0; i < numObjects; i++)
        if (!strcmp(objects[i].name, unit)) Die("the unit is in the link order twice:", unit);
    if (numObjects++ == (int)(sizeof objects / sizeof *objects)) Die("too many units:", unit);
    snprintf(o->name, sizeof o->name, "%s", unit);
    snprintf(path, sizeof path, "%s/%s.o", dir, unit);
    o->file = LoadFile(path, &size);
    o->sections = (Section *)(o->file + ((ElfHeader *)o->file)->shoff);
    o->numSections = ((ElfHeader *)o->file)->shnum;
    o->place = calloc(o->numSections, sizeof *o->place);
    for (i = 0; i < o->numSections; i++) {
        const Section *s = &o->sections[i];
        const Output *out = FindOutput(SectionName(o, i));
        if (s->flags & SHF_ALLOC && (!out || !out->startAlign || out->reserved))
            Die("link.txt has no loaded section", SectionName(o, i));
        if (s->type != SHT_OVERLAY) o->place[i] = NOWHERE;
        if (s->type == SHT_SYMTAB) {
            o->syms = (ElfSym *)(o->file + s->offset);
            o->numSyms = s->size / sizeof(ElfSym);
            o->strings = (const char *)o->file + o->sections[s->link].offset;
        } else if (s->type == SHT_REGINFO) {
            o->gp = ((const RegInfo *)(o->file + s->offset))->gp;
        }
    }
    if (!o->syms) Die("no symbol table in", path);
    for (i = 0; i < o->numSyms; i++)
        if (o->syms[i].shndx == SHN_COMMON || o->syms[i].shndx == SHN_SCOMMON)
            Die("a common, which -fno-common does not give:", o->strings + o->syms[i].name);
    return o;
}

/* The table of the parts of the VU programs of a unit, NULL if it has none. */
static const Section *OverlayTable(const Object *o) {
    int i;
    for (i = 0; i < o->numSections; i++)
        if (o->sections[i].type == SHT_OVERLAY_TABLE) return &o->sections[i];
    return NULL;
}

/* The hash of a path in the name of an overlay. It was found by trying: it gives the seven numbers of the retail for
 * the paths of link.txt, four of which are in the debug information of the prototype. */
static u32 HashPath(const char *path) {
    u32 hash = 0;
    while (*path) hash = hash * 2 + (u8)*path++;
    return hash;
}

/* Takes an `overlay` line: gives the next part of the VU programs of the unit the name that it had in the original. */
static void NameOverlay(Object *o, const char *path, u32 line) {
    const Section *table = OverlayTable(o);
    Overlay *overlay = &overlays[numOverlays];
    int number = o->numOverlays++, i;
    if (!table || number >= (int)(table->size / sizeof(OverlayEntry))) return;           /* CheckOverlays() complains */
    if (numOverlays++ == (int)(sizeof overlays / sizeof *overlays)) Die("too many overlays:", o->name);
    overlay->unit = o;
    overlay->entry = (const OverlayEntry *)(o->file + table->offset) + number;
    for (i = 0; i < o->numSections; i++)
        if (!strcmp(SectionName(o, i), (char *)o->file + o->sections[table->link].offset + overlay->entry->name)) break;
    if (i == o->numSections || o->sections[i].type != SHT_OVERLAY)
        Die("a line of .DVP.ovlytab has no section in", o->name);
    overlay->shndx = i;
    overlay->lineAt = snprintf(overlay->name, sizeof overlay->name, OVERLAYS "..0x%x.%u.", overlay->entry->vma,
                               HashPath(path));
    overlay->lineDigits = sprintf(overlay->name + overlay->lineAt, "%u", line);
    sprintf(overlay->name + overlay->lineAt + overlay->lineDigits, ".%d", number);
}

/* Complains about each unit whose parts of VU programs are not as many as its `overlay` lines. */
static void CheckOverlays(void) {
    int i;
    for (i = 0; i < numObjects; i++) {
        const Section *table = OverlayTable(&objects[i]);
        int parts = table ? table->size / sizeof(OverlayEntry) : 0;
        if (objects[i].numOverlays != parts)
            Complain("PARTS  %s has %d parts of VU programs, and %d `overlay` lines\n", objects[i].name, parts,
                     objects[i].numOverlays);
    }
}

/* Complains about each file of the source that is not in the link order, and each unit that is not in the source. */
static void CheckSources(const char *path) {
    char line[512];
    int i;
    FILE *f = fopen(path, "r");
    if (!f) Die("cannot open", path);
    while (fgets(line, sizeof line, f)) {
        char *name = strrchr(line, '/');
        name = name ? name + 1 : line;
        name[strcspn(name, ".\r\n")] = 0;
        for (i = 0; i < numObjects && strcmp(objects[i].name, name); i++) {}
        if (i < numObjects && objects[i].hasSource) Complain("LEFT   two files of the source are called %s\n", name);
        else if (i < numObjects) objects[i].hasSource = 1;
        else if (name[0]) Complain("LEFT   %s is not in the link order\n", name);
    }
    fclose(f);
    for (i = 0; i < numObjects; i++)
        if (!objects[i].hasSource) Complain("NOFILE %s is in the link order, and has no source\n", objects[i].name);
}

static void ReadLinkOrder(const char *path, const char *dir) {
    char line[512];
    FILE *f = fopen(path, "r");
    if (!f) Die("cannot open", path);
    while (fgets(line, sizeof line, f)) {
        char word[64], name[64], kind[24], *comment = strstr(line, "//");
        Entry *entry = &entries[numEntries];
        u32 value, start, end;
        int ok = 1, used = 0;                         /* how much of the line was read: nothing may be left */
        if (comment) *comment = 0;
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, " %63s", word) != 1) continue;
        if (!strcmp(word, "base")) {
            ok = sscanf(line, " base 0x%x %n", &base, &used) == 1;
        } else if (!strcmp(word, "section")) {
            Output *out = &outputs[numOutputs];
            if (numOutputs++ == (int)(sizeof outputs / sizeof *outputs)) Die("too many sections:", line);
            ok = sscanf(line, " section %23s %n%u %n0x%x %n", out->name, &used, &out->startAlign, &used, &out->reserved,
                        &used) >= 1;
        } else if (!strcmp(word, "gp")) {
            ok = sscanf(line, " gp %63s 0x%x %n", name, &gpOffset, &used) == 2 && (gpSection = FindOutput(name));
        } else if (!strcmp(word, "library")) {
            if (sscanf(line, " library align %63s %u %n", name, &value, &used) == 2 && FindOutput(name))
                FindOutput(name)->libraryAlign = value;
            else
                ok = sscanf(line, " library entry 0x%x %n", &entryPoint, &used) == 1
                     || sscanf(line, " library registers 0x%x %n", &libraryRegisters, &used) == 1;
        } else if (!strcmp(word, "overlay")) {
            ok = numObjects && sscanf(line, " overlay %63s %u %n", name, &value, &used) == 2;
            if (ok) NameOverlay(&objects[numObjects - 1], name, value);
        } else {
            if (numEntries++ == (int)(sizeof entries / sizeof *entries)) Die("the link order is too long:", line);
            if (strcmp(word, "block")) {
                sscanf(line, " %*s %n", &used);
                if (line[used]) Die("cannot read the line", line);
                entry->unit = LoadObject(dir, word);
                continue;
            }
            ok = sscanf(line, " block %63s 0x%x 0x%x %n%23s", name, &start, &end, &used, kind) == 4
                 && (entry->out = FindOutput(name)) && entry->out->startAlign && !entry->out->reserved;
            if (!ok) Die("cannot read the line", line);
            entry->start = start;
            entry->end = end;
            snprintf(entry->what, sizeof entry->what, "%s", line + used);
            for (entry->from = FROM_LIBRARY; strcmp(kind, originNames[entry->from]); entry->from++)
                if (entry->from == FROM_MISSING) Die("no such kind of block:", line);
            continue;                                 /* the rest of the line is what the block is */
        }
        if (!ok || line[used]) Die("cannot read the line", line);
    }
    fclose(f);
    if (!base || !entryPoint || !gpSection) Die("link.txt needs `base`, `gp` and `library entry`:", path);
}

/* Takes a part of the file, from `at`, and notes where it comes from. */
static void AddPiece(u32 at, u32 size, int from, u32 addr, const char *section, const char *name, const Object *owner,
                     int shndx) {
    Piece *p;
    if (!size) return;
    if (at > CAPACITY || size > CAPACITY - at) Die("the file is too big, at", name);
    if (numPieces == capPieces) pieces = realloc(pieces, (capPieces = capPieces * 2 + 1024) * sizeof *pieces);
    p = &pieces[numPieces++];
    p->at = at;
    p->end = at + size;
    p->addr = addr;
    p->section = section;
    p->name = name;
    p->owner = owner;
    p->shndx = shndx;
    memset(origin + at, from, size);
    if (p->end > imageSize) imageSize = p->end;
}

/* Moves the end of a loaded section, and of its segment, to `addr` + `size`. Returns the place of `addr` in the
 * file. */
static u32 Extend(Output *out, u32 addr, u32 size) {
    Segment *segment = &segments[numSegments - 1];
    out->next = segment->end = addr + size;
    return segment->at + (addr - segment->start);
}

/* Puts what a unit has of a section at the next address that its alignment allows. */
static void PlaceUnit(Output *out, Object *o) {
    int i;
    for (i = 1; i < o->numSections; i++) {
        const Section *s = &o->sections[i];
        u32 at;
        if (!(s->flags & SHF_ALLOC) || strcmp(SectionName(o, i), out->name)) continue;
        o->place[i] = Align(out->next, s->align);
        out->type = s->type;
        out->flags |= s->flags;
        if (s->align > out->align) out->align = s->align;
        at = Extend(out, o->place[i], s->size);
        AddPiece(at, s->size, FROM_SOURCE, o->place[i], out->name, o->name, o, i);
        if (s->type != SHT_NOBITS) memcpy(image + at, o->file + s->offset, s->size);
    }
}

/* Copies the bytes of a block. The unit that follows is then in its place even if one before the block has the wrong
 * size, or is not there: that is why the block has to say where it starts. */
static void PlaceBlock(const Entry *entry) {
    Output *out = entry->out;
    u32 start = entry->start, end = entry->end;
    const u8 *bytes;
    if (out->next != start)
        Complain("EDGE   %s: what comes before the %s block ends at 0x%06x, and not at 0x%06x (%+d)\n", out->name,
                 originNames[entry->from], out->next, start, (int)(out->next - start));
    if (start < out->next) start = out->next;         /* what a unit put there stays */
    if (start > end) {
        Complain("OVERRUN %s: the units before the block up to 0x%06x end at 0x%06x (%s)\n", out->name, end, out->next,
                 entry->what);
    } else if (!(bytes = RetailBytes(start, end))) {
        Die("the retail does not have all the bytes of the block of", entry->what);
    } else {
        u32 at = Extend(out, start, end - start);
        AddPiece(at, end - start, entry->from, start, out->name, entry->what, NULL, 0);
        memcpy(image + at, bytes, end - start);
    }
}

/* Gives addresses to everything that is loaded, one section after the other, and puts it in the file. */
static void PlaceSections(void) {
    u32 next = base;
    int i, k, apart = 1;                              /* the section does not go on with the segment before */
    imageSize = sizeof(ElfHeader);
    for (i = 0; i < numOutputs; i++) {
        Output *out = &outputs[i];
        if (!out->startAlign) continue;
        out->start = out->next = Align(next, out->startAlign);
        if (out->reserved) {
            next = out->start + out->reserved;
            apart = 1;
            continue;
        }
        if (apart) {
            Segment *segment = &segments[numSegments++];
            if (numSegments > (int)(sizeof segments / sizeof *segments)) Die("too many segments, at", out->name);
            segment->start = out->start;
            segment->at = Align(imageSize, PAGE);
            segment->flags = PF_R;
            apart = 0;
        }
        out->at = Extend(out, out->start, 0);
        for (k = 0; k < numEntries; k++) {
            if (entries[k].unit) PlaceUnit(out, entries[k].unit);
            else if (entries[k].out == out) PlaceBlock(&entries[k]);
        }
        out->end = out->at + (out->next - out->start);
        if (out->flags & SHF_WRITE) segments[numSegments - 1].flags |= PF_W;
        if (out->flags & SHF_EXEC) segments[numSegments - 1].flags |= PF_X;
        next = out->next;
    }
    gp = gpSection->start + gpOffset;
}

static u32 AddString(Strings *strings, const char *s) {
    u32 at = strings->size;
    if (!at) at = strings->size = 1;
    if (at + strlen(s) + 1 > sizeof strings->text) Die("no room for the name", s);
    strcpy(strings->text + at, s);
    strings->size += strlen(s) + 1;
    return at;
}

/* Puts a table at the end of the file. Returns its place. */
static u32 PutTable(const void *data, u32 size, u32 align, const char *section, const char *name) {
    u32 at = Align(imageSize, align);
    AddPiece(at, size, FROM_LINKER, 0, section, name, NULL, 0);
    if (data) memcpy(image + at, data, size);
    return at;
}

/* Puts a section that is not loaded in the file, and fills in its header. */
static void PutSection(int number, u32 type, u32 flags, u32 align, u32 entsize, const void *data, u32 size) {
    Section *header = &headers[number];
    header->type = type;
    header->flags = flags;
    header->align = align;
    header->entsize = entsize;
    header->size = size;
    header->offset = PutTable(data, size, align, "section", sectionNames.text + header->name);
}

/* Marks the bytes of an overlay's name that are its line, which link.txt gives. */
static void MarkLine(const Overlay *overlay, u32 nameAt) {
    memset(origin + nameAt + overlay->lineAt, FROM_GIVEN, overlay->lineDigits);
}

/* The registers that the code uses, as each unit says for itself. */
static RegInfo MergeRegisters(void) {
    RegInfo all = { 0 };
    int i, k, n;
    for (i = 0; i < numObjects; i++) {
        for (k = 0; k < objects[i].numSections; k++) {
            const RegInfo *unit = (const RegInfo *)(objects[i].file + objects[i].sections[k].offset);
            if (objects[i].sections[k].type != SHT_REGINFO) continue;
            all.registers |= unit->registers;
            for (n = 0; n < 4; n++) all.coprocessors[n] |= unit->coprocessors[n];
        }
    }
    if (all.registers & libraryRegisters)
        Complain("GIVEN  the registers 0x%08x of link.txt are in the units\n", all.registers & libraryRegisters);
    all.registers |= libraryRegisters;
    all.gp = gp;
    return all;
}

/* Gives a header and a name to each section, in the order of link.txt, and makes the table of the overlays. */
static void NameSections(void) {
    int i, k;
    numHeaders = 1;                                   /* the first is empty */
    for (i = 0; i < numOutputs; i++) {
        outputs[i].header = numHeaders;
        if (strcmp(outputs[i].name, OVERLAYS)) {
            headers[numHeaders++].name = AddString(&sectionNames, outputs[i].name);
            continue;
        }
        firstOverlay = numHeaders;
        for (k = 0; k < numOverlays; k++) headers[numHeaders++].name = AddString(&sectionNames, overlays[k].name);
    }
    for (k = 0; k < numOverlays; k++) {
        const Object *o = overlays[k].unit;
        for (i = 0; i < o->numSections && strcmp(SectionName(o, i), ".vutext"); i++) {}
        if (i == o->numSections) Die("VU programs without a .vutext in", o->name);
        overlayTable[k].name = AddString(&overlayNames, overlays[k].name);
        overlayTable[k].lma = o->place[i] + overlays[k].entry->lma;
        overlayTable[k].vma = overlays[k].entry->vma;
    }
}

/* Fills in the headers of the sections that are loaded, and puts the others after them, in the order of link.txt. */
static void PlaceTables(void) {
    RegInfo registers = MergeRegisters();
    int i, k;
    for (i = 0; i < numOutputs; i++) {
        Output *out = &outputs[i];
        Section *header = &headers[out->header];
        if (out->startAlign && !out->reserved) {
            header->type = out->type;
            header->flags = out->flags;
            header->addr = out->start;
            header->offset = out->at;
            header->size = out->next - out->start;
            header->align = out->align;
            if (!out->libraryAlign) continue;
            if (out->libraryAlign <= out->align)
                Complain("GIVEN  %s: the units have the alignment of %u of link.txt\n", out->name, out->libraryAlign);
            header->align = out->libraryAlign;
            continue;
        }
        out->at = imageSize;
        if (out->reserved) {                          /* it takes room in the file, though nothing loads it */
            PutSection(out->header, SHT_NOBITS, 0, 1, 0, NULL, out->reserved);
            header->addr = out->start;
        } else if (!strcmp(out->name, ".reginfo")) {
            PutSection(out->header, SHT_REGINFO, 0, 4, 1, &registers, sizeof registers);
            if (libraryRegisters) memset(origin + header->offset, FROM_GIVEN, sizeof registers.registers);
        } else if (!strcmp(out->name, OVERLAYS)) {
            for (k = 0; k < numOverlays; k++) {
                const Object *o = overlays[k].unit;
                const Section *s = &o->sections[overlays[k].shndx];
                PutSection(firstOverlay + k, s->type, s->flags, s->align, 0, o->file + s->offset, s->size);
            }
        } else if (!strcmp(out->name, ".DVP.ovlytab")) {
            PutSection(out->header, SHT_OVERLAY_TABLE, SHF_WRITE, 4, sizeof *overlayTable, overlayTable,
                       numOverlays * sizeof *overlayTable);
            if (FindOutput(".DVP.ovlystrtab")) header->link = FindOutput(".DVP.ovlystrtab")->header;
        } else if (!strcmp(out->name, ".DVP.ovlystrtab")) {
            PutSection(out->header, SHT_STRTAB, SHF_WRITE, 1, 0, overlayNames.text, overlayNames.size);
            for (k = 0; k < numOverlays; k++) MarkLine(&overlays[k], header->offset + overlayTable[k].name);
        } else if (!strcmp(out->name, ".shstrtab")) {
            PutSection(out->header, SHT_STRTAB, 0, 1, 0, sectionNames.text, sectionNames.size);
            for (k = 0; k < numOverlays; k++) MarkLine(&overlays[k], header->offset + headers[firstOverlay + k].name);
        } else {
            Die("nothing here makes the section", out->name);
        }
        out->end = imageSize;
    }
}

/* Puts the headers of the sections at the end of the file, and those of the ELF and of the segments at the start. */
static void PlaceHeaders(void) {
    ElfHeader elf = { { 0x7f, 'E', 'L', 'F', 1, 1, 1 }, ET_EXEC, EM_MIPS, 1 };           /* 32 bits, little-endian */
    ProgramHeader programs[sizeof segments / sizeof *segments] = { { 0 } };
    int i;

    elf.shoff = Align(imageSize, 4);
    for (i = 0; i < numHeaders; i++)
        PutTable(&headers[i], sizeof *headers, 4, "header of", i ? sectionNames.text + headers[i].name : "no section");
    for (i = 0; i < numOutputs; i++)
        if (outputs[i].libraryAlign)
            memset(origin + elf.shoff + outputs[i].header * sizeof *headers + offsetof(Section, align), FROM_GIVEN,
                   sizeof headers->align);

    for (i = 0; i < numSegments; i++) {
        programs[i].type = PT_LOAD;
        programs[i].offset = segments[i].at;
        programs[i].vaddr = programs[i].paddr = segments[i].start;
        programs[i].filesz = programs[i].memsz = segments[i].end - segments[i].start;
        programs[i].flags = segments[i].flags;
        programs[i].align = PAGE;
    }
    AddPiece(sizeof elf, numSegments * sizeof *programs, FROM_LINKER, 0, "program", "headers", NULL, 0);
    memcpy(image + sizeof elf, programs, numSegments * sizeof *programs);

    elf.entry = entryPoint;
    elf.phoff = elf.ehsize = sizeof elf;
    for (i = 0; i < numObjects; i++) elf.flags |= ((const ElfHeader *)objects[i].file)->flags;
    elf.phentsize = sizeof *programs;
    elf.phnum = numSegments;
    elf.shentsize = sizeof *headers;
    elf.shnum = numHeaders;
    if (FindOutput(".shstrtab")) elf.shstrndx = FindOutput(".shstrtab")->header;
    AddPiece(0, sizeof elf, FROM_LINKER, 0, "ELF", "header", NULL, 0);
    memcpy(image, &elf, sizeof elf);
    memset(origin + offsetof(ElfHeader, entry), FROM_GIVEN, sizeof elf.entry);
}

/* Whether this unit defines a symbol, and the address. */
static int OwnAddress(const Object *o, const ElfSym *s, u32 *addr) {
    if (s->shndx == 0 || s->shndx >= o->numSections || o->place[s->shndx] == NOWHERE) return 0;
    *addr = o->place[s->shndx] + s->value;
    return 1;
}

static void Define(const char *name, u32 addr, const Object *owner) {
    if (numDefined == capDefined)
        defined = realloc(defined, (capDefined = capDefined * 2 + 4096) * sizeof *defined);
    defined[numDefined].name = (char *)name;
    defined[numDefined].addr = addr;
    defined[numDefined++].owner = owner;
}

/* Lists what the units define, and compares it with symbols.txt. */
static void CollectDefined(void) {
    int i, k;
    Define("_gp", gp, &linkOrder);
    for (i = 0; i < numObjects; i++) {
        const Object *o = &objects[i];
        for (k = 0; k < o->numSyms; k++) {
            const ElfSym *s = &o->syms[k];
            u32 addr;
            if (s->info >> 4 == STB_GLOBAL && OwnAddress(o, s, &addr)) Define(o->strings + s->name, addr, o);
        }
    }
    qsort(defined, numDefined, sizeof *defined, CompareNames);
    for (i = 0; i < numDefined; i++) {
        const Name *n = &defined[i], *k = Find(known, numKnown, n->name);
        if (i && !strcmp(n->name, n[-1].name))
            Complain("TWICE  %s is defined by %s and by %s\n", n->name, n[-1].owner->name, n->owner->name);
        if (!k)
            Complain("NOADDR %s (%s): linked at 0x%06x, and symbols.txt does not have it\n", n->name, n->owner->name,
                     n->addr);
        else if (k->addr != n->addr)
            Complain("MOVED  %s (%s): linked at 0x%06x, and it is at 0x%06x (%+d)\n", n->name, n->owner->name, n->addr,
                     k->addr, (int)(n->addr - k->addr));
    }
}

static u32 SymbolAddress(const Object *o, const ElfSym *s) {
    const char *name = o->strings + s->name;
    const Name *n;
    long at;
    u32 addr;
    if (OwnAddress(o, s, &addr)) return addr;
    if (s->shndx != 0) {
        Complain("LOST   %s: `%s` is in a section that is not loaded\n", o->name, name);
        return 0;
    }
    if ((n = Find(defined, numDefined, name))) return n->addr;
    if (!(n = Find(known, numKnown, name))) {
        Complain("UNDEF  %s: `%s` has no address\n", o->name, name);
        return 0;
    }
    at = FileOffset(n->addr);
    if (n->addr < VU_MEMORY || (at >= 0 && origin[at] == FROM_SOURCE))
        Complain("STRAY  %s: `%s` (0x%06x) is in %s, and no unit defines it\n", o->name, name, n->addr,
                 n->addr < VU_MEMORY ? "the VU programs" : "the bytes of a unit");
    return n->addr;
}

static void Relocate(const Object *o) {
    int i, r;
    for (i = 0; i < o->numSections; i++) {
        const Section *relocs = &o->sections[i];
        const Rel *rels = (const Rel *)(o->file + relocs->offset);
        int count = relocs->size / sizeof(Rel);
        const u8 *from;
        u8 *to;
        if ((relocs->type != SHT_REL && relocs->type != SHT_RELA) || !count) continue;
        if (!(o->sections[relocs->info].flags & SHF_ALLOC)) continue;    /* debug data, or a table that is made here */
        if (relocs->type == SHT_RELA) {
            Complain("RELOC  %s: %s has the addends apart, and nothing here reads them\n", o->name,
                     SectionName(o, i));
            continue;
        }
        from = o->file + o->sections[relocs->info].offset;
        to = image + FileOffset(o->place[relocs->info]);
        for (r = 0; r < count; r++) {
            const ElfSym *s = &o->syms[rels[r].info >> 8];
            u32 type = rels[r].info & 255, word = *(const u32 *)(from + rels[r].offset);
            u32 target = SymbolAddress(o, s), result;
            int k;
            switch (type) {
            case R_32:
                result = word + target;
                break;
            case R_26:
                result = (word & 0xfc000000) | ((((word & 0x3ffffff) << 2) + target) >> 2 & 0x3ffffff);
                break;
            case R_LO16:
                result = (word & 0xffff0000) | ((word + target) & 0xffff);
                break;
            case R_HI16:                              /* the low half is that of the next LO16 in the table */
                for (k = r + 1; k < count && (rels[k].info & 255) == R_HI16; k++) {}
                if (k == count || (rels[k].info & 255) != R_LO16 || rels[k].info >> 8 != rels[r].info >> 8) {
                    Complain("HALF   %s: a HI16 at +0x%x has no LO16\n", o->name, rels[r].offset);
                    k = r;
                }
                target += (word << 16) + (u32)(int)*(const short *)(from + rels[k].offset);
                result = (word & 0xffff0000) | (target + 0x8000) >> 16;
                break;
            case R_GPREL16:
            case R_LITERAL: {
                int offset = (int)(target + (u32)(int)(short)word + (s->info >> 4 ? 0 : o->gp) - gp);
                if (offset < -0x8000 || offset > 0x7fff)
                    Complain("FAR    %s: +0x%x does not reach `%s` from $gp\n", o->name, rels[r].offset,
                             o->strings + s->name);
                result = (word & 0xffff0000) | (offset & 0xffff);
                break;
            }
            case R_DVP_U15_S3:                        /* a label of a VU program, in pairs: bits 0-10, and 21-24 */
                target = target / 8 + ((word >> 10 & 0x7800) | (word & 0x7ff));
                result = (word & ~0x1e007ff) | (target & 0x7800) << 10 | (target & 0x7ff);
                break;
            default:
                Complain("RELOC  %s: type %u at +0x%x\n", o->name, type, rels[r].offset);
                continue;
            }
            *(u32 *)(to + rels[r].offset) = result;
        }
    }
}

/* The function or variable of the unit that holds an address, or the last one before it. */
static const char *NameAt(const Piece *p, u32 addr) {
    const Object *o = p->owner;
    const char *best = "?";
    u32 bestAddr = 0;
    int i;
    for (i = 0; i < o->numSyms; i++) {
        const ElfSym *s = &o->syms[i];
        const char *name = o->strings + s->name;
        u32 a;
        if (s->shndx != p->shndx || (s->info & 15) == STT_SECTION || !name[0] || !strcmp(name, "gcc2_compiled.")
            || !strcmp(name, "__gnu_compiled_c") || name[0] == '$' || name[0] == '.' || !OwnAddress(o, s, &a)) continue;
        if (a <= addr && a >= bestAddr) {
            best = name;
            bestAddr = a;
        }
    }
    return best;
}

static int ComparePieces(const void *a, const void *b) {
    u32 x = ((const Piece *)a)->at, y = ((const Piece *)b)->at;
    return (x > y) - (x < y);
}

/* Prints `count` bytes that differ, the first at `first`, in `name` of a part of the file, or in no part. */
static void PrintDifference(const Piece *p, const char *name, u32 first, int count) {
    if (!name)
        printf("DIFF   file +0x%06x: %d bytes that nothing put there\n", first, count);
    else if (p->owner)
        printf("DIFF   0x%06x %s: %d bytes, in or after %s\n", p->addr + (first - p->at), p->name, count, name);
    else
        printf("DIFF   file +0x%06x: %d bytes, in %s %s\n", first, count, p->section, name);
}

/* Compares the file with the retail. Prints one line for each function, variable, table or header that differs, and
 * returns the number of bytes. */
static int PrintDifferences(void) {
    u32 size = imageSize > retailSize ? imageSize : retailSize, at, first = 0;
    const Piece *p = pieces, *lastPiece = NULL;
    const char *last = NULL;
    int total = 0, count = 0;
    if (imageSize != retailSize) Complain("SIZE   the file has %u bytes, and the retail %u\n", imageSize, retailSize);
    for (at = 0; at < size; at++) {
        const char *name = NULL;
        if (at < imageSize && at < retailSize && image[at] == retail[at]) continue;
        while (p < pieces + numPieces && p->end <= at) p++;
        if (p < pieces + numPieces && p->at <= at) name = p->owner ? NameAt(p, p->addr + (at - p->at)) : p->name;
        if (count && (name != last || p != lastPiece)) {
            PrintDifference(lastPiece, last, first, count);
            count = 0;
        }
        if (!count++) first = at;
        last = name;
        lastPiece = p;
        total++;
    }
    if (count) PrintDifference(lastPiece, last, first, count);
    return total;
}

/* Lists the parts of the file: those that are loaded by their addresses, and the others by their place in it. */
static void PrintMap(void) {
    int i;
    for (i = 0; i < numPieces; i++) {
        const Piece *p = &pieces[i];
        if (p->addr) fprintf(map, "%06x-%06x %-8s %s\n", p->addr, p->addr + (p->end - p->at), p->section, p->name);
        else fprintf(map, "file +%06x-%06x %s %s\n", p->at, p->end, p->section, p->name);
    }
}

static void PrintRow(const char *name, const u32 *count) {
    int from;
    printf("%-15s", name);
    for (from = 1; from < NUM_ORIGINS; from++) printf(" %9u", count[from]);
    printf(" %9u\n", count[FROM_NOTHING]);
}

/* Prints how many bytes come from where. */
static void PrintTable(void) {
    u32 all[NUM_ORIGINS] = { 0 }, rest[NUM_ORIGINS], at, copied;
    int k, from;
    printf("%-15s", "section");
    for (from = 1; from < NUM_ORIGINS; from++) printf(" %9s", originNames[from]);
    printf(" %9s\n", originNames[FROM_NOTHING]);
    for (at = 0; at < imageSize; at++) all[origin[at]]++;
    memcpy(rest, all, sizeof rest);
    for (k = 0; k < numOutputs; k++) {
        u32 count[NUM_ORIGINS] = { 0 };
        for (at = outputs[k].at; at < outputs[k].end; at++) count[origin[at]]++;
        for (from = 0; from < NUM_ORIGINS; from++) rest[from] -= count[from];
        if (outputs[k].at != outputs[k].end) PrintRow(outputs[k].name, count);
    }
    PrintRow("headers", rest);
    PrintRow("all", all);
    copied = all[FROM_LIBRARY] + all[FROM_PICTURE] + all[FROM_MISSING] + all[FROM_GIVEN];
    printf("file: %u bytes, %u made from the source and link.txt, %u copied from the retail\n", imageSize,
           imageSize - copied, copied);
}

int main(int argc, char **argv) {
    const char *retailPath = NULL, *symbolPath = NULL, *dir = NULL, *sourcePath = NULL;
    const char *imagePath = NULL, *mapPath = NULL;
    int i, bad, k;
    for (i = 1; i + 1 < argc && argv[i][0] == '-'; i += 2) {
        switch (argv[i][1]) {
        case 'r': retailPath = argv[i + 1]; break;
        case 's': symbolPath = argv[i + 1]; break;
        case 'd': dir = argv[i + 1]; break;
        case 'u': sourcePath = argv[i + 1]; break;
        case 'o': imagePath = argv[i + 1]; break;
        case 'm': mapPath = argv[i + 1]; break;
        default: Die("unknown option", argv[i]);
        }
    }
    if (!retailPath || !symbolPath || !dir || i != argc - 1) Die("usage: see the top of", "tools/link.c");
    if (mapPath && !(map = fopen(mapPath, "w"))) Die("cannot write", mapPath);
    retail = LoadFile(retailPath, &retailSize);
    LoadKnown(symbolPath);
    ReadLinkOrder(argv[i], dir);
    CheckOverlays();
    if (sourcePath) CheckSources(sourcePath);
    PlaceSections();
    CollectDefined();
    for (k = 0; k < numObjects; k++) Relocate(&objects[k]);
    NameSections();
    PlaceTables();
    PlaceHeaders();
    qsort(pieces, numPieces, sizeof *pieces, ComparePieces);
    bad = PrintDifferences();
    if (map) PrintMap();
    if (map) fclose(map);
    PrintTable();
    if (imagePath) {
        FILE *f = fopen(imagePath, "wb");
        if (!f || fwrite(image, 1, imageSize, f) != imageSize) Die("cannot write", imagePath);
        fclose(f);
    }
    printf("%d units linked, %d problems, %d bytes differ\n", numObjects, errors, bad);
    return errors || bad ? 1 : 0;
}
