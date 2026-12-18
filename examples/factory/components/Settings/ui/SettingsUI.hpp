#pragma once

#include "lvgl.h"

namespace esp_brookesia::apps::settings_ui {

static constexpr lv_coord_t PAGE_HEADER_HEIGHT = 64;
static constexpr lv_coord_t PAGE_HORIZONTAL_MARGIN = 20;
static constexpr lv_coord_t CONTENT_TOP_GAP = 12;
static constexpr lv_coord_t CONTENT_BOTTOM_MARGIN = 24;
static constexpr lv_coord_t ROW_HEIGHT = 68;
static constexpr lv_coord_t CONTROL_PANEL_HEIGHT = 140;
static constexpr uint32_t COLOR_BACKGROUND = 0x000000;
static constexpr uint32_t COLOR_SURFACE = 0x1C1D24;
static constexpr uint32_t COLOR_SURFACE_PRESSED = 0x30333C;
static constexpr uint32_t COLOR_BORDER = 0x3A3A3C;
static constexpr uint32_t COLOR_PRIMARY_TEXT = 0xFFFFFF;
static constexpr uint32_t COLOR_SECONDARY_TEXT = 0xA7A7AD;
static constexpr uint32_t COLOR_ACCENT = 0x48BCFF;

static constexpr lv_coord_t CONTENT_TOP = PAGE_HEADER_HEIGHT + CONTENT_TOP_GAP;

inline lv_obj_t *create_page(lv_obj_t *screen)
{
    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *page = lv_obj_create(screen);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, lv_pct(100), lv_pct(100));
    lv_obj_center(page);
    lv_obj_set_style_bg_color(page, lv_color_hex(COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(page, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    return page;
}

inline lv_obj_t *create_header(
    lv_obj_t *page, const char *title, lv_event_cb_t back_cb = nullptr, void *user_data = nullptr)
{
    lv_obj_t *header = lv_obj_create(page);
    lv_obj_remove_style_all(header);
    lv_obj_set_size(header, lv_pct(100), PAGE_HEADER_HEIGHT);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(header, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_border_color(header, lv_color_hex(COLOR_BORDER), LV_PART_MAIN);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back_button = nullptr;
    if (back_cb != nullptr) {
        back_button = lv_button_create(header);
        lv_obj_set_size(back_button, 52, 52);
        lv_obj_align(back_button, LV_ALIGN_LEFT_MID, 8, 0);
        lv_obj_set_style_radius(back_button, 8, LV_PART_MAIN);
        lv_obj_set_style_border_width(back_button, 0, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(back_button, 0, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(back_button, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_bg_color(back_button, lv_color_hex(COLOR_SURFACE_PRESSED), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(back_button, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_add_event_cb(back_button, back_cb, LV_EVENT_CLICKED, user_data);

        lv_obj_t *back_icon = lv_label_create(back_button);
        lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
        lv_obj_set_style_text_font(back_icon, &lv_font_montserrat_30, LV_PART_MAIN);
        lv_obj_set_style_text_color(back_icon, lv_color_hex(COLOR_PRIMARY_TEXT), LV_PART_MAIN);
        lv_obj_center(back_icon);
    }

    lv_obj_update_layout(page);
    const lv_coord_t title_x = back_button != nullptr ? 72 : PAGE_HORIZONTAL_MARGIN;
    const lv_coord_t title_width = lv_obj_get_width(page) - title_x - PAGE_HORIZONTAL_MARGIN;

    lv_obj_t *title_label = lv_label_create(header);
    lv_label_set_text(title_label, title);
    lv_label_set_long_mode(title_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(title_label, title_width);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_30, LV_PART_MAIN);
    lv_obj_set_style_text_color(title_label, lv_color_hex(COLOR_PRIMARY_TEXT), LV_PART_MAIN);
    lv_obj_align(title_label, LV_ALIGN_LEFT_MID, title_x, 0);

    return back_button;
}

struct Confirmation {
    lv_obj_t *root;
    lv_obj_t *feedback;
    lv_obj_t *cancel;
    lv_obj_t *confirm;

    bool visible() const
    {
        return root && !lv_obj_has_flag(root, LV_OBJ_FLAG_HIDDEN);
    }
};

inline Confirmation create_confirmation(lv_obj_t *parent, const char *title, const char *body,
                                         const char *action, lv_event_cb_t callback, void *context)
{
    Confirmation dialog = {};
    dialog.root = create_page(parent);
    lv_obj_add_flag(dialog.root, LV_OBJ_FLAG_CLICKABLE);
    create_header(dialog.root, title);

    constexpr lv_coord_t button_height = 64;
    const lv_coord_t width = lv_obj_get_content_width(dialog.root) - 2 * PAGE_HORIZONTAL_MARGIN;
    lv_obj_t *notice = lv_label_create(dialog.root);
    lv_obj_set_width(notice, width);
    lv_obj_set_style_text_font(notice, &lv_font_montserrat_22, LV_PART_MAIN);
    lv_obj_set_style_text_color(notice, lv_color_hex(COLOR_PRIMARY_TEXT), LV_PART_MAIN);
    lv_obj_set_style_text_line_space(notice, 4, LV_PART_MAIN);
    lv_label_set_text(notice, body);
    lv_obj_align(notice, LV_ALIGN_TOP_MID, 0, CONTENT_TOP + 8);

    dialog.feedback = lv_label_create(dialog.root);
    lv_obj_set_width(dialog.feedback, width);
    lv_obj_set_style_text_font(dialog.feedback, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(dialog.feedback, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_align(dialog.feedback, LV_ALIGN_BOTTOM_MID, 0, -(CONTENT_BOTTOM_MARGIN + button_height + 16));

    auto add_button = [&](const char *text, bool confirm) {
        lv_obj_t *button = lv_button_create(dialog.root);
        lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_SURFACE), LV_PART_MAIN);
        lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_SURFACE_PRESSED), LV_STATE_PRESSED);
        lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN);
        lv_obj_set_size(button, (width - 12) / 2, button_height);
        lv_obj_align(button, confirm ? LV_ALIGN_BOTTOM_RIGHT : LV_ALIGN_BOTTOM_LEFT,
                     confirm ? -PAGE_HORIZONTAL_MARGIN : PAGE_HORIZONTAL_MARGIN, -CONTENT_BOTTOM_MARGIN);
        lv_obj_t *caption = lv_label_create(button);
        lv_obj_set_style_text_font(caption, &lv_font_montserrat_22, LV_PART_MAIN);
        lv_obj_set_style_text_color(caption, lv_color_hex(confirm ? COLOR_ACCENT : COLOR_PRIMARY_TEXT), LV_PART_MAIN);
        lv_label_set_text(caption, text);
        lv_obj_center(caption);
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, context);
        return button;
    };
    dialog.cancel = add_button("Cancel", false);
    dialog.confirm = add_button(action, true);
    return dialog;
}

// Use the space assigned by Brookesia, which excludes a visible status bar.
// Six large targets fit above the bottom swipe area without scrolling.
inline lv_obj_t *add_home_card(lv_obj_t *page, int index, const void *icon,
                               const char *title, const char *summary, lv_obj_t **value)
{
    constexpr lv_coord_t gap = 12;
    const lv_coord_t width = (lv_obj_get_content_width(page) - 2 * PAGE_HORIZONTAL_MARGIN - gap) / 2;
    const lv_coord_t height = (lv_obj_get_content_height(page) - CONTENT_TOP - CONTENT_BOTTOM_MARGIN - 2 * gap) / 3;
    lv_obj_t *card = lv_button_create(page);
    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, width, height);
    lv_obj_set_pos(card, PAGE_HORIZONTAL_MARGIN + (index % 2) * (width + gap),
                   CONTENT_TOP + (index / 2) * (height + gap));
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(card, lv_color_hex(COLOR_SURFACE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(card, lv_color_hex(COLOR_SURFACE_PRESSED), LV_STATE_PRESSED);
    lv_obj_set_style_radius(card, 18, LV_PART_MAIN);
    lv_obj_set_style_text_color(card, lv_color_hex(COLOR_PRIMARY_TEXT), LV_PART_MAIN);

    lv_obj_t *image;
    if (lv_image_src_get_type(icon) == LV_IMAGE_SRC_SYMBOL) {
        image = lv_label_create(card);
        lv_label_set_text(image, static_cast<const char *>(icon));
        lv_obj_set_width(image, 32);
        lv_obj_set_style_text_align(image, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_text_font(image, &lv_font_montserrat_26, LV_PART_MAIN);
        lv_obj_set_style_text_color(image, lv_color_hex(COLOR_ACCENT), LV_PART_MAIN);
    } else {
        image = lv_image_create(card);
        lv_image_set_src(image, icon);
    }
    lv_obj_align(image, LV_ALIGN_LEFT_MID, 16, -17);

    lv_obj_t *name = lv_label_create(card);
    lv_label_set_text(name, title);
    lv_obj_set_style_text_font(name, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 60, -17);

    lv_obj_t *detail = lv_label_create(card);
    lv_obj_set_width(detail, width - 32);
    lv_obj_set_style_text_font(detail, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(detail, lv_color_hex(COLOR_SECONDARY_TEXT), LV_PART_MAIN);
    lv_label_set_long_mode(detail, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(detail, summary);
    lv_obj_align(detail, LV_ALIGN_LEFT_MID, 18, 19);
    if (value != nullptr) {
        *value = detail;
    }
    return card;
}

inline lv_obj_t *create_content_list(lv_obj_t *page)
{
    lv_obj_update_layout(page);
    const lv_coord_t content_width = lv_obj_get_content_width(page) - PAGE_HORIZONTAL_MARGIN * 2;
    const lv_coord_t content_height = lv_obj_get_content_height(page) - CONTENT_TOP - CONTENT_BOTTOM_MARGIN;
    lv_obj_t *list = lv_list_create(page);
    lv_obj_set_size(list, content_width, content_height);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, CONTENT_TOP);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    return list;
}

inline void init_list_styles(
    lv_style_t &list, lv_style_t &row, lv_style_t &section, lv_style_t &pressed)
{
    lv_style_init(&list);
    lv_style_set_pad_all(&list, 0);
    lv_style_set_pad_row(&list, 6);
    lv_style_set_border_width(&list, 0);
    lv_style_set_radius(&list, 0);
    lv_style_set_bg_color(&list, lv_color_hex(COLOR_BACKGROUND));
    lv_style_set_bg_opa(&list, LV_OPA_TRANSP);

    lv_style_init(&row);
    lv_style_set_height(&row, ROW_HEIGHT);
    lv_style_set_pad_hor(&row, 18);
    lv_style_set_pad_ver(&row, 12);
    lv_style_set_pad_column(&row, 14);
    lv_style_set_border_width(&row, 0);
    lv_style_set_radius(&row, 14);
    lv_style_set_bg_color(&row, lv_color_hex(COLOR_SURFACE));
    lv_style_set_bg_opa(&row, LV_OPA_COVER);
    lv_style_set_text_font(&row, &lv_font_montserrat_22);
    lv_style_set_text_color(&row, lv_color_hex(COLOR_PRIMARY_TEXT));

    lv_style_init(&section);
    lv_style_set_text_font(&section, &lv_font_montserrat_20);
    lv_style_set_text_color(&section, lv_color_hex(COLOR_SECONDARY_TEXT));
    lv_style_set_bg_color(&section, lv_color_hex(COLOR_BACKGROUND));
    lv_style_set_bg_opa(&section, LV_OPA_TRANSP);
    lv_style_set_pad_left(&section, 4);
    lv_style_set_pad_right(&section, 4);
    lv_style_set_pad_top(&section, 8);
    lv_style_set_pad_bottom(&section, 4);

    lv_style_init(&pressed);
    lv_style_set_bg_color(&pressed, lv_color_hex(COLOR_SURFACE_PRESSED));
    lv_style_set_bg_opa(&pressed, LV_OPA_COVER);
    lv_style_set_text_color(&pressed, lv_color_hex(COLOR_PRIMARY_TEXT));
}

inline void reset_list_styles(
    lv_style_t &list, lv_style_t &row, lv_style_t &section, lv_style_t &pressed)
{
    lv_style_reset(&list);
    lv_style_reset(&row);
    lv_style_reset(&section);
    lv_style_reset(&pressed);
}

inline lv_obj_t *add_section(lv_obj_t *list, const char *text, lv_style_t &section_style)
{
    lv_obj_t *section = lv_list_add_text(list, text);
    lv_obj_add_style(section, &section_style, LV_PART_MAIN);
    return section;
}

inline lv_obj_t *get_button_label(lv_obj_t *button)
{
    const uint32_t child_count = lv_obj_get_child_count(button);
    for (uint32_t i = 0; i < child_count; ++i) {
        lv_obj_t *child = lv_obj_get_child(button, i);
        if (lv_obj_has_class(child, &lv_label_class)) {
            return child;
        }
    }
    return nullptr;
}

inline void use_ellipsis_for_button_label(lv_obj_t *button)
{
    lv_obj_set_flex_align(button, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *label = get_button_label(button);
    if (label != nullptr) {
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_flex_grow(label, 1);
    }
}

inline lv_obj_t *add_info_row(
    lv_obj_t *list, const void *icon, const char *name, const char *value, lv_style_t &row_style)
{
    lv_obj_t *row = lv_list_add_button(list, icon, nullptr);
    lv_obj_add_style(row, &row_style, LV_PART_MAIN);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *name_label = lv_label_create(row);
    lv_label_set_text(name_label, name);
    lv_label_set_long_mode(name_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_flex_grow(name_label, 1);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(name_label, lv_color_hex(COLOR_PRIMARY_TEXT), LV_PART_MAIN);

    lv_obj_t *value_label = lv_label_create(row);
    lv_label_set_text(value_label, value);
    lv_label_set_long_mode(value_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(value_label, lv_pct(52));
    lv_obj_set_style_text_align(value_label, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_set_style_text_font(value_label, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_style_text_color(value_label, lv_color_hex(COLOR_SECONDARY_TEXT), LV_PART_MAIN);
    return row;
}

} // namespace esp_brookesia::apps::settings_ui
