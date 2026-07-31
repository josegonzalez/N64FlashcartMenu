#include <libdragon.h>

#include "fonts.h"
#include "ui_components/theme.h"
#include "utils/fs.h"


static rdpq_font_t *nextui_fonts[4];

static const struct {
    menu_font_type_t font_id;
    const char *path;
} nextui_font_files[4] = {
    { FNT_NEXTUI_LARGE, "rom:/menu/fonts/BPreplayBold-32.font64" },
    { FNT_NEXTUI_MEDIUM, "rom:/menu/fonts/BPreplayBold-24.font64" },
    { FNT_NEXTUI_SMALL, "rom:/menu/fonts/BPreplayBold-20.font64" },
    { FNT_NEXTUI_TINY, "rom:/menu/fonts/BPreplayBold-16.font64" },
};

static void register_font_styles (rdpq_font_t *font) {
    rdpq_font_style(font, STL_DEFAULT, &((rdpq_fontstyle_t) { .color = RGBA32(0xFF, 0xFF, 0xFF, 0xFF) }));
    rdpq_font_style(font, STL_GREEN, &((rdpq_fontstyle_t) { .color = RGBA32(0x70, 0xFF, 0x70, 0xFF) }));
    rdpq_font_style(font, STL_BLUE, &((rdpq_fontstyle_t) { .color = RGBA32(0x70, 0xBC, 0xFF, 0xFF) }));
    rdpq_font_style(font, STL_YELLOW, &((rdpq_fontstyle_t) { .color = RGBA32(0xFF, 0xFF, 0x70, 0xFF) }));
    rdpq_font_style(font, STL_ORANGE, &((rdpq_fontstyle_t) { .color = RGBA32(0xFF, 0x99, 0x00, 0xFF) }));
    rdpq_font_style(font, STL_RED, &((rdpq_fontstyle_t) { .color = RGBA32(0xFF, 0x40, 0x40, 0xFF) }));
    rdpq_font_style(font, STL_GRAY, &((rdpq_fontstyle_t) { .color = RGBA32(0xA0, 0xA0, 0xA0, 0xFF) }));
    rdpq_font_style(font, STL_BLACK, &((rdpq_fontstyle_t) { .color = RGBA32(0x00, 0x00, 0x00, 0xFF) }));
}

/**
 * @brief Bake the styles used by the NextUI theme, driven by the palette.
 *
 * Registered only on the NextUI font objects, never on the classic
 * FNT_DEFAULT, so palette colors cannot leak into the classic look.
 */
static void register_nextui_font_styles (rdpq_font_t *font) {
    register_font_styles(font);
    rdpq_font_style(font, STL_DEFAULT, &((rdpq_fontstyle_t) { .color = theme_color(THEME_COLOR_LIST_TEXT) }));
    rdpq_font_style(font, STL_BLACK, &((rdpq_fontstyle_t) { .color = theme_color(THEME_COLOR_LIST_TEXT_SELECTED) }));
    rdpq_font_style(font, STL_NEXTUI_GLYPH, &((rdpq_fontstyle_t) { .color = theme_color(THEME_COLOR_ACCENT2) }));
    rdpq_font_style(font, STL_NEXTUI_HINT, &((rdpq_fontstyle_t) { .color = theme_color(THEME_COLOR_HINT) }));
    rdpq_font_style(font, STL_NEXTUI_ACCENT, &((rdpq_fontstyle_t) { .color = theme_color(THEME_COLOR_ACCENT) }));
}

static void load_default_font (char *custom_font_path) {
    char *font_path = "rom:/menu/fonts/Firple-Bold.font64";

    if (custom_font_path != NULL && strlen(custom_font_path) > 0) {
        // Only check file_exists if custom_font_path is a valid filesystem path (not rom:/)
        if (strncmp(custom_font_path, "rom:/", 5) != 0 && file_exists(custom_font_path)) {
            font_path = custom_font_path;
        }
    }

    rdpq_font_t *default_font = rdpq_font_load(font_path);

    register_font_styles(default_font);

    rdpq_text_register_font(FNT_DEFAULT, default_font);
}


void fonts_init (char *custom_font_path) {
    load_default_font(custom_font_path);
}

void fonts_theme_load (void) {
    for (int i = 0; i < 4; i++) {
        if (nextui_fonts[i]) {
            continue;
        }
        nextui_fonts[i] = rdpq_font_load((char *) (nextui_font_files[i].path));
        register_nextui_font_styles(nextui_fonts[i]);
        rdpq_text_register_font(nextui_font_files[i].font_id, nextui_fonts[i]);
    }
}

void fonts_theme_refresh_styles (void) {
    for (int i = 0; i < 4; i++) {
        if (nextui_fonts[i]) {
            register_nextui_font_styles(nextui_fonts[i]);
        }
    }
}

void fonts_theme_unload (void) {
    for (int i = 0; i < 4; i++) {
        if (!nextui_fonts[i]) {
            continue;
        }
        rdpq_text_unregister_font(nextui_font_files[i].font_id);
        rdpq_font_free(nextui_fonts[i]);
        nextui_fonts[i] = NULL;
    }
}
