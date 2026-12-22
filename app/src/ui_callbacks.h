/**
 * @file ui_callbacks.h
 */

#ifndef UI_CALLBACKS_H
#define UI_CALLBACKS_H

/**
 * Includes
 */

#include <lvgl.h>

/**
 * Function prototypes
 */

// Button press menu transition callback
void lv_change_menu_cb(lv_event_t* event);

// Media controls callbacks
void lv_play_pause_cb(lv_event_t* event);
void lv_next_cb(lv_event_t* event);
void lv_back_cb(lv_event_t* event);
void lv_vol_up_cb(lv_event_t* event);
void lv_vol_down_cb(lv_event_t* event);

#endif
