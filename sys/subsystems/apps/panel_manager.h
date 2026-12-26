#pragma once
#include "stdint.h"
#include "stdbool.h"

typedef struct {
    int32_t top_h;
    int32_t bot_h;
    int32_t right_w;
    int32_t icon_sz;
    bool    floating;
    bool    autosize;
    bool    clock_24h;
    bool    top_autohide;
    bool    bot_autohide;
    bool    right_autohide;
} PanelLayoutConfig;

void init_panel_manager(void);
const PanelLayoutConfig* pm_get_config(void);
void pm_push_notification(const char* title, const char* body, uint32_t accent);
void pm_render_all_panels(void);
bool pm_handle_mouse(int32_t mx, int32_t my, bool lbtn);
bool pm_handle_right_click(int32_t mx, int32_t my);