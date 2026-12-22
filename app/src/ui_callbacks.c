/**
 * @file ui_callbacks.c
 */

#include "ui_callbacks.h"
#include "state_machine.h"

/**
 * Local variables
 */

// The state that state_machine.c should transition to next
extern enum ui_state_machine_states next_state;

/**
 * Callback definitions
 */

// Definition of button press menu transition callback
void lv_change_menu_cb(lv_event_t* event) {
    // Retrieve the next state data from the associated button
    lv_obj_t* transition_state_obj = (lv_obj_t*) lv_event_get_user_data(event);
    enum ui_state_machine_states transition_state_data = *(enum ui_state_machine_states*) lv_data_obj_get_data_ptr(transition_state_obj);

    // Transition to the next state
    next_state = transition_state_data;
}

void lv_play_pause_cb(lv_event_t* event) {
    int ret = ble_send_media_command(1); // sending '1' means play/pause
    if (ret) {
        printk("Failed to send media command: %d\n", ret);
    }
}

void lv_next_cb(lv_event_t* event) {
    int ret = ble_send_media_command(2); 
    if (ret) {
        printk("Failed to send media command: %d\n", ret);
    }
}

void lv_back_cb(lv_event_t* event) {
    int ret = ble_send_media_command(3); 
    if (ret) {
        printk("Failed to send media command: %d\n", ret);
    }
}

void lv_vol_up_cb(lv_event_t* event) {
    int ret = ble_send_media_command(4); // sending '4' means volume up
    if (ret) {
        printk("Failed to send media command: %d\n", ret);
    }
}

void lv_vol_down_cb(lv_event_t* event) {
    int ret = ble_send_media_command(5); // sending '5' means volume down
    if (ret) {
        printk("Failed to send media command: %d\n", ret);
    }
}
