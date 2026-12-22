#include "ui_helpers.h"

// LVGL style "template"
static lv_style_t style_card;
static lv_style_t style_bar_fill;
static lv_style_t style_bar_track;
lv_style_t style_value;
static lv_style_t style_title;
static lv_style_t style_unit;
lv_style_t style_caption;
static lv_style_t style_detail;

void ui_styles_init(void) {
    static bool initialized = false; // needs to survive between calls, static

    // We need to be careful not to initialize over and over or else memory is wasted
    if (initialized) {
        return;
    }

    lv_style_init(&style_card);
    lv_style_set_bg_color(&style_card, lv_color_hex(0x2B2E34));
    lv_style_set_radius(&style_card, 10);        // corner roundness, in pixels
    lv_style_set_border_width(&style_card, 0);   // remove the default theme border
    lv_style_set_pad_all(&style_card, 10);       // inner padding on all 4 sides

    // Fill colour of every percentage bar (applied to the bar's INDICATOR part, not its track)
    lv_style_init(&style_bar_fill);
    lv_style_set_bg_color(&style_bar_fill, lv_color_hex(DARK_BLUE));

    // Bg colour of percentage bags
    lv_style_init(&style_bar_track);
    lv_style_set_bg_color(&style_bar_track, lv_color_hex(0x0));

    // Styles for the metrics
    lv_style_init(&style_title);
    lv_style_set_text_font(&style_title, &lv_font_montserrat_14); 
    lv_style_set_text_color(&style_title, lv_color_hex(0xFFFFFF));

    lv_style_init(&style_value);
    lv_style_set_text_font(&style_value, &lv_font_montserrat_24); 
    lv_style_set_text_color(&style_value, lv_color_hex(0xE6E6E6));

    lv_style_init(&style_unit);
    lv_style_set_text_font(&style_unit, &lv_font_montserrat_12); 
    lv_style_set_text_color(&style_unit, lv_color_hex(0x9A9DA3));
    // Units sit bottom-aligned next to 24px values. The 24px font's baseline is 5px above its box bottom,
    // the 12px font's is 3px, so lift the unit 2px to make both texts sit on the same baseline
    lv_style_set_pad_bottom(&style_unit, 2);

    // Small grey label that names a stat, e.g. "Download"
    lv_style_init(&style_caption);
    lv_style_set_text_font(&style_caption, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_caption, lv_color_hex(0x9A9DA3));

    // For details on the computer details page
    lv_style_init(&style_detail);
    lv_style_set_text_font(&style_detail, &lv_font_montserrat_14); 
    lv_style_set_text_color(&style_detail, lv_color_hex(0xE6E6E6));

    initialized = true;
}

// Creates an empty card that is as wide as its parent and as tall as its contents.
// Any styling added here applies to every card.
lv_obj_t* create_card(lv_obj_t* parent) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_add_style(card, &style_card, 0);
    lv_obj_set_size(card, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN); // Stack the card's contents top-to-bottom
    return card;
}

lv_obj_t* create_bar(lv_obj_t* parent) {
    lv_obj_t* bar = lv_bar_create(parent);
    lv_obj_set_size(bar, lv_pct(100), 8);
    lv_bar_set_range(bar, 0, 100);
    lv_obj_add_style(bar, &style_bar_fill, LV_PART_INDICATOR);
    lv_obj_add_style(bar, &style_bar_track, LV_PART_MAIN);
    return bar;
}

// Creates the top line of a card: title on the far left, value on the far right.
// Only the value label is returned, since the title never changes after creation.
lv_obj_t* create_header_row(lv_obj_t* parent, const char* title) {
    lv_obj_t* row = create_layout_row(parent);

    lv_obj_t* title_label = lv_label_create(row);
    lv_label_set_text(title_label, title); // LVGL copies the string, so title doesn't need to outlive this call
    lv_obj_add_style(title_label, &style_title, 0);

    lv_obj_t* value_label = lv_label_create(row);
    lv_label_set_text(value_label, "N/A");
    lv_obj_add_style(value_label, &style_value, 0);

    return value_label;
}

// Creates an invisible, full-width row that spreads its children from the far left to the far right.
// Used for any line in a card that holds more than one thing (header, stats).
lv_obj_t* create_layout_row(lv_obj_t* parent) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_remove_style_all(row); // no bg, border, padding from the theme
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    // main axis: push children to opposite ends, cross axis: line up their vertical middles
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return row;
}

// Creates one "big number + small unit" pair, e.g. "68 °C". Only the number label is returned,
// since the unit never changes after creation.
lv_obj_t* create_stat(lv_obj_t* parent, const char* unit) {
    // Tiny invisible row that is only as big as its two labels
    lv_obj_t* stat = lv_obj_create(parent);
    lv_obj_remove_style_all(stat);
    lv_obj_set_size(stat, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(stat, LV_FLEX_FLOW_ROW);
    // cross axis END: bottom-align the labels so the small unit sits low, next to the big number's baseline
    lv_obj_set_flex_align(stat, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(stat, 4, 0); // small gap between number and unit

    lv_obj_t* value_label = lv_label_create(stat);
    lv_label_set_text(value_label, "N/A");
    lv_obj_add_style(value_label, &style_value, 0);

    lv_obj_t* unit_label = lv_label_create(stat);
    lv_label_set_text(unit_label, unit);
    lv_obj_add_style(unit_label, &style_unit, 0);

    return value_label;
}

// Creates a caption stacked on top of a stat, e.g. "Download" above "842 KB/s".
// side picks which edge both lines hug: LV_FLEX_ALIGN_START (left) or LV_FLEX_ALIGN_END (right).
// Only the number label is returned.
lv_obj_t* create_captioned_stat(lv_obj_t* parent, const char* caption, const char* unit, lv_flex_align_t side) {
    // Invisible column, only as big as its contents
    lv_obj_t* stack = lv_obj_create(parent);
    lv_obj_remove_style_all(stack);
    lv_obj_set_size(stack, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(stack, LV_FLEX_FLOW_COLUMN);
    // In a COLUMN the cross axis is horizontal, so the cross argument is what moves children left/right
    lv_obj_set_flex_align(stack, LV_FLEX_ALIGN_START, side, side);
    lv_obj_set_style_pad_row(stack, 2, 0); // small gap between caption and number

    lv_obj_t* caption_label = lv_label_create(stack);
    lv_label_set_text(caption_label, caption);
    lv_obj_add_style(caption_label, &style_caption, 0);

    return create_stat(stack, unit);
}

// Creates a tappable menu card: icon on the left, name over description in the middle, arrow on the right.
// Attach an event callback to the returned card to make it do something.
lv_obj_t* create_menu_card(lv_obj_t* parent, const char* icon, const char* name, const char* description) {
    lv_obj_t* menu_card = create_card(parent);
    lv_obj_set_flex_flow(menu_card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(menu_card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(menu_card, 12, 0);
    lv_obj_set_style_bg_color(menu_card, lv_color_hex(MEDIA_BUTTON_GREY), LV_STATE_PRESSED);

    lv_obj_t* icon_label = lv_label_create(menu_card);
    lv_label_set_text(icon_label, icon);
    lv_obj_add_style(icon_label, &style_value, 0);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(ACCENT_BLUE), 0);
    lv_obj_set_width(icon_label, 28); // icons differ in width, a fixed width keeps the names lined up
    lv_obj_set_style_text_align(icon_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t* text_column = lv_obj_create(menu_card);
    lv_obj_remove_style_all(text_column);
    lv_obj_set_height(text_column, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(text_column, 1);
    lv_obj_set_flex_flow(text_column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(text_column, 2, 0);
    lv_obj_remove_flag(text_column, LV_OBJ_FLAG_CLICKABLE); // let taps through to the card

    lv_obj_t* name_label = lv_label_create(text_column);
    lv_label_set_text(name_label, name);
    lv_obj_add_style(name_label, &style_title, 0);

    lv_obj_t* description_label = lv_label_create(text_column);
    lv_label_set_text(description_label, description);
    lv_obj_add_style(description_label, &style_caption, 0);

    lv_obj_t* arrow_label = lv_label_create(menu_card);
    lv_label_set_text(arrow_label, LV_SYMBOL_RIGHT);
    lv_obj_add_style(arrow_label, &style_caption, 0);

    return menu_card;
}

lv_obj_t* create_detail_card(lv_obj_t* parent, const char* caption) {
    lv_obj_t* detail_card = create_card(parent);
    lv_obj_set_style_pad_row(detail_card, 4, 0);

    lv_obj_t* caption_label = lv_label_create(detail_card);
    lv_obj_add_style(caption_label, &style_caption, 0);
    lv_label_set_text(caption_label, caption);
    lv_obj_set_size(caption_label, lv_pct(100), LV_SIZE_CONTENT);

    lv_obj_t* value_label = lv_label_create(detail_card);
    lv_obj_add_style(value_label, &style_detail, 0);
    lv_label_set_text(value_label, "N/A");
    lv_obj_set_size(value_label, lv_pct(100), LV_SIZE_CONTENT);
    
    return value_label;
}

// Creates a card with a small grey caption and, under it, an evenly spaced row for buttons.
// The row is returned, since that is where the buttons go.
lv_obj_t* create_media_card(lv_obj_t* parent, const char* caption) {
    lv_obj_t* media_card = create_card(parent);
    lv_obj_set_style_pad_row(media_card, 8, 0);

    lv_obj_t* caption_label = lv_label_create(media_card);
    lv_label_set_text(caption_label, caption);
    lv_obj_add_style(caption_label, &style_caption, 0);

    lv_obj_t* button_row = create_layout_row(media_card);
    lv_obj_set_flex_align(button_row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    return button_row;
}

// Creates one rounded media button with an icon in its center. callback runs when the button is tapped.
// Equal width and height gives a circle, a larger width gives a pill shape.
lv_obj_t* create_media_button(lv_obj_t* parent, const char* symbol, int32_t width, int32_t height, lv_event_cb_t callback) {
    lv_obj_t* media_button = lv_button_create(parent);
    lv_obj_set_size(media_button, width, height);
    lv_obj_set_style_radius(media_button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(media_button, lv_color_hex(MEDIA_BUTTON_GREY), 0);
    lv_obj_set_style_shadow_width(media_button, 0, 0);
    lv_obj_add_event_cb(media_button, callback, LV_EVENT_CLICKED, NULL);

    lv_obj_t* icon_label = lv_label_create(media_button);
    lv_label_set_text(icon_label, symbol);
    lv_obj_add_style(icon_label, &style_value, 0);
    lv_obj_center(icon_label);

    return media_button;
}
