#include <stdarg.h>
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"
#include "scheduler.h"
#include "syscall.h"
#include "core_allocator.h"

/* Compiler stack-probe helper for >4KB stack frames on Windows/COFF targets */
void ___chkstk_ms(void) {}

/* Core kernel serial/console logger */
static void serial_put_char(char c) {
    char b[2] = { c, '\0' };
    serial_puts(b);
}

static void serial_put_uint(uint64_t val, uint32_t base, bool upper) {
    const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char buf[32];
    int i = 0;
    if (val == 0) { serial_put_char('0'); return; }
    while (val > 0 && i < 31) {
        buf[i++] = digits[val % base];
        val /= base;
    }
    while (--i >= 0) serial_put_char(buf[i]);
}

int printk(const char* fmt, ...) {
    if (!fmt) return 0;
    va_list args;
    va_start(args, fmt);
    for (const char* p = fmt; *p != '\0'; p++) {
        if (p[0] == '\\' && p[1] == 'n') {
            serial_put_char('\n');
            p++;
            continue;
        }
        if (*p != '%') {
            serial_put_char(*p);
            continue;
        }
        p++;
        while (*p >= '0' && *p <= '9') p++;
        if (*p == 'l' || *p == 'z') { p++; if (*p == 'l') p++; }
        switch (*p) {
            case 's': {
                const char* s = va_arg(args, const char*);
                serial_puts(s ? s : "(null)");
                break;
            }
            case 'd':
            case 'i': {
                int64_t v = va_arg(args, int);
                if (v < 0) { serial_put_char('-'); v = -v; }
                serial_put_uint((uint64_t)v, 10, false);
                break;
            }
            case 'u': {
                uint64_t v = va_arg(args, unsigned int);
                serial_put_uint(v, 10, false);
                break;
            }
            case 'x': {
                uint64_t v = va_arg(args, unsigned int);
                serial_put_uint(v, 16, false);
                break;
            }
            case 'X': {
                uint64_t v = va_arg(args, unsigned int);
                serial_put_uint(v, 16, true);
                break;
            }
            case 'p': {
                uint64_t v = (uint64_t)(uintptr_t)va_arg(args, void*);
                serial_puts("0x");
                serial_put_uint(v, 16, false);
                break;
            }
            case 'c': {
                char c = (char)va_arg(args, int);
                serial_put_char(c);
                break;
            }
            case '%':
                serial_put_char('%');
                break;
            default:
                serial_put_char('%');
                serial_put_char(*p);
                break;
        }
    }
    va_end(args);
    return 0;
}

/* Framebuffer & alert UI primitives */
void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    (void)x; (void)y; (void)w; (void)h; (void)color;
}

void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color) {
    (void)x; (void)y; (void)color;
    if (text) serial_puts(text);
}

void render_hardware_rejection_error_window(void) {
    serial_puts("[HW GATE] Hardware baseline requirements not met.\n");
}

void show_ui_alert(const char* title, const char* msg) {
    if (title) serial_puts(title);
    if (msg) serial_puts(msg);
}

/* Scheduler & thread queue symbols */
tcb_t thread_queue[64];

tcb_t* sched_get_current(void) {
    return &thread_queue[0];
}

bool sys_assign_process_to_enclave(uint32_t pid, SecurityEnclaveType enclave) {
    (void)pid; (void)enclave;
    return true;
}

/* Memory paging shims (complements mmu.c without conflicting with gdt_idt.c's page fault handler) */
void init_paging(void) {}

uint64_t memory_create_address_space(void) {
    return 0x200000ULL;
}

void memory_map_page(uint64_t pml4_phys, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) {
    (void)pml4_phys; (void)virt_addr; (void)phys_addr; (void)flags;
}

/* Network, HIPS & Crypto bridges */
void init_hardware_network_ring_buffers(void) {}

bool hips_inspect_payload(uint32_t src_ip, const uint8_t* payload, uint32_t len) {
    (void)src_ip; (void)payload; (void)len;
    return true;
}

void linux_network_server_process_ipc(const void* req, void* res) {
    (void)req; (void)res;
}

bool sys_linux_crypto_encrypt_sector(uint64_t lba, const uint8_t* in, uint8_t* out) {
    (void)lba;
    if (in && out) kmemcpy(out, in, 512);
    return true;
}

/* POSIX syscall & hardware entropy bridges */
void handle_posix_syscall(cpu_state_t* regs) {
    (void)regs;
}

uint8_t query_true_hardware_random_byte(void) {
    uint32_t lo;
    __asm__ volatile ("rdtsc" : "=a"(lo) : : "edx");
    return (uint8_t)(lo & 0xFF);
}

/* SIEM, VFS & background audit bridges */
void sys_signal_domain_join_siem_switch(bool active) {
    (void)active;
}

void verify_system_binary_signatures_async(void) {}

void vfs_close(int32_t fd) {
    (void)fd;
}
