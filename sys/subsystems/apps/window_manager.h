#pragma once
#include "stdint.h"
#include "stdbool.h"

void init_window_manager(void);
void wm_render_desktop_layer(void);
bool wm_handle_mouse(int32_t mx, int32_t my, bool lbtn);
bool wm_handle_key(uint8_t sc, char ch, bool alt_held);
void wm_spawn_window(int kind);
void wm_tile_workspace(void);
int wm_get_cursor_shape(int32_t mx, int32_t my);
int wm_get_current_workspace(void);
void wm_set_current_workspace(int ws);
int wm_get_window_count(void);
const char* wm_get_window_title(int idx);
int wm_get_window_workspace(int idx);
bool wm_is_window_minimized(int idx);
uint32_t wm_get_window_accent(int idx);
void wm_focus_or_restore(int idx);