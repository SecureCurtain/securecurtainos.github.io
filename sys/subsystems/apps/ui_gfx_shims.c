#include "spotlight_palette.h"
#include "panel_manager.h"
#include "window_manager.h"
unsigned int g_ui_offset_x = 0, g_ui_offset_y = 0, g_ui_scale2x = 0;
#include "stdint.h"
#include "stdint.h"
extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

static volatile uint32_t* g_vram = NULL;
uint32_t* g_lfb = (uint32_t*)(uintptr_t)0x04000000ULL;
uint32_t g_fb_w = 3840, g_fb_h = 2160;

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
    extern void init_uefi_gop_multiplexer(uint64_t physical_fb_base_addr, uint32_t hw_w, uint32_t hw_h);
    init_uefi_gop_multiplexer(0, w, h);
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

static inline uint32_t blend_argb(uint32_t bg, uint32_t fg, uint8_t alpha) {
    uint32_t inv = 255U - alpha;
    uint32_t r = (((fg >> 16) & 0xFFU) * alpha + ((bg >> 16) & 0xFFU) * inv) >> 8;
    uint32_t g = (((fg >>  8) & 0xFFU) * alpha + ((bg >>  8) & 0xFFU) * inv) >> 8;
    uint32_t b = (( fg        & 0xFFU) * alpha + ( bg        & 0xFFU) * inv) >> 8;
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

void fast_lfb_fill_rect_4k(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) { if (g_ui_offset_x || g_ui_offset_y) { x += g_ui_offset_x; y += g_ui_offset_y; if (x < 84U || x >= 1825U || y < 112U || y >= 845U) return; }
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

static uint32_t g_cursor_under[48][48];
static int32_t g_prev_cx = -1, g_prev_cy = -1, g_mouse_x = 960, g_mouse_y = 540;
static uint32_t g_cursor_busy_frames = 0;
static uint32_t g_cursor_spin_tick = 0;

static const char* g_hand_bmp[22] = {
    ".....##.........", "....#WW#........", "....#WW#........", "....#WW#........",
    "....#WW#........", "....#WW###......", "....#WW#WW###...", "....#WW#WW#WW###",
    ".###.WW#WW#WW#WW", "#WW#WWWWWWWWWWWW", "#WWW#WWWWWWWWWWW", ".#WW#WWWWWWWWWWW",
    "..#WWWWWWWWWWWWW", "..#WWWWWWWWWWWWW", "...#WWWWWWWWWWWW", "...#WWWWWWWWWWW#",
    "....#WWWWWWWWWW#", "....#WWWWWWWWWW#", ".....#WWWWWWWW#.", ".....#WWWWWWWW#.",
    "......########..", "................"
};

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
    for (int r = 0; r < 48; r++) for (int c = 0; c < 48; c++) {
        uint32_t px = (uint32_t)(ox + c), py = (uint32_t)(oy + r);
        if (px < g_fb_w && py < g_fb_h) g_lfb[py * g_fb_w + px] = g_cursor_under[r][c];
    }
    present_rect_vram(ox, oy, 48, 48); g_prev_cx = -1;
}

static void cursor_draw(void) {
    if (!g_lfb) return;
    extern bool cockpit_is_hotspot(int32_t mx, int32_t my);
    extern void draw_rotating_chrome_globe_cursor(int32_t sx, int32_t sy, uint32_t frame_phase);

    int32_t sx = (g_mouse_x * (int32_t)g_fb_w) / 1920;
    int32_t sy = (g_mouse_y * (int32_t)g_fb_h) / 1080;
    g_prev_cx = sx; g_prev_cy = sy;
    for (int r = 0; r < 48; r++) for (int c = 0; c < 48; c++) {
        uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
        g_cursor_under[r][c] = (px < g_fb_w && py < g_fb_h) ? g_lfb[py * g_fb_w + px] : 0;
    }
    extern int cockpit_get_view(void);
    if (cockpit_get_view() == 0) {
        int rshape = wm_get_cursor_shape(g_mouse_x, g_mouse_y);
        if (rshape >= 2 && rshape <= 4) {
            sx = (sx > 16) ? (sx - 16) : 0;
            sy = (sy > 15) ? (sy - 15) : 0;
            g_prev_cx = sx; g_prev_cy = sy;
            for (int r = 0; r < 48; r++) for (int c = 0; c < 48; c++) {
                uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
                g_cursor_under[r][c] = (px < g_fb_w && py < g_fb_h) ? g_lfb[py * g_fb_w + px] : 0;
            }
            sx = (sx > 16) ? (sx - 16) : 0;
            sy = (sy > 15) ? (sy - 15) : 0;
            g_prev_cx = sx; g_prev_cy = sy;
            for (int r = 0; r < 48; r++) for (int c = 0; c < 48; c++) {
                uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
                g_cursor_under[r][c] = (px < g_fb_w && py < g_fb_h) ? g_lfb[py * g_fb_w + px] : 0;
            }
            static const char* k_arrow_h[16] = {
                "................","................","................","....#......#....",
                "...##......##...","..#W#......#W#..",".#WW########WW#.","#WWWWWWWWWWWWWW#",
                ".#WW########WW#.","..#W#......#W#..","...##......##...","....#......#....",
                "................","................","................","................"
            };
            static const char* k_arrow_v[16] = {
                ".......##.......","......#WW#......",".....#WWWW#.....","....#WWWWWW#....",
                "...###WWWW###...","......#WW#......","......#WW#......","......#WW#......",
                "......#WW#......","......#WW#......","...###WWWW###...","....#WWWWWW#....",
                ".....#WWWW#.....","......#WW#......",".......##.......","................"
            };
            static const char* k_arrow_d[16] = {
                "................",".######.........",".#WWWW#.........",".#WWW#..........",
                ".#WW#W#.........",".#W#.#W#........",".##...#W#.......",".......#W#......",
                "........#W#...##",".........#W#.#W#","..........#W#WW#","...........#WWW#",
                "..........#WWWW#","..........######","................","................"
            };
            const char** bmp = (rshape == 2) ? k_arrow_h : ((rshape == 3) ? k_arrow_v : k_arrow_d);
            for (int r = 0; r < 32; r++) for (int c = 0; c < 32; c++) {
                uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
                if (px < g_fb_w && py < g_fb_h) {
                    char ch = bmp[r >> 1][c >> 1];
                    if (ch == '#') g_lfb[py * g_fb_w + px] = 0xFF060A14;
                    else if (ch == 'W') g_lfb[py * g_fb_w + px] = 0xFF38BDF8;
                }
            }
            present_rect_vram(sx, sy, 48, 48);
            return;
        }
    }
    if (cockpit_is_hotspot(g_mouse_x, g_mouse_y)) {
        for (int r = 0; r < 44; r++) for (int c = 0; c < 32; c++) {
            uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
            if (px < g_fb_w && py < g_fb_h) {
                char ch = g_hand_bmp[r >> 1][c >> 1];
                if (ch == '#') g_lfb[py * g_fb_w + px] = 0xFF060A14;
                else if (ch == 'W') g_lfb[py * g_fb_w + px] = (c < 14) ? 0xFFFFFFFF : 0xFFBAE6FD;
            }
        }
        present_rect_vram(sx, sy, 48, 48);
        return;
    }

    for (int r = 0; r < 26; r++) {
        int w = (r < 17) ? (r + 1) : (26 - r);
        for (int c = 0; c < w; c++) {
            uint32_t px = (uint32_t)(sx + c), py = (uint32_t)(sy + r);
            if (px < g_fb_w && py < g_fb_h) {
                bool edge = (c <= 1 || c >= w - 2 || r >= 24);
                g_lfb[py * g_fb_w + px] = edge ? 0xFF060A14 : 0xFFF8FAFC;
            }
        }
    }
    present_rect_vram(sx, sy, 48, 48);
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
static bool g_alt_held = false;
static bool g_ctrl_held = false;
static bool g_prev_rbtn = false;
static bool g_cur_rbtn = false;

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

extern int cockpit_get_view(void);
extern bool power_studio_is_previewing(void);
extern void power_studio_stop_preview(void);
extern void render_fullscreen_screensaver_overlay(void);
extern void render_desktop_single_icon(void);
extern void render_cockpit_control_panel(void);
extern bool handle_cockpit_click(int32_t mx, int32_t my);

static void redraw_full_desktop(void) {
    g_prev_cx = -1;
    extern void gfx_draw_wallpaper_gradient(void);
    gfx_draw_wallpaper_gradient();
    if (cockpit_get_view() != 0) gfx_draw_filled_rect(28, 20, 3784, 76, 0xE00F172A);
    if (cockpit_get_view() != 0) gfx_draw_filled_rect(56, 44, 24, 24, 0xFF38BDF8);
    if (cockpit_get_view() != 0) gfx_draw_string(96, 42, "SecureCurtain OS v0.8.0  |  RING 0 ISOLATED  |  ZERO-TELEMETRY", 0xFFF8FAFC);

    if (power_studio_is_previewing()) { render_fullscreen_screensaver_overlay(); present_backbuffer(); return; }
    int view = cockpit_get_view();
    if (view == 0) {
        render_desktop_single_icon(); wm_render_desktop_layer(); pm_render_all_panels(); extern void ctx_global_menu_render_overlay(void); ctx_global_menu_render_overlay(); spotlight_render_overlay();
    } else {
        render_cockpit_control_panel(); extern void ui_bridge_render_overlays(void); ui_bridge_render_overlays(); extern void ctx_global_menu_render_overlay(void); ctx_global_menu_render_overlay(); spotlight_render_overlay();
        /* view == 6 rendered full-stage by render_dual_persona_shell_panel() */
    }
    cursor_draw();
    present_backbuffer();
}

static bool handle_mouse_click(int32_t mx, int32_t my, bool lbtn) {
    bool dirty = false;
    bool rbtn = g_cur_rbtn;
    if (rbtn && !g_prev_rbtn) { extern bool handle_cockpit_right_click(int32_t mx, int32_t my); dirty = handle_cockpit_right_click(mx, my); }
    g_prev_rbtn = rbtn;
    if (spotlight_is_open()) { dirty = spotlight_handle_mouse(mx, my, lbtn); g_prev_lbtn = lbtn; return dirty; } if (lbtn && !g_prev_lbtn) { extern bool ctx_global_menu_handle_click(uint32_t mx, uint32_t my); if (ctx_global_menu_handle_click((mx > 0) ? (uint32_t)mx : 0U, (my > 0) ? (uint32_t)my : 0U)) dirty = true; else dirty = handle_cockpit_click(mx, my); } if (dirty) { g_cursor_busy_frames = 16; g_cursor_spin_tick = 0; }
    g_prev_lbtn = lbtn;
    return dirty;
}

void run_interactive_desktop_event_loop(void) {
    init_ps2_mouse(); g_term_count = 0; g_cmd_len = 0;
    term_push_line("SecureCurtainOS 0.8.0 Dual-Persona Cockpit Ready (510 Commands).", 0xFFE2E8F0);
    term_push_line("[Linux POSIX] AMD64 Syscall Matrix & /proc /sys Active", 0xFF7DD3FC);
    term_push_line("[Win32 / NT ] Impostor DLL Shelf & PE32+ Loader Ready", 0xFFD8B4FE);
    redraw_full_desktop();

    uint8_t mouse_pkt[3]; int mouse_cycle = 0;
    while (1) {
        ps2_poll_hardware_fifo();
        static uint32_t live_spin = 0;
        if ((cockpit_get_view() == 13 || power_studio_is_previewing()) && (++live_spin >= 3500U)) { live_spin = 0; redraw_full_desktop(); }
        if (g_ps2_head == g_ps2_tail) {
            if (g_cursor_busy_frames > 0) {
                static uint64_t last_tsc = 0;
                uint32_t lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
                uint64_t now = ((uint64_t)hi << 32) | lo;
                if (now - last_tsc >= 180000000ULL) {
                    last_tsc = now;
                    cursor_erase();
                    g_cursor_busy_frames--;
                    g_cursor_spin_tick++;
                    cursor_draw();
                }
            }
            __asm__ volatile ("pause" ::: "memory");
            continue;
        }
        int32_t acc_dx = 0, acc_dy = 0; bool mouse_updated = false, latest_lbtn = g_prev_lbtn, latest_rbtn = g_prev_rbtn;
        while (g_ps2_head != g_ps2_tail) {
            uint8_t status = g_ps2_status_ring[g_ps2_tail], data = g_ps2_ring[g_ps2_tail];
            g_ps2_tail = (uint8_t)(g_ps2_tail + 1); ps2_poll_hardware_fifo();
            if (status & 0x20) {
                if (mouse_cycle == 0 && !(data & 0x08)) continue;
                mouse_pkt[mouse_cycle++] = data;
                if (mouse_cycle == 3) {
                    mouse_cycle = 0;
                    if (!(mouse_pkt[0] & 0xC0)) { acc_dx += (int32_t)(int8_t)mouse_pkt[1]; acc_dy += (int32_t)(int8_t)mouse_pkt[2]; }
                    latest_lbtn = (mouse_pkt[0] & 0x01) != 0; latest_rbtn = (mouse_pkt[0] & 0x02) != 0; g_cur_rbtn = latest_rbtn; mouse_updated = true;
                    if (latest_lbtn != g_prev_lbtn || latest_rbtn != g_prev_rbtn) break;
                }
            } else {
                extern bool cockpit_handle_subpanel_key(uint8_t sc, char ch);
                uint8_t sc = data;
                if (sc == 0x1D) { g_ctrl_held = true; continue; } if (sc == 0x9D) { g_ctrl_held = false; continue; } if (sc == 0x38) { g_alt_held = true; continue; } if (sc == 0xB8) { g_alt_held = false; if (wm_handle_key(sc, 0, false)) redraw_full_desktop(); continue; } if (sc == 0x2A || sc == 0x36) { g_shift_held = true; continue; }
                if (sc == 0xAA || sc == 0xB6) { g_shift_held = false; continue; }
                if (sc & 0x80) continue;
                char ch = g_shift_held ? scancode_shift_map[sc] : scancode_map[sc];
                if (1) {
                    if (power_studio_is_previewing()) { power_studio_stop_preview(); redraw_full_desktop(); continue; } if (g_ctrl_held && sc == 0x39) { spotlight_toggle(); redraw_full_desktop(); continue; } if (spotlight_is_open() && spotlight_handle_key(sc, ch)) { redraw_full_desktop(); continue; } if (cockpit_get_view() == 0 && wm_handle_key(sc, ch, g_alt_held)) { redraw_full_desktop(); continue; } if (cockpit_get_view() >= 2 && cockpit_handle_subpanel_key(sc, ch)) { redraw_full_desktop(); }
                    continue;
                }
                if (ch == '\t') { g_cmd_buf[g_cmd_len] = '\0'; const char* ac = NULL; dp_shell_get_live_hint(g_cmd_buf, &ac); if (ac) { kstrcpy(g_cmd_buf, ac); g_cmd_len = (int)kstrlen(g_cmd_buf); cursor_erase(); term_redraw_at(500, 240); cursor_draw(); present_backbuffer(); } }
                else if (ch == '\b') { if (g_cmd_len > 0) { g_cmd_len--; cursor_erase(); term_redraw_at(500, 240); cursor_draw(); present_backbuffer(); } }
                else if (ch == '\n') { cursor_erase(); term_exec_command(); term_redraw_at(500, 240); cursor_draw(); present_backbuffer(); }
                else if (ch >= 32 && ch <= 126 && g_cmd_len < 42) { g_cmd_buf[g_cmd_len++] = ch; cursor_erase(); term_redraw_at(500, 240); cursor_draw(); present_backbuffer(); }
            }
        }
        if (mouse_updated) {
            cursor_erase();
            extern uint32_t g_ptr_speed_mult;
            extern bool g_ptr_accel_curve;
            int32_t sens = (int32_t)g_ptr_speed_mult + ((g_ptr_accel_curve && (acc_dx > 6 || acc_dx < -6 || acc_dy > 6 || acc_dy < -6)) ? 1 : 0); g_mouse_x += acc_dx * sens; g_mouse_y -= acc_dy * sens;
            if (g_mouse_x < 0) g_mouse_x = 0; if (g_mouse_y < 0) g_mouse_y = 0;
            if (g_mouse_x > 1900) g_mouse_x = 1900; if (g_mouse_y > 1060) g_mouse_y = 1060;
            extern int cockpit_get_view(void);
    if (cockpit_get_view() == 0) { extern void cockpit_dropzone_mouse_move(int32_t mx, int32_t my, bool lbtn); cockpit_dropzone_mouse_move(g_mouse_x, g_mouse_y, latest_lbtn); if (pm_handle_mouse(g_mouse_x, g_mouse_y, latest_lbtn) || wm_handle_mouse(g_mouse_x, g_mouse_y, latest_lbtn)) { g_prev_lbtn = latest_lbtn; redraw_full_desktop(); continue; } if (latest_lbtn) redraw_full_desktop(); }
            extern bool ui_bridge_update_hover(int32_t mx, int32_t my); if (cockpit_get_view() >= 1 && ui_bridge_update_hover(g_mouse_x, g_mouse_y)) redraw_full_desktop(); if (power_studio_is_previewing() && latest_lbtn) { power_studio_stop_preview(); redraw_full_desktop(); } else if (handle_mouse_click(g_mouse_x, g_mouse_y, latest_lbtn)) redraw_full_desktop();
            else cursor_draw();
        }
    }
}
