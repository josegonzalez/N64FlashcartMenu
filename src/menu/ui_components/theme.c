#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "theme.h"

#define THEME_NAME_NEXTUI       "nextui"

// NextUI stock palette, used when a configured color fails to parse.
static const char *stock_colors[THEME_COLOR_COUNT] = {
    "FFFFFF", "9B2257", "1E2329", "FFFFFF", "000000", "FFFFFF", "000000",
};

static menu_theme_t current_theme = MENU_THEME_CLASSIC;
static color_t theme_colors[THEME_COLOR_COUNT];

static int parse_hex_digit (char c) {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return -1;
}

bool theme_parse_hex_color (const char *hex, color_t *out) {
    if (!hex) {
        return false;
    }
    if (hex[0] == '#') {
        hex += 1;
    } else if (hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) {
        hex += 2;
    }

    size_t length = strlen(hex);
    if (length != 6 && length != 8) {
        return false;
    }

    // An 8 digit value carries an alpha byte; the theme always tints
    // opaquely, so it is parsed for validity and dropped.
    uint8_t channels[4];
    for (size_t i = 0; i < (length / 2); i++) {
        int high = parse_hex_digit(hex[i * 2]);
        int low = parse_hex_digit(hex[(i * 2) + 1]);
        if (high < 0 || low < 0) {
            return false;
        }
        channels[i] = (high << 4) | low;
    }

    *out = RGBA32(channels[0], channels[1], channels[2], 0xFF);
    return true;
}

static bool title_pill_enabled = false;

bool theme_title_pill (void) {
    return title_pill_enabled;
}

void theme_init (settings_t *settings) {
    current_theme = MENU_THEME_CLASSIC;
    if (settings->theme && strcmp(settings->theme, THEME_NAME_NEXTUI) == 0) {
        current_theme = MENU_THEME_NEXTUI;
    }

    for (int i = 0; i < THEME_COLOR_COUNT; i++) {
        if (!theme_parse_hex_color(settings->theme_color[i], &theme_colors[i])) {
            theme_parse_hex_color(stock_colors[i], &theme_colors[i]);
        }
    }

    title_pill_enabled = settings->theme_title_pill;
}

menu_theme_t theme_get (void) {
    return current_theme;
}

bool theme_is_nextui (void) {
    return current_theme == MENU_THEME_NEXTUI;
}

color_t theme_accent_color (void) {
    return theme_colors[THEME_COLOR_ACCENT];
}

color_t theme_color (theme_color_slot_t slot) {
    return theme_colors[slot];
}

const char *theme_color_default (theme_color_slot_t slot) {
    return stock_colors[slot];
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
