#pragma once
#ifndef SECURECURTAIN_SYS_TIMER_H
#define SECURECURTAIN_SYS_TIMER_H

#include "stdint.h"

uint64_t get_system_uptime_ms(void);

static inline uint64_t sys_get_uptime_milliseconds(void) {
    return get_system_uptime_ms();
}

static inline uint64_t sys_timer_read_tsc(void) {
    uint32_t lo, hi;
    asm volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

#endif /* SECURECURTAIN_SYS_TIMER_H */
