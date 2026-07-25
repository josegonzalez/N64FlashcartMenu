/**
 * @file nextui_color_editor.c
 * @brief NextUI single color slot editor view.
 * @ingroup view
 *
 * Edits one theme color slot's R/G/B channels with a live preview swatch.
 * A saves the color (and marks the palette as custom); B discards. Opened
 * through nextui_color_editor_open from the colors hub.
 */

#include <stdio.h>

#include "../fonts.h"
#include "../sound.h"
#include "../settings.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"

#define SWATCH_FRAME_COLOR RGBA32(0x60, 0x60, 0x60, 0xFF)

static const char *slot_labels[THEME_COLOR_COUNT] = {
    "Main Color",
    "Primary Accent",
    "Secondary Accent",
    "List Text",
    "List Text (Selected)",
    "Hint Text",
    "Background",
};

static theme_color_slot_t edited_slot = THEME_COLOR_MAIN;
static int channels[3];
static int selected_channel = 0;

void nextui_color_editor_open (menu_t *menu, theme_color_slot_t slot) {
    edited_slot = slot;
    menu->next_mode = MENU_MODE_NEXTUI_COLOR_EDITOR;
}

static void commit (menu_t *menu) {
    char hex[8];
    snprintf(hex, sizeof(hex), "%02X%02X%02X", channels[0], channels[1], channels[2]);

    free(menu->settings.theme_color[edited_slot]);
    menu->settings.theme_color[edited_slot] = strdup(hex);
    // Hand-edited colors no longer match any palette.
    free(menu->settings.theme_palette);
    menu->settings.theme_palette = strdup("");

    settings_save(&menu->settings);
    theme_init(&menu->settings);
    fonts_theme_refresh_styles();

    menu->next_mode = MENU_MODE_NEXTUI_COLORS;
    sound_play_effect(SFX_SETTING);
}

static void process (menu_t *menu) {
    if (!theme_is_nextui()) {
        menu->next_mode = MENU_MODE_BROWSER;
        return;
    }

    // C-Up/C-Down arrive with go_fast set and step in bigger increments.
    int step = menu->actions.go_fast ? 16 : 1;

    if (menu->actions.go_left) {
        selected_channel = (selected_channel > 0) ? (selected_channel - 1) : 2;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_right) {
        selected_channel = (selected_channel < 2) ? (selected_channel + 1) : 0;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_up) {
        channels[selected_channel] = (channels[selected_channel] + step) & 0xFF;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_down) {
        channels[selected_channel] = (channels[selected_channel] - step) & 0xFF;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.enter) {
        commit(menu);
    } else if (menu->actions.back) {
        menu->next_mode = MENU_MODE_NEXTUI_COLORS;
        sound_play_effect(SFX_EXIT);
    }
}

static void draw (menu_t *menu, surface_t *display) {
    rdpq_attach(display, NULL);

    ui_components_background_draw();

    if (!theme_is_nextui()) {
        rdpq_detach_show();
        return;
    }

    ui_components_nextui_title_pill_draw(false, slot_labels[edited_slot]);

    // Live preview of the working color above the channel fields.
    color_t working = RGBA32(channels[0], channels[1], channels[2], 0xFF);
    float swatch_w = 200;
    float swatch_h = 80;
    float swatch_x = DISPLAY_CENTER_X - (swatch_w / 2);
    float swatch_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + (NEXTUI_BUTTON_MARGIN * 3);
    ui_components_nextui_panel_draw(swatch_x - 2, swatch_y - 2, swatch_x + swatch_w + 2, swatch_y + swatch_h + 2, SWATCH_FRAME_COLOR);
    ui_components_nextui_panel_draw(swatch_x, swatch_y, swatch_x + swatch_w, swatch_y + swatch_h, working);

    char hex[8];
    snprintf(hex, sizeof(hex), "%02X%02X%02X", channels[0], channels[1], channels[2]);
    float hex_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, hex);
    ui_components_nextui_pill_text_draw(
        FNT_NEXTUI_SMALL, STL_DEFAULT,
        DISPLAY_CENTER_X - (hex_w / 2), swatch_y + swatch_h + NEXTUI_BUTTON_MARGIN,
        0, NEXTUI_SETTINGS_ROW_HEIGHT, ALIGN_LEFT, hex
    );

    const char *headers[3] = { "R", "G", "B" };
    char red[8], green[8], blue[8];
    snprintf(red, sizeof(red), "%d", channels[0]);
    snprintf(green, sizeof(green), "%d", channels[1]);
    snprintf(blue, sizeof(blue), "%d", channels[2]);
    const char *values[3] = { red, green, blue };
    ui_component_value_editor(headers, values, 3, selected_channel, 4.0f);

    ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
        { "C", "FAST" },
    }, 1);

    ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
        { "B", "CANCEL" },
        { "A", "SAVE" },
    }, 2);

    rdpq_detach_show();
}

void view_nextui_color_editor_init (menu_t *menu) {
    color_t color;
    if (!theme_parse_hex_color(menu->settings.theme_color[edited_slot], &color)) {
        theme_parse_hex_color(theme_color_default(edited_slot), &color);
    }
    channels[0] = color.r;
    channels[1] = color.g;
    channels[2] = color.b;
    selected_channel = 0;
}

void view_nextui_color_editor_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}
