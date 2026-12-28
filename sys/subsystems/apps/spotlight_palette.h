#pragma once
#include "stdint.h"
#include "stdbool.h"

void spotlight_toggle(void);
bool spotlight_is_open(void);
void spotlight_render_overlay(void);
bool spotlight_handle_key(uint8_t sc, char ch);
bool spotlight_handle_mouse(int32_t mx, int32_t my, bool lbtn);