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
int printk(const char* fmt, ...) {
    if (fmt) serial_puts(fmt);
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
