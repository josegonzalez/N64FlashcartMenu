/**
 * @file nextui_palette.c
 * @brief NextUI color palette files.
 * @ingroup menu
 */

#include <libdragon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nextui_palette.h"
#include "path.h"
#include "ui_components/theme.h"
#include "utils/fs.h"

#define PALETTE_LINE_MAX 128

static const char *palette_extensions[] = { "txt", NULL };

/** @brief Derive a display name from a palette filename (NextUI rule). */
static char *name_from_filename (const char *filename) {
    char *name = strdup(filename);
    if (!name) {
        return NULL;
    }
    char *dot = strrchr(name, '.');
    if (dot && dot != name) {
        *dot = '\0';
    }
    for (char *p = name; *p; p++) {
        if (*p == '_') {
            *p = ' ';
        }
    }
    return name;
}

/**
 * @brief Parse one palette file into an entry.
 *
 * @return true when the file parsed and is a supported version.
 */
static bool palette_parse (const char *file_path, const char *filename, nextui_palette_t *out) {
    FILE *f = fopen(file_path, "r");
    if (!f) {
        return false;
    }

    out->name = NULL;
    out->title_pill = false;
    for (int i = 0; i < 7; i++) {
        snprintf(out->colors[i], sizeof(out->colors[i]), "%s", theme_color_default((theme_color_slot_t) (i)));
    }

    bool supported = true;
    char line[PALETTE_LINE_MAX];
    while (fgets(line, sizeof(line), f)) {
        char *value = strchr(line, '=');
        if (!value) {
            continue;
        }
        *value = '\0';
        value += 1;
        value[strcspn(value, "\r\n")] = '\0';

        if (strcmp(line, "version") == 0) {
            if (atoi(value) > 1) {
                supported = false;
                break;
            }
        } else if (strcmp(line, "name") == 0) {
            free(out->name);
            out->name = strdup(value);
        } else if (strcmp(line, "title_pill") == 0) {
            out->title_pill = (atoi(value) != 0);
        } else if (strncmp(line, "color", 5) == 0) {
            int slot = atoi(line + 5);
            color_t color;
            if (slot >= 1 && slot <= 7 && theme_parse_hex_color(value, &color)) {
                snprintf(out->colors[slot - 1], sizeof(out->colors[slot - 1]),
                         "%02X%02X%02X", color.r, color.g, color.b);
            }
        }
    }
    fclose(f);

    if (!supported) {
        free(out->name);
        out->name = NULL;
        return false;
    }

    if (!out->name) {
        out->name = name_from_filename(filename);
    }
    return out->name != NULL;
}

static int compare_palette (const void *pa, const void *pb) {
    const nextui_palette_t *a = pa;
    const nextui_palette_t *b = pb;
    if (a->builtin != b->builtin) {
        return a->builtin ? -1 : 1;
    }
    return strcasecmp(a->name, b->name);
}

/** @brief Scan one folder of palette files into the list. */
static int scan_folder (path_t *dir, bool builtin, nextui_palette_t *list, int count, int max) {
    if (!directory_exists(path_get(dir))) {
        return count;
    }

    dir_t info;
    int result = dir_findfirst(path_get(dir), &info);
    while (result == 0 && count < max) {
        if (info.d_type != DT_DIR && info.d_name[0] != '.' &&
            file_has_extensions(info.d_name, palette_extensions)) {
            path_t *file = path_clone_push(dir, info.d_name);
            if (palette_parse(path_get(file), info.d_name, &list[count])) {
                list[count].builtin = builtin;
                count++;
            }
            path_free(file);
        }
        result = dir_findnext(path_get(dir), &info);
    }
    return count;
}

int nextui_palettes_scan (const char *storage_prefix, nextui_palette_t *list, int max) {
    int count = 0;

    path_t *builtin_dir = path_create("rom:/menu/builtin-palettes");
    count = scan_folder(builtin_dir, true, list, count, max);
    path_free(builtin_dir);

    path_t *user_dir = path_init(storage_prefix, "menu");
    path_push(user_dir, "palettes");
    count = scan_folder(user_dir, false, list, count, max);
    path_free(user_dir);

    qsort(list, count, sizeof(nextui_palette_t), compare_palette);

    return count;
}

void nextui_palette_apply (settings_t *settings, const nextui_palette_t *palette) {
    for (int i = 0; i < 7; i++) {
        free(settings->theme_color[i]);
        settings->theme_color[i] = strdup(palette->colors[i]);
    }
    free(settings->theme_palette);
    settings->theme_palette = strdup(palette->name);
    settings->theme_title_pill = palette->title_pill;
}

void nextui_palettes_free (nextui_palette_t *list, int count) {
    for (int i = 0; i < count; i++) {
        free(list[i].name);
        list[i].name = NULL;
    }
}
