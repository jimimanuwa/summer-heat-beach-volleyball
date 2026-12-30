/* funcmap.c -- split the retail EE .text into functions.
 *
 * usage: funcmap <elf> > config/functions.csv
 *
 * A function runs from its start to the first unconditional exit that no earlier branch or jump table
 * reaches past, or to the next called address. Every `jal` target is then checked against the starts found; the count goes to stderr.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;

#define TEXT_START 0x100000u
#define TEXT_END   0x21ef38u
#define FIRST_FUNC 0x100008u
#define MAX_FUNCS  20000

static unsigned char *elf;
static long elfSize;
static u32 starts[MAX_FUNCS];
static unsigned char isCallee[(TEXT_END - TEXT_START) / 4];   /* set where some `jal` lands */
static int numStarts;

/* Reads a word at a virtual address through the two PT_LOAD segments; returns 0 when unmapped. */
static int ReadWord(u32 va, u32 *out) {
    u32 phoff, i;
    unsigned short phnum;
    memcpy(&phoff, elf + 28, 4);
    memcpy(&phnum, elf + 44, 2);
    for (i = 0; i < phnum; i++) {
        u32 ph[8];
        memcpy(ph, elf + phoff + i * 32, 32);
        if (ph[0] == 1 && va >= ph[2] && va + 4 <= ph[2] + ph[4]) {
            memcpy(out, elf + ph[1] + (va - ph[2]), 4);
            return 1;
        }
    }
    return 0;
}

static u32 W(u32 va) {
    u32 w = 0;
    ReadWord(va, &w);
    return w;
}

static int IsBranch(u32 i) {
    u32 op = i >> 26, rt = (i >> 16) & 31, rs = (i >> 21) & 31;
    if ((op >= 4 && op <= 7) || (op >= 20 && op <= 23)) return 1;
    if (op == 1) return (rt & 0x0c) == 0;
    return (op == 17 || op == 18 || op == 16) && rs == 8;
}

static u32 BranchTarget(u32 va, u32 i) {
    return va + 4 + ((u32)(int)(short)(i & 0xffff) << 2);
}

/* For `jr reg`, finds the jump table from the lui/addiu/lw ahead of it and returns its highest case. */
static u32 JumpTableMax(u32 start, u32 va) {
    u32 p, hi[32], best = 0;
    int known[32], bound = 0;                    /* case count, from the range check's `sltiu` */
    memset(known, 0, sizeof known);
    for (p = va - start > 80 ? va - 80 : start; p <= va; p += 4) {
        u32 i = W(p), op = i >> 26, rs = (i >> 21) & 31, rt = (i >> 16) & 31;
        u32 imm = (u32)(int)(short)(i & 0xffff), table, entry, high = 0;
        int n = 0;
        if (op == 11) bound = (int)imm;
        if (op == 15) { hi[rt] = i << 16; known[rt] = 1; continue; }
        if ((op != 9 && op != 35) || !known[rs]) continue;
        table = hi[rs] + imm;
        while ((!bound || n < bound) && ReadWord(table + n * 4, &entry) && !(entry & 3) && entry >= start && entry < start + 0x10000
               && entry < TEXT_END) {
            if (entry > high) high = entry;
            n++;
        }
        if (n >= 3 && high > best) best = high;
    }
    return best;
}

static int CompareU32(const void *a, const void *b) {
    u32 x = *(const u32 *)a, y = *(const u32 *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv) {
    FILE *f;
    u32 va = FIRST_FUNC, p;
    int jals = 0, missed = 0, unresolved = 0;
    if (argc != 2 || !(f = fopen(argv[1], "rb"))) {
        fprintf(stderr, "usage: funcmap <elf>\n");
        return 2;
    }
    fseek(f, 0, SEEK_END);
    elfSize = ftell(f);
    rewind(f);
    elf = malloc(elfSize);
    if (!elf || fread(elf, 1, elfSize, f) != (size_t)elfSize) return 2;
    fclose(f);

    for (p = FIRST_FUNC; p < TEXT_END; p += 4) {
        u32 i = W(p), t = (i & 0x3ffffff) << 2;
        if (i >> 26 == 3 && t >= TEXT_START && t < TEXT_END) isCallee[(t - TEXT_START) / 4] = 1;
    }

    printf("address,size,ra_save,calls,jump_tables\n");
    while (va < TEXT_END) {
        u32 reach = 0, start = va, i;
        int calls = 0, tables = 0;
        const char *save = "leaf";
        if (W(va) == 0 && !isCallee[(va - TEXT_START) / 4]) { va += 4; continue; }
        for (p = va; p < TEXT_END; p += 4) {
            u32 op, exits = 0;
            if (p != start && reach < p && isCallee[(p - TEXT_START) / 4]) break;
            i = W(p);
            op = i >> 26;
            if (op == 3) calls++;
            if (((i >> 16) & 0x3ff) == 0x3bf && op == 0x1f) save = "sq";   /* rs=$sp, rt=$ra */
            if (((i >> 16) & 0x3ff) == 0x3bf && op == 0x3f) save = "sd";
            if (IsBranch(i)) {
                u32 t = BranchTarget(p, i);
                if (t > reach) reach = t;
                if ((i >> 16) == 0x1000 && t <= p) exits = 1;              /* backward `b` */
            } else if (op == 2) {
                exits = 1;
            } else if ((i & 0xfc1fffff) == 8) {
                if (i != 0x03e00008) {
                    u32 t = JumpTableMax(start, p);
                    if (t) tables++; else unresolved++;
                    if (t > reach) reach = t;
                }
                exits = 1;
            }
            if (exits && reach <= p + 4) {
                /* Hand-written leaves may end in `jr $ra` with no delay slot of their own. */
                p += isCallee[(p + 4 - TEXT_START) / 4] ? 4 : 8;
                break;
            }
        }
        if (numStarts == MAX_FUNCS) return 2;
        starts[numStarts++] = start;
        printf("0x%06x,0x%x,%s,%d,%d\n", start, p - start, save, calls, tables);
        va = p;
    }
    for (p = FIRST_FUNC; p < TEXT_END; p += 4) {
        u32 i = W(p), t = (i & 0x3ffffff) << 2;
        if (i >> 26 != 3 || t < TEXT_START || t >= TEXT_END) continue;
        jals++;
        if (!bsearch(&t, starts, numStarts, sizeof *starts, CompareU32)) {
            if (missed++ < 12) fprintf(stderr, "jal 0x%06x -> 0x%06x is not a start\n", p, t);
        }
    }
    fprintf(stderr, "%d functions; %d jal sites, %d to non-starts; %d unresolved jr\n", numStarts, jals, missed,
            unresolved);
    return 0;
}
