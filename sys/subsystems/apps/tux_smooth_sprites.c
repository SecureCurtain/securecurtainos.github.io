#include "stdint.h"
#include "stdbool.h"

extern volatile uint32_t* g_lfb;
extern uint32_t g_fb_w, g_fb_h;
extern uint32_t sys_scale_coordinate_value(uint32_t val);

static inline uint32_t lerp_argb(uint32_t bg, uint32_t fg, uint32_t a) {
    if (a == 0U) return bg;
    if (a >= 255U) return fg | 0xFF000000U;
    uint32_t inv = 255U - a;
    uint32_t r = (((fg >> 16) & 0xFFU) * a + ((bg >> 16) & 0xFFU) * inv) / 255U;
    uint32_t g = (((fg >> 8)  & 0xFFU) * a + ((bg >> 8)  & 0xFFU) * inv) / 255U;
    uint32_t b = (( fg        & 0xFFU) * a + ( bg        & 0xFFU) * inv) / 255U;
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

static void aa_fill_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t col, uint32_t alpha) {
    int32_t scx = (int32_t)sys_scale_coordinate_value((uint32_t)cx);
    int32_t scy = (int32_t)sys_scale_coordinate_value((uint32_t)cy);
    int32_t srx = (int32_t)sys_scale_coordinate_value((uint32_t)rx);
    int32_t sry = (int32_t)sys_scale_coordinate_value((uint32_t)ry);
    if (srx <= 0 || sry <= 0) return;
    int64_t rx2 = (int64_t)srx * srx, ry2 = (int64_t)sry * sry;
    int64_t lim = rx2 * ry2;
    for (int32_t dy = -sry - 1; dy <= sry + 1; dy++) {
        int32_t py = scy + dy;
        if (py < 0 || (uint32_t)py >= g_fb_h) continue;
        for (int32_t dx = -srx - 1; dx <= srx + 1; dx++) {
            int32_t px = scx + dx;
            if (px < 0 || (uint32_t)px >= g_fb_w) continue;
            int64_t v = (int64_t)dx * dx * ry2 + (int64_t)dy * dy * rx2;
            if (v <= lim) {
                uint32_t edge = (v > (lim * 88) / 100) ? ((alpha * 70U) / 100U) : alpha;
                uint32_t idx = (uint32_t)py * g_fb_w + (uint32_t)px;
                g_lfb[idx] = lerp_argb(g_lfb[idx], col, edge);
            }
        }
    }
}

static void aa_fill_triangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t col) {
    int32_t sx0 = (int32_t)sys_scale_coordinate_value((uint32_t)x0), sy0 = (int32_t)sys_scale_coordinate_value((uint32_t)y0);
    int32_t sx1 = (int32_t)sys_scale_coordinate_value((uint32_t)x1), sy1 = (int32_t)sys_scale_coordinate_value((uint32_t)y1);
    int32_t sx2 = (int32_t)sys_scale_coordinate_value((uint32_t)x2), sy2 = (int32_t)sys_scale_coordinate_value((uint32_t)y2);
    int32_t minx = sx0 < sx1 ? (sx0 < sx2 ? sx0 : sx2) : (sx1 < sx2 ? sx1 : sx2);
    int32_t maxx = sx0 > sx1 ? (sx0 > sx2 ? sx0 : sx2) : (sx1 > sx2 ? sx1 : sx2);
    int32_t miny = sy0 < sy1 ? (sy0 < sy2 ? sy0 : sy2) : (sy1 < sy2 ? sy1 : sy2);
    int32_t maxy = sy0 > sy1 ? (sy0 > sy2 ? sy0 : sy2) : (sy1 > sy2 ? sy1 : sy2);
    for (int32_t py = miny; py <= maxy; py++) {
        if (py < 0 || (uint32_t)py >= g_fb_h) continue;
        for (int32_t px = minx; px <= maxx; px++) {
            if (px < 0 || (uint32_t)px >= g_fb_w) continue;
            int32_t w0 = (sx1 - sx0) * (py - sy0) - (sy1 - sy0) * (px - sx0);
            int32_t w1 = (sx2 - sx1) * (py - sy1) - (sy2 - sy1) * (px - sx1);
            int32_t w2 = (sx0 - sx2) * (py - sy2) - (sy0 - sy2) * (px - sx2);
            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                g_lfb[(uint32_t)py * g_fb_w + (uint32_t)px] = col;
            }
        }
    }
}

static void aa_draw_sparkle(int32_t cx, int32_t cy, int32_t rad, uint32_t col, uint32_t alpha) {
    aa_fill_ellipse(cx, cy, rad, 2, col, alpha);
    aa_fill_ellipse(cx, cy, 2, rad, col, alpha);
    aa_fill_ellipse(cx, cy, (rad * 5) / 10, (rad * 5) / 10, 0xFFFFFFFF, alpha);
}
void render_smooth_tux_butterfly_scene(uint32_t t) {
    /* 1. Smooth Vertical Sky Gradient + Curved Rolling Bliss Hills */
    uint32_t sh = sys_scale_coordinate_value(1080);
    uint32_t sw = sys_scale_coordinate_value(1920);
    uint32_t sky_h = sys_scale_coordinate_value(760);
    for (uint32_t py = 0; py < sh && py < g_fb_h; py++) {
        uint32_t c;
        if (py < sky_h) {
            uint32_t k = (py * 255U) / sky_h;
            c = lerp_argb(0xFF1D4ED8, 0xFF7DD3FC, k);
        } else {
            uint32_t k = ((py - sky_h) * 255U) / (sh - sky_h + 1U);
            c = lerp_argb(0xFF22C55E, 0xFF14532D, k);
        }
        uint32_t row = py * g_fb_w;
        for (uint32_t px = 0; px < sw && px < g_fb_w; px++) g_lfb[row + px] = c;
    }

    /* Sun Glow, Distant Ridges, Curved Bliss Meadow & Wildflowers */
    aa_fill_ellipse(1660, 150, 95, 95, 0xFFFEF08A, 55);
    aa_fill_ellipse(1660, 150, 48, 48, 0xFFFEF9C3, 140);
    aa_fill_triangle(120, 760, 460, 560, 820, 760, 0xFF3B82F6);
    aa_fill_triangle(640, 760, 1060, 530, 1480, 760, 0xFF2563EB);
    aa_fill_ellipse(540, 820, 780, 140, 0xFF22C55E, 255);
    aa_fill_ellipse(1420, 810, 740, 130, 0xFF16A34A, 255);
    for (int32_t fx = 140; fx < 1820; fx += 190) {
        aa_fill_ellipse(fx, 790 + ((fx / 190) % 3) * 24, 5, 4, ((fx / 190) & 1) ? 0xFFFDE047 : 0xFFFFFFFF, 210);
    }

    int32_t c1x = 240 + (int32_t)((t * 3U) % 1500U);
    aa_fill_ellipse(c1x, 160, 75, 28, 0xFFFFFFFF, 220);
    aa_fill_ellipse(c1x + 55, 148, 60, 34, 0xFFFFFFFF, 235);
    aa_fill_ellipse(c1x + 110, 162, 65, 25, 0xFFFFFFFF, 210);

    /* 2. Trajectory & Smooth Flapping Windows Butterfly */
    uint32_t cycle = t % 180U;
    bool right = (cycle < 90U);
    uint32_t prog = right ? cycle : (179U - cycle);
    int32_t bx = 260 + (int32_t)(prog * 16U);
    int32_t wmod = (int32_t)(t % 20U);
    int32_t wave = (wmod < 10) ? (wmod * 14) : ((19 - wmod) * 14);
    int32_t by = 520 + wave;
    int32_t flap_w = ((t % 4U) == 0U) ? 8 : (((t % 4U) == 2U) ? 20 : 14);

    /* Soft Shadow under Butterfly */
    aa_fill_ellipse(bx, 735, 18, 5, 0xFF052E16, 110);

    /* 4 Rounded Windows Butterfly Wings + Gloss Highlights + Curved Antennae + Sparkle Trail */
    aa_fill_ellipse(bx - flap_w - 3, by - 10, flap_w, 11, 0xFFF25022, 250);
    aa_fill_ellipse(bx + flap_w + 3, by - 10, flap_w, 11, 0xFF7FBA00, 250);
    aa_fill_ellipse(bx - flap_w - 2, by + 11, flap_w - 2, 10, 0xFF00A4EF, 250);
    aa_fill_ellipse(bx + flap_w + 2, by + 11, flap_w - 2, 10, 0xFFFFB900, 250);
    aa_fill_ellipse(bx - (flap_w / 2) - 3, by - 13, flap_w / 3, 4, 0xFFFFFFFF, 120);
    aa_fill_ellipse(bx + (flap_w / 2) + 3, by - 13, flap_w / 3, 4, 0xFFFFFFFF, 120);
    aa_fill_ellipse(bx, by, 4, 18, 0xFF1E293B, 255);
    aa_fill_ellipse(bx - 7, by - 22, 2, 8, 0xFFFFFFFF, 220);
    aa_fill_ellipse(bx + 7, by - 22, 2, 8, 0xFFFFFFFF, 220);
    aa_fill_ellipse(bx - 10, by - 28, 3, 3, 0xFFFFB900, 255);
    aa_fill_ellipse(bx + 10, by - 28, 3, 3, 0xFF00A4EF, 255);

    /* Multi-Color Twinkling Sparkle Trail Behind Butterfly */
    int32_t dir_s = right ? -1 : 1;
    uint32_t sp_cols[5] = { 0xFFFFB900, 0xFF00A4EF, 0xFFFFFFFF, 0xFFF25022, 0xFF7FBA00 };
    for (int32_t s = 0; s < 5; s++) {
        int32_t sx = bx + dir_s * (36 + s * 28 + (int32_t)((t * 5U + (uint32_t)s * 7U) % 14U));
        int32_t sy = by + (((s & 1) == 0) ? -14 : 16) + (int32_t)(((t + (uint32_t)s) % 5U) * 3U);
        int32_t sr = (int32_t)(11U - ((t + (uint32_t)s) % 5U) * 2U);
        aa_draw_sparkle(sx, sy, sr, sp_cols[s], (uint32_t)(240 - s * 35));
    }

    /* 3. Smooth Anti-Aliased Tux Cartoon Sprite (Matching TuxCartoonSprite.tsx) */
    int32_t tx = right ? (bx - 165) : (bx + 165);
    bool swing = ((t % 28U) >= 21U);
    int32_t ty = 672 - (swing ? 22 : 0);
    int32_t step = ((t & 1U) == 0U) ? 10 : -10;

    /* Ground Shadow & Dust Puffs */
    aa_fill_ellipse(tx, 742, 48, 9, 0xFF052E16, 130);
    aa_fill_ellipse(tx + (right ? -52 : 52), 736, 14, 9, 0xFFF8FAFC, 160);
    aa_fill_ellipse(tx + (right ? -74 : 74), 732, 10, 7, 0xFFE2E8F0, 120);

    /* Tux Rounded Feet (#f59e0b / #d97706) */
    aa_fill_ellipse(tx - 16 + step, ty + 62, 18, 8, 0xFFF59E0B, 255);
    aa_fill_ellipse(tx + 16 - step, ty + 62, 18, 8, 0xFFD97706, 255);

    /* Tux Main Rounded Body (#111827) & White Belly (#f8fafc) */
    aa_fill_ellipse(tx, ty + 14, 42, 52, 0xFF111827, 255);
    aa_fill_ellipse(tx + (right ? 4 : -4), ty + 20, 27, 36, 0xFFF8FAFC, 255);

    /* Tux Head, Glossy White Eyes, Pupils & Tapered Orange Triangle Beak */
    aa_fill_ellipse(tx, ty - 28, 30, 26, 0xFF111827, 255);
    int32_t ex = tx + (right ? 10 : -10);
    aa_fill_ellipse(ex - 7, ty - 32, 7, 9, 0xFFFFFFFF, 255);
    aa_fill_ellipse(ex + 7, ty - 32, 7, 9, 0xFFFFFFFF, 255);
    aa_fill_ellipse(ex - 7 + (right ? 2 : -2), ty - 32, 3, 4, 0xFF000000, 255);
    aa_fill_ellipse(ex + 7 + (right ? 2 : -2), ty - 32, 3, 4, 0xFF000000, 255);
        aa_fill_triangle(ex - 9, ty - 21, ex + 9, ty - 21, ex + (right ? 4 : -4), ty - 8, 0xFFF59E0B);
    aa_fill_ellipse(ex - 16, ty - 22, 5, 3, 0xFFFB7185, 165);
    aa_fill_ellipse(ex + 16, ty - 22, 5, 3, 0xFFFB7185, 165);

    /* Back Flipper */
    aa_fill_ellipse(tx + (right ? -36 : 36), ty + 14, 11, 28, 0xFF1E293B, 255);

    /* Handheld Tool: Wooden Pole + Translucent Blue Net OR Rounded Red Swatter */
    bool use_net = (((t / 56U) & 1U) == 1U);
    int32_t hx = tx + (right ? 42 : -42);
    int32_t hy = ty + (swing ? -16 : 6);
    for (int32_t p = 0; p < 54; p++) {
        int32_t px = hx + (right ? p : -p);
        int32_t py = hy - (p / 2);
        aa_fill_ellipse(px, py, 3, 3, 0xFF854D0E, 255);
    }
    int32_t tip_x = hx + (right ? 64 : -64);
    int32_t tip_y = hy - 36;
    if (use_net) {
        aa_fill_ellipse(tip_x, tip_y, 26, 20, 0xFF3B82F6, 255);
        aa_fill_ellipse(tip_x, tip_y, 21, 15, 0xFF93C5FD, 150);
        aa_fill_ellipse(tip_x, tip_y + 12, 16, 14, 0xFFBFDBFE, 110);
        if (swing) aa_draw_sparkle(tip_x + (right ? 18 : -18), tip_y - 10, 14, 0xFF38BDF8, 245);
    } else {
        aa_fill_ellipse(tip_x, tip_y, 20, 22, 0xFFEF4444, 240);
        aa_fill_ellipse(tip_x - 6, tip_y - 6, 3, 3, 0xFFFFFFFF, 180);
        aa_fill_ellipse(tip_x + 6, tip_y - 6, 3, 3, 0xFFFFFFFF, 180);
        aa_fill_ellipse(tip_x - 6, tip_y + 6, 3, 3, 0xFFFFFFFF, 180);
        aa_fill_ellipse(tip_x + 6, tip_y + 6, 3, 3, 0xFFFFFFFF, 180);
    }
}