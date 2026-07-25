/**
 * @file file_list.c
 * @brief Implementation of the file list UI component.
 * @ingroup ui_components
 */

#include <stdlib.h>
#include <stdint.h>

#include "../ui_components.h"
#include "../fonts.h"
#include "constants.h"
#include "theme.h"

/**
 * @brief Icon string for directory entries in the file list.
 */
static const char *directory_icon = "[DIR] ";
// static const char *archive_icon = "[Zip] ";
// static const char *rom_icon = "[Rom] ";
// static const char *disk_icon = "[Disk] ";
// static const char *music_icon = "[Mp3] ";
// static const char *text_icon = "[Txt] ";
// static const char *image_icon = "[Png] ";
// static const char *save_icon = "[Save] ";
// static const char *other_icon = "[?] ";

static rdpq_paragraph_t *file_list_layout_buffer;
static size_t file_list_layout_capacity;

static rdpq_paragraph_t *file_list_layout_get(size_t required_capacity) {
    if (required_capacity == 0) {
        required_capacity = 1;
    }

    if (required_capacity <= file_list_layout_capacity) {
        memset(file_list_layout_buffer, 0, sizeof(rdpq_paragraph_t));
        file_list_layout_buffer->capacity = required_capacity;
        return file_list_layout_buffer;
    }

    size_t new_capacity = file_list_layout_capacity > 0 ? file_list_layout_capacity : 64;
    while (new_capacity < required_capacity) {
        size_t prev = new_capacity;
        new_capacity += new_capacity / 2;
        if (new_capacity <= prev) {
            return NULL;
        }
    }

    if (new_capacity > (SIZE_MAX - sizeof(rdpq_paragraph_t)) / sizeof(rdpq_paragraph_char_t)) {
        return NULL;
    }

    size_t bytes = sizeof(rdpq_paragraph_t) + (sizeof(rdpq_paragraph_char_t) * new_capacity);
    rdpq_paragraph_t *grown = realloc(file_list_layout_buffer, bytes);
    if (!grown) {
        return NULL;
    }

    file_list_layout_buffer = grown;
    file_list_layout_capacity = new_capacity;

    memset(file_list_layout_buffer, 0, sizeof(rdpq_paragraph_t));
    file_list_layout_buffer->capacity = required_capacity;
    return file_list_layout_buffer;
}

void ui_components_file_list_free(void) {
    free(file_list_layout_buffer);
    file_list_layout_buffer = NULL;
    file_list_layout_capacity = 0;
}

/**
 * @brief Format the file size into a human-readable string.
 *
 * @param buffer Buffer to store the formatted string.
 * @param size Size of the file in bytes.
 * @return Number of characters written to the buffer.
 */
static int format_file_size(char *buffer, int64_t size) {
    if (size < 0) {
        return sprintf(buffer, "unknown");
    } else if (size == 0) {
        return sprintf(buffer, "empty");
    } else if (size < 8 * 1024) {
        return sprintf(buffer, "%lld B", size);
    } else if (size < 4 * 1024 * 1024) {
        return sprintf(buffer, "%lld kB", size / 1024);
    } else if (size < 1 * 1024 * 1024 * 1024) {
        return sprintf(buffer, "%lld MB", size / 1024 / 1024);
    } else {
        return sprintf(buffer, "%lld GB", size / 1024 / 1024 / 1024);
    }
}

static float nextui_right_margin = 0;
static float nextui_top_row_right_margin = 0;
static int nextui_window_start = 0;

void ui_components_file_list_set_nextui_margins(float right_margin, float top_row_right_margin) {
    nextui_right_margin = right_margin;
    nextui_top_row_right_margin = top_row_right_margin;
}

/**
 * @brief Draw the file list in the NextUI style.
 *
 * Rows of NEXTUI_PILL_HEIGHT with a sliding window; the selected row gets a
 * white stadium pill with black text, others draw as plain white text.
 *
 * @param list Pointer to the list of file entries.
 * @param entries Number of entries in the list.
 * @param selected Index of the currently selected entry.
 */
static void nextui_file_list_draw(entry_t *list, int entries, int selected) {
    if (entries == 0) {
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, STL_GRAY,
            NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, NEXTUI_LIST_Y,
            VISIBLE_AREA_WIDTH - (NEXTUI_BUTTON_PADDING * 2), NEXTUI_PILL_HEIGHT,
            ALIGN_LEFT, "empty folder"
        );
        return;
    }

    if (selected < nextui_window_start) {
        nextui_window_start = selected;
    }
    if (selected >= (nextui_window_start + NEXTUI_ROW_COUNT)) {
        nextui_window_start = selected - NEXTUI_ROW_COUNT + 1;
    }
    if (nextui_window_start > (entries - NEXTUI_ROW_COUNT)) {
        nextui_window_start = entries - NEXTUI_ROW_COUNT;
    }
    if (nextui_window_start < 0) {
        nextui_window_start = 0;
    }

    for (int row = 0; row < NEXTUI_ROW_COUNT; row++) {
        int entry_index = nextui_window_start + row;
        if (entry_index >= entries) {
            break;
        }

        entry_t *entry = &list[entry_index];
        float y = NEXTUI_LIST_Y + (row * NEXTUI_PILL_HEIGHT);

        // NextUI-style clean name (extension and tags stripped); the raw
        // filename is kept when cleaning would collide with another entry.
        const char *display_name = entry->display_name ? entry->display_name : entry->name;

        float right_margin = nextui_right_margin;
        if ((row == 0) && (nextui_top_row_right_margin > right_margin)) {
            right_margin = nextui_top_row_right_margin;
        }

        float available_width = (VISIBLE_AREA_X1 - right_margin) - NEXTUI_LIST_X - (NEXTUI_BUTTON_PADDING * 2);
        if (available_width < NEXTUI_BUTTON_PADDING) {
            available_width = NEXTUI_BUTTON_PADDING;
        }

        if (entry_index == selected) {
            float text_width = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, display_name);
            bool clamped = (text_width > available_width);
            if (clamped) {
                text_width = available_width;
            }
            float pill_width = text_width + (NEXTUI_BUTTON_PADDING * 2);
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, pill_width, NEXTUI_PILL_HEIGHT, theme_color(THEME_COLOR_MAIN));
            if (clamped) {
                ui_components_nextui_marquee_text_draw(
                    FNT_NEXTUI_SMALL, STL_BLACK,
                    NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                    available_width, NEXTUI_PILL_HEIGHT,
                    display_name
                );
            } else {
                ui_components_nextui_pill_text_draw(
                    FNT_NEXTUI_SMALL, STL_BLACK,
                    NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                    0, NEXTUI_PILL_HEIGHT,
                    ALIGN_LEFT, display_name
                );
            }
        } else {
            menu_font_style_t style = (entry->type == ENTRY_TYPE_OTHER) ? STL_GRAY : STL_DEFAULT;
            ui_components_nextui_pill_text_draw(
                FNT_NEXTUI_SMALL, style,
                NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y,
                available_width, NEXTUI_PILL_HEIGHT,
                ALIGN_LEFT, display_name
            );
        }
    }
}

/**
 * @brief Draw the file list UI component.
 *
 * @param list Pointer to the list of file entries.
 * @param entries Number of entries in the list.
 * @param selected Index of the currently selected entry.
 */
void ui_components_file_list_draw(entry_t *list, int entries, int selected) {
    if (theme_is_nextui()) {
        nextui_file_list_draw(list, entries, selected);
        return;
    }

    int starting_position = 0;

    if (entries > LIST_ENTRIES && selected >= (LIST_ENTRIES / 2)) {
        starting_position = selected - (LIST_ENTRIES / 2);
        if (starting_position >= entries - LIST_ENTRIES) {
            starting_position = entries - LIST_ENTRIES;
        }
    }

    ui_components_list_scrollbar_draw(selected, entries, LIST_ENTRIES);

    if (entries == 0) {
        ui_components_main_text_draw(
            STL_DEFAULT,
            ALIGN_LEFT, VALIGN_TOP,
            "\n"
            "^%02X** empty directory **",
            STL_GRAY
        );
    } else {
        rdpq_paragraph_t *file_list_layout;
        rdpq_paragraph_t *layout;
        int visible_entries = entries - starting_position;
        if (visible_entries > LIST_ENTRIES) {
            visible_entries = LIST_ENTRIES;
        }

        size_t name_lengths[LIST_ENTRIES];
        size_t total_length = 1;

        for (int i = 0; i < visible_entries; i++) {
            int entry_index = starting_position + i;
            size_t length = strlen(list[entry_index].name);
            name_lengths[i] = length;
            total_length += length;
        }

        file_list_layout = file_list_layout_get(total_length);
        if (!file_list_layout) {
            ui_components_main_text_draw(
                STL_DEFAULT,
                ALIGN_LEFT, VALIGN_TOP,
                "\n"
                "^%02X** out of memory **",
                STL_GRAY
            );
            return;
        }

        rdpq_paragraph_builder_begin(
            &(rdpq_textparms_t) {
                .width = FILE_LIST_MAX_WIDTH - (TEXT_MARGIN_HORIZONTAL * 2),
                .height = LAYOUT_ACTIONS_SEPARATOR_Y - VISIBLE_AREA_Y0  - (TEXT_MARGIN_VERTICAL * 2),
                .wrap = WRAP_ELLIPSES,
                .line_spacing = TEXT_LINE_SPACING_ADJUST,
            },
            FNT_DEFAULT,
            file_list_layout
        );

        for (int i = 0; i < visible_entries; i++) {
            int entry_index = starting_position + i;

            entry_t *entry = &list[entry_index];

            menu_font_style_t style;

            switch (entry->type) {
                case ENTRY_TYPE_DIR: style = STL_YELLOW; break;
                case ENTRY_TYPE_ROM: style = STL_DEFAULT; break;
                case ENTRY_TYPE_DISK: style = STL_DEFAULT; break;
                case ENTRY_TYPE_EMULATOR: style = STL_DEFAULT; break;
                case ENTRY_TYPE_SAVE: style = STL_GREEN; break;
                case ENTRY_TYPE_IMAGE: style = STL_BLUE; break;
                case ENTRY_TYPE_MUSIC: style = STL_BLUE; break;
                case ENTRY_TYPE_TEXT: style = STL_ORANGE; break;
                case ENTRY_TYPE_ARCHIVE: style = STL_ORANGE; break;
                case ENTRY_TYPE_ARCHIVED: style = STL_DEFAULT; break;
                case ENTRY_TYPE_ROM_PATCH: style = STL_GREEN; break;
                case ENTRY_TYPE_ROM_CHEAT: style = STL_GREEN; break;
                case ENTRY_TYPE_ROM_META: style = STL_GREEN; break;
                case ENTRY_TYPE_OTHER: style = STL_GRAY; break;
                default: style = STL_GRAY; break;
            }

            rdpq_paragraph_builder_style(style);

            rdpq_paragraph_builder_span(entry->name, name_lengths[i]);

            if ((i + 1) >= visible_entries) {
                break;
            }

            rdpq_paragraph_builder_newline();
        }

        layout = rdpq_paragraph_builder_end();

        int highlight_height = (layout->bbox.y1 - layout->bbox.y0) / layout->nlines;
        int highlight_y = VISIBLE_AREA_Y0 + TAB_HEIGHT + TEXT_MARGIN_VERTICAL + TEXT_OFFSET_VERTICAL + ((selected - starting_position) * highlight_height);

        ui_components_box_draw(
            FILE_LIST_HIGHLIGHT_X,
            highlight_y,
            FILE_LIST_HIGHLIGHT_X + FILE_LIST_HIGHLIGHT_WIDTH,
            highlight_y + highlight_height,
            FILE_LIST_HIGHLIGHT_COLOR
        );

        rdpq_paragraph_render(
            layout,
            VISIBLE_AREA_X0 + TEXT_MARGIN_HORIZONTAL,
            VISIBLE_AREA_Y0 + TEXT_MARGIN_VERTICAL + TAB_HEIGHT + TEXT_OFFSET_VERTICAL
        );

        rdpq_paragraph_builder_begin(
            &(rdpq_textparms_t) {
                .width = VISIBLE_AREA_WIDTH - LIST_SCROLLBAR_WIDTH - (TEXT_MARGIN_HORIZONTAL * 2),
                .height = LAYOUT_ACTIONS_SEPARATOR_Y - VISIBLE_AREA_Y0  - (TEXT_MARGIN_VERTICAL * 2),
                .align = ALIGN_RIGHT,
                .wrap = WRAP_ELLIPSES,
                .line_spacing = TEXT_LINE_SPACING_ADJUST,
            },
            FNT_DEFAULT,
            NULL
        );

        char file_size[16];

        for (int i = 0; i < visible_entries; i++) {
            entry_t *entry = &list[starting_position + i];

            if (entry->type != ENTRY_TYPE_DIR) {
                // TODO: add option to use font icons instead of file sizes.
                rdpq_paragraph_builder_span(file_size, format_file_size(file_size, entry->size));
            }
            else {
                rdpq_paragraph_builder_span(directory_icon, 5);
            }

            if ((i + 1) >= visible_entries) {
                break;
            }

            rdpq_paragraph_builder_newline();
        }

        layout = rdpq_paragraph_builder_end();

        rdpq_paragraph_render(
            layout,
            VISIBLE_AREA_X0 + TEXT_MARGIN_HORIZONTAL,
            VISIBLE_AREA_Y0 + TEXT_MARGIN_VERTICAL + TAB_HEIGHT + TEXT_OFFSET_VERTICAL
        );

        rdpq_paragraph_free(layout);
    }
}
