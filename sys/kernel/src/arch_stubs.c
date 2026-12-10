#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

static inline uint64_t read_tsc_raw(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static uint64_t g_boot_tsc = 0;

uint32_t native_inl(uint16_t port) {
    uint32_t val;
    __asm__ volatile ("inl %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

void native_outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

void issue_hardware_bus_command(uint16_t port, uint16_t command) {
    native_outw(port, command);
}

uint32_t query_hardware_bus_register(uint16_t port) {
    return native_inl(port);
}

void write_pm_acpi_register(uint16_t command) {
    /* Standard QEMU/Bochs/ACPI PM1a control port fallback */
    native_outw(0x604, command);
}

void flush_all_tlb_entries(void) {
    uint64_t cr3;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
    __asm__ volatile ("mov %0, %%cr3" : : "r"(cr3) : "memory");
}

uint64_t get_system_uptime_ms(void) {
    uint64_t now = read_tsc_raw();
    if (g_boot_tsc == 0) {
        g_boot_tsc = now;
    }
    /* Approximate 2.0 GHz TSC calibration (2,000,000 ticks/ms) */
    return (now - g_boot_tsc) / 2000000ULL;
}

uint64_t native_get_system_time(void) {
    return get_system_uptime_ms();
}

void pit_wait_ms(uint32_t ms) {
    uint64_t start = get_system_uptime_ms();
    while ((get_system_uptime_ms() - start) < (uint64_t)ms) {
        __asm__ volatile ("pause");
    }
}

void native_pic_signal_eoi(uint8_t irq_number) {
    uint8_t eoi = 0x20;
    if (irq_number >= 8) {
        __asm__ volatile ("outb %0, %1" : : "a"(eoi), "Nd"((uint16_t)0xA0));
    }
    __asm__ volatile ("outb %0, %1" : : "a"(eoi), "Nd"((uint16_t)0x20));
}

void syscall_entry_stub(void) {
    /* Ring 3 -> Ring 0 syscall trampoline placeholder */
}

void restore_cpu_registers_and_resume(void* cpu_ctx) {
    (void)cpu_ctx;
}

void forward_registers_to_nt_env(uint64_t rax, uint64_t rdi, uint64_t rsi) {
    (void)rax;
    (void)rdi;
    (void)rsi;
}
