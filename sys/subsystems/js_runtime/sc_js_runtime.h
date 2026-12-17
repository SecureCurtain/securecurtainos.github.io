#pragma once
#include "stdint.h"
#include "stdbool.h"

void init_sc_js_runtime(void);
bool sc_js_eval_buffer(const char* js_code, const char* module_name);
void sc_js_configure_tux(const char* scenery, const char* tool_mode, int speed_pct, int butterfly_count, bool sound_on);
void sc_js_render_tux_frame(uint64_t now_ms, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
const char* sc_js_get_last_error(void);
