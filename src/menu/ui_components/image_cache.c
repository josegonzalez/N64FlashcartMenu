/**
 * @file image_cache.c
 * @brief Raw RGBA16 cache sidecars for decoded PNG images
 * @ingroup ui_components
 *
 * Decoding a PNG on the N64 CPU takes hundreds of milliseconds; reading the
 * decoded pixels back from a `<source>.cache` sidecar takes a fraction of
 * that. The cache stores the source file's size so a replaced PNG
 * invalidates it automatically. Writes are best effort: on read-only storage
 * they silently fail and the PNG is simply decoded every time.
 */

#include <stdio.h>
#include <stdlib.h>

#include "../ui_components.h"
#include "utils/fs.h"

#define IMAGE_CACHE_MAGIC       (0x41435631) // "ACV1"
#define IMAGE_CACHE_EXTENSION   ".cache"

/** @brief On-disk header of a cache sidecar. */
typedef struct {
    uint32_t magic;       /**< Format magic (IMAGE_CACHE_MAGIC). */
    uint32_t source_size; /**< Byte size of the source PNG when cached. */
    uint32_t width;       /**< Image width in pixels. */
    uint32_t height;      /**< Image height in pixels. */
    uint32_t size;        /**< Pixel buffer size in bytes. */
} image_cache_header_t;

static char *cache_path_for (const char *source_path) {
    size_t length = strlen(source_path) + strlen(IMAGE_CACHE_EXTENSION) + 1;
    char *cache_path = malloc(length);
    if (cache_path) {
        snprintf(cache_path, length, "%s%s", source_path, IMAGE_CACHE_EXTENSION);
    }
    return cache_path;
}

surface_t *ui_components_image_cache_load (const char *source_path, int max_width, int max_height) {
    char *cache_path = cache_path_for(source_path);
    if (!cache_path) {
        return NULL;
    }

    FILE *f = fopen(cache_path, "rb");
    free(cache_path);
    if (!f) {
        return NULL;
    }

    image_cache_header_t header;
    if (fread(&header, sizeof(header), 1, f) != 1 ||
        header.magic != IMAGE_CACHE_MAGIC ||
        header.source_size != (uint32_t) (file_get_size((char *) (source_path))) ||
        header.width == 0 || header.width > max_width ||
        header.height == 0 || header.height > max_height) {
        fclose(f);
        return NULL;
    }

    surface_t *image = calloc(1, sizeof(surface_t));
    if (!image) {
        fclose(f);
        return NULL;
    }

    *image = surface_alloc(FMT_RGBA16, header.width, header.height);
    if (!image->buffer || header.size != (uint32_t) (image->height * image->stride)) {
        if (image->buffer) {
            surface_free(image);
        }
        free(image);
        fclose(f);
        return NULL;
    }

    if (fread(image->buffer, header.size, 1, f) != 1) {
        surface_free(image);
        free(image);
        fclose(f);
        return NULL;
    }

    fclose(f);
    return image;
}

void ui_components_image_cache_store (const char *source_path, surface_t *image) {
    if (!image || !image->buffer) {
        return;
    }

    char *cache_path = cache_path_for(source_path);
    if (!cache_path) {
        return;
    }

    FILE *f = fopen(cache_path, "wb");
    free(cache_path);
    if (!f) {
        // Read-only storage (e.g. running from an emulator's rom:/) or a
        // locked card; caching is just an optimization, so give up quietly.
        return;
    }

    image_cache_header_t header = {
        .magic = IMAGE_CACHE_MAGIC,
        .source_size = (uint32_t) (file_get_size((char *) (source_path))),
        .width = image->width,
        .height = image->height,
        .size = (image->height * image->stride),
    };

    fwrite(&header, sizeof(header), 1, f);
    fwrite(image->buffer, header.size, 1, f);

    fclose(f);
}
