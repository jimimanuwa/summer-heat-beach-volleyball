/* shuffle.c -- write variants of a unit with the statements of marked regions reordered.
 *
 * usage: shuffle <unit.c> <out directory> <count> <seed>
 *
 * A region lies between a line holding only `//P{` and one holding only `//P}`. Its statements (a line ending
 * in `;` or `}` with balanced braces) are swapped or moved, one to five times per variant. Variant 0 is the
 * unit unchanged. `./dc permute` drives this: it compiles and scores the variants and keeps the best.
 * The order found is a lead to explain, not proof of the original's.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_STATEMENTS  256
#define MAX_REGIONS     16

typedef struct { const char *text; int length; } Span;
typedef struct { Span before; Span statements[MAX_STATEMENTS]; int count; } Region;

static Region regions[MAX_REGIONS];
static int numRegions;
static Span tail;

static int IsMarker(const char *line, const char *marker) {
    while (*line == ' ' || *line == '\t') line++;
    return !strncmp(line, marker, 4) && (line[4] == '\n' || line[4] == '\r');
}

static const char *NextLine(const char *p) {
    while (*p && *p != '\n') p++;
    return *p ? p + 1 : p;
}

static void Parse(const char *text) {
    const char *from = text, *p = text;
    while (*p) {
        Region *r;
        const char *start;
        int depth = 0;
        if (!IsMarker(p, "//P{")) { p = NextLine(p); continue; }
        if (numRegions == MAX_REGIONS) { fprintf(stderr, "shuffle: too many regions\n"); exit(2); }
        r = &regions[numRegions++];
        p = NextLine(p);
        r->before.text = from;
        r->before.length = (int)(p - from);
        for (start = p; *p && !IsMarker(p, "//P}"); ) {
            const char *end = NextLine(p), *last = end;
            const char *c;
            for (c = p; c < end; c++) depth += (*c == '{') - (*c == '}');
            while (last > p && (last[-1] == '\n' || last[-1] == '\r' || last[-1] == ' ')) last--;
            p = end;
            if (depth == 0 && last > start && (last[-1] == ';' || last[-1] == '}') && r->count < MAX_STATEMENTS) {
                r->statements[r->count].text = start;
                r->statements[r->count++].length = (int)(p - start);
                start = p;
            }
        }
        if (start != p) { fprintf(stderr, "shuffle: region %d does not end in a whole statement\n", numRegions); exit(2); }
        from = p;
    }
    tail.text = from;
    tail.length = (int)strlen(from);
}

int main(int argc, char **argv) {
    static char text[4 << 20];
    static Region work[MAX_REGIONS];
    int count, v, i, k;
    FILE *f;
    if (argc != 5 || !(f = fopen(argv[1], "rb"))) { fprintf(stderr, "usage: see the top of tools/shuffle.c\n"); return 2; }
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    fclose(f);
    Parse(text);
    if (!numRegions) { fprintf(stderr, "shuffle: mark a region with //P{ and //P} lines\n"); return 2; }
    count = atoi(argv[3]);
    srand((unsigned)atoi(argv[4]));
    for (v = 0; v < count; v++) {
        static const int times[] = { 1, 1, 1, 2, 2, 3, 5 };
        char path[1024];
        memcpy(work, regions, sizeof work);
        for (i = v ? times[rand() % 7] : 0; i > 0; i--) {
            Region *r = &work[rand() % numRegions];
            int a, b;
            Span moved;
            if (r->count < 2) continue;
            a = rand() % r->count;
            b = rand() % r->count;
            moved = r->statements[a];
            if (rand() & 1) { r->statements[a] = r->statements[b]; r->statements[b] = moved; continue; }
            for (k = a; k < r->count - 1; k++) r->statements[k] = r->statements[k + 1];
            for (k = r->count - 1; k > b; k--) r->statements[k] = r->statements[k - 1];
            r->statements[b] = moved;
        }
        sprintf(path, "%.900s/v%03d.c", argv[2], v);
        if (!(f = fopen(path, "wb"))) return 2;
        for (i = 0; i < numRegions; i++) {
            fwrite(work[i].before.text, 1, work[i].before.length, f);
            for (k = 0; k < work[i].count; k++) fwrite(work[i].statements[k].text, 1, work[i].statements[k].length, f);
        }
        fwrite(tail.text, 1, tail.length, f);
        fclose(f);
    }
    return 0;
}
