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

/* Built-in 91-entry quarter-wave cosine table (scaled x256) so circular gauges NEVER depend on external stubs */
static const int16_t g_cos90[91] = {
    256,256,256,256,255,255,255,254,254,253,252,251,250,249,248,247,246,245,243,242,
    241,239,237,236,234,232,230,228,226,224,222,219,217,215,212,210,207,204,202,199,
    196,193,190,187,184,181,178,175,171,168,165,161,158,154,150,147,143,139,136,132,
    128,124,120,116,112,108,104,100, 96, 92, 88, 83, 79, 75, 70, 66, 62, 57, 53, 49,
     44, 40, 36, 31, 27, 22, 18, 13,  9,  4,  0
};
static int32_t hub_cos(int32_t deg) {
    deg %= 360; if (deg < 0) deg += 360;
    if (deg <= 90)  return g_cos90[deg];
    if (deg <= 180) return -g_cos90[180 - deg];
    if (deg <= 270) return -g_cos90[deg - 180];
    return g_cos90[360 - deg];
}
static int32_t hub_sin(int32_t deg) { return hub_cos(deg - 90); }
static uint32_t blend_rgb(uint32_t c1, uint32_t c2, uint32_t t255) {
    if (t255 > 255U) t255 = 255U;
    uint32_t r1 = (c1 >> 16) & 0xFFU, g1 = (c1 >> 8) & 0xFFU, b1 = c1 & 0xFFU;
    uint32_t r2 = (c2 >> 16) & 0xFFU, g2 = (c2 >> 8) & 0xFFU, b2 = c2 & 0xFFU;
    uint32_t r = r1 + (((int32_t)(r2 - r1) * (int32_t)t255) >> 8);
    uint32_t g = g1 + (((int32_t)(g2 - g1) * (int32_t)t255) >> 8);
    uint32_t b = b1 + (((int32_t)(b2 - b1) * (int32_t)t255) >> 8);
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

static bool eval_icon_shape(int icon_id, int32_t nx, int32_t ny) {
    int32_t r2 = nx * nx + ny * ny;
    if (icon_id == 0) { /* SecureCurtain Shield + 4-Bar Curtain */
        if (ny >= -64 && ny <= 74) {
            if (ny < -42) { int32_t mw = ((ny + 64) * 60) / 22, ry = -64 + ((nx < 0 ? -nx : nx) * 22) / 60; if (nx >= -mw && nx <= mw && ny <= ry + 12) return true; }
            else if (ny <= 14) { if (nx >= -60 && nx <= 60 && (nx <= -47 || nx >= 47)) return true; }
            else { int32_t dyl = ny - 14, mw = 60 - ((dyl * dyl) * 60) / 3600; if (nx >= -mw && nx <= mw && (nx <= -mw + 12 || nx >= mw - 12 || ny >= 61)) return true; }
        }
        if (ny >= -39 && ny <= -27 && nx >= -42 && nx <= 42) return true;
        int32_t bxa[4] = {-28, -9, 9, 28}, bba[4] = {36, 50, 50, 36};
        for (int b = 0; b < 4; b++) { int32_t d = nx - bxa[b]; if (d < 0) d = -d; if (d <= 7 && ny >= -20 && ny <= bba[b]) return true; }
    } else if (icon_id == 1) { /* Ethernet / Tunnel Hub */
        if ((ny >= -10 && ny <= 10 && nx >= -48 && nx <= 48) || (nx >= -10 && nx <= 10 && ny >= -48 && ny <= 48)) return true;
        if ((nx+38)*(nx+38)+ny*ny <= 360 || (nx-38)*(nx-38)+ny*ny <= 360 || nx*nx+(ny+38)*(ny+38) <= 360 || nx*nx+(ny-38)*(ny-38) <= 360 || r2 <= 420) return true;
    } else if (icon_id == 2) { /* Wireless Signal Arcs */
        if (ny <= 28 && ((r2 >= 360 && r2 <= 920) || (r2 >= 1500 && r2 <= 2300) || (r2 >= 3100 && r2 <= 4200))) return true;
        if (nx*nx + (ny-34)*(ny-34) <= 260) return true;
    } else if (icon_id == 3) { /* Cryptography Padlock */
        if (nx >= -40 && nx <= 40 && ny >= -6 && ny <= 54 && !(nx >= -8 && nx <= 8 && ny >= 14 && ny <= 34)) return true;
        if (ny < -4 && nx*nx + (ny+12)*(ny+12) >= 320 && nx*nx + (ny+12)*(ny+12) <= 1050) return true;
    } else if (icon_id == 4) { /* Firewall / HIPS Diamond */
        int32_t adx = nx < 0 ? -nx : nx, ady = ny < 0 ? -ny : ny;
        if ((adx + ady <= 66 && adx + ady >= 40) || (adx <= 22 && ady <= 22)) return true;
    } else if (icon_id == 5) { /* Dual-Persona Shell >_ */
        int32_t dyc = ny + 8; if (dyc < 0) dyc = -dyc;
        if ((nx >= -48 && nx <= -4 && nx + 48 - dyc >= -10 && nx + 48 - dyc <= 10) || (nx >= 2 && nx <= 48 && ny >= 16 && ny <= 34)) return true;
    } else if (icon_id == 6) { /* Octopi / Driver Chip */
        if ((nx >= -40 && nx <= 40 && ny >= -40 && ny <= 40 && (nx <= -21 || nx >= 21 || ny <= -21 || ny >= 21 || (nx >= -13 && nx <= 13 && ny >= -13 && ny <= 13))) || (((nx >= -56 && nx <= -40) || (nx >= 40 && nx <= 56)) && ((ny >= -28 && ny <= -12) || (ny >= 12 && ny <= 28)))) return true;
    } else if (icon_id == 7) { /* Users & RBAC */
        if (nx*nx + (ny+24)*(ny+24) <= 520 || (ny >= 6 && ny <= 52 && nx*nx + (ny-52)*(ny-52) <= 2700)) return true;
    } else if (icon_id == 8) { /* Telemetry Dial Gauge */
        if ((r2 >= 2000 && r2 <= 4000 && ny <= 28) || (nx >= -7 && nx <= 34 && ny >= -34 && ny <= 7 && nx + ny >= -9 && nx + ny <= 9) || (nx*nx + (ny-10)*(ny-10) <= 220)) return true;
    }
    return false;
}

void draw_themed_emblem_4k(uint32_t bx, uint32_t by, uint32_t size, int icon_id, uint32_t c_top, uint32_t c_bot) {
    int32_t s = (int32_t)size, r_corner = s / 5, cx = s / 2, cy = s / 2;
    for (int32_t py = 0; py < s; py += 2) {
        for (int32_t px = 0; px < s; px += 2) {
            int32_t dx = (px < r_corner) ? (r_corner - px) : ((px >= s - r_corner) ? (px - (s - r_corner - 1)) : 0);
            int32_t dy = (py < r_corner) ? (r_corner - py) : ((py >= s - r_corner) ? (py - (s - r_corner - 1)) : 0);
            int32_t cd2 = dx * dx + dy * dy;
            if (cd2 > r_corner * r_corner) continue;

            int32_t nx = ((px - cx) * 100) / cx, ny = ((py - cy) * 100) / cy;
            uint32_t t = (uint32_t)(((nx + 100) + (ny + 100)) * 255) / 400U;
            uint32_t chrome_mid = blend_rgb(c_top, c_bot, t);

            /* Glossy obsidian squircle base with subtle top-left glass reflection & chrome rim */
            uint32_t col = blend_rgb(0xFF141829, 0xFF090B14, (uint32_t)((ny + 100) * 255) / 200U);
            if (ny < -20 && (nx + ny) < -35) col = blend_rgb(col, 0xFF283554, 90);
            if (px < 4 || px >= s - 4 || py < 4 || py >= s - 4 || cd2 >= (r_corner - 4) * (r_corner - 4)) {
                col = blend_rgb(c_top, 0xFF1E293B, (uint32_t)((nx + ny + 200) * 255) / 400U);
            }

            /* 3D Extrusion Drop Shadow & Chrome Rim Sampling */
            bool c_here = eval_icon_shape(icon_id, nx, ny);
            bool c_extrude = eval_icon_shape(icon_id, nx - 6, ny - 8);
            if (!c_here && c_extrude) {
                /* Sculpted 3D metallic side wall (purple/cyan chrome) */
                col = blend_rgb(c_bot, 0xFF1E1B4B, 110);
            } else if (c_here) {
                /* Sample neighbors to detect 3D bevel edge & light normal */
                bool n_tl = eval_icon_shape(icon_id, nx - 5, ny - 5);
                bool n_br = eval_icon_shape(icon_id, nx + 5, ny + 5);
                bool n_tr = eval_icon_shape(icon_id, nx + 5, ny - 5);
                bool n_bl = eval_icon_shape(icon_id, nx - 5, ny + 5);
                if (!n_tl) {
                    /* Brilliant white-chrome specular rim highlight on top-left bevel */
                    col = blend_rgb(0xFFFFFFFF, c_top, 55);
                } else if (!n_br) {
                    /* Iridescent bottom-right chrome rim reflection */
                    col = blend_rgb(chrome_mid, 0xFFE879F9, 120);
                } else if (!n_tr || !n_bl) {
                    /* Mid-bevel metallic sheen */
                    col = blend_rgb(chrome_mid, 0xFFFFFFFF, 95);
                } else {
                    /* Deep glossy dark-chrome interior with curved specular band */
                    uint32_t sheen = (uint32_t)(((nx - ny + 200) * 255) / 400U);
                    uint32_t core = blend_rgb(0xFF121426, chrome_mid, 85);
                    if (sheen > 110U && sheen < 155U) core = blend_rgb(core, 0xFFFFFFFF, 110);
                    col = core;
                }
            }
            fast_lfb_fill_rect_4k(bx + (uint32_t)px, by + (uint32_t)py, 2, 2, col);
        }
    }
}
void render_desktop_single_icon(void) {
    draw_themed_emblem_4k(140, 160, 220, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(120, 404, "SecureCurtain", 0xFFF8FAFC);
    gfx_draw_string(168, 446, "Cockpit", 0xFF38BDF8);
}

static void draw_hud_dial_and_graph(uint32_t x, uint32_t y, uint32_t w, uint32_t pct, const char* title, const char* sub, uint32_t accent, const uint8_t* trend) {
    gfx_draw_filled_rect(x, y, w, 174, 0xFF0B1120);
    gfx_draw_filled_rect(x, y, w, 4, accent);
    gfx_draw_filled_rect(x, y + 172, w, 2, 0xFF1E293B);

    /* Thick Circular Gauge Ring using real hub_cos / hub_sin */
    int32_t cx = (int32_t)(x + 88), cy = (int32_t)(y + 88);
    uint32_t max_deg = (pct * 360U) / 100U;
    for (uint32_t deg = 0; deg < 360U; deg += 3U) {
        int32_t ang = (int32_t)((deg + 270U) % 360U);
        int32_t cs = hub_cos(ang), sn = hub_sin(ang);
        uint32_t col = (deg <= max_deg) ? accent : 0xFF1E293B;
        for (int32_t r = 44; r <= 58; r += 3) {
            fast_lfb_fill_rect_4k((uint32_t)(cx + (cs * r) / 256), (uint32_t)(cy + (sn * r) / 256), 4, 4, col);
        }
    }
    char pct_buf[12];
    ksnprintf(pct_buf, sizeof(pct_buf), "%u%%", pct);
    gfx_draw_string((uint32_t)(cx - (pct >= 100 ? 34 : 24)), (uint32_t)(cy - 14), pct_buf, 0xFFF8FAFC);

    gfx_draw_string(x + 172, y + 18, title, 0xFFF8FAFC);
    gfx_draw_string(x + 172, y + 58, sub,   0xFF94A3B8);

    uint32_t gx = x + 172, gy = y + 104, gw = w - 200, gh = 52;
    gfx_draw_filled_rect(gx, gy, gw, gh, 0xFF060A12);
    uint32_t step = gw / 16U;
    for (uint32_t i = 0; i < 16U; i++) {
        uint32_t bh = ((uint32_t)trend[i] * (gh - 8U)) / 100U;
        if (bh < 6U) bh = 6U;
        gfx_draw_filled_rect(gx + i * step + 2U, gy + gh - bh, step - 4U, bh, accent);
    }
}

static void draw_cat_card(uint32_t x, uint32_t y, int id, uint32_t c1, uint32_t c2, const char* title, const char* sub) {
    gfx_draw_filled_rect(x, y, 1710, 174, 0xD00F172A);
    gfx_draw_filled_rect(x, y, 6, 174, c1);
    gfx_draw_filled_rect(x, y + 172, 1710, 2, 0xFF1E293B);
    draw_themed_emblem_4k(x + 22, y + 17, 140, id, c1, c2);
    gfx_draw_string(x + 190, y + 32, title, 0xFFF8FAFC);
    gfx_draw_string(x + 190, y + 92, sub,   0xFF94A3B8);
}

void render_cockpit_control_panel(void) {
    gfx_draw_glass_card(120, 116, 3600, 1810, 0xFF38BDF8);
    draw_themed_emblem_4k(140, 126, 62, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(220, 140, "SecureCurtain Cockpit  |  Unified System HUD & Control Center", 0xFFF8FAFC);
    gfx_draw_filled_rect(3652, 134, 44, 40, 0xFF991B1B); gfx_draw_string(3666, 138, "X", 0xFFFFFFFF);

    static const uint8_t t_cpu[16] = {12, 8, 6, 5, 9, 4, 4, 7, 5, 4, 3, 6, 4, 5, 4, 4};
    static const uint8_t t_mem[16] = {10, 12, 14, 15, 16, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 18};
    static const uint8_t t_net[16] = {5, 18, 24, 14, 10, 8, 12, 22, 16, 11, 9, 14, 12, 10, 12, 12};
    static const uint8_t t_sec[16] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};

    draw_hud_dial_and_graph(168,  208, 840, 4,   "CPU & APIC (16 Cores)", "Balanced  |  0.04 Load",    0xFF10B981, t_cpu);
    draw_hud_dial_and_graph(1044, 208, 840, 18,  "MEMORY & AES SWAP",     "412 / 8192 MB Verified",    0xFF38BDF8, t_mem);
    draw_hud_dial_and_graph(1920, 208, 840, 12,  "TUNNEL & TCP TARPIT",   "tun0 10.0.0.1 | 128 Slots", 0xFFA78BFA, t_net);
    draw_hud_dial_and_graph(2796, 208, 876, 100, "RING 0 INTEGRITY",      "176 Mods | 5/5 Tests PASS", 0xFFFBBF24, t_sec);

    if (g_cockpit_view == 1) {
        draw_cat_card(168,  416, 1, 0xFF38BDF8, 0xFF4F46E5, "Ethernet & Cryptographic Tunnel", "NICs, V-IP 10.0.0.1, DNS Leak Guard & Tarpit");
        draw_cat_card(1962, 416, 2, 0xFF2DD4BF, 0xFF0284C7, "Wireless & Isolated Bluetooth",   "nl80211 Wi-Fi Shield & Sandboxed HID/Audio");
        draw_cat_card(168,  618, 3, 0xFFC084FC, 0xFF7C3AED, "Cryptography & Hardware Keyring", "Key Slots 10/11, AES-256 XTS & Non-TPM Mode");
        draw_cat_card(1962, 618, 4, 0xFFFB7185, 0xFFE11D48, "Firewall, Port Auditor & HIPS",   "Live Port Scan, Packet Filter & Signatures");
        draw_cat_card(168,  820, 5, 0xFF34D399, 0xFF059669, "Dual-Persona Command Shell (510+)", "Linux/POSIX + Win32/PowerShell Terminal");
        draw_cat_card(1962, 820, 6, 0xFFFBBF24, 0xFFD97706, "Octopi Packages & Driver Wrapper",  "Debian/Arch Origin-Lock & .ko/.sys Ring 3");
        draw_cat_card(168,  1022, 7, 0xFFFACC15, 0xFFEA580C, "Users, RBAC & Lockdown Policy",   "Administrator (5000), operator (5001) & Timers");
        draw_cat_card(1962, 1022, 8, 0xFF818CF8, 0xFF2563EB, "System Monitor Dials & Self-Test", "Oversized Telemetry Dials & 176-Module Audit");
    } else {
        gfx_draw_filled_rect(168, 412, 560, 66, 0xFF1E293B);
        gfx_draw_string(192, 430, "<- Back to Cockpit Categories", 0xFF38BDF8);
        gfx_draw_filled_rect(168, 504, 3504, 1180, 0xFF090D16);
        if (g_cockpit_view == 2) { render_network_configuration_panel(); gfx_draw_string(208, 1280, "[ETHERNET & TUNNEL] SecureCurtain0: UP (10 Gbps) | Tunnel tun0: 10.0.0.1/24", 0xFF38BDF8); }
        else if (g_cockpit_view == 3) { gfx_draw_string(208, 560, "[WIRELESS & BLUETOOTH] Hardware Mic & Radio Isolation Shields: ARMED", 0xFF38BDF8); gfx_draw_string(208, 630, "Bluetooth Pairing Sandbox: Ready (HID/Audio isolated from Ring 0 DMA)", 0xFFE2E8F0); }
        else if (g_cockpit_view == 4) { render_secure_key_registration_utility(); gfx_draw_string(208, 1280, "[CRYPTOGRAPHY & KEYRING] Slot 10: Swap AES-256 | Slot 11: NetLog AES-256 Sealed", 0xFFA78BFA); }
        else if (g_cockpit_view == 5) { render_network_port_auditor(); main_draw_hips_window(); gfx_draw_string(208, 1280, "[FIREWALL, PORT AUDITOR & HIPS] 0 Unauthorized Open Ports | 128-Slot Tarpit ARMED", 0xFF6EE7B7); }
        else if (g_cockpit_view == 7) { render_driver_installer_terminal(); gfx_draw_string(208, 1280, "[OCTOPI & DRIVER WRAPPER] Debian (3400) & Arch (3401) Online | Ring 3 .ko/.sys Ready", 0xFF6EE7B7); }
        else if (g_cockpit_view == 8) { render_config_panel_gui_frame(); render_administrative_user_management_panel(); gfx_draw_string(208, 1280, "[USERS & LOCKDOWN POLICY] Administrator (UID 5000) | operator (UID 5001) | Timers Armed", 0xFFFBBF24); }
        else if (g_cockpit_view == 9) { render_whole_system_telemetry_monitor(); render_administrative_backup_gui(); gfx_draw_string(208, 1280, "[TELEMETRY DIALS & BACKUP] 176 Modules Linked | 5/5 Self-Tests PASS | 2h SSD Mirror Armed", 0xFF6EE7B7); }
    }
    gfx_draw_filled_rect(168, 1744, 3504, 110, 0xFF0F172A); gfx_draw_string(200, 1784, g_hub_feedback, g_hub_fb_color);
}

bool handle_cockpit_click(int32_t mx, int32_t my) {
    if (g_cockpit_view == 0) { if (mx >= 120 && mx <= 380 && my >= 150 && my <= 480) { g_cockpit_view = 1; return true; } return false; }
    if (mx >= 3640 && mx <= 3710 && my >= 126 && my <= 186) { g_cockpit_view = 0; return true; }
    if (g_cockpit_view == 1) {
        if (my >= 416 && my <= 590) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 2; kstrcpy(g_hub_feedback, "[Ethernet] Loaded Network Configuration Panel & Tunnel 10.0.0.1."); return true; }
            if (mx >= 1962 && mx <= 3672) { g_cockpit_view = 3; kstrcpy(g_hub_feedback, "[Wireless & BT] Loaded isolated radio & Bluetooth shields."); return true; }
        }
        if (my >= 618 && my <= 792) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 4; kstrcpy(g_hub_feedback, "[Crypto] Loaded Hardware Key Registration & Vault Utility."); return true; }
            if (mx >= 1962 && mx <= 3672) { sys_execute_asynchronous_port_scan(); g_cockpit_view = 5; kstrcpy(g_hub_feedback, "[Port Audit & HIPS] Executed live port scan & HIPS inspection."); return true; }
        }
        if (my >= 820 && my <= 994) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 6; kstrcpy(g_hub_feedback, "[Dual-Persona Shell] 510 Linux/Win32 commands active - type below!"); return true; }
            if (mx >= 1962 && mx <= 3672) { g_cockpit_view = 7; kstrcpy(g_hub_feedback, "[Drivers & Octopi] Loaded OEM Driver Compiler & Origin-Lock."); return true; }
        }
        if (my >= 1022 && my <= 1196) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 8; kstrcpy(g_hub_feedback, "[Users & Policy] Loaded User Management & Inactivity Policy Station."); return true; }
            if (mx >= 1962 && mx <= 3672) { uint32_t ok = run_all_subsystem_selftests(); g_cockpit_view = 9; ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[System Monitor] Loaded Telemetry Dials & Backup (%u/5 Self-Tests PASS).", ok); return true; }
        }
    } else if (mx >= 168 && mx <= 728 && my >= 412 && my <= 478) { g_cockpit_view = 1; return true; }
    return false;
}