#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "../../kernel/include/kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);

static uint32_t g_screen_w = 1920;
static uint32_t g_screen_h = 1080;
static bool g_ui_dirty = false;
static bool g_display_locked = false;

void gfx_draw_pixel(int x, int y, uint32_t color) { if (x >= 0 && y >= 0) gfx_draw_filled_rect((uint32_t)x, (uint32_t)y, 1, 1, color); }
void gfx_get_screen_dimensions(uint32_t* width, uint32_t* height) { if (width) *width = g_screen_w; if (height) *height = g_screen_h; }
uint32_t sys_get_hardware_monitor_width(void) { return g_screen_w; }
uint32_t sys_get_hardware_monitor_height(void) { return g_screen_h; }
void lock_system_display(void) { g_display_locked = true; }
void request_ui_composition_refresh(void) { g_ui_dirty = true; }
void launch_emergency_recovery_shell_canvas(void) { gfx_draw_filled_rect(0, 0, g_screen_w, g_screen_h, 0x1A0505); gfx_draw_string(40, 40, "EMERGENCY RECOVERY SHELL", 0xFF4444); }
const char* prompt_admin_for_secondary_pin_dialog(void) { return "000000"; }
void sys_dispatch_workspace_keyboard_events(uint32_t scancode, char ascii_char) { (void)scancode; (void)ascii_char; }

void ui_create_window(const char* title, int w, int h) {
    uint32_t uw = (w > 0) ? (uint32_t)w : 400;
    uint32_t uh = (h > 0) ? (uint32_t)h : 300;
    gfx_draw_filled_rect(100, 100, uw, uh, 0x161B24);
    gfx_draw_filled_rect(100, 100, uw, 28, 0x242C3A);
    if (title) gfx_draw_string(112, 108, title, 0xFFFFFF);
}

void ui_draw_button(int x, int y, const char* label) {
    if (x < 0 || y < 0) return;
    gfx_draw_filled_rect((uint32_t)x, (uint32_t)y, 140, 28, 0x2B5B84);
    if (label) gfx_draw_string((uint32_t)(x + 10), (uint32_t)(y + 7), label, 0xFFFFFF);
}

void ui_draw_checkbox(int x, int y, int checked_state, int button_id) {
    (void)button_id;
    if (x >= 0 && y >= 0) gfx_draw_filled_rect((uint32_t)x, (uint32_t)y, 18, 18, checked_state ? 0x2EA043 : 0x30363D);
}

void ui_draw_drop_box(int x, int y, int w, int h, const char* label) {
    if (x < 0 || y < 0 || w <= 0 || h <= 0) return;
    gfx_draw_filled_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, 0x1C222D);
    if (label) gfx_draw_string((uint32_t)(x + 12), (uint32_t)(y + (h / 2) - 6), label, 0xA8B5C8);
}

void ui_draw_text(int x, int y, const char* text) { if (x >= 0 && y >= 0 && text) gfx_draw_string((uint32_t)x, (uint32_t)y, text, 0xE6EDF3); }
uint32_t ui_get_input_field_port(int field_id) { (void)field_id; return 443; }
void ui_render_log_table_row(int row_index, const char* text, uint32_t color_hex) { if (row_index >= 0 && text) gfx_draw_string(48, 120U + ((uint32_t)row_index * 22U), text, color_hex); }
void ui_update_hardware_cursor_position(int32_t x, int32_t y) { (void)x; (void)y; }
void native_string_copy(char* dest, const char* src) { if (dest && src) kstrcpy(dest, src); }
void native_string_concat(char* dest, const char* src) { if (dest && src) kstrcpy(dest + kstrlen(dest), src); }
