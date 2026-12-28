#include "spotlight_palette.h"
#include "panel_manager.h"
extern void ui_blit_candy_icon_at(uint32_t x, uint32_t y, uint32_t dim, int slot);
#include "window_manager.h"
#include "kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void cockpit_set_view(int v);
extern void draw_themed_emblem_4k(uint32_t x, uint32_t y, uint32_t sz, int theme_id, uint32_t c1, uint32_t c2);

static PanelLayoutConfig g_pcfg = { 50, 56, 210, 26, false, false, false, false, false, false };
static bool g_pm_inited = false, g_pm_prev_lbtn = false;
static bool g_start_menu_open = false, g_cal_popup_open = false, g_panel_cfg_open = false;
static int  g_start_cat = 0;

static bool g_top_revealed = false, g_bot_revealed = false, g_right_revealed = false;
static bool g_pctx_open = false;
static int  g_pctx_which = 0; /* 0=Top, 1=Bottom, 2=Right */
static int32_t g_pctx_x = 0, g_pctx_y = 0;

typedef struct { char title[28]; char body[34]; uint32_t accent; } PanelNotif;
static PanelNotif g_notifs[5];
static int g_notif_cnt = 0;

const PanelLayoutConfig* pm_get_config(void) { return &g_pcfg; }

void pm_push_notification(const char* title, const char* body, uint32_t accent) {
    if (g_notif_cnt >= 5) { for (int i = 0; i < 4; i++) g_notifs[i] = g_notifs[i + 1]; g_notif_cnt = 4; }
    kstrncpy(g_notifs[g_notif_cnt].title, title, 27); g_notifs[g_notif_cnt].title[27] = 0;
    kstrncpy(g_notifs[g_notif_cnt].body,  body,  33); g_notifs[g_notif_cnt].body[33]  = 0;
    g_notifs[g_notif_cnt].accent = accent; g_notif_cnt++;
}

void init_panel_manager(void) {
    if (g_pm_inited) return;
    g_pm_inited = true;
    pm_push_notification("Ring 0 Isolation", "176 Modules Verified", 0xFF10B981);
    pm_push_notification("Zero-Telemetry",   "0 Outbound Packets",   0xFF38BDF8);
    pm_push_notification("VFS Sandbox",      "AES-256 Overlay Ready",0xFFFBBF24);
}

static void pm_draw_top_panel(void) {
    if (g_pcfg.top_autohide && !g_top_revealed && !g_start_menu_open && !g_cal_popup_open) {
        gfx_draw_filled_rect(320, 0, 1280, 6, 0xAA38BDF8); return;
    }
    uint32_t m = g_pcfg.floating ? 10U : 0U, h = (uint32_t)g_pcfg.top_h;
    uint32_t w = g_pcfg.autosize ? 1480U : (1920U - m * 2U);
    uint32_t x = g_pcfg.autosize ? ((1920U - w) / 2U) : m, y = m;
    gfx_draw_filled_rect(x, y, w, h, 0xE60B1322);
    gfx_draw_filled_rect(x, y, w, h / 2U, 0x22BAE6FD);
    gfx_draw_filled_rect(x, y + h - 1U, w, 1U, 0x8838BDF8);

    uint32_t isz = (uint32_t)g_pcfg.icon_sz, by = y + (h - isz) / 2U;
    
    draw_themed_emblem_4k(x + 12U, (by > 4U) ? (by - 4U) : 2U, 36U, 0, 0xFF22D3EE, 0xFF2563EB);

    int cur_ws = wm_get_current_workspace();
    uint32_t wx0 = x + 64U;
    for (int ws = 0; ws < 4; ws++) {
        uint32_t wx = wx0 + (uint32_t)(ws * 72U);
        gfx_draw_filled_rect(wx, by, 64U, isz, (ws == cur_ws) ? 0xCC0284C7 : 0x881E293B);
        char wl[10]; ksnprintf(wl, sizeof(wl), "WS %d", ws + 1);
        gfx_draw_string(wx + 12U, by + (isz / 2U) - 8U, wl, (ws == cur_ws) ? 0xFFFFFFFF : 0xFF94A3B8);
    }
    /* Compact Icon + Single-Word Top Action Triggers (No Wide Rectangles) */
    
    ui_blit_candy_icon_at(wx0 + 300U, by - 4U, isz, 19);
    gfx_draw_string(wx0 + 338U, by + (isz / 2U) - 8U, "New", 0xFFFFFFFF);

    
    ui_blit_candy_icon_at(wx0 + 392U, by - 4U, isz, 35);
    gfx_draw_string(wx0 + 430U, by + (isz / 2U) - 8U, "Tile", 0xFF7DD3FC);

    
    ui_blit_candy_icon_at(wx0 + 488U, by - 4U, isz, 5);
    gfx_draw_string(wx0 + 526U, by + (isz / 2U) - 8U, "Search", 0xFFFFFFFF);

    uint32_t cx = x + w - 330U;
    gfx_draw_filled_rect(cx, by, 318U, isz, g_cal_popup_open ? 0xFF0284C7 : 0x771E293B);
    gfx_draw_string(cx + 14U, by + (isz / 2U) - 8U, g_pcfg.clock_24h ? "Mon Dec 28, 2026 | 10:10" : "Mon Dec 28, 2026 | 10:10 AM", 0xFFF8FAFC);
}

static void pm_draw_bottom_panel(void) {
    uint32_t base_bottom = 1020U; /* Visible inside QEMU framebuffer viewport */
    if (g_pcfg.bot_autohide && !g_bot_revealed) {
        gfx_draw_filled_rect(260, base_bottom - 6U, 1200, 6, 0xAA38BDF8); return;
    }
    uint32_t m = g_pcfg.floating ? 8U : 0U, h = (uint32_t)g_pcfg.bot_h;
    uint32_t full_w = 1920U - m * 2U;
    uint32_t w = g_pcfg.autosize ? 1280U : full_w;
    uint32_t x = g_pcfg.autosize ? ((1920U - w) / 2U) : m;
    uint32_t y = base_bottom - h - m;
    uint32_t isz = (uint32_t)g_pcfg.icon_sz, iy = y + (h - isz) / 2U;

    gfx_draw_filled_rect(x, y, w, h, 0xEA0B1322);
    gfx_draw_filled_rect(x, y, w, 2U, 0xAA38BDF8);
    gfx_draw_filled_rect(x, y + 2U, w, h / 2U, 0x22BAE6FD);

    /* LEFT: Pinned Apps */
    static const uint32_t k_pin_cols[6] = { 0xFF10B981, 0xFF38BDF8, 0xFFFBBF24, 0xFFFB7185, 0xFFC084FC, 0xFF0EA5E9 };
    static const char* k_pin_tag[6] = { ">_", "TM", "FM", "AU", "NT", "21" };
    uint32_t px = x + 14U;
    static const int k_pin_slots[6] = { 7, 26, 32, 6, 11, 31 };
    (void)k_pin_tag;
    for (int p = 0; p < 6; p++) {
        
        gfx_draw_filled_rect(px, iy + isz - 2U, isz + 16U, 2U, k_pin_cols[p]);
        ui_blit_candy_icon_at(px + 4U, iy - 4U, isz, k_pin_slots[p]);
        px += isz + 24U;
    }
    gfx_draw_filled_rect(px + 4U, y + 8U, 2U, h - 16U, 0x8838BDF8);

    /* RIGHT: Launched / Running Windows */
    int cnt = wm_get_window_count(), cur_ws = wm_get_current_workspace();
    uint32_t rx_end = x + w - 16U, slot_w = 196U;
    int shown = 0;
    for (int i = 0; i < 12; i++) {
        const char* t = wm_get_window_title(i);
        if (!t || wm_get_window_workspace(i) != cur_ws) continue;
        uint32_t tx = rx_end - (uint32_t)((shown + 1) * (int)(slot_w + 8U));
        if (tx < px + 18U) break;
        bool min = wm_is_window_minimized(i);
        gfx_draw_filled_rect(tx, iy, slot_w, isz, min ? 0x770F172A : 0xBB1E3A8A);
        gfx_draw_filled_rect(tx, iy + isz - 3U, slot_w, 3U, wm_get_window_accent(i));
        char short_t[20]; kstrncpy(short_t, t, 15); short_t[15] = 0;
        gfx_draw_string(tx + 10U, iy + (isz / 2U) - 8U, short_t, min ? 0xFF94A3B8 : 0xFFFFFFFF);
        shown++; if (shown >= cnt) break;
    }
}
static void pm_draw_right_panel(void) {
    uint32_t m = g_pcfg.floating ? 10U : 0U;
    uint32_t top_off = (g_pcfg.top_autohide && !g_top_revealed) ? 8U : ((uint32_t)g_pcfg.top_h + m);
    if (g_pcfg.right_autohide && !g_right_revealed && !g_panel_cfg_open) {
        gfx_draw_filled_rect(1914, top_off + 80U, 6, 760, 0xAA38BDF8); return;
    }
    uint32_t rw = (uint32_t)g_pcfg.right_w;
    uint32_t bot_off = (g_pcfg.bot_autohide && !g_bot_revealed) ? 8U : ((uint32_t)g_pcfg.bot_h + m); uint32_t full_h = 1020U - top_off - bot_off;
    uint32_t rh = g_pcfg.autosize ? 640U : full_h;
    uint32_t rx = 1920U - rw - m;
    uint32_t ry = g_pcfg.autosize ? (top_off + (full_h - rh) / 2U) : top_off;

    gfx_draw_filled_rect(rx, ry, rw, rh, 0xE60B1322);
    gfx_draw_filled_rect(rx, ry, 1U, rh, 0x8838BDF8);
    gfx_draw_string(rx + 12U, ry + 12U, "SYSTEM TRAY", 0xFF38BDF8);

    uint32_t isz = (uint32_t)g_pcfg.icon_sz;
    const char* tray_lbls[4] = { "SHD", "NET", "AUD", "PWR" };
    uint32_t tray_cols[4] = { 0xFF10B981, 0xFF38BDF8, 0xFFFBBF24, 0xFFC084FC };
    for (int t = 0; t < 4; t++) {
        uint32_t ty = ry + 38U + (uint32_t)(t * (isz + 8U));
        gfx_draw_filled_rect(rx + 10U, ty, rw - 20U, isz, 0x771E293B);
        gfx_draw_filled_rect(rx + 10U, ty, 4U, isz, tray_cols[t]);
        gfx_draw_string(rx + 22U, ty + (isz / 2U) - 8U, tray_lbls[t], 0xFFF8FAFC);
    }

    uint32_t ny0 = ry + 54U + 4U * (isz + 8U);
    gfx_draw_string(rx + 12U, ny0, "NOTIFICATIONS", 0xFFFBBF24);
    gfx_draw_filled_rect(rx + rw - 64U, ny0 - 2U, 54U, 20U, 0xFF7F1D1D);
    gfx_draw_string(rx + rw - 56U, ny0, "Clear", 0xFFFFFFFF);

    for (int n = 0; n < g_notif_cnt && n < 4; n++) {
        uint32_t ny = ny0 + 26U + (uint32_t)(n * 62U);
        if (ny + 56U > ry + rh - 48U) break;
        gfx_draw_filled_rect(rx + 10U, ny, rw - 20U, 54U, 0x88111827);
        gfx_draw_filled_rect(rx + 10U, ny, 3U, 54U, g_notifs[n].accent);
        char nt[22]; kstrncpy(nt, g_notifs[n].title, (rw > 140U) ? 18 : 10); nt[(rw > 140U) ? 18 : 10] = 0;
        gfx_draw_string(rx + 18U, ny + 6U, nt, 0xFFFFFFFF);
        if (rw >= 165U) {
            char nb[24]; kstrncpy(nb, g_notifs[n].body, 19); nb[19] = 0;
            gfx_draw_string(rx + 18U, ny + 28U, nb, 0xFF94A3B8);
        }
    }

    gfx_draw_filled_rect(rx + 10U, ry + rh - 42U, rw - 20U, 32U, g_panel_cfg_open ? 0xFF0284C7 : 0xFF0F766E);
    gfx_draw_string(rx + 18U, ry + rh - 34U, (rw >= 150U) ? "[ Panel Setup ]" : "[Cfg]", 0xFFFFFFFF);
}

void pm_render_all_panels(void) {
    init_panel_manager();
    pm_draw_top_panel();
    uint32_t ban_y = (g_pcfg.top_autohide && !g_top_revealed) ? 12U : ((uint32_t)g_pcfg.top_h + (g_pcfg.floating ? 16U : 6U));
    gfx_draw_string(24, ban_y, "SecureCurtain OS v0.8.0  |  Ring 0 Isolated Microkernel", 0xFF7DD3FC);
    pm_draw_bottom_panel();
    pm_draw_right_panel();

    uint32_t th = (uint32_t)g_pcfg.top_h + (g_pcfg.floating ? 12U : 2U);

    if (g_start_menu_open) {
        gfx_draw_filled_rect(12, th, 600, 396, 0xF50B1526); gfx_draw_filled_rect(12, th, 600, 3, 0xFF38BDF8);
        gfx_draw_string(28, th + 14, "APPLICATIONS", 0xFF38BDF8);

        /* Single Gear Icon -> Security & Setup Cockpit */
        ui_blit_candy_icon_at(454, th + 6, 32, 35);
        gfx_draw_string(494, th + 14, "Cockpit", 0xFF34D399);

        const char* cats[5] = { "System & Terminals", "Code & Editors", "Media & Viewers", "Internet & Comms", "Security & Vaults" };
        for (int c = 0; c < 5; c++) {
            uint32_t cy = th + 52U + (uint32_t)(c * 52U);
            gfx_draw_filled_rect(26, cy, 232, 42, (g_start_cat == c) ? 0xFF0284C7 : 0xFF1E293B);
            gfx_draw_string(40, cy + 12, cats[c], 0xFFFFFFFF);
        }
        gfx_draw_filled_rect(274, th + 52, 320, 318, 0xFF111827);
        const char* items[5][3] = {
            { "Dual-Persona Shell",  "Dolphin VFS Explorer", "Scratchpad Notes" },
            { "Tabbed Code Editor",  "YAML & Policy Editor", ".deb / .msi Unpacker" },
            { "PipeWire Audio Mixer","Image & SVG Viewer",   "World Timezone Map" },
            { "Encrypted Tunnel Chat","Octopi App Store",    "Local Sandbox Reader" },
            { "Malware & YARA Scan", "Audit & SIEM Viewer",  "Hardware Key Vault" }
        };
        const int item_icos[5][3] = {
            { 7, 32, 12 }, { 12, 11, 33 }, { 20, 29, 16 }, { 13, 9, 31 }, { 6, 23, 3 }
        };
        for (int i = 0; i < 3; i++) {
            uint32_t iy = th + 68U + (uint32_t)(i * 72U);
            gfx_draw_filled_rect(288, iy, 292, 56, 0xFF1E3A5F);
            ui_blit_candy_icon_at(296, iy + 10U, 32, item_icos[g_start_cat][i]);
            gfx_draw_string(338, iy + 19, items[g_start_cat][i], 0xFFF8FAFC);
        }
    }
    if (g_cal_popup_open) {
        uint32_t cx = 1920U - (uint32_t)g_pcfg.right_w - 370U;
        gfx_draw_filled_rect(cx, th, 350, 290, 0xF50B1526); gfx_draw_filled_rect(cx, th, 350, 3, 0xFF38BDF8);
        gfx_draw_string(cx + 18, th + 14, "DECEMBER 2026  |  RIVERSIDE, UT", 0xFF38BDF8);
        gfx_draw_string(cx + 18, th + 48, "Su Mo Tu We Th Fr Sa", 0xFF94A3B8);
        gfx_draw_string(cx + 18, th + 76, "       1  2  3  4  5", 0xFFCBD5E1);
        gfx_draw_string(cx + 18, th + 102," 6  7  8  9 10 11 12", 0xFFCBD5E1);
        gfx_draw_string(cx + 18, th + 128,"13 14 15 16 17 18 19", 0xFFCBD5E1);
        gfx_draw_string(cx + 18, th + 154,"20 21 22 23 24 25 [26]", 0xFF34D399);
        gfx_draw_string(cx + 18, th + 180,"27 28 29 30 31", 0xFFCBD5E1);
        gfx_draw_filled_rect(cx + 18, th + 224, 314, 42, 0xFF0284C7);
        gfx_draw_string(cx + 42, th + 236, g_pcfg.clock_24h ? "Time Format: 24-Hour (Click)" : "Time Format: 12-Hour (Click)", 0xFFFFFFFF);
    }

    /* Right-Click Panel Context Menu */
    if (g_pctx_open) {
        uint32_t px = (uint32_t)g_pctx_x, py = (uint32_t)g_pctx_y;
        if (px > 1520U) px = 1520U; if (py > 800U) py = 800U; if (py < 60U) py = 60U;
        gfx_draw_filled_rect(px, py, 380, 184, 0xF50B1526);
        gfx_draw_filled_rect(px, py, 380, 3,   0xFF10B981);
        const char* pnames[3] = { "TOP PANEL OPTIONS", "BOTTOM DOCK OPTIONS", "RIGHT TRAY OPTIONS" };
        gfx_draw_string(px + 14, py + 10, pnames[g_pctx_which], 0xFF34D399);
        const char* opts[4] = { "Configure Panel Sizes & Icons...", "Toggle Auto-Hide This Panel", "Toggle Floating vs. Anchored", "Toggle Full-Length vs. Autosize" };
        for (int o = 0; o < 4; o++) {
            uint32_t oy = py + 38U + (uint32_t)(o * 34U);
            gfx_draw_filled_rect(px + 8, oy, 364, 28, 0xFF1E293B);
            gfx_draw_string(px + 16, oy + 6, opts[o], 0xFFF8FAFC);
        }
    }

    /* 3-Panel Pixel-Height, Icon-Size & Auto-Hide Customizer Modal */
    if (g_panel_cfg_open) {
        uint32_t px = 560, py = 200;
        gfx_draw_filled_rect(px, py, 720, 520, 0xF50B1526); gfx_draw_filled_rect(px, py, 720, 3, 0xFF10B981);
        gfx_draw_string(px + 20, py + 14, "3-PANEL LAYOUT, PIXEL HEIGHT, ICON SIZE & AUTO-HIDE", 0xFF34D399);

        char b0[40], b1[40], b2[40], b3[40];
        ksnprintf(b0, sizeof(b0), "Top Panel Height  : %d px", g_pcfg.top_h);
        ksnprintf(b1, sizeof(b1), "Bottom Bar Height : %d px", g_pcfg.bot_h);
        ksnprintf(b2, sizeof(b2), "Right Tray Width  : %d px", g_pcfg.right_w);
        ksnprintf(b3, sizeof(b3), "Panel Icon Size   : %d px", g_pcfg.icon_sz);
        const char* rows[4] = { b0, b1, b2, b3 };
        for (int r = 0; r < 4; r++) {
            uint32_t ry = py + 56U + (uint32_t)(r * 52U);
            gfx_draw_string(px + 24, ry + 10, rows[r], 0xFFF8FAFC);
            gfx_draw_filled_rect(px + 460, ry, 64, 36, 0xFF1E293B); gfx_draw_string(px + 478, ry + 9, "[-]", 0xFF38BDF8);
            gfx_draw_filled_rect(px + 540, ry, 64, 36, 0xFF1E293B); gfx_draw_string(px + 558, ry + 9, "[+]", 0xFF38BDF8);
        }
        /* Green = ON / Red = OFF Pill Sliders for Auto-Hide, Floating & Fit-to-Content */
        const char* sl_lbls[5] = { "Top Panel Auto-Hide", "Bottom Bar Auto-Hide", "Right Tray Auto-Hide", "Floating Edge Mode", "Fit Length to Content" };
        bool sl_vals[5] = { g_pcfg.top_autohide, g_pcfg.bot_autohide, g_pcfg.right_autohide, g_pcfg.floating, g_pcfg.autosize };
        for (int s = 0; s < 5; s++) {
            uint32_t col = (s < 3) ? (uint32_t)s : (uint32_t)(s - 3);
            uint32_t row = (s < 3) ? 0U : 1U;
            uint32_t sx = px + 24U + col * 230U;
            uint32_t sy = py + 276U + row * 66U;
            bool on = sl_vals[s];
            gfx_draw_string(sx, sy, sl_lbls[s], 0xFFE2E8F0);
            /* Green (ON) / Red (OFF) Pill Slider Track + Sliding White Knob */
            gfx_draw_filled_rect(sx, sy + 24U, 56U, 24U, on ? 0xFF059669 : 0xFFDC2626);
            gfx_draw_filled_rect(sx, sy + 24U, 56U, 1U,  0x88FFFFFF);
            gfx_draw_filled_rect(on ? (sx + 32U) : (sx + 4U), sy + 27U, 20U, 18U, 0xFFF8FAFC);
            gfx_draw_string(sx + 66U, sy + 28U, on ? "ON" : "OFF", on ? 0xFF34D399 : 0xFFFB7185);
        }

        /* Clean Done Icon + Single-Word Control (No Wide Rectangle) */
        ui_blit_candy_icon_at(px + 560U, py + 448U, 34U, 11);
        gfx_draw_string(px + 602U, py + 458U, "Done", 0xFF34D399);
    }
}
bool pm_handle_right_click(int32_t mx, int32_t my) {
    init_panel_manager();
    int32_t m = g_pcfg.floating ? 10 : 0;
    int32_t th = g_pcfg.top_h + m;
    int32_t by = 1020 - g_pcfg.bot_h - m;
    int32_t rx = 1920 - g_pcfg.right_w - m;

    if (my <= th + 6) { g_pctx_open = true; g_pctx_which = 0; g_pctx_x = mx; g_pctx_y = my; return true; }
    if (my >= by - 6 && my <= 1026 && mx < rx) { g_pctx_open = true; g_pctx_which = 1; g_pctx_x = mx; g_pctx_y = my - 190; return true; }
    if (mx >= rx - 6 && my > th) { g_pctx_open = true; g_pctx_which = 2; g_pctx_x = mx - 385; g_pctx_y = my; return true; }
    return false;
}

bool pm_handle_mouse(int32_t mx, int32_t my, bool lbtn) {
    init_panel_manager();
    bool pressed = (lbtn && !g_pm_prev_lbtn);
    g_pm_prev_lbtn = lbtn;

    /* Auto-Hide Edge Hover Reveal */
    int32_t m = g_pcfg.floating ? 10 : 0;
    bool nt = (my <= (g_top_revealed ? (g_pcfg.top_h + m + 8) : 10));
    bool nb = (my >= (g_bot_revealed ? (1020 - g_pcfg.bot_h - m - 8) : 1010) && mx < 1920 - g_pcfg.right_w);
    bool nr = (mx >= (g_right_revealed ? (1920 - g_pcfg.right_w - m - 8) : 1896) && my > g_pcfg.top_h);
    bool rev_dirty = ((g_pcfg.top_autohide && nt != g_top_revealed) || (g_pcfg.bot_autohide && nb != g_bot_revealed) || (g_pcfg.right_autohide && nr != g_right_revealed));
    g_top_revealed = nt; g_bot_revealed = nb; g_right_revealed = nr;
    if (!pressed) return rev_dirty;

    if (g_pctx_open) {
        int32_t px = g_pctx_x, py = g_pctx_y;
        if (px > 1520) px = 1520; if (py > 800) py = 800; if (py < 60) py = 60;
        if (mx >= px && mx <= px + 380 && my >= py + 38 && my < py + 38 + 4 * 34) {
            int opt = (my - (py + 38)) / 34;
            g_pctx_open = false;
            if (opt == 0) g_panel_cfg_open = true;
            else if (opt == 1) { if (g_pctx_which == 0) { g_pcfg.top_autohide = !g_pcfg.top_autohide; if (g_pcfg.top_autohide) g_top_revealed = false; } else if (g_pctx_which == 1) g_pcfg.bot_autohide = !g_pcfg.bot_autohide; else g_pcfg.right_autohide = !g_pcfg.right_autohide; }
            else if (opt == 2) g_pcfg.floating = !g_pcfg.floating;
            else if (opt == 3) g_pcfg.autosize = !g_pcfg.autosize;
            return true;
        }
        g_pctx_open = false; return true;
    }

    if (g_panel_cfg_open) {
        int32_t px = 560, py = 200;
        if (mx >= px + 520 && mx <= px + 694 && my >= py + 452 && my <= py + 492) { g_panel_cfg_open = false; return true; }
        for (int r = 0; r < 4; r++) {
            int32_t ry = py + 56 + r * 52;
            if (my >= ry && my <= ry + 36) {
                int delta = (mx >= px + 460 && mx <= px + 524) ? -4 : ((mx >= px + 540 && mx <= px + 604) ? 4 : 0);
                if (delta != 0) {
                    if (r == 0) { g_pcfg.top_h += delta; if (g_pcfg.top_h < 36) g_pcfg.top_h = 36; if (g_pcfg.top_h > 72) g_pcfg.top_h = 72; }
                    if (r == 1) { g_pcfg.bot_h += delta; if (g_pcfg.bot_h < 44) g_pcfg.bot_h = 44; if (g_pcfg.bot_h > 88) g_pcfg.bot_h = 88; }
                    if (r == 2) { g_pcfg.right_w += delta * 3; if (g_pcfg.right_w < 84) g_pcfg.right_w = 84; if (g_pcfg.right_w > 280) g_pcfg.right_w = 280; }
                    if (r == 3) { g_pcfg.icon_sz += delta; if (g_pcfg.icon_sz < 20) g_pcfg.icon_sz = 20; if (g_pcfg.icon_sz > 44) g_pcfg.icon_sz = 44; }
                    return true;
                }
            }
        }
        for (int s = 0; s < 5; s++) {
            int32_t col = (s < 3) ? s : (s - 3);
            int32_t row = (s < 3) ? 0 : 1;
            int32_t sx = px + 24 + col * 230;
            int32_t sy = py + 276 + row * 66;
            if (mx >= sx && mx <= sx + 140 && my >= sy && my <= sy + 52) {
                if (s == 0) { g_pcfg.top_autohide = !g_pcfg.top_autohide; if (g_pcfg.top_autohide) g_top_revealed = false; }
                else if (s == 1) { g_pcfg.bot_autohide = !g_pcfg.bot_autohide; if (g_pcfg.bot_autohide) g_bot_revealed = false; }
                else if (s == 2) { g_pcfg.right_autohide = !g_pcfg.right_autohide; if (g_pcfg.right_autohide) g_right_revealed = false; }
                else if (s == 3) { g_pcfg.floating = !g_pcfg.floating; }
                else if (s == 4) { g_pcfg.autosize = !g_pcfg.autosize; }
                return true;
            }
        }
        if (mx >= px && mx <= px + 720 && my >= py && my <= py + 520) return true;
        g_panel_cfg_open = false; return true;
    }

    int32_t th = g_pcfg.top_h + (g_pcfg.floating ? 12 : 2);
    if (g_start_menu_open) {
        if (mx >= 12 && mx <= 612 && my >= th && my <= th + 396) {
            if (mx >= 446 && mx <= 596 && my >= th + 4 && my <= th + 44) {
                g_start_menu_open = false; cockpit_set_view(1); return true;
            }
            if (mx >= 26 && mx <= 258 && my >= th + 52 && my < th + 52 + 5 * 52) {
                g_start_cat = (my - (th + 52)) / 52; return true;
            }
            if (mx >= 288 && mx <= 580 && my >= th + 68 && my < th + 68 + 3 * 72) {
                int row = (my - (th + 68)) / 72;
                g_start_menu_open = false;
                static const int k_views[5][3] = {
                    { 6, 8, -1 }, { 9, 9, 20 }, { 18, 15, 11 }, { 10, 7, 22 }, { 5, 16, 4 }
                };
                int tv = k_views[g_start_cat][row];
                if (tv < 0) wm_spawn_window(4);
                else cockpit_set_view(tv);
                pm_push_notification("App Launched", "Started in Ring 3 Enclave", 0xFF38BDF8);
                return true;
            }
            return true;
        }
        g_start_menu_open = false; return true;
    }
    if (g_cal_popup_open) {
        int32_t cx = 1920 - g_pcfg.right_w - 370;
        if (mx >= cx && mx <= cx + 350 && my >= th && my <= th + 290) {
            if (my >= th + 224 && my <= th + 266) g_pcfg.clock_24h = !g_pcfg.clock_24h;
            return true;
        }
        g_cal_popup_open = false; return true;
    }

    int32_t w = g_pcfg.autosize ? 1480 : (1920 - m * 2), x = g_pcfg.autosize ? ((1920 - w) / 2) : m;
    if ((!g_pcfg.top_autohide || g_top_revealed) && my >= m && my <= m + g_pcfg.top_h && mx >= x && mx <= x + w) {
        if (mx <= x + 54) { g_start_menu_open = !g_start_menu_open; g_cal_popup_open = false; return true; }
        int32_t wx0 = x + 64;
        for (int ws = 0; ws < 4; ws++) if (mx >= wx0 + ws * 72 && mx <= wx0 + ws * 72 + 64) { wm_set_current_workspace(ws); return true; }
        if (mx >= wx0 + 296 && mx <= wx0 + 380) { wm_spawn_window(wm_get_window_count()); return true; }
        if (mx >= wx0 + 388 && mx <= wx0 + 476) { wm_tile_workspace(); return true; }
        if (mx >= wx0 + 484 && mx <= wx0 + 592) { spotlight_toggle(); return true; }
        if (mx >= x + w - 330) { g_cal_popup_open = !g_cal_popup_open; g_start_menu_open = false; return true; }
        return true;
    }

    int32_t bw = g_pcfg.autosize ? 1280 : (1920 - m * 2), bx = g_pcfg.autosize ? ((1920 - bw) / 2) : m, by = 1020 - g_pcfg.bot_h - m;
    if ((!g_pcfg.bot_autohide || g_bot_revealed) && my >= by && my <= by + g_pcfg.bot_h && mx >= bx && mx <= bx + bw) {
        int32_t px = bx + 14;
        for (int p = 0; p < 6; p++) {
            if (mx >= px && mx <= px + g_pcfg.icon_sz + 16) { if (p == 5) cockpit_set_view(22); else wm_spawn_window(p); return true; }
            px += g_pcfg.icon_sz + 24;
        }
        int32_t rx_end = bx + bw - 16, shown = 0, cur_ws = wm_get_current_workspace();
        for (int i = 0; i < 12; i++) {
            if (!wm_get_window_title(i) || wm_get_window_workspace(i) != cur_ws) continue;
            int32_t tx = rx_end - (shown + 1) * 204;
            if (mx >= tx && mx <= tx + 196) { wm_focus_or_restore(i); return true; }
            shown++;
        }
        return true;
    }

    int32_t rx = 1920 - g_pcfg.right_w - m;
    if ((!g_pcfg.right_autohide || g_right_revealed) && mx >= rx && mx <= rx + g_pcfg.right_w && my >= th) {
        if (my >= 1020 - m - 50) { g_panel_cfg_open = !g_panel_cfg_open; return true; }
        g_notif_cnt = 0; return true;
    }
    return false;
}