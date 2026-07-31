/**
 * @file nextui_palette_view.c
 * @brief NextUI palette picker view.
 * @ingroup view
 *
 * Lists the palettes embedded in the ROM and any found in
 * `sd:/menu/palettes`. The whole screen live-previews the highlighted
 * palette (the theme is re-baked as the highlight moves), and a miniature
 * mock screen on the right exercises all seven color slots. `A` applies
 * and persists; `B` restores the colors from before the picker opened.
 */

#include "../fonts.h"
#include "../nextui_palette.h"
#include "../sound.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"

#define PREVIEW_CARD_WIDTH    (250)
#define PREVIEW_CARD_PADDING  (16)
#define PREVIEW_ROW_HEIGHT    (28)
#define PREVIEW_FRAME_COLOR   RGBA32(0x60, 0x60, 0x60, 0xFF)

static nextui_palette_t palettes[NEXTUI_PALETTES_MAX];
static int palettes_count = 0;
static int selected = -1;

// The settings values from before the picker opened, so B can undo the
// live preview. Covers exactly the fields nextui_palette_apply mutates.
static char *saved_colors[7];
static char *saved_palette = NULL;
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

/**
 * @brief A miniature mock screen exercising every color slot of the
 *        highlighted palette: backdrop (c7), heading (c2), selection pill
 *        and its text (c1, c5), list text (c4), and a hint pill with a
 *        button circle (c2 pill, c1 circle, c3 letter, c6 label).
 */
static void preview_card_draw (void) {
    float x1 = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING;
    float x0 = x1 - PREVIEW_CARD_WIDTH;
    float y0 = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + (NEXTUI_BUTTON_MARGIN * 3);
    float content_h = PREVIEW_CARD_PADDING + PREVIEW_ROW_HEIGHT + 6
        + (3 * PREVIEW_ROW_HEIGHT) + 14 + NEXTUI_PILL_HEIGHT + PREVIEW_CARD_PADDING;
    float y1 = y0 + content_h;

    // A neutral frame keeps the card visible when the backdrop color
    // matches whatever is behind it.
    ui_components_nextui_panel_draw(x0 - 2, y0 - 2, x1 + 2, y1 + 2, PREVIEW_FRAME_COLOR);
    ui_components_nextui_panel_draw(x0, y0, x1, y1, theme_color(THEME_COLOR_BACKGROUND));

    float cx = x0 + PREVIEW_CARD_PADDING;
    float cy = y0 + PREVIEW_CARD_PADDING;

    // The 20px face needs a box taller than the mini rows or the text is
    // dropped by the paragraph bound (same trap as the screen titles).
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_NEXTUI_ACCENT,
        cx, cy, 0, PREVIEW_ROW_HEIGHT + 6, ALIGN_LEFT, "Library");
    cy += PREVIEW_ROW_HEIGHT + 6;

    const char *selected_name = "Selected game";
    float selected_w = ui_components_nextui_text_width(FNT_NEXTUI_TINY, selected_name);
    ui_components_nextui_pill_draw(cx, cy, selected_w + (NEXTUI_BUTTON_MARGIN * 2),
        PREVIEW_ROW_HEIGHT, theme_color(THEME_COLOR_MAIN));
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_BLACK,
        cx + NEXTUI_BUTTON_MARGIN, cy, 0, PREVIEW_ROW_HEIGHT, ALIGN_LEFT, selected_name);
    cy += PREVIEW_ROW_HEIGHT;

    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_DEFAULT,
        cx + NEXTUI_BUTTON_MARGIN, cy, 0, PREVIEW_ROW_HEIGHT, ALIGN_LEFT, "Another game");
    cy += PREVIEW_ROW_HEIGHT;
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_DEFAULT,
        cx + NEXTUI_BUTTON_MARGIN, cy, 0, PREVIEW_ROW_HEIGHT, ALIGN_LEFT, "A third game");
    cy += PREVIEW_ROW_HEIGHT + 14;

    const char *hint_label = "PLAY";
    float label_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, hint_label);
    float hint_w = NEXTUI_BUTTON_MARGIN + NEXTUI_BUTTON_SIZE + NEXTUI_BUTTON_MARGIN
        + label_w + NEXTUI_BUTTON_PADDING;
    ui_components_nextui_pill_draw(cx, cy, hint_w, NEXTUI_PILL_HEIGHT, theme_accent_color());
    ui_components_nextui_button_glyph_draw(cx + NEXTUI_BUTTON_MARGIN, cy, "A");
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_NEXTUI_HINT,
        cx + NEXTUI_BUTTON_MARGIN + NEXTUI_BUTTON_SIZE + NEXTUI_BUTTON_MARGIN, cy,
        0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, hint_label);
}

static void draw (menu_t *menu, surface_t *display) {
    rdpq_attach(display, NULL);

    ui_components_background_draw();

    if (!theme_is_nextui()) {
        rdpq_detach_show();
        return;
    }

    ui_components_nextui_title_draw(0, "Palettes");

    int list_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN;
    int visible_rows = (NEXTUI_HINT_Y - NEXTUI_BUTTON_MARGIN - list_y) / NEXTUI_SETTINGS_ROW_HEIGHT;
    float card_x0 = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - PREVIEW_CARD_WIDTH;
    float available_width = (card_x0 - NEXTUI_BUTTON_MARGIN) - (NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING);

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
        preview_card_draw();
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
