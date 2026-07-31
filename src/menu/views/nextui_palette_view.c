/**
 * @file nextui_palette_view.c
 * @brief NextUI palette picker view.
 * @ingroup view
 *
 * Lists the palettes embedded in the ROM and any found in
 * `sd:/menu/palettes`. The whole screen live-previews the highlighted
 * palette (the theme is re-baked as the highlight moves, and the
 * background renders as the palette's flat background color), with a
 * compact strip of the seven colors on the right. `A` applies and
 * persists; `B` restores the colors from before the picker opened.
 */

#include "../fonts.h"
#include "../nextui_palette.h"
#include "../sound.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"

#define PREVIEW_SWATCH_SIZE   (36)
#define PREVIEW_SWATCH_GAP    (8)
#define PREVIEW_FRAME_COLOR   RGBA32(0x60, 0x60, 0x60, 0xFF)

static nextui_palette_t palettes[NEXTUI_PALETTES_MAX];
static int palettes_count = 0;
static int selected = -1;

// The settings values from before the picker opened, so B can undo the
// live preview. Covers exactly the fields nextui_palette_apply mutates.
static char *saved_colors[7];
static char *saved_palette = NULL;
static bool saved_title_pill = false;
static bool backup_valid = false;

static void backup_free (void) {
    if (!backup_valid) {
        return;
    }
    for (int i = 0; i < 7; i++) {
        free(saved_colors[i]);
        saved_colors[i] = NULL;
    }
    free(saved_palette);
    saved_palette = NULL;
    backup_valid = false;
}

static void backup_take (menu_t *menu) {
    backup_free();
    for (int i = 0; i < 7; i++) {
        saved_colors[i] = strdup(menu->settings.theme_color[i] ? menu->settings.theme_color[i] : "");
    }
    saved_palette = strdup(menu->settings.theme_palette ? menu->settings.theme_palette : "");
    saved_title_pill = menu->settings.theme_title_pill;
    backup_valid = true;
}

static void backup_restore (menu_t *menu) {
    if (!backup_valid) {
        return;
    }
    for (int i = 0; i < 7; i++) {
        free(menu->settings.theme_color[i]);
        menu->settings.theme_color[i] = saved_colors[i];
        saved_colors[i] = NULL;
    }
    free(menu->settings.theme_palette);
    menu->settings.theme_palette = saved_palette;
    saved_palette = NULL;
    menu->settings.theme_title_pill = saved_title_pill;
    backup_valid = false;

    theme_init(&menu->settings);
    fonts_theme_refresh_styles();
}

/** @brief Re-bake the live theme to the highlighted palette (no save). */
static void preview_selected (menu_t *menu) {
    if (selected == -1) {
        return;
    }
    nextui_palette_apply(&menu->settings, &palettes[selected]);
    theme_init(&menu->settings);
    fonts_theme_refresh_styles();
}

static void apply_selected (menu_t *menu) {
    nextui_palette_apply(&menu->settings, &palettes[selected]);
    settings_save(&menu->settings);
    theme_init(&menu->settings);
    fonts_theme_refresh_styles();
    backup_free();

    menu->next_mode = MENU_MODE_NEXTUI_COLORS;
    sound_play_effect(SFX_SETTING);
}

static void process (menu_t *menu) {
    if (!theme_is_nextui()) {
        backup_restore(menu);
        menu->next_mode = MENU_MODE_BROWSER;
        return;
    }

    if (menu->actions.go_down && (selected < (palettes_count - 1))) {
        selected++;
        preview_selected(menu);
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_up && (selected > 0)) {
        selected--;
        preview_selected(menu);
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.enter && (selected != -1)) {
        apply_selected(menu);
    } else if (menu->actions.back) {
        backup_restore(menu);
        menu->next_mode = MENU_MODE_NEXTUI_COLORS;
        sound_play_effect(SFX_EXIT);
    }
}

/** @brief Vertical strip previewing the highlighted palette's seven colors. */
static void preview_draw (const nextui_palette_t *palette) {
    float x = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - PREVIEW_SWATCH_SIZE;
    float total = (7 * PREVIEW_SWATCH_SIZE) + (6 * PREVIEW_SWATCH_GAP);
    float y = DISPLAY_CENTER_Y - (total / 2);

    ui_components_nextui_panel_draw(
        x - PREVIEW_SWATCH_GAP, y - PREVIEW_SWATCH_GAP,
        x + PREVIEW_SWATCH_SIZE + PREVIEW_SWATCH_GAP, y + total + PREVIEW_SWATCH_GAP,
        PREVIEW_FRAME_COLOR
    );

    for (int i = 0; i < 7; i++) {
        color_t color;
        if (!theme_parse_hex_color(palette->colors[i], &color)) {
            continue;
        }
        float swatch_y = y + (i * (PREVIEW_SWATCH_SIZE + PREVIEW_SWATCH_GAP));
        ui_components_nextui_panel_draw(x, swatch_y, x + PREVIEW_SWATCH_SIZE, swatch_y + PREVIEW_SWATCH_SIZE, color);
    }
}

static void draw (menu_t *menu, surface_t *display) {
    rdpq_attach(display, NULL);

    if (!theme_is_nextui()) {
        ui_components_background_draw();
        rdpq_detach_show();
        return;
    }

    // A flat clear in the previewed background color (never the background
    // image) so the Background slot is always visible on this screen.
    rdpq_clear(theme_color(THEME_COLOR_BACKGROUND));

    ui_components_nextui_title_draw(0, "Palettes");

    int list_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN;
    int visible_rows = (NEXTUI_HINT_Y - NEXTUI_BUTTON_MARGIN - list_y) / NEXTUI_SETTINGS_ROW_HEIGHT;
    float available_width = VISIBLE_AREA_WIDTH - (NEXTUI_BUTTON_PADDING * 4) - PREVIEW_SWATCH_SIZE - (PREVIEW_SWATCH_GAP * 2);

    if (palettes_count == 0) {
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, STL_GRAY,
            NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, list_y,
            available_width, NEXTUI_SETTINGS_ROW_HEIGHT,
            ALIGN_LEFT, "no palettes found"
        );
    }

    int window_start = 0;
    if (selected >= visible_rows) {
        window_start = selected - visible_rows + 1;
    }

    for (int i = 0; i < palettes_count; i++) {
        int row = i - window_start;
        if (row < 0 || row >= visible_rows) {
            continue;
        }

        float y = list_y + (row * NEXTUI_SETTINGS_ROW_HEIGHT);
        const char *name = palettes[i].name;

        if (i == selected) {
            float text_width = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, name);
            bool clamped = (text_width > available_width);
            if (clamped) {
                text_width = available_width;
            }
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, text_width + (NEXTUI_BUTTON_PADDING * 2), NEXTUI_SETTINGS_ROW_HEIGHT, theme_color(THEME_COLOR_MAIN));
            if (clamped) {
                ui_components_nextui_marquee_text_draw(
                    FNT_NEXTUI_SMALL, STL_BLACK,
                    NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                    available_width, NEXTUI_SETTINGS_ROW_HEIGHT,
                    name
                );
            } else {
                ui_components_nextui_pill_text_draw(
                    FNT_NEXTUI_SMALL, STL_BLACK,
                    NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                    0, NEXTUI_SETTINGS_ROW_HEIGHT,
                    ALIGN_LEFT, name
                );
            }
        } else {
            ui_components_nextui_pill_text_draw(
                FNT_NEXTUI_SMALL, STL_DEFAULT,
                NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                available_width, NEXTUI_SETTINGS_ROW_HEIGHT,
                ALIGN_LEFT, name
            );
        }
    }

    if (selected != -1) {
        preview_draw(&palettes[selected]);
    }

    if (selected != -1) {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
            { "A", "APPLY" },
        }, 2);
    } else {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    }

    rdpq_detach_show();
}

void view_nextui_palette_init (menu_t *menu) {
    nextui_palettes_free(palettes, palettes_count);
    palettes_count = nextui_palettes_scan(menu->storage_prefix, palettes, NEXTUI_PALETTES_MAX);

    selected = (palettes_count > 0) ? 0 : -1;
    if (menu->settings.theme_palette && menu->settings.theme_palette[0]) {
        for (int i = 0; i < palettes_count; i++) {
            if (strcmp(palettes[i].name, menu->settings.theme_palette) == 0) {
                selected = i;
                break;
            }
        }
    }

    backup_take(menu);
    preview_selected(menu);
}

void view_nextui_palette_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}
