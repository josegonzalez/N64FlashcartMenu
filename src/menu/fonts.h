/**
 * @file fonts.h
 * @brief Menu fonts
 * @ingroup menu 
 */

#ifndef FONTS_H__
#define FONTS_H__

/**
 * @brief Font type enumeration.
 * 
 * This enumeration defines the different types of fonts that can be used
 * in the menu system.
 */
typedef enum {
    FNT_DEFAULT = 1,       /**< Default font type */
    FNT_NEXTUI_LARGE = 2,  /**< NextUI theme list/title font */
    FNT_NEXTUI_MEDIUM = 3, /**< NextUI theme hint/button font */
    FNT_NEXTUI_SMALL = 4,  /**< NextUI theme value/description font */
    FNT_NEXTUI_TINY = 5,   /**< NextUI theme dense body text font */
} menu_font_type_t;

/**
 * @brief Font style enumeration.
 * 
 * This enumeration defines the different styles of fonts that can be used
 * in the menu system.
 */
typedef enum {
    STL_DEFAULT = 0, /**< Default font style */
    STL_GREEN,       /**< Green font style */
    STL_BLUE,        /**< Blue font style */
    STL_YELLOW,      /**< Yellow font style */
    STL_ORANGE,      /**< Orange font style */
    STL_RED,         /**< Red font style */
    STL_GRAY,        /**< Gray font style */
    STL_BLACK,       /**< Black font style (text on light pills) */
    STL_NEXTUI_GLYPH, /**< Button glyph letters; registered on NextUI fonts only */
    STL_NEXTUI_HINT,  /**< Hint pill text; registered on NextUI fonts only */
    STL_NEXTUI_ACCENT, /**< Accent-colored screen titles; NextUI fonts only */
} menu_font_style_t;

/**
 * @brief Initialize fonts.
 *
 * This function initializes the fonts used in the menu system. It can load
 * custom fonts from the specified path.
 *
 * @param custom_font_path Path to the custom font file.
 */
void fonts_init(char *custom_font_path);

/**
 * @brief Load and register the NextUI theme fonts.
 *
 * Safe to call when already loaded (no-op). Must be called before drawing
 * with the FNT_NEXTUI_* fonts.
 */
void fonts_theme_load(void);

/**
 * @brief Unregister and free the NextUI theme fonts.
 *
 * Safe to call when not loaded (no-op).
 */
void fonts_theme_unload(void);

/**
 * @brief Re-bake the palette-driven styles onto the loaded NextUI fonts.
 *
 * Styles are baked at load time, so a live theme color change must call this
 * after theme_init to take effect. No-op when the fonts are not loaded.
 */
void fonts_theme_refresh_styles(void);

#endif /* FONTS_H__ */
