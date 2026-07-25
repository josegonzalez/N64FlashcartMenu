/**
 * @file collections.c
 * @brief User-curated game collections (NextUI theme).
 * @ingroup menu
 */

#include <libdragon.h>
#include <stdlib.h>
#include <string.h>

#include "collections.h"
#include "ini_parser.h"
#include "path.h"
#include "ui_components/theme.h"
#include "utils/fs.h"

static const char *collection_extensions[] = { "ini", NULL };

static path_t *collections_dir_path (const char *storage_prefix) {
    return path_init(storage_prefix, COLLECTIONS_DIRECTORY);
}

static path_t *collections_file_path (const char *storage_prefix, const char *filename) {
    path_t *path = collections_dir_path(storage_prefix);
    path_push(path, (char *) (filename));
    return path;
}

bool collections_directory_exists (const char *storage_prefix) {
    path_t *path = collections_dir_path(storage_prefix);
    bool exists = directory_exists(path_get(path));
    path_free(path);
    return exists;
}

static int compare_collection_entry (const void *pa, const void *pb) {
    const collection_entry_t *a = pa;
    const collection_entry_t *b = pb;
    return strcasecmp(a->filename, b->filename);
}

int collections_scan (const char *storage_prefix, collection_entry_t *list, int max) {
    int count = 0;

    path_t *path = collections_dir_path(storage_prefix);
    dir_t info;

    int result = dir_findfirst(path_get(path), &info);
    while (result == 0 && count < max) {
        // Skip dot-files: macOS leaves AppleDouble "._<name>.ini" sidecars
        // next to collection files on FAT storage, and they match by
        // extension alone.
        if (info.d_type != DT_DIR && info.d_name[0] != '.' &&
            file_has_extensions(info.d_name, collection_extensions)) {
            char *filename = strdup(info.d_name);
            if (!filename) {
                break;
            }
            list[count].filename = filename;
            list[count].display_name = NULL;
            count++;
        }
        result = dir_findnext(path_get(path), &info);
    }
    path_free(path);

    qsort(list, count, sizeof(collection_entry_t), compare_collection_entry);

    char buffer[256];
    for (int i = 0; i < count; i++) {
        theme_display_name(list[i].filename, buffer, sizeof(buffer));
        list[i].display_name = strdup(buffer);
    }

    // Collections whose cleaned names collide fall back to their full
    // filenames (with the ordering prefix hidden), like browser entries.
    for (int i = 0; i < count; i++) {
        bool collides = false;
        for (int j = 0; j < count; j++) {
            if (i != j && list[i].display_name && list[j].display_name &&
                strcmp(list[i].display_name, list[j].display_name) == 0) {
                collides = true;
                break;
            }
        }
        if (collides) {
            free(list[i].display_name);
            list[i].display_name = strdup(theme_trim_sorting_meta(list[i].filename));
        }
    }

    return count;
}

void collections_scan_free (collection_entry_t *list, int count) {
    for (int i = 0; i < count; i++) {
        free(list[i].filename);
        free(list[i].display_name);
        list[i].filename = NULL;
        list[i].display_name = NULL;
    }
}

void collections_items_free (bookkeeping_item_t *items) {
    for (int i = 0; i < COLLECTION_ITEMS_COUNT; i++) {
        if (items[i].primary_path) {
            path_free(items[i].primary_path);
            items[i].primary_path = NULL;
        }
        if (items[i].secondary_path) {
            path_free(items[i].secondary_path);
            items[i].secondary_path = NULL;
        }
        items[i].bookkeeping_type = BOOKKEEPING_TYPE_EMPTY;
    }
}

void collections_load_items (const char *storage_prefix, const char *filename, bookkeeping_item_t *items) {
    collections_items_free(items);

    path_t *path = collections_file_path(storage_prefix, filename);
    ini_t *ini = ini_try_load(path_get(path));
    path_free(path);

    char buf[64];
    for (int i = 0; i < COLLECTION_ITEMS_COUNT; i++) {
        snprintf(buf, sizeof(buf), "%d_primary_path", i);
        items[i].primary_path = path_create(ini ? ini_get_string(ini, "collection", buf, "") : "");

        snprintf(buf, sizeof(buf), "%d_secondary_path", i);
        items[i].secondary_path = path_create(ini ? ini_get_string(ini, "collection", buf, "") : "");

        snprintf(buf, sizeof(buf), "%d_type", i);
        items[i].bookkeeping_type = ini ? ini_get_int(ini, "collection", buf, BOOKKEEPING_TYPE_EMPTY) : BOOKKEEPING_TYPE_EMPTY;
    }

    if (ini) {
        ini_free(ini);
    }
}

static bool collections_save_items (const char *storage_prefix, const char *filename, bookkeeping_item_t *items) {
    ini_t *ini = ini_create();
    if (!ini) {
        return false;
    }

    char buf[64];
    for (int i = 0; i < COLLECTION_ITEMS_COUNT; i++) {
        snprintf(buf, sizeof(buf), "%d_primary_path", i);
        path_t *path = items[i].primary_path;
        ini_set_string(ini, "collection", buf, path != NULL ? path_get(path) : "");

        snprintf(buf, sizeof(buf), "%d_secondary_path", i);
        path = items[i].secondary_path;
        ini_set_string(ini, "collection", buf, path != NULL ? path_get(path) : "");

        snprintf(buf, sizeof(buf), "%d_type", i);
        ini_set_int(ini, "collection", buf, items[i].bookkeeping_type);
    }

    path_t *path = collections_file_path(storage_prefix, filename);
    bool saved = ini_save(ini, path_get(path));
    path_free(path);
    ini_free(ini);

    return saved;
}

collections_add_result_t collections_item_add (const char *storage_prefix, const char *filename, path_t *primary_path, path_t *secondary_path, bookkeeping_item_types_t type) {
    bookkeeping_item_t items[COLLECTION_ITEMS_COUNT];
    memset(items, 0, sizeof(items));
    collections_load_items(storage_prefix, filename, items);

    collections_add_result_t result = COLLECTIONS_ADD_FULL;
    int slot = -1;

    for (int i = 0; i < COLLECTION_ITEMS_COUNT; i++) {
        if (items[i].bookkeeping_type == type && path_are_match(items[i].primary_path, primary_path)) {
            result = COLLECTIONS_ADD_EXISTS;
            break;
        }
        if (slot == -1 && items[i].bookkeeping_type == BOOKKEEPING_TYPE_EMPTY) {
            slot = i;
        }
    }

    if (result != COLLECTIONS_ADD_EXISTS && slot != -1) {
        path_free(items[slot].primary_path);
        path_free(items[slot].secondary_path);
        items[slot].primary_path = path_clone(primary_path);
        items[slot].secondary_path = secondary_path ? path_clone(secondary_path) : path_create("");
        items[slot].bookkeeping_type = type;

        result = collections_save_items(storage_prefix, filename, items) ? COLLECTIONS_ADD_OK : COLLECTIONS_ADD_ERROR;
    }

    collections_items_free(items);
    return result;
}

void collections_item_remove (const char *storage_prefix, const char *filename, bookkeeping_item_t *items, int selection) {
    if (selection < 0 || selection >= COLLECTION_ITEMS_COUNT ||
        items[selection].bookkeeping_type == BOOKKEEPING_TYPE_EMPTY) {
        return;
    }

    path_free(items[selection].primary_path);
    path_free(items[selection].secondary_path);

    for (int i = selection; i < COLLECTION_ITEMS_COUNT - 1; i++) {
        items[i] = items[i + 1];
    }

    items[COLLECTION_ITEMS_COUNT - 1].primary_path = path_create("");
    items[COLLECTION_ITEMS_COUNT - 1].secondary_path = path_create("");
    items[COLLECTION_ITEMS_COUNT - 1].bookkeeping_type = BOOKKEEPING_TYPE_EMPTY;

    collections_save_items(storage_prefix, filename, items);
}
