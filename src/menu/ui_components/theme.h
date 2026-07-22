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
