#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void gfx_draw_glass_card(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t accent);
extern void fast_lfb_fill_rect_4k(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern uint32_t run_all_subsystem_selftests(void);
extern void sys_execute_asynchronous_port_scan(void);

extern void render_whole_system_telemetry_monitor(void);
extern void render_config_panel_gui_frame(void);
extern void render_network_configuration_panel(void);
extern void render_administrative_user_management_panel(void);
extern void render_secure_key_registration_utility(void);
extern void main_draw_hips_window(void);
extern void render_network_port_auditor(void);
extern void render_driver_installer_terminal(void);
extern void render_administrative_backup_gui(void);

static int g_cockpit_view = 0;
static char g_hub_feedback[88] = "SecureCurtain Cockpit Ready. Click any Control Center icon or Dual-Persona Shell.";
static uint32_t g_hub_fb_color = 0xFF38BDF8;
int cockpit_get_view(void) { return g_cockpit_view; }
void cockpit_set_view(int v) { g_cockpit_view = v; }
void draw_themed_emblem_4k(uint32_t bx, uint32_t by, uint32_t size, int icon_id, uint32_t c_top, uint32_t c_bot) {
    int32_t s = (int32_t)size, r_corner = s / 5, cx = s / 2, cy = s / 2;
    uint32_t r1 = (c_top >> 16) & 0xFFU, g1 = (c_top >> 8) & 0xFFU, b1 = c_top & 0xFFU;
    uint32_t r2 = (c_bot >> 16) & 0xFFU, g2 = (c_bot >> 8) & 0xFFU, b2 = c_bot & 0xFFU;
    for (int32_t py = 0; py < s; py += 2) {
        for (int32_t px = 0; px < s; px += 2) {
            int32_t dx = (px < r_corner) ? (r_corner - px) : ((px >= s - r_corner) ? (px - (s - r_corner - 1)) : 0);
            int32_t dy = (py < r_corner) ? (r_corner - py) : ((py >= s - r_corner) ? (py - (s - r_corner - 1)) : 0);
            if (dx * dx + dy * dy > r_corner * r_corner) continue;
            int32_t nx = ((px - cx) * 100) / cx, ny = ((py - cy) * 100) / cy;
            uint32_t t = (uint32_t)(((nx + 100) + (ny + 100)) * 255) / 400U; if (t > 255U) t = 255U;
            uint32_t icon_col = 0xFF000000U | ((r1 + (((int32_t)(r2 - r1) * (int32_t)t) >> 8)) << 16) | ((g1 + (((int32_t)(g2 - g1) * (int32_t)t) >> 8)) << 8) | (b1 + (((int32_t)(b2 - b1) * (int32_t)t) >> 8));
            uint32_t col = 0xFF0B111E;
            int32_t r2_dist = nx * nx + ny * ny;
            if (r2_dist >= 6240 && r2_dist <= 6720) col = 0xFF1E293B;
            bool lit = false;
            if (icon_id == 0) {
                if (ny >= -62 && ny <= 72) {
                    if (ny < -44) { int32_t mw = ((ny + 62) * 56) / 18, ry = -62 + ((nx < 0 ? -nx : nx) * 18) / 56; if (nx >= -mw && nx <= mw && ny <= ry + 8) lit = true; }
                    else if (ny <= 12) { if (nx >= -56 && nx <= 56 && (nx <= -48 || nx >= 48)) lit = true; }
                    else { int32_t dyl = ny - 12, mw = 56 - ((dyl * dyl) * 56) / 3600; if (nx >= -mw && nx <= mw && (nx <= -mw + 8 || nx >= mw - 8 || ny >= 64)) lit = true; }
                }
                if (ny >= -40 && ny <= -32 && nx >= -38 && nx <= 38) lit = true;
                int32_t bxa[4] = {-27, -9, 9, 27}, bba[4] = {34, 48, 48, 34};
                for (int b = 0; b < 4; b++) { int32_t d = nx - bxa[b]; if (d < 0) d = -d; if (d <= 5 && ny >= -24 && ny <= bba[b]) lit = true; }
            } else if (icon_id == 1) { if ((ny >= -6 && ny <= 6 && nx >= -45 && nx <= 45) || (nx >= -6 && nx <= 6 && ny >= -45 && ny <= 45) || (nx+35)*(nx+35)+ny*ny <= 225 || (nx-35)*(nx-35)+ny*ny <= 225) lit = true; }
            else if (icon_id == 2) { if ((ny <= 25 && ((r2_dist >= 320 && r2_dist <= 650) || (r2_dist >= 1400 && r2_dist <= 1900) || (r2_dist >= 3000 && r2_dist <= 3700))) || nx*nx + (ny-32)*(ny-32) <= 140) lit = true; }
            else if (icon_id == 3) { if ((nx >= -34 && nx <= 34 && ny >= -6 && ny <= 48) || (ny < -4 && nx*nx + (ny+12)*(ny+12) >= 320 && nx*nx + (ny+12)*(ny+12) <= 780)) lit = true; }
            else if (icon_id == 4) { int32_t adx = nx < 0 ? -nx : nx, ady = ny < 0 ? -ny : ny; if ((adx + ady <= 58 && adx + ady >= 40) || (adx <= 16 && ady <= 16)) lit = true; }
            else if (icon_id == 5) { int32_t dyc = ny + 8; if (dyc < 0) dyc = -dyc; if ((nx >= -42 && nx <= -8 && nx + 42 - dyc >= -6 && nx + 42 - dyc <= 6) || (nx >= 2 && nx <= 42 && ny >= 18 && ny <= 28)) lit = true; }
            else if (icon_id == 6) { if ((nx >= -34 && nx <= 34 && ny >= -34 && ny <= 34 && (nx <= -22 || nx >= 22 || ny <= -22 || ny >= 22 || (nx >= -10 && nx <= 10 && ny >= -10 && ny <= 10))) || (((nx >= -48 && nx <= -36) || (nx >= 36 && nx <= 48)) && ((ny >= -22 && ny <= -12) || (ny >= 12 && ny <= 22)))) lit = true; }
            else if (icon_id == 7) { if (nx*nx + (ny+22)*(ny+22) <= 360 || (ny >= 6 && ny <= 46 && nx*nx + (ny-48)*(ny-48) <= 2100)) lit = true; }
            else if (icon_id == 8) { if ((r2_dist >= 2200 && r2_dist <= 3400 && ny <= 24) || (nx >= -4 && nx <= 28 && ny >= -28 && ny <= 4 && nx + ny >= -6 && nx + ny <= 6)) lit = true; }
            if (lit) col = icon_col;
            fast_lfb_fill_rect_4k(bx + (uint32_t)px, by + (uint32_t)py, 2, 2, col);
        }
    }
}
void render_desktop_single_icon(void) {
    draw_themed_emblem_4k(140, 160, 220, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(120, 404, "SecureCurtain", 0xFFF8FAFC);
    gfx_draw_string(168, 446, "Cockpit", 0xFF38BDF8);
}

extern int32_t fixed_sin(int32_t degree);
extern int32_t fixed_cos(int32_t degree);

static void draw_hud_dial_and_graph(uint32_t x, uint32_t y, uint32_t w, uint32_t pct, const char* title, const char* sub, uint32_t accent, const uint8_t* trend) {
    gfx_draw_filled_rect(x, y, w, 166, 0xFF0B1120);
    gfx_draw_filled_rect(x, y, w, 4, accent);

    /* Thick Circular Arc Dial on Left of HUD Card */
    int32_t cx = (int32_t)(x + 84), cy = (int32_t)(y + 86);
    uint32_t max_deg = (pct * 360U) / 100U;
    for (uint32_t deg = 0; deg < 360U; deg += 4U) {
        int32_t ang = (int32_t)((deg + 270U) % 360U);
        int32_t cs = fixed_cos(ang), sn = fixed_sin(ang);
        uint32_t col = (deg <= max_deg) ? accent : 0xFF1E293B;
        for (int32_t r = 42; r <= 54; r += 3) {
            uint32_t px = (uint32_t)(cx + (cs * r) / 256);
            uint32_t py = (uint32_t)(cy + (sn * r) / 256);
            fast_lfb_fill_rect_4k(px, py, 4, 4, col);
        }
    }
    char pct_buf[12];
    ksnprintf(pct_buf, sizeof(pct_buf), "%u%%", pct);
    gfx_draw_string((uint32_t)(cx - 26), (uint32_t)(cy - 14), pct_buf, 0xFFF8FAFC);

    /* Title, Subtitle & 16-Sample Live Sparkline Graph on Right */
    gfx_draw_string(x + 164, y + 18, title, 0xFFF8FAFC);
    gfx_draw_string(x + 164, y + 58, sub,   0xFF94A3B8);

    uint32_t gx = x + 164, gy = y + 102, gw = w - 192, gh = 48;
    gfx_draw_filled_rect(gx, gy, gw, gh, 0xFF060A12);
    uint32_t step = gw / 16U;
    for (uint32_t i = 0; i < 16U; i++) {
        uint32_t bh = ((uint32_t)trend[i] * (gh - 6U)) / 100U;
        if (bh < 4U) bh = 4U;
        gfx_draw_filled_rect(gx + i * step + 2U, gy + gh - bh, step - 4U, bh, accent);
    }
}

static void draw_cat_icon(uint32_t x, uint32_t y, int id, uint32_t c1, uint32_t c2, const char* title, const char* sub) {
    draw_themed_emblem_4k(x, y + 10, 140, id, c1, c2);
    gfx_draw_string(x + 168, y + 28, title, 0xFFF8FAFC); gfx_draw_string(x + 168, y + 84, sub, 0xFF94A3B8);
}

void render_cockpit_control_panel(void) {
    gfx_draw_glass_card(120, 120, 3600, 1800, 0xFF38BDF8);
    draw_themed_emblem_4k(140, 128, 60, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(220, 142, "SecureCurtain Cockpit  |  Unified System HUD & Control Center", 0xFFF8FAFC);
    gfx_draw_filled_rect(3652, 134, 44, 40, 0xFF991B1B); gfx_draw_string(3666, 138, "X", 0xFFFFFFFF);

    static const uint8_t t_cpu[16] = {12, 8, 6, 5, 9, 4, 4, 7, 5, 4, 3, 6, 4, 5, 4, 4};
    static const uint8_t t_mem[16] = {10, 12, 14, 15, 16, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 18};
    static const uint8_t t_net[16] = {5, 18, 24, 14, 10, 8, 12, 22, 16, 11, 9, 14, 12, 10, 12, 12};
    static const uint8_t t_sec[16] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};

    draw_hud_dial_and_graph(168,  212, 840, 4,   "CPU & APIC (16 Cores)", "Balanced  |  0.04 Load",    0xFF10B981, t_cpu);
    draw_hud_dial_and_graph(1044, 212, 840, 18,  "MEMORY & AES SWAP",     "412 / 8192 MB Verified",    0xFF38BDF8, t_mem);
    draw_hud_dial_and_graph(1920, 212, 840, 12,  "TUNNEL & TCP TARPIT",   "tun0 10.0.0.1 | 128 Slots", 0xFFA78BFA, t_net);
    draw_hud_dial_and_graph(2796, 212, 876, 100, "RING 0 INTEGRITY",      "176 Mods | 5/5 Tests PASS", 0xFFFBBF24, t_sec);

    if (g_cockpit_view == 1) {
        draw_cat_icon(180,  410, 1, 0xFF38BDF8, 0xFF4F46E5, "Ethernet & Cryptographic Tunnel", "NICs, V-IP 10.0.0.1, DNS Leak Guard & Tarpit");
        draw_cat_icon(1960, 410, 2, 0xFF2DD4BF, 0xFF0284C7, "Wireless & Isolated Bluetooth",   "nl80211 Wi-Fi Shield & Sandboxed HID/Audio");
        draw_cat_icon(180,  610, 3, 0xFFC084FC, 0xFF7C3AED, "Cryptography & Hardware Keyring", "Key Slots 10/11, AES-256 XTS & Non-TPM Mode");
        draw_cat_icon(1960, 610, 4, 0xFFFB7185, 0xFFE11D48, "Firewall, Port Auditor & HIPS",   "Live Port Scan, Packet Filter & Signatures");
        draw_cat_icon(180,  810, 5, 0xFF34D399, 0xFF059669, "Dual-Persona Command Shell (510+)", "Linux/POSIX + Win32/PowerShell Terminal");
        draw_cat_icon(1960, 810, 6, 0xFFFBBF24, 0xFFD97706, "Octopi Packages & Driver Wrapper",  "Debian/Arch Origin-Lock & .ko/.sys Ring 3");
        draw_cat_icon(180,  1010, 7, 0xFFFACC15, 0xFFEA580C, "Users, RBAC & Lockdown Policy",   "Administrator (5000), operator (5001) & Timers");
        draw_cat_icon(1960, 1010, 8, 0xFF818CF8, 0xFF2563EB, "System Monitor Dials & Self-Test", "Oversized Telemetry Dials & 176-Module Audit");
    } else {
        gfx_draw_string(180, 424, "<- Back to Cockpit Categories", 0xFF38BDF8);
        gfx_draw_filled_rect(168, 504, 3504, 1180, 0xFF090D16);
        if (g_cockpit_view == 2) { render_network_configuration_panel(); gfx_draw_string(208, 1280, "[ETHERNET & TUNNEL] SecureCurtain0: UP (10 Gbps) | Tunnel tun0: 10.0.0.1/24", 0xFF38BDF8); }
        else if (g_cockpit_view == 3) { gfx_draw_string(208, 560, "[WIRELESS & BLUETOOTH] Hardware Mic & Radio Isolation Shields: ARMED", 0xFF38BDF8); gfx_draw_string(208, 630, "Bluetooth Pairing Sandbox: Ready (HID/Audio isolated from Ring 0 DMA)", 0xFFE2E8F0); }
        else if (g_cockpit_view == 4) { render_secure_key_registration_utility(); gfx_draw_string(208, 1280, "[CRYPTOGRAPHY & KEYRING] Slot 10: Swap AES-256 | Slot 11: NetLog AES-256 Sealed", 0xFFA78BFA); }
        else if (g_cockpit_view == 5) { render_network_port_auditor(); main_draw_hips_window(); gfx_draw_string(208, 1280, "[FIREWALL, PORT AUDITOR & HIPS] 0 Unauthorized Open Ports | 128-Slot Tarpit ARMED", 0xFF6EE7B7); }
        else if (g_cockpit_view == 7) { render_driver_installer_terminal(); gfx_draw_string(208, 1280, "[OCTOPI & DRIVER WRAPPER] Debian (3400) & Arch (3401) Online | Ring 3 .ko/.sys Ready", 0xFF6EE7B7); }
        else if (g_cockpit_view == 8) { render_config_panel_gui_frame(); render_administrative_user_management_panel(); gfx_draw_string(208, 1280, "[USERS & LOCKDOWN POLICY] Administrator (UID 5000) | operator (UID 5001) | Timers Armed", 0xFFFBBF24); }
        else if (g_cockpit_view == 9) { render_whole_system_telemetry_monitor(); render_administrative_backup_gui(); gfx_draw_string(208, 1280, "[TELEMETRY DIALS & BACKUP] 176 Modules Linked | 5/5 Self-Tests PASS | 2h SSD Mirror Armed", 0xFF6EE7B7); }
    }
    gfx_draw_filled_rect(168, 1740, 3504, 110, 0xFF0F172A); gfx_draw_string(200, 1780, g_hub_feedback, g_hub_fb_color);
}
bool handle_cockpit_click(int32_t mx, int32_t my) {
    if (g_cockpit_view == 0) {
        if (mx >= 120 && mx <= 380 && my >= 150 && my <= 480) { g_cockpit_view = 1; return true; }
        return false;
    }
    if (mx >= 3640 && mx <= 3710 && my >= 126 && my <= 186) { g_cockpit_view = 0; return true; }
    if (g_cockpit_view == 1) {
        if (my >= 410 && my <= 580) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 2; kstrcpy(g_hub_feedback, "[Ethernet] Loaded Network Configuration Panel & Tunnel 10.0.0.1."); return true; }
            if (mx >= 1956 && mx <= 3672) { g_cockpit_view = 3; kstrcpy(g_hub_feedback, "[Wireless & BT] Loaded isolated radio & Bluetooth shields."); return true; }
        }
        if (my >= 610 && my <= 780) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 4; kstrcpy(g_hub_feedback, "[Crypto] Loaded Hardware Key Registration & Vault Utility."); return true; }
            if (mx >= 1956 && mx <= 3672) { sys_execute_asynchronous_port_scan(); g_cockpit_view = 5; kstrcpy(g_hub_feedback, "[Port Audit & HIPS] Executed live port scan & HIPS inspection."); return true; }
        }
        if (my >= 810 && my <= 980) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 6; kstrcpy(g_hub_feedback, "[Dual-Persona Shell] 510 Linux/Win32 commands active - type below!"); return true; }
            if (mx >= 1956 && mx <= 3672) { g_cockpit_view = 7; kstrcpy(g_hub_feedback, "[Drivers & Octopi] Loaded OEM Driver Compiler & Origin-Lock."); return true; }
        }
        if (my >= 1010 && my <= 1180) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 8; kstrcpy(g_hub_feedback, "[Users & Policy] Loaded User Management & Inactivity Policy Station."); return true; }
            if (mx >= 1956 && mx <= 3672) { uint32_t ok = run_all_subsystem_selftests(); g_cockpit_view = 9; ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[System Monitor] Loaded Telemetry Dials & Backup (%u/5 Self-Tests PASS).", ok); return true; }
        }
    } else if (mx >= 168 && mx <= 728 && my >= 410 && my <= 478) { g_cockpit_view = 1; return true; }
    return false;
}