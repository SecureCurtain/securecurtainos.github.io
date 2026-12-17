#pragma once
#include "duk_freestanding_shims.h"
#include "kstring.h"
#include "stdio.h"

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define UINT32_MAX 0xFFFFFFFFU
#define INT32_MAX  0x7FFFFFFF
#define INT32_MIN  (-0x7FFFFFFF - 1)

static FILE sc_stderr_obj = { 0 };
static FILE sc_stdout_obj = { 0 };
#define stderr (&sc_stderr_obj)
#define stdout (&sc_stdout_obj)

static inline int fprintf(FILE* f, const char* fmt, ...) { (void)f; (void)fmt; return 0; }
static inline int fflush(FILE* f) { (void)f; return 0; }
static inline int fputc(int c, FILE* f) { (void)c; (void)f; return c; }
static inline FILE* fopen(const char* p, const char* m) { (void)p; (void)m; return (FILE*)0; }
static inline size_t fread(void* b, size_t s, size_t n, FILE* f) { (void)b; (void)s; (void)n; (void)f; return 0; }
static inline size_t fwrite(const void* b, size_t s, size_t n, FILE* f) { (void)b; (void)s; (void)n; (void)f; return 0; }
static inline int fclose(FILE* f) { (void)f; return 0; }
static inline int fseek(FILE* f, long o, int w) { (void)f; (void)o; (void)w; return -1; }
static inline long ftell(FILE* f) { (void)f; return -1; }

static inline size_t strlen(const char* s) { return kstrlen(s); }
static inline int strcmp(const char* a, const char* b) { return kstrcmp(a, b); }
static inline int strncmp(const char* a, const char* b, size_t n) { return kstrncmp(a, b, n); }
static inline void* memmove(void* d, const void* s, size_t n) {
    uint8_t* dst = (uint8_t*)d; const uint8_t* src = (const uint8_t*)s;
    if (dst < src) { for (size_t i = 0; i < n; i++) dst[i] = src[i]; }
    else if (dst > src) { for (size_t i = n; i > 0; i--) dst[i - 1] = src[i - 1]; }
    return d;
}
static inline int memcmp(const void* a, const void* b, size_t n) {
    const uint8_t* p1 = (const uint8_t*)a; const uint8_t* p2 = (const uint8_t*)b;
    for (size_t i = 0; i < n; i++) if (p1[i] != p2[i]) return (int)p1[i] - (int)p2[i];
    return 0;
}

#define DUK_USE_SETJMP
#undef DUK_USE_CPP_EXCEPTIONS
#undef DUK_USE_DATE_NOW_GETTIMEOFDAY
#undef DUK_USE_DATE_NOW_WINDOWS
#undef DUK_USE_DATE_TZO_WINDOWS
#undef DUK_USE_DATE_PRS_STRPTIME
#undef DUK_USE_DATE_FMT_STRFTIME
#define DUK_USE_DATE_GET_NOW(ctx) (1766000000000.0)
#define DUK_USE_DATE_GET_LOCAL_TZOFFSET(d) (0)
#define DUK_USE_FATAL_HANDLER(udata,msg) do { (void)(udata); (void)(msg); abort(); } while (0)