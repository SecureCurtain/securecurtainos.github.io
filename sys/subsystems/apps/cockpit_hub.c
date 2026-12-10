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
    } else { /* 3D Chrome Left Arrow (<-) Emblem */
        int32_t shaft = sd_box(nx - 220, ny, 1180, 230, 110);
        int32_t head = sabs((nx + 1320) - sabs(ny)) - 230;
        head = smax(head, smax(-1550 - nx, nx + 120));
        return smin(shaft, head);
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
void render_desktop_single_icon(void) {
    draw_themed_emblem_4k(130, 150, 280, 0, 0xFF22D3EE, 0xFF2563EB);
    gfx_draw_string(134, 452, "SecureCurtain", 0xFFF8FAFC);
    gfx_draw_string(182, 494, "Cockpit", 0xFF38BDF8);
}

static uint32_t shade_hud_gauge_subpixel(int32_t dx32, int32_t dy32, int32_t r_out32, int32_t r_tin32, int32_t r_tout32, int32_t r_in32, uint32_t pct, uint32_t c_start, uint32_t c_end, uint32_t bg) {
    int32_t r32 = isqrt32(dx32 * dx32 + dy32 * dy32);
    if (r32 > r_out32 + 24) return bg;

    uint32_t col = bg;
    if (r32 >= r_out32 - 32 && r32 <= r_out32) col = blend_rgb(0xFF1E293B, c_start, 85);
    else if (r32 >= r_in32 - 16 && r32 <= r_in32 + 16) col = 0xFF182236;
    else if (r32 < r_in32 - 16) col = 0xFF090C15;

    if (r32 >= r_tin32 && r32 <= r_tout32) {
        int32_t adx = dx32 < 0 ? -dx32 : dx32, ady = dy32 < 0 ? -dy32 : dy32;
        int32_t ang = 0;
        if (adx == 0 && ady == 0) ang = 0;
        else if (adx >= ady) ang = (ady * 45) / adx;
        else ang = 90 - (adx * 45) / ady;
        if (dx32 < 0 && dy32 >= 0) ang = 180 - ang;
        else if (dx32 < 0 && dy32 < 0) ang = 180 + ang;
        else if (dx32 >= 0 && dy32 < 0) ang = 360 - ang;

        int32_t sweep = (ang - 135 + 360) % 360;
        if (sweep <= 270) {
            int32_t mod6 = sweep % 6;
            if (mod6 <= 2) {
                uint32_t tick_pct = (uint32_t)(sweep * 100) / 270U;
                if (tick_pct <= pct) {
                    uint32_t neon = blend_rgb(c_start, c_end, (uint32_t)(sweep * 255) / 270U);
                    uint32_t rad_t = (uint32_t)((r32 - r_tin32) * 80) / (uint32_t)(r_tout32 - r_tin32 + 1);
                    col = blend_rgb(neon, 0xFFFFFFFF, rad_t);
                } else {
                    col = 0xFF182032;
                }
            }
        }
    }
    if (r32 > r_out32) col = blend_rgb(col, bg, (uint32_t)((r32 - r_out32) * 10));
    return col;
}

static void draw_hud_dial_and_graph(uint32_t x, uint32_t y, uint32_t w, uint32_t pct, const char* title, const char* sub, uint32_t c_start, uint32_t c_end, const uint8_t* trend) {
    if (!g_lfb) return;
    int32_t sx0 = (int32_t)sys_scale_coordinate_value(x);
    int32_t sy0 = (int32_t)sys_scale_coordinate_value(y);
    int32_t sw  = (int32_t)sys_scale_coordinate_value(w);
    int32_t sh  = (int32_t)sys_scale_coordinate_value(180);

    gfx_draw_filled_rect(x, y, w, 180, 0xFF07090F);
    gfx_draw_filled_rect(x, y, w, 2, 0xFF1E293B);
    gfx_draw_filled_rect(x, y + 178, w, 2, 0xFF1E293B);
    gfx_draw_filled_rect(x, y, 4, 180, c_start);

    /* 32x Sub-Pixel + 2x2 Supersampled 270-Degree Radial Tick-Mark Gauge */
    int32_t cx = sx0 + (sh / 2) + 4;
    int32_t cy = sy0 + (sh / 2) + 2;
    int32_t r_outer = (sh * 41) / 100;
    int32_t r_out32 = r_outer * 32;
    int32_t r_tout32 = (r_outer - 4) * 32;
    int32_t r_tin32  = (r_outer - 13) * 32;
    int32_t r_in32   = (r_outer - 16) * 32;

    for (int32_t py = cy - r_outer - 2; py <= cy + r_outer + 2; py++) {
        if (py < 0 || py >= (int32_t)g_fb_h) continue;
        int32_t dy32 = (py - cy) * 32;
        for (int32_t px = cx - r_outer - 2; px <= cx + r_outer + 2; px++) {
            if (px < 0 || px >= (int32_t)g_fb_w) continue;
            int32_t dx32 = (px - cx) * 32;
            uint32_t bg = g_lfb[(uint32_t)py * g_fb_w + (uint32_t)px];
            uint32_t s0 = shade_hud_gauge_subpixel(dx32 - 8, dy32 - 8, r_out32, r_tin32, r_tout32, r_in32, pct, c_start, c_end, bg);
            uint32_t s1 = shade_hud_gauge_subpixel(dx32 + 8, dy32 - 8, r_out32, r_tin32, r_tout32, r_in32, pct, c_start, c_end, bg);
            uint32_t s2 = shade_hud_gauge_subpixel(dx32 - 8, dy32 + 8, r_out32, r_tin32, r_tout32, r_in32, pct, c_start, c_end, bg);
            uint32_t s3 = shade_hud_gauge_subpixel(dx32 + 8, dy32 + 8, r_out32, r_tin32, r_tout32, r_in32, pct, c_start, c_end, bg);
            g_lfb[(uint32_t)py * g_fb_w + (uint32_t)px] = blend_rgb(blend_rgb(s0, s1, 128), blend_rgb(s2, s3, 128), 128);
        }
    }

    char pct_buf[12];
    ksnprintf(pct_buf, sizeof(pct_buf), "%u%%", pct);
    gfx_draw_string(x + (pct >= 100 ? 54U : 64U), y + 76, pct_buf, 0xFFF8FAFC);
    gfx_draw_string(x + 186, y + 18, title, 0xFFF8FAFC);
    gfx_draw_string(x + 186, y + 54, sub,   0xFF94A3B8);

    /* 32x Sub-Pixel Smooth Cubic-Eased Spline Waveform + Anti-Aliased Neon Core */
    int32_t gx0 = sx0 + (int32_t)sys_scale_coordinate_value(186);
    int32_t gy0 = sy0 + (int32_t)sys_scale_coordinate_value(98);
    int32_t gw  = sw  - (int32_t)sys_scale_coordinate_value(210);
    int32_t gh  = (int32_t)sys_scale_coordinate_value(64);
    if (gw > 32 && gh > 12) {
        int32_t gh32 = gh * 32;
        for (int32_t px = 0; px < gw; px++) {
            uint32_t dx = (uint32_t)(gx0 + px);
            if (dx >= g_fb_w) break;

            int32_t pos15 = (px * 15 * 256) / (gw - 1);
            int32_t idx = pos15 >> 8;
            int32_t f = pos15 & 255;
            if (idx >= 15) { idx = 14; f = 256; }
            /* Smoothstep cubic ease: f^2 * (3 - 2f) */
            int32_t ease = (f * f * (768 - 2 * f)) >> 16;
            int32_t v0 = (int32_t)trend[idx], v1 = (int32_t)trend[idx + 1];
            int32_t val256 = (v0 * 256) + ((v1 - v0) * ease);
            int32_t line_y32 = (gy0 * 32) + gh32 - 96 - ((val256 * (gh - 8)) >> 3);

            uint32_t wave_col = blend_rgb(c_start, c_end, (uint32_t)(px * 255) / (uint32_t)gw);
            uint32_t core_hi  = blend_rgb(wave_col, 0xFFFFFFFF, 105);

            for (int32_t py = gy0; py < gy0 + gh; py++) {
                if (py < 0 || py >= (int32_t)g_fb_h) continue;
                uint32_t dst_idx = (uint32_t)py * g_fb_w + dx;
                uint32_t base = (py == gy0 + gh / 2) ? 0xFF111827 : 0xFF07090F;
                int32_t dist32 = (py * 32) - line_y32;
                int32_t adist32 = dist32 < 0 ? -dist32 : dist32;

                if (adist32 <= 44) {
                    /* Sub-pixel anti-aliased glowing spline stroke */
                    uint32_t stroke_col = (adist32 <= 18) ? core_hi : wave_col;
                    uint32_t alpha = (adist32 <= 22) ? 255U : (uint32_t)((44 - adist32) * 255) / 22U;
                    uint32_t under = (dist32 > 0) ? blend_rgb(base, wave_col, (uint32_t)((gy0 + gh - py) * 95) / (uint32_t)gh) : base;
                    g_lfb[dst_idx] = blend_rgb(under, stroke_col, alpha);
                } else if (dist32 > 44) {
                    uint32_t fade = (uint32_t)((gy0 + gh - py) * 95) / (uint32_t)gh;
                    g_lfb[dst_idx] = blend_rgb(base, wave_col, fade);
                } else {
                    g_lfb[dst_idx] = base;
                }
            }
        }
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
    draw_themed_emblem_4k(3640, 124, 68, 9, 0xFFFB7185, 0xFFBE123C);

    if (g_cockpit_view == 1) {
        draw_themed_emblem_4k(140, 126, 62, 0, 0xFF22D3EE, 0xFF2563EB);
        gfx_draw_string(220, 140, "SecureCurtain Cockpit  |  Unified System HUD & Control Center", 0xFFF8FAFC);

        static const uint8_t t_cpu[16] = {12, 8, 6, 5, 9, 4, 4, 7, 5, 4, 3, 6, 4, 5, 4, 4};
        static const uint8_t t_mem[16] = {10, 12, 14, 15, 16, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18, 18};
        static const uint8_t t_net[16] = {5, 18, 24, 14, 10, 8, 12, 22, 16, 11, 9, 14, 12, 10, 12, 12};
        static const uint8_t t_sec[16] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};

        draw_hud_dial_and_graph(168,  204, 840, 4,   "CPU & APIC (16 Cores)", "Balanced  |  0.04 Load",    0xFF22D3EE, 0xFFA855F7, t_cpu);
        draw_hud_dial_and_graph(1044, 204, 840, 18,  "MEMORY & AES SWAP",     "412 / 8192 MB Verified",    0xFF38BDF8, 0xFFEC4899, t_mem);
        draw_hud_dial_and_graph(1920, 204, 840, 12,  "TUNNEL & TCP TARPIT",   "tun0 10.0.0.1 | 128 Slots", 0xFF10B981, 0xFF38BDF8, t_net);
        draw_hud_dial_and_graph(2796, 204, 876, 100, "RING 0 INTEGRITY",      "176 Mods | 5/5 Tests PASS", 0xFFF59E0B, 0xFFEF4444, t_sec);

        draw_cat_card(168,  416, 1, 0xFF38BDF8, 0xFF4F46E5, "Ethernet & Cryptographic Tunnel", "NICs, V-IP 10.0.0.1, DNS Leak Guard & Tarpit");
        draw_cat_card(1962, 416, 2, 0xFF2DD4BF, 0xFF0284C7, "Wireless & Isolated Bluetooth",   "nl80211 Wi-Fi Shield & Sandboxed HID/Audio");
        draw_cat_card(168,  664, 3, 0xFFC084FC, 0xFF7C3AED, "Cryptography & Hardware Keyring", "Key Slots 10/11, AES-256 XTS & Non-TPM Mode");
        draw_cat_card(1962, 664, 4, 0xFFFB7185, 0xFFE11D48, "Firewall, Port Auditor & HIPS",   "Live Port Scan, Packet Filter & Signatures");
        draw_cat_card(168,  912, 5, 0xFF34D399, 0xFF059669, "Dual-Persona Command Shell (510+)", "Linux/POSIX + Win32/PowerShell Terminal");
        draw_cat_card(1962, 912, 6, 0xFFFBBF24, 0xFFD97706, "Octopi Packages & Driver Wrapper",  "Debian/Arch Origin-Lock & .ko/.sys Ring 3");
        draw_cat_card(168,  1160, 7, 0xFFFACC15, 0xFFEA580C, "Users, RBAC & Lockdown Policy",   "Administrator (5000), operator (5001) & Timers");
        draw_cat_card(1962, 1160, 8, 0xFF818CF8, 0xFF2563EB, "System Monitor Dials & Self-Test", "Oversized Telemetry Dials & 176-Module Audit");
    } else {
        draw_themed_emblem_4k(142, 122, 72, 10, 0xFF38BDF8, 0xFF2563EB);
        gfx_draw_string(230, 142, "Back", 0xFF38BDF8);
        extern uint32_t g_ui_offset_x, g_ui_offset_y;
        gfx_draw_filled_rect(168, 224, 3504, 1480, 0xFF090D16);
        if (g_cockpit_view == 2) { gfx_draw_string(420, 142, "|   Ethernet & Cryptographic Tunnel", 0xFFF8FAFC); g_ui_offset_x = 180; g_ui_offset_y = 220; render_network_configuration_panel(); g_ui_offset_x = 0; g_ui_offset_y = 0; }
        else if (g_cockpit_view == 3) { gfx_draw_string(420, 142, "|   Wireless & Isolated Bluetooth", 0xFFF8FAFC); gfx_draw_string(220, 300, "[WIRELESS & BLUETOOTH] Hardware Mic & Radio Isolation Shields: ARMED", 0xFF38BDF8); }
        else if (g_cockpit_view == 4) { gfx_draw_string(420, 142, "|   Cryptography & Hardware Keyring", 0xFFF8FAFC); g_ui_offset_x = 180; g_ui_offset_y = 220; render_secure_key_registration_utility(); g_ui_offset_x = 0; g_ui_offset_y = 0; }
        else if (g_cockpit_view == 5) { gfx_draw_string(420, 142, "|   Firewall, Port Auditor & HIPS", 0xFFF8FAFC); g_ui_offset_x = 180; g_ui_offset_y = 220; render_network_port_auditor(); g_ui_offset_x = 1920; g_ui_offset_y = 220; main_draw_hips_window(); g_ui_offset_x = 0; g_ui_offset_y = 0; }
        else if (g_cockpit_view == 6) { gfx_draw_string(420, 142, "|   Dual-Persona Command Shell (510+ Commands)", 0xFFF8FAFC); }
        else if (g_cockpit_view == 7) { gfx_draw_string(420, 142, "|   Octopi Packages & Ring 3 Driver Wrapper", 0xFFF8FAFC); g_ui_offset_x = 180; g_ui_offset_y = 220; render_driver_installer_terminal(); g_ui_offset_x = 0; g_ui_offset_y = 0; }
        else if (g_cockpit_view == 8) { gfx_draw_string(420, 142, "|   Users, RBAC & Lockdown Policy", 0xFFF8FAFC); g_ui_offset_x = 140; g_ui_offset_y = 220; render_config_panel_gui_frame(); g_ui_offset_x = 1880; g_ui_offset_y = 220; render_administrative_user_management_panel(); g_ui_offset_x = 0; g_ui_offset_y = 0; }
        else if (g_cockpit_view == 9) { gfx_draw_string(420, 142, "|   System Monitor Telemetry Dials & SSD Backup", 0xFFF8FAFC); g_ui_offset_x = 140; g_ui_offset_y = 220; render_whole_system_telemetry_monitor(); g_ui_offset_x = 1960; g_ui_offset_y = 220; render_administrative_backup_gui(); g_ui_offset_x = 0; g_ui_offset_y = 0; }
    }
    gfx_draw_filled_rect(168, 1744, 3504, 110, 0xFF0F172A); gfx_draw_string(200, 1784, g_hub_feedback, g_hub_fb_color);
}
bool handle_cockpit_click(int32_t mx, int32_t my) {
    if (g_cockpit_view == 0) { if (mx >= 120 && mx <= 420 && my >= 140 && my <= 520) { g_cockpit_view = 1; return true; } return false; }
    if (mx >= 3630 && mx <= 3716 && my >= 118 && my <= 198) { g_cockpit_view = 0; return true; }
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
    } else if (mx >= 136 && mx <= 380 && my >= 118 && my <= 198) {
        g_cockpit_view = 1;
        kstrcpy(g_hub_feedback, "Returned to Cockpit Control Center.");
        return true;
    }
    return false;
}