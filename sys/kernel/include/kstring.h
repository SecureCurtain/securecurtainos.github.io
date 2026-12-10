#pragma once
#ifndef SECURECURTAIN_KSTRING_H
#define SECURECURTAIN_KSTRING_H

#include "stdint.h"
#include "stddef.h"
#include "stdarg.h"

static inline void* kmemset(void* dest, int c, size_t n) {
    unsigned char* d = (unsigned char*)dest;
    unsigned char val = (unsigned char)c;
    for (size_t i = 0; i < n; i++) {
        d[i] = val;
    }
    return dest;
}

static inline void* kmemcpy(void* dest, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dest;
    const unsigned char* s = (const unsigned char*)src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

static inline int kmemcmp(const void* s1, const void* s2, size_t n) {
    const unsigned char* a = (const unsigned char*)s1;
    const unsigned char* b = (const unsigned char*)s2;
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return (a[i] < b[i]) ? -1 : 1;
        }
    }
    return 0;
}

static inline size_t kstrlen(const char* s) {
    if (!s) {
        return 0;
    }
    size_t len = 0;
    while (s[len] != '\0') {
        len++;
    }
    return len;
}

static inline char* kstrcpy(char* dest, const char* src) {
    if (!dest || !src) {
        return dest;
    }
    size_t i = 0;
    while (src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
    return dest;
}

static inline int kstrcmp(const char* s1, const char* s2) {
    const unsigned char* a = (const unsigned char*)s1;
    const unsigned char* b = (const unsigned char*)s2;
    while (*a && (*a == *b)) {
        a++;
        b++;
    }
    return (int)(*a) - (int)(*b);
}

static inline void kstr_emit_char(char* buf, size_t size, size_t* pos, char ch) {
    if (buf && size > 0 && *pos + 1 < size) {
        buf[*pos] = ch;
    }
    (*pos)++;
}

static inline void kstr_emit_pad(char* buf, size_t size, size_t* pos, char pad_ch, size_t count) {
    for (size_t i = 0; i < count; i++) {
        kstr_emit_char(buf, size, pos, pad_ch);
    }
}

static inline void kstr_emit_padded(char* buf, size_t size, size_t* pos,
                                    const char* str, size_t len,
                                    size_t width, int left_align, char pad_ch) {
    size_t pad = (width > len) ? (width - len) : 0;
    if (!left_align && pad > 0) {
        kstr_emit_pad(buf, size, pos, pad_ch, pad);
    }
    for (size_t i = 0; i < len; i++) {
        kstr_emit_char(buf, size, pos, str[i]);
    }
    if (left_align && pad > 0) {
        kstr_emit_pad(buf, size, pos, ' ', pad);
    }
}

static inline size_t kstr_format_uint(uint64_t val, uint32_t base, int uppercase,
                                      char* out, size_t out_cap) {
    const char* digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[32];
    size_t n = 0;
    if (val == 0) {
        tmp[n++] = '0';
    } else {
        while (val > 0 && n < sizeof(tmp)) {
            tmp[n++] = digits[val % base];
            val /= base;
        }
    }
    size_t count = (n < out_cap) ? n : out_cap;
    for (size_t i = 0; i < count; i++) {
        out[i] = tmp[n - 1 - i];
    }
    return count;
}

static inline int kvsnprintf(char* buf, size_t size, const char* fmt, va_list ap) {
    size_t pos = 0;
    if (!fmt) {
        if (buf && size > 0) {
            buf[0] = '\0';
        }
        return 0;
    }

    while (*fmt) {
        if (*fmt != '%') {
            kstr_emit_char(buf, size, &pos, *fmt++);
            continue;
        }
        fmt++;
        if (*fmt == '%') {
            kstr_emit_char(buf, size, &pos, *fmt++);
            continue;
        }

        int left_align = 0;
        char pad_ch = ' ';
        while (*fmt == '-' || *fmt == '0') {
            if (*fmt == '-') {
                left_align = 1;
                pad_ch = ' ';
            } else if (!left_align) {
                pad_ch = '0';
            }
            fmt++;
        }

        size_t width = 0;
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (size_t)(*fmt - '0');
            fmt++;
        }

        int len_mod = 0; /* 0 = default, 1 = l, 2 = ll/z */
        if (*fmt == 'l') {
            fmt++;
            if (*fmt == 'l') {
                len_mod = 2;
                fmt++;
            } else {
                len_mod = 1;
            }
        } else if (*fmt == 'z') {
            len_mod = 2;
            fmt++;
        }

        char num_buf[32];
        switch (*fmt) {
            case 's': {
                const char* s = va_arg(ap, const char*);
                if (!s) {
                    s = "(null)";
                }
                kstr_emit_padded(buf, size, &pos, s, kstrlen(s), width, left_align, ' ');
                break;
            }
            case 'c': {
                char c = (char)va_arg(ap, int);
                kstr_emit_padded(buf, size, &pos, &c, 1, width, left_align, ' ');
                break;
            }
            case 'd':
            case 'i': {
                int64_t v = (len_mod == 2) ? va_arg(ap, int64_t)
                          : (len_mod == 1) ? (int64_t)va_arg(ap, long)
                                           : (int64_t)va_arg(ap, int);
                int neg = (v < 0);
                uint64_t uv = neg ? (uint64_t)(-(v + 1)) + 1ULL : (uint64_t)v;
                size_t dlen = kstr_format_uint(uv, 10, 0, num_buf, sizeof(num_buf));
                if (neg && pad_ch == '0' && !left_align) {
                    kstr_emit_char(buf, size, &pos, '-');
                    kstr_emit_padded(buf, size, &pos, num_buf, dlen,
                                     (width > 0) ? width - 1 : 0, 0, '0');
                } else if (neg) {
                    char signed_buf[33];
                    signed_buf[0] = '-';
                    kmemcpy(&signed_buf[1], num_buf, dlen);
                    kstr_emit_padded(buf, size, &pos, signed_buf, dlen + 1, width, left_align, ' ');
                } else {
                    kstr_emit_padded(buf, size, &pos, num_buf, dlen, width, left_align, pad_ch);
                }
                break;
            }
            case 'u': {
                uint64_t uv = (len_mod == 2) ? va_arg(ap, uint64_t)
                            : (len_mod == 1) ? (uint64_t)va_arg(ap, unsigned long)
                                             : (uint64_t)va_arg(ap, unsigned int);
                size_t dlen = kstr_format_uint(uv, 10, 0, num_buf, sizeof(num_buf));
                kstr_emit_padded(buf, size, &pos, num_buf, dlen, width, left_align, pad_ch);
                break;
            }
            case 'x':
            case 'X': {
                int upper = (*fmt == 'X');
                uint64_t uv = (len_mod == 2) ? va_arg(ap, uint64_t)
                            : (len_mod == 1) ? (uint64_t)va_arg(ap, unsigned long)
                                             : (uint64_t)va_arg(ap, unsigned int);
                size_t dlen = kstr_format_uint(uv, 16, upper, num_buf, sizeof(num_buf));
                kstr_emit_padded(buf, size, &pos, num_buf, dlen, width, left_align, pad_ch);
                break;
            }
            case 'p': {
                uintptr_t ptr = (uintptr_t)va_arg(ap, void*);
                char pbuf[20];
                pbuf[0] = '0';
                pbuf[1] = 'x';
                size_t dlen = kstr_format_uint((uint64_t)ptr, 16, 0, &pbuf[2], sizeof(pbuf) - 2);
                kstr_emit_padded(buf, size, &pos, pbuf, dlen + 2, width, left_align, ' ');
                break;
            }
            case '\0':
                goto done;
            default:
                kstr_emit_char(buf, size, &pos, '%');
                kstr_emit_char(buf, size, &pos, *fmt);
                break;
        }
        fmt++;
    }

done:
    if (buf && size > 0) {
        size_t nul = (pos < size) ? pos : (size - 1);
        buf[nul] = '\0';
    }
    return (int)pos;
}

static inline int __attribute__((format(printf, 3, 4)))
ksnprintf(char* buf, size_t size, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = kvsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return ret;
}


static inline char *kstrncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i] != '\0'; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = '\0';
    return dst;
}

static inline int kstrncmp(const char *s1, const char *s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i] || s1[i] == '\0')
            return (unsigned char)s1[i] - (unsigned char)s2[i];
    }
    return 0;
}

static inline char *kstrcat(char *dst, const char *src) {
    char *p = dst + kstrlen(dst);
    while ((*p++ = *src++) != '\0') {}
    return dst;
}


static inline char *kstrrchr(const char *s, int c) {
    const char *last = (const char *)0;
    do {
        if (*s == (char)c) last = s;
    } while (*s++);
    return (char *)last;
}

#endif /* SECURECURTAIN_KSTRING_H */

int printk(const char* fmt, ...);

void* memset(void* dst, int c, size_t n);
void* memcpy(void* dst, const void* src, size_t n);
char* strstr(const char* haystack, const char* needle);
char* strrchr(const char* s, int c);
int   rand(void);
int   putchar(int c);

#include "stdbool.h"
void    serial_puts(const char* str);
char*   strchr(const char* s, int c);
int     atoi(const char* s);
bool    verify_user_credentials(const char* user, const char* pass);

char* strcat(char* dst, const char* src);
