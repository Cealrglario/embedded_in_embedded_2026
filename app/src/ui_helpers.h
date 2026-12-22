/**
 * @file ui_helpers.h
 */

#ifndef UI_HELPERS_H
#define UI_HELPERS_H

/**
 * Includes
 */

#include <lvgl.h>

#include "state_machine.h"

/**
 * Styles that are also used directly by the pages in state_machine.c
 */

extern lv_style_t style_value;
extern lv_style_t style_caption;

/**
 * Function prototypes
 */

void ui_styles_init(void);

lv_obj_t* create_card(lv_obj_t* parent);
lv_obj_t* create_bar(lv_obj_t* parent);
lv_obj_t* create_header_row(lv_obj_t* parent, const char* title);
lv_obj_t* create_layout_row(lv_obj_t* parent);
lv_obj_t* create_stat(lv_obj_t* parent, const char* unit);
lv_obj_t* create_captioned_stat(lv_obj_t* parent, const char* caption, const char* unit, lv_flex_align_t side);
lv_obj_t* create_detail_card(lv_obj_t* parent, const char* caption);
lv_obj_t* create_media_card(lv_obj_t* parent, const char* caption);
lv_obj_t* create_media_button(lv_obj_t* parent, const char* symbol, int32_t width, int32_t height, lv_event_cb_t callback);

#endif
