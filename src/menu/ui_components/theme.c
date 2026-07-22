#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "theme.h"

#define THEME_NAME_NEXTUI       "nextui"
#define THEME_DEFAULT_ACCENT    RGBA32(0x4A, 0x4A, 0x4A, 0xFF)

static menu_theme_t current_theme = MENU_THEME_CLASSIC;
static color_t accent_color = THEME_DEFAULT_ACCENT;

static int parse_hex_digit (char c) {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return -1;
}

static bool parse_accent_color (const char *hex, color_t *color) {
    if (!hex) {
        return false;
    }
    if (hex[0] == '#') {
        hex += 1;
    }
    if (strlen(hex) != 6) {
        return false;
    }

    uint8_t channels[3];
    for (int i = 0; i < 3; i++) {
        int high = parse_hex_digit(hex[i * 2]);
        int low = parse_hex_digit(hex[(i * 2) + 1]);
        if (high < 0 || low < 0) {
            return false;
        }
        channels[i] = (high << 4) | low;
    }

    *color = RGBA32(channels[0], channels[1], channels[2], 0xFF);
    return true;
}

void theme_init (settings_t *settings) {
    current_theme = MENU_THEME_CLASSIC;
    if (settings->theme && strcmp(settings->theme, THEME_NAME_NEXTUI) == 0) {
        current_theme = MENU_THEME_NEXTUI;
    }

    if (!parse_accent_color(settings->theme_accent_color, &accent_color)) {
        accent_color = THEME_DEFAULT_ACCENT;
    }
}

menu_theme_t theme_get (void) {
    return current_theme;
}

bool theme_is_nextui (void) {
    return current_theme == MENU_THEME_NEXTUI;
}

color_t theme_accent_color (void) {
    return accent_color;
}

const char *theme_trim_sorting_meta (const char *name) {
    const char *p = name;
    while (isdigit((unsigned char) (*p))) {
        p++;
    }
    if (*p != ')') {
        return name;
    }
    p++;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    return p;
}

void theme_display_name (const char *in_name, char *out_name, size_t out_size) {
    char work_name[256];
    char *tmp;

    snprintf(out_name, out_size, "%s", theme_trim_sorting_meta(in_name));

    // remove extension(s), eg. .p8.png
    while ((tmp = strrchr(out_name, '.')) != NULL) {
        int length = strlen(tmp);
        if (length > 2 && length <= 5) {
            tmp[0] = '\0';
        } else {
            break;
        }
    }

    // remove trailing parens (round and square)
    snprintf(work_name, sizeof(work_name), "%s", out_name);
    while ((tmp = strrchr(out_name, '(')) != NULL || (tmp = strrchr(out_name, '[')) != NULL) {
        if (tmp == out_name) {
            break;
        }
        tmp[0] = '\0';
    }

    // make sure we haven't nuked the entire name
    if (out_name[0] == '\0') {
        snprintf(out_name, out_size, "%s", work_name);
    }

    // remove trailing whitespace
    tmp = out_name + strlen(out_name) - 1;
    while (tmp > out_name && isspace((unsigned char) (*tmp))) {
        tmp--;
    }
    tmp[1] = '\0';
}
