/**
 * @file nextui.c
 * @brief NextUI theme drawing primitives (stadium pills, button glyphs, hint groups)
 * @ingroup ui_components
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../ui_components.h"
#include "../fonts.h"
#include "constants.h"
#include "theme.h"

static sprite_t *pill_cap_60;
static sprite_t *pill_cap_40;
static sprite_t *btn_circle_40;
static sprite_t *panel_corner_16;

static void sprites_load (void) {
    if (pill_cap_60) {
        return;
    }
    pill_cap_60 = sprite_load("rom:/menu/sprites/pill_cap_60.sprite");
    pill_cap_40 = sprite_load("rom:/menu/sprites/pill_cap_40.sprite");
    btn_circle_40 = sprite_load("rom:/menu/sprites/btn_circle_40.sprite");
    panel_corner_16 = sprite_load("rom:/menu/sprites/panel_corner_16.sprite");
}

void ui_components_nextui_free (void) {
    if (!pill_cap_60) {
        return;
    }
    sprite_free(pill_cap_60);
    sprite_free(pill_cap_40);
    sprite_free(btn_circle_40);
    pill_cap_60 = NULL;
    pill_cap_40 = NULL;
    btn_circle_40 = NULL;
}

static void tinted_blit_mode (color_t color) {
    rdpq_set_mode_standard();
    // Output the prim color directly and take only alpha from the texture:
    // multiplying TEX*PRIM loses a quantization step, which makes the pill
    // caps visibly darker than the flat-filled body.
    rdpq_mode_combiner(RDPQ_COMBINER1((ZERO, ZERO, ZERO, PRIM), (TEX0, ZERO, PRIM, ZERO)));
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_set_prim_color(color);
}

void ui_components_nextui_pill_draw (float x, float y, float w, float h, color_t color) {
    sprites_load();

    sprite_t *cap = (h >= 50) ? pill_cap_60 : pill_cap_40;
    float cap_w = cap->width;
    float cap_h = cap->height;
    float scale = h / cap_h;
    float cap_draw_w = cap_w * scale;

    if (w < (cap_draw_w * 2)) {
        w = cap_draw_w * 2;
    }

    rdpq_mode_push();
        tinted_blit_mode(color);
        rdpq_sprite_blit(cap, x, y, &(rdpq_blitparms_t) { .scale_x = scale, .scale_y = scale });
        rdpq_sprite_blit(cap, x + w - cap_draw_w, y, &(rdpq_blitparms_t) { .flip_x = true, .scale_x = scale, .scale_y = scale });
        if (w > (cap_draw_w * 2)) {
            // Stretch the innermost (fully opaque) cap column across the
            // center so the body goes through the exact same texture and
            // blend pipeline as the caps; a flat fill rounds the color
            // differently and makes the caps look translucent by contrast.
            rdpq_sprite_blit(cap, x + cap_draw_w, y, &(rdpq_blitparms_t) {
                .s0 = cap_w - 1,
                .width = 1,
                .scale_x = w - (cap_draw_w * 2),
                .scale_y = scale,
            });
        }
    rdpq_mode_pop();
}

void ui_components_nextui_tinted_sprite_draw (sprite_t *sprite, float x, float y, float scale, color_t color) {
    rdpq_mode_push();
        // Plain modulate (TEX * PRIM) instead of the pill combiner: the
        // constant-color program renders these icon sprites black on real
        // hardware even though emulators draw it correctly. Icon art is pure
        // white, so modulate outputs exactly the tint color, and the pill
        // cap/body quantization concern does not apply here.
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, ZERO, PRIM, ZERO), (TEX0, ZERO, PRIM, ZERO)));
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        rdpq_set_prim_color(color);
        rdpq_sprite_blit(sprite, x, y, &(rdpq_blitparms_t) { .scale_x = scale, .scale_y = scale });
    rdpq_mode_pop();
}

float ui_components_nextui_text_width (menu_font_type_t font, const char *text) {
    if (!text || !text[0]) {
        return 0;
    }

    int nbytes = strlen(text);
    rdpq_paragraph_t *paragraph = rdpq_paragraph_build(&(rdpq_textparms_t) {
        .wrap = WRAP_NONE,
    }, font, text, &nbytes);

    float width = paragraph->bbox.x1 - paragraph->bbox.x0;
    rdpq_paragraph_free(paragraph);

    return width;
}

void ui_components_nextui_pill_text_draw (menu_font_type_t font, menu_font_style_t style, float x, float y, float w, float h, rdpq_align_t align, const char *text) {
    // A width of 0 disables horizontal bounding: the caller already sized the
    // box to the text, so no truncation should happen.
    rdpq_text_print(&(rdpq_textparms_t) {
        .style_id = style,
        .width = w,
        .height = h,
        .align = align,
        .valign = VALIGN_CENTER,
        .wrap = (w > 0) ? WRAP_ELLIPSES : WRAP_NONE,
    }, font, x, y, text);
}

void ui_components_nextui_button_glyph_draw (float x, float y, const char *button) {
    sprites_load();

    // Glyph text draws unbounded (width 0) and manually centered: a text box
    // sized to the glyph is too tight for the wrap machinery and drops the
    // text entirely. The full row height keeps the vertical center aligned
    // with the circle / mini pill.
    if (strlen(button) > 1) {
        float text_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, button);
        float pill_w = text_w + (NEXTUI_BUTTON_PADDING * 2);
        float pill_y = y + ((NEXTUI_PILL_HEIGHT - NEXTUI_BUTTON_SIZE) / 2);
        ui_components_nextui_pill_draw(x, pill_y, pill_w, NEXTUI_BUTTON_SIZE, theme_color(THEME_COLOR_MAIN));
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_NEXTUI_GLYPH, x + ((pill_w - text_w) / 2), y, 0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, button);
        return;
    }

    float circle_y = y + ((NEXTUI_PILL_HEIGHT - NEXTUI_BUTTON_SIZE) / 2);
    float circle_scale = (float) (NEXTUI_BUTTON_SIZE) / btn_circle_40->width;

    rdpq_mode_push();
        tinted_blit_mode(theme_color(THEME_COLOR_MAIN));
        rdpq_sprite_blit(btn_circle_40, x, circle_y, &(rdpq_blitparms_t) { .scale_x = circle_scale, .scale_y = circle_scale });
    rdpq_mode_pop();

    float letter_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, button);
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_NEXTUI_GLYPH, x + ((NEXTUI_BUTTON_SIZE - letter_w) / 2), y, 0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, button);
}

static float button_glyph_width (const char *button) {
    if (strlen(button) > 1) {
        return ui_components_nextui_text_width(FNT_NEXTUI_SMALL, button) + (NEXTUI_BUTTON_PADDING * 2);
    }
    return NEXTUI_BUTTON_SIZE;
}

/** @brief Width of a single hint pill (button glyph plus optional label). */
static float hint_pill_width (const ui_components_nextui_hint_t *hint) {
    float width = NEXTUI_BUTTON_MARGIN + button_glyph_width(hint->button);
    if (hint->label && hint->label[0]) {
        width += NEXTUI_BUTTON_MARGIN;
        width += ui_components_nextui_text_width(FNT_NEXTUI_SMALL, hint->label);
    }
    return width + NEXTUI_BUTTON_PADDING;
}

#define HINT_GROUP_GAP (8)

static float hint_group_width (const ui_components_nextui_hint_t *hints, int count) {
    float total = 0;
    for (int i = 0; i < count; i++) {
        total += hint_pill_width(&hints[i]);
        if (i < (count - 1)) {
            total += HINT_GROUP_GAP;
        }
    }
    return total;
}

/** @brief Draw hint pills left to right from x, a small gap apart. */
static void hint_row_draw (float x, float y, const ui_components_nextui_hint_t *hints, int count) {
    for (int i = 0; i < count; i++) {
        float width = hint_pill_width(&hints[i]);
        ui_components_nextui_pill_draw(x, y, width, NEXTUI_PILL_HEIGHT, theme_accent_color());

        float cursor = x + NEXTUI_BUTTON_MARGIN;
        ui_components_nextui_button_glyph_draw(cursor, y, hints[i].button);
        cursor += button_glyph_width(hints[i].button);
        if (hints[i].label && hints[i].label[0]) {
            cursor += NEXTUI_BUTTON_MARGIN;
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_NEXTUI_HINT, cursor, y, 0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, hints[i].label);
        }

        x += width + HINT_GROUP_GAP;
    }
}

static float hint_group_draw_at (bool align_right, float y, const ui_components_nextui_hint_t *hints, int count) {
    // Each hint gets its own pill; the group is anchored collectively to the
    // chosen edge.
    float total = hint_group_width(hints, count);
    hint_row_draw(align_right ? (VISIBLE_AREA_X1 - total) : NEXTUI_LIST_X, y, hints, count);
    return total;
}

float ui_components_nextui_hint_group_draw (bool align_right, const ui_components_nextui_hint_t *hints, int count) {
    return hint_group_draw_at(align_right, NEXTUI_HINT_Y, hints, count);
}

float ui_components_nextui_hint_group_draw_top (bool align_right, const ui_components_nextui_hint_t *hints, int count) {
    return hint_group_draw_at(align_right, VISIBLE_AREA_Y0, hints, count);
}

float ui_components_nextui_title_draw (float max_width, const char *text) {
    if (max_width <= 0) {
        max_width = VISIBLE_AREA_WIDTH;
    }

    // The optional pill is NextUI's Game Switcher title treatment: an
    // accent-filled pill with hint-colored 20px text, matching the hint
    // chrome. The text box shrinks by the pill padding so the pill never
    // grows past the caller's cap.
    if (theme_title_pill()) {
        float text_max = max_width - (NEXTUI_BUTTON_PADDING * 2);
        float text_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, text);
        bool clamped = (text_w > text_max);
        if (clamped) {
            text_w = text_max;
        }
        ui_components_nextui_pill_draw(NEXTUI_LIST_X, VISIBLE_AREA_Y0,
            text_w + (NEXTUI_BUTTON_PADDING * 2), NEXTUI_PILL_HEIGHT, theme_accent_color());
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_NEXTUI_HINT,
            NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, VISIBLE_AREA_Y0,
            clamped ? text_max : 0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, text);
        return text_w + (NEXTUI_BUTTON_PADDING * 2);
    }

    // Bare titles use the hint slot: NextUI's color for all text drawn
    // directly on the background, so every palette keeps them readable.
    // The 32px face needs vertical slack: a box the height of the 40px hint
    // pills drops the text entirely (the paragraph bbox exceeds the box), so
    // the box gets extra height and a nudge to center against the pills.
    rdpq_text_printn(&(rdpq_textparms_t) {
        .style_id = STL_NEXTUI_HINT,
        .width = max_width,
        .height = NEXTUI_PILL_HEIGHT + 16,
        .align = ALIGN_LEFT,
        .valign = VALIGN_CENTER,
        .wrap = WRAP_ELLIPSES,
    }, FNT_NEXTUI_LARGE, NEXTUI_LIST_X, VISIBLE_AREA_Y0 - 8, text, strlen(text));

    float text_w = ui_components_nextui_text_width(FNT_NEXTUI_LARGE, text);
    if (text_w > max_width) {
        text_w = max_width;
    }
    return text_w;
}

float ui_components_nextui_tabs_draw (const char **labels, int count, int selected, float y) {
    float x = NEXTUI_LIST_X;
    for (int i = 0; i < count; i++) {
        float pill_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, labels[i]) + (NEXTUI_BUTTON_PADDING * 2);
        if (i == selected) {
            ui_components_nextui_pill_draw(x, y, pill_w, NEXTUI_PILL_HEIGHT, theme_accent_color());
        }
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, (i == selected) ? STL_NEXTUI_HINT : STL_GRAY,
            x + NEXTUI_BUTTON_PADDING, y, 0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, labels[i]);
        x += pill_w;
    }

    // The NextUI font has no arrow glyphs; spell the switch buttons out.
    const char *cue = "Left / Right";
    float cue_w = ui_components_nextui_text_width(FNT_NEXTUI_TINY, cue);
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_GRAY,
        VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - cue_w, y, 0, NEXTUI_PILL_HEIGHT, ALIGN_LEFT, cue);

    return y + NEXTUI_PILL_HEIGHT;
}

void ui_components_nextui_list_row_draw (float y, float h, const char *label, const char *value, bool selected) {
    float label_x = NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING;
    if (selected) {
        ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, VISIBLE_AREA_WIDTH, h, theme_accent_color());
        float label_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, label);
        ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, label_w + (NEXTUI_BUTTON_PADDING * 2), h, theme_color(THEME_COLOR_MAIN));
    }
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, selected ? STL_BLACK : STL_DEFAULT,
        label_x, y, 0, h, ALIGN_LEFT, label);

    if (value && value[0]) {
        float value_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, value);
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, selected ? STL_DEFAULT : STL_GRAY,
            VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - value_w, y, 0, h, ALIGN_LEFT, value);
    }
}

static void body_text_vdraw (float y, menu_font_type_t font, char *fmt, va_list va) {
    char buffer[1024];
    size_t nbytes = sizeof(buffer);
    char *formatted = vasnprintf(buffer, &nbytes, fmt, va);

    float x = NEXTUI_LIST_X + NEXTUI_BUTTON_MARGIN;

    rdpq_text_printn(
        &(rdpq_textparms_t) {
            .style_id = STL_DEFAULT,
            .width = VISIBLE_AREA_WIDTH - (NEXTUI_BUTTON_MARGIN * 2),
            .height = NEXTUI_HINT_Y - y - NEXTUI_BUTTON_MARGIN,
            .align = ALIGN_LEFT,
            .valign = VALIGN_TOP,
            .wrap = WRAP_WORD,
        },
        font,
        x,
        y,
        formatted,
        nbytes
    );

    if (formatted != buffer) {
        free(formatted);
    }
}

void ui_components_nextui_body_text_draw (menu_font_type_t font, char *fmt, ...) {
    va_list va;
    va_start(va, fmt);
    body_text_vdraw(VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + (NEXTUI_BUTTON_MARGIN * 2), font, fmt, va);
    va_end(va);
}

void ui_components_nextui_body_text_draw_at (float y, menu_font_type_t font, char *fmt, ...) {
    va_list va;
    va_start(va, fmt);
    body_text_vdraw(y, font, fmt, va);
    va_end(va);
}

void ui_components_nextui_row_draw (float y, const char *label, const char *value, float right_edge) {
    ui_components_nextui_pill_text_draw(
        FNT_NEXTUI_SMALL, STL_DEFAULT,
        NEXTUI_LIST_X + NEXTUI_BUTTON_MARGIN, y, 0, 30,
        ALIGN_LEFT, label
    );
    float value_width = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, value);
    ui_components_nextui_pill_text_draw(
        FNT_NEXTUI_SMALL, STL_GRAY,
        right_edge - value_width, y, 0, 30,
        ALIGN_LEFT, value
    );
}

static char marquee_text[256] = "";
static float marquee_offset = 0;
static int marquee_hold = 0;

void ui_components_nextui_marquee_text_draw (menu_font_type_t font, menu_font_style_t style, float x, float y, float w, float h, const char *text) {
    float text_width = ui_components_nextui_text_width(font, text);
    if (text_width <= w) {
        ui_components_nextui_pill_text_draw(font, style, x, y, 0, h, ALIGN_LEFT, text);
        return;
    }

    // NextUI-style marquee: hold, scroll left to the end, hold, restart.
    if (strncmp(marquee_text, text, sizeof(marquee_text) - 1) != 0) {
        snprintf(marquee_text, sizeof(marquee_text), "%s", text);
        marquee_offset = 0;
        marquee_hold = 45;
    }

    float max_offset = text_width - w;
    if (marquee_hold > 0) {
        marquee_hold--;
    } else if (marquee_offset < max_offset) {
        marquee_offset += 2;
        if (marquee_offset >= max_offset) {
            marquee_offset = max_offset;
            marquee_hold = 45;
        }
    } else {
        marquee_offset = 0;
        marquee_hold = 45;
    }

    rdpq_set_scissor(x, y, x + w, y + h);
    ui_components_nextui_pill_text_draw(font, style, x - marquee_offset, y, 0, h, ALIGN_LEFT, text);
    rdpq_set_scissor(0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT);
}

void ui_components_nextui_panel_draw (float x0, float y0, float x1, float y1, color_t color) {
    sprites_load();

    float r = panel_corner_16->width;

    rdpq_mode_push();
        tinted_blit_mode(color);
        rdpq_sprite_blit(panel_corner_16, x0, y0, &(rdpq_blitparms_t) {});
        rdpq_sprite_blit(panel_corner_16, x1 - r, y0, &(rdpq_blitparms_t) { .flip_x = true });
        rdpq_sprite_blit(panel_corner_16, x0, y1 - r, &(rdpq_blitparms_t) { .flip_y = true });
        rdpq_sprite_blit(panel_corner_16, x1 - r, y1 - r, &(rdpq_blitparms_t) { .flip_x = true, .flip_y = true });
        // Fill the remaining area by stretching the corner sprite's fully
        // opaque inner pixel, keeping every panel pixel in the same pipeline.
        rdpq_blitparms_t fill = { .s0 = r - 1, .t0 = r - 1, .width = 1, .height = 1 };
        fill.scale_x = (x1 - x0) - (r * 2); fill.scale_y = r;
        if (fill.scale_x > 0) {
            rdpq_sprite_blit(panel_corner_16, x0 + r, y0, &fill);
            rdpq_sprite_blit(panel_corner_16, x0 + r, y1 - r, &fill);
        }
        fill.scale_x = (x1 - x0); fill.scale_y = (y1 - y0) - (r * 2);
        if (fill.scale_y > 0) {
            rdpq_sprite_blit(panel_corner_16, x0, y0 + r, &fill);
        }
    rdpq_mode_pop();
}

#define NEXTUI_DIALOG_MAX_HINTS (4)
#define NEXTUI_DIALOG_TEXT_WIDTH (420)
#define NEXTUI_DIALOG_PADDING (24)
#define NEXTUI_DIALOG_LABEL_LENGTH (16)

typedef struct {
    ui_components_nextui_hint_t hints[NEXTUI_DIALOG_MAX_HINTS];
    char buttons[NEXTUI_DIALOG_MAX_HINTS][8];
    char labels[NEXTUI_DIALOG_MAX_HINTS][NEXTUI_DIALOG_LABEL_LENGTH];
    int count;
} dialog_hints_t;

static bool dialog_hint_add (dialog_hints_t *h, const char *button, const char *label) {
    if (h->count >= NEXTUI_DIALOG_MAX_HINTS) {
        return false;
    }
    // "L|Z" reads as the Z pill, like every other NextUI hint.
    snprintf(h->buttons[h->count], sizeof(h->buttons[0]), "%s", (strcmp(button, "L|Z") == 0) ? "Z" : button);
    size_t n = 0;
    for (; label[n] && n < sizeof(h->labels[0]) - 1; n++) {
        char c = label[n];
        h->labels[h->count][n] = (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c;
    }
    h->labels[h->count][n] = '\0';
    h->hints[h->count] = (ui_components_nextui_hint_t) { h->buttons[h->count], h->labels[h->count] };
    h->count++;
    return true;
}

static bool dialog_button_valid (const char *b) {
    return !strcmp(b, "A") || !strcmp(b, "B") || !strcmp(b, "R") || !strcmp(b, "Z") ||
           !strcmp(b, "L|Z") || !strcmp(b, "START");
}

/**
 * @brief Parse one answer line ("A: Yes  B: No", "Press A to continue.") into hints.
 * @return false (leaving h untouched) when the line is ordinary message text.
 */
static bool dialog_parse_answer_line (const char *line, dialog_hints_t *h) {
    dialog_hints_t parsed = { .count = 0 };
    char copy[128];
    snprintf(copy, sizeof(copy), "%s", line);

    char *word = NULL;
    char button[8];
    char action[16];
    if (sscanf(copy, "Press %7s to %15s", button, action) == 2) {
        size_t len = strlen(action);
        while (len > 0 && (action[len - 1] == '.' || action[len - 1] == '!')) {
            action[--len] = '\0';
        }
        if (!dialog_button_valid(button)) {
            return false;
        }
        dialog_hint_add(&parsed, button, !strcmp(action, "return") ? "close" : action);
    } else {
        // Pairs of "<button>: <word>", separated by spaces or commas.
        char *save = NULL;
        for (char *tok = strtok_r(copy, " ,", &save); tok; tok = strtok_r(NULL, " ,", &save)) {
            size_t len = strlen(tok);
            if (!word && len > 1 && tok[len - 1] == ':') {
                tok[len - 1] = '\0';
                if (!dialog_button_valid(tok)) {
                    return false;
                }
                word = tok;
            } else if (word) {
                dialog_hint_add(&parsed, word, tok);
                word = NULL;
            } else {
                return false;
            }
        }
        if (word || parsed.count == 0) {
            return false;
        }
    }

    for (int i = 0; i < parsed.count; i++) {
        dialog_hint_add(h, parsed.buttons[i], parsed.labels[i]);
    }
    return true;
}

void ui_components_nextui_messagebox_draw (const char *text, size_t length) {
    // Copy the formatted text, dropping embedded NULs (a "%c" of 0 in
    // upstream's format strings) that the classic renderer shows as nothing.
    char body[768];
    size_t used = 0;
    for (size_t i = 0; i < length; i++) {
        if (text[i] != '\0' && used < sizeof(body) - 1) {
            body[used++] = text[i];
        }
    }
    body[used] = '\0';

    // Split off trailing answer lines; what remains is the message.
    dialog_hints_t answers = { .count = 0 };
    while (true) {
        size_t len = strlen(body);
        while (len > 0 && (body[len - 1] == '\n' || body[len - 1] == ' ')) {
            body[--len] = '\0';
        }
        char *line = strrchr(body, '\n');
        char *start = line ? line + 1 : body;
        while (*start == ' ' || *start == '\t') {
            start++;
        }
        dialog_hints_t line_hints = { .count = 0 };
        if (!*start || !dialog_parse_answer_line(start, &line_hints)) {
            break;
        }
        // Earlier lines' answers come first.
        dialog_hints_t merged = { .count = 0 };
        for (int i = 0; i < line_hints.count; i++) dialog_hint_add(&merged, line_hints.buttons[i], line_hints.labels[i]);
        for (int i = 0; i < answers.count; i++) dialog_hint_add(&merged, answers.buttons[i], answers.labels[i]);
        answers = merged;
        for (int i = 0; i < answers.count; i++) {
            answers.hints[i] = (ui_components_nextui_hint_t) { answers.buttons[i], answers.labels[i] };
        }
        if (!line) {
            body[0] = '\0';
            break;
        }
        *line = '\0';
    }

    // NextUI order: B (back) first, A (confirm) last.
    dialog_hints_t ordered = { .count = 0 };
    for (int pass = 0; pass < 3; pass++) {
        for (int i = 0; i < answers.count; i++) {
            bool is_b = !strcmp(answers.buttons[i], "B");
            bool is_a = !strcmp(answers.buttons[i], "A");
            if ((pass == 0 && is_b) || (pass == 1 && !is_a && !is_b) || (pass == 2 && is_a)) {
                dialog_hint_add(&ordered, answers.buttons[i], answers.labels[i]);
            }
        }
    }

    int body_nbytes = strlen(body);
    rdpq_paragraph_t *paragraph = rdpq_paragraph_build(&(rdpq_textparms_t) {
        .width = NEXTUI_DIALOG_TEXT_WIDTH,
        .height = VISIBLE_AREA_HEIGHT,
        .align = ALIGN_CENTER,
        .wrap = WRAP_WORD,
    }, FNT_NEXTUI_TINY, body, &body_nbytes);

    float text_h = paragraph ? (paragraph->bbox.y1 - paragraph->bbox.y0) : 0;
    float text_w = paragraph ? (paragraph->bbox.x1 - paragraph->bbox.x0) : 0;
    float hints_w = ordered.count ? hint_group_width(ordered.hints, ordered.count) : 0;
    float inner_w = (text_w > hints_w) ? text_w : hints_w;
    float inner_h = text_h + (ordered.count ? (NEXTUI_DIALOG_PADDING + NEXTUI_PILL_HEIGHT) : 0);

    float x0 = DISPLAY_CENTER_X - (inner_w / 2) - NEXTUI_DIALOG_PADDING;
    float y0 = DISPLAY_CENTER_Y - (inner_h / 2) - NEXTUI_DIALOG_PADDING;
    float x1 = DISPLAY_CENTER_X + (inner_w / 2) + NEXTUI_DIALOG_PADDING;
    float y1 = DISPLAY_CENTER_Y + (inner_h / 2) + NEXTUI_DIALOG_PADDING;
    ui_components_nextui_panel_draw(x0, y0, x1, y1, RGBA32(0x2A, 0x2A, 0x2A, 0xFF));

    if (paragraph) {
        // The paragraph is centered within its box; render the box centered.
        rdpq_paragraph_render(paragraph, DISPLAY_CENTER_X - (NEXTUI_DIALOG_TEXT_WIDTH / 2),
            y0 + NEXTUI_DIALOG_PADDING - paragraph->bbox.y0);
        rdpq_paragraph_free(paragraph);
    }
    if (ordered.count) {
        hint_row_draw(DISPLAY_CENTER_X - (hints_w / 2), y1 - NEXTUI_DIALOG_PADDING - NEXTUI_PILL_HEIGHT, ordered.hints, ordered.count);
    }
}
