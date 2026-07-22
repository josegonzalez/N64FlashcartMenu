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

#endif /* COMPONENTS_THEME_H__ */
