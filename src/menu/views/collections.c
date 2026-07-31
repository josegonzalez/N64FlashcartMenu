/**
 * @file collections.c
 * @brief Collections list view (NextUI theme).
 * @ingroup view
 *
 * Lists the collection files found in the Collections folder at the storage
 * root. Selecting one loads its items and opens the collection contents
 * view. Reached only from the NextUI browser's Collections virtual entry.
 */

#include "../collections.h"
#include "../fonts.h"
#include "../sound.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"


static collection_entry_t collections[COLLECTIONS_MAX];
static int collections_count = 0;
static int selected = -1;
static path_t *collections_dir = NULL;


static void open_selected (menu_t *menu) {
    collection_entry_t *entry = &collections[selected];

    free(menu->collection.filename);
    free(menu->collection.title);
    menu->collection.filename = strdup(entry->filename);
    menu->collection.title = strdup(entry->display_name ? entry->display_name : entry->filename);

    collections_load_items(menu->storage_prefix, entry->filename, menu->collection.items);

    menu->next_mode = MENU_MODE_COLLECTION;
    sound_play_effect(SFX_ENTER);
}

static void process (menu_t *menu) {
    if (!theme_is_nextui()) {
        // Only reachable under the NextUI theme; bail out defensively so the
        // classic theme never renders with unloaded NextUI fonts.
        menu->next_mode = MENU_MODE_BROWSER;
        return;
    }

    if (menu->actions.go_down && (collections_count > 1) && (selected != -1)) {
        // Wrap at the edges, matching the browser.
        selected = (selected < (collections_count - 1)) ? (selected + 1) : 0;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_up && (collections_count > 1) && (selected != -1)) {
        selected = (selected > 0) ? (selected - 1) : (collections_count - 1);
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_left && (selected > 0)) {
        // Left/right pages the list, matching the browser.
        selected -= NEXTUI_ROW_COUNT;
        if (selected < 0) {
            selected = 0;
        }
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_right && (selected != -1) && (selected < (collections_count - 1))) {
        selected += NEXTUI_ROW_COUNT;
        if (selected >= collections_count) {
            selected = collections_count - 1;
        }
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.enter && (selected != -1)) {
        open_selected(menu);
    } else if (menu->actions.back) {
        menu->next_mode = MENU_MODE_BROWSER;
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.settings) {
        menu->next_mode = MENU_MODE_SETTINGS_EDITOR;
        sound_play_effect(SFX_SETTING);
    }

    if (collections_dir) {
        ui_components_browser_art_update(
            menu->storage_prefix,
            path_get(collections_dir),
            (selected != -1) ? collections[selected].filename : NULL,
            ENTRY_TYPE_DIR
        );
    }

    if (menu->next_mode != MENU_MODE_COLLECTIONS) {
        ui_components_browser_art_reset();
    }
}

static void draw (menu_t *menu, surface_t *display) {
    rdpq_attach(display, NULL);

    ui_components_background_draw();

    if (!theme_is_nextui()) {
        rdpq_detach_show();
        return;
    }

    ui_components_browser_art_draw();

    ui_components_nextui_hint_group_draw_top(true, (ui_components_nextui_hint_t []) {
        { "START", "SETTINGS" },
    }, 1);

    ui_components_nextui_title_draw(NEXTUI_TITLE_MAX_WIDTH, "Collections");

    int list_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN;
    int visible_rows = (NEXTUI_HINT_Y - NEXTUI_BUTTON_MARGIN - list_y) / NEXTUI_PILL_HEIGHT;
    float available_width = VISIBLE_AREA_WIDTH - (NEXTUI_BUTTON_PADDING * 2);

    float art_width = ui_components_browser_art_width();
    if (art_width > 0) {
        available_width -= (art_width + (NEXTUI_BUTTON_MARGIN * 2));
    }

    if (collections_count == 0) {
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, STL_GRAY,
            NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, list_y,
            available_width, NEXTUI_PILL_HEIGHT,
            ALIGN_LEFT, "no collections yet"
        );
    }

    int window_start = 0;
    if (selected >= visible_rows) {
        window_start = selected - visible_rows + 1;
    }

    for (int i = 0; i < collections_count; i++) {
        int row = i - window_start;
        if (row < 0 || row >= visible_rows) {
            continue;
        }

        float y = list_y + (row * NEXTUI_PILL_HEIGHT);
        const char *name = collections[i].display_name ? collections[i].display_name : collections[i].filename;

        if (i == selected) {
            float text_width = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, name);
            bool clamped = (text_width > available_width);
            if (clamped) {
                text_width = available_width;
            }
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, text_width + (NEXTUI_BUTTON_PADDING * 2), NEXTUI_PILL_HEIGHT, theme_color(THEME_COLOR_MAIN));
            if (clamped) {
                ui_components_nextui_marquee_text_draw(
                    FNT_NEXTUI_SMALL, STL_BLACK,
                    NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                    available_width, NEXTUI_PILL_HEIGHT,
                    name
                );
            } else {
                ui_components_nextui_pill_text_draw(
                    FNT_NEXTUI_SMALL, STL_BLACK,
                    NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                    0, NEXTUI_PILL_HEIGHT,
                    ALIGN_LEFT, name
                );
            }
        } else {
            ui_components_nextui_pill_text_draw(
                FNT_NEXTUI_SMALL, STL_DEFAULT,
                NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                available_width, NEXTUI_PILL_HEIGHT,
                ALIGN_LEFT, name
            );
        }
    }

    if (selected != -1) {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
            { "A", "OPEN" },
        }, 2);
    } else {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    }

    rdpq_detach_show();
}

void view_collections_init (menu_t *menu) {
    collections_scan_free(collections, collections_count);
    collections_count = collections_scan(menu->storage_prefix, collections, COLLECTIONS_MAX);
    selected = (collections_count > 0) ? 0 : -1;

    // Coming back from (or having previously opened) a collection, restore
    // the selection to it instead of jumping to the top of the list.
    if (menu->collection.filename) {
        for (int i = 0; i < collections_count; i++) {
            if (strcmp(collections[i].filename, menu->collection.filename) == 0) {
                selected = i;
                break;
            }
        }
    }

    if (collections_dir) {
        path_free(collections_dir);
    }
    collections_dir = path_init(menu->storage_prefix, COLLECTIONS_DIRECTORY);
}

void view_collections_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}
