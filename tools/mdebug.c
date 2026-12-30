/* mdebug.c -- read the ECOFF .mdebug of a MIPS ELF and decode the GCC stabs inside it.
 *
 * usage: mdebug <elf> files                 one line per source file: index, address, functions, name
 *        mdebug <elf> funcs                 every function of the ELF symbol table: address, size, name, file
 *                                           ("-" when the .mdebug has no stabs for it)
 *        mdebug <elf> func <name|0xaddr>    signature, frame, parameters and locals (register or stack slot),
 *                                           nested blocks, and the code that came from other source files
 *        mdebug <elf> lines <name|0xaddr>   address, source file and line of each line label of a function
 *        mdebug <elf> type <name>           a struct, union, enum or typedef, with member offsets
 *        mdebug <elf> var <name>            a global or static variable: type and address
 *        mdebug <elf> dump                  every function of every file (func), then every named type (type)
 *        mdebug <elf> raw <file index>      the symbols and procedure records of one file, undecoded
 *
 * Layout read (all offsets are from the start of the ELF file): the symbolic header (magic 0x7009), file
 * descriptors (72 bytes), procedure descriptors (52), local symbols (12), external symbols (16), string spaces.
 * GCC writes its stabs as local symbols whose index field is 0x8f300 + stab code; a string ending in a
 * backslash continues in the next symbol. Type numbers are local to each file. N_LBRAC/N_RBRAC and procedure
 * addresses are relative to the file's address; a stack slot is printed as $sp + (value + frame size).
 *
 * Reading the output: variables are listed in declaration order (checked against cc1 -g); a variable that the
 * optimiser removed has no stab; a parameter's register is where it lives in the body, not where it arrives.
 * GCC writes a block's variables before its N_LBRAC, so each `{` shows the variables declared in it. The blocks of
 * inlined functions usually lost their labels at -O2: they print without a range, but their nesting and variables
 * (the inline's parameters and locals) remain. "code from other source files" lists the line labels that came
 * from a header, which is where the inline bodies were written.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;
typedef unsigned short u16;

#define STAB_MARK 0x8f300
#define N_GSYM 0x20
#define N_FUN 0x24
#define N_STSYM 0x26
#define N_LCSYM 0x28
#define N_RSYM 0x40
#define N_SO 0x64
#define N_LSYM 0x80
#define N_SOL 0x84
#define N_PSYM 0xa0
#define N_LBRAC 0xc0
#define N_RBRAC 0xe0

static unsigned char *elf;
static long elfSize;

typedef struct {
    u32 ilineMax, cbLine, cbLineOffset, idnMax, cbDnOffset, ipdMax, cbPdOffset, isymMax, cbSymOffset, ioptMax,
        cbOptOffset, iauxMax, cbAuxOffset, issMax, cbSsOffset, issExtMax, cbSsExtOffset, ifdMax, cbFdOffset, crfd,
        cbRfdOffset, iextMax, cbExtOffset;
} sHdr;
static sHdr hdr;

typedef struct {
    int code;                                         /* stab code, or -1 for an ECOFF symbol */
    int st, sc, index;
    u32 value;
    const char *str;                                  /* continuations joined */
} sSym;

typedef struct {
    const char *name;
    u32 adr, issBase;
    int numSyms, ipdFirst, numProcs;
    sSym *syms;
    int numTypes;
    const char **def, **typedefName, **tagName;       /* by type number: text after "N=", names from t and T */
} sFile;

static sFile *files;
static int numFiles;
static sFile *F;                                      /* the file whose type numbers are in use */

typedef struct {
    u32 adr, size;
    const char *name;
    int file;                                         /* -1 without stabs */
    int sym;                                          /* index of the N_FUN stab in the file */
    long pdr;                                         /* file offset of the procedure record, or 0 */
} sFunc;

static sFunc *funcs;
static int numFuncs;

static u32 U32(long o) { u32 v; memcpy(&v, elf + o, 4); return v; }
static u16 U16(long o) { u16 v; memcpy(&v, elf + o, 2); return v; }

static const char *const gprNames[32] = {
    "zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
    "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"};

static const char *RegName(u32 n) {
    static char buf[4][8];
    static int k;
    char *b = buf[k++ & 3];
    if (n < 32) sprintf(b, "$%s", gprNames[n]);
    else if (n >= 38 && n < 70) sprintf(b, "$f%u", n - 38);
    else sprintf(b, "reg%u", n);
    return b;
}

/* ---- reading ---------------------------------------------------------------------------------------- */

static long FindSection(const char *want, u32 *size) {
    u32 shoff = U32(32), i;
    u16 shentsize = U16(46), shnum = U16(48), shstrndx = U16(50);
    long strs = U32(shoff + shstrndx * shentsize + 16);
    for (i = 0; i < shnum; i++) {
        long sh = shoff + i * shentsize;
        if (!strcmp((char *)elf + strs + U32(sh), want)) {
            if (size) *size = U32(sh + 20);
            return U32(sh + 16);
        }
    }
    return -1;
}

static int TypeNum(const char **p) {
    int n = 0;
    while (isdigit((unsigned char)**p)) n = n * 10 + *(*p)++ - '0';
    return n;
}

static const char *ParseType(const char *p);

static void Define(int n, const char *d) {
    if (n >= F->numTypes) {
        int m = n + 256, i;
        F->def = realloc(F->def, m * sizeof *F->def);
        F->typedefName = realloc(F->typedefName, m * sizeof *F->def);
        F->tagName = realloc(F->tagName, m * sizeof *F->def);
        for (i = F->numTypes; i < m; i++) F->def[i] = F->typedefName[i] = F->tagName[i] = NULL;
        F->numTypes = m;
    }
    if (!F->def[n] || (*F->def[n] == 'x' && *d != 'x')) F->def[n] = d;   /* a definition replaces a forward reference */
}

static const char *SkipTo(const char *p, char c) {
    while (*p && *p != c) p++;
    return *p ? p + 1 : p;
}

/* Parses a type definition (the text after "N=", or an unnumbered one); registers nested definitions. */
static const char *ParseDef(const char *p) {
    if (isdigit((unsigned char)*p)) return ParseType(p);
    switch (*p++) {
    case '*': case 'k': case 'B': case 'f': case '&':
        return ParseType(p);
    case 'a':
        p = ParseType(p);                             /* index type, a range */
        return ParseType(p);
    case 'r':
        p = ParseType(p);
        p = SkipTo(p, ';');
        p = SkipTo(p, ';');
        return SkipTo(p, ';');
    case 's': case 'u':
        while (isdigit((unsigned char)*p)) p++;
        while (*p && *p != ';') {
            p = SkipTo(p, ':');
            p = ParseType(p);
            p = SkipTo(p, ',');
            p = SkipTo(p, ',');
            p = SkipTo(p, ';');
        }
        return *p ? p + 1 : p;
    case 'e':
        while (*p && *p != ';') p = SkipTo(p, ',');
        return *p ? p + 1 : p;
    case 'x':
        return SkipTo(p, ':');
    case '@':
        p = SkipTo(p, ';');
        return ParseType(p);
    default:
        return p;
    }
}

static const char *ParseType(const char *p) {
    if (isdigit((unsigned char)*p)) {
        int n = TypeNum(&p);
        if (*p == '=') {
            Define(n, p + 1);
            return ParseDef(p + 1);
        }
        Define(n, NULL);
        return p;
    }
    return ParseDef(p);
}

/* "name:<letter><type>": returns the type text, or NULL; *letter gets the descriptor letter (0 for a plain local). */
static const char *StabType(const char *s, char *letter) {
    const char *c = strchr(s, ':');
    if (!c) return NULL;
    c++;
    if (*c == ':') return NULL;                       /* C++ */
    if (isdigit((unsigned char)*c) || *c == '(' || *c == '-') {
        *letter = 0;
        return c;
    }
    *letter = *c;
    if (*c == 'c') return NULL;
    if (c[0] == 'T' && c[1] == 't') return c + 2;
    return c + 1;
}

static void ReadFile(int fi) {
    long fd = hdr.cbFdOffset + (long)fi * 72;
    sFile *f = &files[fi];
    u32 isymBase = U32(fd + 16), i;
    char *joined = NULL;
    size_t joinedLen = 0;
    f->adr = U32(fd);
    f->issBase = U32(fd + 8);
    f->name = (char *)elf + hdr.cbSsOffset + f->issBase + U32(fd + 4);
    f->numSyms = (int)U32(fd + 20);
    f->ipdFirst = U16(fd + 40);
    f->numProcs = (short)U16(fd + 42);
    f->syms = calloc(f->numSyms + 1, sizeof *f->syms);
    for (i = 0; i < (u32)f->numSyms; i++) {
        long s = hdr.cbSymOffset + (long)(isymBase + i) * 12;
        u32 bits = U32(s + 8);
        sSym *y = &f->syms[i];
        const char *str = (char *)elf + hdr.cbSsOffset + f->issBase + U32(s);
        size_t n = strlen(str);
        y->st = bits & 63;
        y->sc = (bits >> 6) & 31;
        y->index = bits >> 12;
        y->value = U32(s + 4);
        y->code = (y->index & 0xfff00) == STAB_MARK ? y->index - STAB_MARK : -1;
        if (joined || (y->code >= 0 && n > 0 && str[n - 1] == '\\')) {
            joined = realloc(joined, joinedLen + n + 1);
            memcpy(joined + joinedLen, str, n + 1);
            joinedLen += n;
            if (joined[joinedLen - 1] == '\\') {
                joined[--joinedLen] = 0;
                y->code = -2;                         /* a piece, the whole string is on the last one */
                continue;
            }
            str = joined;
            joined = NULL;
            joinedLen = 0;
        }
        y->str = str;
    }
    F = f;
    for (i = 0; i < (u32)f->numSyms; i++) {
        sSym *y = &f->syms[i];
        char letter;
        const char *t;
        if (y->code < 0 || !(t = StabType(y->str, &letter))) continue;
        if (isdigit((unsigned char)*t)) {
            const char *q = t;
            int n = TypeNum(&q);
            ParseType(t);
            if (letter == 't' || letter == 'T') {
                size_t len = strchr(y->str, ':') - y->str;
                char *name = malloc(len + 1);
                memcpy(name, y->str, len);
                name[len] = 0;
                if (len == 0) continue;
                Define(n, NULL);
                if (letter == 't' && !f->typedefName[n]) f->typedefName[n] = name;
                /* GCC gives every enum without a tag the name " " */
                if (letter == 'T' && strcmp(name, " ") && !f->tagName[n]) f->tagName[n] = name;
                if (y->str[len + 1] == 'T' && y->str[len + 2] == 't' && !f->typedefName[n]) f->typedefName[n] = name;
            }
        }
    }
}

static int CompareFunc(const void *a, const void *b) {
    const sFunc *x = a, *y = b;
    return x->adr < y->adr ? -1 : x->adr > y->adr;
}

static void ReadFuncs(void) {
    u32 symSize, i;
    long symtab = FindSection(".symtab", &symSize), strtab = FindSection(".strtab", NULL);
    int fi;
    funcs = calloc(symSize / 16 + 1, sizeof *funcs);
    for (i = 0; symtab >= 0 && i < symSize / 16; i++) {
        long s = symtab + i * 16;
        if ((elf[s + 12] & 15) != 2 || U32(s + 4) == 0) continue;   /* STT_FUNC */
        funcs[numFuncs].adr = U32(s + 4);
        funcs[numFuncs].size = U32(s + 8);
        funcs[numFuncs].name = (char *)elf + strtab + U32(s);
        funcs[numFuncs].file = -1;
        numFuncs++;
    }
    qsort(funcs, numFuncs, sizeof *funcs, CompareFunc);
    for (fi = 0; fi < numFiles; fi++) {
        sFile *f = &files[fi];
        int k, j;
        for (k = 0; k < f->numSyms; k++) {
            sSym *y = &f->syms[k];
            int lo = 0, hi = numFuncs - 1;
            if (y->code != N_FUN || !*y->str || *y->str == ':') continue;
            while (lo <= hi) {
                int mid = (lo + hi) / 2;
                if (funcs[mid].adr < y->value) lo = mid + 1;
                else if (funcs[mid].adr > y->value) hi = mid - 1;
                else { lo = mid; break; }
            }
            if (lo < numFuncs && funcs[lo].adr == y->value && funcs[lo].file < 0) {
                funcs[lo].file = fi;
                funcs[lo].sym = k;
            }
        }
        for (j = 0; j < f->numProcs; j++) {
            long p = hdr.cbPdOffset + (long)(f->ipdFirst + j) * 52;
            u32 adr = f->adr + U32(p);
            for (k = 0; k < numFuncs; k++)
                if (funcs[k].adr == adr) { funcs[k].pdr = p; break; }
        }
    }
}

/* ---- types ------------------------------------------------------------------------------------------ */

static const char *Def(int n) { return n >= 0 && n < F->numTypes ? F->def[n] : NULL; }
static const char *TypedefName(int n) { return n >= 0 && n < F->numTypes ? F->typedefName[n] : NULL; }
static const char *TagName(int n) { return n >= 0 && n < F->numTypes ? F->tagName[n] : NULL; }

/* Resolves a type text to its definition, following numbers; *num gets the last number seen (or -1). */
static const char *Resolve(const char *t, int *num) {
    int guard = 0;
    *num = -1;
    while (t && isdigit((unsigned char)*t) && guard++ < 64) {
        int n = TypeNum(&t);
        *num = n;
        if (*t == '=') t++;
        else t = Def(n);
        if (t && isdigit((unsigned char)*t)) {
            const char *q = t;
            if (TypeNum(&q) == n) return t;           /* void:t19=19 */
        }
    }
    return t;
}

static int TypeSize(const char *t);

static long long Bound(const char *p) {
    int octal = *p == '0' && p[1];
    return strtoll(p, NULL, octal ? 8 : 10);
}

static int RangeSize(const char *d, int num) {
    const char *name = TypedefName(num), *lo, *hi;
    static const struct { const char *name; int size; } known[] = {
        {"char", 1}, {"signed char", 1}, {"unsigned char", 1}, {"short int", 2}, {"short unsigned int", 2},
        {"int", 4}, {"unsigned int", 4}, {"long int", 8}, {"long unsigned int", 8}, {"long long int", 8},
        {"long long unsigned int", 8}, {"float", 4}, {"double", 8}, {"long double", 8}};
    size_t i;
    for (i = 0; name && i < sizeof known / sizeof *known; i++)
        if (!strcmp(name, known[i].name)) return known[i].size;
    lo = SkipTo(d + 1, ';');
    hi = SkipTo(lo, ';');
    if (*hi == '0' && hi[1] == ';') return (int)Bound(lo);   /* floating: the byte count */
    if (strlen(hi) > 0 && *hi == '0' && strchr(hi, ';') - hi > 23) return 16;
    {
        unsigned long long h = (unsigned long long)Bound(hi);
        return h <= 0xff ? 1 : h <= 0xffff ? 2 : h <= 0xffffffffull ? 4 : 8;
    }
}

static int TypeSize(const char *t) {
    int num;
    const char *d = Resolve(t, &num);
    if (!d) return 0;
    switch (*d) {
    case '*': case 'f': return 4;
    case 'k': case 'B': return TypeSize(d + 1);
    case 'e': return 4;
    case 's': case 'u': return atoi(d + 1);
    case 'r': return RangeSize(d, num);
    case 'a': {
        const char *p = d + 1, *elem;
        long long lo, hi;
        p = SkipTo(p, ';');
        lo = Bound(p);
        p = SkipTo(p, ';');
        hi = Bound(p);
        elem = SkipTo(p, ';');
        return (int)((hi - lo + 1) * TypeSize(elem));
    }
    default:
        if (isdigit((unsigned char)*d)) return 0;     /* void */
        return 0;
    }
}

static void Decl(const char *t, const char *inner, char *out, size_t size);

static void Wrap(const char *inner, const char *suffix, char *buf, size_t size) {
    if (*inner == '*') snprintf(buf, size, "(%s)%s", inner, suffix);
    else snprintf(buf, size, "%s%s", inner, suffix);
}

static void Join(const char *base, const char *inner, char *out, size_t size) {
    snprintf(out, size, "%s%s%s", base, *inner && *inner != '[' ? " " : "", inner);
}

/* Writes a C declaration of `inner` with type text t. */
static void Decl(const char *t, const char *inner, char *out, size_t size) {
    char buf[1024], base[256];
    int num = -1;
    if (!t) { Join("?", inner, out, size); return; }
    if (isdigit((unsigned char)*t)) {
        const char *q = t;
        num = TypeNum(&q);
        if (TypedefName(num)) { Join(TypedefName(num), inner, out, size); return; }
        t = *q == '=' ? q + 1 : Def(num);
        if (!t) { snprintf(base, sizeof base, "type%d", num); Join(base, inner, out, size); return; }
        if (isdigit((unsigned char)*t)) {
            q = t;
            if (TypeNum(&q) == num) { Join("void", inner, out, size); return; }
            Decl(t, inner, out, size);
            return;
        }
        if (TagName(num) && strchr("sue", *t)) {
            snprintf(base, sizeof base, "%s %s", *t == 's' ? "struct" : *t == 'u' ? "union" : "enum", TagName(num));
            Join(base, inner, out, size);
            return;
        }
    }
    switch (*t) {
    case '*':
        snprintf(buf, sizeof buf, "*%s", inner);
        Decl(t + 1, buf, out, size);
        return;
    case 'k': case 'B':
        Decl(t + 1, inner, buf, sizeof buf);
        snprintf(out, size, "%s %s", *t == 'k' ? "const" : "volatile", buf);
        return;
    case 'f':
        Wrap(inner, "()", buf, sizeof buf);
        Decl(t + 1, buf, out, size);
        return;
    case 'a': {
        const char *p = SkipTo(t + 1, ';'), *elem;
        long long lo = Bound(p), hi;
        char suffix[32];
        p = SkipTo(p, ';');
        hi = Bound(p);
        elem = SkipTo(p, ';');
        snprintf(suffix, sizeof suffix, "[%lld]", hi - lo + 1);
        Wrap(inner, suffix, buf, sizeof buf);
        Decl(elem, buf, out, size);
        return;
    }
    case 's': case 'u':
        snprintf(base, sizeof base, "%s /* anonymous, %d bytes */", *t == 's' ? "struct" : "union", atoi(t + 1));
        Join(base, inner, out, size);
        return;
    case 'e':
        Join("enum /* anonymous */", inner, out, size);
        return;
    case 'x': {
        const char *e = strchr(t + 2, ':');
        int len = e ? (int)(e - t - 2) : (int)strlen(t + 2);
        snprintf(base, sizeof base, "%s %.*s", t[1] == 's' ? "struct" : t[1] == 'u' ? "union" : "enum", len, t + 2);
        Join(base, inner, out, size);
        return;
    }
    default:
        snprintf(base, sizeof base, "type%d", num);
        Join(base, inner, out, size);
    }
}

static void PrintAggregate(const char *d, int indent, u32 baseOffset);

/* Prints the members of a struct or union definition (d points at 's' or 'u'). */
static void PrintMembers(const char *d, int indent, u32 baseOffset) {
    const char *p = d + 1;
    while (isdigit((unsigned char)*p)) p++;
    while (*p && *p != ';') {
        const char *colon = strchr(p, ':'), *type, *end;
        char name[256], decl[1024];
        int bitOffset, bitSize, num, len = (int)(colon - p);
        const char *res;
        snprintf(name, sizeof name, "%.*s", len, p);
        type = colon + 1;
        end = ParseType(type);
        bitOffset = atoi(end + 1);
        bitSize = atoi(SkipTo(end + 1, ',') );
        p = SkipTo(SkipTo(end + 1, ','), ';');
        res = Resolve(type, &num);
        printf("%*s/* 0x%04x", indent, "", baseOffset + bitOffset / 8);
        if (bitOffset % 8) printf(".%d", bitOffset % 8);
        printf(" */ ");
        if (res && (*res == 's' || *res == 'u') && (num < 0 || (!TagName(num) && !TypedefName(num)))) {
            printf("%s {   /* %d bytes */\n", *res == 's' ? "struct" : "union", atoi(res + 1));
            PrintMembers(res, indent + 4, baseOffset + bitOffset / 8);
            printf("%*s} %s;\n", indent + 11, "", name);
            continue;
        }
        {
            char typeText[1024];
            size_t tl = end - type < (long)sizeof typeText - 1 ? (size_t)(end - type) : sizeof typeText - 1;
            memcpy(typeText, type, tl);
            typeText[tl] = 0;
            Decl(typeText, name, decl, sizeof decl);
            if (bitSize != TypeSize(typeText) * 8) printf("%s : %d;\n", decl, bitSize);
            else printf("%s;\n", decl);
        }
    }
}

static void PrintEnum(const char *d, int indent) {
    const char *p = d + 1;
    while (*p && *p != ';') {
        const char *colon = strchr(p, ':');
        printf("%*s%.*s = %d,\n", indent, "", (int)(colon - p), p, atoi(colon + 1));
        p = SkipTo(colon, ',');
    }
}

static void PrintAggregate(const char *d, int indent, u32 baseOffset) {
    if (*d == 'e') PrintEnum(d, indent);
    else PrintMembers(d, indent, baseOffset);
}

/* ---- functions -------------------------------------------------------------------------------------- */

static void PrintRegMask(u32 mask, int isFloat) {
    int r, first = 1;
    for (r = 0; r < 32; r++)
        if (mask & (1u << r)) {
            printf("%s%s", first ? "" : ",", RegName(isFloat ? 38 + r : r));
            first = 0;
        }
}

static void PrintVar(const sSym *y, int indent, u32 frame, int isParam) {
    char letter, decl[1024], name[256];
    const char *t = StabType(y->str, &letter), *colon = strchr(y->str, ':');
    snprintf(name, sizeof name, "%.*s", (int)(colon - y->str), y->str);
    Decl(t, name, decl, sizeof decl);
    printf("%*s%-44s ", indent, "", decl);
    switch (y->code) {
    case N_RSYM: printf("%s", RegName(y->value)); break;
    case N_PSYM: case N_LSYM: printf("$sp+0x%x", (u32)(int)y->value + frame); break;
    case N_STSYM: case N_LCSYM: printf("static 0x%06x", y->value); break;
    case N_GSYM: printf("global"); break;
    default: printf("stab 0x%x value 0x%x", y->code, y->value);
    }
    if (isParam && letter) printf("  (param, '%c')", letter);
    printf("\n");
}

static int IsVar(const sSym *y) {
    return y->code == N_RSYM || y->code == N_PSYM || y->code == N_LSYM || y->code == N_STSYM || y->code == N_LCSYM;
}

static int IsParam(const sSym *y) {
    char letter;
    return StabType(y->str, &letter) && (letter == 'p' || letter == 'P' || letter == 'v' || letter == 'a');
}

/* The source file of each line label inside [lo, hi): prints the ranges that are not the file's own. */
static void PrintForeignLines(const sFile *f, u32 lo, u32 hi) {
    const char *cur = f->name, *rangeFile = NULL;
    u32 rangeLo = 0, rangeEnd = 0;
    int k, firstLine = 0, lastLine = 0, any = 0;
    for (k = 0; k < f->numSyms; k++) {
        const sSym *y = &f->syms[k];
        if (y->code == N_SOL || y->code == N_SO) { cur = y->str; continue; }
        if (y->code != -1 || y->st != 5 || y->sc != 1 || y->index == 0xfffff || strncmp(y->str, "$LM", 3)) continue;
        if (y->value < lo || y->value >= hi) continue;
        if (rangeFile && (cur != rangeFile || strcmp(cur, rangeFile))) {
            if (!any++) printf("  code from other source files (inlined):\n");
            printf("    0x%06x-0x%06x  %s:%d-%d\n", rangeLo, y->value, rangeFile, firstLine, lastLine);
            rangeFile = NULL;
        }
        if (strcmp(cur, f->name) && !rangeFile) {
            rangeFile = cur;
            rangeLo = y->value;
            firstLine = lastLine = y->index;
        } else if (rangeFile) {
            if (y->index < firstLine) firstLine = y->index;
            if (y->index > lastLine) lastLine = y->index;
        }
        rangeEnd = y->value;
    }
    if (rangeFile) {
        if (!any++) printf("  code from other source files (inlined):\n");
        printf("    0x%06x-0x%06x  %s:%d-%d\n", rangeLo, hi > rangeEnd ? hi : rangeEnd, rangeFile, firstLine, lastLine);
    }
}

static void PrintFunc(const sFunc *fn) {
    sFile *f;
    int k, end, depth = 0, pendingFrom, stackTop = 0;
    int *closeAt;
    u32 frame = fn->pdr ? U32(fn->pdr + 32) : 0;
    char letter, decl[2048], params[1536] = "";
    printf("%s  0x%06x size 0x%x  %s\n", fn->name, fn->adr, fn->size,
           fn->file >= 0 ? files[fn->file].name : "(no stabs)");
    if (fn->pdr && !frame && !U32(fn->pdr + 12)) printf("  leaf, no frame\n");
    else if (fn->pdr) {
        u32 regmask = U32(fn->pdr + 12), fregmask = U32(fn->pdr + 24);
        printf("  frame %u bytes, saved ", frame);
        if (!regmask) printf("nothing");
        PrintRegMask(regmask, 0);
        if (fregmask) { printf(" "); PrintRegMask(fregmask, 1); }
        printf(" (gpr mask 0x%08x at %d)\n", regmask, (int)U32(fn->pdr + 16));
    }
    if (fn->file < 0) return;
    f = F = &files[fn->file];
    for (end = fn->sym + 1; end < f->numSyms; end++)
        if (f->syms[end].code == N_FUN) break;
    /* signature */
    for (k = fn->sym + 1; k < end; k++) {
        const sSym *y = &f->syms[k];
        const char *colon;
        if (y->code < 0 || !IsVar(y) || !IsParam(y)) continue;
        colon = strchr(y->str, ':');
        {
            char name[256], d[512];
            int dup = 0, j;
            snprintf(name, sizeof name, "%.*s", (int)(colon - y->str), y->str);
            for (j = fn->sym + 1; j < k; j++)
                if (IsVar(&f->syms[j]) && IsParam(&f->syms[j]) && !strncmp(f->syms[j].str, y->str, colon - y->str + 1))
                    dup = 1;
            if (dup) continue;
            Decl(StabType(y->str, &letter), name, d, sizeof d);
            snprintf(params + strlen(params), sizeof params - strlen(params), "%s%s", *params ? ", " : "", d);
        }
    }
    {
        const sSym *y = &f->syms[fn->sym];
        const char *t = StabType(y->str, &letter);
        char inner[1800];
        snprintf(inner, sizeof inner, "%s(%s)", fn->name, *params ? params : "void");
        Decl(t, inner, decl, sizeof decl);
        printf("  %s%s\n", letter == 'f' ? "static " : "", decl);
    }
    /* parameters, then the blocks: a block's variables come before its N_LBRAC */
    for (k = fn->sym + 1; k < end; k++) {
        const sSym *y = &f->syms[k];
        if (y->code >= 0 && IsVar(y) && IsParam(y)) PrintVar(y, 4, frame, 1);
    }
    closeAt = calloc(end - fn->sym + 1, sizeof *closeAt);
    {
        int *stack = calloc(end - fn->sym + 1, sizeof *stack);
        for (k = fn->sym + 1; k < end; k++) {
            if (f->syms[k].code == N_LBRAC) stack[stackTop++] = k;
            else if (f->syms[k].code == N_RBRAC && stackTop > 0) closeAt[stack[--stackTop] - fn->sym] = k;
        }
        free(stack);
    }
    pendingFrom = fn->sym + 1;
    for (k = fn->sym + 1; k < end; k++) {
        const sSym *y = &f->syms[k];
        if (y->code == N_LBRAC) {
            int j, c = closeAt[k - fn->sym];
            u32 lo = f->adr + y->value, hi = c ? f->adr + f->syms[c].value : lo;
            if (hi > lo) printf("%*s{ 0x%06x-0x%06x\n", 2 + depth * 4, "", lo, hi);
            else printf("%*s{\n", 2 + depth * 4, "");
            depth++;
            for (j = pendingFrom; j < k; j++)
                if (f->syms[j].code >= 0 && IsVar(&f->syms[j]) && !IsParam(&f->syms[j]))
                    PrintVar(&f->syms[j], 2 + depth * 4, frame, 0);
            pendingFrom = k + 1;
        } else if (y->code == N_RBRAC) {
            int j;
            for (j = pendingFrom; j < k; j++)
                if (f->syms[j].code >= 0 && IsVar(&f->syms[j]) && !IsParam(&f->syms[j]))
                    PrintVar(&f->syms[j], 2 + depth * 4, frame, 0);
            pendingFrom = k + 1;
            depth--;
            printf("%*s}\n", 2 + depth * 4, "");
        }
    }
    for (k = pendingFrom; k < end; k++)
        if (f->syms[k].code >= 0 && IsVar(&f->syms[k]) && !IsParam(&f->syms[k])) PrintVar(&f->syms[k], 4, frame, 0);
    free(closeAt);
    PrintForeignLines(f, fn->adr, fn->adr + fn->size);
}

static void PrintLines(const sFunc *fn) {
    const sFile *f;
    const char *cur;
    int k;
    if (fn->file < 0) return;
    f = &files[fn->file];
    cur = f->name;
    for (k = 0; k < f->numSyms; k++) {
        const sSym *y = &f->syms[k];
        if (y->code == N_SOL || y->code == N_SO) { cur = y->str; continue; }
        if (y->code != -1 || y->st != 5 || y->sc != 1 || y->index == 0xfffff || strncmp(y->str, "$LM", 3)) continue;
        if (y->value >= fn->adr && y->value < fn->adr + fn->size) printf("0x%06x %s:%d\n", y->value, cur, y->index);
    }
}

/* ---- named types and variables ---------------------------------------------------------------------- */

/* True the first time a (kind, name) pair is seen: the dump prints each named type once. */
static int FirstTime(char kind, const char *name) {
    static char **table;
    static unsigned size;
    unsigned h = (unsigned char)kind, i;
    const char *p;
    if (!table) table = calloc(size = 1 << 16, sizeof *table);
    for (p = name; *p; p++) h = h * 31 + (unsigned char)*p;
    for (i = h & (size - 1); table[i]; i = (i + 1) & (size - 1))
        if (table[i][0] == kind && !strcmp(table[i] + 1, name)) return 0;
    table[i] = malloc(strlen(name) + 2);
    table[i][0] = kind;
    strcpy(table[i] + 1, name);
    return 1;
}

static int skipIncomplete;                    /* PrintType by name: pass over forward declarations */

static int PrintType(const char *name, int all) {
    int fi, n, found = 0;
    for (fi = 0; fi < numFiles && (all || !found); fi++) {
        F = &files[fi];
        for (n = 0; n < F->numTypes && (all || !found); n++) {
            const char *d;
            int num;
            if (!F->def[n]) continue;
            if (!name && *F->def[n] == 'e' && !F->tagName[n] && !F->typedefName[n] && FirstTime('e', F->def[n])) {
                printf("enum {   /* %s */\n", F->name);
                PrintEnum(F->def[n], 4);
                printf("};\n");
                found++;
            }
            if (F->tagName[n] && (!name || !strcmp(F->tagName[n], name)) && 
                (name || FirstTime('T', F->tagName[n]))) {
                d = Resolve(F->def[n], &num);
                if (!d || !strchr("sue", *d)) continue;
                printf("%s %s {", *d == 's' ? "struct" : *d == 'u' ? "union" : "enum", F->tagName[n]);
                if (*d != 'e') printf("   /* %d bytes, %s */", atoi(d + 1), F->name);
                else printf("   /* %s */", F->name);
                printf("\n");
                PrintAggregate(d, 4, 0);
                printf("};\n");
                found++;
            }
            if (F->typedefName[n] && (!name || !strcmp(F->typedefName[n], name)) && 
                (name || FirstTime('t', F->typedefName[n]))) {
                char decl[1024];
                const char *t = F->def[n];
                if (!name && isdigit((unsigned char)*t)) { const char *q = t; if (TypeNum(&q) == n) continue; }
                d = Resolve(t, &num);
                if (name && skipIncomplete && (!d || *d == 'x')) continue;
                if (*t == 'r') {
                    printf("%s: base type, %d bytes   /* %s */\n", F->typedefName[n], RangeSize(t, n), F->name);
                } else if (d && strchr("su", *d) && (num < 0 || !TagName(num))) {
                    printf("typedef %s {   /* %d bytes, %s */\n", *d == 's' ? "struct" : "union", atoi(d + 1), F->name);
                    PrintMembers(d, 4, 0);
                    printf("} %s;\n", F->typedefName[n]);
                } else if (d && *d == 'e' && (num < 0 || !TagName(num))) {
                    printf("typedef enum {   /* %s */\n", F->name);
                    PrintEnum(d, 4);
                    printf("} %s;\n", F->typedefName[n]);
                } else {
                    const char *saved = F->typedefName[n];
                    F->typedefName[n] = NULL;
                    Decl(t, saved, decl, sizeof decl);
                    F->typedefName[n] = saved;
                    printf("typedef %s;   /* %d bytes, %s */\n", decl, TypeSize(t), F->name);
                    if (name && d && strchr("sue", *d) && num >= 0 && TagName(num)) PrintType(TagName(num), 0);
                }
                found++;
            }
        }
    }
    return found;
}

static int PrintVariable(const char *name) {
    int fi, k, found = 0;
    size_t len = strlen(name);
    for (fi = 0; fi < numFiles; fi++) {
        F = &files[fi];
        for (k = 0; k < F->numSyms; k++) {
            const sSym *y = &F->syms[k];
            char letter, decl[1024];
            const char *t;
            if (y->code != N_GSYM && y->code != N_STSYM && y->code != N_LCSYM) continue;
            if (strncmp(y->str, name, len) || y->str[len] != ':' || !(t = StabType(y->str, &letter))) continue;
            if (letter == 'V') continue;              /* function statics: shown by func */
            Decl(t, name, decl, sizeof decl);
            if (y->code == N_GSYM) {
                u32 i, adr = 0;
                for (i = 0; i < hdr.iextMax; i++) {
                    long e = hdr.cbExtOffset + (long)i * 16;
                    if (!strcmp((char *)elf + hdr.cbSsExtOffset + U32(e + 4), name)) { adr = U32(e + 8); break; }
                }
                if (adr) printf("%s;   /* 0x%06x, %s */\n", decl, adr, F->name);
                else printf("extern %s;   /* %s */\n", decl, F->name);
            } else {
                printf("static %s;   /* 0x%06x, %s */\n", decl, y->value, F->name);
            }
            found++;
        }
    }
    return found;
}

static const sFunc *FindFunc(const char *key, int next) {
    static int at;
    int i;
    if (!next) at = 0;
    if (!strncmp(key, "0x", 2)) {
        u32 a = strtoul(key, NULL, 16);
        if (next) return NULL;
        for (i = 0; i < numFuncs; i++)
            if (a >= funcs[i].adr && a < funcs[i].adr + (funcs[i].size ? funcs[i].size : 4)) return &funcs[i];
        return NULL;
    }
    for (i = at; i < numFuncs; i++)
        if (!strcmp(funcs[i].name, key)) { at = i + 1; return &funcs[i]; }
    return NULL;
}

int main(int argc, char **argv) {
    FILE *fp;
    long md;
    int i;
    const char *mode = argc > 2 ? argv[2] : "";
    if (argc < 3 || !(fp = fopen(argv[1], "rb"))) {
        fprintf(stderr, "usage: mdebug <elf> files|funcs|func <f>|lines <f>|type <name>|var <name>|dump|raw <n>\n");
        return 2;
    }
    fseek(fp, 0, SEEK_END);
    elfSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    elf = malloc(elfSize + 1);
    if (fread(elf, 1, elfSize, fp) != (size_t)elfSize) return 2;
    fclose(fp);
    if ((md = FindSection(".mdebug", NULL)) < 0 || U16(md) != 0x7009) {
        fprintf(stderr, "mdebug: %s has no .mdebug\n", argv[1]);
        return 2;
    }
    memcpy(&hdr, elf + md + 4, sizeof hdr);
    numFiles = (int)hdr.ifdMax;
    files = calloc(numFiles, sizeof *files);
    if (!strcmp(mode, "raw")) {
        int fi = argc > 3 ? atoi(argv[3]) : 0, k;
        long fd = hdr.cbFdOffset + (long)fi * 72;
        if (fi < 0 || fi >= numFiles) return 2;
        printf("file %d adr 0x%x %s: %u symbols from %u, %d procedures from %u\n", fi, U32(fd),
               elf + hdr.cbSsOffset + U32(fd + 8) + U32(fd + 4), U32(fd + 20), U32(fd + 16), (short)U16(fd + 42),
               U16(fd + 40));
        for (k = 0; k < (int)U32(fd + 20); k++) {
            long s = hdr.cbSymOffset + (long)(U32(fd + 16) + k) * 12;
            u32 bits = U32(s + 8);
            printf("%5d st %2u sc %2u index %05x value %08x %s\n", k, bits & 63, (bits >> 6) & 31, bits >> 12,
                   U32(s + 4), elf + hdr.cbSsOffset + U32(fd + 8) + U32(s));
        }
        for (k = 0; k < (short)U16(fd + 42); k++) {
            long p = hdr.cbPdOffset + (long)(U16(fd + 40) + k) * 52;
            printf("pdr adr +0x%x isym %u regmask %08x at %d fregmask %08x at %d frame %u framereg %u pcreg %u\n",
                   U32(p), U32(p + 4), U32(p + 12), (int)U32(p + 16), U32(p + 24), (int)U32(p + 28), U32(p + 32),
                   U16(p + 36), U16(p + 38));
        }
        return 0;
    }
    for (i = 0; i < numFiles; i++) ReadFile(i);
    ReadFuncs();
    if (!strcmp(mode, "files")) {
        for (i = 0; i < numFiles; i++) {
            int k, n = 0;
            for (k = 0; k < files[i].numSyms; k++)
                if (files[i].syms[k].code == N_FUN && *files[i].syms[k].str && *files[i].syms[k].str != ':') n++;
            printf("%3d 0x%06x %4d %s\n", i, files[i].adr, n, files[i].name);
        }
    } else if (!strcmp(mode, "funcs")) {
        for (i = 0; i < numFuncs; i++)
            printf("0x%06x 0x%x %s %s\n", funcs[i].adr, funcs[i].size, funcs[i].name,
                   funcs[i].file >= 0 ? files[funcs[i].file].name : "-");
    } else if ((!strcmp(mode, "func") || !strcmp(mode, "lines")) && argc > 3) {
        const sFunc *fn = FindFunc(argv[3], 0);
        if (!fn) { fprintf(stderr, "mdebug: no function %s\n", argv[3]); return 1; }
        for (; fn; fn = FindFunc(argv[3], 1)) {
            if (*mode == 'f') PrintFunc(fn);
            else PrintLines(fn);
        }
    } else if (!strcmp(mode, "type") && argc > 3) {
        skipIncomplete = 1;                   /* a complete definition in any file wins over a forward one */
        if (!PrintType(argv[3], 0) && (skipIncomplete = 0, !PrintType(argv[3], 0))) { fprintf(stderr, "mdebug: no type %s\n", argv[3]); return 1; }
    } else if (!strcmp(mode, "var") && argc > 3) {
        if (!PrintVariable(argv[3])) { fprintf(stderr, "mdebug: no variable %s\n", argv[3]); return 1; }
    } else if (!strcmp(mode, "dump")) {
        for (i = 0; i < numFuncs; i++)
            if (funcs[i].file >= 0) { PrintFunc(&funcs[i]); printf("\n"); }
        PrintType(NULL, 1);
    } else {
        fprintf(stderr, "mdebug: unknown mode %s\n", mode);
        return 2;
    }
    return 0;
}
