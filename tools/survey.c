/* survey.c -- find what to work on next.
 *
 * usage: survey <elf> <functions.csv> <symbols.txt> <match.txt> clones|progress|asm
 *
 * clones:   groups of game functions with the same instructions once addresses are masked (call targets, and
 *           the halves of lui/lo16 pairs). One reconstruction gives the whole group.
 * progress: matched and total functions and bytes per 64 KB of the game's code.
 * asm:      functions with coprocessor 2 instructions, which no C of this compiler emits.
 *
 * match.txt is the output of matchobj, written by `./dc build`.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;
typedef struct { u32 addr, size, hash; int done, cop2; char name[96]; } Function;

#define GAME_END 0x1f3be0u

static unsigned char elf[8 << 20];
static Function functions[8192];
static int numFunctions;

static u32 *Code(const Function *f) { return (u32 *)(elf + f->addr - 0x100000 + 0x1000); }

static Function *Find(u32 addr) {
    int i;
    for (i = 0; i < numFunctions; i++) if (functions[i].addr == addr) return &functions[i];
    return NULL;
}

/* Hash of the instructions with addresses masked; also notes coprocessor 2 use. */
static void Digest(Function *f) {
    const u32 *code = Code(f);
    unsigned char fromLui[32] = {0};
    u32 h = 2166136261u, i, n = f->size / 4;
    while (n && code[n - 1] == 0) n--;
    for (i = 0; i < n; i++) {
        u32 w = code[i], op = w >> 26, rs = (w >> 21) & 31, rt = (w >> 16) & 31, rd = (w >> 11) & 31;
        if (op == 18 || op == 54 || op == 62) f->cop2 = 1;
        if (op == 3) w &= 0xfc000000;
        else if (op == 15) {
            int isAddress = (w & 0xffff) >= 0x10 && (w & 0xffff) <= 0x3d;
            if (isAddress) w &= 0xffff0000;
            fromLui[rt] = isAddress;
        } else if (op == 9 || op >= 26) {
            int masked = fromLui[rs] || rs == 28;
            if (masked) w &= 0xffff0000;
            if (op == 9 || op < 40) fromLui[rt] = 0;
        } else if (op == 0) fromLui[rd] = 0;
        else if (op >= 8 && op <= 14) fromLui[rt] = 0;
        h = (h ^ w) * 16777619u;
        h ^= h >> 15;
    }
    f->hash = h ^ n;
}

static int ByHash(const void *a, const void *b) {
    const Function *x = a, *y = b;
    if (x->size != y->size) return x->size < y->size ? 1 : -1;
    if (x->hash != y->hash) return x->hash < y->hash ? -1 : 1;
    return x->addr < y->addr ? -1 : 1;
}

int main(int argc, char **argv) {
    char line[512], name[128];
    u32 a, s;
    FILE *f;
    int i, j;
    if (argc != 6 || !(f = fopen(argv[1], "rb"))) { fprintf(stderr, "usage: see the top of tools/survey.c\n"); return 2; }
    fread(elf, 1, sizeof elf, f);
    fclose(f);
    if (!(f = fopen(argv[2], "r"))) return 2;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "0x%x,0x%x", &a, &s) == 2 && a < GAME_END) {
            functions[numFunctions].addr = a;
            functions[numFunctions].size = s;
            Digest(&functions[numFunctions++]);
        }
    fclose(f);
    if (!(f = fopen(argv[3], "r"))) return 2;
    while (fgets(line, sizeof line, f)) {
        Function *fn;
        if (sscanf(line, " %95[^ =] = 0x%x", name, &a) == 2 && (fn = Find(a))) strcpy(fn->name, name);
    }
    fclose(f);
    if ((f = fopen(argv[4], "r"))) {
        while (fgets(line, sizeof line, f)) {
            Function *fn;
            if (sscanf(line, "MATCH 0x%x", &a) == 1 && (fn = Find(a))) fn->done = 1;
        }
        fclose(f);
    }
    if (!strcmp(argv[5], "progress")) {
        u32 block = 0, doneAll = 0, bytesAll = 0, total = 0;
        for (i = 0; i < numFunctions; ) {
            u32 n = 0, d = 0, b = 0, t = 0;
            block = functions[i].addr >> 16;
            for (; i < numFunctions && functions[i].addr >> 16 == block; i++) {
                n++; t += functions[i].size;
                if (functions[i].done) { d++; b += functions[i].size; }
            }
            printf("0x%06x  %4u of %4u functions  %6u of %6u bytes\n", block << 16, d, n, b, t);
            doneAll += d; bytesAll += b; total += t;
        }
        printf("game: %u of %d functions, %u of %u bytes (%.2f%%)\n", doneAll, numFunctions, bytesAll, total,
               100.0 * bytesAll / total);
        return 0;
    }
    if (!strcmp(argv[5], "asm")) {
        for (i = 0; i < numFunctions; i++)
            if (functions[i].cop2) printf("0x%06x %u bytes %s\n", functions[i].addr, functions[i].size, functions[i].name);
        return 0;
    }
    qsort(functions, numFunctions, sizeof *functions, ByHash);
    for (i = 0; i < numFunctions; i = j) {
        int done = 0;
        for (j = i + 1; j < numFunctions && functions[j].size == functions[i].size
                        && functions[j].hash == functions[i].hash; j++) {}
        if (j - i < 2) continue;
        for (s = i; s < (u32)j; s++) done += functions[s].done;
        printf("%u bytes x%d (%d matched):", functions[i].size, j - i, done);
        for (s = i; s < (u32)j; s++) printf(" 0x%06x%s%s", functions[s].addr, functions[s].done ? "=" : "",
                                            functions[s].done ? functions[s].name : "");
        printf("\n");
    }
    return 0;
}
