#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

static volatile uint32_t* g_lfb = NULL;
static uint32_t g_fb_w = 3840, g_fb_h = 2160;

static inline void vbe_outw(uint16_t p, uint16_t v) { __asm__ volatile ("outw %0, %1" : : "a"(v), "Nd"(p)); }
static inline void pci_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t pci_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }
static void vbe_write(uint16_t i, uint16_t v) { vbe_outw(0x01CE, i); vbe_outw(0x01CF, v); }

uint32_t detect_vga_lfb_phys(void) {
    for (uint8_t slot = 0; slot < 32; slot++) {
        uint32_t a = 0x80000000U | ((uint32_t)slot << 11);
        pci_outl(0xCF8, a);
        if ((pci_inl(0xCFC) & 0xFFFF) == 0xFFFF) continue;
        pci_outl(0xCF8, a | 0x08);
        if ((uint8_t)(pci_inl(0xCFC) >> 24) == 0x03) {
            pci_outl(0xCF8, a | 0x10);
            uint32_t bar0 = pci_inl(0xCFC) & 0xFFFFFFF0U;
            if (bar0 != 0) return bar0;
        }
    }
    return 0xFD000000U;
}

uint32_t init_bochs_vbe_lfb(uint32_t w, uint32_t h) {
    g_fb_w = w; g_fb_h = h;
    vbe_write(4, 0x00);
    vbe_write(1, (uint16_t)w);
    vbe_write(2, (uint16_t)h);
    vbe_write(3, 32);
    vbe_write(4, 0x41);
    uint32_t phys = detect_vga_lfb_phys();
    g_lfb = (volatile uint32_t*)(uintptr_t)phys;
    return phys;
}

extern uint32_t sys_scale_coordinate_value(uint32_t native_value);

void gfx_draw_pixel(uint32_t x, uint32_t y, uint32_t c) {
    uint32_t sx = sys_scale_coordinate_value(x);
    uint32_t sy = sys_scale_coordinate_value(y);
    if (g_lfb && sx < g_fb_w && sy < g_fb_h) g_lfb[sy * g_fb_w + sx] = c;
}


void request_ui_composition_refresh(void) {}
void lock_system_display(void) {}
uint32_t sys_get_hardware_monitor_width(void) { return g_fb_w; }
uint32_t sys_get_hardware_monitor_height(void) { return g_fb_h; }
void sys_dispatch_workspace_keyboard_events(uint8_t scancode) { (void)scancode; }
const char* prompt_admin_for_secondary_pin_dialog(void) { return "000000"; }
void gfx_get_screen_dimensions(uint32_t* w, uint32_t* h) {
    if (w) *w = g_fb_w;
    if (h) *h = g_fb_h;
}
void sys_monitor_terminate_task(uint32_t pid) { (void)pid; }
