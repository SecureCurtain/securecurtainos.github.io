#pragma once
#include "stdint.h"
#include "stdbool.h"

#define CANDY_TOTAL_PACK_ICONS 3794

int candy_catalog_match_app_name(const char* app_name);
const char* candy_catalog_get_name_at(int global_idx);
void candy_convert_raw_icon_to_candy(const uint32_t* src_28x28, uint32_t* dst_28x28, int palette_id);