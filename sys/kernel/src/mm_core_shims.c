#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"

extern int printk(const char* fmt, ...);

#define SHIM_PAGE_SIZE 4096U
#define SHIM_POOL_PAGES 1024U

static uint8_t g_shim_phys_pool[SHIM_POOL_PAGES * SHIM_PAGE_SIZE] __attribute__((aligned(4096)));
static uint32_t g_next_free_page = 0;
static bool g_mm_initialized = false;

void initialize_memory_manager(void) {
    if (!g_mm_initialized) {
        kmemset(g_shim_phys_pool, 0, sizeof(g_shim_phys_pool));
        g_next_free_page = 0;
        g_mm_initialized = true;
    }
}

uint8_t* fetch_physical_page_address(uint32_t page_index) {
    if (page_index >= SHIM_POOL_PAGES) {
        return NULL;
    }
    return &g_shim_phys_pool[page_index * SHIM_PAGE_SIZE];
}

uint32_t query_total_system_pages(void) {
    return SHIM_POOL_PAGES;
}

uint64_t sys_query_bare_metal_free_page_frames(void) {
    if (g_next_free_page >= SHIM_POOL_PAGES) {
        return 0;
    }
    return (uint64_t)(SHIM_POOL_PAGES - g_next_free_page);
}

void* native_pmm_allocate_zeroed_page(void) {
    if (!g_mm_initialized) {
        initialize_memory_manager();
    }
    if (g_next_free_page >= SHIM_POOL_PAGES) {
        return NULL;
    }
    uint8_t* page = &g_shim_phys_pool[g_next_free_page * SHIM_PAGE_SIZE];
    g_next_free_page++;
    kmemset(page, 0, SHIM_PAGE_SIZE);
    return (void*)page;
}

void native_mmu_reclaim_process_pages(uint64_t pid) {
    (void)pid;
}

bool sys_mmu_map_user_pages_range(uint32_t pid, uint64_t start_addr, uint32_t count) {
    (void)pid;
    (void)start_addr;
    (void)count;
    return true;
}

void native_copy_to_user_space(uint64_t dest_ptr, void* src, size_t size) {
    if (dest_ptr != 0 && src != NULL && size > 0) {
        kmemcpy((void*)(uintptr_t)dest_ptr, src, size);
    }
}

void decrypt_system_ram_image(const uint8_t* source_block, uint8_t* destination_page) {
    if (source_block != NULL && destination_page != NULL) {
        kmemcpy(destination_page, source_block, SHIM_PAGE_SIZE);
    }
}

void print_kernel_log(const char* msg, uint64_t pid) {
    if (msg != NULL) {
        printk("[PID %llu] %s\n", (unsigned long long)pid, msg);
    }
}

void print_kernel_panic(const char* msg, uint32_t code) {
    printk("[KERNEL PANIC 0x%x] %s\n", code, msg ? msg : "UNKNOWN");
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

void* memset(void* dst, int c, size_t n) { return kmemset(dst, c, n); }
void* memcpy(void* dst, const void* src, size_t n) { return kmemcpy(dst, src, n); }

char* strstr(const char* haystack, const char* needle) {
    if (!haystack || !needle) return NULL;
    if (*needle == '\0') return (char*)haystack;
    for (; *haystack != '\0'; haystack++) {
        const char* h = haystack;
        const char* n = needle;
        while (*h != '\0' && *n != '\0' && *h == *n) { h++; n++; }
        if (*n == '\0') return (char*)haystack;
    }
    return NULL;
}

char* strrchr(const char* s, int c) {
    if (!s) return NULL;
    const char* last = NULL;
    do {
        if (*s == (char)c) last = s;
    } while (*s++ != '\0');
    return (char*)last;
}

static uint32_t g_shim_rand_seed = 0x5EED1234U;
int rand(void) {
    g_shim_rand_seed = g_shim_rand_seed * 1103515245U + 12345U;
    return (int)((g_shim_rand_seed >> 16) & 0x7FFF);
}

int putchar(int c) {
    char buf[2] = { (char)c, '\0' };
    printk("%s", buf);
    return c;
}

void serial_puts(const char* str) {
    if (!str) return;
    for (const char* p = str; *p != '\0'; p++) {
        uint8_t ch = (uint8_t)(*p);
        __asm__ volatile ("outb %0, %1" : : "a"(ch), "Nd"((uint16_t)0x3F8));
    }
}

char* strchr(const char* s, int c) {
    if (!s) return NULL;
    while (*s != '\0') {
        if (*s == (char)c) return (char*)s;
        s++;
    }
    return ((char)c == '\0') ? (char*)s : NULL;
}

int atoi(const char* s) {
    if (!s) return 0;
    int sign = 1, res = 0;
    while (*s == ' ' || *s == '\t' || *s == '\n') s++;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') { s++; }
    while (*s >= '0' && *s <= '9') {
        res = res * 10 + (*s - '0');
        s++;
    }
    return sign * res;
}

bool is_user_buffer_safe(const void* ptr, size_t size) {
    (void)size;
    return (ptr != NULL) && ((uintptr_t)ptr < 0x0000800000000000ULL);
}

bool verify_user_credentials(const char* user, const char* pass) {
    return (user != NULL && pass != NULL && user[0] != '\0');
}


void serial_putc(char c) {
    uint8_t ch = (uint8_t)c;
    __asm__ volatile ("outb %0, %1" : : "a"(ch), "Nd"((uint16_t)0x3F8));
}

char* strcpy(char* dst, const char* src) {
    return kstrcpy(dst, src);
}
char* strcat(char* dst, const char* src) { if (dst && src) kstrcpy(dst + kstrlen(dst), src); return dst; }

#include "core_allocator.h"

void __main(void) {}
uint64_t g_first_process_pml4 = 0x100000ULL;
MultiCoreSchedulerRegistry g_core_allocator;
uint8_t g_peripheral_registry[512] = {0};

bool sys_enforce_swap_memory_isolation(uint32_t pid, void* addr, size_t length) {
    (void)pid; (void)addr; (void)length;
    return true;
}