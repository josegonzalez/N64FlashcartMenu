/**
 * @file ui_components.h
 * @brief Menu Graphical User Interface Components
 * @ingroup menu
 */

#ifndef UI_COMPONENTS_H__
#define UI_COMPONENTS_H__

#include <libdragon.h>
#include "menu_state.h"
#include "fonts.h"


/** 
 * @brief File image Enumeration.
 * 
 * Enumeration for different types of file images used in the user interface.
 */
typedef enum {
    IMAGE_BOXART_FRONT,    /**< Boxart image from the front */
    IMAGE_BOXART_BACK,     /**< Boxart image from the back */
    IMAGE_BOXART_TOP,      /**< Boxart image from the top */
    IMAGE_BOXART_BOTTOM,   /**< Boxart image from the bottom */
    IMAGE_BOXART_LEFT,     /**< Boxart image from the left side */
    IMAGE_BOXART_RIGHT,    /**< Boxart image from the right side */
    IMAGE_GAMEPAK_FRONT,   /**< GamePak image from the front */
    IMAGE_GAMEPAK_BACK,    /**< GamePak image from the back */
    IMAGE_THUMBNAIL,       /**< File image thumbnail */
    IMAGE_TYPE_END         /**< List end marker */
} file_image_type_t;


typedef struct fat_file_attributes {
    bool is_read_only;    /**< Read-only attribute */
    bool is_hidden;       /**< Hidden attribute */
    bool is_system;       /**< System attribute */
    bool is_archive;      /**< Archive attribute */
} fat_file_attributes_t;


typedef struct zip_file_attributes {
    
    bool writeable;                             /**< File is writeable */
    bool encrypted;                             /**< File is encrypted */
    uint64_t compressed_size;                   /**< File size in bytes while compressed */
    uint32_t crc32;                             /**< Checksum for compressed files */
} zip_file_attributes_t;


typedef struct pak_file_attributes {
    bool is_controller_pak_dump;                /**< file is a controller pak dump */
    bool is_controller_pak_dump_note;           /**< file is a controller pak dump note */
} pak_file_attributes_t;


/** 
 * @brief File information Structure.
 * 
 * Structure with file information displayed used in the user interface.
 */
typedef struct {
    bool directory;                             /**< Directory rather than a file */
    time_t mtime;                               /**< Last modification time */
    uint64_t size;                              /**< File size in bytes */
    fat_file_attributes_t fat_file_attributes;  /**< FAT file attributes */
    zip_file_attributes_t zip_file_attributes;  /**< ZIP file attributes */
    pak_file_attributes_t pak_file_attributes;  /**< Additional attributes for pak files */
} file_info_t;

/**
 * @brief Draw a box component.
 * 
 * @param x0 Starting x-coordinate.
 * @param y0 Starting y-coordinate.
 * @param x1 Ending x-coordinate.
 * @param y1 Ending y-coordinate.
 * @param color Color of the box.
 */
void ui_components_box_draw(int x0, int y0, int x1, int y1, color_t color);

/**
 * @brief Draw a border component.
 * 
 * @param x0 Starting x-coordinate.
 * @param y0 Starting y-coordinate.
 * @param x1 Ending x-coordinate.
 * @param y1 Ending y-coordinate.
 */
void ui_components_border_draw(int x0, int y0, int x1, int y1);

/**
 * @brief Draw the layout component with tabs.
 */
void ui_components_layout_draw_tabbed(void);

/**
 * @brief Draw the layout component.
 */
void ui_components_layout_draw(void);

/**
 * @brief Draw a progress bar component.
 * 
 * @param x0 Starting x-coordinate.
 * @param y0 Starting y-coordinate.
 * @param x1 Ending x-coordinate.
 * @param y1 Ending y-coordinate.
 * @param progress Progress value (0.0 to 1.0).
 */
void ui_components_progressbar_draw(int x0, int y0, int x1, int y1, float progress);

/**
 * @brief Draw a seek bar component.
 * 
 * @param progress Progress value (0.0 to 1.0).
 */
void ui_components_seekbar_draw(float progress);

/**
 * @brief Draw a loader component.
 * 
 * @param position Position value (0.0 to 1.0).
 * @param msg Message to display, truncated to 30 characters.
 */
void ui_components_loader_draw(float progress, const char *msg);

/**
 * @brief Draw a scrollbar component.
 * 
 * @param x Starting x-coordinate.
 * @param y Starting y-coordinate.
 * @param width Width of the scrollbar.
 * @param height Height of the scrollbar.
 * @param position Current position.
 * @param items Total number of items.
 * @param visible_items Number of visible items.
 */
void ui_components_scrollbar_draw(int x, int y, int width, int height, int position, int items, int visible_items);

/**
 * @brief Draw a list scrollbar component.
 * 
 * @param position Current position.
 * @param items Total number of items.
 * @param visible_items Number of visible items.
 */
void ui_components_list_scrollbar_draw(int position, int items, int visible_items);

/**
 * @brief Draw a dialog component.
 * 
 * @param width Width of the dialog.
 * @param height Height of the dialog.
 */
void ui_components_dialog_draw(int width, int height);

/**
 * @brief Draw a message box component.
 * 
 * @param fmt Format string for the message.
 * @param ... Additional arguments for the format string.
 */
void ui_components_messagebox_draw(char *fmt, ...);

/**
 * @brief Draw the main text component.
 * 
 * @param style The font style.
 * @param align Horizontal alignment.
 * @param valign Vertical alignment.
 * @param fmt Format string for the text.
 * @param ... Additional arguments for the format string.
 */
void ui_components_main_text_draw(menu_font_type_t style, rdpq_align_t align, rdpq_valign_t valign, char *fmt, ...);

/**
 * @brief Draw the actions bar text component.
 * 
 * @param style The font style.
 * @param align Horizontal alignment.
 * @param valign Vertical alignment.
 * @param fmt Format string for the text.
 * @param ... Additional arguments for the format string.
 */
void ui_components_actions_bar_text_draw(menu_font_type_t style, rdpq_align_t align, rdpq_valign_t valign, char *fmt, ...);

/**
 * @brief Initialize the background component.
 * 
 * @param cache_location Location of the cache.
 */
void ui_components_background_init(char *cache_location);

/**
 * @brief Free the background component resources.
 */
void ui_components_background_free(void);

/**
 * @brief Free and delete the cached background image.
 */
void ui_components_background_clear(void);

/**
 * @brief Replace the background image.
 * 
 * @param image New background image.
 */
void ui_components_background_replace_image(surface_t *image);

/**
 * @brief Draw the background component.
 */
void ui_components_background_draw(void);

/**
 * @brief Return the current background image surface, or NULL if none is set.
 */
surface_t *ui_components_background_get_image(void);

/**
 * @brief Restore the background image from cache after temporarily freeing it.
 *
 * Cache data is loaded incrementally while drawing the background.
 */
void ui_components_background_reload(void);

/**
 * @brief Free only the in-memory image and display list, keeping the cache intact.
 */
void ui_components_background_image_free_only(void);

/**
 * @brief Return the reserved background decode surface, or NULL if unavailable.
 */
surface_t *ui_components_background_get_decode_buffer(void);

/**
 * @brief Set or clear a background override image (e.g. a per-folder bg.png).
 *
 * Takes ownership of the image surface. Pass NULL to clear the override and
 * fall back to the regular background.
 *
 * @param image Pointer to the override image surface, or NULL.
 */
void ui_components_background_set_override(surface_t *image);

/**
 * @brief Free the global background image and hand its decode buffer to an override.
 *
 * For low-memory consoles: decode a per-folder background into the returned
 * buffer and pass the result to ui_components_background_set_override(). The
 * global background is restored from its cache when the override is cleared.
 *
 * @return The reserved decode buffer, or NULL if unavailable.
 */
surface_t *ui_components_background_claim_decode_buffer(void);

/**
 * @brief Whether a buffered override was evicted by another decode-buffer user.
 *
 * Clears the flag; the browser re-decodes its folder background when true.
 */
bool ui_components_background_override_evicted(void);

/**
 * @brief Draw the file list component.
 *
 * @param list List of entries.
 * @param entries Number of entries.
 * @param selected Index of the selected entry.
 * @param visible_items Maximum number of entries to display.
 * @param show_size Whether to draw the size column.
 * @param column_header Optional column labels drawn above the scrolling entries.
 * @param empty_message Optional message to draw when the list is empty.
 */
void ui_components_file_list_draw(
    entry_t *list,
    int entries,
    int selected,
    int visible_items,
    bool show_size,
    const char *column_header,
    const char *empty_message
);

/**
 * @brief Free file list component cached resources.
 */
void ui_components_file_list_free(void);

/**
 * @brief Set the right margins used by the NextUI file list rows.
 *
 * @param right_margin Space to reserve on the right of every row (e.g. box art).
 * @param top_row_right_margin Space to reserve on the right of the first row (e.g. status pill).
 */
void ui_components_file_list_set_nextui_margins(float right_margin, float top_row_right_margin);

/**
 * @brief Context menu structure.
 */
typedef struct component_context_menu {
    int row_count; /**< Number of rows in the context menu */
    int row_selected; /**< Index of the selected row */
    bool hide_pending; /**< Flag to indicate if hiding is pending */
    struct component_context_menu *parent; /**< Pointer to the parent context menu */
    struct component_context_menu *submenu; /**< Pointer to the submenu */
    int (*get_default_selection)(menu_t *menu); /**< Optional function to get the default selected row */
    struct {
        const char *text; /**< Text of the menu item */
        void (*action)(menu_t *menu, void *arg); /**< Action function for the menu item */
        void *arg; /**< Argument for the action function */
        struct component_context_menu *submenu; /**< Pointer to the submenu */
    } list[]; /**< List of menu items */
} component_context_menu_t;

#define COMPONENT_CONTEXT_MENU_LIST_END { .text = NULL } /**< End marker for the context menu list */

/**
 * @brief Initialize the context menu component.
 * 
 * @param cm Pointer to the context menu structure.
 */
void ui_components_context_menu_init(component_context_menu_t *cm);

/**
 * @brief Show the context menu component.
 * 
 * @param cm Pointer to the context menu structure.
 */
void ui_components_context_menu_show(component_context_menu_t *cm);

/**
 * @brief Process the context menu component.
 * 
 * @param menu Pointer to the menu structure.
 * @param cm Pointer to the context menu structure.
 * @return True if the context menu was processed, false otherwise.
 */
bool ui_components_context_menu_process(menu_t *menu, component_context_menu_t *cm);

/**
 * @brief Draw the context menu component.
 * 
 * @param cm Pointer to the context menu structure.
 */
void ui_components_context_menu_draw(component_context_menu_t *cm);

/**
 * @brief Box Art Structure.
 */
typedef struct {
    bool loading; /**< Flag to indicate if the box art is loading */
    surface_t *image; /**< Pointer to the box art image */
    sprite_t *sprite; /**< When set, the image surface's pixels belong to this sprite */
    char *source_path; /**< Source PNG path kept while loading, for the cache write-back */
} component_boxart_t;

/**
 * @brief Load a previously cached decode of a PNG image.
 *
 * Reads `<source_path>.cache` when it exists and still matches the source
 * file's size.
 *
 * @param source_path Path to the source PNG file.
 * @param max_width Maximum accepted image width.
 * @param max_height Maximum accepted image height.
 * @return Decoded image surface, or NULL when no valid cache exists.
 */
surface_t *ui_components_image_cache_load (const char *source_path, int max_width, int max_height);

/**
 * @brief Cache a decoded PNG image next to its source file (best effort).
 *
 * @param source_path Path to the source PNG file.
 * @param image Decoded image surface.
 */
void ui_components_image_cache_store (const char *source_path, surface_t *image);

/**
 * @brief Initialize the box art component.
 * 
 * @param storage_prefix Prefix for the storage location.
 * @param game_code Game code for the box art.
 * @param rom_title Title of the ROM (may be NULL). If used, it is sanitized for filesystem safety.
 * @param current_image_view Current image view type.
 * @return Pointer to the initialized box art component.
 */
component_boxart_t *ui_components_boxart_init(const char *storage_prefix, const char *game_code, const char *rom_title, file_image_type_t current_image_view);

/** Initialize boxart from an image buffer owned by the decoder. */
component_boxart_t *ui_components_boxart_init_mem(const char *filename, void *data, size_t size,
                                                  int max_width, int max_height);
component_boxart_t *ui_components_boxart_init_mem_into(const char *filename, void *data, size_t size,
                                                       int max_width, int max_height,
                                                       surface_t *output_buffer);

/**
 * @brief Initialize the box art component from an explicit PNG path.
 *
 * @param png_path Path to the PNG file.
 * @param max_width Maximum decoded image width.
 * @param max_height Maximum decoded image height.
 * @return Pointer to the initialized box art component, or NULL on failure.
 */
component_boxart_t *ui_components_boxart_init_from_path(char *png_path, int max_width, int max_height);

/**
 * @brief Free the box art component resources.
 *
 * @param b Pointer to the box art component.
 */
void ui_components_boxart_free(component_boxart_t *b);

/**
 * @brief Draw the box art component.
 * 
 * @param b Pointer to the box art component.
 */
void ui_components_boxart_draw(component_boxart_t *b);

/**
 * @brief Draw the tabs component.
 * 
 * @param text Array of tab labels.
 * @param count Number of tabs.
 * @param selected Index of the selected tab.
 * @param width Width of the tabs.
 */
void ui_components_tabs_draw(const char **text, int count, int selected, float width);

/**
 * @brief Draw the common part of the tabs component.
 * 
 * @param selected Index of the selected tab.
 */
void ui_components_tabs_common_draw(int selected);

/**
 * @brief Draw a value editor component.
 * 
 * @param header_text Array of header text for the values.
 * @param value_text Array of value text to be displayed.
 * @param count Number of values.
 * @param selected Index of the selected value.
 * @param width_adjustment Negative width adjustment of each value box.
 */
void ui_component_value_editor(const char **header_text, const char **value_text, int count, int selected, float width_adjustment);

/**
 * @brief Draw the file info component.
 *
 * @param filename Name of the file for which to show the information.
 * @param info Metadata information of the file to be displayed.
 */
void ui_components_file_info_draw (char* filename, file_info_t *info);

/**
 * @brief Update the browser art state for the highlighted entry (NextUI theme).
 *
 * Call once per frame. Debounces selection changes, then loads art
 * sidecar-first (`<dir>/.media/<name>.png`). ROMs and disks fall back to the
 * metadata scheme keyed by the ROM header game code; directories are
 * sidecar-only.
 *
 * @param storage_prefix Storage prefix used for the metadata fallback.
 * @param dir Current directory path.
 * @param name Highlighted entry file name.
 * @param type Type of the highlighted entry.
 */
void ui_components_browser_art_update (const char *storage_prefix, const char *dir, const char *name, entry_type_t type);

/**
 * @brief Track the browsed directory's per-folder background override.
 *
 * Call once per frame with the browsed directory; loads `<dir>/.media/bg.png`
 * as the background while inside that directory. Kept separate from the art
 * update so list views showing art for entries in other directories never
 * switch the background.
 *
 * @param dir Current directory path.
 */
void ui_components_browser_folder_bg_update (const char *dir);

/**
 * @brief Get the on-screen width of the currently loaded browser art.
 *
 * @return Width in pixels, or 0 when no art is shown.
 */
float ui_components_browser_art_width (void);

/**
 * @brief Draw the browser art right-aligned and vertically centered.
 */
void ui_components_browser_art_draw (void);

/**
 * @brief Reset the browser art state, aborting any in-flight decode.
 */
void ui_components_browser_art_reset (void);

/** @brief A button glyph plus label pair shown inside a NextUI hint pill. */
typedef struct {
    const char *button; /**< Button name; single characters render as a circle glyph, longer names as a white mini pill */
    const char *label;  /**< Action label drawn next to the glyph (may be NULL) */
} ui_components_nextui_hint_t;

/**
 * @brief Free the sprites used by the NextUI theme primitives.
 */
void ui_components_nextui_free (void);

/**
 * @brief Draw a NextUI stadium pill (fully rounded ends).
 *
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param w Pill width (clamped to at least two end caps).
 * @param h Pill height.
 * @param color Fill color.
 */
void ui_components_nextui_pill_draw (float x, float y, float w, float h, color_t color);

/**
 * @brief Draw a sprite tinted with a solid color (alpha from the sprite).
 *
 * @param sprite The sprite to draw.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param scale Uniform scale factor.
 * @param color Tint color.
 */
void ui_components_nextui_tinted_sprite_draw (sprite_t *sprite, float x, float y, float scale, color_t color);

/**
 * @brief Measure the width of a single line of text in the given font.
 *
 * @param font The font to measure with.
 * @param text The text to measure.
 * @return Width in pixels.
 */
float ui_components_nextui_text_width (menu_font_type_t font, const char *text);

/**
 * @brief Draw a single line of text vertically centered in a box.
 *
 * @param font The font to draw with.
 * @param style The font style.
 * @param x Left coordinate of the text box.
 * @param y Top coordinate of the text box.
 * @param w Width of the text box (text is ellipsized to fit).
 * @param h Height of the text box.
 * @param align Horizontal alignment within the box.
 * @param text The text to draw.
 */
void ui_components_nextui_pill_text_draw (menu_font_type_t font, menu_font_style_t style, float x, float y, float w, float h, rdpq_align_t align, const char *text);

/**
 * @brief Draw a single line of text that marquee-scrolls when it overflows.
 *
 * Text fitting within the box draws normally; longer text scrolls
 * horizontally NextUI-style (hold, scroll to the end, hold, restart). Only
 * one marquee is tracked at a time, which matches one selected row per view.
 *
 * @param font The font to draw with.
 * @param style The font style.
 * @param x Left coordinate of the text box.
 * @param y Top coordinate of the text box.
 * @param w Width of the visible text box.
 * @param h Height of the text box.
 * @param text The text to draw.
 */
void ui_components_nextui_marquee_text_draw (menu_font_type_t font, menu_font_style_t style, float x, float y, float w, float h, const char *text);

/**
 * @brief Draw a button glyph (white circle with letter, or white mini pill for longer names).
 *
 * @param x Left coordinate.
 * @param y Top coordinate of the enclosing hint pill row.
 * @param button Button name (e.g. "A", "B", "START").
 */
void ui_components_nextui_button_glyph_draw (float x, float y, const char *button);

/**
 * @brief Draw a group of button hints inside an accent pill at the bottom of the screen.
 *
 * @param align_right Whether to align the pill to the right screen edge.
 * @param hints Array of button/label pairs.
 * @param count Number of hints.
 * @return Width of the drawn pill.
 */
float ui_components_nextui_hint_group_draw (bool align_right, const ui_components_nextui_hint_t *hints, int count);

/**
 * @brief Draw a group of button hints inside an accent pill at the top of the screen.
 *
 * @param align_right Whether to align the pill to the right screen edge.
 * @param hints Array of button/label pairs.
 * @param count Number of hints.
 * @return Width of the drawn pill.
 */
float ui_components_nextui_hint_group_draw_top (bool align_right, const ui_components_nextui_hint_t *hints, int count);

/**
 * @brief Draw a rounded rectangular panel (NextUI dialogs).
 *
 * @param x0 Left coordinate.
 * @param y0 Top coordinate.
 * @param x1 Right coordinate.
 * @param y1 Bottom coordinate.
 * @param color Fill color.
 */
void ui_components_nextui_panel_draw (float x0, float y0, float x1, float y1, color_t color);

/**
 * @brief Draw left-aligned body text below a title pill (NextUI info screens).
 *
 * @param font The font to draw with.
 * @param fmt Format string for the text.
 * @param ... Additional arguments for the format string.
 */
void ui_components_nextui_body_text_draw (menu_font_type_t font, char *fmt, ...);

/**
 * @brief Draw left-aligned body text starting at a given y (e.g. below a tab strip).
 *
 * @param y Top of the text box.
 * @param font The font to draw with.
 * @param fmt Format string for the text.
 * @param ... Additional arguments for the format string.
 */
void ui_components_nextui_body_text_draw_at (float y, menu_font_type_t font, char *fmt, ...);

/**
 * @brief Draw a non-interactive label/value row (NextUI info screens).
 *
 * @param y Top coordinate of the row.
 * @param label Label drawn on the left.
 * @param value Value drawn right-aligned.
 * @param right_edge X coordinate the value ends at.
 */
void ui_components_nextui_row_draw (float y, const char *label, const char *value, float right_edge);

/**
 * @brief Draw the screen title: accent-colored 32px text at the top left.
 *
 * @param max_width Text box width cap (ellipsized beyond it); 0 uses the full visible width.
 * @param text The text to draw.
 * @return Width of the drawn text (capped at max_width).
 */
float ui_components_nextui_title_draw (float max_width, const char *text);

/**
 * @brief Draw a NextUI tab strip: the current tab in an accent pill, the
 *        others as gray text, with a "Left / Right" cue at the right edge.
 *
 * @param labels Tab labels.
 * @param count Number of tabs.
 * @param selected Index of the current tab.
 * @param y Top of the strip.
 * @return Bottom of the strip.
 */
float ui_components_nextui_tabs_draw (const char **labels, int count, int selected, float y);

/**
 * @brief Draw a selectable full-width list row: label on the left, value on the right.
 *
 * The selected row gets the accent pill with the label in a main-color pill,
 * matching the NextUI settings list.
 *
 * @param y Top of the row.
 * @param h Row height.
 * @param label Text drawn on the left.
 * @param value Text drawn right-aligned (may be empty).
 * @param selected Whether this row is highlighted.
 */
void ui_components_nextui_list_row_draw (float y, float h, const char *label, const char *value, bool selected);

/**
 * @brief Draw a NextUI dialog for a message box text.
 *
 * Trailing answer lines in upstream's message box wording ("A: Yes  B: No",
 * "Press A to continue.", "Press START to return.") become hint pills at the
 * bottom of the panel; the rest is the centered message.
 *
 * @param text The formatted message box text.
 * @param length Its formatted length (it may contain NUL bytes).
 */
void ui_components_nextui_messagebox_draw (const char *text, size_t length);

#endif /* UI_COMPONENTS_H__ */
