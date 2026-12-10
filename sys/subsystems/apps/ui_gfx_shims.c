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

void run_interactive_desktop_event_loop(void) {
    g_term_count = 0;
    g_cmd_len = 0;
    term_push_line("SecureCurtainOS 0.3.0 Dual-Persona Cockpit Ready.", 0xFFE2E8F0);
    term_push_line("[Linux POSIX] AMD64 Syscall Matrix & /proc /sys Active", 0xFF7DD3FC);
    term_push_line("[Win32 / NT ] Impostor DLL Shelf & PE32+ Loader Ready", 0xFFD8B4FE);
    term_redraw();

    while (1) {
        uint8_t status = kbd_inb(0x64);
        if ((status & 0x01) && !(status & 0x20)) {
            uint8_t sc = kbd_inb(0x60);
            if (sc == 0x2A || sc == 0x36) { g_shift_held = true; continue; }
            if (sc == 0xAA || sc == 0xB6) { g_shift_held = false; continue; }
            if (sc & 0x80) continue;

            char ch = g_shift_held ? scancode_shift_map[sc] : scancode_map[sc];
            if (ch == '\t') {
                g_cmd_buf[g_cmd_len] = '\0';
                const char* auto_cmd = NULL;
                dp_shell_get_live_hint(g_cmd_buf, &auto_cmd);
                if (auto_cmd) {
                    kstrcpy(g_cmd_buf, auto_cmd);
                    g_cmd_len = (int)kstrlen(g_cmd_buf);
                    term_redraw();
                }
            } else if (ch == '\b') {
                if (g_cmd_len > 0) { g_cmd_len--; term_redraw(); }
            } else if (ch == '\n') {
                term_exec_command();
            } else if (ch >= 32 && ch <= 126 && g_cmd_len < 42) {
                g_cmd_buf[g_cmd_len++] = ch;
                term_redraw();
            }
        }
        __asm__ volatile ("pause" ::: "memory");
    }
}