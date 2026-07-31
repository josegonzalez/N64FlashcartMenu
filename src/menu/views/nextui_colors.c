/**
 * @file nextui_colors.c
 * @brief NextUI theme colors hub view.
 * @ingroup view
 *
 * Lists the active palette and the seven theme color slots with live
 * swatches. Opened from the settings editor's Menu Colors row; A on the
 * palette row opens the palette picker, A on a slot opens the color editor,
 * and R resets the colors and title pills to NextUI stock.
 */

#include "../fonts.h"
#include "../sound.h"
#include "../settings.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"

#define COLORS_ROW_PALETTE    (0)
#define COLORS_ROW_TITLE_PILL (1 + THEME_COLOR_COUNT)
#define COLORS_ROW_TOTAL      (2 + THEME_COLOR_COUNT)

/** @brief Compact row pitch so all nine rows fit without scrolling. */
#define COLORS_ROW_HEIGHT (36)

/** @brief Neutral frame behind swatches so any color stays visible. */
#define SWATCH_FRAME_COLOR RGBA32(0x60, 0x60, 0x60, 0xFF)
#define SWATCH_WIDTH  (52)
#define SWATCH_HEIGHT (COLORS_ROW_HEIGHT - 12)
/** @brief Fixed width reserved for the hex value column so the swatches
 *         align regardless of each value's rendered text width. */
#define VALUE_COLUMN_WIDTH (110)

static const char *slot_labels[THEME_COLOR_COUNT] = {
    "Main Color",
    "Primary Accent",
    "Secondary Accent",
    "List Text",
    "List Text (Selected)",
    "Hint Text",
    "Background",
};

static int selected_row = 0;
static menu_mode_t origin_mode = MENU_MODE_SETTINGS_EDITOR;

/** @brief Persist and re-apply the theme colors without a reboot. */
static void live_apply (menu_t *menu) {
    settings_save(&menu->settings);
    theme_init(&menu->settings);
    fonts_theme_refresh_styles();
}

static void reset_colors (menu_t *menu) {
    for (int i = 0; i < THEME_COLOR_COUNT; i++) {
        free(menu->settings.theme_color[i]);
        menu->settings.theme_color[i] = strdup(theme_color_default((theme_color_slot_t) (i)));
    }
    free(menu->settings.theme_palette);
    menu->settings.theme_palette = strdup("Default");
    menu->settings.theme_title_pill = false;
    live_apply(menu);
}

static void process (menu_t *menu) {
    if (!theme_is_nextui()) {
        menu->next_mode = MENU_MODE_BROWSER;
        return;
    }

    if (menu->actions.go_up) {
        selected_row = (selected_row > 0) ? (selected_row - 1) : (COLORS_ROW_TOTAL - 1);
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_down) {
        selected_row = (selected_row < (COLORS_ROW_TOTAL - 1)) ? (selected_row + 1) : 0;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.enter) {
        if (selected_row == COLORS_ROW_PALETTE) {
            menu->next_mode = MENU_MODE_NEXTUI_PALETTE;
            sound_play_effect(SFX_ENTER);
        } else if (selected_row == COLORS_ROW_TITLE_PILL) {
            menu->settings.theme_title_pill = !menu->settings.theme_title_pill;
            live_apply(menu);
            sound_play_effect(SFX_SETTING);
        } else {
            nextui_color_editor_open(menu, (theme_color_slot_t) (selected_row - 1));
            sound_play_effect(SFX_ENTER);
        }
    } else if ((menu->actions.go_left || menu->actions.go_right) && selected_row == COLORS_ROW_TITLE_PILL) {
        menu->settings.theme_title_pill = !menu->settings.theme_title_pill;
        live_apply(menu);
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.back) {
        menu->next_mode = origin_mode;
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.options) {
        reset_colors(menu);
        sound_play_effect(SFX_SETTING);
    }
}

static void draw (menu_t *menu, surface_t *display) {
    rdpq_attach(display, NULL);

    ui_components_background_draw();

    if (!theme_is_nextui()) {
        rdpq_detach_show();
        return;
    }

    ui_components_nextui_title_draw(0, "Menu Colors");

    int list_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN;

    for (int i = 0; i < COLORS_ROW_TOTAL; i++) {
        float y = list_y + (i * COLORS_ROW_HEIGHT);
        const char *name;
        const char *value;

        if (i == COLORS_ROW_PALETTE) {
            name = "Palette";
            value = (menu->settings.theme_palette && menu->settings.theme_palette[0])
                ? menu->settings.theme_palette
                : "Custom";
        } else if (i == COLORS_ROW_TITLE_PILL) {
            name = "Title Pills";
            value = menu->settings.theme_title_pill ? "On" : "Off";
        } else {
            name = slot_labels[i - 1];
            value = menu->settings.theme_color[i - 1];
        }

        if (i == selected_row) {
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, VISIBLE_AREA_WIDTH, COLORS_ROW_HEIGHT, theme_accent_color());
            float name_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, name);
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, name_w + (NEXTUI_BUTTON_PADDING * 2), COLORS_ROW_HEIGHT, theme_color(THEME_COLOR_MAIN));
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_BLACK, NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y, 0, COLORS_ROW_HEIGHT, ALIGN_LEFT, name);
        } else {
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_DEFAULT, NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y, 0, COLORS_ROW_HEIGHT, ALIGN_LEFT, name);
        }

        float value_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, value);
        float value_x = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - value_w;
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, (i == selected_row) ? STL_DEFAULT : STL_GRAY,
            value_x, y, 0, COLORS_ROW_HEIGHT,
            ALIGN_LEFT, value
        );

        if (i != COLORS_ROW_PALETTE && i != COLORS_ROW_TITLE_PILL) {
            float swatch_x = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - VALUE_COLUMN_WIDTH - NEXTUI_BUTTON_PADDING - SWATCH_WIDTH;
            float swatch_y = y + ((COLORS_ROW_HEIGHT - SWATCH_HEIGHT) / 2);
            ui_components_nextui_panel_draw(swatch_x - 2, swatch_y - 2, swatch_x + SWATCH_WIDTH + 2, swatch_y + SWATCH_HEIGHT + 2, SWATCH_FRAME_COLOR);
            ui_components_nextui_panel_draw(swatch_x, swatch_y, swatch_x + SWATCH_WIDTH, swatch_y + SWATCH_HEIGHT, theme_color((theme_color_slot_t) (i - 1)));
        }
    }

    ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
        { "R", "RESET COLORS" },
    }, 1);

    ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
        { "B", "BACK" },
        { "A", "CHANGE" },
    }, 2);

    rdpq_detach_show();
}

void view_nextui_colors_init (menu_t *menu) {
    if (menu->previous_mode == MENU_MODE_SETTINGS_EDITOR || menu->previous_mode == MENU_MODE_BROWSER) {
        origin_mode = menu->previous_mode;
    }
}

void view_nextui_colors_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}
