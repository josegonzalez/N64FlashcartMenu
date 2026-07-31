/**
 * @file theme.h
 * @brief Menu theme state
 * @ingroup ui_components
 */

#ifndef COMPONENTS_THEME_H__
#define COMPONENTS_THEME_H__

#include <libdragon.h>

#include "../settings.h"

/** @brief Menu theme enumeration */
typedef enum {
    MENU_THEME_CLASSIC, /**< Original menu look */
    MENU_THEME_NEXTUI,  /**< NextUI inspired look */
} menu_theme_t;

/** @brief The seven configurable NextUI theme color slots.
 *
 * Matches NextUI's color1..color7 semantics; used 0-based everywhere, the
 * `+1` appears only in config/palette key names. */
typedef enum {
    THEME_COLOR_MAIN,               /**< color1: selection pill, button circles, bar fills */
    THEME_COLOR_ACCENT,             /**< color2: chrome pills, folder tint */
    THEME_COLOR_ACCENT2,            /**< color3: button glyph letters */
    THEME_COLOR_LIST_TEXT,          /**< color4: list text */
    THEME_COLOR_LIST_TEXT_SELECTED, /**< color5: text on the selection pill */
    THEME_COLOR_HINT,               /**< color6: hint and title text */
    THEME_COLOR_BACKGROUND,         /**< color7: empty background */
    THEME_COLOR_COUNT,
} theme_color_slot_t;

/**
 * @brief Initialize the theme state from settings.
 *
 * Parses the theme name and accent color strings. Safe to call again after
 * the settings change to re-apply the theme.
 *
 * @param settings Pointer to the loaded settings.
 */
void theme_init (settings_t *settings);

/** @brief Get the active theme. */
menu_theme_t theme_get (void);

/** @brief Check if the NextUI theme is active. */
bool theme_is_nextui (void);

/** @brief Get the accent color used by NextUI chrome pills. */
color_t theme_accent_color (void);

/** @brief Whether screen titles draw on a pill (palette-driven, for
 *         accents that blend into the background). */
bool theme_title_pill (void);

/** @brief Get one of the seven configurable NextUI theme colors. */
color_t theme_color (theme_color_slot_t slot);

/** @brief Get the stock NextUI default for a color slot (RRGGBB string). */
const char *theme_color_default (theme_color_slot_t slot);

/**
 * @brief Parse a hex color string.
 *
 * Accepts an optional `#` or `0x` prefix and 6 or 8 hex digits; an alpha
 * byte is ignored and the result is always opaque.
 *
 * @param hex The string to parse.
 * @param out Parsed color on success.
 * @return true when the string parsed.
 */
bool theme_parse_hex_color (const char *hex, color_t *out);

/**
 * @brief Skip a leading `N) ` ordering prefix, mirroring NextUI's
 *        trimSortingMeta.
 *
 * @param name The raw name.
 * @return Pointer into name past the prefix (or name itself when absent).
 */
const char *theme_trim_sorting_meta (const char *name);

/**
 * @brief Compute the cleaned-up display name used by the NextUI theme.
 *
 * Mirrors NextUI's getDisplayName: hides a leading `N) ` ordering prefix,
 * strips one to four character file extensions, removes trailing
 * parenthesized or bracketed tag groups, and trims trailing whitespace.
 *
 * @param in_name The raw name.
 * @param out_name Output buffer for the cleaned name.
 * @param out_size Size of the output buffer.
 */
void theme_display_name (const char *in_name, char *out_name, size_t out_size);

#endif /* COMPONENTS_THEME_H__ */
