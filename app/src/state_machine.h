/**
 * @file state_machine.h
 */

#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

/**
 * Includes
 */

#include <zephyr/smf.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <lvgl.h>

#include "touchscreen_defines.h"
#include "lv_data_obj.h"
#include "BTN.h"
#include "ble_peripheral.h"

/**
 * Typedefs
 */

enum ui_state_machine_states {
    MAIN_MENU,
    PERFORMANCE_METRICS,
    COMPUTER_DETAILS,
    MEDIA_CONTROLS,
    WAITING_FOR_CONNECTION,
    INIT_ADVERTISING,
    RESET
};

/**
 * Function prototypes
 * 
 * (Declare any functions here that will be used in main.c)
 */

void state_machine_init();

int state_machine_run();

/**
 * Defines
 */ 

#define SW0_NODE DT_ALIAS(sw0) // device tree identifier for button 0 (physical button 1)
#define METRIC_MAX_LENGTH 64
#define ADVERTISING_RETRY_MS 1000 // Time to wait before trying to start advertising again after a failure
#define DARK_BLUE 0x233e9e
#define ACCENT_BLUE 0x6C8CFF // lighter blue, readable on the grey cards
#define PURPLE 0xfc45ff
#define MEDIA_BUTTON_GREY 0x3D414A

#endif  