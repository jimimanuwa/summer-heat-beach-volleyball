/* protomap.c -- pair the retail functions with the functions of the debug prototype.
 *
 * usage: protomap <retail elf> <functions.csv> <prototype elf> <prototype funcs> [<globals out> [<names>]] > map.txt
 *
 * <prototype funcs> is the output of `mdebug <prototype elf> funcs` (address, size, name, source file).
 * One line per retail function:
 *     retail address, retail size, prototype address, prototype size, name, file, method, confidence, similarity,
 *     flags
 * with "-" in the prototype columns when nothing was found. Pairs are one to one. Flags: `clone` (another function,
 * on either side, has the same skeleton: the skeleton alone does not identify it, the pair rests on the method),
 * `name-dup` (the prototype has more than one function of that name, static ones in different files), `by-name` (the
 * pair is found only with the names of <names> in place: it rests on one of them, whatever its method says).
 * With <globals out>, one line per retail data address used at the same instruction of two pairs with identical
 * skeletons: retail address, prototype address, prototype symbol+offset, votes, confidence and flags (see Globals).
 *
 * Methods, strongest first:
 *   exact    the opcode skeleton (opcode, plus the function field of SPECIAL, REGIMM, COP1, COP2 and MMI words)
 *            equals that of exactly one prototype function, and of no other retail function;
 *   calls    the call targets (`jal`, and `j` out of the function) of a pair already made, aligned on the targets
 *            already paired; between two such anchors, gaps of the same length pair in order, others by similarity;
 *   strings  a string referenced by exactly one retail function and exactly one prototype function;
 *   order    the unpaired run between two consecutive pairs of the retail order, against the prototype functions
 *            between their partners: in order when both anchors are in one source file and the runs have the same
 *            length, otherwise by the alignment with the largest sum of similarities (each 0.6 or more);
 *   similar  the best match of each other among all unpaired functions, 0.7 or more and 0.05 ahead of the next.
 *   name     the function has the prototype's name in our source, given on the evidence of its place in a table of
 *            states or of its callers (<names>: lines of `address name`), and the methods above do not find that
 *            pair. The names overrule every method: a pair that one of them contradicts is dropped, an exact one
 *            too, and what `order` and `similar` had found is worked out again around them. A name that the source
 *            has wrong gives a wrong pair, and can give its neighbours another.
 * calls, strings and order repeat until nothing changes, then similar runs and the loop starts again. A pair from
 * them needs votes that agree on both sides and a size ratio of at most 2. Skeletons of functions below 4
 * instructions never pair as exact.
 * Similarity is the longest common subsequence of the two skeletons over the longer one; confidence is high for
 * exact pairs and for 0.8 or more, medium from 0.5, low below (a low pair is often right: a changed member type
 * changes the opcodes, so check the listing). A summary for the game code goes to stderr.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;

#define GAME_START 0x100008u
#define GAME_END   0x1f3be0u

typedef struct {
    unsigned char *data;
    long size;
    u32 gp;
    u32 dataStart;                                    /* start of .data: lower addresses are code */
} sElf;

typedef struct {
    u32 adr, size;
    char *name, *file;
    u32 *skel;
    int n;                                            /* instructions */
    unsigned long hash;
    int *calls, numCalls;                             /* indices into the same side's function array */
    unsigned long *strings;
    u32 *refs;                                        /* by instruction: the data address it forms or accesses */
    int numStrings;
    int pair;                                         /* index on the other side, or -1 */
    int method;
    int clones;                                       /* other functions, either side, with the same skeleton */
    double similarity;
    unsigned short histogram[128];
} sFunc;

enum { M_NONE, M_EXACT, M_CALLS, M_STRINGS, M_ORDER, M_SIMILAR, M_NAME, NUM_METHODS };
static const char *const methodNames[] = {"-", "exact", "calls", "strings", "order", "similar", "name"};

static sElf retail, proto;
static sFunc *R, *P;
static int numR, numP;

static int ReadWord(const sElf *e, u32 va, u32 *out) {
    u32 phoff, i;
    unsigned short phnum;
    memcpy(&phoff, e->data + 28, 4);
    memcpy(&phnum, e->data + 44, 2);
    for (i = 0; i < phnum; i++) {
        u32 ph[8];
        memcpy(ph, e->data + phoff + i * 32, 32);
        if (ph[0] == 1 && va >= ph[2] && va - ph[2] + 4 <= ph[4]) {
            memcpy(out, e->data + ph[1] + (va - ph[2]), 4);
            return 1;
        }
    }
    return 0;
}

static u32 W(const sElf *e, u32 va) {
    u32 w = 0;
    ReadWord(e, va, &w);
    return w;
}

static void Load(sElf *e, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "protomap: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    e->size = ftell(f);
    rewind(f);
    e->data = malloc(e->size + 1);
    if (fread(e->data, 1, e->size, f) != (size_t)e->size) exit(2);
    fclose(f);
}

/* Section header of `want`: returns its file offset or -1; *addr and *size get its address and size. */
static long Section(const sElf *e, const char *want, u32 *addr, u32 *size) {
    u32 shoff, i, strs;
    unsigned short shentsize, shnum, shstrndx;
    memcpy(&shoff, e->data + 32, 4);
    memcpy(&shentsize, e->data + 46, 2);
    memcpy(&shnum, e->data + 48, 2);
    memcpy(&shstrndx, e->data + 50, 2);
    memcpy(&strs, e->data + shoff + shstrndx * shentsize + 16, 4);
    for (i = 0; i < shnum; i++) {
        u32 sh[10];
        memcpy(sh, e->data + shoff + i * shentsize, 40);
        if (!strcmp((char *)e->data + strs + sh[0], want)) {
            if (addr) *addr = sh[3];
            if (size) *size = sh[5];
            return sh[4];
        }
    }
    return -1;
}

/* $gp from the startup code: lui/addiu into a register, then `move $gp` from it (or into $gp directly). */
static void FindGp(sElf *e) {
    u32 va, value[32] = {0};
    for (va = 0x100000; va < 0x100400; va += 4) {
        u32 i = W(e, va), op = i >> 26, rs = (i >> 21) & 31, rt = (i >> 16) & 31, rd = (i >> 11) & 31;
        if (op == 15) value[rt] = i << 16;
        else if (op == 9) value[rt] = value[rs] + (u32)(int)(short)(i & 0xffff);
        else if (op == 13) value[rt] = value[rs] | (i & 0xffff);
        else if (op == 0 && rt == 0 && rd == 28 && ((i & 63) == 0x2d || (i & 63) == 0x25 || (i & 63) == 0x21))
            value[28] = value[rs];
        if (value[28] && (op == 0 || op == 9 || op == 13) && (op == 0 ? rd : rt) == 28) {
            e->gp = value[28];
            return;
        }
    }
}

static u32 Token(u32 i) {
    u32 op = i >> 26;
    switch (op) {
    case 0: return 0x1000 | (i & 63);                 /* SPECIAL: function */
    case 1: return 0x2000 | ((i >> 16) & 31);         /* REGIMM: rt */
    case 16: case 17: case 18:                         /* COP0-2: format, function */
        return (op << 12) | (((i >> 21) & 31) << 6) | (((i >> 21) & 31) >= 16 ? i & 63 : 0);
    case 28: return 0x3000 | ((i & 63) << 5) | ((i >> 6) & 31);   /* MMI: function, sub-op */
    default: return op;
    }
}

static int IsString(const sElf *e, u32 va, unsigned long *hash) {
    u32 w;
    int n = 0;
    unsigned long h = 5381;
    if (va < 0x100000 || !ReadWord(e, va & ~3u, &w)) return 0;
    for (;; n++) {
        unsigned char c;
        if (!ReadWord(e, (va + n) & ~3u, &w)) return 0;
        c = (unsigned char)(w >> (((va + n) & 3) * 8));
        if (!c) break;
        if (!isprint(c) && c != '\n' && c != '\t') return 0;
        h = h * 33 + c;
        if (n > 512) return 0;
    }
    *hash = h ^ (unsigned long)n << 20;
    return n >= 4;
}

static int FindFunc(sFunc *fs, int n, u32 adr) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (fs[mid].adr < adr) lo = mid + 1;
        else if (fs[mid].adr > adr) hi = mid - 1;
        else return mid;
    }
    return -1;
}

static int IsMemory(u32 op) {
    return (op >= 32 && op <= 47) || op == 26 || op == 27 || op == 30 || op == 31 || op == 49 || op == 55 || op == 57 ||
           op == 63;
}

static void Analyse(const sElf *e, sFunc *fs, int numFuncs) {
    int k;
    for (k = 0; k < numFuncs; k++) {
        sFunc *f = &fs[k];
        u32 hi[32] = {0}, j;
        int known[32] = {0};
        f->n = (int)(f->size / 4);
        f->skel = malloc((f->n + 1) * sizeof *f->skel);
        f->calls = malloc((f->n + 1) * sizeof *f->calls);
        f->strings = malloc((f->n + 1) * sizeof *f->strings);
        f->refs = calloc(f->n + 1, sizeof *f->refs);
        f->hash = 1469598103u;
        f->pair = -1;
        for (j = 0; j < (u32)f->n; j++) {
            u32 va = f->adr + j * 4, i = W(e, va), op = i >> 26, rs = (i >> 21) & 31, rt = (i >> 16) & 31;
            u32 target = (va & 0xf0000000u) | ((i & 0x3ffffff) << 2), a = 0;
            int t, isAddress = 0;
            unsigned long h;
            f->skel[j] = Token(i);
            f->histogram[f->skel[j] % 128]++;
            f->hash = (f->hash ^ f->skel[j]) * 16777619u;
            if ((op == 3 || (op == 2 && (target < f->adr || target >= f->adr + f->size))) &&
                (t = FindFunc(fs, numFuncs, target)) >= 0)
                f->calls[f->numCalls++] = t;
            if (op == 15) { hi[rt] = i << 16; known[rt] = 1; continue; }
            if (op == 9 && rs == 28) { a = e->gp + (u32)(int)(short)(i & 0xffff); isAddress = 1; }
            else if (op == 9 && known[rs]) { a = hi[rs] + (u32)(int)(short)(i & 0xffff); isAddress = 1; }
            else if (op == 13 && known[rs]) { a = hi[rs] | (i & 0xffff); isAddress = 1; }
            if (isAddress && IsString(e, a, &h)) f->strings[f->numStrings++] = h;
            if (IsMemory(op) && (rs == 28 || known[rs])) {
                a = (rs == 28 ? e->gp : hi[rs]) + (u32)(int)(short)(i & 0xffff);
                isAddress = 1;
            }
            if (isAddress && a >= e->dataStart) f->refs[j] = a;
            if ((op >= 8 && op <= 14) || (op >= 32 && op <= 39) || op == 26 || op == 27 || op == 30 || op == 55)
                known[rt] = 0;          /* rt written */
        }
    }
}

static int LoadRetail(const char *csv) {
    FILE *f = fopen(csv, "r");
    char line[256];
    int cap = 8192;
    if (!f) return 0;
    R = calloc(cap, sizeof *R);
    while (fgets(line, sizeof line, f)) {
        u32 a, s;
        if (sscanf(line, "0x%x,0x%x", &a, &s) != 2) continue;
        if (numR == cap) R = realloc(R, (cap *= 2) * sizeof *R);
        memset(&R[numR], 0, sizeof *R);
        R[numR].adr = a;
        R[numR].size = s;
        numR++;
    }
    fclose(f);
    return numR;
}

static int LoadProto(const char *list) {
    FILE *f = fopen(list, "r");
    char line[1024], name[512], file[512];
    int cap = 8192;
    if (!f) return 0;
    P = calloc(cap, sizeof *P);
    while (fgets(line, sizeof line, f)) {
        u32 a, s;
        if (sscanf(line, "0x%x 0x%x %511s %511s", &a, &s, name, file) != 4 || !s) continue;
        if (numP == cap) P = realloc(P, (cap *= 2) * sizeof *P);
        memset(&P[numP], 0, sizeof *P);
        P[numP].adr = a;
        P[numP].size = s;
        P[numP].name = strdup(name);
        P[numP].file = strdup(file);
        numP++;
    }
    fclose(f);
    return numP;
}

static int SameSkel(const sFunc *a, const sFunc *b) {
    return a->n == b->n && a->hash == b->hash && !memcmp(a->skel, b->skel, a->n * sizeof *a->skel);
}

static double Similarity(const sFunc *a, const sFunc *b) {
    int *row, *prev, i, j, best;
    if (!a->n || !b->n) return 0;
    if (SameSkel(a, b)) return 1;
    if ((long)a->n * b->n > 40000000L) return -1;
    row = calloc(b->n + 1, sizeof *row);
    prev = calloc(b->n + 1, sizeof *prev);
    for (i = 1; i <= a->n; i++) {
        int *t;
        for (j = 1; j <= b->n; j++)
            row[j] = a->skel[i - 1] == b->skel[j - 1] ? prev[j - 1] + 1 : row[j - 1] > prev[j] ? row[j - 1] : prev[j];
        t = prev; prev = row; row = t;
    }
    best = prev[b->n];
    free(row);
    free(prev);
    return (double)best / (a->n > b->n ? a->n : b->n);
}

static int SizeOk(const sFunc *a, const sFunc *b) {
    return a->size * 2 >= b->size && b->size * 2 >= a->size;
}

static void Pair(int r, int p, int method) {
    R[r].pair = p;
    P[p].pair = r;
    R[r].method = method;
}

/* ---- votes: a candidate pair stands when neither side got a vote for anything else ----------------------- */

static int *voteR, *voteP;                            /* the voted partner, -1 none, -2 conflict */

static void ClearVotes(void) {
    int i;
    for (i = 0; i < numR; i++) voteR[i] = -1;
    for (i = 0; i < numP; i++) voteP[i] = -1;
}

static void Vote(int r, int p) {
    if (R[r].pair >= 0 || P[p].pair >= 0) return;
    voteR[r] = voteR[r] == -1 || voteR[r] == p ? p : -2;
    voteP[p] = voteP[p] == -1 || voteP[p] == r ? r : -2;
}

static int Apply(int method) {
    int r, made = 0;
    for (r = 0; r < numR; r++) {
        int p = voteR[r];
        if (p < 0 || voteP[p] != r || R[r].pair >= 0 || P[p].pair >= 0 || !SizeOk(&R[r], &P[p])) continue;
        Pair(r, p, method);
        made++;
    }
    return made;
}

/* ---- methods ---------------------------------------------------------------------------------------- */

static int CompareHash(const void *a, const void *b) {
    const sFunc *x = *(sFunc *const *)a, *y = *(sFunc *const *)b;
    if (x->hash != y->hash) return x->hash < y->hash ? -1 : 1;
    if (x->n != y->n) return x->n - y->n;
    return memcmp(x->skel, y->skel, x->n * sizeof *x->skel);
}

static int Exact(void) {
    sFunc **all = malloc((numR + numP) * sizeof *all);
    int i, j, k, made = 0;
    for (i = 0; i < numR; i++) all[i] = &R[i];
    for (i = 0; i < numP; i++) all[numR + i] = &P[i];
    qsort(all, numR + numP, sizeof *all, CompareHash);
    for (i = 0; i < numR + numP; i = j) {
        int nr = 0, np = 0;
        sFunc *r = NULL, *p = NULL;
        for (j = i; j < numR + numP && !CompareHash(&all[i], &all[j]); j++) {
            if (all[j] >= R && all[j] < R + numR) { nr++; r = all[j]; }
            else { np++; p = all[j]; }
        }
        for (k = i; k < j; k++) all[k]->clones = nr + np - 1;
        if (nr == 1 && np == 1 && r->n >= 4) {
            Pair((int)(r - R), (int)(p - P), M_EXACT);
            made++;
        }
    }
    free(all);
    return made;
}

static void AlignVote(const int *rs, int nr, const int *ps, int np, int positional);

/* Aligns the call lists of every pair on the targets already paired; positions between two anchors are paired
 * when both gaps have the same length. */
static int Calls(void) {
    int r;
    ClearVotes();
    for (r = 0; r < numR; r++) {
        const sFunc *a = &R[r], *b;
        int n, m, i, j, *dp, ai, bi;
        if (a->pair < 0) continue;
        b = &P[a->pair];
        n = a->numCalls;
        m = b->numCalls;
        if (!n || !m) continue;
        dp = calloc((n + 1) * (m + 1), sizeof *dp);
#define DP(i, j) dp[(i) * (m + 1) + (j)]
        for (i = n - 1; i >= 0; i--)
            for (j = m - 1; j >= 0; j--) {
                int best = DP(i + 1, j) > DP(i, j + 1) ? DP(i + 1, j) : DP(i, j + 1);
                if (R[a->calls[i]].pair == b->calls[j] && DP(i + 1, j + 1) + 1 > best) best = DP(i + 1, j + 1) + 1;
                DP(i, j) = best;
            }
        ai = bi = 0;
        i = j = 0;
        for (;;) {
            int anchored = 0;
            while (i < n && j < m) {
                if (R[a->calls[i]].pair == b->calls[j] && DP(i, j) == DP(i + 1, j + 1) + 1) { anchored = 1; break; }
                if (DP(i + 1, j) >= DP(i, j + 1)) i++;
                else j++;
            }
            if (!anchored) { i = n; j = m; }
            AlignVote(a->calls + ai, i - ai, b->calls + bi, j - bi, 1);
            if (!anchored) break;
            ai = ++i;
            bi = ++j;
        }
#undef DP
        free(dp);
    }
    return Apply(M_CALLS);
}

typedef struct {
    unsigned long h;
    int side, func;
} sRef;

static int CompareU32(const void *a, const void *b) {
    u32 x = *(const u32 *)a, y = *(const u32 *)b;
    return (x > y) - (x < y);
}

static int CompareRef(const void *x, const void *y) {
    unsigned long a = ((const sRef *)x)->h, b = ((const sRef *)y)->h;
    return a < b ? -1 : a > b;
}

static int Strings(void) {
    sRef *refs;
    int total = 0, i, j, k;
    for (i = 0; i < numR; i++) total += R[i].numStrings;
    for (i = 0; i < numP; i++) total += P[i].numStrings;
    refs = malloc((total + 1) * sizeof *refs);
    total = 0;
    for (i = 0; i < numR; i++)
        for (k = 0; k < R[i].numStrings; k++) {
            refs[total].h = R[i].strings[k];
            refs[total].side = 0;
            refs[total++].func = i;
        }
    for (i = 0; i < numP; i++)
        for (k = 0; k < P[i].numStrings; k++) {
            refs[total].h = P[i].strings[k];
            refs[total].side = 1;
            refs[total++].func = i;
        }
    qsort(refs, total, sizeof *refs, CompareRef);
    ClearVotes();
    for (i = 0; i < total; i = j) {
        int r = -1, p = -1, badR = 0, badP = 0;
        for (j = i; j < total && refs[j].h == refs[i].h; j++) {
            if (refs[j].side == 0) { if (r >= 0 && r != refs[j].func) badR = 1; r = refs[j].func; }
            else { if (p >= 0 && p != refs[j].func) badP = 1; p = refs[j].func; }
        }
        if (r >= 0 && p >= 0 && !badR && !badP) Vote(r, p);
    }
    free(refs);
    return Apply(M_STRINGS);
}

/* Similarities are cached: the same gaps come back every round. */
static double CachedSimilarity(int r, int p) {
    static struct { int r, p; double s; } *cache;
    static unsigned size = 1 << 20;
    unsigned h = ((unsigned)r * 2654435761u ^ (unsigned)p * 40503u) & (size - 1);
    if (!cache) {
        unsigned k;
        cache = malloc(size * sizeof *cache);
        for (k = 0; k < size; k++) cache[k].r = -1;
    }
    for (; cache[h].r >= 0; h = (h + 1) & (size - 1))
        if (cache[h].r == r && cache[h].p == p) return cache[h].s;
    cache[h].r = r;
    cache[h].p = p;
    cache[h].s = SizeOk(&R[r], &P[p]) ? Similarity(&R[r], &P[p]) : 0;
    return cache[h].s;
}

#define MAX_GAP 80
#define MIN_ALIGN 0.6
#define MIN_POSITIONAL 0.25

/* Votes for pairs inside two gaps of unpaired functions: in order when the gaps have the same length and
 * `positional` is set, otherwise by the alignment with the largest sum of similarities (each at least MIN_ALIGN). */
static void AlignVote(const int *rs, int nr, const int *ps, int np, int positional) {
    static double score[MAX_GAP + 1][MAX_GAP + 1];
    int i, j;
    if (!nr || !np || nr > MAX_GAP || np > MAX_GAP) return;
    if (positional && nr == np) {
        for (i = 0; i < nr; i++)
            if (R[rs[i]].pair < 0 && P[ps[i]].pair < 0 && CachedSimilarity(rs[i], ps[i]) >= MIN_POSITIONAL)
                Vote(rs[i], ps[i]);
        return;
    }
    for (i = nr; i >= 0; i--)
        for (j = np; j >= 0; j--) {
            double best = 0, s;
            if (i < nr) best = score[i + 1][j];
            if (j < np && score[i][j + 1] > best) best = score[i][j + 1];
            if (i < nr && j < np && R[rs[i]].pair < 0 && P[ps[j]].pair < 0 &&
                (s = CachedSimilarity(rs[i], ps[j])) >= MIN_ALIGN && s + score[i + 1][j + 1] > best)
                best = s + score[i + 1][j + 1];
            score[i][j] = best;
        }
    for (i = j = 0; i < nr && j < np;) {
        double s = R[rs[i]].pair < 0 && P[ps[j]].pair < 0 ? CachedSimilarity(rs[i], ps[j]) : 0;
        if (s >= MIN_ALIGN && score[i][j] == s + score[i + 1][j + 1]) { Vote(rs[i], ps[j]); i++; j++; }
        else if (score[i][j] == score[i + 1][j]) i++;
        else j++;
    }
}

/* The unpaired run between two consecutive pairs of the retail order, against the prototype functions between
 * their partners. In order when both anchors are in one prototype source file and the runs have the same length. */
static int Order(void) {
    int r = 0, rs[MAX_GAP], ps[MAX_GAP];
    ClearVotes();
    while (r < numR) {
        int next, p0, p1, nr = 0, np = 0, k;
        if (R[r].pair < 0) { r++; continue; }
        for (next = r + 1; next < numR && R[next].pair < 0; next++) continue;
        if (next >= numR) break;
        p0 = R[r].pair;
        p1 = R[next].pair;
        if (p1 > p0 + 1 && next > r + 1 && next - r - 1 <= MAX_GAP && p1 - p0 - 1 <= MAX_GAP) {
            for (k = r + 1; k < next; k++) rs[nr++] = k;
            for (k = p0 + 1; k < p1; k++)
                if (P[k].pair < 0) ps[np++] = k;
            AlignVote(rs, nr, ps, np, np == p1 - p0 - 1 && !strcmp(P[p0].file, P[p1].file) && strcmp(P[p0].file, "-"));
        }
        r = next;
    }
    return Apply(M_ORDER);
}

#define MIN_SIMILAR 0.7
#define MARGIN 0.05

/* Upper bound of Similarity from the opcode histograms (tokens folded into 128 buckets). */
static double Bound(const sFunc *a, const sFunc *b) {
    int k, common = 0;
    for (k = 0; k < 128; k++) common += a->histogram[k] < b->histogram[k] ? a->histogram[k] : b->histogram[k];
    return (double)common / (a->n > b->n ? a->n : b->n);
}

/* Unpaired functions whose best match on each side is the other, at MIN_SIMILAR or more, ahead of the second
 * best by MARGIN. */
static int Similar(void) {
    double *bestR = calloc(numR, sizeof *bestR), *secondR = calloc(numR, sizeof *secondR);
    double *bestP = calloc(numP, sizeof *bestP), *secondP = calloc(numP, sizeof *secondP);
    int *argR = malloc(numR * sizeof *argR), *argP = malloc(numP * sizeof *argP), r, p;
    for (r = 0; r < numR; r++) argR[r] = -1;
    for (p = 0; p < numP; p++) argP[p] = -1;
    for (r = 0; r < numR; r++) {
        if (R[r].pair >= 0 || R[r].n < 4) continue;
        for (p = 0; p < numP; p++) {
            double s;
            if (P[p].pair >= 0 || !SizeOk(&R[r], &P[p]) || Bound(&R[r], &P[p]) < MIN_SIMILAR - MARGIN) continue;
            s = Similarity(&R[r], &P[p]);
            if (s > bestR[r]) { secondR[r] = bestR[r]; bestR[r] = s; argR[r] = p; }
            else if (s > secondR[r]) secondR[r] = s;
            if (s > bestP[p]) { secondP[p] = bestP[p]; bestP[p] = s; argP[p] = r; }
            else if (s > secondP[p]) secondP[p] = s;
        }
    }
    ClearVotes();
    for (r = 0; r < numR; r++) {
        p = argR[r];
        if (p >= 0 && argP[p] == r && bestR[r] >= MIN_SIMILAR && bestR[r] - secondR[r] >= MARGIN &&
            bestP[p] - secondP[p] >= MARGIN)
            Vote(r, p);
    }
    free(bestR); free(secondR); free(bestP); free(secondP); free(argR); free(argP);
    return Apply(M_SIMILAR);
}

/* ---- globals: the data addresses at the same instruction of two pairs with identical skeletons ------------- */

typedef struct {
    u32 adr, size;
    const char *name;
} sObject;

static sObject *objects;
static int numObjects;

static int CompareObject(const void *a, const void *b) {
    const sObject *x = a, *y = b;
    return x->adr < y->adr ? -1 : x->adr > y->adr;
}

/* The data symbols of the prototype's symbol table (objects and untyped labels, not sections or files). */
static void LoadObjects(const sElf *e) {
    u32 size, strAdr, i;
    long symtab = Section(e, ".symtab", NULL, &size), strtab = Section(e, ".strtab", &strAdr, NULL);
    if (symtab < 0 || strtab < 0) return;
    objects = calloc(size / 16 + 1, sizeof *objects);
    for (i = 0; i < size / 16; i++) {
        u32 s[4];
        int type;
        memcpy(s, e->data + symtab + i * 16, 16);
        type = (s[3] & 15);
        if ((type != 1 && type != 0) || s[1] < e->dataStart || !s[0]) continue;
        if (((char *)e->data)[strtab + s[0]] == '$' || !((char *)e->data)[strtab + s[0]]) continue;
        objects[numObjects].adr = s[1];
        objects[numObjects].size = s[2];
        objects[numObjects].name = (char *)e->data + strtab + s[0];
        numObjects++;
    }
    qsort(objects, numObjects, sizeof *objects, CompareObject);
}

/* The symbol that holds `adr` (the last one at or below it, within its size when it has one). */
static const sObject *ObjectAt(u32 adr) {
    int lo = 0, hi = numObjects - 1, best = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (objects[mid].adr <= adr) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    if (best < 0) return NULL;
    while (best > 0 && objects[best - 1].adr == objects[best].adr && !objects[best].size) best--;
    if (objects[best].size && adr >= objects[best].adr + objects[best].size) return NULL;
    return &objects[best];
}

typedef struct {
    u32 r, p;
} sRefPair;

static int CompareRefPair(const void *a, const void *b) {
    const sRefPair *x = a, *y = b;
    if (x->r != y->r) return x->r < y->r ? -1 : 1;
    return x->p < y->p ? -1 : x->p > y->p;
}

/* One line per retail data address: prototype address, symbol+offset, votes for it / all votes, confidence
 * (high: two or more votes, all agreeing; medium: one vote; low: votes disagree) and flags (shared: another
 * retail address got the same prototype address; nosym: no prototype symbol holds it). */
static void Globals(const char *path) {
    FILE *out = fopen(path, "w");
    sRefPair *v;
    int n = 0, cap = 1 << 16, i, j, k;
    u32 *taken;
    int numTaken = 0;
    if (!out) { fprintf(stderr, "protomap: cannot write %s\n", path); return; }
    v = malloc(cap * sizeof *v);
    for (i = 0; i < numR; i++) {
        const sFunc *a = &R[i], *b;
        if (a->pair < 0) continue;
        b = &P[a->pair];
        if (!SameSkel(a, b)) continue;
        for (k = 0; k < a->n; k++) {
            if (!a->refs[k] || !b->refs[k]) continue;
            if (n == cap) v = realloc(v, (cap *= 2) * sizeof *v);
            v[n].r = a->refs[k];
            v[n++].p = b->refs[k];
        }
    }
    qsort(v, n, sizeof *v, CompareRefPair);
    taken = malloc((n + 1) * sizeof *taken);
    for (i = 0; i < n; i = j) {                      /* the winning prototype address of each retail address */
        int best = 0, run;
        u32 bestP = 0;
        for (j = i; j < n && v[j].r == v[i].r; j += run) {
            for (run = 0; j + run < n && v[j + run].r == v[i].r && v[j + run].p == v[j].p; run++) continue;
            if (run > best) { best = run; bestP = v[j].p; }
        }
        taken[numTaken++] = bestP;
    }
    qsort(taken, numTaken, sizeof *taken, CompareU32);
    for (i = 0; i < n; i = j) {
        int best = 0, run, total, shared, lo, hi;
        u32 bestP = 0;
        const sObject *o;
        char where[300];
        for (j = i; j < n && v[j].r == v[i].r; j += run) {
            for (run = 0; j + run < n && v[j + run].r == v[i].r && v[j + run].p == v[j].p; run++) continue;
            if (run > best) { best = run; bestP = v[j].p; }
        }
        total = j - i;
        for (lo = 0, hi = numTaken; lo < hi;) {      /* first entry >= bestP */
            int mid = (lo + hi) / 2;
            if (taken[mid] < bestP) lo = mid + 1;
            else hi = mid;
        }
        shared = lo + 1 < numTaken && taken[lo + 1] == bestP;
        o = ObjectAt(bestP);
        if (o && bestP > o->adr) snprintf(where, sizeof where, "%s+0x%x", o->name, bestP - o->adr);
        else snprintf(where, sizeof where, "%s", o ? o->name : "-");
        fprintf(out, "0x%06x 0x%06x %s %d/%d %s %s%s%s\n", v[i].r, bestP, where, best, total,
                best < total ? "low" : best >= 2 ? "high" : "medium", shared ? "shared" : "",
                shared && !o ? "," : "", o ? (shared ? "" : "-") : "nosym");
    }
    free(v);
    free(taken);
    fclose(out);
}

static void Rounds(void) {
    int round;
    for (round = 0; round < 50; round++) {
        int made = Calls();
        made += Strings();
        made += Order();
        if (!made) made = Similar();
        if (!made) break;
    }
}

static void Unpair(int r) {
    P[R[r].pair].pair = -1;
    R[r].pair = -1;
    R[r].method = M_NONE;
}

static char *byName;                                  /* by retail function: is its pair only found with the names? */

/* Pairs the functions of the names list, and works out again what order and similar had found, which go by the
   neighbours. A pair that was found without the list keeps its method. */
static void Names(const char *path) {
    int *named = malloc(numR * sizeof *named), *was = malloc(numR * sizeof *was), *method = malloc(numR * sizeof *method);
    int r, p, count = 0, moved = 0, found = 0, dropped = 0;
    char line[256], name[200];
    u32 adr;
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(2); }
    for (r = 0; r < numR; r++) { named[r] = -1; was[r] = R[r].pair; method[r] = R[r].method; }
    while (fgets(line, sizeof line, f)) {
        int which = -1, same = 0;
        if (sscanf(line, "%x %199s", &adr, name) != 2) continue;
        for (p = 0; p < numP; p++) if (!strcmp(P[p].name, name)) { which = p; same++; }
        r = FindFunc(R, numR, adr);
        if (r < 0 || R[r].adr != adr || same != 1) continue;
        named[r] = which;
        count++;
    }
    fclose(f);
    for (r = 0; r < numR; r++) {
        int weak = R[r].method == M_ORDER || R[r].method == M_SIMILAR;
        if (R[r].pair >= 0 && (weak || (named[r] >= 0 && named[r] != R[r].pair))) {
            dropped += R[r].method == M_EXACT;
            Unpair(r);
        }
    }
    for (r = 0; r < numR; r++) {
        if (named[r] < 0 || R[r].pair == named[r]) continue;
        if (P[named[r]].pair >= 0) {
            dropped += R[P[named[r]].pair].method == M_EXACT;
            Unpair(P[named[r]].pair);
        }
        Pair(r, named[r], was[r] == named[r] ? method[r] : M_NAME);
        if (was[r] < 0) found++; else moved += was[r] != named[r];
    }
    Rounds();
    byName = calloc(numR, 1);
    for (r = 0; r < numR; r++) byName[r] = R[r].pair >= 0 && R[r].pair != was[r];
    fprintf(stderr, "names: %d in the list, %d had no pair, %d had another; exact pairs dropped: %d\n", count, found,
            moved, dropped);
    free(named);
    free(was);
    free(method);
}

int main(int argc, char **argv) {
    int i, counts[NUM_METHODS] = {0}, conf[3] = {0}, game = 0;
    if (argc < 5 || argc > 7) {
        fprintf(stderr, "usage: protomap <retail elf> <functions.csv> <prototype elf> <prototype funcs>"
                        " [<globals out> [<names>]]\n");
        return 2;
    }
    Load(&retail, argv[1]);
    Load(&proto, argv[3]);
    FindGp(&retail);
    FindGp(&proto);
    Section(&retail, ".data", &retail.dataStart, NULL);
    Section(&proto, ".data", &proto.dataStart, NULL);
    if (!LoadRetail(argv[2]) || !LoadProto(argv[4])) { fprintf(stderr, "protomap: no functions\n"); return 2; }
    Analyse(&retail, R, numR);
    Analyse(&proto, P, numP);
    voteR = malloc(numR * sizeof *voteR);
    voteP = malloc(numP * sizeof *voteP);
    Exact();
    Rounds();
    if (argc == 7) Names(argv[6]);
    for (i = 0; i < numR; i++) {
        sFunc *f = &R[i];
        const char *confidence = "-";
        if (f->pair >= 0) {
            const sFunc *p = &P[f->pair];
            f->similarity = Similarity(f, p);
            confidence = f->method == M_EXACT || f->similarity >= 0.8 ? "high"
                         : f->similarity >= 0.5 ? "medium" : "low";
            char flags[64] = "";
            int k, sameName = 0;
            for (k = 0; k < numP; k++) sameName += !strcmp(P[k].name, p->name);
            if (f->clones > (SameSkel(f, p) ? 1 : 0)) strcat(flags, ",clone");
            if (sameName > 1) strcat(flags, ",name-dup");
            if (byName && byName[i]) strcat(flags, ",by-name");
            printf("0x%06x 0x%x 0x%06x 0x%x %s %s %s %s %.2f %s\n", f->adr, f->size, p->adr, p->size, p->name, p->file,
                   methodNames[f->method], confidence, f->similarity, *flags ? flags + 1 : "-");
        } else {
            printf("0x%06x 0x%x - - - - - - - -\n", f->adr, f->size);
        }
        if (f->adr >= GAME_START && f->adr < GAME_END) {
            game++;
            counts[f->method]++;
            if (f->pair >= 0) conf[*confidence == 'h' ? 0 : *confidence == 'm' ? 1 : 2]++;
        }
    }
    fprintf(stderr, "game functions %d: exact %d, calls %d, strings %d, order %d, similar %d, name %d,"
            " unpaired %d; high %d, medium %d, low %d (retail $gp 0x%x, prototype $gp 0x%x)\n", game, counts[M_EXACT],
            counts[M_CALLS], counts[M_STRINGS], counts[M_ORDER], counts[M_SIMILAR], counts[M_NAME], counts[M_NONE],
            conf[0], conf[1], conf[2], retail.gp, proto.gp);
    if (argc >= 6) {
        LoadObjects(&proto);
        Globals(argv[5]);
    }
    return 0;
}
