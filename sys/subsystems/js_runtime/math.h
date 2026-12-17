#pragma once
#include "duk_freestanding_shims.h"

#define HUGE_VAL (__builtin_huge_val())
#define INFINITY (__builtin_inff())
#define NAN      (__builtin_nanf(""))
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define signbit(x) __builtin_signbit(x)

static inline double fabs(double x) { return duk_fs_fabs(x); }
static inline double floor(double x) { return duk_fs_floor(x); }
static inline double ceil(double x) { return duk_fs_ceil(x); }
static inline double trunc(double x) { return (double)((long long)x); }
static inline double round(double x) { return x >= 0.0 ? floor(x + 0.5) : ceil(x - 0.5); }
static inline double fmod(double x, double y) { return duk_fs_fmod(x, y); }
static inline double sqrt(double x) { return duk_fs_sqrt(x); }
static inline double sin(double x) { return duk_fs_sin(x); }
static inline double cos(double x) { return duk_fs_cos(x); }
static inline double tan(double x) { double c = cos(x); return c != 0.0 ? sin(x) / c : 0.0; }
static inline double atan2(double y, double x) { return duk_fs_atan2(y, x); }
static inline double atan(double x) { return duk_fs_atan2(x, 1.0); }
static inline double asin(double x) { return duk_fs_atan2(x, duk_fs_sqrt(1.0 - x * x)); }
static inline double acos(double x) { return duk_fs_atan2(duk_fs_sqrt(1.0 - x * x), x); }
static inline double exp(double x) {
    double s = 1.0, t = 1.0;
    for (int i = 1; i <= 16; i++) { t *= x / (double)i; s += t; }
    return s;
}
static inline double log(double x) {
    if (x <= 0.0) return -HUGE_VAL;
    double y = (x - 1.0) / (x + 1.0), y2 = y * y, s = 0.0, t = y;
    for (int i = 1; i <= 15; i += 2) { s += t / (double)i; t *= y2; }
    return 2.0 * s;
}
static inline double pow(double b, double e) {
    if (e == 0.0) return 1.0;
    if (b == 0.0) return 0.0;
    long long ie = (long long)e;
    if ((double)ie == e && ie >= -64 && ie <= 64) {
        double r = 1.0, base = ie < 0 ? 1.0 / b : b;
        long long n = ie < 0 ? -ie : ie;
        while (n > 0) { if (n & 1) r *= base; base *= base; n >>= 1; }
        return r;
    }
    return exp(e * log(fabs(b)));
}
static inline double fmin(double x, double y) { return x < y ? x : y; }
static inline double fmax(double x, double y) { return x > y ? x : y; }
