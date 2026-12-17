#pragma once
#include "stdint.h"
#include "stddef.h"
#include <stdarg.h>

typedef uint8_t  uint_least8_t;  typedef int8_t   int_least8_t;
typedef uint16_t uint_least16_t; typedef int16_t  int_least16_t;
typedef uint32_t uint_least32_t; typedef int32_t  int_least32_t;
typedef uint64_t uint_least64_t; typedef int64_t  int_least64_t;
typedef uint8_t  uint_fast8_t;   typedef int8_t   int_fast8_t;
typedef uint16_t uint_fast16_t;  typedef int16_t  int_fast16_t;
typedef uint32_t uint_fast32_t;  typedef int32_t  int_fast32_t;
typedef uint64_t uint_fast64_t;  typedef int64_t  int_fast64_t;
typedef struct DukFreeNode { struct DukFreeNode* next; } DukFreeNode;
static uint8_t      g_js_arena[8 * 1024 * 1024] __attribute__((aligned(16)));
static size_t       g_js_arena_off = 0;
static DukFreeNode* g_js_bins[16]  = { 0 };

static inline int duk_bin_idx(size_t bsz) {
    int b = 0; size_t cap = 32;
    while (b < 15 && cap < bsz) { cap <<= 1; b++; }
    return b;
}
static inline void* duk_fs_malloc(size_t sz) {
    if (sz == 0) sz = 16;
    int bin = duk_bin_idx(sz);
    size_t bsz = (size_t)32 << bin;
    if (g_js_bins[bin]) {
        DukFreeNode* n = g_js_bins[bin];
        g_js_bins[bin] = n->next;
        size_t* hdr = (size_t*)n;
        hdr[0] = bsz; hdr[1] = 0x53434A53ULL;
        return (void*)(hdr + 2);
    }
    size_t total = bsz + 16;
    if (g_js_arena_off + total > sizeof(g_js_arena)) return (void*)0;
    size_t* hdr = (size_t*)&g_js_arena[g_js_arena_off];
    hdr[0] = bsz; hdr[1] = 0x53434A53ULL;
    g_js_arena_off += total;
    return (void*)(hdr + 2);
}
static inline void duk_fs_free(void* p) {
    if (!p) return;
    size_t* hdr = ((size_t*)p) - 2;
    if (hdr[1] != 0x53434A53ULL) return;
    int bin = duk_bin_idx(hdr[0]);
    DukFreeNode* n = (DukFreeNode*)hdr;
    n->next = g_js_bins[bin];
    g_js_bins[bin] = n;
}
static inline void* duk_fs_realloc(void* p, size_t sz) {
    if (!p) return duk_fs_malloc(sz);
    if (sz == 0) { duk_fs_free(p); return (void*)0; }
    size_t old_sz = ((size_t*)p)[-2];
    if (sz <= old_sz) return p;
    void* n = duk_fs_malloc(sz);
    if (n) {
        uint8_t* dst = (uint8_t*)n; const uint8_t* src = (const uint8_t*)p;
        for (size_t i = 0; i < old_sz; i++) dst[i] = src[i];
        duk_fs_free(p);
    }
    return n;
}
static inline void* malloc(size_t sz) { return duk_fs_malloc(sz); }
static inline void  free(void* p) { duk_fs_free(p); }
static inline void* realloc(void* p, size_t sz) { return duk_fs_realloc(p, sz); }
static inline void  abort(void) { for(;;) __asm__ volatile("hlt"); }

static inline int vsnprintf(char* buf, size_t sz, const char* fmt, va_list ap) {
    if (!buf || sz == 0) return 0;
    size_t o = 0;
    for (size_t i = 0; fmt && fmt[i] && o + 1 < sz; i++) {
        if (fmt[i] == '%' && fmt[i + 1]) {
            i++;
            if (fmt[i] == 'l' && fmt[i + 1]) i++;
            if (fmt[i] == 's') {
                const char* s = va_arg(ap, const char*);
                if (!s) s = "(null)";
                while (*s && o + 1 < sz) buf[o++] = *s++;
            } else if (fmt[i] == 'd' || fmt[i] == 'i' || fmt[i] == 'u') {
                long v = va_arg(ap, long);
                char tmp[24]; int tp = 0;
                if (v < 0 && fmt[i] != 'u') { buf[o++] = '-'; v = -v; }
                unsigned long uv = (unsigned long)v;
                if (uv == 0 && o + 1 < sz) buf[o++] = '0';
                while (uv > 0 && tp < 23) { tmp[tp++] = (char)('0' + (uv % 10)); uv /= 10; }
                while (tp > 0 && o + 1 < sz) buf[o++] = tmp[--tp];
            } else if (fmt[i] == 'c') {
                buf[o++] = (char)va_arg(ap, int);
            } else {
                buf[o++] = fmt[i];
            }
        } else {
            buf[o++] = fmt[i];
        }
    }
    buf[o] = '\0';
    return (int)o;
}
static inline int snprintf(char* buf, size_t sz, const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, sz, fmt, ap); va_end(ap); return r;
}
static inline int sprintf(char* buf, const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, 256, fmt, ap); va_end(ap); return r;
}
static inline int sscanf(const char* s, const char* fmt, ...) { (void)s; (void)fmt; return 0; }


#define DUK_USE_DATE_GET_NOW(ctx) (1766000000000.0)
#define DUK_USE_DATE_GET_LOCAL_TZOFFSET(d) (0)
#undef DUK_USE_DATE_NOW_GETTIMEOFDAY
#undef DUK_USE_DATE_NOW_WINDOWS
#undef DUK_USE_DATE_TZO_WINDOWS
#undef DUK_USE_DATE_PRS_STRPTIME
#undef DUK_USE_DATE_FMT_STRFTIME

static inline double duk_fs_fabs(double x) { return x < 0.0 ? -x : x; }
static inline double duk_fs_floor(double x) { long long i = (long long)x; return (x < 0.0 && (double)i != x) ? (double)(i - 1) : (double)i; }
static inline double duk_fs_ceil(double x) { long long i = (long long)x; return (x > 0.0 && (double)i != x) ? (double)(i + 1) : (double)i; }
static inline double duk_fs_fmod(double x, double y) { if (y == 0.0) return 0.0; long long q = (long long)(x / y); return x - (double)q * y; }
static inline double duk_fs_sqrt(double x) { if (x <= 0.0) return 0.0; double r = x; for (int i = 0; i < 16; i++) r = 0.5 * (r + x / r); return r; }
static inline double duk_fs_sin(double x) {
    const double pi = 3.14159265358979323846;
    x = duk_fs_fmod(x + pi, 2.0 * pi); if (x < 0.0) x += 2.0 * pi; x -= pi;
    double x2 = x * x; return x * (1.0 - x2 / 6.0 * (1.0 - x2 / 20.0 * (1.0 - x2 / 42.0)));
}
static inline double duk_fs_cos(double x) { return duk_fs_sin(x + 1.5707963267948966); }
static inline double duk_fs_atan2(double y, double x) {
    if (x == 0.0) return (y > 0.0) ? 1.5707963267948966 : ((y < 0.0) ? -1.5707963267948966 : 0.0);
    double z = y / x, a = duk_fs_fabs(z);
    double r = (a <= 1.0) ? (z / (1.0 + 0.28 * z * z)) : ((z > 0.0 ? 1.5707963267948966 : -1.5707963267948966) - z / (z * z + 0.28));
    if (x < 0.0) r += (y >= 0.0) ? 3.14159265358979323846 : -3.14159265358979323846;
    return r;
}