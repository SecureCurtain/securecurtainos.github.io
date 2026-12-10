#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void sys_wm_register_application_window(uint32_t pid, const char* title, uint32_t x, uint32_t y, uint32_t w, uint32_t h);

uint8_t g_net_services[1024];

void init_hardware_network_ring_buffers(void) {
    /* Hardware RX/TX ring buffers initialized via net_stack_bridge */
}

uint16_t ui_get_input_field_port(void) {
    return 443;
}

void ui_draw_button(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char* label, uint32_t color) {
    gfx_draw_filled_rect(x, y, w, h, color ? color : 0xFF1E3A8A);
    if (label) gfx_draw_string(x + 12, y + 8, label, 0xFFFFFFFF);
}

void ui_draw_text(uint32_t x, uint32_t y, const char* text, uint32_t color) {
    if (text) gfx_draw_string(x, y, text, color ? color : 0xFFE2E8F0);
}

void ui_draw_checkbox(uint32_t x, uint32_t y, const char* label, bool checked) {
    gfx_draw_filled_rect(x, y, 22, 22, 0xFF334155);
    if (checked) gfx_draw_filled_rect(x + 4, y + 4, 14, 14, 0xFF10B981);
    if (label) gfx_draw_string(x + 32, y + 2, label, 0xFFE2E8F0);
}

void ui_render_log_table_row(uint32_t x, uint32_t y, const char* col1, const char* col2, uint32_t color) {
    if (col1) gfx_draw_string(x, y, col1, color ? color : 0xFF94A3B8);
    if (col2) gfx_draw_string(x + 320, y, col2, 0xFFE2E8F0);
}

void ui_draw_drop_box(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char* hint) {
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

void ui_update_hardware_cursor_position(int32_t x, int32_t y) {
    (void)x; (void)y;
}