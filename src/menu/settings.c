#include <libdragon.h>
#include "ini_parser.h"

#include "settings.h"
#include "utils/fs.h"


static char *settings_path = NULL;


static settings_t init = {
    .schema_revision = 1,
    .first_run = true,
    .pal60_enabled = false,
    .force_progressive_scan = false,
    .show_protected_entries = false,
    .show_only_supported_files = false,
    .default_directory = "/",
    .use_saves_folder = true,
    .show_saves_folder = false,
    .show_save_files = false,
    .show_cheat_files = false,
    .show_rom_configuration_files = false,
    .soundfx_enabled = false,
    .bgm_enabled = false,
    .bgm_track = BGM_TRACK_FLYING_DREAMS,
    .theme = "classic",
    .theme_accent_color = "9B2257",
    .theme_color = { "FFFFFF", "9B2257", "1E2329", "FFFFFF", "000000", "FFFFFF", "000000" },
    .theme_palette = "Default",
    .theme_title_pill = false,
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    .rom_autoload_enabled = false,
    .rom_autoload_path = "",
    .rom_autoload_filename = "",
    .loading_progress_bar_enabled = true,
#else
    .rom_fast_reboot_enabled = false,
#endif    
    /* Beta feature flags (should always init to default) */
    .show_browser_file_extensions = true,
    .show_browser_rom_tags = true,
    .wrap_file_list_scrolling = false,
    .rumble_enabled = false,
    .show_full_rom_descriptions = false,
};


void settings_init (char *path) {
    if (settings_path) {
        free(settings_path);
    }
    settings_path = strdup(path);
}

void settings_load (settings_t *settings) {
    if (!file_exists(settings_path)) {
        settings_save(&init);
    }

    ini_t *ini = ini_try_load(settings_path);

    settings->schema_revision = ini_get_int(ini, "menu", "schema_revision", init.schema_revision);
    settings->first_run = ini_get_bool(ini, "menu", "first_run", init.first_run);
    settings->pal60_enabled = ini_get_bool(ini, "menu", "pal60", init.pal60_enabled);
    settings->force_progressive_scan = ini_get_bool(ini, "menu", "force_progressive_scan", init.force_progressive_scan);
    settings->show_protected_entries = ini_get_bool(ini, "menu", "show_protected_entries", init.show_protected_entries);
    settings->show_only_supported_files = ini_get_bool(ini, "menu", "show_only_supported_files", init.show_only_supported_files);
    free(settings->default_directory);
    settings->default_directory = strdup(ini_get_string(ini, "menu", "default_directory", init.default_directory));
    settings->use_saves_folder = ini_get_bool(ini, "menu", "use_saves_folder", init.use_saves_folder);
    settings->show_saves_folder = ini_get_bool(ini, "menu", "show_saves_folder", init.show_saves_folder);
    settings->show_save_files = ini_get_bool(ini, "menu", "show_save_files", init.show_save_files);
    settings->show_cheat_files = ini_get_bool(ini, "menu", "show_cheat_files", init.show_cheat_files);
    settings->show_rom_configuration_files = ini_get_bool(ini, "menu", "show_rom_configuration_files", init.show_rom_configuration_files);
    settings->soundfx_enabled = ini_get_bool(ini, "menu", "soundfx_enabled", init.soundfx_enabled);
    settings->bgm_enabled = ini_get_bool(ini, "menu", "bgm_enabled", init.bgm_enabled);
    int bgm_track = ini_get_int(ini, "menu", "bgm_track",
        ini_get_bool(ini, "menu", "bgm_alternative", false) ? BGM_TRACK_WARM_WAVES : BGM_TRACK_FLYING_DREAMS);
    if (bgm_track < BGM_TRACK_FLYING_DREAMS || bgm_track >= BGM_TRACK_AVAILABLE_COUNT) {
        bgm_track = BGM_TRACK_FLYING_DREAMS;
    }
    settings->bgm_track = (bgm_track_t)bgm_track;
    free(settings->theme);
    settings->theme = strdup(ini_get_string(ini, "menu", "theme", init.theme));
    free(settings->theme_accent_color);
    settings->theme_accent_color = strdup(ini_get_string(ini, "menu", "theme_accent_color", init.theme_accent_color));
    for (int i = 0; i < 7; i++) {
        char key[16];
        snprintf(key, sizeof(key), "theme_color%d", i + 1);
        // The accent slot chains through the legacy key so an existing
        // theme_accent_color still wins over the built-in default.
        const char *fallback = (i == 1)
            ? ini_get_string(ini, "menu", "theme_accent_color", init.theme_color[i])
            : init.theme_color[i];
        free(settings->theme_color[i]);
        settings->theme_color[i] = strdup(ini_get_string(ini, "menu", key, fallback));
    }
    free(settings->theme_palette);
    settings->theme_palette = strdup(ini_get_string(ini, "menu", "theme_palette", init.theme_palette));
    settings->theme_title_pill = ini_get_bool(ini, "menu", "theme_title_pill", init.theme_title_pill);

#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    settings->rom_autoload_enabled = ini_get_bool(ini, "menu", "autoload_rom_enabled", init.rom_autoload_enabled);
    free(settings->rom_autoload_path);
    settings->rom_autoload_path = strdup(ini_get_string(ini, "autoload", "rom_path", init.rom_autoload_path));
    free(settings->rom_autoload_filename);
    settings->rom_autoload_filename = strdup(ini_get_string(ini, "autoload", "rom_filename", init.rom_autoload_filename));
    settings->loading_progress_bar_enabled = ini_get_bool(ini, "menu", "loading_progress_bar_enabled", init.loading_progress_bar_enabled);
#else
    settings->rom_fast_reboot_enabled = ini_get_bool(ini, "menu", "reboot_rom_enabled", init.rom_fast_reboot_enabled);
#endif
    /* Beta feature flags, they might not be in the file */
    settings->show_browser_file_extensions = ini_get_bool(ini, "menu", "show_browser_file_extensions", init.show_browser_file_extensions);
    settings->show_browser_rom_tags = ini_get_bool(ini, "menu", "show_browser_rom_tags", init.show_browser_rom_tags);
    settings->wrap_file_list_scrolling = ini_get_bool(ini, "menu", "wrap_file_list_scrolling", init.wrap_file_list_scrolling);
    settings->rumble_enabled = ini_get_bool(ini, "menu_beta_flag", "rumble_enabled", init.rumble_enabled);
    settings->show_full_rom_descriptions = ini_get_bool(ini, "menu", "show_full_rom_descriptions", init.show_full_rom_descriptions);

    ini_free(ini);
}

void settings_save (settings_t *settings) {
    ini_t *ini = ini_create();

    ini_set_int(ini, "menu", "schema_revision", settings->schema_revision);
    ini_set_bool(ini, "menu", "first_run", settings->first_run);
    ini_set_bool(ini, "menu", "pal60", settings->pal60_enabled);
    ini_set_bool(ini, "menu", "force_progressive_scan", settings->force_progressive_scan);
    ini_set_bool(ini, "menu", "show_protected_entries", settings->show_protected_entries);
    ini_set_bool(ini, "menu", "show_only_supported_files", settings->show_only_supported_files);
    ini_set_string(ini, "menu", "default_directory", settings->default_directory);
    ini_set_bool(ini, "menu", "use_saves_folder", settings->use_saves_folder);
    ini_set_bool(ini, "menu", "show_saves_folder", settings->show_saves_folder);
    ini_set_bool(ini, "menu", "show_save_files", settings->show_save_files);
    ini_set_bool(ini, "menu", "show_cheat_files", settings->show_cheat_files);
    ini_set_bool(ini, "menu", "show_rom_configuration_files", settings->show_rom_configuration_files);
    ini_set_bool(ini, "menu", "soundfx_enabled", settings->soundfx_enabled);
    ini_set_bool(ini, "menu", "bgm_enabled", settings->bgm_enabled);
    ini_set_int(ini, "menu", "bgm_track", settings->bgm_track);
    ini_set_string(ini, "menu", "theme", settings->theme);
    // Older builds only read theme_accent_color; keep it mirroring the
    // accent slot so downgrades stay consistent.
    ini_set_string(ini, "menu", "theme_accent_color",
                   settings->theme_color[1] ? settings->theme_color[1] : settings->theme_accent_color);
    for (int i = 0; i < 7; i++) {
        char key[16];
        snprintf(key, sizeof(key), "theme_color%d", i + 1);
        ini_set_string(ini, "menu", key, settings->theme_color[i]);
    }
    ini_set_string(ini, "menu", "theme_palette", settings->theme_palette);
    ini_set_bool(ini, "menu", "theme_title_pill", settings->theme_title_pill);
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    ini_set_bool(ini, "menu", "autoload_rom_enabled", settings->rom_autoload_enabled);
    ini_set_string(ini, "autoload", "rom_path", settings->rom_autoload_path);
    ini_set_string(ini, "autoload", "rom_filename", settings->rom_autoload_filename);
    ini_set_bool(ini, "menu", "loading_progress_bar_enabled", settings->loading_progress_bar_enabled);
#else
    ini_set_bool(ini, "menu", "reboot_rom_enabled", settings->rom_fast_reboot_enabled);
#endif

    /* Beta feature flags, they should not save until production ready! */
    // ini_set_bool(ini, "menu", "show_browser_file_extensions", settings->show_browser_file_extensions);
    // ini_set_bool(ini, "menu", "show_browser_rom_tags", settings->show_browser_rom_tags);
    ini_set_bool(ini, "menu", "wrap_file_list_scrolling", settings->wrap_file_list_scrolling);
    ini_set_bool(ini, "menu", "show_full_rom_descriptions", settings->show_full_rom_descriptions);
    // ini_set_bool(ini, "menu_beta_flag", "rumble_enabled", settings->rumble_enabled);

    if (!ini_save(ini, settings_path)) {
        debugf("[SETTINGS] Failed to save settings to %s\n", settings_path);
    }

    ini_free(ini);
}

void settings_reset_to_defaults() {
    remove(settings_path);
}