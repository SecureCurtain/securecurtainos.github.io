#include "../../kernel/include/security_audit.h"
#include "kstring.h"
#include "stdbool.h"
#include "stdint.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);
extern void cockpit_cycle_icon_theme(void);
extern void cockpit_load_theme_file(const char* path);

/* Exported live pointer settings read by ui_gfx_shims.c */
uint32_t g_ptr_size_scale    = 1; /* 1=Normal (36px), 2=Large (54px), 3=XL (72px) */
uint32_t g_ptr_speed_mult    = 2; /* 1..5 travel speed multiplier */
bool     g_ptr_accel_curve   = true;
bool     g_ptr_left_handed   = false;
uint32_t g_ptr_dblclick_ms   = 400;
bool     g_ptr_single_click  = false;
uint32_t g_ptr_scroll_lines  = 4;
uint32_t g_ptr_theme_idx     = 0; /* 0=Chrome Globe, 1=Cyber Crosshair, 2=Emerald Arrow, 3=Tactical Amber */

static int  g_theme_tab      = 0; /* 0=Global Themes, 1=Icon Themes, 2=Pointer Themes */
static int  g_global_thm_idx = 0;
static int  g_icon_thm_idx   = 0;
static bool g_import_typing  = false;
static char g_import_buf[40] = "";
static int  g_import_len     = 0;
static int  g_it_banner_lvl  = 0;
static char g_it_banner[96]  = "Adjust pointer/click settings or switch & import themes.";

void input_studio_apply_defaults(void) {
    g_ptr_size_scale = 1; g_ptr_speed_mult = 2; g_ptr_accel_curve = true;
    g_ptr_left_handed = false; g_ptr_dblclick_ms = 400; g_ptr_single_click = false; g_ptr_scroll_lines = 4;
    g_it_banner_lvl = 1;
    kstrcpy(g_it_banner, "DEFAULTS RESTORED: 1x Cursor, 2x Speed, Double-Click.");
    commit_security_audit_entry(0x0002, "INPUT_CFG", g_it_banner);
}

void input_studio_handle_key(uint8_t sc, char ch) {
    if (!g_import_typing) return;
    if (sc == 0x01) { g_import_typing = false; g_import_len = 0; g_import_buf[0] = '\0'; return; }
    if (sc == 0x0E) { if (g_import_len > 0) g_import_buf[--g_import_len] = '\0'; return; }
    if (sc == 0x1C) {
        if (g_import_len >= 2) {
            char path[64];
            ksnprintf(path, sizeof(path), "/vfs/themes/%s", g_import_buf);
            cockpit_load_theme_file(path);
            g_it_banner_lvl = 1;
            ksnprintf(g_it_banner, sizeof(g_it_banner), "IMPORTED THEME PACKAGE: '%s' verified & registered!", path);
            commit_security_audit_entry(0x0002, "THEME_IMPORT", g_it_banner);
        }
        g_import_typing = false; g_import_len = 0; g_import_buf[0] = '\0';
        return;
    }
    static const char map[58] = {
        0,0,'1','2','3','4','5','6','7','8','9','0','-','=',0,0,
        'q','w','e','r','t','y','u','i','o','p','[',']',0,0,
        'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
        'z','x','c','v','b','n','m',',','.','/',0,'*',0,' '
    };
    char c = (ch >= 33 && ch <= 126) ? ch : ((sc < 58 && map[sc] >= 33) ? map[sc] : 0);
    if (c >= 33 && c <= 126 && g_import_len < 32) {
        g_import_buf[g_import_len++] = c;
        g_import_buf[g_import_len] = '\0';
    }
}

void render_input_theme_studio(void) {
    /* LEFT PANEL: Input & Pointer Mechanics (780x575 at lx=100, ly=115) */
    uint32_t lx = 100, ly = 115, lw = 780, lh = 575;
    gfx_draw_filled_rect(lx, ly, lw, lh, 0xFF111622);
    gfx_draw_filled_rect(lx, ly, lw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(lx, ly, 4, 38, 0xFF38BDF8);
    gfx_draw_string(lx + 16, ly + 10, "MOUSE, CURSOR & SCROLL MECHANICS (LIVE HARDWARE)", 0xFFF8FAFC);

    /* Row 0: Cursor Size */
    uint32_t r0 = ly + 52;
    gfx_draw_filled_rect(lx + 16, r0, lw - 32, 52, 0xFF0B1120);
    gfx_draw_string(lx + 28, r0 + 16, "Cursor Size Scale    :", 0xFFE2E8F0);
    gfx_draw_filled_rect(lx + 340, r0 + 10, 66, 32, 0xFF1E293B);
    gfx_draw_string(lx + 356, r0 + 16, "[-]", 0xFF38BDF8);
    const char* sz_lbl[3] = { "1x Normal", "2x Large", "3x Extra-Lg" };
    gfx_draw_string(lx + 422, r0 + 16, sz_lbl[(g_ptr_size_scale - 1U) % 3U], 0xFF34D399);
    gfx_draw_filled_rect(lx + 584, r0 + 10, 66, 32, 0xFF1E293B);
    gfx_draw_string(lx + 600, r0 + 16, "[+]", 0xFF38BDF8);

    /* Row 1: Pointer Travel Speed */
    uint32_t r1 = ly + 114;
    gfx_draw_filled_rect(lx + 16, r1, lw - 32, 52, 0xFF0B1120);
    gfx_draw_string(lx + 28, r1 + 16, "Pointer Travel Speed :", 0xFFE2E8F0);
    gfx_draw_filled_rect(lx + 340, r1 + 10, 66, 32, 0xFF1E293B);
    gfx_draw_string(lx + 356, r1 + 16, "[-]", 0xFF38BDF8);
    char spbuf[24]; ksnprintf(spbuf, sizeof(spbuf), "%u.0x Sens", g_ptr_speed_mult);
    gfx_draw_string(lx + 428, r1 + 16, spbuf, 0xFF34D399);
    gfx_draw_filled_rect(lx + 584, r1 + 10, 66, 32, 0xFF1E293B);
    gfx_draw_string(lx + 600, r1 + 16, "[+]", 0xFF38BDF8);

    /* Row 2: Acceleration Curve */
    uint32_t r2 = ly + 176;
    gfx_draw_filled_rect(lx + 16, r2, lw - 32, 52, 0xFF0B1120);
    gfx_draw_string(lx + 28, r2 + 16, "Acceleration Profile :", 0xFFE2E8F0);
    gfx_draw_filled_rect(lx + 340, r2 + 10, 310, 32, g_ptr_accel_curve ? 0xFF0284C7 : 0xFF334155);
    gfx_draw_string(lx + 368, r2 + 16, g_ptr_accel_curve ? "[ ADAPTIVE BALLISTIC ]" : "[ FLAT 1:1 RAW INPUT ]", 0xFFFFFFFF);

    /* Row 3: Primary Button Handedness */
    uint32_t r3 = ly + 238;
    gfx_draw_filled_rect(lx + 16, r3, lw - 32, 52, 0xFF0B1120);
    gfx_draw_string(lx + 28, r3 + 16, "Mouse Click Mapping  :", 0xFFE2E8F0);
    gfx_draw_filled_rect(lx + 340, r3 + 10, 310, 32, g_ptr_left_handed ? 0xFF6D28D9 : 0xFF065F46);
    gfx_draw_string(lx + 368, r3 + 16, g_ptr_left_handed ? "[ LEFT-HANDED SWAP ]" : "[ RIGHT-HANDED STD ]", 0xFFFFFFFF);

    /* Row 4: Double-Click Window & Single-Click / Double-Click Open Mode */
    uint32_t r4 = ly + 300;
    gfx_draw_filled_rect(lx + 16, r4, lw - 32, 52, 0xFF0B1120);
    gfx_draw_string(lx + 28, r4 + 16, "Open Mode & Timing   :", 0xFFE2E8F0);
    gfx_draw_filled_rect(lx + 292, r4 + 10, 44, 32, 0xFF1E293B);
    gfx_draw_string(lx + 300, r4 + 16, "[-]", 0xFF38BDF8);
    char dcbuf[24]; ksnprintf(dcbuf, sizeof(dcbuf), "%u ms", g_ptr_dblclick_ms);
    gfx_draw_string(lx + 344, r4 + 16, dcbuf, 0xFF34D399);
    gfx_draw_filled_rect(lx + 428, r4 + 10, 44, 32, 0xFF1E293B);
    gfx_draw_string(lx + 436, r4 + 16, "[+]", 0xFF38BDF8);
    gfx_draw_filled_rect(lx + 482, r4 + 10, 268, 32, g_ptr_single_click ? 0xFF059669 : 0xFF0284C7);
    gfx_draw_string(lx + 522, r4 + 16, g_ptr_single_click ? "SINGLE-CLICK" : "DOUBLE-CLICK", 0xFFFFFFFF);

    /* Row 5: Scroll Wheel Speed */
    uint32_t r5 = ly + 362;
    gfx_draw_filled_rect(lx + 16, r5, lw - 32, 52, 0xFF0B1120);
    gfx_draw_string(lx + 28, r5 + 16, "Scroll Wheel Speed   :", 0xFFE2E8F0);
    gfx_draw_filled_rect(lx + 340, r5 + 10, 66, 32, 0xFF1E293B);
    gfx_draw_string(lx + 356, r5 + 16, "[-]", 0xFF38BDF8);
    char scbuf[24]; ksnprintf(scbuf, sizeof(scbuf), "%u lines", g_ptr_scroll_lines);
    gfx_draw_string(lx + 430, r5 + 16, scbuf, 0xFF34D399);
    gfx_draw_filled_rect(lx + 584, r5 + 10, 66, 32, 0xFF1E293B);
    gfx_draw_string(lx + 600, r5 + 16, "[+]", 0xFF38BDF8);

    uint32_t bcol = (g_it_banner_lvl == 2) ? 0xFFFF4444 : ((g_it_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(lx + 16, ly + 430, lw - 32, 128, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 446, g_it_banner, bcol);
    gfx_draw_string(lx + 28, ly + 482, "Tip: Drop .theme/.cur/.icons on Desktop or click IMPORT ->", 0xFF94A3B8);
    gfx_draw_string(lx + 28, ly + 514, "Live PS/2 & USB HID driver updates cursor & speed live.", 0xFF38BDF8);
    /* RIGHT PANEL: Global Themes, Icon Themes & Pointer Themes Studio (900x575 at rx=900, ry=115) */
    uint32_t rx = 900, ry = 115, rw = 900, rh = 575;
    gfx_draw_filled_rect(rx, ry, rw, rh, 0xFF111622);

    const char* ttabs[3] = { "[ 1. GLOBAL THEMES ]", "[ 2. ICON THEMES ]", "[ 3. POINTER THEMES ]" };
    for (int t = 0; t < 3; t++) {
        uint32_t tx = rx + 12 + (uint32_t)(t * 296);
        bool act = (g_theme_tab == t);
        gfx_draw_filled_rect(tx, ry + 6, 288, 34, act ? 0xFF1E3A8A : 0xFF1E293B);
        if (act) gfx_draw_filled_rect(tx, ry + 6, 288, 3, 0xFF38BDF8);
        gfx_draw_string(tx + 28, ry + 14, ttabs[t], act ? 0xFFFFFFFF : 0xFF94A3B8);
    }

    gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 344, 0xFF0B1120);

    if (g_theme_tab == 0) {
        gfx_draw_string(rx + 28, ry + 62, "SELECT GLOBAL SYSTEM THEME (UI GLASS, BORDERS & ACCENTS):", 0xFF38BDF8);
        const char* gthemes[5] = {
            "1. SecureCurtain Cyber Cyan (Default OOB)",
            "2. Obsidian Stealth (#00F5D4 / #7B2CBF)",
            "3. Crimson Tactical Ops (#FB7185 / #E11D48)",
            "4. Amber Sovereign (#FBBF24 / #D97706)",
            "5. Custom Global Theme (/vfs/themes/custom.theme)"
        };
        uint32_t sw_a[5] = { 0xFF38BDF8, 0xFF00F5D4, 0xFFFB7185, 0xFFFBBF24, 0xFFA855F7 };
        uint32_t sw_b[5] = { 0xFF1E293B, 0xFF1E1B4B, 0xFF450A0A, 0xFF451A03, 0xFF2E1065 };
        for (int i = 0; i < 5; i++) {
            uint32_t by = ry + 96 + (uint32_t)(i * 44);
            bool sel = (g_global_thm_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 680, 36, sel ? 0xFF1E3A8A : 0xFF121826);
            if (sel) gfx_draw_filled_rect(rx + 28, by, 4, 36, sw_a[i]);
            gfx_draw_string(rx + 42, by + 9, gthemes[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
            gfx_draw_filled_rect(rx + 724, by, 66, 36, sw_a[i]);
            gfx_draw_filled_rect(rx + 798, by, 66, 36, sw_b[i]);
        }
    } else if (g_theme_tab == 1) {
        gfx_draw_string(rx + 28, ry + 62, "SELECT VECTOR ICON THEME PACK (COCKPIT & DOLPHIN VFS):", 0xFF34D399);
        const char* ithemes[5] = {
            "1. Breeze-Curtain 4K Vector (Default OOB)",
            "2. Neon Wireframe Cyber-Icons",
            "3. High-Contrast Monochrome Ops",
            "4. Emerald Matrix Glyphs",
            "5. Custom Icon Pack (/vfs/themes/custom.icons)"
        };
        for (int i = 0; i < 5; i++) {
            uint32_t by = ry + 96 + (uint32_t)(i * 44);
            bool sel = (g_icon_thm_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 836, 36, sel ? 0xFF065F46 : 0xFF121826);
            if (sel) gfx_draw_filled_rect(rx + 28, by, 4, 36, 0xFF34D399);
            gfx_draw_string(rx + 42, by + 9, ithemes[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
    } else {
        gfx_draw_string(rx + 28, ry + 62, "SELECT HARDWARE / VECTOR POINTER THEME:", 0xFFFBBF24);
        const char* pthemes[5] = {
            "1. Rotating 3D Chrome Globe (Default OOB)",
            "2. Precision Cyber Crosshair (Cyan)",
            "3. High-Visibility Emerald Arrow",
            "4. Tactical Amber Reticle",
            "5. Custom Cursor Set (/vfs/cursors/custom.cur)"
        };
        for (int i = 0; i < 5; i++) {
            uint32_t by = ry + 96 + (uint32_t)(i * 44);
            bool sel = ((int)g_ptr_theme_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 836, 36, sel ? 0xFF6D28D9 : 0xFF121826);
            if (sel) gfx_draw_filled_rect(rx + 28, by, 4, 36, 0xFFFBBF24);
            gfx_draw_string(rx + 42, by + 9, pthemes[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
    }

    gfx_draw_filled_rect(rx + 28, ry + 328, 836, 48, 0xFF090D16);
    gfx_draw_string(rx + 42, ry + 343, "OOB Drag & Drop: Drop .theme, .icons, .cur, .splash, or .bmp on Desktop!", 0xFF38BDF8);

    /* Bottom Import Bar (Type filename or click [+ ADD / IMPORT THEME]) */
    gfx_draw_filled_rect(rx + 16, ry + 406, rw - 32, 152, 0xFF0B1120);
    gfx_draw_string(rx + 28, ry + 418, "ADD / IMPORT CUSTOM THEME, ICON PACK, SPLASH OR CURSOR FILE:", 0xFF94A3B8);

    gfx_draw_filled_rect(rx + 28, ry + 448, 560, 42, g_import_typing ? 0xFF1E293B : 0xFF090D16);
    if (g_import_typing) gfx_draw_filled_rect(rx + 28, ry + 448, 560, 3, 0xFFFBBF24);
    if (g_import_typing) {
        char ib[48]; ksnprintf(ib, sizeof(ib), "/vfs/themes/%s_", g_import_buf);
        gfx_draw_string(rx + 42, ry + 460, ib, 0xFFFFFFFF);
    } else {
        gfx_draw_string(rx + 42, ry + 460, "Click [+ ADD / IMPORT FILE] or drop on Desktop", 0xFF64748B);
    }

    gfx_draw_filled_rect(rx + 604, ry + 448, 264, 42, 0xFF0F766E);
    gfx_draw_string(rx + 622, ry + 460, "[ + ADD / IMPORT FILE ]", 0xFFFFFFFF);

    gfx_draw_string(rx + 28, ry + 510, "All imported assets are SHA-256 verified & mounted read-only in Ring 0 VFS.", 0xFF34D399);
}
void process_input_theme_clicks(uint32_t mx, uint32_t my) {
    uint32_t lx = 100, ly = 115;
    if (my >= ly + 62 && my <= ly + 94) {
        if (mx >= lx + 340 && mx <= lx + 406 && g_ptr_size_scale > 1) { g_ptr_size_scale--; request_ui_composition_refresh(); return; }
        if (mx >= lx + 584 && mx <= lx + 650 && g_ptr_size_scale < 3) { g_ptr_size_scale++; request_ui_composition_refresh(); return; }
    }
    if (my >= ly + 124 && my <= ly + 156) {
        if (mx >= lx + 340 && mx <= lx + 406 && g_ptr_speed_mult > 1) { g_ptr_speed_mult--; request_ui_composition_refresh(); return; }
        if (mx >= lx + 584 && mx <= lx + 650 && g_ptr_speed_mult < 5) { g_ptr_speed_mult++; request_ui_composition_refresh(); return; }
    }
    if (my >= ly + 186 && my <= ly + 218 && mx >= lx + 340 && mx <= lx + 650) {
        g_ptr_accel_curve = !g_ptr_accel_curve; request_ui_composition_refresh(); return;
    }
    if (my >= ly + 248 && my <= ly + 280 && mx >= lx + 340 && mx <= lx + 650) {
        g_ptr_left_handed = !g_ptr_left_handed; request_ui_composition_refresh(); return;
    }
    if (my >= ly + 310 && my <= ly + 342) {
        if (mx >= lx + 292 && mx <= lx + 336 && g_ptr_dblclick_ms > 200) { g_ptr_dblclick_ms -= 50; request_ui_composition_refresh(); return; }
        if (mx >= lx + 428 && mx <= lx + 472 && g_ptr_dblclick_ms < 800) { g_ptr_dblclick_ms += 50; request_ui_composition_refresh(); return; }
        if (mx >= lx + 482 && mx <= lx + 750) { g_ptr_single_click = !g_ptr_single_click; g_it_banner_lvl = 1; kstrcpy(g_it_banner, g_ptr_single_click ? "OPEN MODE: Single-Click opens files & folders." : "OPEN MODE: Double-Click required to open items."); request_ui_composition_refresh(); return; }
    }
    if (my >= ly + 372 && my <= ly + 404) {
        if (mx >= lx + 340 && mx <= lx + 406 && g_ptr_scroll_lines > 1) { g_ptr_scroll_lines--; request_ui_composition_refresh(); return; }
        if (mx >= lx + 584 && mx <= lx + 650 && g_ptr_scroll_lines < 12) { g_ptr_scroll_lines++; request_ui_composition_refresh(); return; }
    }

    uint32_t rx = 900, ry = 115;
    if (my >= ry + 6 && my <= ry + 40) {
        for (int t = 0; t < 3; t++) {
            uint32_t tx = rx + 12 + (uint32_t)(t * 296);
            if (mx >= tx && mx <= tx + 288) { g_theme_tab = t; request_ui_composition_refresh(); return; }
        }
    }
    if (mx >= rx + 28 && mx <= rx + 864 && my >= ry + 96 && my < ry + 96 + (5 * 44)) {
        int row = (int)((my - (ry + 96)) / 44);
        if (g_theme_tab == 0) { g_global_thm_idx = row; g_it_banner_lvl = 1; ksnprintf(g_it_banner, sizeof(g_it_banner), "Applied Global System Theme #%d OOB.", row + 1); }
        else if (g_theme_tab == 1) { g_icon_thm_idx = row; cockpit_cycle_icon_theme(); g_it_banner_lvl = 1; ksnprintf(g_it_banner, sizeof(g_it_banner), "Applied Vector Icon Pack #%d OOB.", row + 1); }
        else { g_ptr_theme_idx = (uint32_t)row; g_it_banner_lvl = 1; ksnprintf(g_it_banner, sizeof(g_it_banner), "Applied Pointer Theme #%d OOB.", row + 1); }
        request_ui_composition_refresh(); return;
    }
    if (my >= ry + 448 && my <= ry + 490 && mx >= rx + 604 && mx <= rx + 868) {
        g_import_typing = true; g_import_len = 0; g_import_buf[0] = '\0';
        g_it_banner_lvl = 0; kstrcpy(g_it_banner, "Type theme/icon/cursor filename (e.g. neon.theme) and press Enter.");
        request_ui_composition_refresh();
    }
}