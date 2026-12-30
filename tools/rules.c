/* rules.c -- check reconstructed source against the [match] rules of decomp-code-rules.
 *
 * usage: rules [-p <pending list>] file...
 *
 * Prints `file:line: RULE [match] function: what` per finding. Functions with a finding go to the pending list.
 * A comment `MATCH-PENDING: <reason>` inside a function holds it back by decision of a reviewer.
 * Assembly at file scope is accepted after a comment `ORIGINAL-ASM: <function>`, which counts the function apart.
 * A member called `pad` is taken for padding, unless a comment on its line says that it is a prototype name.
 * Address-like names are counted as open naming work (R7) and never block a match. So are the functions of src/ with more than
 * BANNER_LINES lines of body and no comment right above them. Exit 1 if anything blocks.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char text[96]; int line; } Token;
typedef struct { char name[96]; const char *file; } TypeDef;

#define MAX_TOKENS 400000
#define BANNER_LINES 3                                /* a longer body needs an opening comment */
static Token tok[MAX_TOKENS];
static int numTok;
static unsigned char volatileNote[200000];            /* lines that carry a `volatile:` evidence note */
static unsigned char protoNote[200000];               /* lines whose comment says "prototype name" */
static TypeDef types[8192];
static TypeDef globals[16384];
static int numTypes, numGlobals, findings, openNames, noBanner;
static FILE *pending;
static const char *file;
static char function[96];

static void Finding(int line, const char *rule, const char *what) {
    printf("%s:%d: %s [match] %s: %s\n", file, line, rule, function[0] ? function : "(file scope)", what);
    findings++;
    if (pending && function[0]) fprintf(pending, "%s\n", function);
}

static void AddToken(const char *s, int n, int line) {
    if (numTok >= MAX_TOKENS - 8) { fprintf(stderr, "rules: %s is too large\n", file); exit(2); }
    if (n > 95) n = 95;
    memcpy(tok[numTok].text, s, n);
    tok[numTok].text[n] = 0;
    tok[numTok++].line = line;
}

static void Tokenize(const char *p) {
    int line = 1, atStart = 1;
    numTok = 0;
    memset(volatileNote, 0, sizeof volatileNote);
    memset(protoNote, 0, sizeof protoNote);
    while (*p) {
        const char *s = p;
        if (*p == '\n') { line++; p++; atStart = 1; continue; }
        if (isspace((unsigned char)*p)) { p++; continue; }
        if (*p == '#' && atStart) {                   /* directive, with continuation lines */
            const char *end = p;
            while (*end && *end != '\n') end += (*end == '\\' && end[1]) ? 2 : 1;
            while (*++s == ' ') ;                     /* the name of an included file does not count */
            for (; strncmp(s, "include", 7) && s + 4 < end; s++)    /* only the listed helpers may hold it */
                if (!strncmp(s, "asm", 3) && !strstr(file, "include/debug.h")
                    && !strstr(file, "include/sdk/eekernel.h") && !strstr(file, "include/sync.h")
                    && !strstr(file, "include/vu0asm.h")) { AddToken("@asm", 4, line); break; }
            while (*p && *p != '\n') {
                if (*p == '\\' && p[1] == '\n') { line++; p++; }
                p++;
            }
            continue;
        }
        atStart = 0;
        if (p[0] == '/' && (p[1] == '/' || p[1] == '*')) {
            int block = p[1] == '*', first = line;
            while (*p && (block ? !(p[0] == '*' && p[1] == '/' && p > s + 1) : *p != '\n')) {
                if (*p == '\n') line++;
                p++;
            }
            if (block && *p) p += 2;
            for (; s < p - 8; s++) {
                if (p - s >= 14 && !strncmp(s, "prototype name", 14) && first < 200000) protoNote[first] = 1;
                if (p - s > 14 && !strncmp(s, "MATCH-PENDING:", 14)) AddToken("@pending", 8, first);
                if (p - s > 13 && !strncmp(s, "ORIGINAL-ASM:", 13)) AddToken("@original", 9, first);
                if (!strncmp(s, "volatile:", 9) && first < 199999) volatileNote[first] = volatileNote[first + 1] = 1;
            }
            continue;
        }
        if (*p == '"' || *p == '\'') {
            char q = *p++;
            while (*p && *p != q) p += (*p == '\\' && p[1]) ? 2 : 1;
            if (*p) p++;
            AddToken(q == '"' ? "\"\"" : "''", 2, line);
            continue;
        }
        if (isalnum((unsigned char)*p) || *p == '_') {
            while (isalnum((unsigned char)*p) || *p == '_' || (*p == '.' && isdigit((unsigned char)*s))) p++;
            AddToken(s, (int)(p - s), line);
            continue;
        }
        p++;
        AddToken(s, 1, line);
    }
    memset(&tok[numTok], 0, 8 * sizeof *tok);
}

static int Is(int i, const char *s) { return i >= 0 && i < numTok && !strcmp(tok[i].text, s); }

static int IsByteType(int i) {
    return Is(i, "char") || Is(i, "u8") || Is(i, "s8") || Is(i, "byte");
}

static int AddressLike(const char *s) {
    int n = (int)strlen(s), run = 0, digit = 0, i;
    if (isdigit((unsigned char)s[0])) return 0;
    for (i = n - 1; i >= 0 && isxdigit((unsigned char)s[i]); i--) { run++; digit |= isdigit((unsigned char)s[i]); }
    return run >= 6 && run <= 8 && digit && (i < 0 || s[i] == '_');
}

static int IsNumber(int i, const char *digit) {
    return Is(i, digit);
}

/* Returns nonzero if the token at `i` is the ")" that ends the head of a `while` or a `for`. */
static int EndsLoopHead(int i) {
    int parens = 0;
    if (!Is(i, ")")) return 0;
    for (; i > 0; i--) {
        if (Is(i, ")")) parens++;
        if (Is(i, "(") && --parens == 0) return Is(i - 1, "while") || Is(i - 1, "for");
    }
    return 0;
}

static void AddType(const char *name, int line) {
    int i;
    for (i = 0; i < numTypes; i++) {
        if (!strcmp(types[i].name, name) && strcmp(types[i].file, file)) {
            char what[256];
            sprintf(what, "type `%.80s` is also defined in %.120s", name, types[i].file);
            Finding(line, "R1", what);
            return;
        }
    }
    if (numTypes < 8192) { strcpy(types[numTypes].name, name); types[numTypes++].file = file; }
}

/* A global declared in two headers: the two may disagree, and one of them does not own it. */
static void AddGlobal(const char *name, int line) {
    int i;
    for (i = 0; i < numGlobals; i++) {
        if (!strcmp(globals[i].name, name) && strcmp(globals[i].file, file)) {
            char what[256];
            sprintf(what, "global `%.80s` is also declared in %.120s", name, globals[i].file);
            Finding(line, "R2", what);
            return;
        }
    }
    if (numGlobals < 16384) { strcpy(globals[numGlobals].name, name); globals[numGlobals++].file = file; }
}

static void Check(void) {
    int i, depth = 0, bodyDepth = -1, isUnit = strstr(file, ".h") == NULL;
    function[0] = 0;
    for (i = 0; i < numTok; i++) {
        const char *t = tok[i].text;
        int line = tok[i].line;
        if (Is(i, "{")) {
            if (depth == 0 && Is(i - 1, ")")) {       /* function body: name is ahead of its parameter list */
                int k = i - 1, parens = 0;
                for (; k >= 0; k--) {
                    if (Is(k, ")")) parens++;
                    if (Is(k, "(") && --parens == 0) break;
                }
                if (k > 0) strcpy(function, tok[k - 1].text);
                bodyDepth = 1;
            }
            depth++;
            if (Is(i + 1, "}") && function[0] && depth > 1 && !Is(i - 1, "=") && !EndsLoopHead(i - 1))
                Finding(line, "R17", "empty block");
            continue;
        }
        if (Is(i, "}")) {
            depth--;
            if (depth == 0) { bodyDepth = -1; function[0] = 0; }
            continue;
        }
        if (Is(i, "@pending")) Finding(line, "R17", "held as MATCH-PENDING by review");
        if (Is(i, "@asm")) Finding(line, "R18", "inline assembly in a macro that is not a listed helper");
        if ((Is(i, "asm") || Is(i, "__asm__") || Is(i, "__asm")) && !(depth == 0 && Is(i - 1, "@original")))
            Finding(line, "R18", "inline assembly");
        if (Is(i, "volatile") && !(line < 200000 && volatileNote[line]))
            Finding(line, "R17", "`volatile` without a `// volatile: <evidence>` note");
        if (Is(i, "extern") && !isUnit && depth == 0) {  /* the name is ahead of the `;` or of the first `[` */
            int k = i + 1, d = 0;
            for (; k < numTok && !(d == 0 && (Is(k, ";") || Is(k, "["))); k++) {
                if (Is(k, "{") || Is(k, "(")) d++;
                if (Is(k, "}") || Is(k, ")")) d--;
            }
            if (isalpha((unsigned char)tok[k - 1].text[0]) || tok[k - 1].text[0] == '_') AddGlobal(tok[k - 1].text, line);
        }
        if (Is(i, "extern") && isUnit && !Is(i + 1, "\"\"")) Finding(line, "R2", "`extern` outside a header");
        if ((Is(i, "struct") || Is(i, "union") || Is(i, "enum") || Is(i, "class")) && isalpha((unsigned char)tok[i + 1].text[0])
            && Is(i + 2, "{"))
            AddType(tok[i + 1].text, line);
        if (Is(i, "typedef")) {                       /* the name is the last identifier before `;` at this depth */
            int k = i + 1, d = 0;
            for (; k < numTok && !(d == 0 && Is(k, ";")); k++) {
                if (Is(k, "{")) d++;
                if (Is(k, "}")) d--;
            }
            if (Is(k - 1, "]")) while (k > i && !Is(k, "[")) k--;
            if (!Is(k - 1, ")")) AddType(tok[k - 1].text, line);
        }
        if (bodyDepth > 0) {
            if (Is(i, ";") && Is(i + 1, ";")) {
                int k = i, parens = 0, inFor = 0;     /* `for (;;)` is fine */
                for (; k >= 0 && k > i - 60 && !Is(k, "{") && !Is(k, "}"); k--) {
                    if (Is(k, ")")) parens++;
                    if (Is(k, "(") && --parens < 0) { inFor = Is(k - 1, "for"); break; }
                }
                if (!inFor) Finding(line, "R17", "bare `;` statement");
            }
            if (Is(i, ";") && (Is(i - 1, "else") || Is(i - 1, ")"))) {  /* `if (c) ;` is `if (c) { }` */
                int k = i - 1, parens = 0;
                if (Is(k, ")"))
                    for (; k >= 0 && k > i - 400; k--) {
                        if (Is(k, ")")) parens++;
                        if (Is(k, "(") && --parens == 0) break;
                    }
                if (Is(k, "else") || (k > 0 && Is(k, "(") && Is(k - 1, "if"))) Finding(line, "R17", "empty block");
            }
            if (Is(i, "while") && Is(i + 1, "(") && Is(i + 2, "0") && Is(i + 3, ")"))
                Finding(line, "R17", "`do { } while (0)` outside a macro");
            if (Is(i, "if") && Is(i + 1, "(") && (Is(i + 2, "0") || Is(i + 2, "1")) && Is(i + 3, ")"))
                Finding(line, "R17", "constant `if`");
            if (Is(i, "+") && !Is(i + 1, "+") && !Is(i - 1, "+") && IsNumber(i + 1, "0") && !Is(i + 2, "x"))
                Finding(line, "R17", "`+ 0`");
            if (Is(i, "*") && IsNumber(i + 1, "1") && !Is(i - 1, "(")) Finding(line, "R17", "`* 1`");
            if ((isalpha((unsigned char)t[0]) || t[0] == '_') && Is(i + 1, "=") && !strcmp(t, tok[i + 2].text)
                && Is(i + 3, ";") && !Is(i - 1, ".") && !Is(i - 1, ">"))
                Finding(line, "R17", "self-assignment");
            if (Is(i, "(")) {                         /* `*)(char *)p + n` and `*)((char *)p + n)` */
                int k = i + 1 + Is(i + 1, "unsigned");
                if (IsByteType(k) && Is(k + 1, "*") && Is(k + 2, ")")) {
                    int b = i - 1;
                    if (Is(b, "(")) b--;
                    if (Is(b, ")") && Is(b - 1, "*")) Finding(line, "R4", "offset arithmetic behind a dereferencing cast");
                }
            }
        } else if (depth > 0 && !strstr(file, "include/sdk/") && !strncmp(t, "pad", 3) && (t[3] == 0 || isdigit((unsigned char)t[3]))
                   && !(t[3] == 0 && line < 200000 && protoNote[line])) {     /* `pad` alone may be a name of the prototype */
            Finding(line, "R17", "padding member; name unknown ranges `unkNN` by offset");
        }
        if (AddressLike(t)) openNames++;
    }
}

/* Copies the line at `p` to `out`, without its end, and returns the start of the next one (NULL after the last). */
static const char *GetLine(const char *p, char *out, int size) {
    int n = 0;
    for (; *p && *p != '\n'; p++) if (n < size - 1) out[n++] = *p;
    while (n > 0 && isspace((unsigned char)out[n - 1])) n--;
    out[n] = 0;
    return *p ? p + 1 : NULL;
}

/* Returns nonzero if `line` starts a definition or a prototype of a function: a name with a "(" right after it, and no "=" ahead. */
static int StartsFunction(const char *line) {
    static const char *const others[] = { "typedef", "struct", "enum", "union", "extern", "return", "__asm__", "asm" };
    const char *paren = strchr(line, '(');
    int i;
    if (!(isalpha((unsigned char)line[0]) || line[0] == '_') || !paren || isspace((unsigned char)paren[-1])) return 0;
    for (i = 0; i < 8; i++) {
        int n = (int)strlen(others[i]);
        if (!strncmp(line, others[i], n) && !isalnum((unsigned char)line[n]) && line[n] != '_') return 0;
    }
    for (; line < paren; line++)
        if (!isalnum((unsigned char)*line) && *line != '_' && *line != '*' && *line != ' ') return 0;
    return 1;
}

/* Counts the functions of a unit that have a long body and no comment right above them. Directives in between do not count. */
static void CountMissingBanners(const char *p) {
    char line[1024];
    int hasComment = 0;
    while (p) {
        int n, lines = 0;
        p = GetLine(p, line, sizeof line);
        if (line[0] == '#') continue;
        if (!StartsFunction(line)) {
            n = (int)strlen(line);
            hasComment = !strncmp(line, "//", 2) || (n >= 2 && !strcmp(line + n - 2, "*/"));
            continue;
        }
        while (p && !strchr(line, ';') && !strchr(line, '{')) p = GetLine(p, line, sizeof line);
        if (strchr(line, '{') && !strchr(line, '}')) {
            while (p && (p = GetLine(p, line, sizeof line), line[0] != '}')) lines++;
            if (lines > BANNER_LINES && !hasComment) noBanner++;
        }
        hasComment = 0;
    }
}

int main(int argc, char **argv) {
    int i = 1;
    if (argc > 2 && !strcmp(argv[1], "-p")) {
        pending = fopen(argv[2], "w");
        i = 3;
    }
    for (; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        long size;
        char *s;
        if (!f) { fprintf(stderr, "rules: cannot open %s\n", argv[i]); return 2; }
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        rewind(f);
        s = calloc(size + 1, 1);
        fread(s, 1, size, f);
        fclose(f);
        file = argv[i];
        Tokenize(s);
        Check();
        if (!strncmp(file, "src/", 4)) CountMissingBanners(s);
        free(s);
    }
    if (pending) fclose(pending);
    printf("opening comments: %d functions of more than %d lines have none (a warning)\n", noBanner, BANNER_LINES);
    printf("rules: %d [match] findings, %d uses of address-like names (open naming work)\n", findings, openNames);
    return findings != 0;
}
