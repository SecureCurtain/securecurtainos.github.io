#pragma once

// Exact-width integer types for 64-bit Long Mode freestanding microkernel
typedef signed char        int8_t;
typedef short              int16_t;
typedef int                int32_t;
typedef long long          int64_t;

typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef unsigned long long uint64_t;

typedef int64_t            intptr_t;
typedef uint64_t           uintptr_t;

typedef int64_t            intmax_t;
typedef uint64_t           uintmax_t;


#include "stddef.h"
int printk(const char* fmt, ...);

#include "stdbool.h"
#ifndef STDIN_FILENO
#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#endif
void  serial_puts(const char* str);
void* memset(void* dst, int c, size_t n);
void* memcpy(void* dst, const void* src, size_t n);

void serial_putc(char c);
char* strcpy(char* dst, const char* src);
