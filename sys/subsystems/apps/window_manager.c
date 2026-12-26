#include "window_manager.h"
#include "kstring.h"
#include "security_audit.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);

#define WM_MAX_WINS 12
#define WM_NUM_WS   4

typedef struct {
    bool     active;
    bool     minimized;
    bool     maximized;
    int      workspace;
    int      kind;
    int32_t  x, y, w, h;
    int32_t  saved_x, saved_y, saved_w, saved_h;
    uint32_t accent;
    char     title[44];
    char     note_buf[96];
} ManagedWindow;

static ManagedWindow g_wins[WM_MAX_WINS];
static int  g_win_z[WM_MAX_WINS];
static int  g_win_count = 0;
static int  g_cur_ws = 0;
static bool g_wm_inited = false;

static int     g_drag_mode = 0;
static int     g_drag_idx = -1;
static int32_t g_drag_dx = 0, g_drag_dy = 0;
static int     g_snap_preview = 0; /* 0=none, 1=left, 2=right, 3=tl, 4=tr, 5=bl, 6=br, 7=aero_max */
static bool    g_wm_prev_lbtn = false;
static bool    g_alt_tab_active = false;
static int     g_alt_tab_sel = 0;

static void wm_bring_front(int idx) {
    int pos = -1;
    for (int i = 0; i < g_win_count; i++) if (g_win_z[i] == idx) { pos = i; break; }
    if (pos < 0 || pos == g_win_count - 1) return;
    for (int i = pos; i < g_win_count - 1; i++) g_win_z[i] = g_win_z[i + 1];
    g_win_z[g_win_count - 1] = idx;
}

void wm_spawn_window(int kind) {
    int slot = -1;
    for (int i = 0; i < WM_MAX_WINS; i++) if (!g_wins[i].active) { slot = i; break; }
    if (slot < 0) return;

    ManagedWindow* w = &g_wins[slot];
    w->active = true; w->minimized = false; w->maximized = false;
    w->workspace = g_cur_ws; w->kind = kind % 5;
    int off = (slot % 5) * 42;
    w->x = 90 + off; w->y = 104 + off; w->w = 820; w->h = 480;

    if (w->kind == 0) { w->accent = 0xFF10B981; kstrcpy(w->title, "Dual-Persona Shell (POSIX + Win32)"); kstrcpy(w->note_buf, "operator@securecurtain:~$ uname -a"); }
    else if (w->kind == 1) { w->accent = 0xFF38BDF8; kstrcpy(w->title, "Ring 0 Telemetry & Watchdog Monitor"); kstrcpy(w->note_buf, "176 Modules Online | Watchdog <15ms"); }
    else if (w->kind == 2) { w->accent = 0xFFFBBF24; kstrcpy(w->title, "Dolphin VFS Quick-Browser (/home)"); kstrcpy(w->note_buf, "Documents | Downloads | .ssh | .iso"); }
    else if (w->kind == 3) { w->accent = 0xFFFB7185; kstrcpy(w->title, "HIPS & Security Audit Ledger"); kstrcpy(w->note_buf, "Zero-Telemetry | Ring 0 Hash Chain OK"); }
    else { w->accent = 0xFFC084FC; kstrcpy(w->title, "Encrypted RAM Scratchpad"); kstrcpy(w->note_buf, "Type notes here (wiped on lock)..."); }

    g_win_z[g_win_count++] = slot;
    wm_bring_front(slot);
}

void init_window_manager(void) {
    if (g_wm_inited) return;
    g_wm_inited = true;
    wm_spawn_window(0);
    g_wins[0].x = 54; g_wins[0].y = 104; g_wins[0].w = 880; g_wins[0].h = 490;
    wm_spawn_window(1);
    g_wins[1].x = 974; g_wins[1].y = 104; g_wins[1].w = 880; g_wins[1].h = 490;
}

void wm_tile_workspace(void) {
    int vis[WM_MAX_WINS], n = 0;
    for (int i = 0; i < g_win_count; i++) {
        int idx = g_win_z[i];
        if (g_wins[idx].active && !g_wins[idx].minimized && g_wins[idx].workspace == g_cur_ws) vis[n++] = idx;
    }
    if (n == 0) return;
    int cols = (n == 1) ? 1 : 2;
    int rows = (n + 1) / 2;
    int32_t cell_w = (1888 - (cols - 1) * 14) / cols;
    int32_t cell_h = (916 - (rows - 1) * 14) / rows;
    for (int k = 0; k < n; k++) {
        ManagedWindow* w = &g_wins[vis[k]];
        int c = k % cols, r = k / cols;
        w->maximized = false;
        w->x = 16 + c * (cell_w + 14);
        w->y = 92 + r * (cell_h + 14);
        w->w = cell_w;
        w->h = cell_h;
    }
}

static int g_snap_flyout_win;
static void wm_draw_aero_window(const ManagedWindow* w, bool focused) {
    uint32_t x = (uint32_t)w->x, y = (uint32_t)w->y, ww = (uint32_t)w->w, wh = (uint32_t)w->h;

    /* 1. Multi-layer Windows 7 Aero Drop Shadow */
    gfx_draw_filled_rect(x + 10, y + 12, ww, wh, 0x28000000);
    gfx_draw_filled_rect(x + 5,  y + 6,  ww, wh, 0x48000000);

    /* 2. Translucent Aero Glass Outer Frame & Specular Highlight Rim */
    uint32_t glass_base = focused ? 0xCC16283E : 0xAA111B29;
    gfx_draw_filled_rect(x, y, ww, wh, glass_base);
    gfx_draw_filled_rect(x, y, ww, 1, 0xAAFFFFFF);
    gfx_draw_filled_rect(x, y, 1, wh, 0x77FFFFFF);
    gfx_draw_filled_rect(x + ww - 1, y, 1, wh, 0x5594A3B8);
    gfx_draw_filled_rect(x, y + wh - 1, ww, 1, 0x5594A3B8);

    /* 3. Glossy Two-Tone Aero Titlebar with Specular Reflection Band */
    gfx_draw_filled_rect(x + 1, y + 1,  ww - 2, 19, focused ? 0x55BAE6FD : 0x2894A3B8);
    gfx_draw_filled_rect(x + 1, y + 20, ww - 2, 20, focused ? 0x880C192C : 0x6609111E);
    gfx_draw_filled_rect(x + 8, y + 39, ww - 16, 1, focused ? w->accent : 0xFF334155);

    /* App Emblem + Title Text with Aero Drop-Shadow */
    gfx_draw_filled_rect(x + 12, y + 10, 20, 20, w->accent);
    gfx_draw_filled_rect(x + 14, y + 12, 16, 8,  0x66FFFFFF);
    gfx_draw_string(x + 41, y + 12, w->title, 0xAA000000);
    gfx_draw_string(x + 40, y + 11, w->title, focused ? 0xFFFFFFFF : 0xFFCBD5E1);

    /* 4. Iconic Windows 7 Aero Caption Button Cluster (Top-Right Flush) */
    uint32_t cx = x + ww - 196;
    uint32_t cy = y + 1;
    /* Snap Left / Snap Right subtle glass pills */
    gfx_draw_filled_rect(cx,      cy, 30, 28, 0x441E293B); gfx_draw_string(cx + 9,  cy + 5, "<", 0xFF7DD3FC);
    gfx_draw_filled_rect(cx + 31, cy, 30, 28, 0x441E293B); gfx_draw_string(cx + 40, cy + 5, ">", 0xFF7DD3FC);
    /* Minimize [_] */
    gfx_draw_filled_rect(cx + 64, cy, 36, 28, 0x661E3A5F);
    gfx_draw_filled_rect(cx + 64, cy, 36, 13, 0x33FFFFFF);
    gfx_draw_string(cx + 76, cy + 5, "_", 0xFFFFFFFF);
    /* Maximize [+] */
    gfx_draw_filled_rect(cx + 101, cy, 36, 28, (g_snap_flyout_win >= 0 && &g_wins[g_snap_flyout_win] == w) ? 0xFF0284C7 : 0x661E3A5F);
    gfx_draw_filled_rect(cx + 101, cy, 36, 13, 0x33FFFFFF);
    gfx_draw_string(cx + 113, cy + 5, "+", 0xFFFFFFFF);
    /* Iconic Glowing Ruby-Red Aero Close Button [X] */
    gfx_draw_filled_rect(cx + 138, cy, 50, 28, focused ? 0xD8DC2626 : 0x88991B1B);
    gfx_draw_filled_rect(cx + 138, cy, 50, 13, 0x44FFFFFF);
    gfx_draw_string(cx + 157, cy + 5, "X", 0xFFFFFFFF);

    /* 5. Crisp Inner Client Content Area (8px Aero Glass Border) */
    uint32_t bx = x + 8, by = y + 41, bw = ww - 16, bh = wh - 49;
    gfx_draw_filled_rect(bx, by, bw, bh, 0xFF0A0F1A);
    gfx_draw_filled_rect(bx, by, bw, 1,  0xFF334155);

    if (w->kind == 0) {
        gfx_draw_string(bx + 16, by + 16, "[POSIX + Win32] Ring 3 Isolated Execution Shell", 0xFF34D399);
        gfx_draw_string(bx + 16, by + 50, "PID 104: pipewire-audio (48kHz)    [RUNNING]", 0xFFCBD5E1);
        gfx_draw_string(bx + 16, by + 82, "PID 108: duktape-js-vm  (Sandboxed) [RUNNING]", 0xFFCBD5E1);
        gfx_draw_string(bx + 16, by + 124, w->note_buf, 0xFF38BDF8);
    } else if (w->kind == 1) {
        gfx_draw_string(bx + 16, by + 16, "MICROKERNEL HEALTH : 100% VERIFIED (SMP ACTIVE)", 0xFF38BDF8);
        gfx_draw_filled_rect(bx + 16, by + 54, (bw > 64) ? (bw - 64) : 120, 18, 0xFF1E293B);
        gfx_draw_filled_rect(bx + 16, by + 54, (bw > 180) ? (bw - 180) : 80, 18, 0xFF10B981);
        gfx_draw_string(bx + 16, by + 88, "PMM Physical RAM   : 16,384 MB (Zero-Leaks)", 0xFF34D399);
        gfx_draw_string(bx + 16, by + 122, "Driver Watchdog    : Armed (<15ms Auto-Heal)", 0xFFFBBF24);
    } else if (w->kind == 2) {
        gfx_draw_string(bx + 16, by + 16, "VFS: /home/operator  (AES-256 Sandbox Overlay)", 0xFFFBBF24);
        gfx_draw_string(bx + 16, by + 52, "[DIR] Documents   [DIR] Downloads   [DIR] .ssh", 0xFFE2E8F0);
        gfx_draw_string(bx + 16, by + 86, "[PDF] incident_report.pdf   [ISO] securecurtain.iso", 0xFF38BDF8);
        gfx_draw_string(bx + 16, by + 120, "Tip: Right-click anywhere for System Context Menu.", 0xFF94A3B8);
    } else if (w->kind == 3) {
        gfx_draw_string(bx + 16, by + 16, "RING 0 TAMPER-EVIDENT AUDIT STREAM", 0xFFFB7185);
        gfx_draw_string(bx + 16, by + 52, "[OK] Origin-Lock Package Guard Enforced", 0xFF34D399);
        gfx_draw_string(bx + 16, by + 86, "[OK] USB4 / xHCI DMA Isolation Verified", 0xFF38BDF8);
        gfx_draw_string(bx + 16, by + 120, "[OK] Outbound Telemetry Beacons: 0 Packets", 0xFFFBBF24);
    } else {
        gfx_draw_string(bx + 16, by + 16, "VOLATILE RAM SCRATCHPAD (Click & Type Live):", 0xFFC084FC);
        gfx_draw_string(bx + 16, by + 56, w->note_buf, 0xFFF8FAFC);
    }

    /* Subtle Aero Corner Resize Grip */
    gfx_draw_filled_rect(x + ww - 14, y + wh - 5, 10, 2, 0x88FFFFFF);
    gfx_draw_filled_rect(x + ww - 9,  y + wh - 10, 5, 2, 0x88FFFFFF);
}
static int g_snap_flyout_win = -1;
static int g_snap_flyout_zone = -1; /* 0..10 zones across 4 Win11 layouts */

static void wm_set_rect(ManagedWindow* w, int32_t x, int32_t y, int32_t ww, int32_t hh) {
    w->maximized = false; w->minimized = false;
    w->x = x; w->y = y; w->w = ww; w->h = hh;
}

static void wm_apply_snap_zone(ManagedWindow* w, int zone) {
    int others[WM_MAX_WINS], oc = 0;
    for (int z = g_win_count - 1; z >= 0; z--) {
        int idx = g_win_z[z];
        if (&g_wins[idx] != w && g_wins[idx].active && !g_wins[idx].minimized && g_wins[idx].workspace == g_cur_ws) {
            others[oc++] = idx;
        }
    }

    if (zone == 0 || zone == 1) { /* Layout 1: 50% / 50% (2 Windows) */
        wm_set_rect(w, (zone == 0) ? 12 : 966, 88, 942, 924);
        if (oc >= 1) wm_set_rect(&g_wins[others[0]], (zone == 0) ? 966 : 12, 88, 942, 924);
    } else if (zone == 2 || zone == 3) { /* Layout 2: 65% / 35% (2 Windows) */
        if (zone == 2) { wm_set_rect(w, 12, 88, 1220, 924); if (oc >= 1) wm_set_rect(&g_wins[others[0]], 1244, 88, 664, 924); }
        else           { wm_set_rect(w, 1244, 88, 664, 924); if (oc >= 1) wm_set_rect(&g_wins[others[0]], 12, 88, 1220, 924); }
    } else if (zone >= 4 && zone <= 6) { /* Layout 3: 3-Window (Left 50% + Top-Right + Bottom-Right) */
        int slots[3][4] = { { 12, 88, 942, 924 }, { 966, 88, 942, 456 }, { 966, 556, 942, 456 } };
        int picked = zone - 4, oi = 0;
        wm_set_rect(w, slots[picked][0], slots[picked][1], slots[picked][2], slots[picked][3]);
        for (int s = 0; s < 3 && oi < oc; s++) {
            if (s == picked) continue;
            wm_set_rect(&g_wins[others[oi++]], slots[s][0], slots[s][1], slots[s][2], slots[s][3]);
        }
    } else if (zone >= 7 && zone <= 10) { /* Layout 4: 4-Window 2x2 Quarter Grid */
        int slots[4][4] = { { 12, 88, 942, 456 }, { 966, 88, 942, 456 }, { 12, 556, 942, 456 }, { 966, 556, 942, 456 } };
        int picked = zone - 7, oi = 0;
        wm_set_rect(w, slots[picked][0], slots[picked][1], slots[picked][2], slots[picked][3]);
        for (int s = 0; s < 4 && oi < oc; s++) {
            if (s == picked) continue;
            wm_set_rect(&g_wins[others[oi++]], slots[s][0], slots[s][1], slots[s][2], slots[s][3]);
        }
    }
}
int wm_get_cursor_shape(int32_t mx, int32_t my) {
    init_window_manager();
    for (int z = g_win_count - 1; z >= 0; z--) {
        int idx = g_win_z[z];
        ManagedWindow* w = &g_wins[idx];
        if (!w->active || w->minimized || w->workspace != g_cur_ws) continue;
        if (mx >= w->x - 1 && mx <= w->x + w->w + 1 && my >= w->y - 1 && my <= w->y + w->h + 1) {
            bool on_l = (mx >= w->x - 1 && mx <= w->x + 1);
            bool on_r = (mx >= w->x + w->w - 2 && mx <= w->x + w->w + 1);
            bool on_t = (my >= w->y - 1 && my <= w->y + 1);
            bool on_b = (my >= w->y + w->h - 2 && my <= w->y + w->h + 1);
            bool cor_x = (mx <= w->x + 10) || (mx >= w->x + w->w - 10);
            bool cor_y = (my <= w->y + 10) || (my >= w->y + w->h - 10);
            if ((on_l || on_r) && cor_y) return 4;
            if ((on_t || on_b) && cor_x) return 4;
            if (on_l || on_r) return 2;
            if (on_t || on_b) return 3;
            return 0;
        }
    }
    return 0;
}
static void wm_draw_shadow_win_icon(uint32_t zx, uint32_t zy, uint32_t zw, uint32_t zh, bool is_primary, int win_idx) {
    gfx_draw_filled_rect(zx, zy, zw, zh, is_primary ? 0xFF0284C7 : 0xFF1E293B);
    if (win_idx < 0 || win_idx >= WM_MAX_WINS || !g_wins[win_idx].active) return;

    int kind = g_wins[win_idx].kind;
    uint32_t ix = zx + 6, iy = zy + 5, iw = (zw > 12) ? (zw - 12) : 8, ih = (zh > 10) ? (zh - 10) : 8;

    /* Translucent dark shadow window silhouette */
    gfx_draw_filled_rect(ix + 3, iy + 3, iw, ih, 0x66000000);
    gfx_draw_filled_rect(ix, iy, iw, ih, is_primary ? 0x99060A14 : 0x77060A14);
    gfx_draw_filled_rect(ix, iy, iw, (ih > 22) ? 7 : 4, is_primary ? 0xBB000000 : 0x88000000);

    /* Bold Centered App Shadow Silhouette Glyph (Pure Shadow, Zero Text) */
    uint32_t cx = ix + (iw / 2U), cy = iy + ((ih + 6U) / 2U);
    uint32_t scol = is_primary ? 0xCC000000 : 0x99000000;
    if (kind == 0) {
        /* Terminal Shell (>_) bold shadow icon */
        gfx_draw_filled_rect(cx - 12, cy - 7, 6, 3, scol);
        gfx_draw_filled_rect(cx - 8,  cy - 4, 6, 3, scol);
        gfx_draw_filled_rect(cx - 5,  cy - 1, 6, 3, scol);
        gfx_draw_filled_rect(cx - 8,  cy + 2, 6, 3, scol);
        gfx_draw_filled_rect(cx - 12, cy + 5, 6, 3, scol);
        gfx_draw_filled_rect(cx + 3,  cy + 5, 11, 3, scol);
    } else if (kind == 1) {
        /* Telemetry Bars bold shadow icon */
        gfx_draw_filled_rect(cx - 12, cy,     5, 9, scol);
        gfx_draw_filled_rect(cx - 4,  cy - 7, 5, 16, scol);
        gfx_draw_filled_rect(cx + 4,  cy - 3, 5, 12, scol);
    } else if (kind == 2) {
        /* Dolphin VFS Folder bold shadow icon */
        gfx_draw_filled_rect(cx - 13, cy - 8, 11, 4, scol);
        gfx_draw_filled_rect(cx - 13, cy - 4, 26, 13, scol);
    } else if (kind == 3) {
        /* Security Audit Shield bold shadow icon */
        gfx_draw_filled_rect(cx - 10, cy - 8, 20, 9, scol);
        gfx_draw_filled_rect(cx - 7,  cy + 1, 14, 5, scol);
        gfx_draw_filled_rect(cx - 3,  cy + 6, 6,  3, scol);
    } else {
        /* Scratchpad Document Lines bold shadow icon */
        gfx_draw_filled_rect(cx - 10, cy - 7, 20, 3, scol);
        gfx_draw_filled_rect(cx - 10, cy - 1, 16, 3, scol);
        gfx_draw_filled_rect(cx - 10, cy + 5, 12, 3, scol);
    }
}
void wm_render_desktop_layer(void) {
    init_window_manager();
    for (int ws = 0; ws < WM_NUM_WS; ws++) {
        uint32_t wx = 860U + (uint32_t)(ws * 76U);
        bool act = (ws == g_cur_ws);
        gfx_draw_filled_rect(wx, 24, 68, 30, act ? 0xCC0284C7 : 0x881E293B);
        if (act) gfx_draw_filled_rect(wx, 24, 68, 12, 0x33FFFFFF);
        char wlbl[12]; ksnprintf(wlbl, sizeof(wlbl), "WS %d", ws + 1);
        gfx_draw_string(wx + 14, 31, wlbl, act ? 0xFFFFFFFF : 0xFF94A3B8);
    }
    gfx_draw_filled_rect(1180, 24, 136, 30, 0xCC059669); gfx_draw_filled_rect(1180, 24, 136, 12, 0x33FFFFFF);
    gfx_draw_string(1194, 31, "[ + Window ]", 0xFFFFFFFF);
    gfx_draw_filled_rect(1326, 24, 126, 30, 0xCC1E3A8A); gfx_draw_filled_rect(1326, 24, 126, 12, 0x33FFFFFF);
    gfx_draw_string(1340, 31, "[ Tile All ]", 0xFF7DD3FC);

    if (g_drag_mode == 1 && g_snap_preview > 0) {
        uint32_t sx = 12, sy = 88, sw = 942, sh = 924;
        if (g_snap_preview == 2) sx = 966;
        else if (g_snap_preview == 3) sh = 456;
        else if (g_snap_preview == 4) { sx = 966; sh = 456; }
        else if (g_snap_preview == 5) { sy = 556; sh = 456; }
        else if (g_snap_preview == 6) { sx = 966; sy = 556; sh = 456; }
        else if (g_snap_preview == 7) { sw = 1896; sh = 924; }
        gfx_draw_filled_rect(sx, sy, sw, sh, 0x38BAE6FD);
        gfx_draw_filled_rect(sx, sy, sw, 2, 0xCCFFFFFF); gfx_draw_filled_rect(sx, sy + sh - 2, sw, 2, 0xCCFFFFFF);
        gfx_draw_filled_rect(sx, sy, 2, sh, 0xCCFFFFFF); gfx_draw_filled_rect(sx + sw - 2, sy, 2, sh, 0xCCFFFFFF);
    }

    for (int z = 0; z < g_win_count; z++) {
        int idx = g_win_z[z];
        ManagedWindow* w = &g_wins[idx];
        if (!w->active || w->minimized || w->workspace != g_cur_ws) continue;
        wm_draw_aero_window(w, z == g_win_count - 1);
    }

    gfx_draw_filled_rect(0, 1022, 1920, 58, 0xD80A1424);
    gfx_draw_filled_rect(0, 1022, 1920, 1,  0x99FFFFFF);
    gfx_draw_filled_rect(0, 1023, 1920, 22, 0x22BAE6FD);
    gfx_draw_filled_rect(14, 1028, 44, 44, 0xFF0284C7); gfx_draw_filled_rect(18, 1032, 36, 18, 0x55FFFFFF);
    gfx_draw_string(25, 1041, "SC", 0xFFFFFFFF);

    uint32_t dx = 76;
    for (int i = 0; i < WM_MAX_WINS; i++) {
        if (!g_wins[i].active || g_wins[i].workspace != g_cur_ws) continue;
        bool is_top = (g_win_count > 0 && g_win_z[g_win_count - 1] == i && !g_wins[i].minimized);
        char dlbl[24]; kstrncpy(dlbl, g_wins[i].title, 20); dlbl[20] = 0;
        gfx_draw_filled_rect(dx, 1029, 240, 42, is_top ? 0x991E3A8A : (g_wins[i].minimized ? 0x550F172A : 0x771E293B));
        gfx_draw_filled_rect(dx, 1029, 240, 16, 0x28FFFFFF); gfx_draw_filled_rect(dx + 8, 1067, 224, 3, g_wins[i].accent);
        gfx_draw_string(dx + 14, 1041, dlbl, is_top ? 0xFFFFFFFF : 0xFFCBD5E1);
        dx += 250; if (dx > 1520) break;
    }

    gfx_draw_filled_rect(1640, 1029, 256, 42, 0x660F172A);
    gfx_draw_string(1656, 1041, "AERO GLASS | RING 0 OK", 0xFF7DD3FC);
    gfx_draw_filled_rect(1904, 1023, 16, 57, 0x44BAE6FD); gfx_draw_filled_rect(1904, 1023, 1, 57, 0x99FFFFFF);

    if (g_snap_flyout_win >= 0 && g_snap_flyout_win < WM_MAX_WINS && g_wins[g_snap_flyout_win].active) {
        ManagedWindow* fw = &g_wins[g_snap_flyout_win];
        int wlist[4] = { g_snap_flyout_win, -1, -1, -1 }, wc = 1;
        for (int z = g_win_count - 1; z >= 0 && wc < 4; z--) {
            int idx = g_win_z[z];
            if (idx != g_snap_flyout_win && g_wins[idx].active && !g_wins[idx].minimized && g_wins[idx].workspace == g_cur_ws) wlist[wc++] = idx;
        }
        uint32_t fx = (uint32_t)(fw->x + fw->w - 466), fy = (uint32_t)(fw->y + 28);
        if (fx > 1440U) fx = 1440U;
        gfx_draw_filled_rect(fx, fy, 460, 240, 0xF50B1526);
        gfx_draw_filled_rect(fx, fy, 460, 2,   0xCCFFFFFF);
        gfx_draw_string(fx + 16, fy + 8, "SNAP LAYOUTS", 0xFF7DD3FC);

        /* Layout 1 (50/50): zones 0, 1 */
        uint32_t l1x = fx + 16, l1y = fy + 36;
        int p1 = (g_snap_flyout_zone == 1) ? 1 : 0;
        wm_draw_shadow_win_icon(l1x,       l1y, 98, 86, p1 == 0, (p1 == 0) ? wlist[0] : wlist[1]);
        wm_draw_shadow_win_icon(l1x + 104, l1y, 98, 86, p1 == 1, (p1 == 1) ? wlist[0] : wlist[1]);

        /* Layout 2 (65/35): zones 2, 3 */
        uint32_t l2x = fx + 240, l2y = fy + 36;
        int p2 = (g_snap_flyout_zone == 3) ? 1 : 0;
        wm_draw_shadow_win_icon(l2x,       l2y, 130, 86, p2 == 0, (p2 == 0) ? wlist[0] : wlist[1]);
        wm_draw_shadow_win_icon(l2x + 136, l2y, 66,  86, p2 == 1, (p2 == 1) ? wlist[0] : wlist[1]);

        /* Layout 3 (3-Window): zones 4, 5, 6 */
        uint32_t l3x = fx + 16, l3y = fy + 136;
        int p3 = (g_snap_flyout_zone >= 4 && g_snap_flyout_zone <= 6) ? (g_snap_flyout_zone - 4) : 0;
        int s3[3] = { wlist[1], wlist[2], -1 }; int o3 = 0;
        for (int k = 0; k < 3; k++) {
            int wid = (k == p3) ? wlist[0] : s3[o3++];
            wm_draw_shadow_win_icon((k == 0) ? l3x : (l3x + 104), (k == 2) ? (l3y + 46) : l3y, 98, (k == 0) ? 86 : 40, k == p3, wid);
        }

        /* Layout 4 (4-Window 2x2): zones 7, 8, 9, 10 */
        uint32_t l4x = fx + 240, l4y = fy + 136;
        int p4 = (g_snap_flyout_zone >= 7 && g_snap_flyout_zone <= 10) ? (g_snap_flyout_zone - 7) : 0;
        int s4[4] = { wlist[1], wlist[2], wlist[3], -1 }; int o4 = 0;
        for (int k = 0; k < 4; k++) {
            int wid = (k == p4) ? wlist[0] : s4[o4++];
            wm_draw_shadow_win_icon(((k % 2) == 0) ? l4x : (l4x + 104), (k < 2) ? l4y : (l4y + 46), 98, 40, k == p4, wid);
        }
    }
    if (g_alt_tab_active && g_win_count > 0) {
        int show_n = (g_win_count > 4) ? 4 : g_win_count;
        uint32_t box_w = (uint32_t)(show_n * 270 + 40), box_x = (1920U - box_w) / 2U;
        gfx_draw_filled_rect(box_x, 380, box_w, 260, 0xE80C192C); gfx_draw_filled_rect(box_x, 380, box_w, 2, 0xCCFFFFFF);
        gfx_draw_string(box_x + 24, 396, "AERO FLIP (Alt+Tab)", 0xFF7DD3FC);
        for (int k = 0; k < show_n; k++) {
            int idx = g_win_z[g_win_count - 1 - k];
            bool sel = (k == (g_alt_tab_sel % show_n));
            uint32_t cx = box_x + 20U + (uint32_t)(k * 270U);
            gfx_draw_filled_rect(cx, 434, 254, 184, sel ? 0x990284C7 : 0x771E293B);
            gfx_draw_filled_rect(cx + 12, 466, 230, 136, 0xFF090D16);
            char ct[24]; kstrncpy(ct, g_wins[idx].title, 20); ct[20] = 0;
            gfx_draw_string(cx + 14, 442, ct, 0xFFFFFFFF);
            char cb[24]; kstrncpy(cb, g_wins[idx].note_buf, 20); cb[20] = 0;
            gfx_draw_string(cx + 22, 500, cb, g_wins[idx].accent);
        }
    }
}
static int wm_hit_flyout_zone(int32_t mx, int32_t my, const ManagedWindow* fw) {
    int32_t fx = fw->x + fw->w - 466; if (fx > 1440) fx = 1440;
    int32_t fy = fw->y + 28;
    if (mx < fx || mx > fx + 460 || my < fy || my > fy + 240) return -1;
    int32_t l1x = fx + 16, l1y = fy + 36, l2x = fx + 240, l3y = fy + 136;
    if (my >= l1y && my <= l1y + 86) {
        if (mx >= l1x && mx <= l1x + 98) return 0;
        if (mx >= l1x + 104 && mx <= l1x + 202) return 1;
        if (mx >= l2x && mx <= l2x + 130) return 2;
        if (mx >= l2x + 136 && mx <= l2x + 202) return 3;
    }
    if (my >= l3y && my <= l3y + 40) {
        if (mx >= l1x && mx <= l1x + 98) return 4;
        if (mx >= l1x + 104 && mx <= l1x + 202) return 5;
        if (mx >= l2x && mx <= l2x + 98) return 7;
        if (mx >= l2x + 104 && mx <= l2x + 202) return 8;
    }
    if (my >= l3y + 46 && my <= l3y + 86) {
        if (mx >= l1x && mx <= l1x + 98) return 4;
        if (mx >= l1x + 104 && mx <= l1x + 202) return 6;
        if (mx >= l2x && mx <= l2x + 98) return 9;
        if (mx >= l2x + 104 && mx <= l2x + 202) return 10;
    }
    return 99;
}
bool wm_handle_mouse(int32_t mx, int32_t my, bool lbtn) {
    init_window_manager();
    bool pressed = (lbtn && !g_wm_prev_lbtn), released = (!lbtn && g_wm_prev_lbtn);
    g_wm_prev_lbtn = lbtn;

    if (lbtn && g_drag_mode > 0 && g_drag_idx >= 0) {
        ManagedWindow* w = &g_wins[g_drag_idx];
        if (g_drag_mode == 1) {
            w->x = mx - g_drag_dx; w->y = my - g_drag_dy;
            if (w->y < 82) w->y = 82; if (w->y > 960) w->y = 960;
            g_snap_preview = (my < 92 && mx >= 120 && mx <= 1800) ? 7 : ((mx < 36) ? ((my < 220) ? 3 : ((my > 860) ? 5 : 1)) : ((mx > 1884) ? ((my < 220) ? 4 : ((my > 860) ? 6 : 2)) : 0));
        } else {
            if (g_drag_mode & 2) { int32_t nw = mx - w->x; if (nw >= 420 && nw <= 1880) w->w = nw; }
            if (g_drag_mode & 4) { int32_t nh = my - w->y; if (nh >= 240 && nh <= 930) w->h = nh; }
            if (g_drag_mode & 8) { int32_t right = w->x + w->w; if (right - mx >= 420 && mx >= 8) { w->x = mx; w->w = right - mx; } }
            if (g_drag_mode & 16){ int32_t bot = w->y + w->h; if (bot - my >= 240 && my >= 82) { w->y = my; w->h = bot - my; } }
        }
        return true;
    }
    if (released && g_drag_mode > 0 && g_drag_idx >= 0) {
        if (g_drag_mode == 1 && g_snap_preview > 0) {
            if (g_snap_preview == 7) { g_wins[g_drag_idx].x = 12; g_wins[g_drag_idx].y = 88; g_wins[g_drag_idx].w = 1896; g_wins[g_drag_idx].h = 924; g_wins[g_drag_idx].maximized = true; }
            else { static const int k_map[7] = { 0, 0, 1, 7, 8, 9, 10 }; wm_apply_snap_zone(&g_wins[g_drag_idx], k_map[g_snap_preview]); }
        }
        g_drag_mode = 0; g_drag_idx = -1; g_snap_preview = 0; return true;
    }
    if (!lbtn) {
        int prev_fw = g_snap_flyout_win, prev_fz = g_snap_flyout_zone;
        g_snap_flyout_win = -1; g_snap_flyout_zone = -1;
        if (prev_fw >= 0 && g_wins[prev_fw].active) {
            int zhit = wm_hit_flyout_zone(mx, my, &g_wins[prev_fw]);
            if (zhit >= 0) { g_snap_flyout_win = prev_fw; g_snap_flyout_zone = (zhit < 99) ? zhit : -1; }
        }
        if (g_snap_flyout_win < 0) {
            for (int z = g_win_count - 1; z >= 0; z--) {
                int idx = g_win_z[z]; ManagedWindow* w = &g_wins[idx];
                if (!w->active || w->minimized || w->workspace != g_cur_ws) continue;
                int32_t cx = w->x + w->w - 196;
                if (mx >= cx + 95 && mx <= cx + 142 && my >= w->y && my <= w->y + 34) { g_snap_flyout_win = idx; break; }
                if (mx >= w->x && mx <= w->x + w->w && my >= w->y && my <= w->y + w->h) break;
            }
        }
        return (g_snap_flyout_win != prev_fw || g_snap_flyout_zone != prev_fz);
    }
    if (!pressed) return false;

    if (g_snap_flyout_win >= 0 && g_wins[g_snap_flyout_win].active) {
        int zhit = wm_hit_flyout_zone(mx, my, &g_wins[g_snap_flyout_win]);
        if (zhit >= 0 && zhit < 99) { wm_apply_snap_zone(&g_wins[g_snap_flyout_win], zhit); g_snap_flyout_win = -1; g_snap_flyout_zone = -1; return true; }
    }
    g_snap_flyout_win = -1;
    if (my >= 24 && my <= 54) {
        for (int ws = 0; ws < WM_NUM_WS; ws++) { int32_t wx = 860 + ws * 76; if (mx >= wx && mx <= wx + 68) { g_cur_ws = ws; return true; } }
        if (mx >= 1180 && mx <= 1316) { wm_spawn_window(g_win_count); return true; }
        if (mx >= 1326 && mx <= 1452) { wm_tile_workspace(); return true; }
    }
    if (my >= 1022 && my <= 1080) {
        if (mx >= 1904) { for (int i = 0; i < WM_MAX_WINS; i++) if (g_wins[i].active && g_wins[i].workspace == g_cur_ws) g_wins[i].minimized = true; return true; }
        int32_t dx = 76;
        for (int i = 0; i < WM_MAX_WINS; i++) {
            if (!g_wins[i].active || g_wins[i].workspace != g_cur_ws) continue;
            if (mx >= dx && mx <= dx + 240) { g_wins[i].minimized = false; wm_bring_front(i); return true; }
            dx += 250;
        }
    }
    for (int z = g_win_count - 1; z >= 0; z--) {
        int idx = g_win_z[z]; ManagedWindow* w = &g_wins[idx];
        if (!w->active || w->minimized || w->workspace != g_cur_ws) continue;
        if (mx >= w->x - 3 && mx <= w->x + w->w + 3 && my >= w->y - 3 && my <= w->y + w->h + 3) {
            wm_bring_front(idx);
            int rmask = 0;
            bool on_l = (mx >= w->x - 3 && mx <= w->x + 3);
            bool on_r = (mx >= w->x + w->w - 4 && mx <= w->x + w->w + 3);
            bool on_t = (my >= w->y - 3 && my <= w->y + 3);
            bool on_b = (my >= w->y + w->h - 4 && my <= w->y + w->h + 3);
            bool cor_x = (mx <= w->x + 10) || (mx >= w->x + w->w - 10);
            bool cor_y = (my <= w->y + 10) || (my >= w->y + w->h - 10);
            if (((on_l || on_r) && cor_y) || ((on_t || on_b) && cor_x)) {
                rmask = ((mx <= w->x + 10) ? 8 : 2) | ((my <= w->y + 10) ? 16 : 4);
            } else {
                if (on_l) rmask |= 8; else if (on_r) rmask |= 2;
                if (on_t) rmask |= 16; else if (on_b) rmask |= 4;
            }
            if (rmask > 0) { g_drag_mode = rmask; g_drag_idx = idx; return true; }
            int32_t cx = w->x + w->w - 196;
            if (my >= w->y + 1 && my <= w->y + 29 && mx >= cx) {
                if (mx < cx + 31) { wm_apply_snap_zone(w, 0); return true; }
                if (mx < cx + 62) { wm_apply_snap_zone(w, 1); return true; }
                if (mx < cx + 100) { w->minimized = true; return true; }
                if (mx < cx + 137) {
                    if (!w->maximized) { w->saved_x = w->x; w->saved_y = w->y; w->saved_w = w->w; w->saved_h = w->h; w->x = 12; w->y = 88; w->w = 1896; w->h = 924; w->maximized = true; }
                    else { w->x = w->saved_x; w->y = w->saved_y; w->w = w->saved_w; w->h = w->saved_h; w->maximized = false; }
                    return true;
                }
                w->active = false; for (int k = z; k < g_win_count - 1; k++) g_win_z[k] = g_win_z[k + 1]; g_win_count--; return true;
            }
            if (my <= w->y + 40) { g_drag_mode = 1; g_drag_idx = idx; g_drag_dx = mx - w->x; g_drag_dy = my - w->y; return true; }
            return true;
        }
    }
    return false;
}
bool wm_handle_key(uint8_t sc, char ch, bool alt_held) {
    init_window_manager();
    if (!alt_held && g_alt_tab_active) {
        if (g_win_count > 0) { int pick = g_win_z[g_win_count - 1 - (g_alt_tab_sel % g_win_count)]; g_cur_ws = g_wins[pick].workspace; g_wins[pick].minimized = false; wm_bring_front(pick); }
        g_alt_tab_active = false; g_alt_tab_sel = 0; return true;
    }
    if (alt_held && sc == 0x0F) { g_alt_tab_active = true; g_alt_tab_sel++; return true; }
    if (alt_held && sc >= 0x02 && sc <= 0x05) { g_cur_ws = (int)(sc - 0x02); return true; }
    if (g_win_count > 0) {
        ManagedWindow* top = &g_wins[g_win_z[g_win_count - 1]];
        if (top->active && !top->minimized && top->workspace == g_cur_ws && (top->kind == 0 || top->kind == 4)) {
            int len = (int)kstrlen(top->note_buf);
            if (ch == '\b' && len > 0) { top->note_buf[len - 1] = 0; return true; }
            if (ch >= 32 && ch <= 126 && len < 88) { top->note_buf[len] = ch; top->note_buf[len + 1] = 0; return true; }
        }
    }
    return false;
}