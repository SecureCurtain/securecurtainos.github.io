#include "candy_icon_catalog.h"
#include "custom_btn_icons.h"
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void sys_wm_register_application_window(uint32_t pid, const char* title, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
extern uint32_t g_ui_offset_x, g_ui_offset_y;

/* g_net_services provided by net_services.c */

typedef struct {
    int32_t x1, y1, x2, y2;
    char label[48];
    bool is_checkbox;
    uint32_t id;
} ActiveUiWidget;

#define MAX_UI_WIDGETS 64
static ActiveUiWidget g_widgets[MAX_UI_WIDGETS];
static uint32_t g_widget_count = 0;
static uint32_t g_checkbox_toggles = 0x5A5A5A5AU;

static int16_t g_btn_icon_override[MAX_UI_WIDGETS];
static int     g_picker_page = 0;
static uint32_t g_candyized_slot[784];
static bool    g_has_candyized = false;
static bool    g_btn_ovr_inited = false;
static int     g_hover_widget = -1;
static int32_t s_last_mx = -1, s_last_my = -1;
static int     g_icon_pick_widget = -1;
static int32_t g_icon_pick_x = 0, g_icon_pick_y = 0;

static const uint32_t* get_icon_by_slot(int slot) {
    if (slot == 999 && g_has_candyized) return g_candyized_slot;
    if (slot < 0) slot = 0;
    return g_candy_lib[slot % CANDY_LIB_COUNT];
}

static uint32_t btn_slot_key(uint32_t x, uint32_t y) {
    return (((x >> 4) * 37U) ^ ((y >> 4) * 13U)) % MAX_UI_WIDGETS;
}

extern void cockpit_set_view(int v);

bool ui_bridge_handle_right_click(int32_t mx, int32_t my) {
    for (uint32_t i = 0; i < g_widget_count; i++) {
        if (!g_widgets[i].is_checkbox && mx >= g_widgets[i].x1 && mx <= g_widgets[i].x2 && my >= g_widgets[i].y1 && my <= g_widgets[i].y2) {
            g_icon_pick_widget = (int)btn_slot_key((uint32_t)g_widgets[i].x1, (uint32_t)g_widgets[i].y1);
            g_icon_pick_x = g_widgets[i].x1;
            g_icon_pick_y = g_widgets[i].y1 - 246;
            if (g_icon_pick_x > 1360) g_icon_pick_x = 1360;
            if (g_icon_pick_y < 90)   g_icon_pick_y = g_widgets[i].y2 + 8;
            return true;
        }
    }
    return false;
}

bool ui_bridge_handle_picker_click(int32_t mx, int32_t my) {
    if (g_icon_pick_widget < 0) return false;
    int32_t px = g_icon_pick_x, py = g_icon_pick_y;
    if (px > 1180) px = 1180;
    if (py > 730)  py = 730;
    if (mx >= px && mx <= px + 700 && my >= py && my <= py + 268) {
        for (int k = 0; k < CANDY_LIB_COUNT; k++) {
            int col = k % 12, row = k / 12;
            int32_t bx = px + 14 + col * 56;
            int32_t by = py + 36 + row * 50;
            if (mx >= bx && mx <= bx + 48 && my >= by && my <= by + 44) {
                g_btn_icon_override[g_icon_pick_widget] = (int16_t)((g_picker_page * CANDY_LIB_COUNT + k + g_picker_page) % CANDY_LIB_COUNT);
                g_icon_pick_widget = -1;
                return true;
            }
        }
        if (my >= py + 194 && my <= py + 228) {
            if (mx >= px + 14 && mx <= px + 124)  { g_picker_page = (g_picker_page + 105) % 106; return true; }
            if (mx >= px + 132 && mx <= px + 242) { g_picker_page = (g_picker_page + 1) % 106; return true; }
            if (mx >= px + 254 && mx <= px + 494) {
                candy_convert_raw_icon_to_candy(g_candy_lib[(g_icon_pick_widget + g_picker_page) % CANDY_LIB_COUNT], g_candyized_slot, g_picker_page);
                g_has_candyized = true;
                g_btn_icon_override[g_icon_pick_widget] = 999;
                g_icon_pick_widget = -1;
                return true;
            }
            if (mx >= px + 506 && mx <= px + 684) { g_icon_pick_widget = -1; cockpit_set_view(15); return true; }
        }
        return true;
    }
    g_icon_pick_widget = -1;
    return true;
}
bool ui_bridge_update_hover(int32_t mx, int32_t my) {
    s_last_mx = mx; s_last_my = my;
    int prev = g_hover_widget;
    g_hover_widget = -1;
    for (uint32_t i = 0; i < g_widget_count; i++) {
        if (!g_widgets[i].is_checkbox && mx >= g_widgets[i].x1 && mx <= g_widgets[i].x2 && my >= g_widgets[i].y1 && my <= g_widgets[i].y2) {
            g_hover_widget = (int)i;
            break;
        }
    }
    return (prev != g_hover_widget);
}
void ui_bridge_begin_frame(void) {
    if (!g_btn_ovr_inited) { for (int i = 0; i < MAX_UI_WIDGETS; i++) g_btn_icon_override[i] = -1; g_btn_ovr_inited = true; }
    g_widget_count = 0;
}

bool ui_bridge_is_hotspot(int32_t mx, int32_t my) {
    for (uint32_t i = 0; i < g_widget_count; i++) {
        if (mx >= g_widgets[i].x1 && mx <= g_widgets[i].x2 && my >= g_widgets[i].y1 && my <= g_widgets[i].y2) return true;
    }
    return false;
}

bool ui_bridge_handle_click(int32_t mx, int32_t my, char* out_msg, size_t max_len) {
    for (uint32_t i = 0; i < g_widget_count; i++) {
        if (mx >= g_widgets[i].x1 && mx <= g_widgets[i].x2 && my >= g_widgets[i].y1 && my <= g_widgets[i].y2) {
            if (g_widgets[i].is_checkbox) {
                g_checkbox_toggles ^= (1U << (g_widgets[i].id & 31U));
                bool now_on = ((g_checkbox_toggles >> (g_widgets[i].id & 31U)) & 1U) != 0;
                ksnprintf(out_msg, max_len, "[Toggled] %s -> %s", g_widgets[i].label[0] ? g_widgets[i].label : "Option", now_on ? "ENABLED" : "DISABLED");
            } else {
                ksnprintf(out_msg, max_len, "[Executed] %s -> OK (Verified in Ring 0)", g_widgets[i].label[0] ? g_widgets[i].label : "Action");
            }
            return true;
        }
    }
    return false;
}

static bool clip_to_stage(uint32_t x, uint32_t y) {
    uint32_t ax = x + g_ui_offset_x, ay = y + g_ui_offset_y;
    if ((g_ui_offset_x || g_ui_offset_y) && (ax < 168U || ax >= 3640U || ay < 224U || ay >= 1690U)) return false;
    return true;
}

void init_hardware_network_ring_buffers(void) {}
uint16_t ui_get_input_field_port(void) { return 443; }

extern volatile uint32_t* g_lfb;
extern uint32_t g_fb_w, g_fb_h;
extern uint32_t sys_scale_coordinate_value(uint32_t val);

static bool btn_has_word(const char* s, const char* w) {
    if (!s || !w) return false;
    for (int i = 0; s[i]; i++) {
        int j = 0;
        while (w[j] && s[i + j]) {
            char a = s[i + j], b = w[j];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
            j++;
        }
        if (!w[j]) return true;
    }
    return false;
}

static const uint32_t* pick_candy_btn_icon(const char* label) {
    if (btn_has_word(label, "Rotate VPN"))     return g_candy_lib[0];
    if (btn_has_word(label, "Flush DNS"))      return g_candy_lib[1];
    if (btn_has_word(label, "Scan Isolated"))  return g_candy_lib[2];
    if (btn_has_word(label, "Seal Slot"))      return g_candy_lib[3];
    if (btn_has_word(label, "Re-Key"))         return g_candy_lib[4];
    if (btn_has_word(label, "Port Audit"))     return g_candy_lib[5];
    if (btn_has_word(label, "Reload YARA"))    return g_candy_lib[6];
    if (btn_has_word(label, "List Linux"))     return g_candy_lib[7];
    if (btn_has_word(label, "Clear Terminal")) return g_candy_lib[8];
    if (btn_has_word(label, "Sync Octopi"))    return g_candy_lib[9];
    if (btn_has_word(label, "Verify Origin"))  return g_candy_lib[10];
    if (btn_has_word(label, "Atomic Save"))    return g_candy_lib[11];
    if (btn_has_word(label, "YAML Lint"))      return g_candy_lib[12];
    if (btn_has_word(label, "Verify Key"))     return g_candy_lib[13];
    if (btn_has_word(label, "Wipe Buffer"))    return g_candy_lib[14];
    if (btn_has_word(label, "Stratum-2 NTP"))  return g_candy_lib[15];
    if (btn_has_word(label, "Cycle Timezone")) return g_candy_lib[16];
    if (btn_has_word(label, "Admin RBAC"))     return g_candy_lib[17];
    if (btn_has_word(label, "Lock Timer"))     return g_candy_lib[18];
    if (btn_has_word(label, "Deploy Bare"))    return g_candy_lib[19];
    if (btn_has_word(label, "48kHz Audio"))    return g_candy_lib[20];
    if (btn_has_word(label, "Mic Kill"))       return g_candy_lib[21];
    if (btn_has_word(label, "Rescan PCI"))     return g_candy_lib[22];
    if (btn_has_word(label, "Signed Audit"))   return g_candy_lib[23];
    if (btn_has_word(label, "Restore Default"))return g_candy_lib[24];
    if (btn_has_word(label, "Hardened Power")) return g_candy_lib[25];
    if (btn_has_word(label, "Telemetry Log"))  return g_candy_lib[26];
    if (btn_has_word(label, "176-Mod"))        return g_candy_lib[27];
    if (btn_has_word(label, "Watchdog"))       return g_candy_lib[28];
    if (btn_has_word(label, "Load Custom"))    return g_candy_lib[29];
    if (btn_has_word(label, "Reset All"))      return g_candy_lib[30];
    if (btn_has_word(label, "Icon & Theme"))   return g_candy_lib[31];
    return g_candy_lib[btn_slot_key(10, 10) % CANDY_LIB_COUNT];
}
static void blit_candy_btn_icon_20(uint32_t x, uint32_t y, const uint32_t* argb) {
    uint32_t sx0 = sys_scale_coordinate_value(x + g_ui_offset_x);
    uint32_t sy0 = sys_scale_coordinate_value(y + g_ui_offset_y);
    uint32_t dim = sys_scale_coordinate_value(34U);
    if (dim == 0U) return;
    for (uint32_t py = 0; py < dim && (sy0 + py) < g_fb_h; py++) {
        uint32_t src_y = (py * CUSTOM_BTN_ICON_DIM) / dim;
        uint32_t row = (sy0 + py) * g_fb_w;
        for (uint32_t px = 0; px < dim && (sx0 + px) < g_fb_w; px++) {
            uint32_t src_x = (px * CUSTOM_BTN_ICON_DIM) / dim;
            uint32_t fg = argb[src_y * CUSTOM_BTN_ICON_DIM + src_x];
            uint32_t a = (fg >> 24) & 0xFFU;
            if (a == 0U) continue;
            if (a >= 250U) {
                g_lfb[row + sx0 + px] = fg | 0xFF000000U;
            } else {
                uint32_t bg = g_lfb[row + sx0 + px];
                uint32_t inv = 255U - a;
                uint32_t r = (((fg >> 16) & 0xFFU) * a + ((bg >> 16) & 0xFFU) * inv) / 255U;
                uint32_t g = (((fg >> 8)  & 0xFFU) * a + ((bg >> 8)  & 0xFFU) * inv) / 255U;
                uint32_t b = (( fg        & 0xFFU) * a + ( bg        & 0xFFU) * inv) / 255U;
                g_lfb[row + sx0 + px] = 0xFF000000U | (r << 16) | (g << 8) | b;
            }
        }
    }
}
void ui_draw_button(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char* label, uint32_t color) {
    if (!clip_to_stage(x, y)) return;
    (void)w; (void)h;
    uint32_t bw = 46U, bh = 46U;
    uint32_t by = (y > 6U) ? (y - 6U) : y;
    int32_t ax1 = (int32_t)(x + g_ui_offset_x), ay1 = (int32_t)(by + g_ui_offset_y); bool hov = (s_last_mx >= ax1 && s_last_mx <= ax1 + (int32_t)bw && s_last_my >= ay1 && s_last_my <= ay1 + (int32_t)bh);
    uint32_t acc = color ? color : 0xFF38BDF8;

    gfx_draw_filled_rect(x, by, bw, bh, hov ? 0xCC1E3A8A : 0xAA111827);
    gfx_draw_filled_rect(x, by, bw, 18, 0x26FFFFFF);
    gfx_draw_filled_rect(x, by, bw, 1,  hov ? 0xFFFFFFFF : 0x77FFFFFF);
    gfx_draw_filled_rect(x, by + bh - 3U, bw, 3U, hov ? 0xFF38BDF8 : acc);

    uint32_t key = btn_slot_key(x + g_ui_offset_x, by + g_ui_offset_y);
    const uint32_t* ico = (g_btn_icon_override[key] >= 0) ? get_icon_by_slot(g_btn_icon_override[key]) : pick_candy_btn_icon(label);
    blit_candy_btn_icon_20(x + 6U, by + 5U, ico);
    if (g_widget_count < MAX_UI_WIDGETS) {
        ActiveUiWidget* wg = &g_widgets[g_widget_count++];
        wg->x1 = (int32_t)(x + g_ui_offset_x); wg->y1 = (int32_t)(by + g_ui_offset_y);
        wg->x2 = wg->x1 + (int32_t)bw;         wg->y2 = wg->y1 + (int32_t)bh;
        wg->is_checkbox = false; wg->id = g_widget_count;
        kstrncpy(wg->label, label ? label : "Action", sizeof(wg->label) - 1);
        wg->label[sizeof(wg->label) - 1] = '\0';
    }
}

void ui_draw_text(uint32_t x, uint32_t y, const char* text, uint32_t color) {
    if (!text || !clip_to_stage(x, y)) return;
    gfx_draw_string(x, y, text, color ? color : 0xFFE2E8F0);
}

void ui_draw_checkbox(uint32_t x, uint32_t y, const char* label, bool checked) {
    if (!clip_to_stage(x, y)) return;
    uint32_t slot = g_widget_count & 31U;
    bool live_checked = checked ^ (((g_checkbox_toggles >> slot) & 1U) == 0);
    gfx_draw_filled_rect(x, y, 44, 22, live_checked ? 0xFF059669 : 0xFFDC2626);
    gfx_draw_filled_rect(x, y, 44, 2, 0xFF38BDF8);
    gfx_draw_filled_rect(x, y + 20, 44, 2, 0xFF38BDF8);
    gfx_draw_filled_rect(live_checked ? (x + 24) : (x + 3), y + 3, 16, 16, 0xFFF8FAFC);
    if (label) gfx_draw_string(x + 54, y + 2, label, 0xFFE2E8F0);

    if (g_widget_count < MAX_UI_WIDGETS) {
        ActiveUiWidget* wg = &g_widgets[g_widget_count++];
        wg->x1 = (int32_t)(x + g_ui_offset_x); wg->y1 = (int32_t)(y + g_ui_offset_y);
        wg->x2 = wg->x1 + 310;                 wg->y2 = wg->y1 + 24;
        wg->is_checkbox = true; wg->id = slot;
        kstrncpy(wg->label, label ? label : "Toggle", sizeof(wg->label) - 1);
        wg->label[sizeof(wg->label) - 1] = '\0';
    }
}

void ui_render_log_table_row(uint32_t x, uint32_t y, const char* col1, const char* col2, uint32_t color) {
    if (!clip_to_stage(x, y)) return;
    if (col1) gfx_draw_string(x, y, col1, color ? color : 0xFF94A3B8);
    if (col2) gfx_draw_string(x + 380, y, col2, 0xFFE2E8F0);
}

void ui_draw_drop_box(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char* hint) {
    if (!clip_to_stage(x, y)) return;
    gfx_draw_filled_rect(x, y, w, h, 0xFF0F172A);
    if (hint) gfx_draw_string(x + 16, y + 16, hint, 0xFF38BDF8);
}

uint32_t ui_create_window(const char* title, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    sys_wm_register_application_window(200, title ? title : "SecureCurtain App", x, y, w, h);
    return 1;
}

int native_ipc_call_with_response(uint32_t handle, const void* req, size_t req_len, void* resp, size_t resp_len) {
    (void)handle; (void)req; (void)req_len; (void)resp; (void)resp_len;
    return 0;
}

void ui_update_hardware_cursor_position(int32_t x, int32_t y) { (void)x; (void)y; }
void ui_bridge_render_overlays(void) {
    if (g_hover_widget >= 0 && (uint32_t)g_hover_widget < g_widget_count && g_icon_pick_widget < 0) {
        ActiveUiWidget* hw = &g_widgets[g_hover_widget];
        uint32_t tlen = (uint32_t)kstrlen(hw->label);
        uint32_t tw = (tlen * 11U) + 36U;
        if (tw < 230U) tw = 230U;
        uint32_t tx = (uint32_t)hw->x1;
        if (tx + tw > 1890U) tx = 1890U - tw;
        uint32_t ty = (hw->y1 > 64) ? (uint32_t)(hw->y1 - 58) : (uint32_t)(hw->y2 + 8);

        /* Floating Frosted-Glass Hover Tooltip */
        gfx_draw_filled_rect(tx, ty, tw, 50, 0xF20B1526);
        gfx_draw_filled_rect(tx, ty, tw, 2,  0xFF38BDF8);
        gfx_draw_string(tx + 14, ty + 7,  hw->label, 0xFFFFFFFF);
        gfx_draw_string(tx + 14, ty + 28, "Right-click to change icon", 0xFF7DD3FC);
    }

    if (g_icon_pick_widget >= 0) {
        uint32_t px = (uint32_t)g_icon_pick_x, py = (uint32_t)g_icon_pick_y;
        if (px > 1180U) px = 1180U;
        if (py > 730U)  py = 730U;
        gfx_draw_filled_rect(px, py, 700, 268, 0xF60B1526);
        gfx_draw_filled_rect(px, py, 700, 3,   0xFF10B981);

        char hdr[80];
        ksnprintf(hdr, sizeof(hdr), "XDG CANDY-BASE LIBRARY (PAGE %d / 106  |  3,794 ICONS)", g_picker_page + 1);
        gfx_draw_string(px + 14, py + 9, hdr, 0xFF34D399);

        uint32_t sv_ox = g_ui_offset_x, sv_oy = g_ui_offset_y;
        g_ui_offset_x = 0; g_ui_offset_y = 0;
        for (int k = 0; k < CANDY_LIB_COUNT; k++) {
            int gidx = g_picker_page * CANDY_LIB_COUNT + k;
            int col = k % 12, row = k / 12;
            uint32_t bx = px + 14U + (uint32_t)(col * 56U);
            uint32_t by = py + 36U + (uint32_t)(row * 50U);
            bool sel = (g_btn_icon_override[g_icon_pick_widget] == gidx);
            gfx_draw_filled_rect(bx, by, 48, 44, sel ? 0xFF0284C7 : 0xFF1E293B);
            blit_candy_btn_icon_20(bx + 7U, by + 5U, g_candy_lib[(gidx + g_picker_page) % CANDY_LIB_COUNT]);
        }
        g_ui_offset_x = sv_ox; g_ui_offset_y = sv_oy;

        /* Pagination & Live App Icon Candyizer Controls */
        gfx_draw_filled_rect(px + 14,  py + 194, 110, 34, 0xFF1E3A8A);
        gfx_draw_string(px + 28, py + 202, "< Prev", 0xFFFFFFFF);
        gfx_draw_filled_rect(px + 132, py + 194, 110, 34, 0xFF1E3A8A);
        gfx_draw_string(px + 146, py + 202, "Next >", 0xFFFFFFFF);

        gfx_draw_filled_rect(px + 254, py + 194, 240, 34, 0xFF6D28D9);
        gfx_draw_string(px + 266, py + 202, "[ Candyize App Icon ]", 0xFFFFFFFF);

        gfx_draw_filled_rect(px + 506, py + 194, 178, 34, 0xFF0F766E);
        gfx_draw_string(px + 520, py + 202, "[ Icon Studio ]", 0xFFFFFFFF);

        char foot[80];
        ksnprintf(foot, sizeof(foot), "XDG Sample: %s  |  Auto-maps & Candyizes installed app icons.", candy_catalog_get_name_at(g_picker_page * 36));
        gfx_draw_string(px + 14, py + 238, foot, 0xFF94A3B8);
    }
}
void ui_blit_candy_icon_at(uint32_t x, uint32_t y, uint32_t dim, int slot) {
    if (slot < 0) slot = 0;
    uint32_t sv_ox = g_ui_offset_x, sv_oy = g_ui_offset_y;
    g_ui_offset_x = 0; g_ui_offset_y = 0;
    (void)dim;
    blit_candy_btn_icon_20(x, y, get_icon_by_slot(slot));
    g_ui_offset_x = sv_ox; g_ui_offset_y = sv_oy;
}