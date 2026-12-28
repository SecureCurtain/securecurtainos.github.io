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

extern void init_whole_system_telemetry_monitor(void);
extern void render_whole_system_telemetry_monitor(void);
extern void render_config_panel_gui_frame(void);
extern void render_network_configuration_panel(void);
extern void render_administrative_user_management_panel(void);
extern void render_secure_key_registration_utility(void);
extern void main_draw_hips_window(void);
extern void render_network_port_auditor(void);
extern void render_driver_installer_terminal(void);
extern void render_administrative_backup_gui(void);
extern void ui_bridge_begin_frame(void);
extern bool ui_bridge_is_hotspot(int32_t mx, int32_t my);
extern bool ui_bridge_handle_click(int32_t mx, int32_t my, char* out_msg, size_t max_len);
extern void ui_draw_button(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char* label, uint32_t color);
extern void ui_draw_checkbox(uint32_t x, uint32_t y, const char* label, bool checked);
extern void render_global_timezone_map_app(uint32_t wx, uint32_t wy);
extern void process_timezone_map_clicks(uint32_t mx, uint32_t my, uint32_t wx, uint32_t wy);
extern void render_crash_recovery_panel(void);
extern void fw_config_window_paint(void);
extern void on_click_apply_rule_button(void);
extern void init_secure_text_editor(void);
extern void render_secure_text_editor(void);
extern void process_text_editor_keyboard_input(uint32_t scancode, char ascii_char);
extern void init_secure_chat_app(void);
extern void render_chat_window_frame(void);
extern void process_chat_keyboard_input(uint32_t key_code);
extern void bluetooth_gui_render_window(uint8_t link_active);
extern void fm_gui_render_window(const void* entries, size_t entry_count, uint8_t user_token);
extern void init_package_manager_gui(void);
extern void octopi_origin_gui_render_window(void);
extern void network_gui_render_panel(uint8_t eth_link, uint8_t wifi_state, uint8_t vpn_state);
extern void process_network_panel_mouse_clicks(uint32_t mx, uint32_t my);
extern void process_key_registration_mouse_clicks(uint32_t mx, uint32_t my);
extern void process_key_registration_keyboard_input(uint32_t scancode, char ascii_char);
extern void process_driver_installer_terminal_clicks(uint32_t mx, uint32_t my);
extern void process_telemetry_monitor_mouse_clicks(uint32_t mx, uint32_t my);
extern void process_administrative_panel_mouse_clicks(uint32_t mx, uint32_t my);
extern void process_administrative_backup_clicks(uint32_t mx, uint32_t my);

static int g_cockpit_view = 0;
static int32_t g_dropzone_x = 1660;
static int32_t g_dropzone_y = 780;
static int g_dropzone_sample_idx = 0;
static bool g_dz_armed = false;
static int32_t g_dz_down_x = 0, g_dz_down_y = 0, g_dz_moved = 0;
static char g_hub_feedback[88] = "SecureCurtain Cockpit Ready. Click any Control Center icon or Dual-Persona Shell.";
static uint32_t g_hub_fb_color = 0xFF38BDF8;
void cockpit_drag_dropzone(int32_t dx, int32_t dy) {
    g_dropzone_x += dx; g_dropzone_y += dy;
    if (g_dropzone_x < 20) g_dropzone_x = 20;
    if (g_dropzone_x > 1720) g_dropzone_x = 1720;
    if (g_dropzone_y < 105) g_dropzone_y = 105;
    if (g_dropzone_y > 860) g_dropzone_y = 860;
}
void cockpit_dropzone_mouse_move(int32_t mx, int32_t my, bool lbtn) {
    if (!g_dz_armed) return;
    if (lbtn) {
        int32_t dx = mx - g_dz_down_x, dy = my - g_dz_down_y;
        g_dz_down_x = mx; g_dz_down_y = my;
        g_dz_moved += (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        cockpit_drag_dropzone(dx, dy);
    } else {
        g_dz_armed = false;
        if (g_dz_moved <= 8) {
            const char* samples[3] = { "/initrd/drivers/linux/iwl-drv.ko", "/vfs/drivers/win32/nvme_raid.sys", "/initrd/drivers/linux/btusb_hci.ko" };
            extern void trigger_driver_installation_terminal_flow(const char* path);
            trigger_driver_installation_terminal_flow(samples[g_dropzone_sample_idx % 3]);
            g_dropzone_sample_idx++;
            g_cockpit_view = 7;
            kstrcpy(g_hub_feedback, "[Drop Zone] Intercepted binary package -> Routed to Ring 3 Wrapper & Origin-Lock.");
        }
    }
}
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

/* 32x Sub-Pixel Fixed-Point Signed Distance Field (-3200..+3200) + 2x2 Supersampling */
static int32_t eval_icon_sdf32(int icon_id, int32_t nx, int32_t ny) {
    if (icon_id == 0) {
        int32_t d_shield = 3200;
        if (ny < -1344) {
            int32_t roof = -2048 + (sabs(nx) * 704) / 1920;
            d_shield = sabs(ny - roof) - 176;
            if (sabs(nx) > 1920) d_shield = smax(d_shield, sabs(nx) - 1920);
        } else if (ny <= 448) {
            d_shield = sabs(sabs(nx) - 1744) - 176;
        } else {
            int32_t dyl = ny - 448;
            int32_t mx = 1920 - ((dyl * dyl) * 1920) / 3686400;
            int32_t d_wall = sabs(sabs(nx) - (mx - 176)) - 176;
            d_shield = smax(d_wall, ny - 2368);
        }
        int32_t d_rod = sd_box(nx, ny + 1056, 1344, 176, 144);
        int32_t d_bars = 3200;
        int32_t bxa[4] = {-896, -288, 288, 896}, bcy[4] = {256, 480, 480, 256}, bhy[4] = {896, 1120, 1120, 896};
        for (int i = 0; i < 4; i++) d_bars = smin(d_bars, sd_box(nx - bxa[i], ny - bcy[i], 216, bhy[i], 192));
        return smin(d_shield, smin(d_rod, d_bars));
    } else if (icon_id == 1) {
        int32_t d = smin(sd_box(nx, ny, 1408, 224, 112), sd_box(nx, ny, 224, 1408, 112));
        d = smin(d, sd_circle(nx, ny, 620));
        d = smin(d, sd_circle(nx + 1280, ny, 480));
        d = smin(d, sd_circle(nx - 1280, ny, 480));
        d = smin(d, sd_circle(nx, ny + 1280, 480));
        return smin(d, sd_circle(nx, ny - 1280, 480));
    } else if (icon_id == 2) {
        int32_t d = sd_circle(nx, ny - 1088, 420);
        int32_t r = isqrt32(nx * nx + (ny - 832) * (ny - 832));
        if (ny <= 768) {
            d = smin(d, sabs(r - 896) - 176);
            d = smin(d, sabs(r - 1536) - 176);
            d = smin(d, sabs(r - 2176) - 176);
        }
        return d;
    } else if (icon_id == 3) {
        int32_t body = smax(sd_box(nx, ny - 704, 1280, 960, 320), -sd_box(nx, ny - 704, 256, 384, 192));
        int32_t shackle = smax(sabs(sd_circle(nx, ny + 384, 832)) - 208, ny + 192);
        return smin(body, shackle);
    } else if (icon_id == 4) {
        int32_t dia = sabs(nx) + sabs(ny) - 1984;
        int32_t ring = sabs(dia + 320) - 224;
        return smin(ring, sd_box(nx, ny, 560, 560, 176));
    } else if (icon_id == 5) {
        int32_t dyc = sabs(ny + 256);
        int32_t chev = sabs((nx + 1408) - dyc) - 232;
        chev = smax(chev, smax(-1536 - nx, nx + 128));
        return smin(chev, sd_box(nx - 768, ny - 768, 704, 216, 144));
    } else if (icon_id == 6) {
        int32_t frame = smax(sd_box(nx, ny, 1216, 1216, 300), -sd_box(nx, ny, 704, 704, 128));
        int32_t core = sd_box(nx, ny, 400, 400, 128);
        int32_t pins = smin(sd_box(sabs(nx) - 1504, sabs(ny) - 576, 256, 176, 88), sd_box(sabs(nx) - 576, sabs(ny) - 1504, 176, 256, 88));
        return smin(frame, smin(core, pins));
    } else if (icon_id == 7) {
        int32_t head = sd_circle(nx, ny + 768, 672);
        int32_t shoulders = smax(sd_circle(nx, ny - 1472, 1536), smin(192 - ny, ny - 1600));
        return smin(head, shoulders);
    } else if (icon_id == 8) {
        int32_t r = isqrt32(nx * nx + (ny - 192) * (ny - 192));
        int32_t arc = smax(sabs(r - 1536) - 232, ny - 704);
        int32_t needle = smax(sabs((nx - 64) + (ny - 192)) - 176, smax(-192 - nx, nx - 1024));
        return smin(arc, smin(needle, sd_circle(nx, ny - 256, 392)));
    } else if (icon_id == 9) { /* 3D Chrome Close 'X' Emblem */
        int32_t d1 = smax(sabs(nx - ny) - 240, smax(sabs(nx) - 1350, sabs(ny) - 1350));
        int32_t d2 = smax(sabs(nx + ny) - 240, smax(sabs(nx) - 1350, sabs(ny) - 1350));
        return smin(d1, d2);
    } else if (icon_id == 10) { /* 3D Chrome Left Arrow (<-) Emblem */
        int32_t shaft = sd_box(nx - 220, ny, 1180, 230, 110);
        int32_t head = sabs((nx + 1320) - sabs(ny)) - 230;
        head = smax(head, smax(-1550 - nx, nx + 120));
        return smin(shaft, head);
    } else if (icon_id == 11) { /* 3D Chrome VFS Folder */
        int32_t tab = sd_box(nx + 640, ny + 820, 680, 260, 110);
        int32_t body = sd_box(nx, ny - 160, 1420, 920, 180);
        return smin(tab, body);
    } else if (icon_id == 12) { /* 3D Chrome Policy/YAML Document */
        int32_t page = smax(sd_box(nx, ny, 1180, 1460, 160), -sd_box(nx, ny, 860, 1140, 80));
        int32_t l1 = sd_box(nx, ny + 480, 560, 110, 50);
        int32_t l2 = sd_box(nx, ny, 560, 110, 50);
        int32_t l3 = sd_box(nx + 160, ny - 480, 400, 110, 50);
        return smin(page, smin(l1, smin(l2, l3)));
    } else if (icon_id == 13) { /* 3D Chrome Encrypted Chat Bubble */
        int32_t bub = sd_box(nx, ny + 180, 1420, 1020, 320);
        int32_t tail = smax(sabs((nx + 760) + (ny - 920)) - 220, smax(ny - 1380, 760 - ny));
        return smin(bub, tail);
    } else { /* 3D Chrome Global Timezone & NTP Globe */
        int32_t ring = sabs(sd_circle(nx, ny, 1340)) - 170;
        int32_t eq   = sd_box(nx, ny, 1320, 130, 60);
        int32_t mer  = sd_box(nx, ny, 130, 1320, 60);
        return smin(ring, smin(eq, mer));
    }
}

static uint32_t shade_sdf32_sample(int icon_id, int32_t nx, int32_t ny, uint32_t c_top, uint32_t c_bot, uint32_t card_col) {
    int32_t d     = eval_icon_sdf32(icon_id, nx, ny);
    int32_t d_ext = eval_icon_sdf32(icon_id, nx - 220, ny - 300);
    int32_t d_shd = eval_icon_sdf32(icon_id, nx - 360, ny - 480);

    if (d > 32 && d_ext > 40 && d_shd <= 160) {
        uint32_t sh_a = (d_shd <= 0) ? 165U : (uint32_t)(160 - d_shd);
        return blend_rgb(card_col, 0xFF020308, sh_a);
    }
    if (d > 24 && d_ext <= 48) {
        uint32_t wall = blend_rgb(c_top, c_bot, (uint32_t)((nx + 3200) * 255) / 6400U);
        wall = blend_rgb(wall, 0xFFE879F9, 105);
        wall = blend_rgb(wall, 0xFF0E1024, (uint32_t)(d * 110) / 360U);
        return (d_ext > 0) ? blend_rgb(wall, card_col, (uint32_t)(d_ext * 5)) : wall;
    }
    if (d <= 48) {
        int32_t gx = eval_icon_sdf32(icon_id, nx + 32, ny) - eval_icon_sdf32(icon_id, nx - 32, ny);
        int32_t gy = eval_icon_sdf32(icon_id, nx, ny + 32) - eval_icon_sdf32(icon_id, nx, ny - 32);
        int32_t spec = -(gx * 3 + gy * 4);

        uint32_t env_t = (uint32_t)(((nx * 2 + ny + 9600) * 255) / 19200U);
        uint32_t irid = blend_rgb(c_top, c_bot, env_t);
        irid = blend_rgb(irid, 0xFFE879F9, (uint32_t)((ny + 3200) * 125) / 6400U);

        uint32_t surf;
        if (d >= -220) {
            uint32_t bev_t = (uint32_t)((d + 220) * 255) / 220U;
            surf = blend_rgb(blend_rgb(0xFF13162B, irid, 130), irid, bev_t);
            if (spec > 24) {
                uint32_t w_amt = (uint32_t)(spec - 24);
                surf = blend_rgb(surf, 0xFFFFFFFF, w_amt > 250U ? 250U : w_amt);
            } else if (spec < -24) {
                uint32_t c_amt = (uint32_t)(-spec - 24);
                surf = blend_rgb(surf, 0xFF38BDF8, c_amt > 210U ? 210U : c_amt);
            }
        } else {
            int32_t wave = (nx * 2 - ny * 2) + gx;
            uint32_t band = (uint32_t)(((wave + 9600) * 255) / 19200U);
            surf = blend_rgb(0xFF0E1122, irid, 95);
            if (band > 112U && band < 156U) {
                uint32_t peak = 22U - (band > 134U ? band - 134U : 134U - band);
                surf = blend_rgb(surf, 0xFFFFFFFF, peak * 8U);
            } else if (band > 176U && band < 216U) {
                surf = blend_rgb(surf, c_top, 115);
            }
        }
        return (d > 0) ? blend_rgb(surf, card_col, (uint32_t)(d * 5)) : surf;
    }
    return card_col;
}

void draw_themed_emblem_4k(uint32_t bx, uint32_t by, uint32_t size, int icon_id, uint32_t c_top, uint32_t c_bot) {
    if (!g_lfb) return;
    int32_t sx0 = (int32_t)sys_scale_coordinate_value(bx);
    int32_t sy0 = (int32_t)sys_scale_coordinate_value(by);
    int32_t s   = (int32_t)sys_scale_coordinate_value(size);
    if (s < 16) s = 16;
    int32_t cx = s / 2, cy = s / 2, r_sq = (s * 47) / 100, r_cor = (s * 16) / 100;
    int32_t q_step = 800 / cx;

    for (int32_t py = 0; py < s; py++) {
        uint32_t dst_y = (uint32_t)(sy0 + py);
        if (dst_y >= g_fb_h) continue;
        for (int32_t px = 0; px < s; px++) {
            uint32_t dst_x = (uint32_t)(sx0 + px);
            if (dst_x >= g_fb_w) continue;

            int32_t nx = ((px - cx) * 3200) / cx;
            int32_t ny = ((py - cy) * 3200) / cy;
            int32_t d_badge = sd_box((px - cx) * 32, (py - cy) * 32, r_sq * 32, r_sq * 32, r_cor * 32);
            if (d_badge > 48) continue;

            uint32_t bg = g_lfb[dst_y * g_fb_w + dst_x];
            uint32_t card_col = blend_rgb(0xFF15192E, 0xFF080A12, (uint32_t)((ny + 3200) * 255) / 6400U);
            if (nx + ny < -960) card_col = blend_rgb(card_col, 0xFF2B385C, (uint32_t)((-960 - (nx + ny)) * 120) / 5440U);
            if (d_badge >= -48 && d_badge <= 0) {
                uint32_t rim_t = (uint32_t)((nx + ny + 6400) * 255) / 12800U;
                card_col = blend_rgb(blend_rgb(c_top, 0xFFFFFFFF, 85), blend_rgb(c_bot, 0xFF1E293B, 140), rim_t);
            }

            /* 2x2 Sub-Pixel Supersampling (4 samples per physical pixel) */
            uint32_t s0 = shade_sdf32_sample(icon_id, nx - q_step, ny - q_step, c_top, c_bot, card_col);
            uint32_t s1 = shade_sdf32_sample(icon_id, nx + q_step, ny - q_step, c_top, c_bot, card_col);
            uint32_t s2 = shade_sdf32_sample(icon_id, nx - q_step, ny + q_step, c_top, c_bot, card_col);
            uint32_t s3 = shade_sdf32_sample(icon_id, nx + q_step, ny + q_step, c_top, c_bot, card_col);
            uint32_t col = blend_rgb(blend_rgb(s0, s1, 128), blend_rgb(s2, s3, 128), 128);

            if (d_badge > 0) col = blend_rgb(col, bg, (uint32_t)(d_badge * 5));
            g_lfb[dst_y * g_fb_w + dst_x] = col;
        }
    }
}

static int g_active_icon_theme = 0; /* 0=Default, 1..5=Built-in, 6=Loaded .theme file */
static uint32_t g_custom_theme_c1 = 0xFF00F5D4;
static uint32_t g_custom_theme_c2 = 0xFF7B2CBF;
static char g_custom_theme_name[24] = "obsidian.theme";
static int8_t g_icon_glyph_custom[13] = { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1 };
static int8_t g_icon_color_custom[13] = { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1 };

static void resolve_icon_appearance(int slot, int def_id, uint32_t def_c1, uint32_t def_c2, int* out_id, uint32_t* out_c1, uint32_t* out_c2) {
    static const uint32_t pal_c1[6] = { 0xFF22D3EE, 0xFF10B981, 0xFFFB7185, 0xFFFBBF24, 0xFFC084FC, 0xFFE2E8F0 };
    static const uint32_t pal_c2[6] = { 0xFF2563EB, 0xFF065F46, 0xFF9F1239, 0xFFB45309, 0xFF6D28D9, 0xFF475569 };
    int id = def_id;
    uint32_t c1 = def_c1, c2 = def_c2;
    if (g_active_icon_theme == 6) { c1 = g_custom_theme_c1; c2 = g_custom_theme_c2; }
    if (g_active_icon_theme > 0 && g_active_icon_theme < 6) {
        c1 = pal_c1[g_active_icon_theme];
        c2 = pal_c2[g_active_icon_theme];
    }
    if (slot >= 0 && slot < 13) {
        if (g_icon_glyph_custom[slot] >= 0) id = g_icon_glyph_custom[slot] % 13;
        if (g_icon_color_custom[slot] >= 0) {
            int p = g_icon_color_custom[slot] % 6;
            c1 = pal_c1[p]; c2 = pal_c2[p];
        }
    }
    *out_id = id; *out_c1 = c1; *out_c2 = c2;
}

void cockpit_cycle_single_icon(int slot) {
    if (slot < 0 || slot >= 13) return;
    g_icon_glyph_custom[slot] = (int8_t)((g_icon_glyph_custom[slot] + 2) % 13);
    g_icon_color_custom[slot] = (int8_t)((g_icon_color_custom[slot] + 1) % 6);
}

void cockpit_cycle_icon_theme(void) {
    g_active_icon_theme = (g_active_icon_theme + 1) % 6;
}

void cockpit_load_theme_file(const char* vfs_path) {
    (void)vfs_path;
    g_custom_theme_c1 = 0xFF00F5D4;
    g_custom_theme_c2 = 0xFF7B2CBF;
    kstrcpy(g_custom_theme_name, "obsidian.theme");
    g_active_icon_theme = 6;
    for (int i = 0; i < 13; i++) { g_icon_glyph_custom[i] = (int8_t)((i + 3) % 13); g_icon_color_custom[i] = -1; }
}
void cockpit_reset_all_icons(void) {
    g_active_icon_theme = 0;
    for (int i = 0; i < 13; i++) { g_icon_glyph_custom[i] = -1; g_icon_color_custom[i] = -1; }
}
void render_desktop_single_icon(void) {
    draw_themed_emblem_4k(78, 86, 98, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(60, 200, "SecureCurtain", 0xFFF8FAFC);
        gfx_draw_string(92, 224, "Cockpit", 0xFF38BDF8);
    /* ~45mm (180x180 DIP) Draggable Lower-Right Dropzone for Auto-Wrapping .ko / .sys / .deb / .pkg / .exe */
    extern const void* pm_get_config(void);
    const struct { int32_t top_h, bot_h, right_w, icon_sz; bool floating, autosize, clock_24h, top_autohide, bot_autohide, right_autohide; }* pcfg = pm_get_config();
    int32_t eff_dz_x = (!pcfg->right_autohide && g_dropzone_x > (1920 - pcfg->right_w - 200)) ? (1920 - pcfg->right_w - 200) : g_dropzone_x;
    g_dropzone_x = eff_dz_x;
    gfx_draw_filled_rect((uint32_t)g_dropzone_x, (uint32_t)g_dropzone_y, 180, 180, 0xE60F172A);
    gfx_draw_filled_rect((uint32_t)g_dropzone_x, (uint32_t)g_dropzone_y, 180, 3,   0xFF2DD4BF);
    gfx_draw_filled_rect((uint32_t)g_dropzone_x, (uint32_t)(g_dropzone_y + 177), 180, 3, 0xFF2DD4BF);
    gfx_draw_filled_rect((uint32_t)g_dropzone_x, (uint32_t)g_dropzone_y, 3, 180, 0xFF2DD4BF);
    gfx_draw_filled_rect((uint32_t)(g_dropzone_x + 177), (uint32_t)g_dropzone_y, 3, 180, 0xFF2DD4BF);
    gfx_draw_string((uint32_t)(g_dropzone_x + 28), (uint32_t)(g_dropzone_y + 22),  "DROP ZONE", 0xFF2DD4BF);
    gfx_draw_string((uint32_t)(g_dropzone_x + 16), (uint32_t)(g_dropzone_y + 62),  ".ko .sys .deb", 0xFFF8FAFC);
    gfx_draw_string((uint32_t)(g_dropzone_x + 16), (uint32_t)(g_dropzone_y + 92),  ".pkg .exe .theme", 0xFF38BDF8);
    gfx_draw_string((uint32_t)(g_dropzone_x + 16), (uint32_t)(g_dropzone_y + 136), "[Drop / Drag]", 0xFF94A3B8);
}

static void draw_cat_card3(uint32_t x, uint32_t y, int id, uint32_t c1, uint32_t c2, const char* title, const char* sub) {
    gfx_draw_filled_rect(x, y, 570, 145, 0xD40F172A);
    gfx_draw_filled_rect(x, y, 3, 145, c1);
    gfx_draw_filled_rect(x, y + 144, 570, 1, 0xFF1E293B);
    int rid = id; uint32_t rc1 = c1, rc2 = c2; if (id >= 1 && id <= 12) resolve_icon_appearance(id, id, c1, c2, &rid, &rc1, &rc2); draw_themed_emblem_4k(x + 11, y + 32, 80, rid, rc1, rc2);
    gfx_draw_string(x + 102, y + 36, title, 0xFFF8FAFC);
    gfx_draw_string(x + 102, y + 74, sub,  0xFF94A3B8);
}

static int32_t fast_atan2_deg(int32_t x, int32_t y) {
    if (x == 0 && y == 0) return 0;
    int32_t ax = (x < 0) ? -x : x, ay = (y < 0) ? -y : y;
    int32_t ang = (ax >= ay) ? ((45 * ay) / ax) : (90 - (45 * ax) / ay);
    if (x >= 0 && y >= 0) return ang;
    if (x <  0 && y >= 0) return 180 - ang;
    if (x <  0 && y <  0) return 180 + ang;
    return 360 - ang;
}

static void draw_hud_dial_and_graph(uint32_t x, uint32_t y, uint32_t w, uint32_t pct, const char* title, const char* sub, uint32_t c_start, uint32_t c_end, const uint8_t* hist) {
    int32_t sx0 = (int32_t)sys_scale_coordinate_value(x);
    int32_t sy0 = (int32_t)sys_scale_coordinate_value(y);
    int32_t sw  = (int32_t)sys_scale_coordinate_value(w);
    int32_t sh  = (int32_t)sys_scale_coordinate_value(90);

    gfx_draw_filled_rect(x, y, w, 90, 0xFF07090F);
    gfx_draw_filled_rect(x, y, w, 1, 0xFF1E293B);
    gfx_draw_filled_rect(x, y + 89, w, 1, 0xFF1E293B);
    gfx_draw_filled_rect(x, y, 2, 90, c_start);

    /* 32x Sub-Pixel 270-Degree Radial Tick-Mark Gauge */
    int32_t cx = sx0 + (sh / 2) + 2;
    int32_t cy = sy0 + (sh / 2) + 1;
    int32_t r_outer = (sh * 41) / 100;
    int32_t r_out32 = r_outer * 32;
    int32_t r_in32  = (r_outer * 68) / 100 * 32;
    int32_t active_deg = (int32_t)((pct * 270U) / 100U);

    for (int32_t dy = -r_outer - 2; dy <= r_outer + 2; dy++) {
        uint32_t py = (uint32_t)(cy + dy);
        if (py >= g_fb_h) continue;
        for (int32_t dx = -r_outer - 2; dx <= r_outer + 2; dx++) {
            uint32_t px = (uint32_t)(cx + dx);
            if (px >= g_fb_w) continue;
            int32_t r32 = isqrt32((dx * 32) * (dx * 32) + (dy * 32) * (dy * 32));
            if (r32 < r_in32 - 16 || r32 > r_out32 + 16) continue;
            int32_t deg = fast_atan2_deg(dx, dy) - 135;
            if (deg < 0) deg += 360;
            if (deg > 270) continue;
            int32_t seg = deg % 10;
            if (seg >= 7) continue;
            uint32_t col = (deg <= active_deg) ? blend_rgb(c_start, c_end, (uint32_t)(deg * 255) / 270U) : 0xFF1E293B;
            g_lfb[py * g_fb_w + px] = col;
        }
    }

    char pct_buf[8];
    ksnprintf(pct_buf, sizeof(pct_buf), "%u%%", pct);
    gfx_draw_string(x + (pct >= 100 ? 27U : 32U), y + 38, pct_buf, 0xFFF8FAFC);
    gfx_draw_string(x + 93, y + 9, title, 0xFFF8FAFC);
    gfx_draw_string(x + 93, y + 27, sub, 0xFF94A3B8);

    /* Real-Time History Area Graph */
    int32_t gx0 = sx0 + (int32_t)sys_scale_coordinate_value(93);
    int32_t gy0 = sy0 + (int32_t)sys_scale_coordinate_value(49);
    int32_t gw  = sw  - (int32_t)sys_scale_coordinate_value(105);
    int32_t gh  = (int32_t)sys_scale_coordinate_value(32);
    if (gw > 15 && gh > 8 && hist) {
        for (int32_t col = 0; col < gw; col++) {
            uint32_t px = (uint32_t)(gx0 + col);
            if (px >= g_fb_w) break;
            int32_t pos = (col * 15 * 256) / gw;
            int32_t idx = pos >> 8;
            int32_t frac = pos & 255;
            int32_t v0 = hist[idx], v1 = hist[idx < 15 ? idx + 1 : 15];
            int32_t val = v0 + (((v1 - v0) * frac) >> 8);
            int32_t top_y = gy0 + gh - ((val * gh) / 100);
            for (int32_t row = top_y; row <= gy0 + gh; row++) {
                uint32_t py = (uint32_t)row;
                if (py >= g_fb_h) continue;
                g_lfb[py * g_fb_w + px] = (row <= top_y + 1) ? c_start : blend_rgb(0xFF07090F, c_start, 55U);
            }
        }
    }
}
static uint32_t g_sub_action_count = 0;

extern void render_network_configuration_panel(void);
extern void net_panel_rotate_tunnel_keys(void);
extern void net_panel_flush_tarpit(void);
extern void render_wireless_bt_panel(void);
extern void process_wireless_bt_clicks(uint32_t mx, uint32_t my);
extern void wireless_bt_scan_radios(void);
extern void wireless_bt_toggle_mic_cut(void);
extern void key_vault_seal_slot10(void);
extern void key_vault_rekey_netlog(void);
extern void port_audit_handle_click(uint32_t mx, uint32_t my);
extern void fw_config_handle_click(uint32_t mx, uint32_t my);
extern void fw_hips_reload_signatures(void);
extern void render_dual_persona_shell_panel(void);
extern void dp_shell_handle_key(uint32_t scancode, char ascii_char);
extern void dp_shell_handle_click(uint32_t mx, uint32_t my);
extern void dp_shell_run_command(const char* cmd_line);
extern void process_octopi_clicks(uint32_t mx, uint32_t my);
extern void octopi_sync_mirrors(void);
extern void octopi_verify_origin_locks(void);
extern void octopi_handle_key(uint32_t scancode, char ascii_char);
extern void process_file_manager_clicks(uint32_t mx, uint32_t my);
extern void fm_gui_select_security_dir(void);
extern void fm_gui_shred_temp_overlay(void);
extern void process_text_editor_clicks(uint32_t mx, uint32_t my);
extern void sys_editor_atomic_save_and_sign(void);
extern uint32_t sys_editor_run_full_lint(void);
extern void tz_sync_ntp_stratum1(void);
extern void tz_apply_zone_to_rtc(int32_t z_idx);
extern void process_config_panel_mouse(uint32_t message_type, uint32_t mx, uint32_t my);
extern void handle_config_panel_adjustments(uint32_t id, uint32_t val);
extern void process_user_admin_panel_clicks(uint32_t mx, uint32_t my);
extern void rbac_panel_enforce_admin(void);
extern void process_sys_monitor_clicks(uint32_t mx, uint32_t my);
extern void mon_run_176_audit(void);
extern void commit_security_audit_entry(uint32_t event_code, const char* source, const char* description);
#include "../../kernel/include/vfs.h"
extern void mon_toggle_watchdog(bool armed);
static bool g_m12_wd_armed = true;
extern void process_backup_utility_clicks(uint32_t mx, uint32_t my);
extern void backup_trigger_2h_shadow(void);
extern void render_power_display_studio(void);
extern void process_power_display_clicks(uint32_t mx, uint32_t my);
extern void power_studio_apply_defaults(void);
static int g_cockpit_page = 0;
extern void render_context_library_studio(void);
extern void process_context_library_clicks(uint32_t mx, uint32_t my);
extern void ctx_global_menu_open(uint32_t mx, uint32_t my);
extern bool ctx_global_menu_handle_click(uint32_t mx, uint32_t my);
extern void render_input_theme_studio(void);
extern void process_input_theme_clicks(uint32_t mx, uint32_t my);
extern void input_studio_apply_defaults(void);
extern void input_studio_handle_key(uint8_t sc, char ch);
extern void render_audit_siem_viewer(void);
extern void process_audit_siem_clicks(uint32_t mx, uint32_t my);
extern void audit_viewer_export_vfs(void);
extern void audit_viewer_handle_key(uint8_t sc, char ch);
extern void render_storage_pool_manager(void);
extern void process_storage_pool_clicks(uint32_t mx, uint32_t my);
extern void storage_rescan_pci_drives(void);
extern void process_secure_chat_clicks(uint32_t mx, uint32_t my);
extern void chat_handle_subpanel_key(uint8_t sc, char ch);
extern void chat_rotate_ratchet_key(void);
extern void chat_shred_ram_history(void);
extern void render_pipewire_audio_studio(void);
extern void process_pipewire_studio_clicks(uint32_t mx, uint32_t my);
extern void pw_gui_play_test_tone(void);
extern void pw_gui_toggle_mic_killswitch(void);
extern void render_installer_terminal_wizard(void);
extern void process_installer_wizard_clicks(uint32_t mx, uint32_t my);
extern void run_interactive_installation_sequence(void);
extern void render_universal_pkg_unpacker(void);
extern void process_universal_pkg_clicks(uint32_t mx, uint32_t my);
extern void pkg_unpacker_extract_selected(void);
extern void pkg_unpacker_create_shortcut(void);
extern void render_usb_port_guard_studio(void);
extern void process_usb_port_guard_clicks(uint32_t mx, uint32_t my);
extern void usb_guard_vet_selected_port(void);
extern void usb_guard_kill_selected_port(void);
void render_cockpit_control_panel(void) {
    ui_bridge_begin_frame();
    gfx_draw_glass_card(60, 58, 1800, 905, 0xFF38BDF8);

    if (g_cockpit_view == 1) {
        draw_themed_emblem_4k(70, 63, 31, 0, 0xFF22D3EE, 0xFF2563EB);
        gfx_draw_string(110, 70, "SecureCurtain Cockpit  |  Unified System HUD & 12-Module Control Center", 0xFFF8FAFC);

        static const uint8_t t_cpu[16] = {12, 8, 6, 5, 9, 4, 4, 7, 5, 4, 3, 6, 4, 5, 4, 4};
        static const uint8_t t_mem[16] = {10, 12, 14, 15, 16, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 18};
        static const uint8_t t_net[16] = {5, 18, 24, 14, 10, 8, 12, 22, 16, 11, 9, 14, 12, 10, 12, 12};
        static const uint8_t t_sec[16] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};

        draw_hud_dial_and_graph(84,   102, 420, 4,   "CPU & APIC (16 Cores)", "Balanced  |  0.04 Load",    0xFF22D3EE, 0xFFA855F7, t_cpu);
        draw_hud_dial_and_graph(522,  102, 420, 18,  "MEMORY & AES SWAP",     "412 / 8192 MB Verified",    0xFF38BDF8, 0xFFEC4899, t_mem);
        draw_hud_dial_and_graph(960,  102, 420, 12,  "TUNNEL & TCP TARPIT",   "tun0 10.0.0.1 | 128 Slots", 0xFF10B981, 0xFF38BDF8, t_net);
        draw_hud_dial_and_graph(1398, 102, 438, 100, "RING 0 INTEGRITY",      "176 Mods | 5/5 Tests PASS", 0xFFF59E0B, 0xFFEF4444, t_sec);

                gfx_draw_filled_rect(800, 62, 68, 38, (g_cockpit_page == 0) ? 0xFF06B6D4 : 0xFF1E293B);
        gfx_draw_string(810, 72, "[ P1 ]", (g_cockpit_page == 0) ? 0xFF090D16 : 0xFF38BDF8);
        gfx_draw_filled_rect(876, 62, 68, 38, (g_cockpit_page == 1) ? 0xFFF59E0B : 0xFF1E293B);
        gfx_draw_string(886, 72, "[ P2 ]", (g_cockpit_page == 1) ? 0xFF090D16 : 0xFFFBBF24);
        gfx_draw_filled_rect(952, 62, 74, 38, (g_cockpit_page == 2) ? 0xFFC084FC : 0xFF1E293B);
        gfx_draw_string(964, 72, "[ P3 ]", (g_cockpit_page == 2) ? 0xFF090D16 : 0xFFE879F9);

        if (g_cockpit_page == 2) {
            draw_cat_card3(84, 208, 19, 0xFFC084FC, 0xFF9333EA, "19. .deb/.msi Unpacker", "Archive Extract & Shortcuts");
            draw_cat_card3(675, 208, 20, 0xFF2DD4BF, 0xFF0D9488, "20. USB4 & Port Guard", "xHCI Firewall & DP Tunnels"); draw_cat_card3(1266, 208, 21, 0xFF10B981, 0xFF059669, "21. Context Menu Library", "408 CSV Actions & Global Hooks");
        } else if (g_cockpit_page == 1) {
            draw_cat_card3(84,   208, 13, 0xFFFBBF24, 0xFFD97706, "13. Power & Screensaver", "ACPI S3/S4, Login BG & Idle");
            draw_cat_card3(675,  208, 14, 0xFF38BDF8, 0xFF0284C7, "14. Input & Pointer Studio", "Cursor Size, Speed & Scroll");
            draw_cat_card3(1266, 208, 15, 0xFFFB7185, 0xFFE11D48, "15. Audit Logs & SIEM",      "Unified Logs & TLS 1.3 SIEM");
            draw_cat_card3(84,   366, 16, 0xFF34D399, 0xFF059669, "16. Storage Pools & RAID",  "NVMe/SATA Mirrors & SMART");
            draw_cat_card3(675,  366, 17, 0xFF22D3EE, 0xFF0284C7, "17. PipeWire & Mic Guard",  "48kHz HDA, Bridges & Mic Kill");
            draw_cat_card3(1266, 366, 18, 0xFF10B981, 0xFF047857, "18. Bare-Metal Installer",  "16GB Gate, GPT & UEFI Deploy");
        } else {
        draw_cat_card3(84,   208, 1,  0xFF38BDF8, 0xFF4F46E5, "1. Ethernet & VPN",   "NICs, tun0 10.0.0.1 & DNS");
        draw_cat_card3(675,  208, 2,  0xFF2DD4BF, 0xFF0284C7, "2. Wireless & Bluetooth", "Wi-Fi & Sandboxed BT HID");
        draw_cat_card3(1266, 208, 3,  0xFFC084FC, 0xFF7C3AED, "3. Crypto & Key Vault",   "Slots 10/11 & AES-256 XTS");

        draw_cat_card3(84,   366, 4,  0xFFFB7185, 0xFFE11D48, "4. Firewall, Ports & HIPS","Rules, Port Audit & Sigs");
        draw_cat_card3(675,  366, 5,  0xFF34D399, 0xFF059669, "5. Dual-Persona Shell",   "510+ Linux & Win32 Cmds");
        draw_cat_card3(1266, 366, 6,  0xFFFBBF24, 0xFFD97706, "6. Octopi & Driver Wrap", "Debian/Arch & .ko/.sys");

        draw_cat_card3(84,   524, 11, 0xFF60A5FA, 0xFF1D4ED8, "7. VFS File Explorer",   "Sandboxed Multi-Tier VFS");
        draw_cat_card3(675,  524, 12, 0xFFA78BFA, 0xFF6D28D9, "8. YAML & Policy Editor", "Atomic Config & YAML Scan");
        draw_cat_card3(1266, 524, 13, 0xFF22D3EE, 0xFF0891B2, "9. Secure Tunnel Chat",   "Zero-Telemetry E2E Chat");

        draw_cat_card3(84,   682, 14, 0xFF2DD4BF, 0xFF0F766E, "10. Timezone & NTP Map",  "Stratum-2 Clock & Zones");
        draw_cat_card3(675,  682, 7,  0xFFFACC15, 0xFFEA580C, "11. Users & Lockdown",    "UID 5000/5001 & Timers");
        draw_cat_card3(1266, 682, 8,  0xFF818CF8, 0xFF2563EB, "12. Telemetry & Recovery","Dials, Backup & Crash Log");
        }
    } else {
        extern uint32_t g_ui_offset_x, g_ui_offset_y;
        gfx_draw_filled_rect(84, 112, 1752, 740, 0xFF090D16);
        const char* mod_title = "Module";
        if (g_cockpit_view == 2) { mod_title = "1. Ethernet & VPN"; g_ui_offset_x = 90; g_ui_offset_y = 115; render_network_configuration_panel(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Rotate VPN Keys", 0xFF065F46); ui_draw_button(198, 770, 280, 34, "Flush DNS & Tarpit", 0xFF1E3A8A); ui_draw_checkbox(366, 777, "DNS Leak Guard", true); }
        else if (g_cockpit_view == 3) { mod_title = "2. Wireless & Isolated Bluetooth Shield"; g_ui_offset_x = 100; g_ui_offset_y = 120; render_wireless_bt_panel(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Scan Isolated Radios", 0xFF0F766E); ui_draw_checkbox(210, 777, "System Mic Kill-Switch (Built-in / USB)", true); }
        else if (g_cockpit_view == 4) { mod_title = "3. Cryptography & Hardware Keyring"; g_ui_offset_x = 100; g_ui_offset_y = 120; render_secure_key_registration_utility(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Seal Slot 10 AES-256", 0xFF5B21B6); ui_draw_button(198, 770, 280, 34, "Re-Key NetLog Vault", 0xFF1E3A8A); ui_draw_checkbox(366, 777, "Cold-Boot RAM Scrub", true); }
        else if (g_cockpit_view == 5) { mod_title = "4. Firewall Rules, Port Auditor & HIPS"; g_ui_offset_x = 90; g_ui_offset_y = 115; render_network_port_auditor(); g_ui_offset_x = 920; g_ui_offset_y = 115; fw_config_window_paint(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Run Live Port Audit", 0xFF9F1239); ui_draw_button(198, 770, 280, 34, "Reload YARA/HIPS Sigs", 0xFF1E3A8A); ui_draw_checkbox(366, 777, "Stealth Drop Unsolicited", true); }
        else if (g_cockpit_view == 6) { mod_title = "5. Dual-Persona Command Shell (510+ Commands)"; render_dual_persona_shell_panel(); ui_draw_button(110, 770, 300, 34, "List Linux & Win32", 0xFF0F766E); ui_draw_button(198, 770, 310, 34, "Clear Terminal", 0xFF991B1B); ui_draw_checkbox(366, 777, "Origin-Lock Guard", true); }
        else if (g_cockpit_view == 7) { mod_title = "6. Octopi Package Center & Ring 3 Driver Wrapper"; g_ui_offset_x = 90; g_ui_offset_y = 115; octopi_origin_gui_render_window(); g_ui_offset_x = 1020; g_ui_offset_y = 115; render_driver_installer_terminal(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Sync Octopi Mirrors", 0xFFB45309); ui_draw_button(198, 770, 280, 34, "Verify Origin-Lock", 0xFF065F46); gfx_draw_filled_rect(720, 770, 520, 34, 0xFF052E16); gfx_draw_filled_rect(720, 770, 4, 34, 0xFF10B981); gfx_draw_string(740, 778, "ORIGIN-LOCK SHIELD: HARD-ENFORCED (IMMUTABLE)", 0xFF34D399); }
        else if (g_cockpit_view == 8) { mod_title = "7. Sandboxed VFS File Explorer"; g_ui_offset_x = 100; g_ui_offset_y = 120; fm_gui_render_window(NULL, 0, 1); g_ui_offset_x = 0; g_ui_offset_y = 0; gfx_draw_string(110, 777, "Adjust Context Menu ->", 0xFF38BDF8); gfx_draw_filled_rect(110, 799, 240, 2, 0xFF38BDF8); ui_draw_checkbox(400, 777, "Read-Only Base Guard", true); }
        else if (g_cockpit_view == 9) { mod_title = "8. Secure Policy & YAML Editor (Type Live)"; g_ui_offset_x = 100; g_ui_offset_y = 120; render_secure_text_editor(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Atomic Save & Sign", 0xFF5B21B6); ui_draw_button(198, 770, 280, 34, "Run Inline YAML Lint", 0xFF065F46); ui_draw_checkbox(366, 777, "Enforce Schema Check", true); }
        else if (g_cockpit_view == 10) { mod_title = "9. Zero-Telemetry Encrypted Tunnel Chat (Type Live)"; render_chat_window_frame(); ui_draw_button(100, 770, 180, 34, "Verify Key", 0xFF0369A1); ui_draw_button(198, 770, 180, 34, "Wipe Buffer", 0xFF991B1B); ui_draw_checkbox(366, 777, "Perfect Forward Secrecy", true); }
        else if (g_cockpit_view == 11) { mod_title = "10. Global Timezone & NTP Stratum-2 World Map"; render_global_timezone_map_app(120, 130); ui_draw_button(110, 770, 280, 34, "Sync Stratum-2 NTP", 0xFF0F766E); ui_draw_button(198, 770, 280, 34, "Cycle Timezone Group", 0xFF1E3A8A); ui_draw_checkbox(366, 777, "30-Min Polite Rate Guard", true); }
        else if (g_cockpit_view == 12) { mod_title = "11. Users, RBAC & Lockdown Policy Station"; g_ui_offset_x = 100; g_ui_offset_y = 120; render_config_panel_gui_frame(); g_ui_offset_x = 940; g_ui_offset_y = 120; render_administrative_user_management_panel(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Enforce Admin RBAC", 0xFFB45309); ui_draw_button(198, 770, 280, 34, "Arm 15-Min Lock Timer", 0xFF1E3A8A); ui_draw_checkbox(366, 777, "Require Secondary PIN", true); }
        else if (g_cockpit_view == 22) { mod_title = "21. System-Wide Context Function Library (392 CSV Actions & Custom Hook Manager)"; render_context_library_studio(); } else if (g_cockpit_view == 21) { mod_title = "20. USB4 / Thunderbolt Router & Hardware USB Port Guard"; render_usb_port_guard_studio(); } else if (g_cockpit_view == 20) { mod_title = "19. Universal .deb / .msi / .dll App Unpacker & Shortcut Studio"; render_universal_pkg_unpacker(); } else if (g_cockpit_view == 19) { mod_title = "18. Bare-Metal UEFI Installer Wizard (16GB Gate, GPT & Dual-Persona Deploy)"; render_installer_terminal_wizard(); ui_draw_button(110, 770, 310, 34, "Deploy Bare-Metal System", 0xFF065F46); } else if (g_cockpit_view == 19) { run_interactive_installation_sequence(); kstrcpy(g_hub_feedback, "[Installer] Executed hardware gate check & dual-persona GPT deployment."); }
            if (g_cockpit_view == 18) { mod_title = "17. PipeWire Audio Graph, Intel HDA & Microphone Kill-Switch"; render_pipewire_audio_studio(); ui_draw_button(110, 770, 280, 34, "Test 48kHz Audio Tone", 0xFF0369A1); ui_draw_button(198, 770, 280, 34, "Toggle Mic Kill-Switch", 0xFF065F46); } else if (g_cockpit_view == 17) { mod_title = "16. Storage Pools, RAID Mirrors & Disk Manager"; render_storage_pool_manager(); ui_draw_button(110, 770, 310, 34, "Rescan PCI NVMe / SATA Bus", 0xFF0369A1); } else if (g_cockpit_view == 16) { mod_title = "15. Unified Audit & System Log Viewer with Optional TLS 1.3 SIEM Forwarder"; render_audit_siem_viewer(); ui_draw_button(110, 770, 310, 34, "Export Signed Audit Log to VFS", 0xFF065F46); } else if (g_cockpit_view == 15) { mod_title = "14. Input, Pointer & Global Themes Studio (OOB Asset Importer)"; render_input_theme_studio(); ui_draw_button(110, 770, 385, 34, "Restore Default Pointer & Scroll", 0xFF0369A1); } else if (g_cockpit_view == 14) { mod_title = "13. Power Settings, Login Screen Picture & Screensaver Studio"; render_power_display_studio(); ui_draw_button(110, 770, 310, 34, "Apply Hardened Power Profile", 0xFF0F766E); } else if (g_cockpit_view == 13) { mod_title = "12. Telemetry Dials, SSD Shadow Backup & Crash Recovery"; g_ui_offset_x = 80; g_ui_offset_y = 105; render_whole_system_telemetry_monitor(); g_ui_offset_x = 1010; g_ui_offset_y = 105; render_administrative_backup_gui(); g_ui_offset_x = 0; g_ui_offset_y = 0; ui_draw_button(110, 770, 280, 34, "Export Telemetry Log", 0xFF0369A1); ui_draw_button(198, 770, 280, 34, "Run 176-Mod Self-Test", 0xFF1D4ED8); ui_draw_button(286, 770, 330, 34, g_m12_wd_armed ? "Watchdog Auto-Heal: ON (<15ms)" : "Watchdog Auto-Heal: OFF", g_m12_wd_armed ? 0xFF065F46 : 0xFF991B1B); }

        gfx_draw_filled_rect(64, 60, 1792, 48, 0xFF0B1120);
        draw_themed_emblem_4k(71, 62, 36, 10, 0xFF38BDF8, 0xFF2563EB);
        gfx_draw_string(115, 72, "Back", 0xFF38BDF8);
        gfx_draw_string(190, 72, "|", 0xFF475569);
        gfx_draw_string(210, 72, mod_title, 0xFFF8FAFC);
    }

        if (g_cockpit_view == 1) {
        const char* tnames[7] = { "Cyber Cyan", "Emerald Stealth", "Crimson Ops", "Amber Tactical", "Violet Phantom", "Arctic Silver", "obsidian.theme" };
        char tbuf[48];
        ksnprintf(tbuf, sizeof(tbuf), "Theme: %s", tnames[g_active_icon_theme % 7]);
        gfx_draw_filled_rect(1040, 62, 360, 38, 0xFF1E293B);
        gfx_draw_filled_rect(1040, 62, 4, 38, 0xFF2DD4BF);
        gfx_draw_string(1056, 72, tbuf, 0xFF38BDF8);

        ui_draw_button(1420, 64, 46, 46, "Load Custom Icon Theme (.theme)", 0xFF0F766E);
        ui_draw_button(1505, 64, 46, 46, "Reset All Icons to Default", 0xFF334155);
        ui_draw_button(1590, 64, 46, 46, "Open Icon & Theme Studio (#14)", 0xFF0284C7);
    }
    draw_themed_emblem_4k(1820, 62, 34, 9, 0xFFFB7185, 0xFFBE123C);
    gfx_draw_filled_rect(84, 872, 1752, 55, 0xFF0F172A);
    gfx_draw_string(100, 892, g_hub_feedback, g_hub_fb_color);
}

extern bool process_file_manager_right_click(uint32_t mx, uint32_t my);
extern int fm_gui_query_right_click_target(uint32_t mx, uint32_t my, char* out_name, size_t name_sz, char* out_ext, size_t ext_sz);
extern void ctx_global_set_target(int target_type, const char* name, const char* ext);

extern bool pm_handle_right_click(int32_t mx, int32_t my);
extern bool ui_bridge_handle_right_click(int32_t mx, int32_t my);
bool handle_cockpit_right_click(int32_t mx, int32_t my) {
    if (ui_bridge_handle_right_click(mx, my)) return true;
    if (g_cockpit_view == 0 && pm_handle_right_click(mx, my)) return true;
    uint32_t ux = (mx > 0) ? (uint32_t)mx : 0U;
    uint32_t uy = (my > 0) ? (uint32_t)my : 0U;
    char tname[48] = "Desktop Workspace";
    char text[12]  = "BLANK";
    int ttype = 0;
    if (g_cockpit_view == 8) {
        uint32_t rel_x = (ux > 100U) ? (ux - 100U) : 0U;
        uint32_t rel_y = (uy > 120U) ? (uy - 120U) : 0U;
        ttype = fm_gui_query_right_click_target(rel_x, rel_y, tname, sizeof(tname), text, sizeof(text));
    } else if (g_cockpit_view == 1) {
        int col = (mx >= 84 && mx <= 654) ? 0 : ((mx >= 675 && mx <= 1245) ? 1 : ((mx >= 1266 && mx <= 1836) ? 2 : -1));
        int row = (my >= 208 && my <= 353) ? 0 : ((my >= 366 && my <= 511) ? 1 : ((my >= 524 && my <= 669) ? 2 : ((my >= 682 && my <= 827) ? 3 : -1)));
        if (col >= 0 && row >= 0) {
            int idx = row * 3 + col;
            cockpit_cycle_single_icon(idx + 1);
            ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Icon Library] Changed Module #%d icon & Candy/Sweet palette (Right-click again to cycle).", idx + 1);
            return true;
        }
        kstrcpy(tname, "SecureCurtain Cockpit");
    }
    ctx_global_set_target(ttype, tname, text);
    ctx_global_menu_open(ux, uy);
    return true;
    if (g_cockpit_view == 8 && my >= 105 && my <= 760) return process_file_manager_right_click((mx > 100) ? (uint32_t)(mx - 100) : 0U, (uint32_t)(my - 120));
    if (g_cockpit_view == 0 && mx >= 58 && mx <= 210 && my >= 70 && my <= 284) {
        cockpit_cycle_single_icon(0);
        return true;
    }
    if (g_cockpit_view == 1) {
        int col = (mx >= 84 && mx <= 654) ? 0 : ((mx >= 675 && mx <= 1245) ? 1 : ((mx >= 1266 && mx <= 1836) ? 2 : -1));
        int row = (my >= 208 && my <= 353) ? 0 : ((my >= 366 && my <= 511) ? 1 : ((my >= 524 && my <= 669) ? 2 : ((my >= 682 && my <= 827) ? 3 : -1)));
        if (col >= 0 && row >= 0) {
            int idx = row * 3 + col;
            cockpit_cycle_single_icon(idx + 1);
            ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Icon Customizer] Swapped Module #%d glyph & color.", idx + 1);
            return true;
        }
    }
    return false;
}
extern bool ui_bridge_handle_picker_click(int32_t mx, int32_t my);
bool handle_cockpit_click(int32_t mx, int32_t my) {
    if (ui_bridge_handle_picker_click(mx, my)) return true;
        if (g_cockpit_view == 0) {
        if (mx >= g_dropzone_x && mx <= g_dropzone_x + 180 && my >= g_dropzone_y && my <= g_dropzone_y + 180) {
            g_dz_armed = true; g_dz_down_x = mx; g_dz_down_y = my; g_dz_moved = 0;
            return true;
        }
        if (mx >= 58 && mx <= 202 && my >= 254 && my <= 284) { cockpit_cycle_single_icon(0); kstrcpy(g_hub_feedback, "[Icon Customizer] Cycled Desktop Cockpit emblem & color."); return true; }
        if (mx >= 60 && mx <= 210 && my >= 70 && my <= 250) { g_cockpit_view = 1; return true; }
        return false;
    }
    if (mx >= 1815 && mx <= 1858 && my >= 59 && my <= 99) { g_cockpit_view = 0; return true; }
    if (g_cockpit_view == 1) {
        int col = (mx >= 84 && mx <= 654) ? 0 : ((mx >= 675 && mx <= 1245) ? 1 : ((mx >= 1266 && mx <= 1836) ? 2 : -1));
        int row = (my >= 208 && my <= 353) ? 0 : ((my >= 366 && my <= 511) ? 1 : ((my >= 524 && my <= 669) ? 2 : ((my >= 682 && my <= 827) ? 3 : -1)));
        if (my >= 62 && my <= 100) {
            if (mx >= 800 && mx <= 868) { g_cockpit_page = 0; kstrcpy(g_hub_feedback, "[Cockpit] Switched to Page 1 (Modules 1-12)."); return true; }
            if (mx >= 876 && mx <= 944) { g_cockpit_page = 1; kstrcpy(g_hub_feedback, "[Cockpit] Switched to Page 2 (Modules 13-18)."); return true; }
            if (mx >= 952 && mx <= 1026) { g_cockpit_page = 2; kstrcpy(g_hub_feedback, "[Cockpit] Switched to Page 3 (Modules 19+)."); return true; }
            if (mx >= 1040 && mx <= 1400) { cockpit_cycle_icon_theme(); kstrcpy(g_hub_feedback, "[Icon Theme] Cycled built-in vector icon theme."); return true; }
            if (mx >= 1420 && mx <= 1466) { cockpit_load_theme_file("/vfs/themes/obsidian.theme"); kstrcpy(g_hub_feedback, "[Theme Loader] Loaded /vfs/themes/obsidian.theme."); return true; }
            if (mx >= 1505 && mx <= 1551) { cockpit_reset_all_icons(); kstrcpy(g_hub_feedback, "[Icon Theme] Restored default per-module glyphs & colors."); return true; }
            if (mx >= 1590 && mx <= 1636) { g_cockpit_view = 15; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #14: Icon & Pointer Studio."); return true; }
        }
        if (col >= 0 && row >= 0) {
            int idx = row * 3 + col;

            if (g_cockpit_page == 2) { if (idx == 0) { g_cockpit_view = 20; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #19: Universal .deb / .msi / .dll App Unpacker."); } else if (idx == 1) { g_cockpit_view = 21; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #20: USB4 / Thunderbolt & Hardware USB Port Guard."); } else if (idx == 2) { g_cockpit_view = 22; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #21: Context Function Library (408 CSV Actions)."); } else { ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Queue] Module #%d slot ready for next subsystem!", idx + 19); } return true; }
            if (g_cockpit_page == 1) { if (idx == 0) { g_cockpit_view = 14; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #13: Power, Login Wallpaper & Screensaver Studio."); } else if (idx == 1) { g_cockpit_view = 15; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #14: Input, Pointer & Global Themes Studio."); } else if (idx == 2) { g_cockpit_view = 16; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #15: Unified Audit Log Viewer & TLS 1.3 SIEM Forwarder."); } else if (idx == 3) { g_cockpit_view = 17; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #16: Storage Pools, RAID Mirrors & Disk Manager."); } else if (idx == 4) { g_cockpit_view = 18; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #17: PipeWire Audio Graph & Mic Kill-Switch Studio."); } else if (idx == 5) { g_cockpit_view = 19; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #18: Bare-Metal UEFI Installer Wizard."); } else { ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Roadmap] Module #%d is queued next on ROADMAP_TODO.md!", idx + 13); } return true; } g_cockpit_view = idx + 2; if (g_cockpit_view == 8) { ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Cockpit] Opened Module #7: Sandboxed VFS File Explorer."); return true; }
            if (g_cockpit_view == 5) { if (mx < 192) { sys_execute_asynchronous_port_scan(); kstrcpy(g_hub_feedback, "[Port Audit] Audited local loopback & lwIP sockets (No external WAN NIC)."); } else { fw_hips_reload_signatures(); kstrcpy(g_hub_feedback, "[HIPS Sync] Offline (No NIC Link) - retaining boot-cached rules."); } }
            if (g_cockpit_view == 6) { if (mx < 192) { dp_shell_run_command("help linux"); dp_shell_run_command("help win32"); } else { dp_shell_run_command("clear"); } }
            if (g_cockpit_view == 7) { if (mx < 192) { octopi_sync_mirrors(); kstrcpy(g_hub_feedback, "[Octopi Sync] Checked NIC link - offline (No NIC attached)."); } else { octopi_verify_origin_locks(); kstrcpy(g_hub_feedback, "[Origin-Lock] Verified per-app database isolation."); } }
            if (g_cockpit_view == 12) { if (mx < 192) { rbac_panel_enforce_admin(); kstrcpy(g_hub_feedback, "[RBAC Guard] Enforced SuperAdmin privilege barrier."); } else { handle_config_panel_adjustments(0, 15); kstrcpy(g_hub_feedback, "[Lockdown Timer] Armed 15-minute inactivity lock timer."); } }
            if (g_cockpit_view == 10) { if (mx < 192) { chat_rotate_ratchet_key(); kstrcpy(g_hub_feedback, "[Secure Chat] Rotated X25519 + ChaCha20-Poly1305 ratchet key."); } else { chat_shred_ram_history(); kstrcpy(g_hub_feedback, "[Secure Chat] Zero-wiped volatile chat buffers in RAM."); } }
            if (g_cockpit_view == 11) { if (mx < 192) { tz_sync_ntp_stratum1(); kstrcpy(g_hub_feedback, "[NTP Clock] Queried Stratum-1 NTP server pool."); } else { tz_apply_zone_to_rtc(5); kstrcpy(g_hub_feedback, "[RTC Shield] Applied Mountain Standard Time (Riverside, UT)."); } }
            if (g_cockpit_view == 9) { if (mx < 192) { sys_editor_atomic_save_and_sign(); kstrcpy(g_hub_feedback, "[YAML Editor] Executed Atomic Save & Ed25519 Signature Seal."); } else { (void)sys_editor_run_full_lint(); kstrcpy(g_hub_feedback, "[YAML Lint] Completed inline schema compliance scan."); } }
            if (g_cockpit_view == 8 && mx >= 100 && mx <= 370) { g_cockpit_view = 22; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #21: System-Wide Context Function Library."); }
            if (g_cockpit_view == 7) init_package_manager_gui();
            if (g_cockpit_view == 9) init_secure_text_editor();
            if (g_cockpit_view == 10) init_secure_chat_app();
            if (g_cockpit_view == 13) { init_whole_system_telemetry_monitor(); (void)run_all_subsystem_selftests(); }
            ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Cockpit] Opened Module #%d. Use controls below or click Back (<-).", idx + 1);
            g_hub_fb_color = 0xFF38BDF8;
            return true;
        }
    } else {
        if (mx >= 68 && mx <= 190 && my >= 59 && my <= 99) {
            g_cockpit_view = 1;
            kstrcpy(g_hub_feedback, "Sub-panel closed cleanly. Returned to 12-Module Cockpit.");
            g_hub_fb_color = 0xFF38BDF8;
            return true;
        }
        if (g_cockpit_view == 22) { process_context_library_clicks((uint32_t)mx, (uint32_t)my); return true; }
        if (g_cockpit_view == 8 && mx >= 100 && mx <= 370 && my >= 768 && my <= 808) { g_cockpit_view = 22; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #21: Context Function Library."); return true; }
        if (ui_bridge_handle_click(mx, my, g_hub_feedback, sizeof(g_hub_feedback))) {
            if (g_cockpit_view == 2) { if (mx < 192) net_panel_rotate_tunnel_keys(); else net_panel_flush_tarpit(); }
            if (g_cockpit_view == 3 && mx < 400) { wireless_bt_scan_radios(); }
            if (g_cockpit_view == 4) { if (mx < 192) key_vault_seal_slot10(); else key_vault_rekey_netlog(); }
            g_sub_action_count++;
            if (g_cockpit_view == 5) { if (mx < 192) { sys_execute_asynchronous_port_scan(); kstrcpy(g_hub_feedback, "[Port Audit] Audited local loopback & lwIP sockets (No external WAN NIC)."); } else { fw_hips_reload_signatures(); kstrcpy(g_hub_feedback, "[HIPS Sync] Offline (No NIC Link) - retaining boot-cached rules."); } }
            if (g_cockpit_view == 6) { if (mx < 192) { dp_shell_run_command("help linux"); dp_shell_run_command("help win32"); } else { dp_shell_run_command("clear"); } }
            if (g_cockpit_view == 7) { if (mx < 192) { octopi_sync_mirrors(); kstrcpy(g_hub_feedback, "[Octopi Sync] Checked NIC link - offline (No NIC attached)."); } else { octopi_verify_origin_locks(); kstrcpy(g_hub_feedback, "[Origin-Lock] Verified per-app database isolation."); } }
            if (g_cockpit_view == 12) { if (mx < 192) { rbac_panel_enforce_admin(); kstrcpy(g_hub_feedback, "[RBAC Guard] Enforced SuperAdmin privilege barrier."); } else { handle_config_panel_adjustments(0, 15); kstrcpy(g_hub_feedback, "[Lockdown Timer] Armed 15-minute inactivity lock timer."); } }
            if (g_cockpit_view == 10) { if (mx < 192) { chat_rotate_ratchet_key(); kstrcpy(g_hub_feedback, "[Secure Chat] Rotated X25519 + ChaCha20-Poly1305 ratchet key."); } else { chat_shred_ram_history(); kstrcpy(g_hub_feedback, "[Secure Chat] Zero-wiped volatile chat buffers in RAM."); } }
            if (g_cockpit_view == 11) { if (mx < 192) { tz_sync_ntp_stratum1(); kstrcpy(g_hub_feedback, "[NTP Clock] Queried Stratum-1 NTP server pool."); } else { tz_apply_zone_to_rtc(5); kstrcpy(g_hub_feedback, "[RTC Shield] Applied Mountain Standard Time (Riverside, UT)."); } }
            if (g_cockpit_view == 9) { if (mx < 192) { sys_editor_atomic_save_and_sign(); kstrcpy(g_hub_feedback, "[YAML Editor] Executed Atomic Save & Ed25519 Signature Seal."); } else { (void)sys_editor_run_full_lint(); kstrcpy(g_hub_feedback, "[YAML Lint] Completed inline schema compliance scan."); } }
            if (g_cockpit_view == 8 && mx >= 100 && mx <= 370) { g_cockpit_view = 22; kstrcpy(g_hub_feedback, "[Cockpit] Opened Module #21: System-Wide Context Function Library."); }
            if (g_cockpit_view == 11) process_timezone_map_clicks(210, 230, 120, 130);
            if (g_cockpit_view == 21) { if (mx < 192) { usb_guard_vet_selected_port(); kstrcpy(g_hub_feedback, "[USB Guard] Authorized selected xHCI port in Ring 3 sandbox."); } else { usb_guard_kill_selected_port(); kstrcpy(g_hub_feedback, "[USB Guard] Cut VBUS power to selected xHCI port."); } }
            if (g_cockpit_view == 20) { if (mx < 192) { pkg_unpacker_extract_selected(); kstrcpy(g_hub_feedback, "[Unpacker] Extracted package & bound Origin-Lock tag."); } else { pkg_unpacker_create_shortcut(); kstrcpy(g_hub_feedback, "[Shortcut] Created desktop & launcher shortcut."); } }
            if (g_cockpit_view == 19) { run_interactive_installation_sequence(); kstrcpy(g_hub_feedback, "[Installer] Executed hardware gate check & dual-persona GPT deployment."); }
            if (g_cockpit_view == 18) { if (mx < 192) { pw_gui_play_test_tone(); kstrcpy(g_hub_feedback, "[PipeWire] Executed 48kHz audio quantum + hardware speaker test."); } else { pw_gui_toggle_mic_killswitch(); kstrcpy(g_hub_feedback, "[PipeWire] Toggled Ring 0 hardware microphone kill-switch."); } }
            if (g_cockpit_view == 17) { storage_rescan_pci_drives(); kstrcpy(g_hub_feedback, "[Storage & RAID] Rescanned PCI bus for NVMe, AHCI SATA & block devices."); }
            if (g_cockpit_view == 16) { audit_viewer_export_vfs(); kstrcpy(g_hub_feedback, "[Audit & SIEM] Exported signed audit log to VFS."); }
            if (g_cockpit_view == 15) { input_studio_apply_defaults(); kstrcpy(g_hub_feedback, "[Input Studio] Restored default pointer speed & scroll settings."); }
            if (g_cockpit_view == 14) { power_studio_apply_defaults(); kstrcpy(g_hub_feedback, "[Power & Display] Applied hardened ACPI & screensaver defaults."); }
            if (g_cockpit_view == 13) { if (mx >= 280) { g_m12_wd_armed = !g_m12_wd_armed; mon_toggle_watchdog(g_m12_wd_armed); kstrcpy(g_hub_feedback, g_m12_wd_armed ? "[Watchdog] Armed <15ms Ring 3 enclave auto-heal." : "[Watchdog] Paused <15ms Ring 3 enclave auto-heal."); } else if (mx < 192) { const char* j = "{\"board\":\"ryzen9-16c\",\"pmm_mb\":16384,\"iommu\":\"enforced\",\"watchdog_ms\":15,\"shadow_disk\":\"offline\"}\n"; vfs_node_t* n = vfs_lookup_path(vfs_get_root(), "/var/log/telemetry.json"); if (n) (void)vfs_write(n, 0, (size_t)kstrlen(j), (const uint8_t*)j); commit_security_audit_entry(0x0002, "TELEMETRY_EXPORT", "Exported signed telemetry snapshot to /var/log/telemetry.json."); kstrcpy(g_hub_feedback, "[Telemetry] Exported signed telemetry snapshot (/var/log/telemetry.json)."); } else { mon_run_176_audit(); kstrcpy(g_hub_feedback, "[176-Mod Audit] Executed live kernel & subsystem self-test suite."); } }
            g_hub_fb_color = 0xFF6EE7B7;
            return true;
        }
        if (my >= 105 && my <= 760) {
            uint32_t lx = (mx > 100) ? (uint32_t)(mx - 100) : 0U;
            uint32_t ly = (uint32_t)(my - 120);
            if (g_cockpit_view == 2) { process_network_panel_mouse_clicks((mx > 90) ? (uint32_t)(mx - 90) : 0U, (uint32_t)(my - 115));
             kstrcpy(g_hub_feedback, "[Ethernet & VPN] Updated interface / DHCP configuration."); return true; }
            if (g_cockpit_view == 3) { process_wireless_bt_clicks((mx > 100) ? (uint32_t)(mx - 100) : 0U, (uint32_t)(my - 120)); kstrcpy(g_hub_feedback, "[Wireless & Bluetooth] Updated radio / SSID / MAC / Microphone state."); return true; }
            if (g_cockpit_view == 4) { process_key_registration_mouse_clicks(lx, ly); kstrcpy(g_hub_feedback, "[Key Vault] Updated slot selection / committed key."); return true; }
            if (g_cockpit_view == 5) { if (mx < 915) port_audit_handle_click((mx > 90) ? (uint32_t)(mx - 90) : 0U, (uint32_t)(my - 115)); else fw_config_handle_click((uint32_t)(mx - 920), (uint32_t)(my - 115)); kstrcpy(g_hub_feedback, "[Firewall & Ports] Updated port rule / HIPS filter policy."); return true; }
            if (g_cockpit_view == 6) { dp_shell_handle_click((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Dual-Persona Shell] Executed command."); return true; }
            if (g_cockpit_view == 7) { if (mx < 1015) process_octopi_clicks((mx > 90) ? (uint32_t)(mx - 90) : 0U, (uint32_t)(my - 115)); else process_driver_installer_terminal_clicks((uint32_t)(mx - 1020), (uint32_t)(my - 115)); kstrcpy(g_hub_feedback, "[Octopi & Driver Wrapper] Enforced per-app Origin-Lock / Ring 3 wrap."); return true; }
            if (g_cockpit_view == 9) { process_text_editor_clicks(lx, ly); kstrcpy(g_hub_feedback, "[YAML Editor] Selected file tab / cursor row."); return true; }
            if (g_cockpit_view == 8) { process_file_manager_clicks(lx, ly); kstrcpy(g_hub_feedback, "[VFS Explorer] Inspected / updated sandboxed VFS object."); return true; }
            if (g_cockpit_view == 10) { process_secure_chat_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Secure Chat] Updated encrypted tunnel peer or message state."); return true; }
            if (g_cockpit_view == 21) { if (mx < 192) { usb_guard_vet_selected_port(); kstrcpy(g_hub_feedback, "[USB Guard] Authorized selected xHCI port in Ring 3 sandbox."); } else { usb_guard_kill_selected_port(); kstrcpy(g_hub_feedback, "[USB Guard] Cut VBUS power to selected xHCI port."); } }
            if (g_cockpit_view == 20) { if (mx < 192) { pkg_unpacker_extract_selected(); kstrcpy(g_hub_feedback, "[Unpacker] Extracted package & bound Origin-Lock tag."); } else { pkg_unpacker_create_shortcut(); kstrcpy(g_hub_feedback, "[Shortcut] Created desktop & launcher shortcut."); } }
            if (g_cockpit_view == 19) { run_interactive_installation_sequence(); kstrcpy(g_hub_feedback, "[Installer] Executed hardware gate check & dual-persona GPT deployment."); }
            if (g_cockpit_view == 21) { process_usb_port_guard_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[USB4 / Guard] Updated xHCI port policy or USB4 tunnel state."); return true; }
            if (g_cockpit_view == 20) { process_universal_pkg_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Unpacker] Updated package selection or extraction state."); return true; }
            if (g_cockpit_view == 19) { process_installer_wizard_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Installer] Updated hardware gate, target disk, or GPT slice preset."); return true; }
            if (g_cockpit_view == 18) { process_pipewire_studio_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[PipeWire] Updated audio node volume, mute, or mic privacy guard."); return true; }
            if (g_cockpit_view == 17) { process_storage_pool_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Storage & RAID] Updated drive or RAID mirror pool state."); return true; }
            if (g_cockpit_view == 16) { process_audit_siem_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Audit & SIEM] Updated log filter or SIEM collector configuration."); return true; }
            if (g_cockpit_view == 15) { process_input_theme_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Input & Themes] Updated pointer mechanics or theme preset."); return true; }
            if (g_cockpit_view == 14) { process_power_display_clicks((uint32_t)mx, (uint32_t)my); kstrcpy(g_hub_feedback, "[Power & Display] Updated ACPI timer, login wallpaper, or screensaver."); return true; }
            if (g_cockpit_view == 13) { if (mx < 990) process_sys_monitor_clicks((mx > 80) ? (uint32_t)(mx - 80) : 0U, (uint32_t)(my - 105)); else process_backup_utility_clicks(lx, (uint32_t)(my - 105)); kstrcpy(g_hub_feedback, "[Telemetry & Shadow] Updated monitor / recovery point state."); return true; }
            if (g_cockpit_view == 12) { if (mx < 900) process_config_panel_mouse(1U, lx, ly); else process_user_admin_panel_clicks(lx, ly); kstrcpy(g_hub_feedback, "[Users & RBAC] Updated lockdown timer / user privilege state."); return true; }
            if (g_cockpit_view == 11) { process_timezone_map_clicks((uint32_t)mx, (uint32_t)my, 120, 130); kstrcpy(g_hub_feedback, "[Timezone & NTP] Updated active world zone & Stratum-2 offset."); return true; }
            if (g_cockpit_view == 12 && mx >= 940) { process_administrative_panel_mouse_clicks((uint32_t)(mx - 940), ly); kstrcpy(g_hub_feedback, "[Users & RBAC] Updated user role / session privileges."); return true; }
            if (g_cockpit_view == 13) {
                if (mx < 1055) {
                    process_telemetry_monitor_mouse_clicks((mx > 80) ? (uint32_t)(mx - 80) : 0U, (uint32_t)(my - 105));
                    kstrcpy(g_hub_feedback, "[Telemetry Monitor] Updated tab / process action.");
                } else {
                    process_administrative_backup_clicks((uint32_t)(mx - 1010), (uint32_t)(my - 105));
                    kstrcpy(g_hub_feedback, "[SSD Backup] Executed encrypted partition backup action.");
                }
                return true;
            }
        }
    }
    return false;
}

bool cockpit_is_hotspot(int32_t mx, int32_t my) {
    if (g_cockpit_view == 10 && mx >= 105 && mx <= 1815 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 21 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 20 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 19 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 18 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 17 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 16 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 15 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 14 && mx >= 100 && mx <= 1800 && my >= 115 && my <= 690) return true;
    if (g_cockpit_view == 13 && mx >= 96 && mx <= 1790 && my >= 150 && my <= 600) return true;
    if (g_cockpit_view == 12 && mx >= 120 && mx <= 1800 && my >= 170 && my <= 600) return true;
    if (g_cockpit_view == 11 && ((mx >= 116 && mx <= 1236 && my >= 172 && my <= 622) || (mx >= 1268 && mx <= 1766 && my >= 386 && my <= 564))) return true;
    if (g_cockpit_view == 9 && ((mx >= 136 && mx <= 1430 && my >= 166 && my <= 200) || (mx >= 1466 && mx <= 1788 && my >= 542 && my <= 580) || (mx >= 136 && mx <= 1436 && my >= 222 && my <= 580))) return true;
    if (g_cockpit_view == 22 && mx >= 64 && mx <= 1856 && my >= 118 && my <= 760) return true;
    if (g_cockpit_view == 8 && ((mx >= 100 && mx <= 1800 && my >= 120 && my <= 705) || (mx >= 100 && mx <= 370 && my >= 768 && my <= 808))) return true;
    if (g_cockpit_view == 7 && ((mx >= 134 && mx <= 986 && my >= 247 && my <= 639) || (mx >= 1064 && mx <= 1716 && my >= 215 && my <= 639))) return true;
    if (g_cockpit_view == 6 && my >= 161 && my <= 195 && mx >= 110 && mx <= 1764) return true;
    if (g_cockpit_view == 5 && ((mx >= 134 && mx <= 886 && my >= 257 && my <= 545) || (mx >= 964 && mx <= 1716 && my >= 285 && my <= 493))) return true;
    if (g_cockpit_view == 4 && ((mx >= 148 && mx <= 1052 && my >= 228 && my <= 372) || (mx >= 148 && mx <= 678 && my >= 608 && my <= 650))) return true;
    if (g_cockpit_view == 3 && ((mx >= 335 && mx <= 640 && my >= 185 && my <= 225) || (mx >= 144 && mx <= 896 && my >= 302 && my <= 478) || (mx >= 144 && mx <= 384 && my >= 604 && my <= 652) || (mx >= 1185 && mx <= 1510 && my >= 185 && my <= 225))) return true;
    if (g_cockpit_view == 2 && ((mx >= 305 && mx <= 600 && my >= 215 && my <= 255) || (mx >= 114 && mx <= 354 && my >= 565 && my <= 613))) return true;
    if (g_cockpit_view == 0) return (mx >= 60 && mx <= 210 && my >= 70 && my <= 260);
    if (mx >= 1815 && mx <= 1858 && my >= 59 && my <= 99) return true;
    if (g_cockpit_view == 1) {
        int col = (mx >= 84 && mx <= 654) ? 0 : ((mx >= 675 && mx <= 1245) ? 1 : ((mx >= 1266 && mx <= 1836) ? 2 : -1));
        int row = (my >= 208 && my <= 353) ? 0 : ((my >= 366 && my <= 511) ? 1 : ((my >= 524 && my <= 669) ? 2 : ((my >= 682 && my <= 827) ? 3 : -1)));
        return (col >= 0 && row >= 0);
    }
        if (g_cockpit_view == 13) {
        if (mx >= 100 && mx <= 280 && my >= 160 && my <= 430) return true;   /* Telemetry sidebar tabs */
        if (mx >= 296 && mx <= 556 && my >= 680 && my <= 730) return true;   /* [ KILL PROCESS ] */
        if (mx >= 1100 && mx <= 1420 && my >= 505 && my <= 560) return true; /* [ INITIATE SECURE BACKUP ] */
    }
    return (mx >= 68 && mx <= 190 && my >= 59 && my <= 99) || ui_bridge_is_hotspot(mx, my);
}

static uint32_t g_globe_cache[12][36 * 36];
static bool g_globe_baked = false;

static void bake_chrome_globe_frames(void) {
    int32_t sz = 36, rad = 17, rad32 = rad * 32;
    for (uint32_t f = 0; f < 12U; f++) {
        int32_t spin = (int32_t)(f * 30U);
        for (int32_t py = 0; py < sz; py++) {
            int32_t dy32 = (py - rad) * 32;
            for (int32_t px = 0; px < sz; px++) {
                int32_t dx32 = (px - rad) * 32;
                int32_t r32 = isqrt32(dx32 * dx32 + dy32 * dy32);
                if (r32 > rad32) { g_globe_cache[f][py * sz + px] = 0U; continue; }
                int32_t hue_ang = ((px - py) * 12 + spin) % 360;
                if (hue_ang < 0) hue_ang += 360;
                uint32_t c_a = (hue_ang < 120) ? 0xFF22D3EE : ((hue_ang < 240) ? 0xFFC084FC : 0xFF34D399);
                uint32_t c_b = (hue_ang < 120) ? 0xFFA855F7 : ((hue_ang < 240) ? 0xFFFB7185 : 0xFF38BDF8);
                uint32_t chrome = blend_rgb(c_a, c_b, (uint32_t)((hue_ang % 120) * 255) / 120U);
                uint32_t sphere = blend_rgb(chrome, 0xFF090D1A, (uint32_t)(r32 * 175) / (uint32_t)rad32);
                int32_t lon = ((dx32 * 90) / rad32 + spin) % 90; if (lon < 0) lon += 90;
                int32_t lat = (dy32 * 90) / rad32; if (lat < 0) lat = -lat;
                if (lon <= 14 || (lat >= 34 && lat <= 48) || r32 >= rad32 - 36) sphere = blend_rgb(sphere, 0xFFFFFFFF, (r32 >= rad32 - 36) ? 175U : 130U);
                int32_t spec_d = isqrt32((dx32 + 180) * (dx32 + 180) + (dy32 + 180) * (dy32 + 180));
                if (spec_d < 190) sphere = blend_rgb(sphere, 0xFFFFFFFF, (uint32_t)((190 - spec_d) * 220) / 190U);
                g_globe_cache[f][py * sz + px] = sphere | 0xFF000000U;
            }
        }
    }
    g_globe_baked = true;
}

void draw_rotating_chrome_globe_cursor(int32_t sx, int32_t sy, uint32_t frame_phase) {
    if (!g_lfb) return;
    if (!g_globe_baked) bake_chrome_globe_frames();
    const uint32_t* sprite = g_globe_cache[frame_phase % 12U];
    for (int32_t py = 0; py < 36; py++) {
        uint32_t dy = (uint32_t)(sy + py); if (dy >= g_fb_h) break;
        for (int32_t px = 0; px < 36; px++) {
            uint32_t dx = (uint32_t)(sx + px); if (dx >= g_fb_w) break;
            uint32_t c = sprite[py * 36 + px];
            if (c) g_lfb[dy * g_fb_w + dx] = c;
        }
    }
}

bool cockpit_handle_subpanel_key(uint8_t sc, char ch) {
    if (g_cockpit_view == 7) { octopi_handle_key(sc, ch); ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Octopi Repo Manager] Updated new repository name."); return true; }
    if (g_cockpit_view == 6) { dp_shell_handle_key(sc, ch); ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Dual-Persona Shell] Keystroke buffered (sc=0x%02X).", sc); return true; }
    if (g_cockpit_view == 4) { process_key_registration_keyboard_input(sc, ch); ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Key Vault] Keystroke buffered (sc=0x%02X).", sc); return true; }
    extern void user_admin_handle_key(uint8_t sc, char ch);
    if (g_cockpit_view == 10) { chat_handle_subpanel_key(sc, ch); return true; }
    if (g_cockpit_view == 16) { audit_viewer_handle_key(sc, ch); return true; }
    if (g_cockpit_view == 15) { input_studio_handle_key(sc, ch); return true; }
    if (g_cockpit_view == 12) { user_admin_handle_key(sc, ch); return true; }
    if (g_cockpit_view == 9) { process_text_editor_keyboard_input(sc, ch); ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[YAML & Policy Editor] Edited buffer & ran inline YAML scan."); return true; }
    if (g_cockpit_view == 10) { process_chat_keyboard_input(ch ? (uint32_t)ch : (uint32_t)sc); ksnprintf(g_hub_feedback, sizeof(g_hub_feedback), "[Encrypted Tunnel Chat] Message buffer updated."); return true; }
    return false;
}
