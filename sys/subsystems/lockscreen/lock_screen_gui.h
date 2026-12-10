#pragma once
#ifndef SECURECURTAIN_LOCK_SCREEN_GUI_H
#define SECURECURTAIN_LOCK_SCREEN_GUI_H

#include "../../kernel/include/stdint.h"
#include "../../kernel/include/stdbool.h"

void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
void render_hardware_rejection_error_window(void);

#endif /* SECURECURTAIN_LOCK_SCREEN_GUI_H */
