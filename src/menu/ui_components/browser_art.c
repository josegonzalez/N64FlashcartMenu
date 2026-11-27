/**
 * @file browser_art.c
 * @brief Box art for the highlighted browser entry (NextUI theme)
 * @ingroup ui_components
 *
 * Loads art for the currently highlighted ROM with a short debounce so fast
 * scrolling does not thrash the single global PNG decoder. Art is looked up
 * sidecar-first (`<dir>/.media/<rom name>.png`), falling back to the metadata
 * scheme keyed by the ROM header game code.
 */

#include <stdlib.h>
#include <string.h>

#include "../ui_components.h"
#include "../path.h"
#include "../png_decoder.h"
#include "../rom_info.h"
#include "constants.h"
#include "theme.h"
#include "utils/fs.h"

#define ART_DEBOUNCE_FRAMES  (4)
#define ART_RETRY_FRAMES     (5)
#define ART_RETRY_LIMIT      (6)
#define MEDIA_DIRECTORY      ".media"

typedef enum {
    ART_IDLE,    /**< No target selected */
    ART_PENDING, /**< Waiting for the debounce timer */
    ART_LOADING, /**< Decode in flight */
    ART_LOADED,  /**< Art ready to draw */
    ART_NONE,    /**< No art exists for the target */
} art_state_t;

static sprite_t *folder_icon = NULL;

static art_state_t state = ART_IDLE;
static char *target_dir = NULL;
static char *target_name = NULL;
static entry_type_t target_type = ENTRY_TYPE_OTHER;
static int debounce = 0;
static int retries = 0;
static component_boxart_t *art = NULL;
static const char *storage_prefix_cached = NULL;

static char *bg_dir = NULL;
static bool bg_loading = false;
static bool bg_pending = false;
static int bg_debounce = 0;

typedef struct {
    char *name;
    int64_t size;
} media_entry_t;

/** @brief Number of directories whose `.media` contents stay indexed at once. */
#define MEDIA_INDEX_DIRS (4)

typedef struct {
    char *dir;
    media_entry_t *entries;
    int count;
    uint32_t stamp;
} media_index_t;

static media_index_t media_indexes[MEDIA_INDEX_DIRS];
static uint32_t media_index_stamp = 0;

static void media_index_slot_free (media_index_t *index) {
    for (int i = 0; i < index->count; i++) {
        free(index->entries[i].name);
    }
    free(index->entries);
    free(index->dir);
    memset(index, 0, sizeof(*index));
}

static void media_index_free_all (void) {
    for (int i = 0; i < MEDIA_INDEX_DIRS; i++) {
        media_index_slot_free(&media_indexes[i]);
    }
}

/**
 * @brief Index the contents of `<dir>/.media` with a single directory scan.
 *
 * Art existence and size checks afterwards are in-memory lookups. Without
 * this, FatFS answers every stat/fopen with a linear scan of the directory
 * sectors, which is what made art (and folder placeholders) appear late on
 * SD cards with large `.media` folders. A few directories stay indexed at
 * once because bookkeeping lists (History, Favorites, collections) highlight
 * entries living in different folders.
 */
static media_index_t *media_index_ensure (const char *dir) {
    for (int i = 0; i < MEDIA_INDEX_DIRS; i++) {
        if (media_indexes[i].dir && strcmp(media_indexes[i].dir, dir) == 0) {
            media_indexes[i].stamp = ++media_index_stamp;
            return &media_indexes[i];
        }
    }

    // Reuse a free slot, or evict the least recently used one.
    media_index_t *index = NULL;
    for (int i = 0; i < MEDIA_INDEX_DIRS; i++) {
        if (!media_indexes[i].dir) {
            index = &media_indexes[i];
            break;
        }
        if (!index || media_indexes[i].stamp < index->stamp) {
            index = &media_indexes[i];
        }
    }
    media_index_slot_free(index);

    index->dir = strdup(dir);
    index->stamp = ++media_index_stamp;
    if (!index->dir) {
        return index;
    }

    path_t *path = path_init(dir, MEDIA_DIRECTORY);
    dir_t info;
    int capacity = 0;

    int result = dir_findfirst(path_get(path), &info);
    while (result == 0) {
        if (info.d_type != DT_DIR) {
            if (index->count == capacity) {
                capacity = capacity ? (capacity * 2) : 16;
                media_entry_t *grown = realloc(index->entries, capacity * sizeof(media_entry_t));
                if (!grown) {
                    break;
                }
                index->entries = grown;
            }
            char *name = strdup(info.d_name);
            if (!name) {
                break;
            }
            index->entries[index->count].name = name;
            index->entries[index->count].size = info.d_size;
            index->count++;
        }
        result = dir_findnext(path_get(path), &info);
    }

    path_free(path);
    return index;
}

/**
 * @brief Look up a file in an indexed `.media` directory.
 *
 * Matches case-insensitively (FAT stats are case-insensitive); callers must
 * build the load path from the returned entry's stored name so the open also
 * works on case-sensitive filesystems (rom:/).
 */
static const media_entry_t *media_index_find (const media_index_t *index, const char *filename) {
    for (int i = 0; i < index->count; i++) {
        if (strcasecmp(index->entries[i].name, filename) == 0) {
            return &index->entries[i];
        }
    }
    return NULL;
}

static path_t *media_index_path (const media_entry_t *media) {
    path_t *path = path_init(target_dir, MEDIA_DIRECTORY);
    path_push(path, media->name);
    return path;
}

#define ART_CACHE_SLOTS      (4)
#define ART_CACHE_MAX_BYTES  (512 * 1024)

typedef struct {
    char *dir;
    char *name;
    component_boxart_t *component; /**< NULL for a negative (no art) entry */
    size_t bytes;
    uint32_t stamp;
} art_cache_slot_t;

static art_cache_slot_t art_cache[ART_CACHE_SLOTS];
static size_t art_cache_bytes = 0;
static uint32_t art_cache_stamp = 0;

static bool art_cache_contains (component_boxart_t *component) {
    if (!component) {
        return false;
    }
    for (int i = 0; i < ART_CACHE_SLOTS; i++) {
        if (art_cache[i].dir && (art_cache[i].component == component)) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Free an art component after draining the RSP/RDP queue.
 *
 * Queued commands from the previous frame may still be blitting the
 * component's surface; freeing it mid-flight wedges the RDP and the main
 * loop then spins forever waiting for a framebuffer.
 */
static void art_component_free (component_boxart_t *component) {
    if (component) {
        rspq_wait();
        ui_components_boxart_free(component);
    }
}

static void art_cache_slot_free (art_cache_slot_t *slot) {
    if (!slot->dir) {
        return;
    }
    art_component_free(slot->component);
    art_cache_bytes -= slot->bytes;
    free(slot->dir);
    free(slot->name);
    memset(slot, 0, sizeof(*slot));
}

static void art_cache_flush (void) {
    for (int i = 0; i < ART_CACHE_SLOTS; i++) {
        art_cache_slot_free(&art_cache[i]);
    }
}

static art_cache_slot_t *art_cache_find (const char *dir, const char *name) {
    for (int i = 0; i < ART_CACHE_SLOTS; i++) {
        if (art_cache[i].dir &&
            (strcmp(art_cache[i].dir, dir) == 0) && (strcmp(art_cache[i].name, name) == 0)) {
            return &art_cache[i];
        }
    }
    return NULL;
}

/**
 * @brief Remember a resolved art lookup (component, or NULL for "no art").
 *
 * The cache owns stored components; the active `art` pointer borrows from
 * it, and the displayed component is never evicted. Re-selecting a cached
 * entry costs no I/O, including artless entries that would otherwise
 * re-trigger the metadata fallback header read.
 */
static void art_cache_store (const char *dir, const char *name, component_boxart_t *component, size_t bytes) {
    if (!dir || !name || art_cache_find(dir, name)) {
        return;
    }
    if (component && (bytes > ART_CACHE_MAX_BYTES)) {
        // Too large to cache; stays owned by the active pointer.
        return;
    }

    // Evict oldest entries (never the displayed one) until the new one fits.
    for (;;) {
        bool have_free_slot = false;
        for (int i = 0; i < ART_CACHE_SLOTS; i++) {
            if (!art_cache[i].dir) {
                have_free_slot = true;
                break;
            }
        }
        if (have_free_slot && ((art_cache_bytes + bytes) <= ART_CACHE_MAX_BYTES)) {
            break;
        }

        art_cache_slot_t *victim = NULL;
        for (int i = 0; i < ART_CACHE_SLOTS; i++) {
            art_cache_slot_t *slot = &art_cache[i];
            if (!slot->dir || (slot->component && (slot->component == art))) {
                continue;
            }
            if (!victim || (slot->stamp < victim->stamp)) {
                victim = slot;
            }
        }
        if (!victim) {
            return; // Nothing evictable; skip caching.
        }
        art_cache_slot_free(victim);
    }

    art_cache_slot_t *dst = NULL;
    for (int i = 0; i < ART_CACHE_SLOTS; i++) {
        if (!art_cache[i].dir) {
            dst = &art_cache[i];
            break;
        }
    }

    dst->dir = strdup(dir);
    dst->name = strdup(name);
    if (!dst->dir || !dst->name) {
        free(dst->dir);
        free(dst->name);
        memset(dst, 0, sizeof(*dst));
        return;
    }
    dst->component = component;
    dst->bytes = component ? bytes : 0;
    dst->stamp = ++art_cache_stamp;
    art_cache_bytes += dst->bytes;
}

/** @brief Drop the active art pointer, freeing it unless the cache owns it. */
static void art_detach (void) {
    if (art && !art_cache_contains(art)) {
        art_component_free(art);
    }
    art = NULL;
}

static void set_target (const char *dir, const char *name, entry_type_t type) {
    free(target_dir);
    free(target_name);
    target_dir = dir ? strdup(dir) : NULL;
    target_name = name ? strdup(name) : NULL;
    target_type = type;
}

static bool target_matches (const char *dir, const char *name) {
    if (!target_dir || !target_name || !dir || !name) {
        return (target_dir == NULL) && (dir == NULL) && (target_name == NULL) && (name == NULL);
    }
    return (strcmp(target_dir, dir) == 0) && (strcmp(target_name, name) == 0);
}

/** @brief Build the sidecar art filename (target name minus extension, plus the given one). */
static void sidecar_filename (const char *extension, char *buffer, size_t buffer_size) {
    const char *dot = strrchr(target_name, '.');
    size_t stem_length = (dot && dot != target_name) ? (size_t) (dot - target_name) : strlen(target_name);
    snprintf(buffer, buffer_size, "%.*s%s", (int) (stem_length), target_name, extension);
}

/**
 * @brief Check that a contiguous allocation of the given size would succeed.
 *
 * sprite_load hard-asserts on allocation failure, so probe first and skip
 * the sprite gracefully under memory pressure.
 */
static bool memory_probe (size_t size) {
    void *probe = malloc(size);
    if (!probe) {
        return false;
    }
    free(probe);
    return true;
}

/** @brief Rough upper bound of RAM needed to load an art sprite. */
#define ART_SPRITE_MEMORY_BUDGET (512 * 1024)
/** @brief Reject suspiciously large art sprite files. */
#define ART_SPRITE_MAX_FILE_SIZE (1 * 1024 * 1024)

static bool try_sidecar_sprite (void) {
    char filename[300];
    sidecar_filename(".sprite", filename, sizeof(filename));

    const media_entry_t *media = media_index_find(media_index_ensure(target_dir), filename);
    if (!media) {
        return false;
    }

    path_t *path = media_index_path(media);

    int64_t file_size = media->size;
    if (file_size <= 0) {
        // The directory listing did not report a size (DFS leaves d_size
        // untouched and the system layer defaults it to -1); stat instead.
        file_size = file_get_size(path_get(path));
    }
    if (file_size <= 0 || file_size > ART_SPRITE_MAX_FILE_SIZE ||
        !memory_probe(ART_SPRITE_MEMORY_BUDGET)) {
        path_free(path);
        return false;
    }

    bool loaded = false;
    component_boxart_t *b = calloc(1, sizeof(component_boxart_t));
    if (b) {
        b->sprite = sprite_load(path_get(path));
        b->image = malloc(sizeof(surface_t));
        if (b->sprite && b->image) {
            *b->image = sprite_get_pixels(b->sprite);
            art = b;
            art_cache_store(target_dir, target_name, b, (size_t) (file_size));
            loaded = true;
        } else {
            ui_components_boxart_free(b);
        }
    }
    path_free(path);
    return loaded;
}

static void start_load (void) {
    if (try_sidecar_sprite()) {
        state = ART_LOADED;
        return;
    }

    char filename[300];
    sidecar_filename(".png", filename, sizeof(filename));
    const media_entry_t *media = media_index_find(media_index_ensure(target_dir), filename);

    if (media) {
        path_t *path = media_index_path(media);
        art = ui_components_boxart_init_from_path(path_get(path), NEXTUI_ART_MAX_WIDTH, NEXTUI_ART_MAX_HEIGHT);
        path_free(path);
        if (art) {
            state = ART_LOADING;
        } else if (++retries < ART_RETRY_LIMIT) {
            // The decoder may just be busy; retry shortly. A bad or oversized
            // file also fails here, so give up after a few attempts.
            state = ART_PENDING;
            debounce = ART_RETRY_FRAMES;
        } else {
            state = ART_NONE;
        }
        return;
    }

    // Directories have no ROM header, so there is no metadata fallback.
    if (target_type == ENTRY_TYPE_DIR) {
        state = ART_NONE;
        return;
    }

    // Fall back to the metadata scheme, which needs the game code from the ROM header.
    char game_code[4];
    char title[20];
    path_t *rom_path = path_init(target_dir, target_name);
    rom_err_t err = rom_info_load_quick(rom_path, game_code, title);
    path_free(rom_path);

    // The metadata component returns NULL both when its file is missing and
    // when the shared PNG decoder is busy; only the background decode
    // competes for it here, so an idle decoder makes a NULL definitive.
    bool decoder_free = !bg_loading;

    if (err == ROM_OK && storage_prefix_cached) {
        art = ui_components_boxart_init(storage_prefix_cached, game_code, title, IMAGE_BOXART_FRONT);
    }

    if (art) {
        state = ART_LOADING;
    } else {
        state = ART_NONE;
        if (err != ROM_OK || decoder_free) {
            art_cache_store(target_dir, target_name, NULL, 0);
        }
    }
}

static void bg_decoder_callback (png_err_t err, surface_t *image, void *data) {
    char *source_path = (char *) (data);
    bg_loading = false;
    if (image && source_path) {
        // Cache before handing the image over: the background component
        // darkens it in place, and the cache must hold clean pixels.
        ui_components_image_cache_store(source_path, image);
    }
    free(source_path);
    // A NULL image (decode error) clears the override, falling back to the
    // global background (restored from its cache if the decode had claimed
    // its buffer; a no-op otherwise).
    ui_components_background_set_override(image);
    if (!image) {
        ui_components_background_reload();
    }
}

static void bg_update (const char *dir) {
    if (!dir) {
        return;
    }

    if (!bg_dir || strcmp(bg_dir, dir) != 0) {
        free(bg_dir);
        bg_dir = strdup(dir);
        bg_pending = true;
        bg_debounce = 2;
        return;
    }

    // The load screen and image viewer borrow the decode buffer a buffered
    // folder background lives in; decode it again once they are done.
    if (ui_components_background_override_evicted() && !bg_loading) {
        bg_pending = true;
        bg_debounce = 2;
    }

    if (bg_pending && !bg_loading) {
        if (--bg_debounce > 0) {
            return;
        }

        const media_entry_t *bg_media = media_index_find(media_index_ensure(bg_dir), "bg.png");

        if (bg_media) {
            path_t *path = path_init(bg_dir, MEDIA_DIRECTORY);
            path_push(path, bg_media->name);

            // Low-memory consoles cannot hold a second full-screen surface
            // next to the global background, so the folder background takes
            // over the background's reserved decode buffer instead.
            bool low_memory = !is_memory_expanded();
            surface_t *cached = low_memory ? NULL : ui_components_image_cache_load(path_get(path), DISPLAY_WIDTH, DISPLAY_HEIGHT);
            if (cached) {
                ui_components_background_set_override(cached);
                bg_pending = false;
            } else {
                surface_t *buffer = low_memory ? ui_components_background_claim_decode_buffer() : NULL;
                char *source_path = strdup(path_get(path));
                png_err_t err = buffer
                    ? png_decoder_start_into(path_get(path), DISPLAY_WIDTH, DISPLAY_HEIGHT, buffer, bg_decoder_callback, source_path)
                    : png_decoder_start(path_get(path), DISPLAY_WIDTH, DISPLAY_HEIGHT, bg_decoder_callback, source_path);
                if (err == PNG_OK) {
                    bg_loading = true;
                    bg_pending = false;
                } else {
                    free(source_path);
                    if (buffer) {
                        ui_components_background_reload();
                    }
                    bg_debounce = ART_RETRY_FRAMES;
                }
            }

            path_free(path);
        } else {
            ui_components_background_set_override(NULL);
            bg_pending = false;
        }
    }
}

/**
 * @brief Track the browsed directory's `.media/bg.png` background override.
 *
 * Separate from the art update so views that show art for entries living in
 * other directories (History, Favorites, collections) never switch the
 * background; only the browser drives it.
 */
void ui_components_browser_folder_bg_update (const char *dir) {
#ifndef DEV_DISABLE_FOLDER_BG
    bg_update(dir);
#endif
}

void ui_components_browser_art_update (const char *storage_prefix, const char *dir, const char *name, entry_type_t type) {
    storage_prefix_cached = storage_prefix;

    // ROMs and disks resolve art via sidecar then metadata; directories are
    // sidecar-only (NextUI keeps folder art in the parent's .media folder).
    bool art_capable = (type == ENTRY_TYPE_ROM) || (type == ENTRY_TYPE_DISK) || (type == ENTRY_TYPE_DIR);

    if (!dir || !name || !art_capable) {
        if (state != ART_IDLE) {
            art_detach();
            set_target(NULL, NULL, ENTRY_TYPE_OTHER);
            state = ART_IDLE;
        }
        return;
    }

    if (!target_matches(dir, name)) {
        // Load immediately when nothing was selected before (e.g. entering a
        // directory); debounce only while actively scrolling.
        bool fresh = (target_name == NULL);
        art_detach();
        set_target(dir, name, type);
        retries = 0;

        if (!target_dir || !target_name) {
            state = ART_NONE;
            return;
        }

        media_index_t *index = media_index_ensure(dir);

        art_cache_slot_t *cached = art_cache_find(dir, name);
        if (cached) {
            cached->stamp = ++art_cache_stamp;
            art = cached->component;
            state = art ? ART_LOADED : ART_NONE;
            return;
        }

        // Folders resolve synchronously: they have no metadata fallback, so
        // a sidecar miss in the index is definitive and the placeholder glyph
        // can show the same frame instead of after the debounce.
        if (type == ENTRY_TYPE_DIR) {
            char filename[300];
            sidecar_filename(".sprite", filename, sizeof(filename));
            if (!media_index_find(index, filename)) {
                sidecar_filename(".png", filename, sizeof(filename));
                if (!media_index_find(index, filename)) {
                    state = ART_NONE;
                    return;
                }
            }
        }

        state = ART_PENDING;
        debounce = fresh ? 2 : ART_DEBOUNCE_FRAMES;
        return;
    }

    switch (state) {
        case ART_PENDING:
            if (--debounce <= 0) {
                start_load();
            }
            break;

        case ART_LOADING:
            if (art && !art->loading) {
                if (art->image) {
                    state = ART_LOADED;
                    art_cache_store(target_dir, target_name, art,
                                    (size_t) (art->image->width) * (size_t) (art->image->height) * 2);
                } else {
                    // Decode error: leave uncached so re-selecting can retry.
                    state = ART_NONE;
                }
            }
            break;

        default:
            break;
    }
}

static bool folder_placeholder_active (void) {
    return (state == ART_NONE) && (target_type == ENTRY_TYPE_DIR);
}

float ui_components_browser_art_width (void) {
    if (folder_placeholder_active()) {
        if (!folder_icon) {
            folder_icon = sprite_load("rom:/menu/sprites/folder_icon.sprite");
        }
        // The icon draws centered in the art area; reserve up to its left edge.
        return (NEXTUI_ART_MAX_WIDTH + folder_icon->width) / 2;
    }

    if (state != ART_LOADED || !art || !art->image) {
        return 0;
    }

    float scale_w = (float) (NEXTUI_ART_MAX_WIDTH) / art->image->width;
    float scale_h = (float) (NEXTUI_ART_MAX_HEIGHT) / art->image->height;
    float scale = (scale_w < scale_h) ? scale_w : scale_h;

    return art->image->width * scale;
}

void ui_components_browser_art_draw (void) {
    if (folder_placeholder_active()) {
        // Folders without art get a subtle folder glyph so the selection
        // still reads as a directory at a glance.
        if (!folder_icon) {
            folder_icon = sprite_load("rom:/menu/sprites/folder_icon.sprite");
        }
        float x = NEXTUI_ART_X1 - ((NEXTUI_ART_MAX_WIDTH + folder_icon->width) / 2);
        float y = NEXTUI_ART_CENTER_Y - (folder_icon->height / 2);
        ui_components_nextui_tinted_sprite_draw(folder_icon, x, y, 1.0f, theme_accent_color());
        return;
    }

    if (state != ART_LOADED || !art || !art->image) {
        return;
    }

    float scale_w = (float) (NEXTUI_ART_MAX_WIDTH) / art->image->width;
    float scale_h = (float) (NEXTUI_ART_MAX_HEIGHT) / art->image->height;
    float scale = (scale_w < scale_h) ? scale_w : scale_h;

    float draw_w = art->image->width * scale;
    float draw_h = art->image->height * scale;
    float x = NEXTUI_ART_X1 - draw_w;
    float y = NEXTUI_ART_CENTER_Y - (draw_h / 2);

    rdpq_mode_push();
        rdpq_set_mode_standard();
        rdpq_mode_filter(FILTER_BILINEAR);
        if (art->sprite) {
            // Sprite blitting handles paletted formats (TLUT upload) too.
            rdpq_sprite_blit(art->sprite, x, y, &(rdpq_blitparms_t) {
                .scale_x = scale,
                .scale_y = scale,
            });
        } else {
            rdpq_tex_blit(art->image, x, y, &(rdpq_blitparms_t) {
                .scale_x = scale,
                .scale_y = scale,
            });
        }
    rdpq_mode_pop();
}

void ui_components_browser_art_reset (void) {
    art_detach();
    art_cache_flush();
    media_index_free_all();
    set_target(NULL, NULL, ENTRY_TYPE_OTHER);
    state = ART_IDLE;
}
