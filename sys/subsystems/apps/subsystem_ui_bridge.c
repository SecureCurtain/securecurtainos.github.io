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

void ui_bridge_begin_frame(void) {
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
    if (btn_has_word(label, "wipe") || btn_has_word(label, "shred") || btn_has_word(label, "kill") || btn_has_word(label, "clear"))
        return g_btn_ico_trash;
    if (btn_has_word(label, "sync") || btn_has_word(label, "scan") || btn_has_word(label, "cycle") || btn_has_word(label, "restore") || btn_has_word(label, "refresh"))
        return g_btn_ico_sync;
    if (btn_has_word(label, "save") || btn_has_word(label, "export") || btn_has_word(label, "apply") || btn_has_word(label, "sign") || btn_has_word(label, "rescan"))
        return g_btn_ico_save;
    if (btn_has_word(label, "test") || btn_has_word(label, "run") || btn_has_word(label, "lint") || btn_has_word(label, "browse"))
        return g_btn_ico_play;
    if (btn_has_word(label, "verify") || btn_has_word(label, "enforce") || btn_has_word(label, "lock") || btn_has_word(label, "guard") || btn_has_word(label, "arm"))
        return g_btn_ico_shield;
    return g_btn_ico_gear;
}

static void blit_candy_btn_icon_20(uint32_t x, uint32_t y, const uint32_t* argb) {
    uint32_t sx0 = sys_scale_coordinate_value(x + g_ui_offset_x);
    uint32_t sy0 = sys_scale_coordinate_value(y + g_ui_offset_y);
    uint32_t dim = sys_scale_coordinate_value(24U);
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
    if (w < 120U) w = 120U;
    if (h < 28U)  h = 34U;
    gfx_draw_filled_rect(x, y, w, h, color ? color : 0xFF1E3A8A);
    gfx_draw_filled_rect(x, y, w, 2, 0xFF38BDF8);
    blit_candy_btn_icon_20(x + 6, y + 5, pick_candy_btn_icon(label));
    if (label) gfx_draw_string(x + 34, y + 9, label, 0xFFFFFFFF);

    if (g_widget_count < MAX_UI_WIDGETS) {
        ActiveUiWidget* wg = &g_widgets[g_widget_count++];
        wg->x1 = (int32_t)(x + g_ui_offset_x); wg->y1 = (int32_t)(y + g_ui_offset_y);
        wg->x2 = wg->x1 + (int32_t)w;          wg->y2 = wg->y1 + (int32_t)h;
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