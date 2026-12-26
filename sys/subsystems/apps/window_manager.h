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
