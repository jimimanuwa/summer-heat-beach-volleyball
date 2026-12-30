/* annotate.c -- add resolved addresses and values to an ee-objdump listing.
 *
 * usage: annotate <elf> <functions.csv> < text.dis > text.ann
 *
 * Follows lui/addiu/ori and $gp addressing within one function in listing order (branches are not modelled, so
 * a note after a join can be stale), and prints `; 0xADDR = string, float or word` beside each access.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;
static unsigned char elf[8 << 20];
static long elfSize;
static unsigned char isStart[0x120000 / 4];

static long Offset(u32 va) {
    u32 phoff = *(u32 *)(elf + 28), i;
    for (i = 0; i < *(unsigned short *)(elf + 44); i++) {
        u32 *ph = (u32 *)(elf + phoff + i * 32);
        if (ph[0] == 1 && va >= ph[2] && va < ph[2] + ph[4]) return ph[1] + (va - ph[2]);
    }
    return -1;
}

static void Describe(u32 va, int isAddress, int isFloat) {
    long o = Offset(va), n = 0;
    float value;
    printf("\t; 0x%06x", va);
    if (o < 0 || (va >= 0x397080 && va < 0x3c3e80)) return;
    if (va >= 0x100000 && va < 0x21ef38) { printf(" (code)"); return; }
    while (o + n < elfSize && (isprint(elf[o + n]) || elf[o + n] == '\n')) n++;
    if (isAddress && n >= 2 && elf[o + n] == 0) {
        printf(" \"");
        for (; *(char *)(elf + o); o++) elf[o] == '\n' ? printf("\\n") : putchar(elf[o]);
        printf("\"");
        return;
    }
    memcpy(&value, elf + (o & ~3), 4);
    if (isFloat) printf(" = %.9gf", value);
    else if (!isAddress) printf(" = 0x%x", *(u32 *)(elf + (o & ~3)));
}

int main(int argc, char **argv) {
    char line[512];
    u32 reg[32];
    int known[32] = {0};
    FILE *f;
    if (argc != 3 || !(f = fopen(argv[1], "rb"))) return 2;
    elfSize = (long)fread(elf, 1, sizeof elf, f);
    fclose(f);
    if (!(f = fopen(argv[2], "r"))) return 2;
    while (fgets(line, sizeof line, f)) {
        u32 a;
        if (sscanf(line, "0x%x", &a) == 1 && a >= 0x100000 && a < 0x220000) isStart[(a - 0x100000) / 4] = 1;
    }
    fclose(f);
    while (fgets(line, sizeof line, stdin)) {
        u32 va, w, op, rs, rt, rd, imm;
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, " %x: %x", &va, &w) != 2 || va < 0x100000 || va >= 0x21ef38) {
            if (strstr(line, "...")) puts("  (nops)");
            continue;
        }
        if (isStart[(va - 0x100000) / 4]) {
            memset(known, 0, sizeof known);
            printf("\n==== 0x%06x ====\n", va);
        }
        known[0] = known[28] = 1;
        reg[0] = 0;
        reg[28] = 0x3cbdf0;
        fputs(line, stdout);
        op = w >> 26; rs = (w >> 21) & 31; rt = (w >> 16) & 31; rd = (w >> 11) & 31;
        imm = (u32)(int)(short)w;
        if (op == 15) { reg[rt] = w << 16; known[rt] = 1; }
        else if (op == 9 || op == 25) {
            int k = known[rs] && rs != 0;
            u32 v = reg[rs] + imm;
            if (k && v >= 0x100000 && v < 0x3d4000) Describe(v, 1, 0);
            known[rt] = known[rs]; reg[rt] = v;
        } else if (op == 13) {
            if (known[rs] && rs) {
                float value;
                reg[rt] = reg[rs] | (w & 0xffff);
                memcpy(&value, &reg[rt], 4);
                printf("\t; 0x%x", reg[rt]);
                if ((reg[rt] >> 24) >= 0x3a && (reg[rt] >> 24) <= 0x49) printf(" (%.9gf)", value);
            } else { reg[rt] = w & 0xffff; known[rt] = rs == 0; }
        } else if (op == 17 && rs == 4) {             /* mtc1 */
            float value;
            if (known[rt]) { memcpy(&value, &reg[rt], 4); printf("\t; %.9gf", value); }
        } else if (op >= 26) {
            if (known[rs] && rs && reg[rs] + imm >= 0x225d80 && reg[rs] + imm < 0x3d4000)
                Describe(reg[rs] + imm, 0, op == 49 || op == 57);
            if (op < 40 || op == 55) known[rt] = 0;
        } else if (op == 0 || op == 28) {
            if ((w & 63) == 0x2d && (w & 0xffc00000) == 0 && rt == 0) { known[rd] = known[rs]; reg[rd] = reg[rs]; }
            else if (op == 0 && (w & 63) == 0x2d && rt == 0) { known[rd] = known[rs]; reg[rd] = reg[rs]; }
            else known[rd] = 0;
        } else if (op >= 8 && op <= 14) known[rt] = 0;
        else if (op == 3) {                           /* a call clobbers the caller-saved registers */
            int r;
            (void)r;
        }
        putchar('\n');
    }
    return 0;
}
