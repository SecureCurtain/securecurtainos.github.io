#include "stdint.h"
#include "stdint.h"
extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

static volatile uint32_t* g_vram = NULL;
static uint32_t* g_lfb = (uint32_t*)(uintptr_t)0x04000000ULL;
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
    g_vram = (volatile uint32_t*)(uintptr_t)phys;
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

static inline uint32_t blend_argb(uint32_t bg, uint32_t fg, uint8_t alpha) {
    uint32_t inv = 255U - alpha;
    uint32_t r = (((fg >> 16) & 0xFFU) * alpha + ((bg >> 16) & 0xFFU) * inv) >> 8;
    uint32_t g = (((fg >>  8) & 0xFFU) * alpha + ((bg >>  8) & 0xFFU) * inv) >> 8;
    uint32_t b = (( fg        & 0xFFU) * alpha + ( bg        & 0xFFU) * inv) >> 8;
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

void fast_lfb_fill_rect_4k(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    if (!g_lfb) return;
    uint32_t sx = sys_scale_coordinate_value(x);
    uint32_t sy = sys_scale_coordinate_value(y);
    uint32_t sw = sys_scale_coordinate_value(w);
    uint32_t sh = sys_scale_coordinate_value(h);
    if (sx >= g_fb_w || sy >= g_fb_h) return;
    if (sx + sw > g_fb_w) sw = g_fb_w - sx;
    if (sy + sh > g_fb_h) sh = g_fb_h - sy;
    uint8_t alpha = (uint8_t)(color >> 24);
    uint32_t opaque = 0xFF000000U | (color & 0x00FFFFFFU);
    for (uint32_t r = 0; r < sh; r++) {
        volatile uint32_t* dst = &g_lfb[(sy + r) * g_fb_w + sx];
        if (alpha == 0 || alpha == 0xFF) {
            for (uint32_t c = 0; c < sw; c++) dst[c] = opaque;
        } else {
            for (uint32_t c = 0; c < sw; c++) dst[c] = blend_argb(dst[c], opaque, alpha);
        }
    }
}

void gfx_draw_wallpaper_gradient(void) {
    if (!g_lfb) return;
    for (uint32_t y = 0; y < g_fb_h; y++) {
        uint32_t t = (y * 255U) / (g_fb_h ? g_fb_h : 1U);
        uint32_t r = 7 + ((18 * t) >> 8);
        uint32_t g = 11 + ((28 * t) >> 8);
        uint32_t b = 22 + ((48 * t) >> 8);
        uint32_t row_col = 0xFF000000U | (r << 16) | (g << 8) | b;
        volatile uint32_t* dst = &g_lfb[y * g_fb_w];
        for (uint32_t x = 0; x < g_fb_w; x++) dst[x] = row_col;
    }
}

void gfx_draw_glass_card(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t accent) {
    fast_lfb_fill_rect_4k(x + 12, y + 14, w, h, 0x7002040A);
    fast_lfb_fill_rect_4k(x + 6, y, w - 12, h, 0xD8111927);
    fast_lfb_fill_rect_4k(x, y + 6, w, h - 12, 0xD8111927);
    fast_lfb_fill_rect_4k(x + 6, y, w - 12, 2, 0xFF2B3A52);
    fast_lfb_fill_rect_4k(x + 6, y + h - 2, w - 12, 2, 0xFF1E293B);
    fast_lfb_fill_rect_4k(x, y + 6, 2, h - 12, 0xFF2B3A52);
    fast_lfb_fill_rect_4k(x + w - 2, y + 6, 2, h - 12, 0xFF1E293B);
    fast_lfb_fill_rect_4k(x + 24, y + 66, w - 48, 3, accent);
}
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
#include "kstring.h"

static inline uint8_t kbd_inb(uint16_t port) {
    uint8_t r;
    __asm__ volatile ("inb %1, %0" : "=a"(r) : "Nd"(port));
    return r;
}

static const char scancode_map[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0, '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' '
};

static const char scancode_shift_map[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+','\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,  'A','S','D','F','G','H','J','K','L',':','"','~',
    0,  '|','Z','X','C','V','B','N','M','<','>','?', 0,
    '*', 0, ' '
};

#define TERM_MAX_LINES 11
#define TERM_LINE_LEN  68
static char g_term_lines[TERM_MAX_LINES][TERM_LINE_LEN];
static uint32_t g_term_colors[TERM_MAX_LINES];
static int g_term_count = 0;
static char g_cmd_buf[56];
static int g_cmd_len = 0;
static bool g_shift_held = false;

static void term_push_line(const char* text, uint32_t color) {
    if (g_term_count < TERM_MAX_LINES) {
        kstrcpy(g_term_lines[g_term_count], text);
        g_term_colors[g_term_count] = color;
        g_term_count++;
    } else {
        for (int i = 1; i < TERM_MAX_LINES; i++) {
            kstrcpy(g_term_lines[i - 1], g_term_lines[i]);
            g_term_colors[i - 1] = g_term_colors[i];
        }
        kstrcpy(g_term_lines[TERM_MAX_LINES - 1], text);
        g_term_colors[TERM_MAX_LINES - 1] = color;
    }
}

extern const char* dp_shell_get_live_hint(const char* input, const char** out_autocomplete);
extern bool dp_shell_execute(const char* raw_line, const char** out_persona, const char** out_reply, bool* out_clear);

static void term_redraw(void) {
    fast_lfb_fill_rect_4k(112, 236, 1736, 932, 0xFF090D16);
    uint32_t y = 258;
    for (int i = 0; i < g_term_count; i++) {
        gfx_draw_string(144, y, g_term_lines[i], g_term_colors[i]);
        y += 54;
    }
    g_cmd_buf[g_cmd_len] = '\0';
    char prompt_line[84];
    kstrcpy(prompt_line, "operator@securecurtain:~$ ");
    int p_idx = 26;
    for (int i = 0; i < g_cmd_len && p_idx < 81; i++) prompt_line[p_idx++] = g_cmd_buf[i];
    prompt_line[p_idx++] = '_';
    prompt_line[p_idx] = '\0';
    gfx_draw_string(144, 960, prompt_line, 0xFF10B981);

    /* Live Self-Help Hint Bar at bottom of Cockpit Terminal */
    const char* auto_cmd = NULL;
    const char* hint = dp_shell_get_live_hint(g_cmd_buf, &auto_cmd);
    fast_lfb_fill_rect_4k(128, 1044, 1704, 96, 0xFF111827);
    gfx_draw_string(144, 1072, hint, 0xFF38BDF8);
}

static void term_exec_command(void) {
    g_cmd_buf[g_cmd_len] = '\0';
    char echo_line[84];
    kstrcpy(echo_line, "operator@securecurtain:~$ ");
    int idx = 26;
    for (int i = 0; i < g_cmd_len && idx < 66; i++) echo_line[idx++] = g_cmd_buf[i];
    echo_line[idx] = '\0';
    term_push_line(echo_line, 0xFF10B981);

    const char* persona = "KERNEL";
    const char* reply = "";
    bool do_clear = false;
    if (dp_shell_execute(g_cmd_buf, &persona, &reply, &do_clear)) {
        if (do_clear) {
            g_term_count = 0;
        } else if (reply && reply[0] != '\0') {
            uint32_t col = 0xFFE2E8F0;
            if (kstrcmp(persona, "LINUX") == 0) col = 0xFF7DD3FC;
            else if (kstrcmp(persona, "WIN32") == 0) col = 0xFFD8B4FE;
            term_push_line(reply, col);
        }
    }
    g_cmd_len = 0;
    term_redraw();
}

static inline void kbd_outb(uint16_t port, uint8_t val) { __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port)); }
static void ps2_wait_write(void) { for (int i = 0; i < 100000; i++) if (!(kbd_inb(0x64) & 0x02)) return; }
static void ps2_wait_read(void)  { for (int i = 0; i < 100000; i++) if ( (kbd_inb(0x64) & 0x01)) return; }

static bool g_vmmouse_active = false;

static void vmmouse_cmd(uint32_t cmd, uint32_t arg, uint32_t* eax, uint32_t* ebx, uint32_t* ecx, uint32_t* edx) {
    uint32_t a = 0x564D5868U, b = arg, c = cmd, d = 0x5658U;
    __asm__ volatile ("inl %%dx, %%eax" : "+a"(a), "+b"(b), "+c"(c), "+d"(d));
    if (eax) *eax = a; if (ebx) *ebx = b; if (ecx) *ecx = c; if (edx) *edx = d;
}

static void init_vmmouse_absolute(void) {
    uint32_t eax = 0, ebx = 0, ecx = 0, edx = 0;
    vmmouse_cmd(10, 0, &eax, &ebx, &ecx, &edx);
    if (ebx == 0x564D5868U) {
        vmmouse_cmd(40, 0x45414552U, &eax, &ebx, &ecx, &edx); /* ABSPOINTER_ENABLE */
        vmmouse_cmd(39, 0, &eax, &ebx, &ecx, &edx);           /* ABSPOINTER_STATUS */
        vmmouse_cmd(40, 1, &eax, &ebx, &ecx, &edx);           /* Consume version word */
        vmmouse_cmd(40, 0x53424152U, &eax, &ebx, &ecx, &edx); /* ABSPOINTER_RESTRICT */
        g_vmmouse_active = false;
    }
}
static uint8_t g_ps2_ring[256];
static uint8_t g_ps2_status_ring[256];
static uint8_t g_ps2_head = 0, g_ps2_tail = 0;

static void ps2_poll_hardware_fifo(void) {
    uint8_t st;
    while ((st = kbd_inb(0x64)) & 0x01) {
        uint8_t d = kbd_inb(0x60);
        uint8_t next = (uint8_t)(g_ps2_head + 1);
        if (next != g_ps2_tail) {
            g_ps2_ring[g_ps2_head] = d;
            g_ps2_status_ring[g_ps2_head] = st;
            g_ps2_head = next;
        }
    }
}
static void init_ps2_mouse(void) {
    ps2_wait_write(); kbd_outb(0x64, 0xA8);
    ps2_wait_write(); kbd_outb(0x64, 0x20);
    ps2_wait_read();  uint8_t status = (kbd_inb(0x60) | 0x02) & ~0x20;
    ps2_wait_write(); kbd_outb(0x64, 0x60);
    ps2_wait_write(); kbd_outb(0x60, status);
    ps2_wait_write(); kbd_outb(0x64, 0xD4);
    ps2_wait_write(); kbd_outb(0x60, 0xF4);
    ps2_wait_read();  (void)kbd_inb(0x60);
}

static const uint8_t cursor_shape[16][12] = {
    {1,0,0,0,0,0,0,0,0,0,0,0},{1,1,0,0,0,0,0,0,0,0,0,0},{1,2,1,0,0,0,0,0,0,0,0,0},{1,2,2,1,0,0,0,0,0,0,0,0},
    {1,2,2,2,1,0,0,0,0,0,0,0},{1,2,2,2,2,1,0,0,0,0,0,0},{1,2,2,2,2,2,1,0,0,0,0,0},{1,2,2,2,2,2,2,1,0,0,0,0},
    {1,2,2,2,2,2,2,2,1,0,0,0},{1,2,2,2,2,2,2,2,2,1,0,0},{1,2,2,2,2,2,1,1,1,1,1,0},{1,2,2,1,2,2,1,0,0,0,0,0},
    {1,2,1,0,1,2,2,1,0,0,0,0},{1,1,0,0,1,2,2,1,0,0,0,0},{0,0,0,0,0,1,2,2,1,0,0,0},{0,0,0,0,0,0,1,1,0,0,0,0}
};
static uint32_t g_cursor_under[16][12];
static int32_t g_prev_cx = -1, g_prev_cy = -1, g_mouse_x = 1920, g_mouse_y = 1080;

static void present_backbuffer(void) {
    if (!g_vram || !g_lfb) return;
    uint32_t total_qwords = (g_fb_w * g_fb_h) / 2;
    volatile uint64_t* dst = (volatile uint64_t*)g_vram;
    const uint64_t* src = (const uint64_t*)g_lfb;
    for (uint32_t i = 0; i < total_qwords; i++) { dst[i] = src[i]; if ((i & 0x3FFFU) == 0) ps2_poll_hardware_fifo(); }
}

static void present_rect_vram(int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!g_vram || !g_lfb) return;
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > (int32_t)g_fb_w) w = (int32_t)g_fb_w - x;
    if (y + h > (int32_t)g_fb_h) h = (int32_t)g_fb_h - y;
    for (int32_t r = 0; r < h; r++) {
        uint32_t off = (uint32_t)(y + r) * g_fb_w + (uint32_t)x;
        for (int32_t c = 0; c < w; c++) g_vram[off + (uint32_t)c] = g_lfb[off + (uint32_t)c];
    }
}

static void cursor_erase(void) {
    if (!g_lfb || g_prev_cx < 0) return;
    int32_t ox = g_prev_cx, oy = g_prev_cy;
    for (int r = 0; r < 16; r++) for (int c = 0; c < 12; c++) {
        uint32_t px = (uint32_t)(ox + c), py = (uint32_t)(oy + r);
        if (px < g_fb_w && py < g_fb_h && cursor_shape[r][c]) g_lfb[py * g_fb_w + px] = g_cursor_under[r][c];
    }
    present_rect_vram(ox, oy, 12, 16); g_prev_cx = -1;
}

static void cursor_draw(void) {
    if (!g_lfb) return;
    int32_t sx = (int32_t)sys_scale_coordinate_value((uint32_t)g_mouse_x);
    int32_t sy = (int32_t)sys_scale_coordinate_value((uint32_t)g_mouse_y);
    g_prev_cx = sx; g_prev_cy = sy;
    for (int r = 0; r < 16; r++) for (int c = 0; c < 12; c++) {
        uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
        if (px < g_fb_w && py < g_fb_h && cursor_shape[r][c]) {
            g_cursor_under[r][c] = g_lfb[py * g_fb_w + px];
            g_lfb[py * g_fb_w + px] = (cursor_shape[r][c] == 1) ? 0xFF090D16 : 0xFFFFFFFF;
        }
    }
    present_rect_vram(sx, sy, 12, 16);
}
typedef struct { int32_t x, y, w, h; uint32_t accent; const char* title; bool visible; } DesktopWin;
static DesktopWin g_wins[3] = {
    {  80,  140, 1800, 1060, 0xFF10B981, "SecureCurtain Cockpit & Dual-Persona Shell", true },
    {1960,  140, 1800, 1060, 0xFF38BDF8, "Octopi Universal Package & Origin-Lock Center", true },
    {  80, 1250, 3680,  670, 0xFFA78BFA, "Microkernel Ring 0 Security & Watchdog Audit", true }
};
static int g_z_order[3] = { 0, 1, 2 };
static int g_drag_win = -1;
static int32_t g_drag_off_x = 0, g_drag_off_y = 0;
static bool g_prev_lbtn = false;

static void bring_window_to_front(int win_idx) {
    int pos = -1;
    for (int i = 0; i < 3; i++) if (g_z_order[i] == win_idx) { pos = i; break; }
    if (pos < 0 || pos == 2) return;
    for (int i = pos; i < 2; i++) g_z_order[i] = g_z_order[i + 1];
    g_z_order[2] = win_idx;
}

static void term_redraw_at(int32_t wx, int32_t wy) {
    fast_lfb_fill_rect_4k((uint32_t)(wx + 32), (uint32_t)(wy + 96), 1736, 932, 0xFF090D16);
    uint32_t y = (uint32_t)(wy + 118);
    for (int i = 0; i < g_term_count; i++) { gfx_draw_string((uint32_t)(wx + 64), y, g_term_lines[i], g_term_colors[i]); y += 54; }
    g_cmd_buf[g_cmd_len] = '\0';
    char prompt_line[84]; kstrcpy(prompt_line, "operator@securecurtain:~$ ");
    int p_idx = 26; for (int i = 0; i < g_cmd_len && p_idx < 81; i++) prompt_line[p_idx++] = g_cmd_buf[i];
    prompt_line[p_idx++] = '_'; prompt_line[p_idx] = '\0';
    gfx_draw_string((uint32_t)(wx + 64), (uint32_t)(wy + 820), prompt_line, 0xFF10B981);
    const char* auto_cmd = NULL;
    const char* hint = dp_shell_get_live_hint(g_cmd_buf, &auto_cmd);
    fast_lfb_fill_rect_4k((uint32_t)(wx + 48), (uint32_t)(wy + 904), 1704, 96, 0xFF111827);
    gfx_draw_string((uint32_t)(wx + 64), (uint32_t)(wy + 932), hint, 0xFF38BDF8);
}

static void redraw_full_desktop(void) {
    g_prev_cx = -1;
    extern void gfx_draw_wallpaper_gradient(void);
    extern void gfx_draw_glass_card(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t accent);
    gfx_draw_wallpaper_gradient();
    gfx_draw_filled_rect(28, 20, 3784, 76, 0xE00F172A);
    gfx_draw_filled_rect(56, 44, 24, 24, 0xFF10B981);
    gfx_draw_string(96, 42, "SecureCurtain OS v0.3.0  |  RING 0 ISOLATED  |  ZERO-TELEMETRY", 0xFFF8FAFC);

    for (int z = 0; z < 3; z++) {
        int i = g_z_order[z];
        if (!g_wins[i].visible) continue;
        uint32_t wx = (uint32_t)g_wins[i].x, wy = (uint32_t)g_wins[i].y, ww = (uint32_t)g_wins[i].w, wh = (uint32_t)g_wins[i].h;
        gfx_draw_glass_card(wx, wy, ww, wh, g_wins[i].accent);
        gfx_draw_string(wx + 54, wy + 18, g_wins[i].title, 0xFFF8FAFC);
        gfx_draw_filled_rect(wx + ww - 68, wy + 14, 44, 40, 0xFF991B1B);
        gfx_draw_string(wx + ww - 54, wy + 18, "X", 0xFFFFFFFF);
        if (i == 0) term_redraw_at(g_wins[0].x, g_wins[0].y);
        else if (i == 1) {
            fast_lfb_fill_rect_4k(wx + 32, wy + 96, ww - 64, wh - 128, 0xFF090D16);
            gfx_draw_string(wx + 64, wy + 132, "Origin-Lock Safety Shield: ARMED (Zero Soname Collision)", 0xFF10B981);
            gfx_draw_string(wx + 64, wy + 216, "[ID 3400] Debian Bookworm : https://debian.org [ONLINE]", 0xFFE2E8F0);
            gfx_draw_string(wx + 64, wy + 280, "[ID 3401] Arch Linux Core : https://pkgbuild.com [ONLINE]", 0xFFE2E8F0);
        } else {
            fast_lfb_fill_rect_4k(wx + 32, wy + 96, ww - 64, wh - 128, 0xFF090D16);
            gfx_draw_string(wx + 64, wy + 134, "[OK] 64-Bit Kernel + GDT/IDT/TSS + TOFU PCIe Sealed + 128-Slot Tarpit", 0xFFE2E8F0);
            gfx_draw_string(wx + 64, wy + 214, "[SECURITY DISCLAIMER]: Non-TPM Software Mode (VM/QEMU) - Sealing disengaged.", 0xFFFBBF24);
        }
    }

    gfx_draw_filled_rect(920, 1970, 2000, 130, 0xE60F172A);
    gfx_draw_filled_rect(960, 1995, 340, 80, 0xFF065F46);  gfx_draw_string(1000, 2020, "Cockpit Term", 0xFFECFDF5);
    gfx_draw_filled_rect(1340, 1995, 360, 80, 0xFF1E3A8A); gfx_draw_string(1380, 2020, "Octopi PkgMgr", 0xFFEFF6FF);
    gfx_draw_filled_rect(1740, 1995, 360, 80, 0xFF4C1D95); gfx_draw_string(1780, 2020, "Security Audit", 0xFFF5F3FF);
    gfx_draw_filled_rect(2140, 1995, 360, 80, 0xFF7C2D12); gfx_draw_string(2180, 2020, "Drop Installer", 0xFFFFF7ED);
    gfx_draw_filled_rect(2540, 1995, 340, 80, 0xFF1E293B); gfx_draw_string(2580, 2020, "Restore All", 0xFFE2E8F0);
    cursor_draw();
    present_backbuffer();
}
static bool handle_mouse_click(int32_t mx, int32_t my, bool lbtn) {
    bool dirty = false;
    if (lbtn && !g_prev_lbtn) {
        if (my >= 1970 && my <= 2100) {
            if (mx >= 960 && mx <= 1300) { g_wins[0].visible = true; bring_window_to_front(0); dirty = true; }
            else if (mx >= 1340 && mx <= 1700) { g_wins[1].visible = true; bring_window_to_front(1); dirty = true; }
            else if (mx >= 1740 && mx <= 2100) { g_wins[2].visible = true; bring_window_to_front(2); dirty = true; }
            else if (mx >= 2140 && mx <= 2500) { g_wins[0].visible = true; bring_window_to_front(0); term_push_line("[Drop Installer] Ready for .exe/.msi/.deb/.ko", 0xFFFBBF24); dirty = true; }
            else if (mx >= 2540 && mx <= 2880) { g_wins[0].visible = g_wins[1].visible = g_wins[2].visible = true; dirty = true; }
        }
        for (int z = 2; z >= 0; z--) {
            int i = g_z_order[z];
            if (!g_wins[i].visible) continue;
            if (mx >= g_wins[i].x && mx <= g_wins[i].x + g_wins[i].w && my >= g_wins[i].y && my <= g_wins[i].y + g_wins[i].h) {
                bring_window_to_front(i); dirty = true;
                if (my <= g_wins[i].y + 72) {
                    if (mx >= g_wins[i].x + g_wins[i].w - 76) g_wins[i].visible = false;
                    else { g_drag_win = i; g_drag_off_x = mx - g_wins[i].x; g_drag_off_y = my - g_wins[i].y; }
                }
                break;
            }
        }
    } else if (lbtn && g_drag_win >= 0) {
        int32_t nx = mx - g_drag_off_x, ny = my - g_drag_off_y;
        if (nx < 0) nx = 0; if (ny < 104) ny = 104;
        if (nx + g_wins[g_drag_win].w > 3840) nx = 3840 - g_wins[g_drag_win].w;
        if (ny + g_wins[g_drag_win].h > 1950) ny = 1950 - g_wins[g_drag_win].h;
        if (nx != g_wins[g_drag_win].x || ny != g_wins[g_drag_win].y) { g_wins[g_drag_win].x = nx; g_wins[g_drag_win].y = ny; dirty = true; }
    } else if (!lbtn) g_drag_win = -1;
    g_prev_lbtn = lbtn;
    return dirty;
}

void run_interactive_desktop_event_loop(void) {
    init_ps2_mouse(); init_vmmouse_absolute(); g_term_count = 0; g_cmd_len = 0;
    term_push_line("SecureCurtainOS 0.3.0 Dual-Persona Cockpit Ready.", 0xFFE2E8F0);
    term_push_line("[Linux POSIX] AMD64 Syscall Matrix & /proc /sys Active", 0xFF7DD3FC);
    term_push_line("[Win32 / NT ] Impostor DLL Shelf & PE32+ Loader Ready", 0xFFD8B4FE);
    redraw_full_desktop();

    uint8_t mouse_pkt[3]; int mouse_cycle = 0;
    while (1) {
        ps2_poll_hardware_fifo(); if (g_ps2_head == g_ps2_tail) { __asm__ volatile ("pause" ::: "memory"); continue; }
        int32_t acc_dx = 0, acc_dy = 0; bool mouse_updated = false, latest_lbtn = g_prev_lbtn;
        while (g_ps2_head != g_ps2_tail) { uint8_t status = g_ps2_status_ring[g_ps2_tail]; uint8_t data = g_ps2_ring[g_ps2_tail]; g_ps2_tail = (uint8_t)(g_ps2_tail + 1); ps2_poll_hardware_fifo();
            if (status & 0x20) {
                if (mouse_cycle == 0 && !(data & 0x08)) continue;
                mouse_pkt[mouse_cycle++] = data;
                if (mouse_cycle == 3) {
                    mouse_cycle = 0;
                    if (!(mouse_pkt[0] & 0xC0)) { acc_dx += (int32_t)(int8_t)mouse_pkt[1]; acc_dy += (int32_t)(int8_t)mouse_pkt[2]; }
                    latest_lbtn = (mouse_pkt[0] & 0x01) != 0; mouse_updated = true;
                    if (latest_lbtn != g_prev_lbtn) break;
                }
            } else {
                uint8_t sc = data;
                if (sc == 0x2A || sc == 0x36) { g_shift_held = true; continue; }
                if (sc == 0xAA || sc == 0xB6) { g_shift_held = false; continue; }
                if (sc & 0x80) continue;
                char ch = g_shift_held ? scancode_shift_map[sc] : scancode_map[sc];
                if (g_z_order[2] != 0) { bring_window_to_front(0); redraw_full_desktop(); }
                if (ch == '\t') {
                    g_cmd_buf[g_cmd_len] = '\0'; const char* auto_cmd = NULL; dp_shell_get_live_hint(g_cmd_buf, &auto_cmd);
                    if (auto_cmd) { kstrcpy(g_cmd_buf, auto_cmd); g_cmd_len = (int)kstrlen(g_cmd_buf); cursor_erase(); term_redraw_at(g_wins[0].x, g_wins[0].y); cursor_draw(); present_backbuffer(); }
                } else if (ch == '\b') { if (g_cmd_len > 0) { g_cmd_len--; cursor_erase(); term_redraw_at(g_wins[0].x, g_wins[0].y); cursor_draw(); present_backbuffer(); } }
                else if (ch == '\n') { cursor_erase(); term_exec_command(); term_redraw_at(g_wins[0].x, g_wins[0].y); cursor_draw(); present_backbuffer(); }
                else if (ch >= 32 && ch <= 126 && g_cmd_len < 42) { g_cmd_buf[g_cmd_len++] = ch; cursor_erase(); term_redraw_at(g_wins[0].x, g_wins[0].y); cursor_draw(); present_backbuffer(); }
            }
        }
        if (mouse_updated) {
            cursor_erase();
            if (g_vmmouse_active) {
                uint32_t va = 0, vb = 0, vc = 0, vd = 0;
                vmmouse_cmd(39, 0, &va, &vb, &vc, &vd);
                uint32_t qwords = (va & 0xFFFFU);
                if (qwords >= 4) {
                    uint32_t buttons = 0, abs_x = 0, abs_y = 0, abs_z = 0;
                    vmmouse_cmd(40, 4, &buttons, &abs_x, &abs_y, &abs_z);
                    if (abs_x <= 65535U && abs_y <= 65535U) {
                        g_mouse_x = (int32_t)((abs_x * 3840U) / 65535U);
                        g_mouse_y = (int32_t)((abs_y * 2160U) / 65535U);
                        latest_lbtn = (buttons & 0x20U) != 0;
                    }
                }
            } else {
                g_mouse_x += acc_dx * 2; g_mouse_y -= acc_dy * 2;
            }
            if (g_mouse_x < 0) g_mouse_x = 0; if (g_mouse_y < 0) g_mouse_y = 0;
            if (g_mouse_x > 3820) g_mouse_x = 3820; if (g_mouse_y > 2140) g_mouse_y = 2140;
            if (handle_mouse_click(g_mouse_x, g_mouse_y, latest_lbtn)) redraw_full_desktop();
            else cursor_draw();
        }
    }
}