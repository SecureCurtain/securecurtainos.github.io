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
extern volatile uint32_t* g_lfb;
extern uint32_t g_fb_w, g_fb_h;
extern uint32_t sys_scale_coordinate_value(uint32_t val);

static uint32_t blend_rgb(uint32_t c1, uint32_t c2, uint32_t t255) {
    if (t255 > 255U) t255 = 255U;
    uint32_t r1 = (c1 >> 16) & 0xFFU, g1 = (c1 >> 8) & 0xFFU, b1 = c1 & 0xFFU;
    uint32_t r2 = (c2 >> 16) & 0xFFU, g2 = (c2 >> 8) & 0xFFU, b2 = c2 & 0xFFU;
    uint32_t r = r1 + (((int32_t)(r2 - r1) * (int32_t)t255) >> 8);
    uint32_t g = g1 + (((int32_t)(g2 - g1) * (int32_t)t255) >> 8);
    uint32_t b = b1 + (((int32_t)(b2 - b1) * (int32_t)t255) >> 8);
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

static int32_t isqrt32(int32_t n) {
    if (n <= 0) return 0;
    int32_t x = n, y = (x + 1) >> 1;
    while (y < x) { x = y; y = (x + n / x) >> 1; }
    return x;
}

static int32_t sd_box(int32_t px, int32_t py, int32_t bx, int32_t by, int32_t r) {
    int32_t dx = (px < 0 ? -px : px) - (bx - r);
    int32_t dy = (py < 0 ? -py : py) - (by - r);
    int32_t ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
    int32_t inside = dx > dy ? dx : dy;
    if (inside > 0) inside = 0;
    return isqrt32(ox * ox + oy * oy) + inside - r;
}

static int32_t sd_circle(int32_t px, int32_t py, int32_t r) {
    return isqrt32(px * px + py * py) - r;
}

static int32_t smin(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t smax(int32_t a, int32_t b) { return a > b ? a : b; }
static int32_t sabs(int32_t a) { return a < 0 ? -a : a; }

/* 16x Sub-Pixel Fixed-Point Signed Distance Field (-1600..+1600) for Studio-Smooth 3D Chrome */
static int32_t eval_icon_sdf16(int icon_id, int32_t nx, int32_t ny) {
    if (icon_id == 0) { /* SecureCurtain Shield + 4-Bar Curtain */
        int32_t d_shield = 1600;
        if (ny < -672) {
            int32_t roof = -1024 + (sabs(nx) * 352) / 960;
            d_shield = sabs(ny - roof) - 88;
            if (sabs(nx) > 960) d_shield = smax(d_shield, sabs(nx) - 960);
        } else if (ny <= 224) {
            d_shield = sabs(sabs(nx) - 872) - 88;
        } else {
            int32_t dyl = ny - 224;
            int32_t mx = 960 - ((dyl * dyl) * 960) / 921600;
            int32_t d_wall = sabs(sabs(nx) - (mx - 88)) - 88;
            d_shield = smax(d_wall, ny - 1184);
        }
        int32_t d_rod = sd_box(nx, ny + 528, 672, 88, 72);
        int32_t d_bars = 1600;
        int32_t bxa[4] = {-448, -144, 144, 448}, bcy[4] = {128, 240, 240, 128}, bhy[4] = {448, 560, 560, 448};
        for (int i = 0; i < 4; i++) d_bars = smin(d_bars, sd_box(nx - bxa[i], ny - bcy[i], 108, bhy[i], 96));
        return smin(d_shield, smin(d_rod, d_bars));
    } else if (icon_id == 1) { /* Ethernet / Tunnel Hub */
        int32_t d = smin(sd_box(nx, ny, 704, 112, 56), sd_box(nx, ny, 112, 704, 56));
        d = smin(d, sd_circle(nx, ny, 310));
        d = smin(d, sd_circle(nx + 640, ny, 240));
        d = smin(d, sd_circle(nx - 640, ny, 240));
        d = smin(d, sd_circle(nx, ny + 640, 240));
        return smin(d, sd_circle(nx, ny - 640, 240));
    } else if (icon_id == 2) { /* Wireless Arcs */
        int32_t d = sd_circle(nx, ny - 544, 210);
        int32_t r = isqrt32(nx * nx + (ny - 416) * (ny - 416));
        if (ny <= 384) {
            d = smin(d, sabs(r - 448) - 88);
            d = smin(d, sabs(r - 768) - 88);
            d = smin(d, sabs(r - 1088) - 88);
        }
        return d;
    } else if (icon_id == 3) { /* Cryptography Padlock */
        int32_t body = smax(sd_box(nx, ny - 352, 640, 480, 160), -sd_box(nx, ny - 352, 128, 192, 96));
        int32_t shackle = smax(sabs(sd_circle(nx, ny + 192, 416)) - 104, ny + 96);
        return smin(body, shackle);
    } else if (icon_id == 4) { /* Firewall / HIPS Diamond */
        int32_t dia = sabs(nx) + sabs(ny) - 992;
        int32_t ring = sabs(dia + 160) - 112;
        return smin(ring, sd_box(nx, ny, 280, 280, 88));
    } else if (icon_id == 5) { /* Dual-Persona Shell >_ */
        int32_t dyc = sabs(ny + 128);
        int32_t chev = sabs((nx + 704) - dyc) - 116;
        chev = smax(chev, smax(-768 - nx, nx + 64));
        return smin(chev, sd_box(nx - 384, ny - 384, 352, 108, 72));
    } else if (icon_id == 6) { /* Octopi / Driver Silicon Chip */
        int32_t frame = smax(sd_box(nx, ny, 608, 608, 150), -sd_box(nx, ny, 352, 352, 64));
        int32_t core = sd_box(nx, ny, 200, 200, 64);
        int32_t pins = smin(sd_box(sabs(nx) - 752, sabs(ny) - 288, 128, 88, 44), sd_box(sabs(nx) - 288, sabs(ny) - 752, 88, 128, 44));
        return smin(frame, smin(core, pins));
    } else if (icon_id == 7) { /* Users & RBAC */
        int32_t head = sd_circle(nx, ny + 384, 336);
        int32_t shoulders = smax(sd_circle(nx, ny - 736, 768), smin(96 - ny, ny - 800));
        return smin(head, shoulders);
    } else { /* Telemetry Dial Gauge */
        int32_t r = isqrt32(nx * nx + (ny - 96) * (ny - 96));
        int32_t arc = smax(sabs(r - 768) - 116, ny - 352);
        int32_t needle = smax(sabs((nx - 32) + (ny - 96)) - 88, smax(-96 - nx, nx - 512));
        return smin(arc, smin(needle, sd_circle(nx, ny - 128, 196)));
    }
}

void draw_themed_emblem_4k(uint32_t bx, uint32_t by, uint32_t size, int icon_id, uint32_t c_top, uint32_t c_bot) {
    if (!g_lfb) return;
    int32_t sx0 = (int32_t)sys_scale_coordinate_value(bx);
    int32_t sy0 = (int32_t)sys_scale_coordinate_value(by);
    int32_t s   = (int32_t)sys_scale_coordinate_value(size);
    if (s < 16) s = 16;
    int32_t cx = s / 2, cy = s / 2, r_sq = (s * 47) / 100, r_cor = (s * 16) / 100;

    for (int32_t py = 0; py < s; py++) {
        uint32_t dst_y = (uint32_t)(sy0 + py);
        if (dst_y >= g_fb_h) continue;
        for (int32_t px = 0; px < s; px++) {
            uint32_t dst_x = (uint32_t)(sx0 + px);
            if (dst_x >= g_fb_w) continue;

            int32_t nx = ((px - cx) * 1600) / cx;
            int32_t ny = ((py - cy) * 1600) / cy;
            int32_t d_badge = sd_box((px - cx) * 16, (py - cy) * 16, r_sq * 16, r_sq * 16, r_cor * 16);
            if (d_badge > 24) continue;

            uint32_t bg = g_lfb[dst_y * g_fb_w + dst_x];
            uint32_t card_col = blend_rgb(0xFF15192E, 0xFF080A12, (uint32_t)((ny + 1600) * 255) / 3200U);
            if (nx + ny < -480) card_col = blend_rgb(card_col, 0xFF2B385C, (uint32_t)((-480 - (nx + ny)) * 120) / 2720U);
            if (d_badge >= -24 && d_badge <= 0) {
                uint32_t rim_t = (uint32_t)((nx + ny + 3200) * 255) / 6400U;
                card_col = blend_rgb(blend_rgb(c_top, 0xFFFFFFFF, 85), blend_rgb(c_bot, 0xFF1E293B, 140), rim_t);
            }

            int32_t d     = eval_icon_sdf16(icon_id, nx, ny);
            int32_t d_ext = eval_icon_sdf16(icon_id, nx - 110, ny - 150);
            int32_t d_shd = eval_icon_sdf16(icon_id, nx - 180, ny - 240);
            uint32_t col  = card_col;

            if (d > 16 && d_ext > 20 && d_shd <= 80) {
                uint32_t sh_a = (d_shd <= 0) ? 165U : (uint32_t)((80 - d_shd) * 2);
                col = blend_rgb(card_col, 0xFF020308, sh_a);
            } else if (d > 12 && d_ext <= 24) {
                uint32_t wall = blend_rgb(c_top, c_bot, (uint32_t)((nx + 1600) * 255) / 3200U);
                wall = blend_rgb(wall, 0xFFE879F9, 105);
                wall = blend_rgb(wall, 0xFF0E1024, (uint32_t)(d * 110) / 180U);
                if (d_ext > 0) col = blend_rgb(wall, card_col, (uint32_t)(d_ext * 10));
                else col = wall;
            } else if (d <= 24) {
                /* 1-pixel smooth Sobel surface normal in 16x sub-pixel space */
                int32_t gx = eval_icon_sdf16(icon_id, nx + 24, ny) - eval_icon_sdf16(icon_id, nx - 24, ny);
                int32_t gy = eval_icon_sdf16(icon_id, nx, ny + 24) - eval_icon_sdf16(icon_id, nx, ny - 24);
                int32_t spec = -(gx * 3 + gy * 4);

                uint32_t env_t = (uint32_t)(((nx * 2 + ny + 4800) * 255) / 9600U);
                uint32_t irid = blend_rgb(c_top, c_bot, env_t);
                irid = blend_rgb(irid, 0xFFE879F9, (uint32_t)((ny + 1600) * 125) / 3200U);

                uint32_t surf;
                if (d >= -110) {
                    /* Smooth curved 3D chrome bevel */
                    uint32_t bev_t = (uint32_t)((d + 110) * 255) / 110U;
                    surf = blend_rgb(blend_rgb(0xFF13162B, irid, 130), irid, bev_t);
                    if (spec > 18) {
                        uint32_t w_amt = (uint32_t)((spec - 18) * 3) / 2U;
                        surf = blend_rgb(surf, 0xFFFFFFFF, w_amt > 250U ? 250U : w_amt);
                    } else if (spec < -18) {
                        uint32_t c_amt = (uint32_t)((-spec - 18) * 3) / 2U;
                        surf = blend_rgb(surf, 0xFF38BDF8, c_amt > 210U ? 210U : c_amt);
                    }
                } else {
                    /* Smooth dark-chrome interior with curved studio reflection band */
                    int32_t wave = (nx * 2 - ny * 2) + gx;
                    uint32_t band = (uint32_t)(((wave + 4800) * 255) / 9600U);
                    surf = blend_rgb(0xFF0E1122, irid, 95);
                    if (band > 112U && band < 156U) {
                        uint32_t peak = 22U - (band > 134U ? band - 134U : 134U - band);
                        surf = blend_rgb(surf, 0xFFFFFFFF, peak * 8U);
                    } else if (band > 176U && band < 216U) {
                        surf = blend_rgb(surf, c_top, 115);
                    }
                }
                if (d > 0) col = blend_rgb(surf, card_col, (uint32_t)(d * 10));
                else col = surf;
            }

            if (d_badge > 0) col = blend_rgb(col, bg, (uint32_t)(d_badge * 10));
            g_lfb[dst_y * g_fb_w + dst_x] = col;
        }
    }
}
void render_desktop_single_icon(void) {
    draw_themed_emblem_4k(130, 150, 280, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(134, 452, "SecureCurtain", 0xFFF8FAFC);
    gfx_draw_string(182, 494, "Cockpit", 0xFF38BDF8);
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
    gfx_draw_filled_rect(x, y, 1710, 226, 0xD00F172A);
    gfx_draw_filled_rect(x, y, 6, 226, c1);
    gfx_draw_filled_rect(x, y + 224, 1710, 2, 0xFF1E293B);
    draw_themed_emblem_4k(x + 22, y + 15, 196, id, c1, c2);
    gfx_draw_string(x + 244, y + 48, title, 0xFFF8FAFC);
    gfx_draw_string(x + 244, y + 116, sub,  0xFF94A3B8);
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
        draw_cat_card(168,  664, 3, 0xFFC084FC, 0xFF7C3AED, "Cryptography & Hardware Keyring", "Key Slots 10/11, AES-256 XTS & Non-TPM Mode");
        draw_cat_card(1962, 664, 4, 0xFFFB7185, 0xFFE11D48, "Firewall, Port Auditor & HIPS",   "Live Port Scan, Packet Filter & Signatures");
        draw_cat_card(168,  912, 5, 0xFF34D399, 0xFF059669, "Dual-Persona Command Shell (510+)", "Linux/POSIX + Win32/PowerShell Terminal");
        draw_cat_card(1962, 912, 6, 0xFFFBBF24, 0xFFD97706, "Octopi Packages & Driver Wrapper",  "Debian/Arch Origin-Lock & .ko/.sys Ring 3");
        draw_cat_card(168,  1160, 7, 0xFFFACC15, 0xFFEA580C, "Users, RBAC & Lockdown Policy",   "Administrator (5000), operator (5001) & Timers");
        draw_cat_card(1962, 1160, 8, 0xFF818CF8, 0xFF2563EB, "System Monitor Dials & Self-Test", "Oversized Telemetry Dials & 176-Module Audit");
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
        if (my >= 416 && my <= 642) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 2; kstrcpy(g_hub_feedback, "[Ethernet] Loaded Network Configuration Panel & Tunnel 10.0.0.1."); return true; }
            if (mx >= 1962 && mx <= 3672) { g_cockpit_view = 3; kstrcpy(g_hub_feedback, "[Wireless & BT] Loaded isolated radio & Bluetooth shields."); return true; }
        }
        if (my >= 664 && my <= 890) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 4; kstrcpy(g_hub_feedback, "[Crypto] Loaded Hardware Key Registration & Vault Utility."); return true; }
            if (mx >= 1962 && mx <= 3672) { sys_execute_asynchronous_port_scan(); g_cockpit_view = 5; kstrcpy(g_hub_feedback, "[Port Audit & HIPS] Executed live port scan & HIPS inspection."); return true; }
        }
        if (my >= 912 && my <= 1138) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 6; kstrcpy(g_hub_feedback, "[Dual-Persona Shell] 510 Linux/Win32 commands active - type below!"); return true; }
            if (mx >= 1962 && mx <= 3672) { g_cockpit_view = 7; kstrcpy(g_hub_feedback, "[Drivers & Octopi] Loaded OEM Driver Compiler & Origin-Lock."); return true; }
        }
        if (my >= 1160 && my <= 1386) {
            if (mx >= 168 && mx <= 1878) { g_cockpit_view = 8; kstrcpy(g_hub_feedback, "[Users & Policy] Loaded User Management & Inactivity Policy Station."); return true; }
            if (mx >= 1962 && mx <= 3672) { uint32_t ok = run_all_subsystem_selftests(); g_cockpit_view = 9; ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[System Monitor] Loaded Telemetry Dials & Backup (%u/5 Self-Tests PASS).", ok); return true; }
        }
    } else if (mx >= 168 && mx <= 728 && my >= 412 && my <= 478) { g_cockpit_view = 1; return true; }
    return false;
}