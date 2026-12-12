#pragma once

#include "lvgl.h"
#include "ui_pixel_math.h"

lv_obj_t *ui_pixel_screen_create(const char *title);
void ui_pixel_screen_set_title(lv_obj_t *screen, const char *title);
void ui_pixel_screen_set_round_title(lv_obj_t *screen, const char *label,
                                     unsigned round);
void ui_pixel_screen_set_theme(lv_obj_t *screen, uint32_t color,
                               uint32_t dark_color);
lv_obj_t *ui_pixel_ticket_create(lv_obj_t *parent, int x, int y, int w, int h,
                                 uint32_t color, bool shadow);
lv_obj_t *ui_pixel_panel_create(lv_obj_t *parent, int x, int y, int w, int h,
                                uint32_t color);
lv_obj_t *ui_pixel_label(lv_obj_t *parent, const char *text,
                         const lv_font_t *font, uint32_t color);
lv_obj_t *ui_pixel_mascot_create(lv_obj_t *parent, int x, int y);
void ui_pixel_mascot_jump(lv_obj_t *mascot);
void ui_pixel_set_selected(lv_obj_t *panel, bool selected, bool enabled);
