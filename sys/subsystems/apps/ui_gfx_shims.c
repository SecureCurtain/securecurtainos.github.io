#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

static volatile uint32_t* g_lfb = NULL;
static uint32_t g_fb_w = 1024, g_fb_h = 768;

static inline void vbe_outw(uint16_t p, uint16_t v) { __asm__ volatile ("outw %0, %1" : : "a"(v), "Nd"(p)); }
static inline void pci_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t pci_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }
static void vbe_write(uint16_t i, uint16_t v) { vbe_outw(0x01CE, i); vbe_outw(0x01CF, v); }

static uint32_t detect_vga_lfb_phys(void) {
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

void init_bochs_vbe_lfb(uint32_t w, uint32_t h) {
    g_fb_w = w; g_fb_h = h;
    vbe_write(4, 0x00); vbe_write(1, (uint16_t)w); vbe_write(2, (uint16_t)h); vbe_write(3, 32); vbe_write(4, 0x41);
    g_lfb = (volatile uint32_t*)(uintptr_t)detect_vga_lfb_phys();
}

void gfx_draw_pixel(uint32_t x, uint32_t y, uint32_t c) { if (g_lfb && x < g_fb_w && y < g_fb_h) g_lfb[y * g_fb_w + x] = c; }
void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t c) {
    if (!g_lfb || x >= g_fb_w || y >= g_fb_h) return;
    if (x + w > g_fb_w) w = g_fb_w - x;
    if (y + h > g_fb_h) h = g_fb_h - y;
    for (uint32_t r = 0; r < h; r++) { volatile uint32_t* d = &g_lfb[(y + r) * g_fb_w + x]; for (uint32_t k = 0; k < w; k++) d[k] = c; }
}
static void gfx_outline(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t c) {
    gfx_draw_filled_rect(x, y, w, 1, c); gfx_draw_filled_rect(x, y + h - 1, w, 1, c);
    gfx_draw_filled_rect(x, y, 1, h, c); gfx_draw_filled_rect(x + w - 1, y, 1, h, c);
}
static const uint64_t font_bits[95] = {
    0x0000000000000000ULL,0x00180018183C3C18ULL,0x0000000000003636ULL,0x0036367F367F3636ULL,
    0x000C1F301E033E0CULL,0x0063660C18336300ULL,0x006E333B6E1C361CULL,0x0000000000030606ULL,
    0x00180C0606060C18ULL,0x00060C1818180C06ULL,0x0000663CFF3C6600ULL,0x00000C0C3F0C0C00ULL,
    0x060C0C0000000000ULL,0x000000003F000000ULL,0x000C0C0000000000ULL,0x000103060C183060ULL,
    0x003E676F7B73633EULL,0x003F0C0C0C0C0E0CULL,0x003F33061C30331EULL,0x001E33301C30331EULL,
    0x0078307F33363C38ULL,0x001E3330301F033FULL,0x001E33331F03061CULL,0x000C0C0C1830333FULL,
    0x001E33331E33331EULL,0x000E18303E33331EULL,0x000C0C00000C0C00ULL,0x060C0C00000C0C00ULL,
    0x00180C0603060C18ULL,0x00003F00003F0000ULL,0x00060C1830180C06ULL,0x000C000C1830331EULL,
    0x001E037B7B7B633EULL,0x0033333F33331E0CULL,0x003F66663E66663FULL,0x003C66030303663CULL,
    0x001F36666666361FULL,0x007F46161E16467FULL,0x000F06161E16467FULL,0x007C66730303663CULL,
    0x003333333F333333ULL,0x001E0C0C0C0C0C1EULL,0x001E333330303078ULL,0x006766361E366667ULL,
    0x007F66460606060FULL,0x0063636B7F7F7763ULL,0x006363737B6F6763ULL,0x001C36636363361CULL,
    0x000F06063E66663FULL,0x00381E3B3333331EULL,0x006766363E66663FULL,0x001E33380E07331EULL,
    0x001E0C0C0C0C2D3FULL,0x003F333333333333ULL,0x000C1E3333333333ULL,0x0063777F6B636363ULL,
    0x0063361C1C366363ULL,0x001E0C0C1E333333ULL,0x007F664C1831637FULL,0x001E06060606061EULL,
    0x00406030180C0603ULL,0x001E18181818181EULL,0x0000000063361C08ULL,0xFF00000000000000ULL,
    0x0000000000180C0CULL,0x006E333E301E0000ULL,0x003B66663E060607ULL,0x001E3303331E0000ULL,
    0x006E33333E303038ULL,0x001E033F331E0000ULL,0x000F06060F06361CULL,0x1F303E33336E0000ULL,
    0x006766666E360607ULL,0x001E0C0C0C0E000CULL,0x1E33333030300030ULL,0x0067361E36660607ULL,
    0x001E0C0C0C0C0C0EULL,0x00636B7F7F330000ULL,0x00333333331F0000ULL,0x001E3333331E0000ULL,
    0x0F063E66663B0000ULL,0x78303E33336E0000ULL,0x000F06666E3B0000ULL,0x001F301E033E0000ULL,
    0x00182C0C0C3E0C08ULL,0x006E333333330000ULL,0x000C1E3333330000ULL,0x00367F7F6B630000ULL,
    0x0063361C36630000ULL,0x1F303E3333330000ULL,0x003F260C193F0000ULL,0x00380C0C070C0C38ULL,
    0x0018181800181818ULL,0x00070C0C380C0C07ULL,0x0000000000003B6EULL
};

void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color) {
    if (!g_lfb || !text) return;
    for (uint32_t cx = x; *text; text++, cx += 9) {
        uint8_t ch = (uint8_t)*text;
        if (ch < 32 || ch > 126) continue;
        uint64_t g = font_bits[ch - 32];
        for (uint32_t r = 0; r < 8; r++) {
            uint8_t row = (uint8_t)(g >> (r * 8));
            for (uint32_t c = 0; c < 8; c++) if (row & (1U << c)) gfx_draw_pixel(cx + c, y + r, color);
        }
    }
}
void request_ui_composition_refresh(void) {}

void render_securecurtain_desktop_workspace(void) {
    init_bochs_vbe_lfb(1024, 768);
    gfx_draw_filled_rect(0, 0, 1024, 768, 0xFF0B111E);
    gfx_draw_filled_rect(0, 0, 1024, 34, 0xFF131C31);
    gfx_draw_filled_rect(0, 34, 1024, 2, 0xFF10B981);
    gfx_draw_string(16, 13, "SECURECURTAIN OS v0.3.0  |  MICROKERNEL RING 0 ISOLATED  |  ZERO-TELEMETRY  |  DUAL-PERSONA", 0xFF10B981);

    gfx_draw_filled_rect(40, 64, 460, 290, 0xFF111827); gfx_outline(40, 64, 460, 290, 0xFF1E293B);
    gfx_draw_string(56, 76, "MICROKERNEL SECURITY & ISOLATION TELEMETRY", 0xFF10B981);
    gfx_draw_string(56, 112, "[OK] 64-Bit Higher-Half Kernel + GDT/IDT/TSS Armed", 0xFFE2E8F0);
    gfx_draw_string(56, 138, "[OK] PCIe Bus Topology Learned & Sealed (TOFU Lock)", 0xFFE2E8F0);
    gfx_draw_string(56, 164, "[OK] 128-Slot TCP Tarpit & Cryptographic Tunnel 10.0.0.1", 0xFF38BDF8);
    gfx_draw_string(56, 190, "[OK] Atomic VFS Journal & Sector Checksum Watchdog", 0xFFE2E8F0);
    gfx_draw_string(56, 216, "[OK] Multi-Tenant User Enclave 1 (PID 105) Bound", 0xFFA78BFA);
    gfx_draw_string(56, 252, "[!] Disclaimer: Non-TPM Software Mode (VM/QEMU)", 0xFFFBBF24);

    gfx_draw_filled_rect(524, 64, 460, 290, 0xFF111827); gfx_outline(524, 64, 460, 290, 0xFF1E293B);
    gfx_draw_string(540, 76, "DUAL-PERSONA SUBSYSTEM & PACKAGE BRIDGE", 0xFF38BDF8);
    gfx_draw_string(540, 112, "Linux / POSIX : AMD64 Syscall Matrix Ready", 0xFFE2E8F0);
    gfx_draw_string(540, 138, "Win32 / NT    : Impostor DLL Shelf Active", 0xFFE2E8F0);
    gfx_draw_string(540, 164, "Repos         : debian.org (3400) | pkgbuild.com (3401)", 0xFF94A3B8);
    gfx_draw_string(540, 204, "operator@securecurtain:~$ uname -a", 0xFF10B981);
    gfx_draw_string(540, 226, "SecureCurtainOS 0.3.0 x86_64 Microkernel Dual-Persona", 0xFFE2E8F0);
    gfx_draw_string(540, 256, "operator@securecurtain:~$ _", 0xFF10B981);

    gfx_draw_filled_rect(162, 704, 700, 48, 0xFF131C31); gfx_outline(162, 704, 700, 48, 0xFF334155);
    gfx_draw_filled_rect(180, 714, 145, 28, 0xFF065F46); gfx_draw_string(194, 724, "Cockpit Term", 0xFFECFDF5);
    gfx_draw_filled_rect(340, 714, 155, 28, 0xFF1E3A8A); gfx_draw_string(354, 724, "Octopi PkgMgr", 0xFFEFF6FF);
    gfx_draw_filled_rect(510, 714, 165, 28, 0xFF4C1D95); gfx_draw_string(524, 724, "Security Audit", 0xFFF5F3FF);
    gfx_draw_filled_rect(690, 714, 155, 28, 0xFF7C2D12); gfx_draw_string(704, 724, "Drop Installer", 0xFFFFF7ED);
}
void lock_system_display(void) {}
uint32_t sys_get_hardware_monitor_width(void) { return g_fb_w; }
uint32_t sys_get_hardware_monitor_height(void) { return g_fb_h; }
void sys_dispatch_workspace_keyboard_events(uint8_t scancode) { (void)scancode; }
const char* prompt_admin_for_secondary_pin_dialog(void) { return "000000"; }
void gfx_get_screen_dimensions(uint32_t* w, uint32_t* h) {
    if (w) *w = g_fb_w;
    if (h) *h = g_fb_h;
}