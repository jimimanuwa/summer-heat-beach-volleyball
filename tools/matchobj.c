/* matchobj.c -- compare compiled EE objects with the retail executable, function by function.
 *
 * usage: matchobj -r <retail elf> -f <functions.csv> -s <symbols.txt> [-a <list>]
 *                 [-o <image>] [-d <name> <dir>] [-q] obj...
 *
 * Each function symbol defined in an object is looked up in symbols.txt, relocated to its retail address and
 * compared word by word. Relocations against named symbols must reach the address symbols.txt gives them.
 * Relocations against a section (string pools, jump tables, statics) must reach one retail address per datum,
 * and the datum's contents must equal retail's there. Functions that share a retail address (the forms of `dc try`,
 * each named <function>__N) are alternatives: none of them sees the addresses the others gave section data, so a
 * form scores the same alone (PER=1) as among others in one file. A build has one function per address.
 * The functions that -a lists are assembly in the original: they must match too, but are counted apart.
 * Two names for one address are reported (ALIAS) and fail the run.
 * A function that differs is printed with the similarity (LCS of the words) and `-a +b`: the instructions of ours and
 * of retail's left out of the alignment, the `-` and `+` lines of `dc diff <name> 0`; then the same count with the
 * register fields blind (`registers aside -c +d`, see MaskRegisters): 0 there means the residue is registers only,
 * and what is left counts instructions that differ, or stand elsewhere, whatever their registers.
 * Initialized data objects must equal retail's whole, pointers and the strings that they reach included. The address
 * is that of symbols.txt, or for a static the one that the code gave it; a static that no code reaches is not compared, and is
 * printed as UNPLACED.
 *
 * -o writes the retail image with every compared function replaced by its compiled bytes: the byte gate hashes
 *    that file. -d writes <dir>/mine.bin and <dir>/retail.bin for one function. -q prints only non-matches.
 *
 * Exit status: 0 all match, 1 some do not, 2 usage or input error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

typedef struct { char name[128]; u32 addr; } Symbol;
typedef struct { u32 addr, size; } Function;
typedef struct { u32 name, type, flags, addr, offset, size, link, info, align, entsize; } Section;
typedef struct { u32 name, value, size; u8 info, other; u16 shndx; } ElfSym;
typedef struct { u32 offset, info; } Rel;
typedef struct { int sec; u32 offset, retail; int owner; u32 ownerAddr; } Datum;

enum { R_32 = 2, R_26 = 4, R_HI16 = 5, R_LO16 = 6, R_GPREL16 = 7, R_LITERAL = 8 };

#define RETAIL_GP 0x3cbdf0u

static u8 *retail, *image;
static long retailSize;
static Symbol *symbols;
static int numSymbols;
static Function *functions;
static int numFunctions;
static const char *asmPath;

static u8 *obj;
static Section *sections;
static int numSections;
static ElfSym *elfSyms;
static int numElfSyms;
static char *elfStr;
static Datum data[65536];
static int numData;
static int curOwner = -1;                  /* the function being relocated (symbol index), -1 for none */
static u32 curAddr;                        /* and its retail address */
static char note[256];

static void Die(const char *what, const char *arg) {
    fprintf(stderr, "matchobj: %s %s\n", what, arg);
    exit(2);
}

static u8 *LoadFile(const char *path, long *size) {
    FILE *f = fopen(path, "rb");
    u8 *p;
    if (!f) Die("cannot open", path);
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    rewind(f);
    p = calloc(*size + 4, 1);
    if (!p || fread(p, 1, *size, f) != (size_t)*size) Die("cannot read", path);
    fclose(f);
    return p;
}

/* File offset of a retail virtual address, or -1. */
static long RetailOffset(u32 va) {
    u32 phoff = *(u32 *)(retail + 28), i;
    for (i = 0; i < *(u16 *)(retail + 44); i++) {
        u32 *ph = (u32 *)(retail + phoff + i * 32);
        if (ph[0] == 1 && va >= ph[2] && va < ph[2] + ph[4]) return ph[1] + (va - ph[2]);
    }
    return -1;
}

static u32 RetailWord(u32 va) {
    long o = RetailOffset(va);
    return o < 0 ? 0 : *(u32 *)(retail + o);
}

static int CompareSymbolName(const void *a, const void *b) {
    return strcmp(((const Symbol *)a)->name, ((const Symbol *)b)->name);
}

static void LoadSymbols(const char *path) {
    char line[512], name[128];
    u32 addr;
    int cap = 0, i;
    FILE *f = fopen(path, "r");
    if (!f) Die("cannot open", path);
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, " %127[^ =] = 0x%x", name, &addr) != 2 || name[0] == '/') continue;
        if (numSymbols == cap) symbols = realloc(symbols, (cap = cap * 2 + 1024) * sizeof *symbols);
        strcpy(symbols[numSymbols].name, name);
        symbols[numSymbols++].addr = addr;
    }
    fclose(f);
    qsort(symbols, numSymbols, sizeof *symbols, CompareSymbolName);
    for (i = 1; i < numSymbols; i++)
        if (!strcmp(symbols[i].name, symbols[i - 1].name) && symbols[i].addr != symbols[i - 1].addr)
            Die("symbol has two addresses:", symbols[i].name);
}

static int CompareSymbolAddress(const void *a, const void *b) {
    u32 x = ((const Symbol *)a)->addr, y = ((const Symbol *)b)->addr;
    return (x > y) - (x < y);
}

/* Prints addresses that have two names: two declarations of one object, which rule R2 forbids. */
static int ReportAliases(void) {
    Symbol *byAddress = malloc(numSymbols * sizeof *byAddress);
    int i, count = 0;
    memcpy(byAddress, symbols, numSymbols * sizeof *byAddress);
    qsort(byAddress, numSymbols, sizeof *byAddress, CompareSymbolAddress);
    for (i = 1; i < numSymbols; i++)
        if (byAddress[i].addr == byAddress[i - 1].addr && strcmp(byAddress[i].name, byAddress[i - 1].name)) {
            printf("ALIAS  0x%06x has two names: %s and %s\n", byAddress[i].addr, byAddress[i - 1].name, byAddress[i].name);
            count++;
        }
    free(byAddress);
    return count;
}

static Symbol *FindSymbol(const char *name) {
    Symbol key;
    strncpy(key.name, name, sizeof key.name - 1);
    key.name[sizeof key.name - 1] = 0;
    return numSymbols ? bsearch(&key, symbols, numSymbols, sizeof key, CompareSymbolName) : NULL;
}

static void LoadFunctions(const char *path) {
    char line[256];
    int cap = 0;
    FILE *f = fopen(path, "r");
    if (!f) Die("cannot open", path);
    while (fgets(line, sizeof line, f)) {
        u32 a, s;
        if (sscanf(line, "0x%x,0x%x", &a, &s) != 2) continue;
        if (numFunctions == cap) functions = realloc(functions, (cap = cap * 2 + 1024) * sizeof *functions);
        functions[numFunctions].addr = a;
        functions[numFunctions++].size = s;
    }
    fclose(f);
}

/* Is this one of the functions that were written in assembly? The list has one name per line. */
static int IsOriginalAsm(const char *name) {
    static char names[256][128];
    static int count = -1;
    int i;
    if (count < 0) {
        FILE *f = asmPath ? fopen(asmPath, "r") : NULL;
        if (asmPath && !f) Die("cannot open", asmPath);
        for (count = 0; f && count < 256 && fscanf(f, " %127s", names[count]) == 1; count++) {}
        if (count == 256) Die("too many names in", asmPath);
        if (f) fclose(f);
    }
    for (i = 0; i < count; i++)
        if (!strcmp(names[i], name)) return 1;
    return 0;
}

static u32 RetailSize(u32 addr) {
    int i;
    for (i = 0; i < numFunctions; i++)
        if (functions[i].addr == addr) return functions[i].size;
    return 0;
}

static void LoadObject(const char *path) {
    long size;
    int i;
    free(obj);
    obj = LoadFile(path, &size);
    if (size < 52 || memcmp(obj, "\177ELF", 4)) Die("not an ELF object:", path);
    sections = (Section *)(obj + *(u32 *)(obj + 32));
    numSections = *(u16 *)(obj + 48);
    elfSyms = NULL;
    for (i = 0; i < numSections; i++) {
        if (sections[i].type != 2) continue;
        elfSyms = (ElfSym *)(obj + sections[i].offset);
        numElfSyms = sections[i].size / sizeof(ElfSym);
        elfStr = (char *)(obj + sections[sections[i].link].offset);
    }
    if (!elfSyms) Die("no symbol table in", path);
    numData = 0;
}

static const char *SectionName(int i) {
    return (char *)obj + sections[*(u16 *)(obj + 50)].offset + sections[i].name;
}

static int IsCode(int sec) {
    return sec > 0 && sec < numSections && sections[sec].type == 1 && (sections[sec].flags & 4);
}

static Rel *SectionRels(int sec, int *count) {
    int i;
    for (i = 0; i < numSections; i++) {
        if (sections[i].type == 9 && (int)sections[i].info == sec) {
            *count = sections[i].size / 8;
            return (Rel *)(obj + sections[i].offset);
        }
    }
    *count = 0;
    return NULL;
}

/* The $gp value the assembler assumed, from .reginfo. */
static u32 ObjectGp(void) {
    int i;
    for (i = 0; i < numSections; i++)
        if (sections[i].type == 0x70000006) return *(u32 *)(obj + sections[i].offset + 20);
    return 0;
}

/* Is this symbol a function (or an untyped code label the assembler exported as one)? */
static int IsFunctionSym(const ElfSym *s) {
    const char *n = elfStr + s->name;
    return IsCode(s->shndx) && (s->info & 15) != 3 && n[0] && n[0] != '$' && n[0] != '.' && n[0] != '@'
           && strcmp(n, "gcc2_compiled.") && strcmp(n, "__gnu_compiled_c") && strcmp(n, "__gnu_compiled_cplusplus");
}

/* Retail address of an offset in one of this object's code sections; 0 if its function has no address. */
static u32 CodeAddress(int sec, u32 offset) {
    ElfSym *best = NULL;
    Symbol *s;
    int i;
    for (i = 0; i < numElfSyms; i++)
        if (elfSyms[i].shndx == sec && IsFunctionSym(&elfSyms[i]) && elfSyms[i].value <= offset
            && (!best || elfSyms[i].value > best->value))
            best = &elfSyms[i];
    if (!best || !(s = FindSymbol(elfStr + best->name))) return 0;
    return s->addr + (offset - best->value);
}

/* Does the current function see what another one recorded about section data? Not when the other one is an
 * alternative form of it, at the same retail address (the forms of `dc try`): each form is scored as if alone. */
static int Visible(const Datum *d) {
    return curOwner < 0 || d->owner == curOwner || d->ownerAddr != curAddr;
}

/* Does the datum at sec+offset hold the same contents as retail at `va`? The datum runs to the next symbol,
 * the next datum already referenced, or the end of its string. */
static int DatumMatches(int sec, u32 offset, u32 va) {
    const Section *s = &sections[sec];
    u32 end = s->size, i;
    int numRels, r, strings = 1;
    Rel *rels = SectionRels(sec, &numRels);
    if (s->type == 8) return 1;                       /* .bss and .sbss have no contents */
    for (r = 0; r < numRels; r++)
        if (rels[r].offset == offset) strings = 0;
    if (!strings) {                                   /* a run of pointers: jump table or table of addresses */
        u32 o = offset;
        for (r = 0; r < numRels; r++) {
            ElfSym *sym;
            u32 want, addend;
            if (rels[r].offset != o || (rels[r].info & 255) != R_32) continue;
            if (o != offset && RetailWord(va + o - offset) == 0) break;
            sym = &elfSyms[rels[r].info >> 8];
            addend = *(u32 *)(obj + s->offset + o);
            if (IsCode(sym->shndx)) {
                want = CodeAddress(sym->shndx, sym->value + addend);
            } else {
                Symbol *named = FindSymbol(elfStr + sym->name);
                if (!named) return 1;
                want = named->addr + addend;
            }
            if (want && RetailWord(va + o - offset) != want) {
                /* Adjacent tables run together in the section; only the first entries must agree. */
                return o - offset >= 12;
            }
            o += 4;
        }
        return 1;
    }
    for (i = 0; i < (u32)numData; i++)
        if (data[i].sec == sec && data[i].offset > offset && data[i].offset < end && Visible(&data[i]))
            end = data[i].offset;
    for (i = offset; i < end; i++) {
        long o = RetailOffset(va + i - offset);
        if (o < 0) return 0;
        if (obj[s->offset + i] != retail[o]) return i - offset >= 4 && obj[s->offset + i - 1] == 0;
        if (obj[s->offset + i] == 0 && i - offset >= 4) return 1;
    }
    return 1;
}

/* Retail address of an offset in a data section, from the addresses symbols.txt gives the objects there: from the
 * object it lies in, or with `anywhere` from any object of the section (a table pointer biased by its first index
 * points outside its table, and a unit's data is contiguous). 0 if nothing there has an address. */
static u32 ObjectAddress(int sec, u32 offset, int anywhere) {
    int i;
    for (i = 0; i < numElfSyms; i++) {
        const ElfSym *o = &elfSyms[i];
        Symbol *known;
        if ((o->info & 15) != 1 || o->shndx != sec) continue;
        if (!anywhere && (offset < o->value || offset >= o->value + o->size)) continue;
        if ((known = FindSymbol(elfStr + o->name))) return known->addr + (offset - o->value);
    }
    return 0;
}

/* Address a relocation must reach. Section-relative data takes the address retail implies, once, and is then
 * held to it, except by an alternative form of the function that fixed it (see Visible). Returns 0 and leaves a
 * note when the target cannot be accepted. */
static u32 Target(const ElfSym *sym, u32 addend, u32 implied) {
    const char *name = elfStr + sym->name;
    Symbol *s = name[0] ? FindSymbol(name) : NULL;
    u32 offset;
    int i;
    if (s) return s->addr + addend;
    if (IsCode(sym->shndx)) {
        u32 a = CodeAddress(sym->shndx, sym->value + addend);
        if (!a) sprintf(note, "static function without an address in symbols.txt");
        return a;
    }
    if (sym->shndx == 0 || sym->shndx >= 0xff00) {
        sprintf(note, "`%.100s` has no address in symbols.txt (retail: 0x%06x)", name, implied - addend);
        return 0;
    }
    offset = sym->value + addend;
    if ((i = ObjectAddress(sym->shndx, offset, 0)) != 0) return i;
    for (i = 0; i < numData; i++) {
        if (data[i].sec != sym->shndx || data[i].offset != offset || !Visible(&data[i])) continue;
        if (data[i].retail != implied)
            sprintf(note, "%s+0x%x reaches both 0x%06x and 0x%06x", SectionName(sym->shndx), offset,
                    data[i].retail, implied);
        return data[i].retail;
    }
    if (!DatumMatches(sym->shndx, offset, implied)) {
        sprintf(note, "contents of %s+0x%x differ from retail 0x%06x", SectionName(sym->shndx), offset, implied);
        return 0;
    }
    if (numData < 65536) {
        data[numData].sec = sym->shndx;
        data[numData].offset = offset;
        data[numData].owner = curOwner;
        data[numData].ownerAddr = curAddr;
        data[numData++].retail = implied;
    }
    return implied;
}

/* The HI16 that goes with the LO16 rels[lo], as an index, or -1. The assembler lists each HI16 just ahead of a LO16
 * on the same address, which may belong to another function when several functions use that address; so the pair
 * is found by symbol and low half, and the table order only tells which low half a HI16 was written for. */
static int FindHi(const Rel *rels, int n, int lo, int sec, u32 start, u32 end) {
    const u8 *text = obj + sections[sec].offset;
    int i, k, best = -1, bestRank = -1;
    for (i = 0; i < n; i++) {
        int rank = 0;
        if ((rels[i].info & 255) != R_HI16 || rels[i].info >> 8 != rels[lo].info >> 8) continue;
        if (rels[i].offset < start || rels[i].offset >= end) continue;
        for (k = i + 1; k < n && (rels[k].info & 255) == R_HI16; k++) {}
        if (k < n && rels[k].info >> 8 == rels[lo].info >> 8
            && *(const short *)(text + rels[k].offset) == *(const short *)(text + rels[lo].offset)) rank += 2;
        if (rels[i].offset < rels[lo].offset) rank += 1;
        if (rank > bestRank || (rank == bestRank && (rank & 1) && rels[i].offset > rels[best].offset)) {
            best = i;
            bestRank = rank;
        }
    }
    return best;
}

/* The low half that the HI16 rels[i] was listed for: that of the first LO16 after it. Returns 0 if it has none. */
static int ListedLow(const Rel *rels, int n, int i, int sec, short *low) {
    int k;
    for (k = i + 1; k < n && (rels[k].info & 255) == R_HI16; k++) {}
    if (k == n || (rels[k].info & 255) != R_LO16 || rels[k].info >> 8 != rels[i].info >> 8) return 0;
    *low = *(const short *)(obj + sections[sec].offset + rels[k].offset);
    return 1;
}

/* Applies this function's relocations to `code`, using retail's words only to place section-relative data. */
static void Relocate(u32 *code, int words, int sec, u32 start, u32 addr) {
    int n, i, k;
    u32 end = start + words * 4;
    Rel *rels = SectionRels(sec, &n);
    char *paired = calloc(n + 1, 1);
    for (i = 0; i < n; i++) {
        u32 type = rels[i].info & 255, off = rels[i].offset - start, w, r;
        const ElfSym *sym = &elfSyms[rels[i].info >> 8];
        if (rels[i].offset < start || off >= (u32)words * 4) continue;
        w = code[off / 4];
        r = RetailWord(addr + off);
        if (type == R_26) {
            u32 t = Target(sym, (w & 0x3ffffff) << 2, (r & 0x3ffffff) << 2);
            code[off / 4] = (w & 0xfc000000) | ((t >> 2) & 0x3ffffff);
        } else if (type == R_GPREL16 || type == R_LITERAL) {
            u32 gp0 = sym->info >> 4 ? 0 : ObjectGp();    /* a local symbol's addend is relative to the object's $gp */
            u32 t = Target(sym, (u32)(int)(short)w + gp0, RETAIL_GP + (u32)(int)(short)r);
            code[off / 4] = (w & 0xffff0000) | ((t - RETAIL_GP) & 0xffff);
        } else if (type == R_LO16) {
            u32 hiOff, hi, t;
            if ((k = FindHi(rels, n, i, sec, start, end)) < 0) {
                sprintf(note, "LO16 without HI16 at +0x%x", off);
                continue;
            }
            hiOff = rels[k].offset - start;
            hi = *(u32 *)(obj + sections[sec].offset + rels[k].offset);
            t = Target(sym, (hi << 16) + (u32)(int)(short)w, (RetailWord(addr + hiOff) << 16) + (u32)(int)(short)r);
            code[off / 4] = (w & 0xffff0000) | (t & 0xffff);
            code[hiOff / 4] = (hi & 0xffff0000) | (((t + 0x8000) >> 16) & 0xffff);
            paired[k] = 1;
        }
    }
    for (i = 0; i < n; i++) {                         /* a HI16 whose LO16 is shared with another HI16 */
        u32 off = rels[i].offset - start, w;
        short low, otherLow;
        int hasLow;
        if ((rels[i].info & 255) != R_HI16 || rels[i].offset < start || rels[i].offset >= end || paired[i]) continue;
        w = code[off / 4];
        hasLow = ListedLow(rels, n, i, sec, &low);
        for (k = 0; k < n; k++) {
            if ((rels[k].info & 255) != R_HI16 || rels[k].info >> 8 != rels[i].info >> 8 || !paired[k]) continue;
            /* two members of one object have the same symbol: the addends tell them apart */
            if (hasLow && ListedLow(rels, n, k, sec, &otherLow)
                && (low != otherLow
                    || (*(u32 *)(obj + sections[sec].offset + rels[k].offset) & 0xffff) != (w & 0xffff))) continue;
            code[off / 4] = (w & 0xffff0000) | (code[(rels[k].offset - start) / 4] & 0xffff);
            break;
        }
        if (k == n) sprintf(note, "HI16 without LO16 at +0x%x", off);
    }
    free(paired);
}

/* Length of the longest common subsequence of instruction words: the instructions `dc diff` aligns. Branches encode
 * their targets relative to themselves, so equal words are equal lines of the diff, and the lines that differ are
 * n - LCS on our side (the `-` lines) and m - LCS on retail's (the `+` lines). */
static int CommonLength(const u32 *a, int n, const u32 *b, int m) {
    int *row = calloc(m + 1, sizeof *row), i, j, best;
    if (!n || !m || !row) {
        free(row);
        return 0;
    }
    for (i = 0; i < n; i++) {
        int diag = 0;
        for (j = 0; j < m; j++) {
            int up = row[j + 1];
            row[j + 1] = a[i] == b[j] ? diag + 1 : up > row[j] ? up : row[j];
            diag = up;
        }
    }
    best = row[m];
    free(row);
    return best;
}

/* A general register field as its class: $zero, $gp, $sp and $ra keep their numbers (the ABI fixes them), every
 * other register is the same. */
static u32 GprClass(u32 r) {
    return r == 0 || r == 28 || r == 29 || r == 31 ? r : 1;
}

/* The instruction with its register fields blind: general registers by GprClass, floating-point, COP0 and VU0
 * registers all alike. Opcodes, immediates, shift amounts, branch offsets and relocated targets stay. Two
 * instructions that differ only in the registers the allocator chose come out equal. */
static u32 MaskRegisters(u32 w) {
    u32 op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, fn = w & 63;
    u32 gpr3 = w & ~0x03fff800u, gpr2 = w & ~0x03ff0000u;
    switch (op) {
    case 0:                                           /* SPECIAL: rs, rt, rd; the shift amount stays */
        if (fn == 0x0c || fn == 0x0d || fn == 0x0f) return w;          /* syscall, break and sync codes */
        /* fall through */
    case 28:                                          /* MMI: rs, rt, rd; bits 10-6 are a sub-opcode or shift */
        return gpr3 | GprClass(rs) << 21 | GprClass(rt) << 16 | GprClass(rd) << 11;
    case 1:                                           /* REGIMM: rt is the sub-opcode */
        return (w & ~0x03e00000u) | GprClass(rs) << 21;
    case 2: case 3:                                   /* j, jal */
        return w;
    case 16:                                          /* COP0: mfc0/mtc0 move between rt and a COP0 register */
        if (w & 0x02000000 || rs == 8) return w;
        return (w & ~0x001ff800u) | GprClass(rt) << 16;
    case 17:                                          /* COP1 */
        if (rs == 8) return w;                        /* bc1f/bc1t: rt is the condition */
        if (rs < 8) return (w & ~0x001ff800u) | GprClass(rt) << 16;    /* mfc1, mtc1, cfc1, ctc1 */
        return w & ~0x001fffc0u;                      /* ft, fs, fd */
    case 18:                                          /* COP2 (VU0 macro mode) */
        if (rs == 8) return w;                        /* bc2f/bc2t */
        if (rs < 8) return (w & ~0x001ff800u) | GprClass(rt) << 16;    /* qmfc2, qmtc2, cfc2, ctc2 */
        if (fn == 0x38 || fn == 0x39) return w;      /* vcallms, vcallmsr: bits 20-6 are an address */
        return fn >= 0x3c ? w & ~0x001ff800u : w & ~0x001fffc0u;      /* ft, fs (and fd below 0x3c) */
    case 47: case 51:                                 /* cache, pref: rt is an operation */
        return (w & ~0x03e00000u) | GprClass(rs) << 21;
    case 49: case 54: case 57: case 62:               /* lwc1, lqc2, swc1, sqc2: rt is not a general register */
        return (gpr2 | GprClass(rs) << 21) & ~0x001f0000u;
    default:                                          /* immediate forms, branches, loads and stores: rs, rt */
        return gpr2 | GprClass(rs) << 21 | GprClass(rt) << 16;
    }
}

/* First offset at which a named data object differs from retail, or -1. Pointers must reach the address their target
 * has in symbols.txt; a pointer to an unnamed string must reach the same characters. */
static int CompareObject(const ElfSym *s, u32 addr) {
    const Section *sec = &sections[s->shndx];
    int numRels, r;
    Rel *rels = SectionRels(s->shndx, &numRels);
    u8 *mine = malloc(s->size + 4);
    u32 i;
    memcpy(mine, obj + sec->offset + s->value, s->size);
    for (r = 0; r < numRels; r++) {
        u32 off = rels[r].offset - s->value, addend, want;
        const ElfSym *sym = &elfSyms[rels[r].info >> 8];
        Symbol *named;
        if (rels[r].offset < s->value || off + 4 > s->size || (rels[r].info & 255) != R_32) continue;
        addend = *(u32 *)(mine + off);
        if ((named = FindSymbol(elfStr + sym->name))) want = named->addr + addend;
        else if (IsCode(sym->shndx)) want = CodeAddress(sym->shndx, sym->value + addend);
        else {
            u32 va = RetailWord(addr + off), target = sym->value + addend;
            if (!(want = ObjectAddress(sym->shndx, target, 0))) {
                want = ObjectAddress(sym->shndx, target, 1);
                if ((!want || want == va) && target < sections[sym->shndx].size)
                    want = DatumMatches(sym->shndx, target, va) ? va : 0;
            }
        }
        *(u32 *)(mine + off) = want;
    }
    for (i = 0; i < s->size; i++) {
        long o = RetailOffset(addr + i);
        if (o < 0 || mine[i] != retail[o]) break;
    }
    free(mine);
    return i < s->size ? (int)i : -1;
}

/* Retail address of a data object that has none in symbols.txt, from what the code reached in it; 0 if nothing did. */
static u32 PlaceOfStatic(const ElfSym *s) {
    int i;
    for (i = 0; i < numData; i++)
        if (data[i].sec == s->shndx && data[i].offset >= s->value && data[i].offset < s->value + s->size)
            return data[i].retail - (data[i].offset - s->value);
    return 0;
}

static void WriteWords(const char *dir, const char *name, const u32 *w, int n) {
    char path[512];
    FILE *f;
    sprintf(path, "%.400s/%s", dir, name);
    if (!(f = fopen(path, "wb"))) Die("cannot write", path);
    fwrite(w, 4, n, f);
    fclose(f);
}

int main(int argc, char **argv) {
    const char *retailPath = NULL, *functionPath = NULL, *symbolPath = NULL, *imagePath = NULL;
    const char *dumpName = NULL, *dumpDir = NULL;
    int i, quiet = 0, total = 0, matched = 0, found = 0;
    u32 matchedBytes = 0, asmBytes = 0;
    int asmTotal = 0, asmMatched = 0;
    int badData = 0;
    for (i = 1; i < argc && argv[i][0] == '-'; i++) {
        char c = argv[i][1];
        if (c == 'q') { quiet = 1; continue; }
        if (i + 1 >= argc) Die("missing argument for", argv[i]);
        if (c == 'r') retailPath = argv[++i];
        else if (c == 'f') functionPath = argv[++i];
        else if (c == 's') symbolPath = argv[++i];
        else if (c == 'a') asmPath = argv[++i];
        else if (c == 'o') imagePath = argv[++i];
        else if (c == 'd' && i + 2 < argc) { dumpName = argv[++i]; dumpDir = argv[++i]; }
        else Die("unknown option", argv[i]);
    }
    if (!retailPath || !functionPath || !symbolPath || i >= argc) Die("usage: see the top of", "tools/matchobj.c");
    retail = LoadFile(retailPath, &retailSize);
    image = malloc(retailSize);
    memcpy(image, retail, retailSize);
    LoadFunctions(functionPath);
    LoadSymbols(symbolPath);
    badData += ReportAliases();
    for (; i < argc; i++) {
        int k;
        LoadObject(argv[i]);
        for (k = 0; k < numElfSyms; k++) {
            ElfSym *s = &elfSyms[k];
            const char *name = elfStr + s->name;
            Symbol *known;
            u32 end, *mine, *theirs, size, code;
            int n, m, j, first, isAsm;
            if (!IsFunctionSym(s)) continue;
            if ((isAsm = IsOriginalAsm(name))) asmTotal++;
            else total++;
            if (!(known = FindSymbol(name)) || !(size = RetailSize(known->addr))) {
                printf("NOADDR         %s: not in symbols.txt, or not a function start\n", name);
                continue;
            }
            end = sections[s->shndx].size;
            for (j = 0; j < numElfSyms; j++)
                if (elfSyms[j].shndx == s->shndx && IsFunctionSym(&elfSyms[j]) && elfSyms[j].value > s->value
                    && elfSyms[j].value < end)
                    end = elfSyms[j].value;
            code = sections[s->shndx].offset + s->value;
            n = (end - s->value) / 4;
            m = size / 4;
            while (n > m && *(u32 *)(obj + code + n * 4 - 4) == 0) n--;   /* alignment padding */
            mine = malloc(n * 4 + 4);
            theirs = malloc(m * 4 + 4);
            memcpy(mine, obj + code, n * 4);
            for (j = 0; j < m; j++) theirs[j] = RetailWord(known->addr + j * 4);
            note[0] = 0;
            curOwner = k;
            curAddr = known->addr;
            Relocate(mine, n, s->shndx, s->value, known->addr);
            curOwner = -1;
            for (first = 0; first < n && first < m && mine[first] == theirs[first]; first++) {}
            if (imagePath) memcpy(image + RetailOffset(known->addr), mine, (n < m ? n : m) * 4);
            if (dumpName && !strcmp(dumpName, name)) {
                WriteWords(dumpDir, "mine.bin", mine, n);
                WriteWords(dumpDir, "retail.bin", theirs, m);
                found = 1;
            }
            if (first == n && n == m && !note[0]) {
                if (isAsm) {
                    asmMatched++;
                    asmBytes += size;
                } else {
                    matched++;
                    matchedBytes += size;
                }
                if (!quiet) printf("%s  0x%06x %s (%d insns)\n", isAsm ? "ASM  " : "MATCH", known->addr, name, m);
            } else {                                /* the percentage, then the lines of `dc diff <name> 0` */
                int common = CommonLength(mine, n, theirs, m), blind;
                for (j = 0; j < n; j++) mine[j] = MaskRegisters(mine[j]);
                for (j = 0; j < m; j++) theirs[j] = MaskRegisters(theirs[j]);
                blind = CommonLength(mine, n, theirs, m);
                printf("%6.2f%% 0x%06x %s (%d vs %d insns, -%d +%d, registers aside -%d +%d, first diff at +0x%x)%s%s\n",
                       n + m ? 100.0 * 2 * common / (n + m) : 0.0, known->addr, name, n, m, n - common, m - common,
                       n - blind, m - blind, first * 4, note[0] ? " -- " : "", note);
            }
            free(mine);
            free(theirs);
        }
        for (k = 0; k < numElfSyms; k++) {              /* initialized data that has an address */
            const ElfSym *s = &elfSyms[k];
            Symbol *known;
            u32 place;
            int diff;
            if ((s->info & 15) != 1 || s->shndx == 0 || s->shndx >= numSections || IsCode(s->shndx)) continue;
            if (sections[s->shndx].type == 8 || !s->size) continue;
            known = FindSymbol(elfStr + s->name);
            if (!(place = known ? known->addr : PlaceOfStatic(s))) {
                printf("UNPLACED %s: no code reaches it\n", elfStr + s->name);
                continue;
            }
            if ((diff = CompareObject(s, place)) < 0) continue;
            printf("DATA   0x%06x %s differs at +0x%x\n", place, elfStr + s->name, diff);
            badData++;
        }
    }
    printf("%d of %d functions match, %u bytes", matched, total, matchedBytes);
    if (asmTotal) printf("; %d of %d original assembly, %u bytes", asmMatched, asmTotal, asmBytes);
    printf("\n");
    if (dumpName && !found) Die("no such function in these objects:", dumpName);
    if (imagePath) {
        FILE *f = fopen(imagePath, "wb");
        if (!f || fwrite(image, 1, retailSize, f) != (size_t)retailSize) Die("cannot write", imagePath);
        fclose(f);
    }
    return matched == total && asmMatched == asmTotal && !badData ? 0 : 1;
}
