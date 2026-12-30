// libc.h -- the C library functions the game links (newlib, from the Sony SDK)

#ifndef LIBC_H
#define LIBC_H

#include "common.h"

// stdarg.h
typedef char *va_list;

// the registers that have no named arguments are saved just before the arguments that are in the stack
#define va_start(args, last) \
    ((args) = (va_list)__builtin_next_arg(last) - \
              (__builtin_args_info(2) < 8 ? (8 - __builtin_args_info(2)) * 8 : 0))
#define va_end(args)            ((void)0)

// stdio.h, stdlib.h, string.h
int   printf(const char *format, ...);
int   sprintf(char *buffer, const char *format, ...);
int   sscanf(const char *string, const char *format, ...);
int   vsprintf(char *buffer, const char *format, va_list args);
void *memset(void *dest, int value, u32 size);
void *memcpy(void *dest, const void *src, u32 size);
int   strcmp(const char *a, const char *b);
char *strcpy(char *dest, const char *src);
char *strncpy(char *dest, const char *src, u32 size);
char *strstr(const char *string, const char *part);
char *strcat(char *dest, const char *src);
int   strcasecmp(const char *a, const char *b);
int   strncmp(const char *a, const char *b, u32 size);
char *strlwr(char *string);
char *strupr(char *string);
u32   strlen(const char *string);
char *index(const char *string, int c);
void *malloc(u32 size);
void *memalign(u32 alignment, u32 size);
void  free(void *block);
void  qsort(void *base, u32 count, u32 size, int (*compare)(const void *a, const void *b));
int   memcmp(const void *a, const void *b, u32 size);
int   rand(void);
void  srand(u32 seed);
int   abs(int value);

// math.h
f32   sqrtf(f32 x);
double fabs(double x);
double sqrt(double x);
double sin(double x);
f32   acosf(f32 x);
f32   cosf(f32 x);
f32   sinf(f32 x);
f32   atan2f(f32 y, f32 x);
f32   fabsf(f32 x);

// ctype.h
extern const char _ctype_[];            // indexed by character + 1

#define _L              02              // lower case

#define islower(c)      ((_ctype_ + 1)[c] & _L)
#define toupper(c)      ({ int __x = (c); islower(__x) ? (__x - 'a' + 'A') : __x; })

#endif
