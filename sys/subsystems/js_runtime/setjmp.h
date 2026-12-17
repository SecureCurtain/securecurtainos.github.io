#pragma once
#include "stdint.h"

typedef uint64_t jmp_buf[8];

static inline int setjmp(jmp_buf env) {
    return __builtin_setjmp((void**)env);
}
static inline __attribute__((noreturn)) void longjmp(jmp_buf env, int val) {
    (void)val;
    __builtin_longjmp((void**)env, 1);
}