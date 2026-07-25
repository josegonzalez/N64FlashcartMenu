/**
 * @file collections.h
 * @brief User-curated game collections (NextUI theme).
 * @ingroup menu
 *
 * A collection is a single `.ini` file in the `Collections` folder at the
 * storage root, holding indexed bookkeeping items under a `[collection]`
 * section - the same key scheme as history.ini. The filename is the
 * collection's identity: an optional `NN) ` prefix orders it, and the
 * `.ini` extension is hidden when displayed.
 */

#ifndef COLLECTIONS_H__
#define COLLECTIONS_H__

#include "bookkeeping.h"
#include "path.h"

#define COLLECTIONS_DIRECTORY "Collections" /**< Folder at the storage root holding collection files */
#define COLLECTIONS_MAX 32 /**< Maximum number of collections listed */
#define COLLECTION_ITEMS_COUNT 64 /**< Maximum number of items per collection */

/** @brief A collection file found by a directory scan */
typedef struct {
    char *filename; /**< Raw filename, e.g. "01) Racing.ini" */
    char *display_name; /**< Cleaned name; falls back to the trimmed filename on collisions */
} collection_entry_t;

/** @brief Result of adding an item to a collection */
typedef enum {
    COLLECTIONS_ADD_OK, /**< Item appended and saved */
    COLLECTIONS_ADD_EXISTS, /**< Item already present */
    COLLECTIONS_ADD_FULL, /**< No empty slot left */
    COLLECTIONS_ADD_ERROR, /**< Save failed */
} collections_add_result_t;

/**
 * @brief Check whether the Collections folder exists on storage.
 *
 * @param storage_prefix The storage prefix (e.g. "sd:/").
 * @return true when the folder exists.
 */
bool collections_directory_exists (const char *storage_prefix);

/**
 * @brief Scan the Collections folder for collection files.
 *
 * Entries are sorted by raw filename (case-insensitive), so `NN) ` prefixes
 * order them, and get cleaned display names; when two collections clean to
 * the same name both fall back to their trimmed filename.
 *
 * @param storage_prefix The storage prefix.
 * @param list Caller-provided array of at least max entries.
 * @param max Capacity of the list.
 * @return Number of collections found.
 */
int collections_scan (const char *storage_prefix, collection_entry_t *list, int max);

/**
 * @brief Free the strings of a scanned collection list.
 *
 * @param list The scanned list.
 * @param count Number of entries previously returned by the scan.
 */
void collections_scan_free (collection_entry_t *list, int count);

/**
 * @brief Free the paths held by a loaded items array.
 *
 * @param items Array of COLLECTION_ITEMS_COUNT items.
 */
void collections_items_free (bookkeeping_item_t *items);

/**
 * @brief Load a collection file into an items array.
 *
 * Previously loaded paths in the array are freed first. A missing or
 * unreadable file loads as all-empty slots.
 *
 * @param storage_prefix The storage prefix.
 * @param filename The collection's filename inside the Collections folder.
 * @param items Array of COLLECTION_ITEMS_COUNT items to fill.
 */
void collections_load_items (const char *storage_prefix, const char *filename, bookkeeping_item_t *items);

/**
 * @brief Add an item to a collection file.
 *
 * Loads the file, dedupes against the primary path and type, appends into
 * the first empty slot and saves.
 *
 * @param storage_prefix The storage prefix.
 * @param filename The collection's filename.
 * @param primary_path Primary path of the item (cloned).
 * @param secondary_path Optional secondary path (cloned; may be NULL).
 * @param type Bookkeeping item type.
 * @return Result of the add.
 */
collections_add_result_t collections_item_add (const char *storage_prefix, const char *filename, path_t *primary_path, path_t *secondary_path, bookkeeping_item_types_t type);

/**
 * @brief Remove an item from a loaded collection and save it.
 *
 * Shifts the remaining items up (compacting the list) and writes the file.
 *
 * @param storage_prefix The storage prefix.
 * @param filename The collection's filename.
 * @param items The collection's loaded items array (updated in place).
 * @param selection Index of the item to remove.
 */
void collections_item_remove (const char *storage_prefix, const char *filename, bookkeeping_item_t *items, int selection);

#endif /* COLLECTIONS_H__ */
