#include <ctype.h>
#include <errno.h>
#include <miniz.h>
#include <miniz_zip.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "../cart_load.h"
#include "../fonts.h"
#include "../ui_components/constants.h"
#include "../zip_entry_count.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "utils/fs.h"
#include "views.h"
#include "../sound.h"

static const char *archive_extensions[] = { "zip", NULL };
static const char *cheat_extensions[] = {"cht", "cheats", "datel", "gameshark", NULL};
static const char *disk_extensions[] = { "ndd", NULL };
static const char *emulator_extensions[] = { "nes", "sfc", "smc", "gb", "gbc", "sms", "gg", "sg", "chf", "rzx", "mx1", "mx2", "emu", NULL };
static const char *image_extensions[] = { "png", "jpg", "jpeg", NULL };
static const char *music_extensions[] = { "mp3", NULL };
static const char *n64_rom_extensions[] = { "z64", "n64", "v64", "rom", NULL };
static const char *patch_extensions[] = { "bps", "ips", "aps", "ups", "xdelta", NULL };
static const char *save_extensions[] = { "sav", "eep", "sra", "srm", "fla", NULL };
static const char *text_extensions[] = { "txt", "ini", "yml", "yaml", NULL };
static const char *rom_meta_extensions[] = { "meta", "metadata", NULL };

#define ARCHIVE_MAX_ENTRIES_JUMPER_PAK 512
// Fixed cap keeps memory use predictable on 4MB systems when scanning huge folders.
#define DIRECTORY_MAX_ENTRIES_JUMPER_PAK 1024

static bool archive_entry_limit_exceeded = false;
static bool archive_entry_precheck_failed = false;
static bool directory_entry_limit_exceeded = false;

static const char *hidden_root_paths[] = {
    "/menu.bin",
    "/menu",
    "/N64FlashcartMenu.n64",
    "/ED64",
    "/ED64P",
    "/sc64menu.n64",
    // Windows garbage
    "/System Volume Information",
    // macOS garbage
    "/.fseventsd",
    "/.Spotlight-V100",
    "/.Trashes",
    "/.VolumeIcon.icns",
    "/.metadata_never_index",
    NULL,
};

struct substr { const char *str; size_t len; };
#define substr(str) ((struct substr){ str, sizeof(str) - 1 })

static const struct substr hidden_basenames[] = {
    substr("desktop.ini"), // Windows Explorer settings
    substr("Thumbs.db"),   // Windows Explorer thumbnails
    substr(".DS_Store"),   // macOS Finder settings
};
#define HIDDEN_BASENAMES_COUNT (sizeof(hidden_basenames) / sizeof(hidden_basenames[0]))

static const struct substr hidden_prefixes[] = {
    substr("._"), // macOS "AppleDouble" metadata files
    substr("."),  // dot files/directories (e.g. .media art folders)
};
#define HIDDEN_PREFIXES_COUNT (sizeof(hidden_prefixes) / sizeof(hidden_prefixes[0]))

// static bool file_is_fat_hidden (const char *full_path) {
//     struct stat st;
    
//     if (stat(full_path, &st) == 0) {
//         return FAT_ATTR_IS_HID(&st);
//     }
    
//     return false;
// }

static bool path_is_hidden (path_t *path) {
    char *stripped_path = strip_fs_prefix(path_get(path));

    // Check for hidden files based on full path
    for (size_t i = 0; hidden_root_paths[i] != NULL; i++) {
        if (strcmp(stripped_path, hidden_root_paths[i]) == 0) {
            return true;
        }
    }

    char *basename = file_basename(stripped_path);
    size_t basename_len = strlen(basename);

    // Check for hidden files based on filename
    for (size_t i = 0; i < HIDDEN_BASENAMES_COUNT; i++) {
        if (basename_len == hidden_basenames[i].len &&
            strncmp(basename, hidden_basenames[i].str, hidden_basenames[i].len) == 0) {
            return true;
        }
    }
    
    // Check for hidden files based on filename prefix
    for (size_t i = 0; i < HIDDEN_PREFIXES_COUNT; i++) {
        if (basename_len > hidden_prefixes[i].len &&
            strncmp(basename, hidden_prefixes[i].str, hidden_prefixes[i].len) == 0) {
            return true;
        }
    }

    // if (file_is_fat_hidden(path_get(path))) {
    //     return true;
    // }

    return false;
}

static int compare_entry (const void *pa, const void *pb) {
    entry_t *a = (entry_t *) (pa);
    entry_t *b = (entry_t *) (pb);

    if (a->type != b->type) {
        if (a->type == ENTRY_TYPE_DIR) {
            return -1;
        } else if (b->type == ENTRY_TYPE_DIR) {
            return 1;
        } else if (a->type == ENTRY_TYPE_ARCHIVE) {
            return -1;
        } else if (b->type == ENTRY_TYPE_ARCHIVE) {
            return 1;
        } else if (a->type == ENTRY_TYPE_DISK) {
            return -1;
        } else if (b->type == ENTRY_TYPE_DISK) {
            return 1;
        } else if (a->type == ENTRY_TYPE_EMULATOR) {
            return -1;
        } else if (b->type == ENTRY_TYPE_EMULATOR) {
            return 1;
        } else if (a->type == ENTRY_TYPE_IMAGE) {
            return -1;
        } else if (b->type == ENTRY_TYPE_IMAGE) {
            return 1;
        } else if (a->type == ENTRY_TYPE_MUSIC) {
            return -1;
        } else if (b->type == ENTRY_TYPE_MUSIC) {
            return 1;
        } else if (a->type == ENTRY_TYPE_ROM) {
            return -1;
        } else if (b->type == ENTRY_TYPE_ROM) {
            return 1;
        } else if (a->type == ENTRY_TYPE_ROM_CHEAT) {
            return -1;
        } else if (b->type == ENTRY_TYPE_ROM_CHEAT) {
            return 1;
        } else if (a->type == ENTRY_TYPE_ROM_PATCH) {
            return -1;
        } else if (b->type == ENTRY_TYPE_ROM_PATCH) {
            return 1;
        } else if (a->type == ENTRY_TYPE_SAVE) {
            return -1;
        } else if (b->type == ENTRY_TYPE_SAVE) {
            return 1;
        } else if (a->type == ENTRY_TYPE_TEXT) {
            return -1;
        } else if (b->type == ENTRY_TYPE_TEXT) {
            return 1;
        } else if (a->type == ENTRY_TYPE_ROM_META) {
            return -1;
        } else if (b->type == ENTRY_TYPE_ROM_META) {
            return 1;
        }
    }

    return strcasecmp((const char *) (a->name), (const char *) (b->name));
}

typedef struct {
    const char *display_name;
    int index;
} display_name_ref_t;

static int compare_display_name_ref (const void *pa, const void *pb) {
    const display_name_ref_t *a = pa;
    const display_name_ref_t *b = pb;
    if (!a->display_name || !b->display_name) {
        return (a->display_name != NULL) - (b->display_name != NULL);
    }
    return strcmp(a->display_name, b->display_name);
}

/**
 * @brief Assign NextUI display names, keeping raw names on collisions.
 *
 * Mirrors NextUI's Directory_index: when two entries end up with the same
 * cleaned-up name, both show their full filename instead so they stay
 * distinguishable.
 */
static void assign_display_names (entry_t *list, int entries) {
    char buffer[256];

    for (int i = 0; i < entries; i++) {
        theme_display_name(list[i].name, buffer, sizeof(buffer));
        list[i].display_name = strdup(buffer);
    }

    if (entries < 2) {
        return;
    }

    // Sort an index of the display names so collisions can be found by
    // scanning adjacent runs instead of comparing every pair.
    display_name_ref_t *sorted = malloc(entries * sizeof(display_name_ref_t));
    bool *collides = calloc(entries, sizeof(bool));
    if (!sorted || !collides) {
        free(sorted);
        free(collides);
        return;
    }

    for (int i = 0; i < entries; i++) {
        sorted[i].display_name = list[i].display_name;
        sorted[i].index = i;
    }

    qsort(sorted, entries, sizeof(display_name_ref_t), compare_display_name_ref);

    for (int i = 1; i < entries; i++) {
        if (sorted[i - 1].display_name && sorted[i].display_name &&
            strcmp(sorted[i - 1].display_name, sorted[i].display_name) == 0) {
            collides[sorted[i - 1].index] = true;
            collides[sorted[i].index] = true;
        }
    }

    free(sorted);

    for (int i = 0; i < entries; i++) {
        if (collides[i]) {
            // Colliding entries fall back to their full filename, still with
            // the ordering prefix hidden (as NextUI does for unique names).
            free(list[i].display_name);
            list[i].display_name = strdup(theme_trim_sorting_meta(list[i].name));
        }
    }

    free(collides);
}

static void browser_list_free (menu_t *menu) {
    if (menu->browser.archive) {
        mz_zip_reader_end(&menu->browser.zip);
    }
    menu->browser.archive = false;

    for (int i = menu->browser.entries - 1; i >= 0; i--) {
        free(menu->browser.list[i].name);
        free(menu->browser.list[i].display_name);
    }

    free(menu->browser.list);

    menu->browser.list = NULL;
    menu->browser.list_capacity = 0;
    menu->browser.entries = 0;
    menu->browser.entry = NULL;
    menu->browser.selected = -1;
}

static bool browser_list_reserve(menu_t *menu, int32_t required) {
    if (required <= menu->browser.list_capacity) {
        return false;
    }

    int32_t new_capacity = menu->browser.list_capacity > 0 ? menu->browser.list_capacity : 32;
    while (new_capacity < required) {
        int32_t growth = new_capacity / 2;
        if (growth <= 0 || new_capacity > INT32_MAX - growth) {
            return true;
        }
        new_capacity += growth;
    }

    entry_t *grown = realloc(menu->browser.list, new_capacity * sizeof(entry_t));
    if (!grown) {
        return true;
    }

    menu->browser.list = grown;
    menu->browser.list_capacity = new_capacity;
    return false;
}

static bool load_archive (menu_t *menu) {
    browser_list_free(menu);
    archive_entry_limit_exceeded = false;
    archive_entry_precheck_failed = false;

    uint64_t prechecked_entries = 0;
    if (!zip_try_read_entry_count(path_get(menu->browser.directory), &prechecked_entries)) {
        archive_entry_precheck_failed = true;
        return true;
    }

    if (!is_memory_expanded() && prechecked_entries > ARCHIVE_MAX_ENTRIES_JUMPER_PAK) {
        archive_entry_limit_exceeded = true;
        return true;
    }

    mz_zip_zero_struct(&menu->browser.zip);
    if (!mz_zip_reader_init_file(&menu->browser.zip, path_get(menu->browser.directory), 0)) {
        return true;
    }

    menu->browser.archive = true;
    int32_t zip_entries = (int32_t)mz_zip_reader_get_num_files(&menu->browser.zip);

    if (!is_memory_expanded() && zip_entries > ARCHIVE_MAX_ENTRIES_JUMPER_PAK) {
        archive_entry_limit_exceeded = true;
        browser_list_free(menu);
        return true;
    }

    menu->browser.entries = 0;

    for (int32_t i = 0; i < zip_entries; i++) {
        if (browser_list_reserve(menu, menu->browser.entries + 1)) {
            browser_list_free(menu);
            return true;
        }

        entry_t *entry = &menu->browser.list[menu->browser.entries];

        mz_zip_archive_file_stat info;
        if (!mz_zip_reader_file_stat(&menu->browser.zip, i, &info)) {
            browser_list_free(menu);
            return true;
        }

        entry->name = strdup(info.m_filename);
        if (!entry->name) {
            browser_list_free(menu);
            return true;
        }

        entry->type = ENTRY_TYPE_ARCHIVED;
        entry->size = info.m_uncomp_size;
        entry->index = i;
        menu->browser.entries++;
    }

    if (menu->browser.entries > 0) {
        menu->browser.selected = 0;
        menu->browser.entry = &menu->browser.list[menu->browser.selected];
    }

    qsort(menu->browser.list, menu->browser.entries, sizeof(entry_t), compare_entry);

    assign_display_names(menu->browser.list, menu->browser.entries);

    return false;
}

static entry_type_t entry_type_from_name (char *name, bool is_directory) {
    if (is_directory) {
        return ENTRY_TYPE_DIR;
    } else if (file_has_extensions(name, n64_rom_extensions)) {
        return ENTRY_TYPE_ROM;
    } else if (file_has_extensions(name, disk_extensions)) {
        return ENTRY_TYPE_DISK;
    } else if (file_has_extensions(name, patch_extensions)) {
        return ENTRY_TYPE_ROM_PATCH;
    } else if (file_has_extensions(name, cheat_extensions)) {
        return ENTRY_TYPE_ROM_CHEAT;
    } else if (file_has_extensions(name, emulator_extensions)) {
        return ENTRY_TYPE_EMULATOR;
    } else if (file_has_extensions(name, save_extensions)) {
        return ENTRY_TYPE_SAVE;
    } else if (file_has_extensions(name, image_extensions)) {
        return ENTRY_TYPE_IMAGE;
    } else if (file_has_extensions(name, text_extensions)) {
        return ENTRY_TYPE_TEXT;
    } else if (file_has_extensions(name, music_extensions)) {
        return ENTRY_TYPE_MUSIC;
    } else if (file_has_extensions(name, archive_extensions)) {
        return ENTRY_TYPE_ARCHIVE;
    } else if (file_has_extensions(name, rom_meta_extensions)) {
        return ENTRY_TYPE_ROM_META;
    }
    return ENTRY_TYPE_OTHER;
}

static bool bookkeeping_list_has_items (bookkeeping_item_t *items, int count) {
    for (int i = 0; i < count; i++) {
        if ((items[i].bookkeeping_type != BOOKKEEPING_TYPE_EMPTY) && path_has_value(items[i].primary_path)) {
            return true;
        }
    }
    return false;
}

static void browser_insert_virtual_entry (menu_t *menu, const char *name, entry_type_t type) {
    menu->browser.list = realloc(menu->browser.list, (menu->browser.entries + 1) * sizeof(entry_t));
    memmove(&menu->browser.list[1], &menu->browser.list[0], menu->browser.entries * sizeof(entry_t));

    entry_t *entry = &menu->browser.list[0];
    entry->name = strdup(name);
    entry->display_name = NULL;
    entry->type = type;
    entry->size = 0;
    entry->index = 0;

    menu->browser.entries++;
    menu->browser.selected = 0;
    menu->browser.entry = &menu->browser.list[0];
}

static bool load_directory (menu_t *menu) {
    int result;
    dir_t info;

    browser_list_free(menu);
    directory_entry_limit_exceeded = false;

    path_t *path = path_clone(menu->browser.directory);

    result = dir_findfirst(path_get(path), &info);

    while (result == 0) {
        bool hide = false;

        entry_type_t entry_type = entry_type_from_name(info.d_name, info.d_type == DT_DIR);

        if (!menu->settings.show_protected_entries) {
            path_push(path, info.d_name);
            hide = path_is_hidden(path);
            path_pop(path);
        }

        // Skip the "saves" directory if it is hidden (this is case sensitive)
        if (!menu->settings.show_saves_folder && (strcmp(info.d_name, SAVE_DIRECTORY_NAME) == 0)) {
            hide = true;
        }

        // The NextUI theme replaces the real Collections folder at the root
        // with its virtual entry; hide the folder so it is not listed twice.
        // Show Hidden Files reveals it again, like other system entries.
        if (!menu->settings.show_protected_entries && theme_is_nextui() &&
            (entry_type == ENTRY_TYPE_DIR) &&
            (strcasecmp(info.d_name, COLLECTIONS_DIRECTORY) == 0) &&
            path_is_root(menu->browser.directory)) {
            hide = true;
        }

        // Skip save files if they are hidden
        if (!menu->settings.show_save_files && (entry_type == ENTRY_TYPE_SAVE)) {
            hide = true;
        }

        // Skip cheat files if they are hidden
        if (!menu->settings.show_cheat_files && (entry_type == ENTRY_TYPE_ROM_CHEAT)) {
            hide = true;
        }

        if (menu->settings.show_only_supported_files && (entry_type == ENTRY_TYPE_OTHER)) {
            hide = true;
        }

        // NextUI hides ROM metadata sidecars (.meta) unless Show Hidden Files is
        // on, as it hides .media art: they describe the ROM beside them and are
        // read from its load screen.
        if (!menu->settings.show_protected_entries && theme_is_nextui() && (entry_type == ENTRY_TYPE_ROM_META)) {
            hide = true;
        }

        if (!hide) {
            if (!is_memory_expanded() && menu->browser.entries >= DIRECTORY_MAX_ENTRIES_JUMPER_PAK) {
                path_free(path);
                browser_list_free(menu);
                directory_entry_limit_exceeded = true;
                return true;
            }

            if (browser_list_reserve(menu, menu->browser.entries + 1)) {
                path_free(path);
                browser_list_free(menu);
                return true;
            }

            entry_t *entry = &menu->browser.list[menu->browser.entries];

            entry->name = strdup(info.d_name);
            entry->display_name = NULL;
            if (!entry->name) {
                path_free(path);
                browser_list_free(menu);
                return true;
            }

            entry->type = entry_type;

            entry->size = info.d_size;
            entry->index = menu->browser.entries;
            menu->browser.entries++;
        }

        result = dir_findnext(path_get(path), &info);
    }

    path_free(path);

    if (result < -1) {
        browser_list_free(menu);
        return true;
    }

    // browser_list_reserve over-allocates, so give the slack back after a scan.
    if ((menu->browser.entries > 0) && (menu->browser.entries < menu->browser.list_capacity)) {
        entry_t *trimmed = realloc(menu->browser.list, menu->browser.entries * sizeof(entry_t));
        if (trimmed) {
            menu->browser.list = trimmed;
            menu->browser.list_capacity = menu->browser.entries;
        }
    }

    if (menu->browser.entries > 0) {
        menu->browser.selected = 0;
        menu->browser.entry = &menu->browser.list[menu->browser.selected];
    }

    qsort(menu->browser.list, menu->browser.entries, sizeof(entry_t), compare_entry);

    assign_display_names(menu->browser.list, menu->browser.entries);

    // The NextUI theme surfaces History, Favorites and Collections as virtual
    // folders at the root of the browser (mirroring NextUI's Recently Played
    // and Collections). History and Favorites show only when they have
    // content; Collections shows whenever its folder exists on storage.
    // Each insert prepends, so the on-screen order is the reverse of this.
    if (theme_is_nextui() && path_is_root(menu->browser.directory)) {
        if (collections_directory_exists(menu->storage_prefix)) {
            browser_insert_virtual_entry(menu, "Collections", ENTRY_TYPE_VIRTUAL_COLLECTIONS);
        }
        if (bookkeeping_list_has_items(menu->bookkeeping.favorite_items, FAVORITES_COUNT)) {
            browser_insert_virtual_entry(menu, "Favorites", ENTRY_TYPE_VIRTUAL_FAVORITES);
        }
        if (bookkeeping_list_has_items(menu->bookkeeping.history_items, HISTORY_COUNT)) {
            browser_insert_virtual_entry(menu, "History", ENTRY_TYPE_VIRTUAL_HISTORY);
        }
    }

    return false;
}

static bool reload_directory (menu_t *menu) {
    int selected = menu->browser.selected;

    if (load_directory(menu)) {
        return true;
    }

    menu->browser.selected = selected;
    if (menu->browser.selected >= menu->browser.entries) {
        menu->browser.selected = menu->browser.entries - 1;
    }
    menu->browser.entry = menu->browser.selected >= 0 ? &menu->browser.list[menu->browser.selected] : NULL;

    return false;
}

static bool push_directory (menu_t *menu, char *directory, bool archive) {
    path_t *previous_directory = path_clone(menu->browser.directory);

    path_push(menu->browser.directory, directory);

    if (archive ? load_archive(menu) : load_directory(menu)) {
        path_free(menu->browser.directory);
        menu->browser.directory = previous_directory;
        return true;
    }

    path_free(previous_directory);

    return false;
}

static bool pop_directory (menu_t *menu) {
    path_t *previous_directory = path_clone(menu->browser.directory);

    path_pop(menu->browser.directory);

    if (load_directory(menu)) {
        path_free(menu->browser.directory);
        menu->browser.directory = previous_directory;
        return true;
    }

    for (uint16_t i = 0; i < menu->browser.entries; i++) {
        if (strcmp(menu->browser.list[i].name, path_last_get(previous_directory)) == 0) {
            menu->browser.selected = i;
            menu->browser.entry = &menu->browser.list[menu->browser.selected];
            break;
        }
    }

    path_free(previous_directory);

    return false;
}

static bool select_file (menu_t *menu, path_t *file) {
    path_t *previous_directory = path_clone(menu->browser.directory);

    path_free(menu->browser.directory);
    menu->browser.directory = path_clone(file);
    path_pop(menu->browser.directory);

    if (load_directory(menu)) {
        path_free(menu->browser.directory);
        menu->browser.directory = previous_directory;
        return true;
    }

    for (uint16_t i = 0; i < menu->browser.entries; i++) {
        if (strcmp(menu->browser.list[i].name, path_last_get(file)) == 0) {
            menu->browser.selected = i;
            menu->browser.entry = &menu->browser.list[menu->browser.selected];
            break;
        }
    }

    path_free(previous_directory);

    return false;
}

static void show_properties (menu_t *menu, void *arg) {
    menu->next_mode = menu->browser.entry->type == ENTRY_TYPE_ARCHIVED ? MENU_MODE_EXTRACT_FILE : MENU_MODE_FILE_INFO;
}

static void delete_entry (menu_t *menu, void *arg) {
    path_t *path = path_clone_push(menu->browser.directory, menu->browser.entry->name);

    if (remove(path_get(path))) {
        menu->browser.valid = false;
        if (menu->browser.entry->type == ENTRY_TYPE_DIR) {
            menu_show_error(menu, "Couldn't delete directory\nDirectory might not be empty");
        } else {
            menu_show_error(menu, "Couldn't delete file");
        }
        path_free(path);
        return;
    }

    path_free(path);

    if (reload_directory(menu)) {
        menu->browser.valid = false;
        menu_show_error(menu, "Couldn't refresh directory contents after delete operation");
    }
}

static void extract_entry (menu_t *menu, void *arg) {
    menu->load_pending.extract_file = true;
    menu->next_mode = MENU_MODE_EXTRACT_FILE;
}

static void set_default_directory (menu_t *menu, void *arg) {
    free(menu->settings.default_directory);
    menu->settings.default_directory = strdup(strip_fs_prefix(path_get(menu->browser.directory)));
    settings_save(&menu->settings);
}

static void add_entry_to_favorites (menu_t *menu, void *arg) {
    if (!menu->browser.entry) {
        return;
    }

    bookkeeping_item_types_t type;
    switch (menu->browser.entry->type) {
        case ENTRY_TYPE_ROM: type = BOOKKEEPING_TYPE_ROM; break;
        case ENTRY_TYPE_DISK: type = BOOKKEEPING_TYPE_DISK; break;
        default: return;
    }

    path_t *path = path_clone_push(menu->browser.directory, menu->browser.entry->name);
    bookkeeping_favorite_add(&menu->bookkeeping, path, NULL, type);
    path_free(path);

    sound_play_effect(SFX_SETTING);
}

static bool entry_is_virtual (entry_type_t type) {
    return (type == ENTRY_TYPE_VIRTUAL_HISTORY) ||
           (type == ENTRY_TYPE_VIRTUAL_FAVORITES) ||
           (type == ENTRY_TYPE_VIRTUAL_COLLECTIONS);
}

static collection_entry_t submenu_collections[COLLECTIONS_MAX];
static int submenu_collections_count = 0;
static component_context_menu_t *collections_submenu = NULL;

static void add_entry_to_collection (menu_t *menu, void *arg) {
    int index = (int) (intptr_t) (arg);

    if (!menu->browser.entry || index < 0 || index >= submenu_collections_count) {
        return;
    }

    bookkeeping_item_types_t type;
    switch (menu->browser.entry->type) {
        case ENTRY_TYPE_ROM: type = BOOKKEEPING_TYPE_ROM; break;
        case ENTRY_TYPE_DISK: type = BOOKKEEPING_TYPE_DISK; break;
        default: return;
    }

    path_t *path = path_clone_push(menu->browser.directory, menu->browser.entry->name);
    collections_add_result_t result = collections_item_add(menu->storage_prefix, submenu_collections[index].filename, path, NULL, type);
    path_free(path);

    if (result == COLLECTIONS_ADD_FULL) {
        menu_show_error(menu, "Collection is full");
    } else if (result == COLLECTIONS_ADD_ERROR) {
        menu_show_error(menu, "Couldn't save the collection");
    } else {
        sound_play_effect(SFX_SETTING);
    }
}

static component_context_menu_t entry_context_menu = {
    .list = {
        { .text = "Show entry properties", .action = show_properties },
        { .text = "Add to favorites", .action = add_entry_to_favorites },
        { .text = "Add to collection" }, // Submenu attached by rebuild_collections_submenu.
        { .text = "Delete selected entry", .action = delete_entry },
        { .text = "Set current directory as default", .action = set_default_directory },
        COMPONENT_CONTEXT_MENU_LIST_END,
    }
};

#define ENTRY_CONTEXT_MENU_COLLECTION_ROW (2)

/**
 * @brief Rebuild the "Add to collection" submenu from the Collections folder.
 *
 * Runs every time the entry options menu opens so the list tracks files
 * added or removed on the card. With no collections found, the submenu holds
 * a single inert row (collections are created on a computer, not in-menu).
 */
static void rebuild_collections_submenu (menu_t *menu) {
    collections_scan_free(submenu_collections, submenu_collections_count);
    submenu_collections_count = collections_scan(menu->storage_prefix, submenu_collections, COLLECTIONS_MAX);

    free(collections_submenu);

    int rows = (submenu_collections_count > 0) ? submenu_collections_count : 1;
    size_t item_size = sizeof(collections_submenu->list[0]);
    collections_submenu = calloc(1, sizeof(component_context_menu_t) + ((rows + 1) * item_size));
    if (!collections_submenu) {
        entry_context_menu.list[ENTRY_CONTEXT_MENU_COLLECTION_ROW].submenu = NULL;
        return;
    }

    if (submenu_collections_count > 0) {
        for (int i = 0; i < submenu_collections_count; i++) {
            collections_submenu->list[i].text = submenu_collections[i].display_name
                ? submenu_collections[i].display_name
                : submenu_collections[i].filename;
            collections_submenu->list[i].action = add_entry_to_collection;
            collections_submenu->list[i].arg = (void *) (intptr_t) (i);
        }
    } else {
        collections_submenu->list[0].text = "No collections found";
    }

    entry_context_menu.list[ENTRY_CONTEXT_MENU_COLLECTION_ROW].submenu = collections_submenu;
}

static component_context_menu_t archive_context_menu = {
    .list = {
        { .text = "Show entry properties", .action = show_properties },
        { .text = "Extract selected entry", .action = extract_entry },
        COMPONENT_CONTEXT_MENU_LIST_END,
    }
};

static void set_menu_next_mode (menu_t *menu, void *arg) {
    menu_mode_t next_mode = (menu_mode_t) (arg);
    menu->next_mode = next_mode;
}

static component_context_menu_t settings_context_menu = {
    .list = {
        { .text = "Controller Pak manager", .action = set_menu_next_mode, .arg = (void *) (MENU_MODE_CONTROLLER_PAKFS) },
        { .text = "Menu settings", .action = set_menu_next_mode, .arg = (void *) (MENU_MODE_SETTINGS_EDITOR) },
        { .text = "Time (RTC) settings", .action = set_menu_next_mode, .arg = (void *) (MENU_MODE_RTC) },
        { .text = "Device information", .action = set_menu_next_mode, .arg = (void *) (MENU_MODE_CREDITS) },
        COMPONENT_CONTEXT_MENU_LIST_END,
    }
};

static void process (menu_t *menu) {
    if (ui_components_context_menu_process(menu, menu->browser.archive ? &archive_context_menu : &entry_context_menu)) {
        return;
    }

    if (ui_components_context_menu_process(menu, &settings_context_menu)) {
        return;
    }

    int scroll_speed = menu->actions.go_fast ? 10 : 1;

    if (menu->browser.entries > 1) {
        if (menu->actions.go_up) {
            if (theme_is_nextui() && !menu->actions.go_fast && menu->browser.selected == 0) {
                menu->browser.selected = menu->browser.entries - 1;
            } else {
                menu->browser.selected -= scroll_speed;
                if (menu->settings.wrap_file_list_scrolling) {
                    // Wrap around to end if we go past the beginning
                    menu->browser.selected = (menu->browser.selected % menu->browser.entries + menu->browser.entries) % menu->browser.entries;
                } else {
                    // Clamp to beginning
                    if (menu->browser.selected < 0) {
                        menu->browser.selected = 0;
                    }
                }
            }
            sound_play_effect(SFX_CURSOR);
        } else if (menu->actions.go_down) {
            if (theme_is_nextui() && !menu->actions.go_fast && menu->browser.selected == (menu->browser.entries - 1)) {
                menu->browser.selected = 0;
            } else {
                menu->browser.selected += scroll_speed;
                if (menu->settings.wrap_file_list_scrolling) {
                    // Wrap around to beginning if we go past the end
                    menu->browser.selected = menu->browser.selected % menu->browser.entries;
                } else {
                    // Clamp to end
                    if (menu->browser.selected >= menu->browser.entries) {
                        menu->browser.selected = menu->browser.entries - 1;
                    }
                }
            }
            sound_play_effect(SFX_CURSOR);
        } else if (theme_is_nextui() && (menu->actions.go_left || menu->actions.go_right)) {
            // Left/right pages the list under the NextUI theme, matching
            // NextUI; History and Favorites are virtual folders, not tabs.
            if (menu->actions.go_left) {
                menu->browser.selected -= NEXTUI_ROW_COUNT;
                if (menu->browser.selected < 0) {
                    menu->browser.selected = 0;
                }
            } else {
                menu->browser.selected += NEXTUI_ROW_COUNT;
                if (menu->browser.selected >= menu->browser.entries) {
                    menu->browser.selected = menu->browser.entries - 1;
                }
            }
            sound_play_effect(SFX_CURSOR);
        }
        menu->browser.entry = &menu->browser.list[menu->browser.selected];
    }

    if (menu->actions.enter && menu->browser.entry) {
        sound_play_effect(SFX_ENTER);
        switch (menu->browser.entry->type) {
            case ENTRY_TYPE_ARCHIVE:
                if (push_directory(menu, menu->browser.entry->name, true)) {
                    menu->browser.valid = false;
                    menu_show_error(
                        menu,
                        archive_entry_limit_exceeded
                            ? "Archive is too large for Jumper Pak\nUse a smaller archive or an Expansion Pak"
                            : archive_entry_precheck_failed
                                ? "Could not inspect archive safely\nTry another archive"
                            : "Couldn't open file archive"
                    );
                }
                break;
            case ENTRY_TYPE_ARCHIVED:
                menu->next_mode = MENU_MODE_EXTRACT_FILE;
                break;
            case ENTRY_TYPE_DIR:
                if (push_directory(menu, menu->browser.entry->name, false)) {
                    menu->browser.valid = false;
                    menu_show_error(
                        menu,
                        directory_entry_limit_exceeded
                            ? "Directory is too large for Jumper Pak\nUse an Expansion Pak"
                            : "Couldn't open next directory"
                    );
                }
                break;
            case ENTRY_TYPE_DISK:
                menu->next_mode = MENU_MODE_LOAD_DISK;
                break;
            case ENTRY_TYPE_EMULATOR:
                menu->next_mode = MENU_MODE_LOAD_EMULATOR;
                break;
            case ENTRY_TYPE_IMAGE:
                menu->next_mode = MENU_MODE_IMAGE_VIEWER;
                break;
            case ENTRY_TYPE_MUSIC:
                menu->next_mode = MENU_MODE_MUSIC_PLAYER;
                break;
            case ENTRY_TYPE_ROM:
                menu->next_mode = MENU_MODE_LOAD_ROM;
                break;
            case ENTRY_TYPE_VIRTUAL_HISTORY:
                menu->next_mode = MENU_MODE_HISTORY;
                break;
            case ENTRY_TYPE_VIRTUAL_FAVORITES:
                menu->next_mode = MENU_MODE_FAVORITE;
                break;
            case ENTRY_TYPE_VIRTUAL_COLLECTIONS:
                menu->next_mode = MENU_MODE_COLLECTIONS;
                break;
            case ENTRY_TYPE_ROM_CHEAT:
                menu->next_mode = MENU_MODE_FILE_INFO; // FIXME: Implement MENU_MODE_LOAD_ROM_CHEAT.
                break;
            case ENTRY_TYPE_ROM_PATCH:
                menu->next_mode = MENU_MODE_FILE_INFO; // FIXME: Implement MENU_MODE_LOAD_ROM_PATCH.
                break;
            case ENTRY_TYPE_TEXT:
                menu->text_viewer.return_mode = MENU_MODE_BROWSER;
                menu->text_viewer.content = NULL;
                menu->next_mode = MENU_MODE_TEXT_VIEWER;
                break;
            case ENTRY_TYPE_ROM_META:
                menu->next_mode = MENU_MODE_FILE_INFO; // FIXME: Implement MENU_MODE_LOAD_ROM_META.
                break;

            default:
                menu->next_mode = MENU_MODE_FILE_INFO;
                break;
        }
    } else if (menu->actions.back && !path_is_root(menu->browser.directory)) {
        if (pop_directory(menu)) {
            menu->browser.valid = false;
            menu_show_error(
                menu,
                directory_entry_limit_exceeded
                    ? "Directory is too large for Jumper Pak\nUse an Expansion Pak"
                    : "Couldn't open last directory"
            );
        }
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.options && menu->browser.entry) {
        // Virtual entries (History, Favorites, Collections) have no file
        // operations; notably "Delete selected entry" would otherwise target
        // a real path like sd:/Collections.
        if (!entry_is_virtual(menu->browser.entry->type)) {
            if (!menu->browser.archive) {
                rebuild_collections_submenu(menu);
            }
            ui_components_context_menu_show(menu->browser.archive ? &archive_context_menu : &entry_context_menu);
            sound_play_effect(SFX_SETTING);
        }
    } else if (menu->actions.settings) {
        if (theme_is_nextui()) {
            menu->next_mode = MENU_MODE_SETTINGS_EDITOR;
        } else {
            ui_components_context_menu_show(&settings_context_menu);
        }
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.go_right && !theme_is_nextui()) {
        menu->next_mode = MENU_MODE_HISTORY;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_left && !theme_is_nextui()) {
        menu->next_mode = MENU_MODE_FAVORITE;
        sound_play_effect(SFX_CURSOR);
    }

    if (theme_is_nextui()) {
        ui_components_browser_folder_bg_update(path_get(menu->browser.directory));

        ui_components_browser_art_update(
            menu->storage_prefix,
            path_get(menu->browser.directory),
            menu->browser.entry ? menu->browser.entry->name : NULL,
            menu->browser.entry
                ? (entry_is_virtual(menu->browser.entry->type)
                    ? ENTRY_TYPE_DIR
                    : menu->browser.entry->type)
                : ENTRY_TYPE_OTHER
        );

        if (menu->next_mode != MENU_MODE_BROWSER) {
            ui_components_browser_art_reset();
        }
    }
}

static void draw_nextui (menu_t *menu, surface_t *d) {
    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_browser_art_draw();

    float options_width = ui_components_nextui_hint_group_draw_top(true, (ui_components_nextui_hint_t []) {
        { "START", "SETTINGS" },
    }, 1);

    float art_width = ui_components_browser_art_width();
    ui_components_file_list_set_nextui_margins(
        (art_width > 0) ? (art_width + (NEXTUI_BUTTON_MARGIN * 2)) : 0,
        options_width + NEXTUI_BUTTON_MARGIN
    );

    ui_components_file_list_draw(menu->browser.list, menu->browser.entries, menu->browser.selected, LIST_ENTRIES, true, NULL, NULL);

    if (!(menu->browser.entry && entry_is_virtual(menu->browser.entry->type))) {
        ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
            { "R", "OPTIONS" },
        }, 1);
    }

    const char *action = NULL;
    if (menu->browser.entry) {
        switch (menu->browser.entry->type) {
            case ENTRY_TYPE_DIR: action = "OPEN"; break;
            case ENTRY_TYPE_ROM: action = "PLAY"; break;
            case ENTRY_TYPE_DISK: action = "PLAY"; break;
            case ENTRY_TYPE_IMAGE: action = "SHOW"; break;
            case ENTRY_TYPE_TEXT: action = "VIEW"; break;
            case ENTRY_TYPE_MUSIC: action = "PLAY"; break;
            case ENTRY_TYPE_ARCHIVE: action = "OPEN"; break;
            case ENTRY_TYPE_VIRTUAL_HISTORY: action = "OPEN"; break;
            case ENTRY_TYPE_VIRTUAL_FAVORITES: action = "OPEN"; break;
            case ENTRY_TYPE_VIRTUAL_COLLECTIONS: action = "OPEN"; break;
            default: action = "INFO"; break;
        }
    }

    if (action && menu->browser.entries > 0) {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
            { "A", action },
        }, 2);
    } else {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    }

    ui_components_context_menu_draw(menu->browser.archive ? &archive_context_menu : &entry_context_menu);

    ui_components_context_menu_draw(&settings_context_menu);

    rdpq_detach_show();
}

static void draw (menu_t *menu, surface_t *d) {
    if (theme_is_nextui()) {
        draw_nextui(menu, d);
        return;
    }

    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_tabs_common_draw(0);

    ui_components_layout_draw_tabbed();

    ui_components_file_list_draw(menu->browser.list, menu->browser.entries, menu->browser.selected, LIST_ENTRIES, true, NULL, NULL);

    const char *action = NULL;

    if (menu->browser.entry) {
        switch (menu->browser.entry->type) {
            case ENTRY_TYPE_DIR: action = "A: Enter"; break;
            case ENTRY_TYPE_ROM: action = "A: Load"; break;
            case ENTRY_TYPE_DISK: action = "A: Load"; break;
            case ENTRY_TYPE_IMAGE: action = "A: Show"; break;
            case ENTRY_TYPE_TEXT: action = "A: View"; break;
            case ENTRY_TYPE_MUSIC: action = "A: Play"; break;
            case ENTRY_TYPE_ARCHIVE: action = "A: Open"; break;
            default: action = "A: Info"; break;
        }
    }

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_LEFT, VALIGN_TOP,
        "%s\n"
        "^%02XB: Back^00",
        menu->browser.entries == 0 ? "" : action,
        path_is_root(menu->browser.directory) ? STL_GRAY : STL_DEFAULT
    );

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_RIGHT, VALIGN_TOP,
        "^%02XStart: Settings^00\n"
        "^%02XR:  Options^00",
        menu->browser.entries == 0 ? STL_GRAY : STL_DEFAULT
    );

    if (menu->current_time >= 0) {
        ui_components_actions_bar_text_draw(
            STL_DEFAULT,
            ALIGN_CENTER, VALIGN_TOP,
            "C-▼/▲ Fast Scroll | ◀ Tabs ▶ \n"
            "%s",
            ctime(&menu->current_time)
        );
    } else {
        ui_components_actions_bar_text_draw(
            STL_DEFAULT,
            ALIGN_CENTER, VALIGN_TOP,
            "C-▼/▲ Fast Scroll | ◀ Tabs ▶ \n"
            "\n"
        );
    }

    ui_components_context_menu_draw(menu->browser.archive ? &archive_context_menu : &entry_context_menu);

    ui_components_context_menu_draw(&settings_context_menu);

    rdpq_detach_show();
}


void view_browser_init (menu_t *menu) {
    if (!menu->browser.valid) {
        ui_components_context_menu_init(&entry_context_menu);
        ui_components_context_menu_init(&archive_context_menu);
        ui_components_context_menu_init(&settings_context_menu);
        if (load_directory(menu)) {
            path_free(menu->browser.directory);
            menu->browser.directory = path_init(menu->storage_prefix, "");
            menu_show_error(
                menu,
                directory_entry_limit_exceeded
                    ? "Initial directory is too large for Jumper Pak\nUse an Expansion Pak"
                    : "Error while opening initial directory"
            );
        } else {
            menu->browser.valid = true;
        }
    }

    if (menu->browser.select_file) {
        if (select_file(menu, menu->browser.select_file)) {
            menu->browser.valid = false;
            menu_show_error(
                menu,
                directory_entry_limit_exceeded
                    ? "Target directory is too large for Jumper Pak\nUse an Expansion Pak"
                    : "Error while navigating to file"
            );
        }
        path_free(menu->browser.select_file);
        menu->browser.select_file = NULL;
    }

    if (menu->browser.reload) {
        menu->browser.reload = false;
        if (reload_directory(menu)) {
            menu_show_error(
                menu,
                directory_entry_limit_exceeded
                    ? "Current directory is too large for Jumper Pak\nUse an Expansion Pak"
                    : "Error while reloading current directory"
            );
            menu->browser.valid = false;
        }
    }
}

void view_browser_display (menu_t *menu, surface_t *display) {
    process(menu);

    draw(menu, display);
}
