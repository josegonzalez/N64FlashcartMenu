/**
 * @file nextui_palette.h
 * @brief NextUI color palette files.
 * @ingroup menu
 *
 * Palettes are plain-text files in NextUI's format (`key=value` lines,
 * `color1`..`color7`), scanned from the built-in set embedded at
 * `rom:/palettes` and the user set at `sd:/menu/palettes`.
 */

#ifndef NEXTUI_PALETTE_H__
#define NEXTUI_PALETTE_H__

#include <stdbool.h>

#include "settings.h"

#define NEXTUI_PALETTES_MAX 48 /**< Maximum number of palettes listed */

/** @brief A parsed palette file */
typedef struct {
    char *name;         /**< Display name (from the file, or the filename) */
    bool builtin;       /**< true when embedded in the ROM */
    char colors[7][8];  /**< The seven colors as RRGGBB strings */
    bool title_pill;    /**< Draw a pill behind screen titles (`title_pill=1`) */
} nextui_palette_t;

/**
 * @brief Scan the built-in and SD card palette folders.
 *
 * Built-ins are listed first; each group is sorted by name. Unreadable or
 * newer-versioned files are skipped.
 *
 * @param storage_prefix The storage prefix (for the SD palettes folder).
 * @param list Caller-provided array of at least max entries.
 * @param max Capacity of the list.
 * @return Number of palettes found.
 */
int nextui_palettes_scan (const char *storage_prefix, nextui_palette_t *list, int max);

/**
 * @brief Copy a palette's colors and name into the settings.
 *
 * Does not save or apply; the caller runs the live-apply sequence.
 *
 * @param settings The settings to update.
 * @param palette The palette to apply.
 */
void nextui_palette_apply (settings_t *settings, const nextui_palette_t *palette);

/**
 * @brief Free the strings of a scanned palette list.
 *
 * @param list The scanned list.
 * @param count Number of entries previously returned by the scan.
 */
void nextui_palettes_free (nextui_palette_t *list, int count);

#endif /* NEXTUI_PALETTE_H__ */
