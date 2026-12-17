#ifndef SC_TIME_H_GUARD
#define SC_TIME_H_GUARD

#include "stdint.h"
#include "stddef.h"

typedef long time_t;
typedef long suseconds_t;

struct timeval { time_t tv_sec; suseconds_t tv_usec; };
struct timezone { int tz_minuteswest; int tz_dsttime; };
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};

static inline int gettimeofday(struct timeval* tv, void* tz) {
    (void)tz;
    if (tv) { tv->tv_sec = 1766000000L; tv->tv_usec = 0; }
    return 0;
}
static inline time_t time(time_t* t) { if (t) *t = 1766000000L; return 1766000000L; }
static inline struct tm* gmtime_r(const time_t* t, struct tm* r) {
    (void)t;
    if (r) { r->tm_year = 126; r->tm_mon = 11; r->tm_mday = 17; r->tm_hour = 12; r->tm_min = 0; r->tm_sec = 0; r->tm_wday = 4; r->tm_yday = 350; r->tm_isdst = 0; }
    return r;
}
static inline struct tm* localtime_r(const time_t* t, struct tm* r) { return gmtime_r(t, r); }
static inline time_t mktime(struct tm* tm) { (void)tm; return 1766000000L; }
static inline size_t strftime(char* s, size_t max, const char* fmt, const struct tm* tm) {
    (void)fmt; (void)tm;
    if (s && max > 0) s[0] = '\0';
    return 0;
}
static inline double difftime(time_t t1, time_t t0) { return (double)(t1 - t0); }
static inline char* strptime(const char* s, const char* fmt, struct tm* tm) { (void)s; (void)fmt; (void)tm; return (char*)0; }
#endif
