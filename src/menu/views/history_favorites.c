#include <stdarg.h>
#include "../bookkeeping.h"
#include "../collections.h"
#include "../fonts.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "../sound.h"
#include "views.h"


typedef enum {
    BOOKKEEPING_TAB_CONTEXT_HISTORY,
    BOOKKEEPING_TAB_CONTEXT_FAVORITE,
    BOOKKEEPING_TAB_CONTEXT_COLLECTION,
    BOOKKEEPING_TAB_CONTEXT_NONE
} bookkeeping_tab_context_t;


static bookkeeping_tab_context_t tab_context = BOOKKEEPING_TAB_CONTEXT_NONE;
static int selected_item = -1;
static bookkeeping_item_t *item_list;
static uint16_t item_max = 0;

// Pending R-removal awaiting A-confirm / B-cancel (NextUI theme only).
static bool remove_pending = false;

// Cleaned names shown by the NextUI theme, mirroring the browser: extension
// and trailing tags hidden, with colliding entries falling back to their
// full filename. Sized for the largest context (collections).
static char *display_names[COLLECTION_ITEMS_COUNT];

static void display_names_refresh (void) {
    char buffer[256];
    bool collides[COLLECTION_ITEMS_COUNT] = { false };

    for (int i = 0; i < COLLECTION_ITEMS_COUNT; i++) {
        free(display_names[i]);
        display_names[i] = NULL;
    }

    for (int i = 0; i < item_max; i++) {
        if (item_list[i].bookkeeping_type == BOOKKEEPING_TYPE_EMPTY || !path_has_value(item_list[i].primary_path)) {
            continue;
        }
        theme_display_name(path_last_get(item_list[i].primary_path), buffer, sizeof(buffer));
        display_names[i] = strdup(buffer);
    }

    for (int i = 0; i < item_max; i++) {
        for (int j = i + 1; j < item_max; j++) {
            if (display_names[i] && display_names[j] &&
                strcmp(display_names[i], display_names[j]) == 0) {
                collides[i] = true;
                collides[j] = true;
            }
        }
    }

    for (int i = 0; i < item_max; i++) {
        if (collides[i]) {
            // Colliding entries fall back to their full filename, still with
            // the ordering prefix hidden (as the browser does).
            free(display_names[i]);
            display_names[i] = strdup(theme_trim_sorting_meta(path_last_get(item_list[i].primary_path)));
        }
    }
}

// The highlighted item's real location, cached for the box art lookup and
// refreshed when the selection changes.
static path_t *art_dir = NULL;
static int art_item = -1;

static void art_target_update (menu_t *menu) {
    if (selected_item != art_item) {
        art_item = selected_item;
        if (art_dir) {
            path_free(art_dir);
            art_dir = NULL;
        }
        if (selected_item != -1 && path_has_value(item_list[selected_item].primary_path)) {
            art_dir = path_clone(item_list[selected_item].primary_path);
            path_pop(art_dir);
        }
    }

    bookkeeping_item_t *item = (selected_item != -1) ? &item_list[selected_item] : NULL;

    ui_components_browser_art_update(
        menu->storage_prefix,
        art_dir ? path_get(art_dir) : NULL,
        (item && art_dir) ? path_last_get(item->primary_path) : NULL,
        (item && item->bookkeeping_type == BOOKKEEPING_TYPE_DISK) ? ENTRY_TYPE_DISK : ENTRY_TYPE_ROM
    );
}


static void item_reset_selected(menu_t *menu) {
    selected_item = -1;
    art_item = -2; // Force the art target to refresh even if the index repeats.
    display_names_refresh();

    for(uint16_t i=0; i<item_max; i++) {
        if(item_list[i].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY) {
            selected_item = i;
            break;
        }
    }  
}

static int item_first_occupied (void) {
    for (int i = 0; i < item_max; i++) {
        if (item_list[i].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY) {
            return i;
        }
    }
    return -1;
}

static int item_last_occupied (void) {
    for (int i = item_max - 1; i >= 0; i--) {
        if (item_list[i].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY) {
            return i;
        }
    }
    return -1;
}

static void item_move_next() {
    int last = selected_item;

    do
    {
        selected_item++;

        if(selected_item >= item_max) {
            if (theme_is_nextui() && last != -1) {
                // Wrap to the first occupied slot, matching the browser.
                selected_item = item_first_occupied();
                if (selected_item != last) {
                    sound_play_effect(SFX_CURSOR);
                }
            } else {
                selected_item = last;
            }
            break;
        } else if(item_list[selected_item].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY) {
            sound_play_effect(SFX_CURSOR);
            break;
        }
    } while (true);
}

static void item_move_previous() {
    int last = selected_item;
    do
    {
        selected_item--;

        if(selected_item < 0) {
            if (theme_is_nextui() && last != -1) {
                // Wrap to the last occupied slot, matching the browser.
                selected_item = item_last_occupied();
                if (selected_item != last) {
                    sound_play_effect(SFX_CURSOR);
                }
            } else {
                selected_item = last;
            }
            break;
        } else if(item_list[selected_item].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY) {
            sound_play_effect(SFX_CURSOR);
            break;
        }
    } while (true);
}

/** @brief Move a page of occupied slots in either direction (NextUI paging). */
static void item_move_page (int direction) {
    int start = selected_item;

    for (int n = 0; n < NEXTUI_ROW_COUNT; n++) {
        int probe = selected_item;
        do {
            probe += direction;
        } while (probe >= 0 && probe < item_max &&
                 item_list[probe].bookkeeping_type == BOOKKEEPING_TYPE_EMPTY);
        if (probe < 0 || probe >= item_max) {
            break;
        }
        selected_item = probe;
    }

    if (selected_item != start) {
        sound_play_effect(SFX_CURSOR);
    }
}

static void process(menu_t *menu) {
    if (remove_pending) {
        if (menu->actions.enter) {
            if (tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE) {
                bookkeeping_favorite_remove(&menu->bookkeeping, selected_item);
            } else if (tab_context == BOOKKEEPING_TAB_CONTEXT_COLLECTION) {
                collections_item_remove(menu->storage_prefix, menu->collection.filename, menu->collection.items, selected_item);
            }
            item_reset_selected(menu);
            remove_pending = false;
            sound_play_effect(SFX_SETTING);
        } else if (menu->actions.back) {
            remove_pending = false;
            sound_play_effect(SFX_EXIT);
        }
        return;
    }

    if(menu->actions.go_down) {
        item_move_next();
    } else if(menu->actions.go_up) {
        item_move_previous();
    } else if(menu->actions.enter && selected_item != -1) {

        menu->load.load_favorite_id = -1;
        menu->load.load_history_id = -1;
        menu->load.load_collection_id = -1;

        if(tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE) {
            menu->load.load_favorite_id = selected_item;
        } else if(tab_context == BOOKKEEPING_TAB_CONTEXT_HISTORY) {
            menu->load.load_history_id = selected_item;
        } else if(tab_context == BOOKKEEPING_TAB_CONTEXT_COLLECTION) {
            menu->load.load_collection_id = selected_item;
        }

        if(item_list[selected_item].bookkeeping_type == BOOKKEEPING_TYPE_DISK) {
            menu->next_mode = MENU_MODE_LOAD_DISK;
            sound_play_effect(SFX_ENTER);
        } else if(item_list[selected_item].bookkeeping_type == BOOKKEEPING_TYPE_ROM) {
            menu->next_mode = MENU_MODE_LOAD_ROM;
            sound_play_effect(SFX_ENTER);
        }
    } else if (menu->actions.go_left && !theme_is_nextui()) {
        if(tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE) {
            menu->next_mode = MENU_MODE_HISTORY;
        } else if(tab_context == BOOKKEEPING_TAB_CONTEXT_HISTORY) {
            menu->next_mode = MENU_MODE_BROWSER;
        }
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_right && !theme_is_nextui()) {
        if(tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE) {
            menu->next_mode = MENU_MODE_BROWSER;
        } else if(tab_context == BOOKKEEPING_TAB_CONTEXT_HISTORY) {
            menu->next_mode = MENU_MODE_FAVORITE;
        }
        sound_play_effect(SFX_CURSOR);
    } else if (theme_is_nextui() && menu->actions.go_left && selected_item != -1) {
        // Left/right pages the list, matching the browser.
        item_move_page(-1);
    } else if (theme_is_nextui() && menu->actions.go_right && selected_item != -1) {
        item_move_page(1);
    } else if (theme_is_nextui() && menu->actions.back) {
        menu->next_mode = (tab_context == BOOKKEEPING_TAB_CONTEXT_COLLECTION) ? MENU_MODE_COLLECTIONS : MENU_MODE_BROWSER;
        sound_play_effect(SFX_EXIT);
    } else if (theme_is_nextui() && menu->actions.settings) {
        menu->next_mode = MENU_MODE_SETTINGS_EDITOR;
        sound_play_effect(SFX_SETTING);
    }else if(tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE && menu->actions.options && selected_item != -1) {
        if (theme_is_nextui()) {
            remove_pending = true;
            sound_play_effect(SFX_SETTING);
        } else {
            bookkeeping_favorite_remove(&menu->bookkeeping, selected_item);
            item_reset_selected(menu);
            sound_play_effect(SFX_SETTING);
        }
    } else if(tab_context == BOOKKEEPING_TAB_CONTEXT_COLLECTION && menu->actions.options && selected_item != -1) {
        // The collection contents view is NextUI-only; removal always confirms.
        remove_pending = true;
        sound_play_effect(SFX_SETTING);
    }

    if (theme_is_nextui()) {
        art_target_update(menu);

        if (menu->next_mode != menu->mode) {
            ui_components_browser_art_reset();
        }
    }
}

static void draw_list(menu_t *menu, surface_t *display) {
    if(selected_item != -1) {
        float highlight_y = VISIBLE_AREA_Y0 + TEXT_MARGIN_VERTICAL + TAB_HEIGHT +  TEXT_OFFSET_VERTICAL + (selected_item * 19 * 2);

        ui_components_box_draw(
            VISIBLE_AREA_X0,
            highlight_y,
            VISIBLE_AREA_X0 + FILE_LIST_HIGHLIGHT_WIDTH + LIST_SCROLLBAR_WIDTH,
            highlight_y + 39,
            FILE_LIST_HIGHLIGHT_COLOR
        );
    }

    char buffer[1024];
    buffer[0] = 0;

    for(uint16_t i=0; i < item_max; i++) {   
        if(path_has_value(item_list[i].primary_path)) {
            snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "%d  : %s\n", (i+1), path_last_get(item_list[i].primary_path));
        } else {
            snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "%d  : \n", (i+1));
        }

        if(path_has_value(item_list[i].secondary_path)) {
            snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "     %s\n", path_last_get(item_list[i].secondary_path));
        } else {
            snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "\n");
        }
    }

    int nbytes = strlen(buffer);
    rdpq_text_printn(
        &(rdpq_textparms_t) {
            .width = VISIBLE_AREA_WIDTH - (TEXT_MARGIN_HORIZONTAL * 2),
            .height = LAYOUT_ACTIONS_SEPARATOR_Y - OVERSCAN_HEIGHT - (TEXT_MARGIN_VERTICAL * 2),
            .align = ALIGN_LEFT,
            .valign = VALIGN_TOP,
            .wrap = WRAP_ELLIPSES,
            .line_spacing = TEXT_OFFSET_VERTICAL,
        },
        FNT_DEFAULT,
        VISIBLE_AREA_X0 + TEXT_MARGIN_HORIZONTAL,
        VISIBLE_AREA_Y0 + TEXT_MARGIN_VERTICAL + TAB_HEIGHT +  TEXT_OFFSET_VERTICAL,
        buffer,
        nbytes
    );           
}

static void draw_nextui(menu_t *menu, surface_t *display) {
    rdpq_attach(display, NULL);

    ui_components_background_draw();

    ui_components_browser_art_draw();

    ui_components_nextui_hint_group_draw_top(true, (ui_components_nextui_hint_t []) {
        { "START", "SETTINGS" },
    }, 1);

    bool is_favorites = (tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE);
    bool is_collection = (tab_context == BOOKKEEPING_TAB_CONTEXT_COLLECTION);

    const char *title = is_favorites ? "Favorites" : "History";
    if (is_collection) {
        title = menu->collection.title ? menu->collection.title : "Collection";
    }
    ui_components_nextui_title_draw(NEXTUI_TITLE_MAX_WIDTH, title);

    int list_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN;
    int visible_rows = (NEXTUI_HINT_Y - NEXTUI_BUTTON_MARGIN - list_y) / NEXTUI_PILL_HEIGHT;
    float available_width = VISIBLE_AREA_WIDTH - (NEXTUI_BUTTON_PADDING * 2);

    float art_width = ui_components_browser_art_width();
    if (art_width > 0) {
        available_width -= (art_width + (NEXTUI_BUTTON_MARGIN * 2));
    }

    // The bookkeeping list is small and sparse; show items in slot order and
    // slide a window over the occupied slots so the selection stays visible.
    int selected_position = 0;
    int total_positions = 0;
    for (int i = 0; i < item_max; i++) {
        if (item_list[i].bookkeeping_type == BOOKKEEPING_TYPE_EMPTY || !path_has_value(item_list[i].primary_path)) {
            continue;
        }
        if (i == selected_item) {
            selected_position = total_positions;
        }
        total_positions++;
    }

    int window_start = 0;
    if (selected_position >= visible_rows) {
        window_start = selected_position - visible_rows + 1;
    }

    if (total_positions == 0) {
        const char *empty_text = is_favorites ? "no favorites yet" : "nothing played yet";
        if (is_collection) {
            empty_text = "collection is empty";
        }
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, STL_GRAY,
            NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, list_y,
            available_width, NEXTUI_PILL_HEIGHT,
            ALIGN_LEFT, empty_text
        );
    }

    int position = 0;
    for (int i = 0; i < item_max; i++) {
        if (item_list[i].bookkeeping_type == BOOKKEEPING_TYPE_EMPTY || !path_has_value(item_list[i].primary_path)) {
            continue;
        }

        int row = position - window_start;
        position++;
        if (row < 0 || row >= visible_rows) {
            continue;
        }

        float y = list_y + (row * NEXTUI_PILL_HEIGHT);
        const char *name = display_names[i] ? display_names[i] : path_last_get(item_list[i].primary_path);

        if (i == selected_item) {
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

    if ((is_favorites || is_collection) && selected_item != -1) {
        ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
            { "R", "REMOVE" },
        }, 1);
    }

    if (selected_item != -1) {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
            { "A", "PLAY" },
        }, 2);
    } else {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    }

    if (remove_pending && selected_item != -1) {
        const char *name = display_names[selected_item]
            ? display_names[selected_item]
            : path_last_get(item_list[selected_item].primary_path);
        ui_components_messagebox_draw(
            "Remove %s\nfrom %s?\n\nA: Remove\nB: Cancel",
            name,
            (tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE) ? "Favorites" : "this collection"
        );
    }

    rdpq_detach_show();
}

static void draw(menu_t *menu, surface_t *display) {
    if (theme_is_nextui()) {
        draw_nextui(menu, display);
        return;
    }

    rdpq_attach(display, NULL);

    ui_components_background_draw();

    if(tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE) {
        ui_components_tabs_common_draw(2);
    } else if(tab_context == BOOKKEEPING_TAB_CONTEXT_HISTORY) {
        ui_components_tabs_common_draw(1);
    }

    ui_components_layout_draw_tabbed();

    draw_list(menu, display);

    if(selected_item != -1) {
        ui_components_actions_bar_text_draw(
            STL_DEFAULT,
            ALIGN_LEFT, VALIGN_TOP,
            "A: Load Game\n"
            "\n"
        );
        
        if(tab_context == BOOKKEEPING_TAB_CONTEXT_FAVORITE && selected_item != -1) {
            ui_components_actions_bar_text_draw(
                STL_DEFAULT,
                ALIGN_RIGHT, VALIGN_TOP,
                "R: Remove item\n"
                "\n"
            );
        }
    }

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_CENTER, VALIGN_TOP,
        "▼/▲ Scroll | ◀ Tabs ▶\n"
        "%s",
        ctime(&menu->current_time)
    );    

    rdpq_detach_show();   
}

/**
 * @brief Whether the view is re-entered from its own load screen with the
 *        same context, so the previous selection can be kept.
 */
static bool returning_from_load (menu_t *menu, bookkeeping_tab_context_t context) {
    return tab_context == context &&
        (menu->previous_mode == MENU_MODE_LOAD_ROM || menu->previous_mode == MENU_MODE_LOAD_DISK ||
         menu->previous_mode == MENU_MODE_SETTINGS_EDITOR) &&
        selected_item >= 0 && selected_item < item_max &&
        item_list[selected_item].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY;
}

void view_favorite_init (menu_t *menu) {
    bool keep_selection = returning_from_load(menu, BOOKKEEPING_TAB_CONTEXT_FAVORITE);

    tab_context = BOOKKEEPING_TAB_CONTEXT_FAVORITE;
    item_list = menu->bookkeeping.favorite_items;
    item_max = FAVORITES_COUNT;

    if (!keep_selection) {
        item_reset_selected(menu);
    }
    remove_pending = false;
}

void view_favorite_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display); 
}

void view_history_init (menu_t *menu) {
    bool keep_selection = returning_from_load(menu, BOOKKEEPING_TAB_CONTEXT_HISTORY);

    tab_context = BOOKKEEPING_TAB_CONTEXT_HISTORY;
    item_list = menu->bookkeeping.history_items;
    item_max = HISTORY_COUNT;

    if (!keep_selection) {
        item_reset_selected(menu);
    }
    remove_pending = false;
}

void view_history_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}

void view_collection_init (menu_t *menu) {
    bool keep_selection = returning_from_load(menu, BOOKKEEPING_TAB_CONTEXT_COLLECTION);

    tab_context = BOOKKEEPING_TAB_CONTEXT_COLLECTION;
    item_list = menu->collection.items;
    item_max = COLLECTION_ITEMS_COUNT;

    if (!keep_selection) {
        item_reset_selected(menu);
    }
    remove_pending = false;
}

void view_collection_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}
