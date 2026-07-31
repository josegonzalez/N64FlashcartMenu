#include "../bookkeeping.h"
#include "../cart_load.h"
#include "../datel_codes.h"
#include "../rom_info.h"
#include "../sound.h"
#include "boot/boot.h"
#include "utils/fs.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"
#include <string.h>

static bool show_extra_info_message = false;
static bool show_advanced_info_message = false;
static bool show_expansion_pak_warning = false;
static component_boxart_t *boxart;
static char *rom_filename = NULL;

static int16_t current_metadata_image_index = 0;
static const file_image_type_t metadata_image_filename_cache[] = {
    IMAGE_BOXART_FRONT,
    IMAGE_BOXART_BACK,
    IMAGE_BOXART_LEFT,
    IMAGE_BOXART_RIGHT,
    IMAGE_BOXART_TOP,
    IMAGE_BOXART_BOTTOM,
    IMAGE_GAMEPAK_FRONT,
    IMAGE_GAMEPAK_BACK
};
static const uint16_t metadata_image_filename_cache_length = sizeof(metadata_image_filename_cache) / sizeof(metadata_image_filename_cache[0]);
static bool metadata_image_available[sizeof(metadata_image_filename_cache) / sizeof(metadata_image_filename_cache[0])] = {false};
static bool metadata_images_scanned = false;

/**
 * @brief Assert (dev builds only) that a rect stays inside the load screen's
 *        32px overscan-safe area: x 32..608, y 32..448.
 */
#ifdef DEV_LAYOUT_ASSERT
#define LOAD_LAYOUT_ASSERT(x0, y0, x1, y1) assert((x0) >= NEXTUI_LOAD_MARGIN && (y0) >= NEXTUI_LOAD_MARGIN && \
    (x1) <= (DISPLAY_WIDTH - NEXTUI_LOAD_MARGIN) && (y1) <= (DISPLAY_HEIGHT - NEXTUI_LOAD_MARGIN))
#else
#define LOAD_LAYOUT_ASSERT(x0, y0, x1, y1)
#endif

// Ledger icons, in ledger row order; the cartridge outline is the no-art
// placeholder. Loaded lazily and cached for the menu's lifetime (same
// pattern as the browser folder icon).
enum {
    LOAD_ICON_PLAYERS,
    LOAD_ICON_SAVE,
    LOAD_ICON_REGION,
    LOAD_ICON_EXPANSION,
    LOAD_ICON_RUMBLE,
    LOAD_ICON_TPAK,
    LOAD_ICON_CHEATS,
    LOAD_ICON_PATCHES,
    LOAD_ICON_COUNT,
};

static sprite_t *load_icons[LOAD_ICON_COUNT];
static sprite_t *load_icon_gamepak;

static void load_icons_load (void) {
    static const char *files[LOAD_ICON_COUNT] = {
        "rom:/icon_players.sprite",
        "rom:/icon_save.sprite",
        "rom:/icon_region.sprite",
        "rom:/icon_expansion.sprite",
        "rom:/icon_rumble.sprite",
        "rom:/icon_tpak.sprite",
        "rom:/icon_cheats.sprite",
        "rom:/icon_patches.sprite",
    };
    if (load_icons[0]) {
        return;
    }
    for (int i = 0; i < LOAD_ICON_COUNT; i++) {
        load_icons[i] = sprite_load(files[i]);
    }
    load_icon_gamepak = sprite_load("rom:/icon_gamepak.sprite");
}

static int metadata_image_count (void) {
    int count = 0;
    for (uint16_t i = 0; i < metadata_image_filename_cache_length; i++) {
        if (metadata_image_available[i]) {
            count++;
        }
    }
    return count;
}

/** @brief Whether a metadata.ini string is present and not the parser default. */
static bool meta_string_set (const char *value) {
    return value && value[0] && (strcmp(value, "Not specified") != 0);
}

// metadata.ini values win over the compiled-in game database.
static const char *effective_developer (menu_t *menu) {
    if (meta_string_set(menu->load.rom_info.meta.author)) {
        return menu->load.rom_info.meta.author;
    }
    return menu->load.rom_info.db.developer;
}

static const char *effective_publisher (menu_t *menu) {
    if (meta_string_set(menu->load.rom_info.meta.publisher)) {
        return menu->load.rom_info.meta.publisher;
    }
    return menu->load.rom_info.db.publisher;
}

static int effective_players (menu_t *menu) {
    // Upstream defaults meta.num_players to 1, so treat 1 as unspecified and
    // let the compiled-in game database supply a better value when it has one.
    if (menu->load.rom_info.meta.num_players > 1) {
        return menu->load.rom_info.meta.num_players;
    }
    if (menu->load.rom_info.db.players > 0) {
        return menu->load.rom_info.db.players;
    }
    return menu->load.rom_info.meta.num_players;
}

/** @brief One hero definition row: gray label left, value right-aligned to the description column. */
static void hero_row_draw (float y, const char *label, const char *value) {
    bool known = (value && value[0]);
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_GRAY,
        NEXTUI_LOAD_MARGIN, y, 0, NEXTUI_LOAD_LEDGER_ROW_H, ALIGN_LEFT, label);
    const char *shown = known ? value : "-";
    float value_w = ui_components_nextui_text_width(FNT_NEXTUI_TINY, shown);
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, known ? STL_DEFAULT : STL_GRAY,
        NEXTUI_LOAD_MARGIN + NEXTUI_LOAD_DESC_W - value_w, y, 0, NEXTUI_LOAD_LEDGER_ROW_H, ALIGN_LEFT, shown);
}

static void scan_metadata_images(menu_t *menu) {
    if (metadata_images_scanned) {
        return;
    }

    path_t *path = path_init(menu->storage_prefix, "menu/metadata"); // should be METADATA_BASE_DIRECTORY
    char game_code_path[50];

    if (menu->load.rom_info.game_code[1] == 'E' && menu->load.rom_info.game_code[2] == 'D') {
        // This is using a homebrew ROM ID, use the title for the file name instead.
        // Create a null-terminated copy of the title for safe string operations
        char safe_title[21];  // 20 chars + null terminator
        memcpy(safe_title, menu->load.rom_info.title, 20);
        safe_title[20] = '\0';
        
        snprintf(game_code_path, sizeof(game_code_path), "homebrew/%s", safe_title); // should be HOMEBREW_ID_SUBDIRECTORY
        path_push(path, game_code_path);
    }
    else {
        snprintf(game_code_path, sizeof(game_code_path), "%c/%c/%c/%c",
            menu->load.rom_info.game_code[0],
            menu->load.rom_info.game_code[1],
            menu->load.rom_info.game_code[2],
            menu->load.rom_info.game_code[3]);
        path_push(path, game_code_path);

        if (!directory_exists(path_get(path))) { // Allow boxart to not specify the region code.
            path_pop(path);
        }
    }

    bool dir_exists = directory_exists(path_get(path));

    if (dir_exists) {
        // Filenames array matches metadata_image_filename_cache order for indexed access
        // Note: This mapping is also present in boxart.c but duplicated here
        // for efficient scanning without calling into the component layer
        char *filenames[] = {
            "boxart_front.png",
            "boxart_back.png",
            "boxart_left.png",
            "boxart_right.png",
            "boxart_top.png",
            "boxart_bottom.png",
            "gamepak_front.png",
            "gamepak_back.png"
        };

        for (uint16_t i = 0; i < metadata_image_filename_cache_length; i++) {
            path_push(path, filenames[i]);
            metadata_image_available[i] = file_exists(path_get(path));
            path_pop(path);
        }
    } else {
        // No directory exists, mark all images as unavailable
        for (uint16_t i = 0; i < metadata_image_filename_cache_length; i++) {
            metadata_image_available[i] = false;
        }
    }

    debugf("Metadata: Scanned metadata for ROM ID %s. \n", game_code_path);

    path_free(path);
    metadata_images_scanned = true;
}

static const char *format_rom_description(menu_t *menu) {
    const char *rom_description = NULL;

    if (menu->load.rom_info.meta.short_description != NULL && strlen(menu->load.rom_info.meta.short_description) > 0) {
        rom_description = menu->load.rom_info.meta.short_description;
    } else if (theme_is_nextui() && menu->load.rom_info.db.description != NULL) {
        // The game database fallback is NextUI-only so the classic look
        // stays exactly as it was.
        rom_description = menu->load.rom_info.db.description;
    }

    return rom_description ? rom_description : "No description available.";
}

/** @brief One ledger row: tinted icon, label, right-aligned value. */
static void load_ledger_row_draw (float col_x, float y, sprite_t *icon, const char *label, const char *value, bool dimmed) {
    LOAD_LAYOUT_ASSERT(col_x, y, col_x + NEXTUI_LOAD_LEDGER_COL_W, y + NEXTUI_LOAD_LEDGER_ROW_H);

    // Informational icons take the hint tint, like NextUI's status icons;
    // the accent slot is a shape fill and can vanish against the background.
    color_t tint = dimmed ? NEXTUI_MUTED_COLOR : theme_color(THEME_COLOR_HINT);
    menu_font_style_t style = dimmed ? STL_GRAY : STL_DEFAULT;

    if (icon) {
        ui_components_nextui_tinted_sprite_draw(icon, col_x, y, 1.0f, tint);
    }
    ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, style,
        col_x + NEXTUI_LOAD_ICON_SIZE + NEXTUI_LOAD_ICON_GAP, y, 0, NEXTUI_LOAD_LEDGER_ROW_H, ALIGN_LEFT, label);
    if (value) {
        // Long values ellipsize inside the space left of the label instead
        // of overlapping it.
        float label_w = ui_components_nextui_text_width(FNT_NEXTUI_TINY, label);
        float value_x = col_x + NEXTUI_LOAD_ICON_SIZE + NEXTUI_LOAD_ICON_GAP + label_w + 8;
        float value_w = (col_x + NEXTUI_LOAD_LEDGER_COL_W) - value_x;
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, style,
            value_x, y, value_w, NEXTUI_LOAD_LEDGER_ROW_H, ALIGN_RIGHT, value);
    }
}

/**
 * @brief The Players row value: one icon per player slot, right-aligned;
 *        supported slots draw in the hint tint, the rest muted.
 */
static void load_players_value_draw (float col_x, float y, int players) {
    int slots = 4;
    float step = NEXTUI_LOAD_PLAYER_ICON_SIZE + NEXTUI_LOAD_PLAYER_ICON_GAP;
    float x = col_x + NEXTUI_LOAD_LEDGER_COL_W - (slots * step) + NEXTUI_LOAD_PLAYER_ICON_GAP;
    float icon_y = y + ((NEXTUI_LOAD_LEDGER_ROW_H - NEXTUI_LOAD_PLAYER_ICON_SIZE) / 2);
    float scale = (float) (NEXTUI_LOAD_PLAYER_ICON_SIZE) / NEXTUI_LOAD_ICON_SIZE;

    for (int i = 0; i < slots; i++) {
        color_t tint = (i < players) ? theme_color(THEME_COLOR_HINT) : NEXTUI_MUTED_COLOR;
        ui_components_nextui_tinted_sprite_draw(load_icons[LOAD_ICON_PLAYERS], x + (i * step), icon_y, scale, tint);
    }
}

static char *convert_error_message (rom_err_t err) {
    switch (err) {
        case ROM_ERR_LOAD_IO: return "I/O error during loading ROM information and/or options";
        case ROM_ERR_SAVE_IO: return "I/O error during storing ROM options";
        case ROM_ERR_NO_FILE: return "Couldn't open ROM file";
        default: return "Unknown ROM info load error";
    }
}

static const char *format_rom_endianness (rom_endianness_t endianness) {
    switch (endianness) {
        case ENDIANNESS_BIG: return "Big (default)";
        case ENDIANNESS_LITTLE: return "Little (unsupported)";
        case ENDIANNESS_BYTE_SWAP: return "Byte swapped";
        default: return "Unknown";
    }
}

static const char *format_rom_media_type (rom_category_type_t media_type) {
    switch (media_type) {
        case N64_CART: return "Cartridge";
        case N64_DISK: return "Disk";
        case N64_CART_EXPANDABLE: return "Cartridge (Expandable)";
        case N64_DISK_EXPANDABLE: return "Disk (Expandable)";
        case N64_ALECK64: return "Aleck64";
        default: return "Unknown";
    }
}

static const char *format_rom_destination_market (rom_destination_type_t market_type) {
    // TODO: These are all assumptions and should be corrected if required.
    // From http://n64devkit.square7.ch/info/submission/pal/01-01.html
    switch (market_type) {
        case MARKET_JAPANESE_MULTI: return "Japanese & English"; // 1080 Snowboarding JPN
        case MARKET_BRAZILIAN: return "Brazilian (Portuguese)";
        case MARKET_CHINESE: return "Chinese";
        case MARKET_GERMAN: return "German";
        case MARKET_NORTH_AMERICA: return "American English";
        case MARKET_FRENCH: return "French";
        case MARKET_DUTCH: return "Dutch";
        case MARKET_ITALIAN: return "Italian";
        case MARKET_JAPANESE: return "Japanese";
        case MARKET_KOREAN: return "Korean";
        case MARKET_CANADIAN: return "Canadaian (English & French)";
        case MARKET_SPANISH: return "Spanish";
        case MARKET_AUSTRALIAN: return "Australian (English)";
        case MARKET_SCANDINAVIAN: return "Scandinavian";
        case MARKET_GATEWAY64_NTSC: return "LodgeNet/Gateway (NTSC)";
        case MARKET_GATEWAY64_PAL: return "LodgeNet/Gateway (PAL)";
        case MARKET_EUROPEAN_BASIC: return "PAL (includes English)"; // Mostly EU but is used on some Australian ROMs
        case MARKET_OTHER_X: return "Regional (non specific)"; // FIXME: AUS HSV Racing ROM's and Asia Top Gear Rally use this so not only EUR
        case MARKET_OTHER_Y: return "European (non specific)";
        case MARKET_OTHER_Z: return "Regional (unknown)";
        default: return "Unknown";
    }
}

static const char *format_rom_save_type (rom_save_type_t save_type, bool supports_cpak) {
    switch (save_type) {
        case SAVE_TYPE_NONE: return supports_cpak ? "Controller PAK" : "None";
        case SAVE_TYPE_EEPROM_4KBIT: return supports_cpak ?   "EEPROM 4kbit | Controller PAK" : "EEPROM 4kbit";
        case SAVE_TYPE_EEPROM_16KBIT: return supports_cpak ?  "EEPROM 16kbit | Controller PAK" : "EEPROM 16kbit";
        case SAVE_TYPE_SRAM_256KBIT: return supports_cpak ?   "SRAM 256kbit | Controller PAK" : "SRAM 256kbit";
        case SAVE_TYPE_SRAM_BANKED: return supports_cpak ?    "SRAM 768kbit / 3 banks | Controller PAK" : "SRAM 768kbit / 3 banks";
        case SAVE_TYPE_SRAM_1MBIT: return supports_cpak ?     "SRAM 1Mbit | Controller PAK" : "SRAM 1Mbit";
        case SAVE_TYPE_FLASHRAM_1MBIT: return supports_cpak ? "FlashRAM 1Mbit | Controller PAK" : "FlashRAM 1Mbit";
        case SAVE_TYPE_FLASHRAM_PKST2: return supports_cpak ? "FlashRAM (Pokemon Stadium 2) | Controller PAK" : "FlashRAM (Pokemon Stadium 2)";
        default: return "Unknown";
    }
}

static const char *format_rom_tv_type (rom_tv_type_t tv_type) {
    switch (tv_type) {
        case ROM_TV_TYPE_PAL: return "PAL";
        case ROM_TV_TYPE_NTSC: return "NTSC";
        case ROM_TV_TYPE_MPAL: return "MPAL";
        default: return "Unknown";
    }
}

static const char *format_rom_expansion_pak_info (rom_expansion_pak_t expansion_pak_info) {
    switch (expansion_pak_info) {
        case EXPANSION_PAK_REQUIRED: return "Required";
        case EXPANSION_PAK_RECOMMENDED: return "Recommended";
        case EXPANSION_PAK_SUGGESTED: return "Suggested";
        case EXPANSION_PAK_FAULTY: return "May require ROM patch";
        default: return "Not required";
    }
}

static const char *format_rom_pak_feature_info (bool pak_feature_info) {
    if (pak_feature_info) {
        return "Supported";
    } else {
        return "Not used";
    }
}

static const char *format_cic_type (rom_cic_type_t cic_type) {
    switch (cic_type) {
        case ROM_CIC_TYPE_5101: return "5101";
        case ROM_CIC_TYPE_5167: return "5167";
        case ROM_CIC_TYPE_6101: return "6101";
        case ROM_CIC_TYPE_7102: return "7102";
        case ROM_CIC_TYPE_x102: return "6102 / 7101";
        case ROM_CIC_TYPE_x103: return "6103 / 7103";
        case ROM_CIC_TYPE_x105: return "6105 / 7105";
        case ROM_CIC_TYPE_x106: return "6106 / 7106";
        case ROM_CIC_TYPE_8301: return "8301";
        case ROM_CIC_TYPE_8302: return "8302";
        case ROM_CIC_TYPE_8303: return "8303";
        case ROM_CIC_TYPE_8401: return "8401";
        case ROM_CIC_TYPE_8501: return "8501";
        default: return "Unknown";
    }
}

static const char *format_age_rating (uint32_t age_rating) {
    if (age_rating >= 18) {
        return "Adults Only";
    }
    else if (age_rating >= 17) {
        return "Mature";
    }
    else if (age_rating >= 13) {
        return "Teen";
    }
    else if (age_rating >= 10) {
        return "Everyone 10+";
    }
    else if (age_rating > 0) {
        return "Everyone";
    }
    else if (age_rating == 0) {
        return "None";
    }
    else {
        return "Unknown";
    }
}

static inline const char *format_boolean_type (bool bool_value) {
    return bool_value ? "On" : "Off";
}

// Forward declarations for default selection helpers (defined after context menu structs)
static int get_rom_cic_override_current_selection (menu_t *menu);
static int get_rom_save_override_current_selection (menu_t *menu);
static int get_rom_tv_override_current_selection (menu_t *menu);
static int get_rom_cheat_override_current_selection (menu_t *menu);
#ifdef FEATURE_PATCHER_GUI_ENABLED
static int get_rom_patch_override_current_selection (menu_t *menu);
#endif

static void set_cic_type (menu_t *menu, void *arg) {
    rom_cic_type_t cic_type = (rom_cic_type_t) (arg);
    rom_err_t err = rom_config_override_cic_type(menu->load.rom_path, &menu->load.rom_info, cic_type);
    if (err != ROM_OK) {
        menu_show_error(menu, convert_error_message(err));
    }
    menu->browser.reload = true;
}

static void set_save_type (menu_t *menu, void *arg) {
    rom_save_type_t save_type = (rom_save_type_t) (arg);
    rom_err_t err = rom_config_override_save_type(menu->load.rom_path, &menu->load.rom_info, save_type);
    if (err != ROM_OK) {
        menu_show_error(menu, convert_error_message(err));
    }
    menu->browser.reload = true;
}

static void set_tv_type (menu_t *menu, void *arg) {
    rom_tv_type_t tv_type = (rom_tv_type_t) (arg);
    rom_err_t err = rom_config_override_tv_type(menu->load.rom_path, &menu->load.rom_info, tv_type);
    if (err != ROM_OK) {
        menu_show_error(menu, convert_error_message(err));
    }
    menu->browser.reload = true;
}
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
static void set_autoload_type (menu_t *menu, void *arg) {
    free(menu->settings.rom_autoload_path);
    menu->settings.rom_autoload_path = strdup(strip_fs_prefix(path_get(menu->browser.directory)));
    free(menu->settings.rom_autoload_filename);
    menu->settings.rom_autoload_filename = strdup(menu->browser.entry->name);
    // FIXME: add a confirmation box here! (press start on reboot)
    menu->settings.rom_autoload_enabled = true;
    settings_save(&menu->settings);
    menu->browser.reload = true;
}
#endif

static void set_cheat_option(menu_t *menu, void *arg) {
    debugf("Load Rom: setting cheat option to %d\n", (int)arg);
    if (!is_memory_expanded()) {
        // If the Expansion pak is not installed, we cannot use cheats, and force it to off (just incase).
        rom_config_setting_set_cheats(menu->load.rom_path, &menu->load.rom_info, false);
        menu_show_error(menu, "Datel Cheats require an Expansion Pak");
        menu->browser.reload = true;
    }
    else {
        bool enabled = (bool)arg;
        rom_config_setting_set_cheats(menu->load.rom_path, &menu->load.rom_info, enabled);
        menu->browser.reload = true;
    }
}

static void open_datel_code_editor (menu_t *menu, void *arg) {
    (void)arg;

    if (!is_memory_expanded()) {
        rom_config_setting_set_cheats(menu->load.rom_path, &menu->load.rom_info, false);
        menu_show_error(menu, "Datel Cheats require an Expansion Pak");
        menu->browser.reload = true;
        return;
    }

    menu->next_mode = MENU_MODE_DATEL_CODE_EDITOR;
}

#ifdef FEATURE_PATCHER_GUI_ENABLED
static void set_patcher_option(menu_t *menu, void *arg) {
    bool enabled = (bool)arg;
    rom_config_setting_set_patches(menu->load.rom_path, &menu->load.rom_info, enabled);
    menu->browser.reload = true;
}
#endif

static void set_clear_rdram_option(menu_t *menu, void *arg) {
    bool enabled = (bool)arg;
    rom_config_setting_set_clear_rdram(menu->load.rom_path, &menu->load.rom_info, enabled);
    menu->browser.reload = true;
}

static void add_favorite (menu_t *menu, void *arg) {
    bookkeeping_favorite_add(&menu->bookkeeping, menu->load.rom_path, NULL, BOOKKEEPING_TYPE_ROM);
}

static void iterate_metadata_image(menu_t *menu, int direction) {
    scan_metadata_images(menu);
    bool low_memory_mode = !is_memory_expanded();
    int16_t previous_metadata_image_index = current_metadata_image_index;

    // Transverse to next/previous available image based on direction (1 = next, -1 = previous)
    int16_t start_metadata_image_index = current_metadata_image_index;
    int16_t new_metadata_image_index = (current_metadata_image_index + direction + metadata_image_filename_cache_length) % metadata_image_filename_cache_length;

    // Find next available image from our cached list
    while (new_metadata_image_index != start_metadata_image_index) {
        if (metadata_image_available[new_metadata_image_index]) {
            if (low_memory_mode && boxart != NULL) {
                // On Jumper Pak, avoid holding old and new boxart textures at once.
                ui_components_boxart_free(boxart);
                boxart = NULL;
            }

            // ui_components_boxart_init returns NULL if PNG decoder is busy
            component_boxart_t *new_boxart = ui_components_boxart_init(
                menu->storage_prefix,
                menu->load.rom_info.game_code,
                menu->load.rom_info.title,
                metadata_image_filename_cache[new_metadata_image_index]
            );

            if (new_boxart != NULL) {
                // Only free old boxart after successful new allocation
                if (!low_memory_mode) {
                    ui_components_boxart_free(boxart);
                }
                boxart = new_boxart;
                current_metadata_image_index = new_metadata_image_index;
                sound_play_effect(SFX_SETTING);
                break;
            } else if (low_memory_mode) {
                // Best effort restore of previous image after a failed low-memory swap.
                if (metadata_image_available[previous_metadata_image_index]) {
                    boxart = ui_components_boxart_init(
                        menu->storage_prefix,
                        menu->load.rom_info.game_code,
                        menu->load.rom_info.title,
                        metadata_image_filename_cache[previous_metadata_image_index]
                    );
                }
                if (boxart == NULL) {
                    menu_show_error(menu, "Could not swap boxart image");
                }
                break;
            }
        }
        new_metadata_image_index = (new_metadata_image_index + direction + metadata_image_filename_cache_length) % metadata_image_filename_cache_length;
    }
}

static component_context_menu_t set_cic_type_context_menu = {
    .get_default_selection = get_rom_cic_override_current_selection,
    .list = {
    {.text = "Automatic", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_AUTOMATIC) },
    {.text = "CIC-6101", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_6101) },
    {.text = "CIC-7102", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_7102) },
    {.text = "CIC-6102 / CIC-7101", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_x102) },
    {.text = "CIC-6103 / CIC-7103", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_x103) },
    {.text = "CIC-6105 / CIC-7105", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_x105) },
    {.text = "CIC-6106 / CIC-7106", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_x106) },
    {.text = "Aleck64 CIC-5101", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_5101) },
    {.text = "64DD ROM conversion CIC-5167", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_5167) },
    {.text = "NDDJ0 64DD IPL", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_8301) },
    {.text = "NDDJ1 64DD IPL", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_8302) },
    {.text = "NDDJ2 64DD IPL", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_8303) },
    {.text = "NDXJ0 64DD IPL", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_8401) },
    {.text = "NDDE0 64DD IPL", .action = set_cic_type, .arg = (void *) (ROM_CIC_TYPE_8501) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static component_context_menu_t set_save_type_context_menu = {
    .get_default_selection = get_rom_save_override_current_selection,
    .list = {
    { .text = "Automatic", .action = set_save_type, .arg = (void *) (SAVE_TYPE_AUTOMATIC) },
    { .text = "None", .action = set_save_type, .arg = (void *) (SAVE_TYPE_NONE) },
    { .text = "EEPROM 4kbit", .action = set_save_type, .arg = (void *) (SAVE_TYPE_EEPROM_4KBIT) },
    { .text = "EEPROM 16kbit", .action = set_save_type, .arg = (void *) (SAVE_TYPE_EEPROM_16KBIT) },
    { .text = "SRAM 256kbit", .action = set_save_type, .arg = (void *) (SAVE_TYPE_SRAM_256KBIT) },
    { .text = "SRAM 768kbit / 3 banks", .action = set_save_type, .arg = (void *) (SAVE_TYPE_SRAM_BANKED) },
    { .text = "SRAM 1Mbit", .action = set_save_type, .arg = (void *) (SAVE_TYPE_SRAM_1MBIT) },
    { .text = "FlashRAM 1Mbit", .action = set_save_type, .arg = (void *) (SAVE_TYPE_FLASHRAM_1MBIT) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static component_context_menu_t set_tv_type_context_menu = {
    .get_default_selection = get_rom_tv_override_current_selection,
    .list = {
    { .text = "Automatic", .action = set_tv_type, .arg = (void *) (ROM_TV_TYPE_AUTOMATIC) },
    { .text = "PAL", .action = set_tv_type, .arg = (void *) (ROM_TV_TYPE_PAL) },
    { .text = "NTSC", .action = set_tv_type, .arg = (void *) (ROM_TV_TYPE_NTSC) },
    { .text = "MPAL", .action = set_tv_type, .arg = (void *) (ROM_TV_TYPE_MPAL) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static component_context_menu_t set_cheat_options_menu = {
    .get_default_selection = get_rom_cheat_override_current_selection,
    .list = {
    { .text = "Enabled", .action = set_cheat_option, .arg = (void *) (true)},
    { .text = "Disabled", .action = set_cheat_option, .arg = (void *) (false)},
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

#ifdef FEATURE_PATCHER_GUI_ENABLED
static component_context_menu_t set_patcher_options_menu = {
    .get_default_selection = get_rom_patch_override_current_selection,
    .list = {
    { .text = "Enabled", .action = set_patcher_option, .arg = (void *) (true)},
    { .text = "Disabled", .action = set_patcher_option, .arg = (void *) (false)},
    COMPONENT_CONTEXT_MENU_LIST_END,
}};
#endif

static int get_rom_clear_rdram_current_selection (menu_t *menu);

static component_context_menu_t set_clear_rdram_options_menu = {
    .get_default_selection = get_rom_clear_rdram_current_selection,
    .list = {
    { .text = "Enabled", .action = set_clear_rdram_option, .arg = (void *) (true)},
    { .text = "Disabled", .action = set_clear_rdram_option, .arg = (void *) (false)},
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static component_context_menu_t options_context_menu = { .list = {
    { .text = "Set CIC Type", .submenu = &set_cic_type_context_menu },
    { .text = "Set Save Type", .submenu = &set_save_type_context_menu },
    { .text = "Set TV Type", .submenu = &set_tv_type_context_menu },
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    { .text = "Set ROM to autoload", .action = set_autoload_type },
#endif
    { .text = "Use Cheats", .submenu = &set_cheat_options_menu },
    { .text = "Datel Code Editor", .action = open_datel_code_editor },
#ifdef FEATURE_PATCHER_GUI_ENABLED
    { .text = "Use Patches", .submenu = &set_patcher_options_menu },
#endif
    { .text = "Clear RDRAM on boot", .submenu = &set_clear_rdram_options_menu },
    { .text = "Add to favorites", .action = add_favorite },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

// Generic helper: search context menu for item matching a target argument value.
// Returns the index of the first matching item, or 0 if not found (default to first).
static int find_menu_item_index_by_arg (const component_context_menu_t *menu, void *target_arg) {
    for (int i = 0; menu->list[i].text != NULL; i++) {
        if (menu->list[i].arg == target_arg) {
            return i;
        }
    }
    return 0; // Not found; default to first item
}

// Default selection helpers: find the menu item matching the current override value
static int get_rom_cic_override_current_selection (menu_t *menu) {
    if (!menu->load.rom_info.boot_override.cic) {
        return 0;
    }
    return find_menu_item_index_by_arg(
        &set_cic_type_context_menu,
        (void *) (menu->load.rom_info.boot_override.cic_type));
}

static int get_rom_save_override_current_selection (menu_t *menu) {
    if (!menu->load.rom_info.boot_override.save) {
        return 0;
    }
    return find_menu_item_index_by_arg(
        &set_save_type_context_menu,
        (void *) (menu->load.rom_info.boot_override.save_type));
}

static int get_rom_tv_override_current_selection (menu_t *menu) {
    if (!menu->load.rom_info.boot_override.tv) {
        return 0;
    }
    return find_menu_item_index_by_arg(
        &set_tv_type_context_menu,
        (void *) (menu->load.rom_info.boot_override.tv_type));
}

static int get_rom_cheat_override_current_selection (menu_t *menu) {
    return find_menu_item_index_by_arg(
        &set_cheat_options_menu,
        (void *) (menu->load.rom_info.settings.cheats_enabled ? true : false));
}

#ifdef FEATURE_PATCHER_GUI_ENABLED
static int get_rom_patch_override_current_selection (menu_t *menu) {
    return find_menu_item_index_by_arg(
        &set_patcher_options_menu,
        (void *) (menu->load.rom_info.settings.patches_enabled ? true : false));
}
#endif

static int get_rom_clear_rdram_current_selection (menu_t *menu) {
    return find_menu_item_index_by_arg(
        &set_clear_rdram_options_menu,
        (void *) (menu->load.rom_info.settings.clear_rdram_enabled ? true : false));
}

static bool rom_requires_missing_expansion_pak (menu_t *menu) {
    return (menu->load.rom_info.features.expansion_pak == EXPANSION_PAK_REQUIRED) && !is_memory_expanded();
}

/** @brief The view this ROM was opened from; B returns there. */
static menu_mode_t load_origin_mode = MENU_MODE_BROWSER;

/** @brief NextUI staged-load progress: 0 first frame, 1 art, 2 image scan, 3 done. */
static int nextui_load_stage = 3;

static void process (menu_t *menu) {
    if (theme_is_nextui() && nextui_load_stage < 3) {
        // Stage the heavy I/O across the first frames: the screen renders
        // right away and the art plus image-scan results land a frame or
        // two later.
        if (nextui_load_stage == 1) {
            boxart = ui_components_boxart_init(menu->storage_prefix, menu->load.rom_info.game_code, menu->load.rom_info.title, IMAGE_BOXART_FRONT);
        } else if (nextui_load_stage == 2) {
            scan_metadata_images(menu);
        }
        nextui_load_stage++;
    }

    if (ui_components_context_menu_process(menu, &options_context_menu)) {
        return;
    }

    if (show_expansion_pak_warning) {
        if (menu->actions.enter) {
            show_expansion_pak_warning = false;
            menu->load_pending.rom_file = true;
        } else if (menu->actions.back) {
            show_expansion_pak_warning = false;
            sound_play_effect(SFX_EXIT);
        }
        return;
    }

    if (menu->actions.enter) {
        if (rom_requires_missing_expansion_pak(menu)) {
            show_expansion_pak_warning = true;
            sound_play_effect(SFX_ERROR);
        } else {
            menu->load_pending.rom_file = true;
        }
    } else if (menu->actions.back) {
        sound_play_effect(SFX_EXIT);
        menu->next_mode = load_origin_mode;
    } else if (menu->actions.options) {
        ui_components_context_menu_show(&options_context_menu);
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.lz_context) {
        if (show_extra_info_message) {
            show_extra_info_message = false;
        } else {
            show_extra_info_message = true;
        }
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.settings) { // TODO: change to go_right/go_left when those are implemented
        if (show_advanced_info_message) {
            show_advanced_info_message = false;
        } else {
            show_advanced_info_message = true;
        }
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.go_right) {
        // Under NextUI the cycle binds only when there is a second image.
        if (!theme_is_nextui() || metadata_image_count() > 1) {
            iterate_metadata_image(menu, 1);
            sound_play_effect(SFX_CURSOR);
        }
    } else if (menu->actions.go_left) {
        if (!theme_is_nextui() || metadata_image_count() > 1) {
            iterate_metadata_image(menu, -1);
            sound_play_effect(SFX_CURSOR);
        }
    }
}

static bool load_value_dimmed (const char *value) {
    return (strcmp(value, "Not used") == 0) || (strcmp(value, "Off") == 0) || (strcmp(value, "Not required") == 0);
}

/**
 * @brief The NextUI load screen: standard theme chrome (title pill and
 *        accent hint groups), a hero band with the description and byline
 *        beside the art panel, and an 8-row two-column icon ledger.
 */
static void draw_nextui_load (menu_t *menu) {
    load_icons_load();

    // Header: the theme's standard title pill and top hint group.
    char clean_name[256];
    theme_display_name(rom_filename, clean_name, sizeof(clean_name));
    ui_components_nextui_title_draw(NEXTUI_TITLE_MAX_WIDTH, clean_name);
    ui_components_nextui_hint_group_draw_top(true, (ui_components_nextui_hint_t []) {
        { "START", "INFO" },
    }, 1);

    // Hero band: description is the main content, hard-cut at 3 lines.
    const char *description = format_rom_description(menu);
    LOAD_LAYOUT_ASSERT(NEXTUI_LOAD_MARGIN, NEXTUI_LOAD_HERO_Y,
        NEXTUI_LOAD_MARGIN + NEXTUI_LOAD_DESC_W,
        NEXTUI_LOAD_HERO_Y + (NEXTUI_LOAD_DESC_LINES * NEXTUI_LOAD_DESC_LINE_H));
    rdpq_text_printn(&(rdpq_textparms_t) {
        .style_id = STL_DEFAULT,
        .width = NEXTUI_LOAD_DESC_W,
        // A few px of slack so the box bound never drops the last line.
        .height = (NEXTUI_LOAD_DESC_LINES * NEXTUI_LOAD_DESC_LINE_H) + 8,
        .align = ALIGN_LEFT,
        .valign = VALIGN_TOP,
        .wrap = WRAP_WORD,
    }, FNT_NEXTUI_SMALL, NEXTUI_LOAD_MARGIN, NEXTUI_LOAD_HERO_Y, description, strlen(description));

    // Developer / Publisher / Released as a definition list under the
    // description, mirroring the ledger's label/value style.
    char year[32] = "";
    if (meta_string_set(menu->load.rom_info.meta.release_date)) {
        snprintf(year, sizeof(year), "%s", menu->load.rom_info.meta.release_date);
    } else if (menu->load.rom_info.db.release_year) {
        snprintf(year, sizeof(year), "%u", menu->load.rom_info.db.release_year);
    }
    float hero_rows_y = NEXTUI_LOAD_HERO_Y + (NEXTUI_LOAD_DESC_LINES * NEXTUI_LOAD_DESC_LINE_H) + NEXTUI_LOAD_BYLINE_GAP;
    hero_row_draw(hero_rows_y + (0 * NEXTUI_LOAD_LEDGER_ROW_H), "Developer", effective_developer(menu));
    hero_row_draw(hero_rows_y + (1 * NEXTUI_LOAD_LEDGER_ROW_H), "Publisher", effective_publisher(menu));
    hero_row_draw(hero_rows_y + (2 * NEXTUI_LOAD_LEDGER_ROW_H), "Released", year);

    // Art panel, letterboxed; bordered cartridge placeholder when no art.
    float art_x = NEXTUI_LOAD_ART_X;
    float art_y = NEXTUI_LOAD_HERO_Y;
    LOAD_LAYOUT_ASSERT(art_x, art_y, art_x + NEXTUI_LOAD_ART_W, art_y + NEXTUI_LOAD_ART_H);
    if (boxart && boxart->image) {
        float scale_w = (float) (NEXTUI_LOAD_ART_W) / boxart->image->width;
        float scale_h = (float) (NEXTUI_LOAD_ART_H) / boxart->image->height;
        float scale = (scale_w < scale_h) ? scale_w : scale_h;
        float draw_w = boxart->image->width * scale;
        float draw_h = boxart->image->height * scale;
        rdpq_mode_push();
            rdpq_set_mode_standard();
            rdpq_mode_filter(FILTER_BILINEAR);
            rdpq_tex_blit(boxart->image,
                art_x + ((NEXTUI_LOAD_ART_W - draw_w) / 2),
                art_y + ((NEXTUI_LOAD_ART_H - draw_h) / 2),
                &(rdpq_blitparms_t) { .scale_x = scale, .scale_y = scale });
        rdpq_mode_pop();
    } else {
        rdpq_mode_push();
            rdpq_set_mode_fill(theme_accent_color());
            rdpq_fill_rectangle(art_x, art_y,
                art_x + NEXTUI_LOAD_ART_W, art_y + NEXTUI_LOAD_PLACEHOLDER_BORDER);
            rdpq_fill_rectangle(art_x, art_y + NEXTUI_LOAD_ART_H - NEXTUI_LOAD_PLACEHOLDER_BORDER,
                art_x + NEXTUI_LOAD_ART_W, art_y + NEXTUI_LOAD_ART_H);
            rdpq_fill_rectangle(art_x, art_y,
                art_x + NEXTUI_LOAD_PLACEHOLDER_BORDER, art_y + NEXTUI_LOAD_ART_H);
            rdpq_fill_rectangle(art_x + NEXTUI_LOAD_ART_W - NEXTUI_LOAD_PLACEHOLDER_BORDER, art_y,
                art_x + NEXTUI_LOAD_ART_W, art_y + NEXTUI_LOAD_ART_H);
        rdpq_mode_pop();

        float content_h = NEXTUI_LOAD_PLACEHOLDER_ICON + NEXTUI_LOAD_PLACEHOLDER_GAP + 20;
        float icon_x = art_x + ((NEXTUI_LOAD_ART_W - NEXTUI_LOAD_PLACEHOLDER_ICON) / 2);
        float icon_y = art_y + ((NEXTUI_LOAD_ART_H - content_h) / 2);
        ui_components_nextui_tinted_sprite_draw(load_icon_gamepak, icon_x, icon_y, 1.0f, theme_accent_color());

        const char *no_image = "NO IMAGE";
        float no_image_w = ui_components_nextui_text_width(FNT_NEXTUI_TINY, no_image);
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_GRAY,
            art_x + ((NEXTUI_LOAD_ART_W - no_image_w) / 2),
            icon_y + NEXTUI_LOAD_PLACEHOLDER_ICON + NEXTUI_LOAD_PLACEHOLDER_GAP,
            0, NEXTUI_LOAD_LEDGER_ROW_H, ALIGN_LEFT, no_image);
    }

    // Image cycling hint, only when there is something to cycle to.
    if (metadata_image_count() > 1) {
        const char *hint = "Left / Right: more images";
        float hint_w = ui_components_nextui_text_width(FNT_NEXTUI_TINY, hint);
        ui_components_nextui_pill_text_draw(FNT_NEXTUI_TINY, STL_GRAY,
            art_x + ((NEXTUI_LOAD_ART_W - hint_w) / 2),
            art_y + NEXTUI_LOAD_ART_H + 8, 0, NEXTUI_LOAD_LEDGER_ROW_H, ALIGN_LEFT, hint);
    }

    // Data ledger: 8 rows, two columns of 4, dimmed when not applicable.
    const char *save_value = format_rom_save_type(rom_info_get_save_type(&menu->load.rom_info), menu->load.rom_info.features.controller_pak);
    const char *region_value = format_rom_tv_type(rom_info_get_tv_type(&menu->load.rom_info));
    const char *expansion_value = format_rom_expansion_pak_info(menu->load.rom_info.features.expansion_pak);
    const char *rumble_value = format_rom_pak_feature_info(menu->load.rom_info.features.rumble_pak);
    const char *tpak_value = format_rom_pak_feature_info(menu->load.rom_info.features.transfer_pak);
    const char *cheats_value = format_boolean_type(menu->load.rom_info.settings.cheats_enabled);
    const char *patches_value = format_boolean_type(menu->load.rom_info.settings.patches_enabled);

    int players = effective_players(menu);
    float col1 = NEXTUI_LOAD_MARGIN;
    float col2 = NEXTUI_LOAD_LEDGER_COL2_X;
    float row_h = NEXTUI_LOAD_LEDGER_ROW_H;
    float ledger_y = NEXTUI_LOAD_LEDGER_Y;

    load_ledger_row_draw(col1, ledger_y + (0 * row_h), load_icons[LOAD_ICON_PLAYERS], "Players",
        (players > 0) ? NULL : "-", players == 0);
    if (players > 0) {
        load_players_value_draw(col1, ledger_y + (0 * row_h), players);
    }
    load_ledger_row_draw(col1, ledger_y + (1 * row_h), load_icons[LOAD_ICON_SAVE], "Save type",
        save_value, load_value_dimmed(save_value));
    load_ledger_row_draw(col1, ledger_y + (2 * row_h), load_icons[LOAD_ICON_REGION], "TV region",
        region_value, load_value_dimmed(region_value));
    load_ledger_row_draw(col1, ledger_y + (3 * row_h), load_icons[LOAD_ICON_EXPANSION], "Expansion PAK",
        expansion_value, load_value_dimmed(expansion_value));
    load_ledger_row_draw(col2, ledger_y + (0 * row_h), load_icons[LOAD_ICON_RUMBLE], "Rumble PAK",
        rumble_value, load_value_dimmed(rumble_value));
    load_ledger_row_draw(col2, ledger_y + (1 * row_h), load_icons[LOAD_ICON_TPAK], "Transfer PAK",
        tpak_value, load_value_dimmed(tpak_value));
    load_ledger_row_draw(col2, ledger_y + (2 * row_h), load_icons[LOAD_ICON_CHEATS], "Datel Cheats",
        cheats_value, load_value_dimmed(cheats_value));
    load_ledger_row_draw(col2, ledger_y + (3 * row_h), load_icons[LOAD_ICON_PATCHES], "Patches",
        patches_value, load_value_dimmed(patches_value));

    // Footer: the theme's standard hint groups.
    ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
        { "R", "OPTIONS" },
    }, 1);
    ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
        { "B", "BACK" },
        { "A", "PLAY" },
    }, 2);
}

static void draw (menu_t *menu, surface_t *d) {
    rdpq_attach(d, NULL);

    ui_components_background_draw();
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    if (menu->load_pending.rom_file && menu->settings.loading_progress_bar_enabled) {
        ui_components_loader_draw(0.0f, NULL);
    } else {
#endif
        ui_components_layout_draw();

        if (theme_is_nextui()) {
            draw_nextui_load(menu);
        } else {
            ui_components_main_text_draw(
                STL_DEFAULT,
                ALIGN_CENTER, VALIGN_TOP,
                "%s\n"
                "%.20s\n",
                rom_filename,
                menu->load.rom_info.title
            );

            ui_components_main_text_draw(
                STL_DEFAULT,
                ALIGN_LEFT, VALIGN_TOP,
                "\n\n\n\t%.120s\n",
                format_rom_description(menu)

            );

            ui_components_main_text_draw(
                STL_DEFAULT,
                ALIGN_LEFT, VALIGN_TOP,
                "\n\n\n\n\n\n\n\n\n\n\n"
                "Save type:\t\t%s\n"
                "TV region:\t\t%s\n"
                "\n"
                "Expansion PAK:\t%s\n"
                "Rumble PAK:\t\t%s\n"
                "Transfer PAK:\t\t%s\n"
                "\n"
                "Datel Cheats:\t\t%s\n"
                "Patches:\t\t\t%s\n"
                "Clear RDRAM:\t\t%s\n"
                ,

                format_rom_save_type(rom_info_get_save_type(&menu->load.rom_info), menu->load.rom_info.features.controller_pak),
                format_rom_tv_type(rom_info_get_tv_type(&menu->load.rom_info)),
                format_rom_expansion_pak_info(menu->load.rom_info.features.expansion_pak),
                format_rom_pak_feature_info(menu->load.rom_info.features.rumble_pak),
                format_rom_pak_feature_info(menu->load.rom_info.features.transfer_pak),
                format_boolean_type(menu->load.rom_info.settings.cheats_enabled),
                format_boolean_type(menu->load.rom_info.settings.patches_enabled),
                format_boolean_type(menu->load.rom_info.settings.clear_rdram_enabled)
            );
        }

        if (!theme_is_nextui()) {
            ui_components_actions_bar_text_draw(
                STL_DEFAULT,
                ALIGN_LEFT, VALIGN_TOP,
                "A: Load and run ROM\n"
                "B: Back\n"
            );

            ui_components_actions_bar_text_draw(
                STL_DEFAULT,
                ALIGN_CENTER, VALIGN_TOP,
                "Start: Adv. Info\n"
                "◀ Change game image ▶\n"
            );

            ui_components_actions_bar_text_draw(
                STL_DEFAULT,
                ALIGN_RIGHT, VALIGN_TOP,
                "L|Z: Extra Info\n"
                "R: Adv. Options\n"
            );
        }

        if (boxart != NULL && !theme_is_nextui()) {
            ui_components_boxart_draw(boxart);
        }

        if (show_extra_info_message) {
            ui_components_messagebox_draw(
                "EXTRA ROM INFO\n"
                "\n"
                "Title: %.20s\n"
                "Age Rating: %s\n"
                "Players: %u\n"
                "Release Date: %s\n"
                "Author: %s\n"
                "Website: %s\n"
                "License: %s\n"
                "Game code: %c%c%c%c\n"
                "Media type: %s\n"
                "Variant: %s\n"
                "Version: %hhu\n"
                "CIC: %s\n\n\n"
                "Press L|Z to return.\n",
                menu->load.rom_info.title,
                format_age_rating(menu->load.rom_info.meta.age_rating),
                menu->load.rom_info.meta.num_players,
                menu->load.rom_info.meta.release_date,
                menu->load.rom_info.meta.author,
                menu->load.rom_info.meta.website,
                menu->load.rom_info.meta.osi_license,
                menu->load.rom_info.game_code[0], menu->load.rom_info.game_code[1], menu->load.rom_info.game_code[2], menu->load.rom_info.game_code[3],
                format_rom_media_type(menu->load.rom_info.category_code),
                format_rom_destination_market(menu->load.rom_info.destination_code),
                menu->load.rom_info.version,
                format_cic_type(rom_info_get_cic_type(&menu->load.rom_info))
            );
        }

        if (show_advanced_info_message) {
            ui_components_messagebox_draw(
                "ADVANCED ROM INFO\n"
                "\n"
                "Boot address: 0x%08lX\n"
                "SDK version: %.1f%c\n"
                "Clock Rate: %.2fMHz\n"
                "Check code: 0x%016llX\n"
                "Endianness: %s\n\n\n"
                "Press START to return.\n",
                menu->load.rom_info.boot_address,
                (menu->load.rom_info.libultra.version / 10.0f), menu->load.rom_info.libultra.revision,
                menu->load.rom_info.clock_rate,
                menu->load.rom_info.check_code,
                format_rom_endianness(menu->load.rom_info.endianness)
            );
        }

        if (show_expansion_pak_warning) {
            ui_components_messagebox_draw(
                "This ROM requires an Expansion Pak\n"
                "which was not detected.\n\n"
                "It may not run correctly without one.\n\n"
                "A: Continue anyway, B: Cancel\n"
            );
        }

        ui_components_context_menu_draw(&options_context_menu);
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    }
#endif

    rdpq_detach_show();
}

static void draw_progress (float progress) {
    surface_t *d = (progress >= 1.0f) ? display_get() : display_try_get();

    if (d) {
        rdpq_attach(d, NULL);

        ui_components_background_draw();

        ui_components_loader_draw(progress, "Loading ROM...");

        rdpq_detach_show();
    }
}

static void draw_creating_save (float progress) {
    surface_t *d = display_get();

    if (d) {
        rdpq_attach(d, NULL);

        ui_components_background_draw();

        ui_components_loader_draw(progress, "Creating initial save file...");

        rdpq_detach_show();
    }
}

static void load (menu_t *menu) {
    debugf("Load ROM: load function called\n");
    cart_load_err_t err;
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    if (!menu->settings.loading_progress_bar_enabled) {
        err = cart_load_n64_rom_and_save(menu, NULL, NULL);
    } else  {
        err = cart_load_n64_rom_and_save(menu, draw_progress, draw_creating_save);
    }
#else
    err = cart_load_n64_rom_and_save(menu, draw_progress, draw_creating_save);
#endif

    if (err != CART_LOAD_OK) {
        menu_show_error(menu, cart_load_convert_error_message(err));
        return;
    }

    bookkeeping_history_add(&menu->bookkeeping, menu->load.rom_path, NULL, BOOKKEEPING_TYPE_ROM);

    menu->next_mode = MENU_MODE_BOOT;

    menu->boot_params->device_type = BOOT_DEVICE_TYPE_ROM;
    menu->boot_params->detect_cic_seed = rom_info_get_cic_seed(&menu->load.rom_info, &menu->boot_params->cic_seed);
    switch (rom_info_get_tv_type(&menu->load.rom_info)) {
        case ROM_TV_TYPE_PAL: menu->boot_params->tv_type = BOOT_TV_TYPE_PAL; break;
        case ROM_TV_TYPE_NTSC: menu->boot_params->tv_type = BOOT_TV_TYPE_NTSC; break;
        case ROM_TV_TYPE_MPAL: menu->boot_params->tv_type = BOOT_TV_TYPE_MPAL; break;
        default: menu->boot_params->tv_type = BOOT_TV_TYPE_PASSTHROUGH; break;
    }

    // Handle cheat codes only if Expansion Pak is present and cheats are enabled
    if (is_memory_expanded() && menu->load.rom_info.settings.cheats_enabled) {
        uint32_t tmp_cheats[MAX_CHEAT_CODE_ARRAYLIST_SIZE];
        size_t cheat_item_count = generate_enabled_cheats_array(get_cheat_codes(), tmp_cheats);

        if (cheat_item_count > 2) { // account for at least one valid cheat code (address and value), excluding the last two 0s
            // Allocate memory for the cheats array
            uint32_t *cheats = malloc(cheat_item_count * sizeof(uint32_t));
            if (cheats) {
                memcpy(cheats, tmp_cheats, cheat_item_count * sizeof(uint32_t));
                for (size_t i = 0; i + 1 < cheat_item_count; i += 2) {
                    debugf("Cheat %u: Address: 0x%08lX, Value: 0x%08lX\n", i / 2, cheats[i], cheats[i + 1]);
                }
                debugf("Cheats enabled, %u cheats found\n", cheat_item_count / 2);
                menu->boot_params->cheat_list = cheats;
            } else {
                debugf("Failed to allocate memory for cheat list\n");
                menu->boot_params->cheat_list = NULL;
            }
        } else {
            debugf("Cheats enabled, but no cheats found\n");
            menu->boot_params->cheat_list = NULL;
        }
    } else {
        debugf("Cheats disabled or Expansion Pak not present\n");
        menu->boot_params->cheat_list = NULL;
    }

    menu->boot_params->clear_rdram = menu->load.rom_info.settings.clear_rdram_enabled;
}

static void deinit (void) {
    ui_components_boxart_free(boxart);
    boxart = NULL;
    current_metadata_image_index = 0;
    metadata_images_scanned = false;

    // Clear availability cache
    for (uint16_t i = 0; i < metadata_image_filename_cache_length; i++) {
        metadata_image_available[i] = false;
    }
}


void view_load_rom_init (menu_t *menu) {
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    if (!menu->settings.rom_autoload_enabled) {
#endif
        if (menu->load.rom_path) {
            rom_info_free_meta(&menu->load.rom_info);
            path_free(menu->load.rom_path);
        }

        if(menu->load.load_history_id != -1) {
            menu->load.rom_path = path_clone(menu->bookkeeping.history_items[menu->load.load_history_id].primary_path);
            load_origin_mode = MENU_MODE_HISTORY;
        } else if(menu->load.load_favorite_id != -1) {
            menu->load.rom_path = path_clone(menu->bookkeeping.favorite_items[menu->load.load_favorite_id].primary_path);
            load_origin_mode = MENU_MODE_FAVORITE;
        } else if(menu->load.load_collection_id != -1) {
            menu->load.rom_path = path_clone(menu->collection.items[menu->load.load_collection_id].primary_path);
            load_origin_mode = MENU_MODE_COLLECTION;
        } else {
            menu->load.rom_path = path_clone_push(menu->browser.directory, menu->browser.entry->name);
            load_origin_mode = MENU_MODE_BROWSER;
        }

        rom_filename = path_last_get(menu->load.rom_path);
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    }
#endif 

    if (show_extra_info_message) {
        show_extra_info_message = false;
    }
    if (show_advanced_info_message) {
        show_advanced_info_message = false;
    }
    show_expansion_pak_warning = false;

    debugf("Load ROM: loading ROM info from %s\n", path_get(menu->load.rom_path));
    rom_err_t err = rom_config_load(menu->load.rom_path, &menu->load.rom_info);
    if (err != ROM_OK) {
        rom_info_free_meta(&menu->load.rom_info);
        path_free(menu->load.rom_path);
        menu->load.rom_path = NULL;
        //disable the attempt at loading the favorite / history / collection
        menu->load.load_history_id = -1;
        menu->load.load_favorite_id = -1;
        menu->load.load_collection_id = -1;
        // FIXME: use bookkeeping_favorite_remove() here instead of just showing an error and leaving the broken favorite / history item in place
        menu_show_error(menu, convert_error_message(err));
        return;
    }

    if (!is_memory_expanded()) {
        menu->load.rom_info.settings.cheats_enabled = false;
    }

    if (menu->load.rom_info.meta.size_limit_exceeded) {
        menu_show_error(menu, "ROM metadata was skipped\nmetadata.ini exceeds size limit");
    }

#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    if (!menu->settings.rom_autoload_enabled) {
#endif
        current_metadata_image_index = 0;
        if (theme_is_nextui()) {
            // Defer the art load and the metadata image scan to the first
            // frames (see the stage machine in process) so the screen
            // appears immediately.
            boxart = NULL;
            nextui_load_stage = 0;
        } else {
            boxart = ui_components_boxart_init(menu->storage_prefix, menu->load.rom_info.game_code, menu->load.rom_info.title, IMAGE_BOXART_FRONT);
        }
        ui_components_context_menu_init(&options_context_menu);
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    }
#endif

}

void view_load_rom_display (menu_t *menu, surface_t *display) {
    process(menu);

    draw(menu, display);

    if (menu->load_pending.rom_file) {
        menu->load_pending.rom_file = false;
        load(menu);
    }

    if (menu->next_mode != MENU_MODE_LOAD_ROM && menu->next_mode != MENU_MODE_DATEL_CODE_EDITOR) {
        menu->load.load_history_id = -1;
        menu->load.load_favorite_id = -1;
        menu->load.load_collection_id = -1;
        deinit();
    }
}
