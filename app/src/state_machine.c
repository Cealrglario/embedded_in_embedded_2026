/**
 * @file state_machine.c
 */

#include "state_machine.h"
#include "ui_callbacks.h"
#include "ui_helpers.h"

/**
 * Function prototypes
 * 
 * (Declare any functions here that are only to be used within this source file and nowhere else)
 */

// Main menu
static void main_menu_on_state_entry(void* o);
static enum smf_state_result main_menu_on_state_run(void* o);

// Performance metrics page
static void performance_metrics_on_state_entry(void* o);
static enum smf_state_result performance_metrics_on_state_run(void* o);
static void perf_metrics_update_labels(void);

// Computer details page
static void computer_details_on_state_entry(void* o);
static enum smf_state_result computer_details_on_state_run(void* o);
static void computer_details_update_labels(void);

// Media controls page
static void media_controls_on_state_entry(void* o);
static enum smf_state_result media_controls_on_state_run(void* o);

// Initializing advertising page
static void init_advertising_on_state_entry(void* o);
static enum smf_state_result init_advertising_on_state_run(void* o);

// Waiting for connection page
static void waiting_for_connection_on_state_entry(void* o);
static enum smf_state_result waiting_for_connection_on_state_run(void* o);

// Reset page
static void reset_on_state_entry(void* o);
static enum smf_state_result reset_on_state_run(void* o);

/**
 * Typedefs
 */

// Object that Zephyr uses to keep track of current state (this is what is constantly ran inside the super loop)
typedef struct {
    // Context variable used by Zephyr to track state machine state, must be declared first
    struct smf_ctx ctx;

    // Other variables that can help in keeping track of proper state should be added here

} ui_state_object_t;

/**
 * Local variables
 */

// For bluetooth connection
extern const struct bt_data ble_advertising_data[];
extern const struct bt_data ble_scan_response_data[];
extern const size_t advertising_data_array_size;
extern const size_t scan_response_data_array_size;
extern int err;

// Flag indicating whether or not there is new data for LVGL to re-draw onto the LCD
extern bool new_data;
// true = advertising needs to be (re)started. Shared with the BT thread, so ONLY access it through the atomic_* API.
atomic_t restart_advertising = ATOMIC_INIT(false);
atomic_t connected = ATOMIC_INIT(false);

// Structs that contain metrics incoming from a GATT client
extern cpu_gpu_scalar_metrics_t ble_cpu_gpu_scalar_metrics_characteristic_data;
extern network_scalar_metrics_t ble_network_scalar_metrics_characteristic_data;
extern cpu_gpu_ram_usage_metrics_t ble_cpu_gpu_ram_usage_metrics_characteristic_data;

// Struct representing the menu "back" button
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(SW0_NODE, gpios);

// Static struct that holds the current state to run during runtime
static ui_state_object_t ui_state_object;

// An LVGL object representing the LCD we will be displaying content onto
extern lv_obj_t* screen;

// Struct definition to organize our performance metrics data to display onto our LCD
typedef struct {
    // The only things that should be stored in this struct are labels/text that need to be constantly updated during runtime,
    // i.e. our performance metrics updated over bluetooth

    // Scalar metrics (top container)
    lv_obj_t* label_cpu_clock;
    lv_obj_t* label_cpu_power;
    lv_obj_t* label_cpu_temp;
    lv_obj_t* label_gpu_temp;
    lv_obj_t* label_net_upload;
    lv_obj_t* label_net_download;
    
    // Usage metrics (percentages, plus RAM in MB)
    lv_obj_t* bar_cpu_usage;
    lv_obj_t* label_cpu_usage;
    lv_obj_t* bar_gpu_usage;
    lv_obj_t* label_gpu_usage;
    lv_obj_t* bar_ram_usage;
    lv_obj_t* label_ram_usage;
    lv_obj_t* label_ram_mb;
} perf_metrics_ui_t;

typedef struct {
    lv_obj_t* label_system_details;
    lv_obj_t* label_cpu_details;
    lv_obj_t* label_gpu_details;
    lv_obj_t* label_ram_speed;
} computer_details_ui_t;

// Static struct that ACTUALLY holds our performance metrics data that we're updated during runtime
static perf_metrics_ui_t perf_metrics_ui;
static computer_details_ui_t computer_details_ui;

// Struct that holds the actual states that Zephyr will traverse throughout runtime
static const struct smf_state ui_states[] = {
    [MAIN_MENU] = SMF_CREATE_STATE(main_menu_on_state_entry, main_menu_on_state_run, NULL, NULL, NULL),
    [PERFORMANCE_METRICS] = SMF_CREATE_STATE(performance_metrics_on_state_entry, performance_metrics_on_state_run, NULL, NULL, NULL),
    [COMPUTER_DETAILS] = SMF_CREATE_STATE(computer_details_on_state_entry, computer_details_on_state_run, NULL, NULL, NULL),
    [MEDIA_CONTROLS] = SMF_CREATE_STATE(media_controls_on_state_entry, media_controls_on_state_run, NULL, NULL, NULL),
    [WAITING_FOR_CONNECTION] = SMF_CREATE_STATE(waiting_for_connection_on_state_entry, waiting_for_connection_on_state_run, NULL, NULL, NULL),
    [INIT_ADVERTISING] = SMF_CREATE_STATE(init_advertising_on_state_entry, init_advertising_on_state_run, NULL, NULL, NULL),
    [RESET] = SMF_CREATE_STATE(reset_on_state_entry, reset_on_state_run, NULL, NULL, NULL)
};

// Indicates the next state to transition to
enum ui_state_machine_states next_state = -1; // -1 indicates no state change request

// Objects that hold the enum value of states that can be transitioned to for button callback pointers
static enum ui_state_machine_states perf_metrics_state = PERFORMANCE_METRICS;
static enum ui_state_machine_states computer_details_state = COMPUTER_DETAILS;
static enum ui_state_machine_states media_controls_state = MEDIA_CONTROLS;

// When we last tried to start advertising. Starts one retry period in the past so the first attempt happens immediately.
static uint32_t last_advertising_attempt_ms = (uint32_t)-ADVERTISING_RETRY_MS;

void state_machine_init() {
    // Initialize the UI style card
    ui_styles_init();
    // Set initial state to be the "initializing" screen (this also runs its entry function)
    smf_set_initial(SMF_CTX(&ui_state_object), &ui_states[INIT_ADVERTISING]);
}

int state_machine_run() {
    // When we run the state machine, we just want to return the state currently held in the ui_state_object
    return smf_run_state(SMF_CTX(&ui_state_object));
}

/**
 * Main menu states
 */

static void main_menu_on_state_entry(void* o) {
    // Clear any existing screen contents to display the new menu
    lv_obj_clean(screen);

    // We would initialize objects to display onto the LVGL screen here
    // for (uint8_t i = 0; i < HOME_SCREEN_BUTTONS; i++) {
    //     lv_obj_t* ui_btn = lv_button_create(screen); // Add a button to the screen

    //     // Place the buttons in the center of the screen
    //     lv_obj_align(ui_btn, LV_ALIGN_CENTER, 0, VERTICAL_SPACING_MULTIPLIER * (i % 2 ? 1 : -1));

    //     // Add text to the button
    //     lv_obj_t* button_label = lv_label_create(ui_btn); 
    //     char label_text[BUTTON_TEXT_MAX_LENGTH];
    //     snprintf(label_text, BUTTON_TEXT_MAX_LENGTH, i % 2 ? "Performance Metrics" : "Computer Details");
    //     lv_label_set_text(button_label, label_text);
    //     lv_obj_align(button_label, LV_ALIGN_CENTER, 0, 0);
    // }

    lv_obj_t* button_container = lv_obj_create(screen);
    lv_obj_remove_style_all(button_container); // need to do this for dark bg
    lv_obj_set_size(button_container, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(button_container, LV_FLEX_FLOW_COLUMN); // Display objects neatly top-to-bottom with flex
    lv_obj_set_flex_align(button_container, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER);

    // We want the buttons to be directly in the center of the screen
    lv_obj_set_align(button_container, LV_ALIGN_CENTER);
    
    // Create the Performance Metrics navigation button and associate the state
    lv_obj_t* perf_metrics_button = lv_button_create(button_container);
    lv_obj_t* perf_metrics_text = lv_label_create(perf_metrics_button); // add the button text
    lv_label_set_text(perf_metrics_text, "Performance Metrics");
    lv_obj_set_style_bg_color(perf_metrics_button, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_text_font(perf_metrics_button, &lv_font_montserrat_24, 0);
    
    // Data to send to the menu change callback when the button is clicked
    lv_obj_t* perf_state = lv_data_obj_create_alloc_assign(perf_metrics_button, &perf_metrics_state, sizeof(perf_metrics_state));

    // When the Performance Metrics button is clicked, we want to transition to that state/menu
    lv_obj_add_event_cb(perf_metrics_button, lv_change_menu_cb, LV_EVENT_CLICKED, perf_state);

    // Create the Computer Details button and associate the state
    lv_obj_t* computer_details_button = lv_button_create(button_container);
    lv_obj_t* computer_details_text = lv_label_create(computer_details_button); // add the button text
    lv_label_set_text(computer_details_text, "Computer Details");
    lv_obj_set_style_bg_color(computer_details_button, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_text_font(computer_details_button, &lv_font_montserrat_24, 0);

    // Data to send to the menu change callback when the button is clicked
    lv_obj_t* details_state = lv_data_obj_create_alloc_assign(computer_details_button, &computer_details_state, sizeof(computer_details_state));

    // When the Computer Details button is clicked, we want to transition to that state/menu
    lv_obj_add_event_cb(computer_details_button, lv_change_menu_cb, LV_EVENT_CLICKED, details_state);

    // Create the Media Controls button and associate the state
    lv_obj_t* media_controls_button = lv_button_create(button_container);
    lv_obj_t* media_controls_text = lv_label_create(media_controls_button); // add the button text
    lv_label_set_text(media_controls_text, "Media Controls");
    lv_obj_set_style_bg_color(media_controls_button, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_text_font(media_controls_button, &lv_font_montserrat_24, 0);

    // Data to send to the menu change callback when the button is clicked
    lv_obj_t* media_state = lv_data_obj_create_alloc_assign(media_controls_button, &media_controls_state, sizeof(media_controls_state));

    // When the Media Controls button is clicked, we want to transition to that state/menu
    lv_obj_add_event_cb(media_controls_button, lv_change_menu_cb, LV_EVENT_CLICKED, media_state);
}

static enum smf_state_result main_menu_on_state_run(void* o) {
    lv_timer_handler();
    
    if (next_state == PERFORMANCE_METRICS) {
        next_state = -1; // Clear the next state flag since we're now handling the transition
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[PERFORMANCE_METRICS]);
    }
    else if (next_state == COMPUTER_DETAILS) {
        next_state = -1; // Clear the next state flag since we're now handling the transition
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[COMPUTER_DETAILS]);
    }
    else if (next_state == MEDIA_CONTROLS) {
        next_state = -1; // Clear the next state flag since we're now handling the transition
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[MEDIA_CONTROLS]);
    }

    return SMF_EVENT_HANDLED;
}

/**
 * Performance metrics states
 */

static void performance_metrics_on_state_entry(void* o) {
    // Clear any existing screen contents to display the new menu
    lv_obj_clean(screen);

    // Full-screen column that holds the cards. It scrolls when the cards are taller than the screen.
    lv_obj_t* column = lv_obj_create(screen);
    lv_obj_remove_style_all(column); // wipe the slate first
    lv_obj_set_size(column, lv_pct(100), lv_pct(100)); 
    lv_obj_set_style_pad_all(column, 16, 0);
    lv_obj_set_style_pad_row(column, 16, 0);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);

    // FLEX LAYOUTS should be used to organize UI widgets/elements, not hard-coded coordinates

    // Declare and initialize UI components here (when they're actually needed) so that RAM isn't wasted storing unused variables.
    // Similar to initializing and adding buttons to the screen in main_menu_entry, adding components to the "screen" here actually
    // adds them to the heap which LVGL handles on its own end. The components are NOT purely local stack variables just because
    // they're declared within this function. In reality, they persist on the heap until "cleared".

    /**
     * An exception to the above statements is our metrics widgets that must be constantly updated via bluetooth. These
     * metrics need to be explicitly declared statically similar to our "screen" variable so that their data is persistent 
     * throughout runtime since these hold actual data unlike other LVGL components which are essentially purely visual.
     * These metrics will be "fed" to the visual LVGL components to display metrics on our LCD.
     */

    // Create labels and bars, add to our static metrics struct so that we can update them with new data (via bluetooth) later.
    // Each one is a child of its card, and appears in the card in the order it is created.

    /**
     * CPU card
     */

    lv_obj_t* cpu_card = create_card(column);

    perf_metrics_ui.label_cpu_usage = create_header_row(cpu_card, "CPU");

    // Dynamic CPU usage percentage bar (store in static struct for future updates)
    perf_metrics_ui.bar_cpu_usage = create_bar(cpu_card);

    // Stats line: temp on the left, power in the middle, clock on the right
    lv_obj_t* cpu_stats_row = create_layout_row(cpu_card);
    perf_metrics_ui.label_cpu_temp = create_stat(cpu_stats_row, "°C");
    perf_metrics_ui.label_cpu_power = create_stat(cpu_stats_row, "W");
    perf_metrics_ui.label_cpu_clock = create_stat(cpu_stats_row, "MHz");

    /**
     * GPU card
     */

    lv_obj_t* gpu_card = create_card(column);

    perf_metrics_ui.label_gpu_usage = create_header_row(gpu_card, "GPU");

    // Dynamic GPU usage percentage bar (store in static struct for future updates)
    perf_metrics_ui.bar_gpu_usage = create_bar(gpu_card);

    // Stats line with a single stat: SPACE_BETWEEN with one child just puts it on the left
    lv_obj_t* gpu_stats_row = create_layout_row(gpu_card);
    perf_metrics_ui.label_gpu_temp = create_stat(gpu_stats_row, "°C");

    /**
     * RAM card
     */

    lv_obj_t* ram_card = create_card(column);

    perf_metrics_ui.label_ram_usage = create_header_row(ram_card, "RAM");

    // Dynamic RAM usage percentage bar (store in static struct for future updates)
    perf_metrics_ui.bar_ram_usage = create_bar(ram_card);
    lv_obj_t* ram_stats_row = create_layout_row(ram_card);
    perf_metrics_ui.label_ram_mb = create_stat(ram_stats_row, "MB");

    /**
     * Network card
     */

    lv_obj_t* network_card = create_card(column);

    // One row, download stack hugging the left edge, upload stack hugging the right edge
    lv_obj_t* network_row = create_layout_row(network_card);
    perf_metrics_ui.label_net_download = create_captioned_stat(network_row, "Download", "KB/s", LV_FLEX_ALIGN_START);
    perf_metrics_ui.label_net_upload = create_captioned_stat(network_row, "Upload", "KB/s", LV_FLEX_ALIGN_END);

    // Show whatever data we already have instead of waiting for the next BLE write
    perf_metrics_update_labels();
}   

// Fills every Performance Metrics label and bar from the latest stored BLE data (shows N/A where there is none)
static void perf_metrics_update_labels(void) {
    // Process incoming scalar metrics
    char cpu_clock_text[METRIC_MAX_LENGTH];
    char cpu_power_text[METRIC_MAX_LENGTH];
    char cpu_temp_text[METRIC_MAX_LENGTH];
    char gpu_temp_text[METRIC_MAX_LENGTH];
    char network_down_text[METRIC_MAX_LENGTH];
    char network_up_text[METRIC_MAX_LENGTH];

    if(ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_clock_mhz != BLE_NO_DATA) {
        snprintf(cpu_clock_text, sizeof(cpu_clock_text), "%u", ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_clock_mhz);
        lv_label_set_text(perf_metrics_ui.label_cpu_clock, cpu_clock_text); 
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_cpu_clock, "N/A");
    }

    if(ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_power_watts != BLE_NO_DATA) {
        snprintf(cpu_power_text, sizeof(cpu_power_text), "%u", ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_power_watts);
        lv_label_set_text(perf_metrics_ui.label_cpu_power, cpu_power_text);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_cpu_power, "N/A");
    }

    if(ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_temp_celsius != BLE_NO_DATA) {
        snprintf(cpu_temp_text, sizeof(cpu_temp_text), "%u", ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_temp_celsius);
        lv_label_set_text(perf_metrics_ui.label_cpu_temp, cpu_temp_text);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_cpu_temp, "N/A");
    }

    if(ble_cpu_gpu_scalar_metrics_characteristic_data.gpu_temp_celsius != BLE_NO_DATA) {
        snprintf(gpu_temp_text, sizeof(gpu_temp_text), "%u", ble_cpu_gpu_scalar_metrics_characteristic_data.gpu_temp_celsius);
        lv_label_set_text(perf_metrics_ui.label_gpu_temp, gpu_temp_text);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_gpu_temp, "N/A");
    }

    if(ble_network_scalar_metrics_characteristic_data.network_down_kbytes != BLE_NO_DATA) {
        snprintf(network_down_text, sizeof(network_down_text), "%u", ble_network_scalar_metrics_characteristic_data.network_down_kbytes);
        lv_label_set_text(perf_metrics_ui.label_net_download, network_down_text);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_net_download, "N/A");
    }

    if(ble_network_scalar_metrics_characteristic_data.network_up_kbytes != BLE_NO_DATA) {
        snprintf(network_up_text, sizeof(network_up_text), "%u", ble_network_scalar_metrics_characteristic_data.network_up_kbytes);
        lv_label_set_text(perf_metrics_ui.label_net_upload, network_up_text);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_net_upload, "N/A");
    }

    // Process usage metrics
    char cpu_usage_text[METRIC_MAX_LENGTH];
    char gpu_usage_text[METRIC_MAX_LENGTH];
    char ram_usage_text[METRIC_MAX_LENGTH];
    char ram_usage_mb[METRIC_MAX_LENGTH];

    if(ble_cpu_gpu_ram_usage_metrics_characteristic_data.cpu_usage_percent != BLE_NO_DATA) {
        snprintf(cpu_usage_text, sizeof(cpu_usage_text), "%u%%", ble_cpu_gpu_ram_usage_metrics_characteristic_data.cpu_usage_percent);
        lv_label_set_text(perf_metrics_ui.label_cpu_usage, cpu_usage_text);
        lv_bar_set_value(perf_metrics_ui.bar_cpu_usage, ble_cpu_gpu_ram_usage_metrics_characteristic_data.cpu_usage_percent, LV_ANIM_ON);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_cpu_usage, "N/A");
        lv_bar_set_value(perf_metrics_ui.bar_cpu_usage, 0, LV_ANIM_ON);
    }

    if(ble_cpu_gpu_ram_usage_metrics_characteristic_data.gpu_usage_percent != BLE_NO_DATA) {
        snprintf(gpu_usage_text, sizeof(gpu_usage_text), "%u%%", ble_cpu_gpu_ram_usage_metrics_characteristic_data.gpu_usage_percent);
        lv_label_set_text(perf_metrics_ui.label_gpu_usage, gpu_usage_text);
        lv_bar_set_value(perf_metrics_ui.bar_gpu_usage, ble_cpu_gpu_ram_usage_metrics_characteristic_data.gpu_usage_percent, LV_ANIM_ON);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_gpu_usage, "N/A");
        lv_bar_set_value(perf_metrics_ui.bar_gpu_usage, 0, LV_ANIM_ON);
    }

    if(ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_percent != BLE_NO_DATA) {
        snprintf(ram_usage_text, sizeof(ram_usage_text), "%u%%", ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_percent);
        lv_label_set_text(perf_metrics_ui.label_ram_usage, ram_usage_text);
        lv_bar_set_value(perf_metrics_ui.bar_ram_usage, ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_percent, LV_ANIM_ON);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_ram_usage, "N/A");
        lv_bar_set_value(perf_metrics_ui.bar_ram_usage, 0, LV_ANIM_ON);
    }

    if(ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_mb != BLE_NO_DATA) {
        snprintf(ram_usage_mb, sizeof(ram_usage_mb), "%u", ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_mb);
        lv_label_set_text(perf_metrics_ui.label_ram_mb, ram_usage_mb);
    }
    else {
        lv_label_set_text(perf_metrics_ui.label_ram_mb, "N/A");
    }
}

static enum smf_state_result performance_metrics_on_state_run(void* o) {
    lv_timer_handler();
    
    if (gpio_pin_get_dt(&button)) {
        // Go back to the main menu
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[MAIN_MENU]);
    }
    else if (new_data) {
        // Acknowledge incoming hardware metrics ONLY IF NEW DATA IS AVAILABLE
        new_data = false;

        perf_metrics_update_labels();
    }

    return SMF_EVENT_HANDLED;
}

/**
 * Computer details states
 */
static void computer_details_on_state_entry(void* o) {
    // Clear any existing screen contents to display the new menu
    lv_obj_clean(screen);

    // FLEX LAYOUTS should be used to organize UI widgets/elements, not hard-coded coordinates

    // Declare and initialize UI components here (when they're actually needed) so that RAM isn't wasted storing unused variables.
    // Similar to initializing and adding buttons to the screen in main_menu_entry, adding components to the "screen" here actually
    // adds them to the heap which LVGL handles on its own end. The components are NOT purely local stack variables just because
    // they're declared within this function. In reality, they persist on the heap until "cleared".

    /**
     * An exception to the above statements is our metrics widgets that must be constantly updated via bluetooth. These
     * metrics need to be explicitly declared statically similar to our "screen" variable so that their data is persistent 
     * throughout runtime since these hold actual data unlike other LVGL components which are essentially purely visual.
     * These metrics will be "fed" to the visual LVGL components to display metrics on our LCD.
     */

    lv_obj_t* details_container = lv_obj_create(screen);
    lv_obj_remove_style_all(details_container);
    lv_obj_set_size(details_container, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(details_container, LV_FLEX_FLOW_COLUMN); // Stack the PC name and cards top-to-bottom
    lv_obj_set_style_pad_row(details_container, 12, 0);
    lv_obj_set_style_pad_all(details_container, 12, 0);

    // Invisible column that keeps the caption and PC name close together
    lv_obj_t* hero = lv_obj_create(details_container);
    lv_obj_remove_style_all(hero);
    lv_obj_set_size(hero, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(hero, 2, 0);

    lv_obj_t* system_caption = lv_label_create(hero);
    lv_obj_add_style(system_caption, &style_caption, 0);
    lv_label_set_text(system_caption, "System");

    lv_obj_t* system_details = lv_label_create(hero);
    lv_obj_set_size(system_details, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_add_style(system_details, &style_value, 0);
    lv_label_set_text(system_details, "N/A");
    computer_details_ui.label_system_details = system_details;

    computer_details_ui.label_cpu_details = create_detail_card(details_container, "CPU");

    computer_details_ui.label_gpu_details = create_detail_card(details_container, "GPU");

    computer_details_ui.label_ram_speed = create_detail_card(details_container, "RAM Speed");

    // Show whatever details we already have instead of waiting for the next BLE write
    computer_details_update_labels();
}

// Fills every Computer Details label from the latest stored BLE data (shows N/A where there is none)
static void computer_details_update_labels(void) {
    if (*ble_system_details) {
        lv_label_set_text(computer_details_ui.label_system_details, ble_system_details);
    }
    else {
        lv_label_set_text(computer_details_ui.label_system_details, "N/A");
    }

    if (*ble_cpu_details) {
        lv_label_set_text(computer_details_ui.label_cpu_details, ble_cpu_details);
    }
    else {
        lv_label_set_text(computer_details_ui.label_cpu_details, "N/A");
    }

    if (*ble_gpu_details) {
        lv_label_set_text(computer_details_ui.label_gpu_details, ble_gpu_details);
    }
    else {
        lv_label_set_text(computer_details_ui.label_gpu_details, "N/A");
    }

    // RAM speed arrives as a number, so turn it into text (with its unit) before giving it to the label
    char ram_speed_text[METRIC_MAX_LENGTH];

    if (ble_cpu_gpu_scalar_metrics_characteristic_data.ram_speed != BLE_NO_DATA) {
        snprintf(ram_speed_text, sizeof(ram_speed_text), "%u MT/s", ble_cpu_gpu_scalar_metrics_characteristic_data.ram_speed);
        lv_label_set_text(computer_details_ui.label_ram_speed, ram_speed_text);
    }
    else {
        lv_label_set_text(computer_details_ui.label_ram_speed, "N/A");
    }
}

static enum smf_state_result computer_details_on_state_run(void* o) {
    lv_timer_handler();
    
    if (gpio_pin_get_dt(&button)) {
        // Go back to the main menu
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[MAIN_MENU]);
    }
    else if (new_data) {
        new_data = false; // acknowledge that we are processing data

        computer_details_update_labels();
    }

    return SMF_EVENT_HANDLED;
}

/**
 * Media controls states
 */

static void media_controls_on_state_entry(void* o) {
    // Clear any existing screen contents to display the new menu
    lv_obj_clean(screen);

    // Full-screen column that holds the cards, centered top-to-bottom
    lv_obj_t* column = lv_obj_create(screen);
    lv_obj_remove_style_all(column);
    lv_obj_set_size(column, lv_pct(100), lv_pct(100));
    lv_obj_set_style_pad_all(column, 12, 0);
    lv_obj_set_style_pad_row(column, 12, 0);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(column, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    /**
     * Playback card
     */

    lv_obj_t* playback_row = create_media_card(column, "Playback");

    create_media_button(playback_row, LV_SYMBOL_PREV, 56, 56, lv_back_cb);

    // Play/Pause is the main control, so it is bigger and uses the accent colour
    lv_obj_t* play_pause_button = create_media_button(playback_row, LV_SYMBOL_PLAY LV_SYMBOL_PAUSE, 68, 68, lv_play_pause_cb);
    lv_obj_set_style_bg_color(play_pause_button, lv_color_hex(DARK_BLUE), 0);

    create_media_button(playback_row, LV_SYMBOL_NEXT, 56, 56, lv_next_cb);

    /**
     * Volume card
     */

    lv_obj_t* volume_row = create_media_card(column, "Volume");

    create_media_button(volume_row, LV_SYMBOL_MINUS, 120, 44, lv_vol_down_cb);
    create_media_button(volume_row, LV_SYMBOL_PLUS, 120, 44, lv_vol_up_cb);
}

static enum smf_state_result media_controls_on_state_run(void* o) {
    lv_timer_handler();

    if (gpio_pin_get_dt(&button)) {
        // Go back to the main menu
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[MAIN_MENU]);
    }

    return SMF_EVENT_HANDLED;
}

/**
 * Initializing advertising states
 */
static void init_advertising_on_state_entry(void* o) {
    // We're now handling the restart request. Clearing it stops main from re-initializing the state
    // machine, so retries happen in this state's run function without rebuilding the screen.
    atomic_set(&restart_advertising, false);

    // Clear any existing screen contents to display the initializing message
    lv_obj_clean(screen);

    lv_obj_t* init_label = lv_label_create(screen);
    lv_label_set_text(init_label, "Initializing...");
    lv_obj_center(init_label);
}

static enum smf_state_result init_advertising_on_state_run(void* o) {
    lv_timer_handler();

    // After a failed attempt, wait before trying again
    uint32_t now_ms = k_uptime_get_32();
    if (now_ms - last_advertising_attempt_ms < ADVERTISING_RETRY_MS) {
        return SMF_EVENT_HANDLED;
    }
    last_advertising_attempt_ms = now_ms;

    // Start BLE advertising
    err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ble_advertising_data, advertising_data_array_size,
                          ble_scan_response_data, scan_response_data_array_size);
    if (err) {
        printk("Advertising failed to start (err %d)\n", err);
        return SMF_EVENT_HANDLED; // Stay on this screen and try again later
    }

    smf_set_state(SMF_CTX(&ui_state_object), &ui_states[RESET]);

    return SMF_EVENT_HANDLED;
}

/**
 * Waiting for connection states
 */
static void waiting_for_connection_on_state_entry(void* o) {
    // Clear any existing screen contents to display the waiting message
    lv_obj_clean(screen);

    // Full-screen container that stacks the spinner and message top-to-bottom
    lv_obj_t* waiting_container = lv_obj_create(screen);
    lv_obj_remove_style_all(waiting_container);
    lv_obj_set_size(waiting_container, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(waiting_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(waiting_container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER);

    // Loading spinner (LVGL animates this during lv_timer_handler)
    lv_obj_t* waiting_spinner = lv_spinner_create(waiting_container);
    lv_obj_set_size(waiting_spinner, 60, 60);
    lv_obj_set_style_arc_color(waiting_spinner, lv_color_hex(DARK_BLUE), LV_PART_INDICATOR); // the moving arc

    // Waiting message
    lv_obj_t* waiting_label = lv_label_create(waiting_container);
    lv_label_set_text(waiting_label, "Waiting to connect...");
    lv_obj_set_style_text_font(waiting_label, &lv_font_montserrat_24, 0);
}

static enum smf_state_result waiting_for_connection_on_state_run(void* o) {
    lv_timer_handler();

    if (atomic_get(&connected)) {
        smf_set_state(SMF_CTX(&ui_state_object), &ui_states[MAIN_MENU]);
    }

    return SMF_EVENT_HANDLED;
}

/**
 * Reset states
 */
static void reset_on_state_entry(void* o) {
    // reset the received string buffers
    *ble_system_details = 0;
    *ble_cpu_details = 0;
    *ble_gpu_details = 0;

    // reset the received metrics structs
    ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_clock_mhz = BLE_NO_DATA;
    ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_power_watts = BLE_NO_DATA;
    ble_cpu_gpu_scalar_metrics_characteristic_data.cpu_temp_celsius = BLE_NO_DATA;
    ble_cpu_gpu_scalar_metrics_characteristic_data.gpu_temp_celsius = BLE_NO_DATA;
    ble_cpu_gpu_scalar_metrics_characteristic_data.ram_speed = BLE_NO_DATA;

    ble_network_scalar_metrics_characteristic_data.network_down_kbytes = BLE_NO_DATA;
    ble_network_scalar_metrics_characteristic_data.network_up_kbytes = BLE_NO_DATA;

    ble_cpu_gpu_ram_usage_metrics_characteristic_data.cpu_usage_percent = BLE_NO_DATA;
    ble_cpu_gpu_ram_usage_metrics_characteristic_data.gpu_usage_percent = BLE_NO_DATA;
    ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_percent = BLE_NO_DATA;
    ble_cpu_gpu_ram_usage_metrics_characteristic_data.ram_usage_mb = BLE_NO_DATA;

    // clear the new_data flag
    new_data = false;
}

static enum smf_state_result reset_on_state_run(void* o) {
    smf_set_state(SMF_CTX(&ui_state_object), &ui_states[WAITING_FOR_CONNECTION]);

    return SMF_EVENT_HANDLED;
}
