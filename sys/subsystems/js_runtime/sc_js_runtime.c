#include "sc_js_runtime.h"
#include "duk_freestanding_shims.h"
#include "duktape.h"
#include "tux_bundle.h"
extern int32_t pw_submit_pcm_stream_quantum(uint32_t stream_id, const int16_t* interleaved_pcm, uint32_t frames);

extern volatile uint32_t* g_lfb;
extern uint32_t g_fb_w, g_fb_h;
extern uint32_t sys_scale_coordinate_value(uint32_t v);

static duk_context* g_duk = (duk_context*)0;
static char g_js_last_err[96] = "JS/TS Runtime Ready";
const char* sc_js_get_last_error(void) { return g_js_last_err; }
static void sc_capture_duk_err(duk_context* ctx) {
    duk_get_prop_string(ctx, -1, "message");
    const char* m = duk_is_string(ctx, -1) ? duk_get_string(ctx, -1) : duk_safe_to_string(ctx, -2);
    int i = 0;
    while (m && m[i] && i < 110) { g_js_last_err[i] = m[i]; i++; }
    g_js_last_err[i] = 0;
    duk_pop(ctx);
}
static uint32_t g_vp_x = 0, g_vp_y = 0, g_vp_w = 800, g_vp_h = 500;

static void* sc_duk_alloc(void* udata, duk_size_t size) { (void)udata; return duk_fs_malloc((size_t)size); }
static void* sc_duk_realloc(void* udata, void* ptr, duk_size_t size) { (void)udata; return duk_fs_realloc(ptr, (size_t)size); }
static void  sc_duk_free(void* udata, void* ptr) { (void)udata; duk_fs_free(ptr); }

static inline void sc_put_px_alpha(uint32_t sx, uint32_t sy, uint32_t fg) {
    if (!g_lfb || sx >= g_fb_w || sy >= g_fb_h) return;
    uint32_t a = (fg >> 24) & 0xFFU;
    if (a == 0U) return;
    if (a >= 250U) { g_lfb[sy * g_fb_w + sx] = fg | 0xFF000000U; return; }
    uint32_t bg = g_lfb[sy * g_fb_w + sx];
    uint32_t inv = 255U - a;
    uint32_t r = (((fg >> 16) & 0xFFU) * a + ((bg >> 16) & 0xFFU) * inv) / 255U;
    uint32_t g = (((fg >> 8)  & 0xFFU) * a + ((bg >> 8)  & 0xFFU) * inv) / 255U;
    uint32_t b = (( fg        & 0xFFU) * a + ( bg        & 0xFFU) * inv) / 255U;
    g_lfb[sy * g_fb_w + sx] = 0xFF000000U | (r << 16) | (g << 8) | b;
}

static duk_ret_t js_sc_gfx_rect(duk_context* ctx) {
    double x = duk_get_number(ctx, 0), y = duk_get_number(ctx, 1);
    double w = duk_get_number(ctx, 2), h = duk_get_number(ctx, 3);
    uint32_t col = (uint32_t)duk_get_uint(ctx, 4);
    if (w <= 0.0 || h <= 0.0) return 0;
    uint32_t x0 = sys_scale_coordinate_value(g_vp_x + (uint32_t)(x < 0 ? 0 : x));
    uint32_t y0 = sys_scale_coordinate_value(g_vp_y + (uint32_t)(y < 0 ? 0 : y));
    uint32_t x1 = sys_scale_coordinate_value(g_vp_x + (uint32_t)(x + w));
    uint32_t y1 = sys_scale_coordinate_value(g_vp_y + (uint32_t)(y + h));
    for (uint32_t py = y0; py < y1 && py < g_fb_h; py++)
        for (uint32_t px = x0; px < x1 && px < g_fb_w; px++)
            sc_put_px_alpha(px, py, col);
    return 0;
}

static duk_ret_t js_sc_gfx_ellipse(duk_context* ctx) {
    double cx = duk_get_number(ctx, 0), cy = duk_get_number(ctx, 1);
    double rx = duk_get_number(ctx, 2), ry = duk_get_number(ctx, 3);
    uint32_t col = (uint32_t)duk_get_uint(ctx, 4);
    if (rx <= 0.5 || ry <= 0.5) return 0;
    int ix0 = (int)(cx - rx), ix1 = (int)(cx + rx);
    int iy0 = (int)(cy - ry), iy1 = (int)(cy + ry);
    double inv_rx2 = 1.0 / (rx * rx), inv_ry2 = 1.0 / (ry * ry);
    for (int py = iy0; py <= iy1; py++) {
        if (py < 0 || (uint32_t)py >= g_vp_h) continue;
        double dy = (double)py - cy;
        for (int px = ix0; px <= ix1; px++) {
            if (px < 0 || (uint32_t)px >= g_vp_w) continue;
            double dx = (double)px - cx;
            if ((dx * dx * inv_rx2 + dy * dy * inv_ry2) <= 1.0) {
                sc_put_px_alpha(sys_scale_coordinate_value(g_vp_x + (uint32_t)px),
                                sys_scale_coordinate_value(g_vp_y + (uint32_t)py), col);
            }
        }
    }
    return 0;
}

static duk_ret_t js_sc_gfx_tri(duk_context* ctx) {
    double x0 = duk_get_number(ctx, 0), y0 = duk_get_number(ctx, 1);
    double x1 = duk_get_number(ctx, 2), y1 = duk_get_number(ctx, 3);
    double x2 = duk_get_number(ctx, 4), y2 = duk_get_number(ctx, 5);
    uint32_t col = (uint32_t)duk_get_uint(ctx, 6);
    int minx = (int)(x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2));
    int maxx = (int)(x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2));
    int miny = (int)(y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2));
    int maxy = (int)(y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2));
    for (int py = miny; py <= maxy; py++) {
        if (py < 0 || (uint32_t)py >= g_vp_h) continue;
        for (int px = minx; px <= maxx; px++) {
            if (px < 0 || (uint32_t)px >= g_vp_w) continue;
            double w0 = (x1 - x0) * (py - y0) - (y1 - y0) * (px - x0);
            double w1 = (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1);
            double w2 = (x0 - x2) * (py - y2) - (y0 - y2) * (px - x2);
            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                sc_put_px_alpha(sys_scale_coordinate_value(g_vp_x + (uint32_t)px),
                                sys_scale_coordinate_value(g_vp_y + (uint32_t)py), col);
            }
        }
    }
    return 0;
}

static duk_ret_t js_sc_gfx_line(duk_context* ctx) {
    int x0 = (int)duk_get_number(ctx, 0), y0 = (int)duk_get_number(ctx, 1);
    int x1 = (int)duk_get_number(ctx, 2), y1 = (int)duk_get_number(ctx, 3);
    uint32_t col = (uint32_t)duk_get_uint(ctx, 4);
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int steps = 0; steps < 600; steps++) {
        if (x0 >= 0 && (uint32_t)x0 < g_vp_w && y0 >= 0 && (uint32_t)y0 < g_vp_h)
            sc_put_px_alpha(sys_scale_coordinate_value(g_vp_x + (uint32_t)x0),
                            sys_scale_coordinate_value(g_vp_y + (uint32_t)y0), col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    return 0;
}

static duk_ret_t js_sc_audio_tone(duk_context* ctx) {
    uint32_t freq = (uint32_t)duk_get_number(ctx, 0);
    int16_t pcm[128];
    for (int i = 0; i < 128; i++) pcm[i] = ((i * (int)(freq / 60U + 1U)) & 16) ? 1800 : -1800;
    pw_submit_pcm_stream_quantum(1, pcm, 128);
    return 0;
}

static void sc_enable_hardware_sse2(void) {
    uint64_t cr0 = 0, cr4 = 0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 = (cr0 & ~(1ULL << 2)) | (1ULL << 1);
    __asm__ volatile ("mov %0, %%cr0" :: "r"(cr0));
    __asm__ volatile ("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1ULL << 9) | (1ULL << 10);
    __asm__ volatile ("mov %0, %%cr4" :: "r"(cr4));
}
static void sc_aa_ellipse(double cx, double cy, double rx, double ry, uint32_t col) {
    if (rx <= 0.5 || ry <= 0.5) return;
    int x0 = (int)(cx - rx - 1.5), x1 = (int)(cx + rx + 1.5);
    int y0 = (int)(cy - ry - 1.5), y1 = (int)(cy + ry + 1.5);
    double inv_rx2 = 1.0 / (rx * rx), inv_ry2 = 1.0 / (ry * ry);
    uint8_t base_a = (uint8_t)((col >> 24) & 0xFFU);
    for (int py = y0; py <= y1; py++) {
        if (py < 0 || (uint32_t)py >= g_vp_h) continue;
        double dy = (double)py - cy;
        double dy2 = dy * dy * inv_ry2;
        for (int px = x0; px <= x1; px++) {
            if (px < 0 || (uint32_t)px >= g_vp_w) continue;
            double dx = (double)px - cx;
            double d = dx * dx * inv_rx2 + dy2;
            if (d <= 1.08) {
                uint32_t a = base_a;
                if (d > 0.92) {
                    double f = (1.08 - d) / 0.16;
                    if (f < 0.0) f = 0.0;
                    a = (uint32_t)((double)base_a * f);
                }
                sc_put_px_alpha(sys_scale_coordinate_value(g_vp_x + (uint32_t)px),
                                sys_scale_coordinate_value(g_vp_y + (uint32_t)py),
                                (a << 24) | (col & 0x00FFFFFFU));
            }
        }
    }
}

static void sc_fill_rect_fast(int x0, int y0, int w, int h, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    uint32_t sx0 = sys_scale_coordinate_value(g_vp_x + (uint32_t)(x0 < 0 ? 0 : x0));
    uint32_t sy0 = sys_scale_coordinate_value(g_vp_y + (uint32_t)(y0 < 0 ? 0 : y0));
    uint32_t sx1 = sys_scale_coordinate_value(g_vp_x + (uint32_t)(x0 + w));
    uint32_t sy1 = sys_scale_coordinate_value(g_vp_y + (uint32_t)(y0 + h));
    for (uint32_t py = sy0; py < sy1 && py < g_fb_h; py++)
        for (uint32_t px = sx0; px < sx1 && px < g_fb_w; px++)
            sc_put_px_alpha(px, py, col);
}

static void sc_aa_tri(double x0, double y0, double x1, double y1, double x2, double y2, uint32_t col) {
    int minx = (int)(x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2)) - 1;
    int maxx = (int)(x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2)) + 1;
    int miny = (int)(y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2)) - 1;
    int maxy = (int)(y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2)) + 1;
    for (int py = miny; py <= maxy; py++) {
        if (py < 0 || (uint32_t)py >= g_vp_h) continue;
        for (int px = minx; px <= maxx; px++) {
            if (px < 0 || (uint32_t)px >= g_vp_w) continue;
            double w0 = (x1 - x0) * ((double)py - y0) - (y1 - y0) * ((double)px - x0);
            double w1 = (x2 - x1) * ((double)py - y1) - (y2 - y1) * ((double)px - x1);
            double w2 = (x0 - x2) * ((double)py - y2) - (y0 - y2) * ((double)px - x2);
            if ((w0 >= 0.0 && w1 >= 0.0 && w2 >= 0.0) || (w0 <= 0.0 && w1 <= 0.0 && w2 <= 0.0)) {
                sc_put_px_alpha(sys_scale_coordinate_value(g_vp_x + (uint32_t)px),
                                sys_scale_coordinate_value(g_vp_y + (uint32_t)py), col);
            }
        }
    }
}

static void sc_draw_quad_curve(double x0, double y0, double cx, double cy, double x1, double y1, double r, uint32_t col) {
    for (int i = 0; i <= 14; i++) {
        double t = (double)i / 14.0, mt = 1.0 - t;
        double bx = mt * mt * x0 + 2.0 * mt * t * cx + t * t * x1;
        double by = mt * mt * y0 + 2.0 * mt * t * cy + t * t * y1;
        sc_aa_ellipse(bx, by, r, r, col);
    }
}

static void sc_draw_rot_round_rect(double cx, double cy, double lx, double ly, double rw, double rh, double cs, double sn, uint32_t col) {
    int x0 = (int)(lx + 0.5), x1 = (int)(lx + rw - 0.5);
    int y0 = (int)(ly + 0.5), y1 = (int)(ly + rh - 0.5);
    for (int yy = y0; yy <= y1; yy++) {
        for (int xx = x0; xx <= x1; xx++) {
            double rx = cx + (double)xx * cs - (double)yy * sn;
            double ry = cy + (double)xx * sn + (double)yy * cs;
            if (rx >= 0.0 && rx < (double)g_vp_w && ry >= 0.0 && ry < (double)g_vp_h) {
                sc_put_px_alpha(sys_scale_coordinate_value(g_vp_x + (uint32_t)rx),
                                sys_scale_coordinate_value(g_vp_y + (uint32_t)ry), col);
            }
        }
    }
}

static void sc_draw_win_butterfly(double bx, double by, double flapPhase, double angleDeg, double sc) {
    double flapX = duk_fs_cos(flapPhase * 6.2831853) * 0.65 + 0.35;
    double rad = angleDeg * 0.01745329;
    double cs = duk_fs_cos(rad), sn = duk_fs_sin(rad);
    double u = sc * 1.15;
    double wW = 12.0 * flapX * u; if (wW < 3.0) wW = 3.0;
    double wH = 12.0 * u;
    double inner = 2.0 * u * flapX;
    /* Left Wing: Red (#f25022) & Blue (#00a4ef) */
    sc_draw_rot_round_rect(bx, by, -(inner + wW), -14.0 * u, wW, wH, cs, sn, 0xFFF25022);
    sc_draw_rot_round_rect(bx, by, -(inner + wW),   2.0 * u, wW, wH, cs, sn, 0xFF00A4EF);
    /* Right Wing: Green (#7fba00) & Yellow (#ffb900) */
    sc_draw_rot_round_rect(bx, by,  inner,        -14.0 * u, wW, wH, cs, sn, 0xFF7FBA00);
    sc_draw_rot_round_rect(bx, by,  inner,          2.0 * u, wW, wH, cs, sn, 0xFFFFB900);
    /* Curved White Antennae (M 18 8 Q 14 2 12 3 & M 22 8 Q 26 2 28 3) */
    sc_draw_quad_curve(bx - 2.0*u, by - 12.0*u, bx - 6.0*u, by - 18.0*u, bx - 8.0*u, by - 17.0*u, 1.1*u, 0xDDFFFFFF);
    sc_draw_quad_curve(bx + 2.0*u, by - 12.0*u, bx + 6.0*u, by - 18.0*u, bx + 8.0*u, by - 17.0*u, 1.1*u, 0xDDFFFFFF);
}

static void sc_fast_solid_ellipse(int cx, int cy, int rx, int ry, uint32_t col) {
    if (rx <= 0 || ry <= 0) return;
    int64_t rx2 = (int64_t)rx * (int64_t)rx;
    int64_t ry2 = (int64_t)ry * (int64_t)ry;
    int64_t lim = rx2 * ry2;
    for (int dy = -ry; dy <= ry; dy++) {
        int py = cy + dy;
        if (py < 0 || (uint32_t)py >= g_vp_h) continue;
        int64_t rem = lim - (int64_t)dy * (int64_t)dy * rx2;
        if (rem < 0) continue;
        int dx = (int)duk_fs_sqrt((double)(rem / ry2));
        sc_fill_rect_fast(cx - dx, py, dx * 2 + 1, 1, col);
    }
}
static void sc_draw_tux_sprite(double tx, double ty, int facingRight, double runCycle, int toolId, int actId, double actProg, double sc) {
    double dir = facingRight ? 1.0 : -1.0;
    double u = sc * 0.92;
    double legOff = duk_fs_sin(runCycle * 6.2831853) * 8.0 * u; double jumpY = (actId == 1) ? (duk_fs_sin(actProg * 3.1415926) * 54.0 * u) : 0.0;
    /* Ground shadow shrinks slightly when Tux jumps! */
    sc_aa_ellipse(tx, ty - 2.0 * u, (36.0 - jumpY * 0.22) * u, 6.0 * u, 0x44000000);
    ty -= jumpY;
    /* Tux Orange Feet (cx=40+legOff, 60-legOff, cy=108, rx=14, ry=6) */
    sc_aa_ellipse(tx - 10.0 * u + legOff, ty - 8.0 * u, 14.0 * u, 6.0 * u, 0xFFF59E0B);
    sc_aa_ellipse(tx + 10.0 * u - legOff, ty - 8.0 * u, 14.0 * u, 6.0 * u, 0xFFD97706);
    /* Tux Main Black Body (cx=50, cy=65, rx=34, ry=42) & White Belly (cx=50, cy=70, rx=22, ry=30) */
    sc_aa_ellipse(tx, ty - 55.0 * u, 34.0 * u, 42.0 * u, 0xFF111827);
    sc_aa_ellipse(tx, ty - 50.0 * u, 22.0 * u, 30.0 * u, 0xFFF8FAFC);
    /* Curved Flippers: back fin balances (-dir), tool-holding fin (+dir) reaches up & forward on jump! */
    sc_draw_quad_curve(tx - dir*28.0*u, ty - 65.0*u, tx - dir*42.0*u, ty - 55.0*u, tx - dir*36.0*u, ty - 35.0*u, 5.5*u, 0xFF111827);
    if (actId == 1) sc_draw_quad_curve(tx + dir*28.0*u, ty - 66.0*u, tx + dir*42.0*u, ty - 84.0*u, tx + dir*34.0*u, ty - 102.0*u, 5.5*u, 0xFF111827);
    else            sc_draw_quad_curve(tx + dir*28.0*u, ty - 62.0*u, tx + dir*38.0*u, ty - 54.0*u, tx + dir*32.0*u, ty - 42.0*u, 5.5*u, 0xFF111827);
    /* Tux Eyes (cx=44, 56, cy=40, rx=6, ry=8) & Pupils (r=3) */
    sc_aa_ellipse(tx - 6.0 * u, ty - 80.0 * u, 6.0 * u, 8.0 * u, 0xFFFFFFFF);
    sc_aa_ellipse(tx + 6.0 * u, ty - 80.0 * u, 6.0 * u, 8.0 * u, 0xFFFFFFFF);
    sc_aa_ellipse(tx - 6.0 * u + dir * 2.0 * u, ty - 80.0 * u, 3.0 * u, 3.0 * u, 0xFF000000);
    sc_aa_ellipse(tx + 6.0 * u + dir * 2.0 * u, ty - 80.0 * u, 3.0 * u, 3.0 * u, 0xFF000000);
    /* Tux Sharp Orange Triangle Beak (polygon points="44,48 56,48 50,60") */
    sc_aa_tri(tx - 6.0 * u, ty - 72.0 * u, tx + 6.0 * u, ty - 72.0 * u, tx, ty - 60.0 * u, 0xFFF59E0B);
    /* Handheld Tool: Full Overhand Whip-Swing (-45 deg windup -> +118 deg slash) */
    double rotDeg = -18.0;
    if (actId == 1) {
        if (actProg < 0.25) {
            /* Wind-up cock back behind head */
            rotDeg = -18.0 - (actProg / 0.25) * 32.0;
        } else if (actProg < 0.72) {
            /* Fast overhand whip slash forward & down! */
            double t = (actProg - 0.25) / 0.47;
            rotDeg = -50.0 + t * 168.0;
        } else {
            /* Follow-through rebound */
            double t = (actProg - 0.72) / 0.28;
            rotDeg = 118.0 - t * 65.0;
        }
    }
    double rad = (rotDeg * dir) * 0.01745329;
    double cs = duk_fs_cos(rad), sn = duk_fs_sin(rad);
    double hx = tx + dir * (actId == 1 ? 34.0 : 30.0) * u;
    double hy = ty - (actId == 1 ? (88.0 - (actProg > 0.35 ? (actProg - 0.35) * 28.0 : 0.0)) : 48.0) * u;
    double tipX = hx + sn * 58.0 * u, tipY = hy - cs * 58.0 * u;
    /* Motion swoosh arc during active forward whip */
    if (actId == 1 && actProg >= 0.25 && actProg <= 0.75) {
        double prevRad = ((rotDeg - 34.0) * dir) * 0.01745329;
        double pTipX = hx + duk_fs_sin(prevRad) * 68.0 * u;
        double pTipY = hy - duk_fs_cos(prevRad) * 68.0 * u;
        sc_draw_quad_curve(pTipX, pTipY, (pTipX + tipX)*0.5 + dir*12.0*u, (pTipY + tipY)*0.5 - 10.0*u, tipX + sn*10.0*u, tipY - cs*10.0*u, 3.2 * u, 0x88FFFFFF);
    }
    sc_draw_quad_curve(hx, hy, (hx + tipX)*0.5, (hy + tipY)*0.5, tipX, tipY, 2.4 * u, 0xFF854D0E);
    if (toolId == 1) {
        double netCx = tipX + sn * 12.0 * u, netCy = tipY - cs * 12.0 * u;
        sc_aa_ellipse(netCx, netCy, 18.0 * u, 15.0 * u, 0x7893C5FD);
        sc_aa_ellipse(netCx, netCy, 18.0 * u, 3.8 * u, 0xFF60A5FA);
    } else {
        sc_draw_rot_round_rect(tipX, tipY, -14.0 * u, -28.0 * u, 28.0 * u, 28.0 * u, cs, sn, 0xE6EF4444);
        for (int g = 1; g <= 3; g++) {
            double off = (-14.0 + g * 7.0) * u;
            sc_draw_rot_round_rect(tipX, tipY, off, -28.0 * u, 1.2 * u, 28.0 * u, cs, sn, 0xAAFFFFFF);
            sc_draw_rot_round_rect(tipX, tipY, -14.0 * u, (-28.0 + g * 7.0) * u, 28.0 * u, 1.2 * u, cs, sn, 0xAAFFFFFF);
        }
    }
}

static duk_ret_t js_sc_draw_tux_scene(duk_context* ctx) {
    double tx = duk_get_number(ctx, 0) * (double)g_vp_w;
    double ty = duk_get_number(ctx, 1) * (double)g_vp_h;
    int facing = duk_get_int(ctx, 2);
    double runCyc = duk_get_number(ctx, 3);
    int toolId = duk_get_int(ctx, 4);
    int actId = duk_get_int(ctx, 5);
    double actProg = duk_get_number(ctx, 6);
    double b0x = duk_get_number(ctx, 7) * (double)g_vp_w;
    double b0y = duk_get_number(ctx, 8) * (double)g_vp_h;
    double b0f = duk_get_number(ctx, 9);
    double b0a = duk_get_number(ctx, 10);
    double b1x = duk_get_number(ctx, 11) * (double)g_vp_w;
    double b1y = duk_get_number(ctx, 12) * (double)g_vp_h;
    double b1f = duk_get_number(ctx, 13);
    double b1a = duk_get_number(ctx, 14);

    /* Bliss Sky, Sun, Clouds & Rolling Hills */
    sc_fill_rect_fast(0, 0, (int)g_vp_w, (int)(g_vp_h * 0.46), 0xFF38BDF8);
    sc_fill_rect_fast(0, (int)(g_vp_h * 0.46), (int)g_vp_w, (int)(g_vp_h * 0.24), 0xFF7DD3FC);
    sc_aa_ellipse((double)g_vp_w * 0.88, (double)g_vp_h * 0.14, 92.0, 92.0, 0x55FCD34D);
    sc_aa_ellipse((double)g_vp_w * 0.88, (double)g_vp_h * 0.14, 60.0, 60.0, 0xFFFDE047);
    sc_aa_ellipse((double)g_vp_w * 0.16, (double)g_vp_h * 0.14, 78.0, 28.0, 0xDDFFFFFF);
    sc_aa_ellipse((double)g_vp_w * 0.21, (double)g_vp_h * 0.12, 58.0, 32.0, 0xEEFFFFFF);
    sc_aa_ellipse((double)g_vp_w * 0.60, (double)g_vp_h * 0.19, 86.0, 30.0, 0xCCFFFFFF);
    sc_fast_solid_ellipse((int)(g_vp_w * 0.28), (int)(g_vp_h * 0.94), (int)(g_vp_w * 0.60), (int)(g_vp_h * 0.34), 0xFF4ADE80);
    sc_fast_solid_ellipse((int)(g_vp_w * 0.78), (int)(g_vp_h * 0.96), (int)(g_vp_w * 0.64), (int)(g_vp_h * 0.36), 0xFF22C55E);
    sc_fill_rect_fast(0, (int)(g_vp_h * 0.85), (int)g_vp_w, (int)(g_vp_h * 0.15), 0xFF16A34A);

    double sc = (double)g_vp_h / 540.0;

    /* Render live Dust Puffs under Tux's feet (arg 15 = dustArr) */
    if (duk_is_array(ctx, 15)) {
        duk_uarridx_t dlen = (duk_uarridx_t)duk_get_length(ctx, 15);
        for (duk_uarridx_t i = 0; i + 3 < dlen; i += 4) {
            duk_get_prop_index(ctx, 15, i);     double dx = duk_get_number(ctx, -1) * (double)g_vp_w; duk_pop(ctx);
            duk_get_prop_index(ctx, 15, i + 1); double dy = duk_get_number(ctx, -1) * (double)g_vp_h - 24.0 * sc; duk_pop(ctx);
            duk_get_prop_index(ctx, 15, i + 2); double ds = duk_get_number(ctx, -1) * sc * 0.85;    duk_pop(ctx);
            duk_get_prop_index(ctx, 15, i + 3); double da = duk_get_number(ctx, -1);                duk_pop(ctx);
            uint32_t alpha = (uint32_t)(da * 190.0); if (alpha > 220U) alpha = 220U;
            sc_aa_ellipse(dx, dy, ds, ds * 0.8, (alpha << 24) | 0x00FFFFFFU);
        }
    }

    /* Render live Wing Sparkles behind the Butterflies (arg 16 = sparkArr) */
    if (duk_is_array(ctx, 16)) {
        static const uint32_t sp_cols[4] = { 0xFFF25022, 0xFF7FBA00, 0xFF00A4EF, 0xFFFFB900 };
        duk_uarridx_t slen = (duk_uarridx_t)duk_get_length(ctx, 16);
        for (duk_uarridx_t i = 0; i + 3 < slen; i += 4) {
            duk_get_prop_index(ctx, 16, i);     double sx = duk_get_number(ctx, -1) * (double)g_vp_w; duk_pop(ctx);
            duk_get_prop_index(ctx, 16, i + 1); double sy = duk_get_number(ctx, -1) * (double)g_vp_h; duk_pop(ctx);
            duk_get_prop_index(ctx, 16, i + 2); double ss = duk_get_number(ctx, -1) * sc * 0.65;    duk_pop(ctx);
            duk_get_prop_index(ctx, 16, i + 3); double sa = duk_get_number(ctx, -1);                duk_pop(ctx);
            uint32_t alpha = (uint32_t)(sa * 230.0); if (alpha > 255U) alpha = 255U;
            uint32_t rgb = sp_cols[(i / 4) & 3U] & 0x00FFFFFFU;
            sc_aa_ellipse(sx, sy, ss, ss, (alpha << 24) | rgb);
        }
    }

    sc_draw_tux_sprite(tx, ty, facing, runCyc, toolId, actId, actProg, sc);
    sc_draw_win_butterfly(b0x, b0y, b0f, b0a, sc * 1.15);
    sc_draw_win_butterfly(b1x, b1y, b1f, b1a, sc * 1.05);
    return 0;
}
void init_sc_js_runtime(void) {
    sc_enable_hardware_sse2();
    if (g_duk) return;
    g_duk = duk_create_heap(sc_duk_alloc, sc_duk_realloc, sc_duk_free, (void*)0, (duk_fatal_function)0);
    if (!g_duk) return;
    duk_push_global_object(g_duk); duk_put_global_string(g_duk, "__SC_GLOBAL__");
    duk_push_c_function(g_duk, js_sc_gfx_rect, 5);    duk_put_global_string(g_duk, "sc_gfx_rect");
    duk_push_c_function(g_duk, js_sc_gfx_ellipse, 5); duk_put_global_string(g_duk, "sc_gfx_ellipse");
    duk_push_c_function(g_duk, js_sc_gfx_tri, 7);     duk_put_global_string(g_duk, "sc_gfx_tri");
    duk_push_c_function(g_duk, js_sc_gfx_line, 5);    duk_put_global_string(g_duk, "sc_gfx_line");
    duk_push_c_function(g_duk, js_sc_audio_tone, 2);  duk_put_global_string(g_duk, "sc_audio_tone");
    duk_push_c_function(g_duk, js_sc_draw_tux_scene, 17); duk_put_global_string(g_duk, "sc_draw_tux_scene");
    (void)sc_js_eval_buffer(g_tux_js_bundle, "tux_source_bundle.js");
}

bool sc_js_eval_buffer(const char* js_code, const char* module_name) {
    if (!g_duk) init_sc_js_runtime();
    if (!g_duk || !js_code) return false;
    duk_push_string(g_duk, module_name ? module_name : "widget.js");
    if (duk_pcompile_string_filename(g_duk, 0, js_code) != 0) { sc_capture_duk_err(g_duk); duk_pop(g_duk); return false; }
    if (duk_pcall(g_duk, 0) != 0) { sc_capture_duk_err(g_duk); duk_pop(g_duk); return false; }
    duk_pop(g_duk);
    return true;
}

void sc_js_configure_tux(const char* scenery, const char* tool_mode, int speed_pct, int butterfly_count, bool sound_on) {
    if (!g_duk) init_sc_js_runtime();
    if (!g_duk) return;
    duk_get_global_string(g_duk, "sc_tux_configure");
    if (duk_is_function(g_duk, -1)) {
        duk_push_string(g_duk, scenery ? scenery : "bliss");
        duk_push_string(g_duk, tool_mode ? tool_mode : "auto");
        duk_push_number(g_duk, (double)speed_pct / 100.0);
        duk_push_int(g_duk, butterfly_count);
        duk_push_boolean(g_duk, sound_on ? 1 : 0);
        (void)duk_pcall(g_duk, 5);
    }
    duk_pop(g_duk);
}

void sc_js_render_tux_frame(uint64_t now_ms, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (!g_duk) init_sc_js_runtime();
    if (!g_duk) return;
    g_vp_x = x; g_vp_y = y; g_vp_w = w; g_vp_h = h;
    duk_get_global_string(g_duk, "sc_tux_tick");
    if (duk_is_function(g_duk, -1)) {
        static uint64_t s_clk = 1000ULL; s_clk += 34ULL; (void)now_ms; duk_push_number(g_duk, (double)s_clk);
        duk_push_uint(g_duk, w);
        duk_push_uint(g_duk, h);
        if (duk_pcall(g_duk, 3) == 0) { const char* ok = "TUX vs WINDOWS BUTTERFLY (LIVE TSX/DUKTAPE ENGINE)  |  Click or Key to Exit"; int i=0; while(ok[i]){g_js_last_err[i]=ok[i];i++;} g_js_last_err[i]=0; } else { sc_capture_duk_err(g_duk); }
    }
    duk_pop(g_duk);
}