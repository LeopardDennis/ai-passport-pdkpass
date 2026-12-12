#pragma once

#include <stdint.h>

// 像素风格主题调色板常量（24 位 0xRRGGBB），供纯逻辑对比度计算与 LVGL 界面共同引用。
#define UI_SKY        0x1689E8
#define UI_SKY_DARK   0x0872C9
#define UI_INK        0x17202A
#define UI_PAPER      0xF4F4EA
#define UI_GRASS      0x82BE2D
#define UI_GRASS_DARK 0x55951D
#define UI_YELLOW     0xFFD928
#define UI_ORANGE     0xFFB23E
#define UI_RED        0xE43B2F
#define UI_MUTED      0xD9E7EC

int ui_pixel_blink_frame(uint32_t elapsed_ms);
int ui_pixel_jump_offset(unsigned frame);
int ui_pixel_fit_scale(int natural_width, int available_width, int max_scale);
