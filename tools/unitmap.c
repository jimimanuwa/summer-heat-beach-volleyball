/* unitmap.c -- recover translation-unit spans from small-data addressing.
 *
 * usage: unitmap <elf> <functions.csv> > config/units.csv
 *
 * ps2eeas addresses a small variable through $gp outside a delay slot only when the unit being assembled
 * defines it; an external one goes through lui/$at. (cc1 fills delay slots itself, and there $gp is used for
 * both, so those accesses prove nothing.) All functions that reach one variable through $gp outside a delay
 * slot therefore share a unit, and so does everything linked between them. Spans that overlap are merged.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;
typedef struct { u32 addr, size; } Function;
typedef struct { int first, last, vars; } Span;

#define GP        0x3cbdf0u
#define GAME_END  0x1f3be0u
#define SMALL_LO  0x3c3e00u
#define SMALL_HI  0x3d3df0u

static Function functions[8192];
static int numFunctions;
static Span byVar[(SMALL_HI - SMALL_LO)];
static Span spans[8192];

static int CompareSpans(const void *a, const void *b) {
    return ((const Span *)a)->first - ((const Span *)b)->first;
}

static int IsBranchOrJump(u32 i) {
    u32 op = i >> 26, rs = (i >> 21) & 31;
    return (op >= 1 && op <= 7) || (op >= 20 && op <= 23) || (op == 0 && ((i & 63) == 8 || (i & 63) == 9))
           || ((op == 17 || op == 18 || op == 16) && rs == 8);
}

int main(int argc, char **argv) {
    static unsigned char elf[8 << 20];
    char line[256];
    FILE *f;
    int i, n = 0, merged = 0, covered = 0;
    if (argc != 3 || !(f = fopen(argv[1], "rb"))) {
        fprintf(stderr, "usage: unitmap <elf> <functions.csv>\n");
        return 2;
    }
    fread(elf, 1, sizeof elf, f);
    fclose(f);
    if (!(f = fopen(argv[2], "r"))) return 2;
    while (fgets(line, sizeof line, f)) {
        Function *fn = &functions[numFunctions];
        if (sscanf(line, "0x%x,0x%x", &fn->addr, &fn->size) == 2 && fn->addr < GAME_END) numFunctions++;
    }
    fclose(f);
    for (i = 0; i < numFunctions; i++) {
        u32 p, *code = (u32 *)(elf + functions[i].addr - 0x100000 + 0x1000);
        for (p = 0; p < functions[i].size / 4; p++) {
            u32 w = code[p], op = w >> 26, va = GP + (u32)(int)(short)w;
            Span *s;
            if (((w >> 21) & 31) != 28 || (op != 9 && op < 32) || (p && IsBranchOrJump(code[p - 1]))) continue;
            if (va < SMALL_LO || va >= SMALL_HI) continue;
            s = &byVar[va - SMALL_LO];
            if (!s->vars) s->first = i;
            s->last = i;
            s->vars = 1;
        }
    }
    for (i = 0; i < (int)(SMALL_HI - SMALL_LO); i++)
        if (byVar[i].vars) spans[n++] = byVar[i];
    qsort(spans, n, sizeof *spans, CompareSpans);
    for (i = 0; i < n; i++) {
        if (merged && spans[i].first <= spans[merged - 1].last) {
            if (spans[i].last > spans[merged - 1].last) spans[merged - 1].last = spans[i].last;
            spans[merged - 1].vars++;
        } else {
            spans[merged++] = spans[i];
        }
    }
    printf("first_function,last_function,functions,small_vars\n");
    for (i = 0; i < merged; i++) {
        int count = spans[i].last - spans[i].first + 1;
        covered += count;
        printf("0x%06x,0x%06x,%d,%d\n", functions[spans[i].first].addr, functions[spans[i].last].addr, count,
               spans[i].vars);
    }
    fprintf(stderr, "%d spans cover %d of %d game functions\n", merged, covered, numFunctions);
    return 0;
}
