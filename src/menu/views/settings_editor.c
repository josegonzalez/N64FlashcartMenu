#include <stdbool.h>
#include "../fonts.h"
#include "../sound.h"
#include "../settings.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"
#include "../ui_components/constants.h"

#ifdef BETA_SETTINGS
#define SETTINGS_TAB_COUNT 5
#else
#define SETTINGS_TAB_COUNT 4
#endif
#define SETTINGS_MAX_ROWS 8
#define SETTINGS_ENTRY_NAME_LENGTH 256

static bool show_message_reset_settings = false;
static bool show_setting_change_confirmation;
static bool show_bgm_track_selection_menu;
static bool pending_remove_background;
static int selected_settings_tab;
static int selected_settings_rows[SETTINGS_TAB_COUNT];
static int pending_settings_tab;
static int pending_settings_row;
static int pending_setting_choice;

#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
static void set_loading_progress_bar_enabled_type (menu_t *menu, void *arg) {
    menu->settings.loading_progress_bar_enabled = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}
#endif

static void set_theme_type (menu_t *menu, void *arg) {
    bool nextui = (bool)(uintptr_t)(arg);
    free(menu->settings.theme);
    menu->settings.theme = strdup(nextui ? "nextui" : "classic");
    settings_save(&menu->settings);
    theme_init(&menu->settings);
    if (nextui) {
        fonts_theme_load();
    } else {
        fonts_theme_unload();
    }
}

static void set_show_only_supported_files_type (menu_t *menu, void *arg) {
    menu->settings.show_only_supported_files = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);

    menu->browser.reload = true;
}

static void set_protected_entries_type (menu_t *menu, void *arg) {
    menu->settings.show_protected_entries = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);

    menu->browser.reload = true;
}

static void set_use_saves_folder_type (menu_t *menu, void *arg) {
    menu->settings.use_saves_folder = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}

static void set_show_saves_folder_type (menu_t *menu, void *arg) {
    menu->settings.show_saves_folder = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);

    menu->browser.reload = true;
}

static void set_show_save_files_type (menu_t *menu, void *arg) {
    menu->settings.show_save_files = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);

    menu->browser.reload = true;
}

static void set_show_cheat_files_type (menu_t *menu, void *arg) {
    menu->settings.show_cheat_files = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);

    menu->browser.reload = true;
}
    
static void set_soundfx_enabled_type (menu_t *menu, void *arg) {
    menu->settings.soundfx_enabled = (bool)(uintptr_t)(arg);
    sound_use_sfx(menu->settings.soundfx_enabled);
    settings_save(&menu->settings);
}

static void set_bgm_enabled_type (menu_t *menu, void *arg) {
    menu->settings.bgm_enabled = (bool)(uintptr_t)(arg);
    sound_use_bgm(menu->settings.bgm_enabled);
    settings_save(&menu->settings);
}

static void set_bgm_track_type (menu_t *menu, void *arg) {
    menu->settings.bgm_track = (bgm_track_t)(uintptr_t)(arg);
    sound_set_bgm_track(menu->settings.bgm_track);
    settings_save(&menu->settings);
}

static void request_bgm_track_change (menu_t *menu, void *arg) {
    pending_settings_tab = selected_settings_tab;
    pending_settings_row = selected_settings_rows[selected_settings_tab];
    pending_setting_choice = (int)(uintptr_t)(arg);
    show_bgm_track_selection_menu = false;
    show_setting_change_confirmation = menu->settings.bgm_track != pending_setting_choice;
}

static void set_pal60_type (menu_t *menu, void *arg) {
    bool pal60_try_enable = (bool)(uintptr_t)(arg);
    tv_type_t tv_type = get_tv_type();
    // FIXME: we can check it is supported by adding a warning and setting it, with a confirmation.
    if (pal60_try_enable && (tv_type == TV_PAL)) {
        //enable it without needing to reboot the console.
        // FIXME: Add message box to press a button as confirmation. 
        // Set VI timing so it will use 60Hz signal.
        vi_set_timing_preset(&VI_TIMING_PAL60);

        // FIXME: timeout and restore to PAL 50Hz if message not shown, 
        //vi_set_timing_preset(&VI_TIMING_PAL);
        
    }
    else if (!pal60_try_enable && (tv_type == TV_PAL)){
        //disable it without needing to reboot the console.
        // Set VI timing so it will use 50Hz signal.
        vi_set_timing_preset(&VI_TIMING_PAL);
        
    }
    else {
        //not PAL, cannot enable PAL60
        pal60_try_enable = false;
    }
    
    menu->settings.pal60_enabled = pal60_try_enable;
    settings_save(&menu->settings);
}

static void set_wrap_file_list_scrolling_type (menu_t *menu, void *arg) {
    menu->settings.wrap_file_list_scrolling = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}

static void set_show_full_rom_descriptions_type (menu_t *menu, void *arg) {
    menu->settings.show_full_rom_descriptions = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}

#ifndef FEATURE_AUTOLOAD_ROM_ENABLED
static void set_use_rom_fast_reboot_enabled_type (menu_t *menu, void *arg) {
    menu->settings.rom_fast_reboot_enabled = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}
#endif

#ifdef BETA_SETTINGS
static void set_show_browser_file_extensions_type(menu_t *menu, void *arg) {
    menu->settings.show_browser_file_extensions = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
    menu->browser.reload = true;
}

static void set_show_browser_rom_tags_type (menu_t *menu, void *arg) {
    menu->settings.show_browser_rom_tags = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}

static void set_rumble_enabled_type (menu_t *menu, void *arg) {
    menu->settings.rumble_enabled = (bool)(uintptr_t)(arg);
    settings_save(&menu->settings);
}

// static void set_use_default_settings (menu_t *menu, void *arg) {
//     // FIXME: add implementation
//     menu->browser.reload = true;
// }
#endif

static void remove_background_image (menu_t *menu, void *arg) {
    (void)arg;
    (void)menu;
    ui_components_background_clear();
}

static void request_reset_settings(menu_t *menu, void *arg) {
    (void)menu;
    (void)arg;
    show_message_reset_settings = true;
}

static void request_remove_background(menu_t *menu, void *arg) {
    (void)menu;
    (void)arg;
    pending_remove_background = true;
    show_setting_change_confirmation = true;
}

static component_context_menu_t options_context_menu = { .list = {
    { .text = "Reset Settings", .action = request_reset_settings },
    { .text = "Remove Background", .action = request_remove_background },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
static int get_loading_progress_bar_enabled_current_selection (menu_t *menu) {
    return menu->settings.loading_progress_bar_enabled ? 0 : 1;
}

static component_context_menu_t set_loading_progress_bar_enabled_context_menu = {
    .get_default_selection = get_loading_progress_bar_enabled_current_selection,
    .list = {
        {.text = "On", .action = set_loading_progress_bar_enabled_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_loading_progress_bar_enabled_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};
#endif

static int get_show_only_supported_files_current_selection (menu_t *menu) {
    return menu->settings.show_only_supported_files ? 0 : 1;
}

static component_context_menu_t set_show_only_supported_files_type_context_menu = {
    .get_default_selection = get_show_only_supported_files_current_selection,
    .list = {
        {.text = "On", .action = set_show_only_supported_files_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_show_only_supported_files_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_protected_entries_current_selection (menu_t *menu) {
    return menu->settings.show_protected_entries ? 0 : 1;
}

static component_context_menu_t set_protected_entries_type_context_menu = {
    .get_default_selection = get_protected_entries_current_selection,
    .list = {
        {.text = "On", .action = set_protected_entries_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_protected_entries_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_soundfx_enabled_current_selection (menu_t *menu) {
    return menu->settings.soundfx_enabled ? 0 : 1;
}

static component_context_menu_t set_soundfx_enabled_type_context_menu = {
    .get_default_selection = get_soundfx_enabled_current_selection,
    .list = {
        {.text = "On", .action = set_soundfx_enabled_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_soundfx_enabled_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_bgm_enabled_current_selection (menu_t *menu) {
    return menu->settings.bgm_enabled ? 0 : 1;
}

static component_context_menu_t set_bgm_enabled_type_context_menu = {
    .get_default_selection = get_bgm_enabled_current_selection,
    .list = {
        {.text = "On", .action = set_bgm_enabled_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_bgm_enabled_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_bgm_track_current_selection (menu_t *menu) {
    return menu->settings.bgm_track;
}

static component_context_menu_t set_bgm_track_type_context_menu = {
    .get_default_selection = get_bgm_track_current_selection,
    .list = {
        {.text = "Flying Dreams", .action = set_bgm_track_type, .arg = (void *)(uintptr_t)(BGM_TRACK_FLYING_DREAMS) },
        {.text = "Warm Waves", .action = set_bgm_track_type, .arg = (void *)(uintptr_t)(BGM_TRACK_WARM_WAVES) },
        {.text = "Blue Horizon", .action = set_bgm_track_type, .arg = (void *)(uintptr_t)(BGM_TRACK_BLUE_HORIZON) },
        {.text = "White Stones", .action = set_bgm_track_type, .arg = (void *)(uintptr_t)(BGM_TRACK_WHITE_STONES) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static component_context_menu_t bgm_track_selection_context_menu = { .list = {
    {.text = "Flying Dreams", .action = request_bgm_track_change, .arg = (void *)(uintptr_t)(BGM_TRACK_FLYING_DREAMS) },
    {.text = "Warm Waves", .action = request_bgm_track_change, .arg = (void *)(uintptr_t)(BGM_TRACK_WARM_WAVES) },
    {.text = "Blue Horizon", .action = request_bgm_track_change, .arg = (void *)(uintptr_t)(BGM_TRACK_BLUE_HORIZON) },
    {.text = "White Stones", .action = request_bgm_track_change, .arg = (void *)(uintptr_t)(BGM_TRACK_WHITE_STONES) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_use_saves_folder_current_selection (menu_t *menu) {
    return menu->settings.use_saves_folder ? 0 : 1;
}

static component_context_menu_t set_use_saves_folder_type_context_menu = {
    .get_default_selection = get_use_saves_folder_current_selection,
    .list = {
        {.text = "On", .action = set_use_saves_folder_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_use_saves_folder_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_show_saves_folder_current_selection (menu_t *menu) {
    return menu->settings.show_saves_folder ? 0 : 1;
}

static component_context_menu_t set_show_saves_folder_type_context_menu = {
    .get_default_selection = get_show_saves_folder_current_selection,
    .list = {
        {.text = "On", .action = set_show_saves_folder_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_show_saves_folder_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_show_save_files_current_selection (menu_t *menu) {
    return menu->settings.show_save_files ? 0 : 1;
}

static component_context_menu_t set_show_save_files_type_context_menu = {
    .get_default_selection = get_show_save_files_current_selection,
    .list = {
        {.text = "On", .action = set_show_save_files_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_show_save_files_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_show_cheat_files_current_selection (menu_t *menu) {
    return menu->settings.show_cheat_files ? 0 : 1;
}

static component_context_menu_t set_show_cheat_files_type_context_menu = {
    .get_default_selection = get_show_cheat_files_current_selection,
    .list = {
        {.text = "On", .action = set_show_cheat_files_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_show_cheat_files_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_pal60_current_selection (menu_t *menu) {
    return menu->settings.pal60_enabled ? 0 : 1;
}

static component_context_menu_t set_pal60_type_context_menu = {
    .get_default_selection = get_pal60_current_selection,
    .list = {
        {.text = "On", .action = set_pal60_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_pal60_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_wrap_file_list_scrolling_current_selection (menu_t *menu) {
    return menu->settings.wrap_file_list_scrolling ? 0 : 1;
}

static component_context_menu_t set_wrap_file_list_scrolling_context_menu = {
    .get_default_selection = get_wrap_file_list_scrolling_current_selection,
    .list = {
        {.text = "On", .action = set_wrap_file_list_scrolling_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_wrap_file_list_scrolling_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_show_full_rom_descriptions_current_selection (menu_t *menu) {
    return menu->settings.show_full_rom_descriptions ? 0 : 1;
}

static component_context_menu_t set_show_full_rom_descriptions_context_menu = {
    .get_default_selection = get_show_full_rom_descriptions_current_selection,
    .list = {
        {.text = "On", .action = set_show_full_rom_descriptions_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_show_full_rom_descriptions_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

#ifndef FEATURE_AUTOLOAD_ROM_ENABLED
static int get_use_rom_fast_reboot_current_selection (menu_t *menu) {
    return menu->settings.rom_fast_reboot_enabled ? 0 : 1;
}

static component_context_menu_t set_use_rom_fast_reboot_context_menu = {
    .get_default_selection = get_use_rom_fast_reboot_current_selection,
    .list = {
        {.text = "On", .action = set_use_rom_fast_reboot_enabled_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_use_rom_fast_reboot_enabled_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};
#endif

#ifdef BETA_SETTINGS
static int get_show_browser_file_extensions_current_selection (menu_t *menu) {
    return menu->settings.show_browser_file_extensions ? 0 : 1;
}

static component_context_menu_t set_show_browser_file_extensions_context_menu = {
    .get_default_selection = get_show_browser_file_extensions_current_selection,
    .list = {
        { .text = "On", .action = set_show_browser_file_extensions_type, .arg = (void *)(uintptr_t)(true) },
        { .text = "Off", .action = set_show_browser_file_extensions_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_show_browser_rom_tags_current_selection (menu_t *menu) {
    return menu->settings.show_browser_rom_tags ? 0 : 1;
}

static component_context_menu_t set_show_browser_rom_tags_context_menu = {
    .get_default_selection = get_show_browser_rom_tags_current_selection,
    .list = {
        {.text = "On", .action = set_show_browser_rom_tags_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_show_browser_rom_tags_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

static int get_rumble_enabled_current_selection (menu_t *menu) {
    return menu->settings.rumble_enabled ? 0 : 1;
}

static component_context_menu_t set_rumble_enabled_type_context_menu = {
    .get_default_selection = get_rumble_enabled_current_selection,
    .list = {
        {.text = "On", .action = set_rumble_enabled_type, .arg = (void *)(uintptr_t)(true) },
        {.text = "Off", .action = set_rumble_enabled_type, .arg = (void *)(uintptr_t)(false) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};
#endif

static int get_theme_current_selection (menu_t *menu) {
    return theme_is_nextui() ? 1 : 0;
}

static component_context_menu_t set_theme_type_context_menu = {
    .get_default_selection = get_theme_current_selection,
    .list = {
        {.text = "Classic", .action = set_theme_type, .arg = (void *)(uintptr_t)(false) },
        {.text = "NextUI", .action = set_theme_type, .arg = (void *)(uintptr_t)(true) },
    COMPONENT_CONTEXT_MENU_LIST_END,
}};

typedef struct {
    const char *label;
    component_context_menu_t *choices;
    const char *(*get_value)(menu_t *menu);
    void (*action)(menu_t *menu, void *arg);
    const char *description;
} settings_row_t;

typedef struct {
    const settings_row_t *rows;
    int row_count;
} settings_tab_t;

#define SETTINGS_ROW_COUNT(rows) (sizeof(rows) / sizeof((rows)[0]))

static const char *get_default_directory_value(menu_t *menu) {
    return menu->settings.default_directory;
}

#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
static const char *get_rom_autoload_value(menu_t *menu) {
    return menu->settings.rom_autoload_enabled ? "On" : "Off";
}
#endif

static const settings_row_t general_settings[] = {
    { "Default Directory", NULL, get_default_directory_value, NULL, NULL },
    { "Menu Theme", &set_theme_type_context_menu, NULL, NULL, NULL },
    { "Use Saves Folder", &set_use_saves_folder_type_context_menu, NULL, NULL, NULL },
    { "Wrap File List", &set_wrap_file_list_scrolling_context_menu, NULL, NULL, NULL },
    { "Show Full ROM Descriptions", &set_show_full_rom_descriptions_context_menu, NULL, NULL, NULL },
};

static const settings_row_t browser_settings[] = {
    { "Show Hidden Files", &set_protected_entries_type_context_menu, NULL, NULL, NULL },
    { "Only Supported Files", &set_show_only_supported_files_type_context_menu, NULL, NULL, NULL },
    { "Show Saves Folder", &set_show_saves_folder_type_context_menu, NULL, NULL, NULL },
    { "Show Save Files", &set_show_save_files_type_context_menu, NULL, NULL, NULL },
    { "Show Cheat Files", &set_show_cheat_files_type_context_menu, NULL, NULL, NULL },
};

static const settings_row_t audio_settings[] = {
    { "Sound Effects", &set_soundfx_enabled_type_context_menu, NULL, NULL, NULL },
    { "Background Music", &set_bgm_enabled_type_context_menu, NULL, NULL, NULL },
    { "Background Music Track", &set_bgm_track_type_context_menu, NULL, NULL, NULL },
};

#ifdef BETA_SETTINGS
static const settings_row_t beta_settings[] = {
    { "Show ROM Extensions", &set_show_browser_file_extensions_context_menu, NULL, NULL, NULL },
    { "Show ROM Tags", &set_show_browser_rom_tags_context_menu, NULL, NULL, NULL },
    { "Rumble Feedback", &set_rumble_enabled_type_context_menu, NULL, NULL, NULL },
};
#endif

static const settings_row_t system_settings[] = {
    { "PAL60 Mode", &set_pal60_type_context_menu, NULL, NULL,
      "Warning: PAL60 may darken the display; edit menu/config.ini to recover." },
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    { "Autoload ROM", NULL, get_rom_autoload_value, NULL, NULL },
    { "ROM Loading Bar", &set_loading_progress_bar_enabled_context_menu, NULL, NULL, NULL },
#else
    { "Fast Reboot ROM", &set_use_rom_fast_reboot_context_menu, NULL, NULL, NULL },
#endif
};

static const char *settings_tab_labels[SETTINGS_TAB_COUNT] = {
    "General",
    "Browser",
    "Audio",
    "System",
#ifdef BETA_SETTINGS
    "Beta",
#endif
};

static const settings_tab_t settings_tabs[SETTINGS_TAB_COUNT] = {
    { general_settings, SETTINGS_ROW_COUNT(general_settings) },
    { browser_settings, SETTINGS_ROW_COUNT(browser_settings) },
    { audio_settings, SETTINGS_ROW_COUNT(audio_settings) },
    { system_settings, SETTINGS_ROW_COUNT(system_settings) },
#ifdef BETA_SETTINGS
    { beta_settings, SETTINGS_ROW_COUNT(beta_settings) },
#endif
};

static entry_t settings_entries[SETTINGS_MAX_ROWS];
static char settings_entry_names[SETTINGS_MAX_ROWS][SETTINGS_ENTRY_NAME_LENGTH];

static const char *setting_row_value(menu_t *menu, const settings_row_t *row) {
    if (row->choices) {
        int selected = row->choices->get_default_selection(menu);
        return row->choices->list[selected].text;
    }

    if (row->get_value) {
        return row->get_value(menu);
    }

    return row->action ? "Apply" : "";
}

static void populate_settings_list(menu_t *menu, const settings_tab_t *tab) {
    for (int i = 0; i < tab->row_count; i++) {
        const settings_row_t *row = &tab->rows[i];
        snprintf(
            settings_entry_names[i],
            sizeof(settings_entry_names[i]),
            "%-28s  %s",
            row->label,
            setting_row_value(menu, row)
        );
        settings_entries[i] = (entry_t) {
            .name = settings_entry_names[i],
            .type = (row->choices || row->action) ? ENTRY_TYPE_ROM : ENTRY_TYPE_OTHER,
            .size = 0,
            .index = i,
        };
    }
}


/*
 * NextUI settings: the same tabs and rows as the classic editor above, drawn
 * in the NextUI style. A NextUI row is either one of the shared tab rows or a
 * NextUI-only link to another view.
 */

/** @brief A NextUI-only row that opens another view. */
typedef struct {
    const char *label;
    const char *description;
    menu_mode_t view_mode;
} nextui_view_row_t;

static const nextui_view_row_t nextui_general_views[] = {
    { "Menu Colors", "Choose a palette or edit the theme colors", MENU_MODE_NEXTUI_COLORS },
};

static const nextui_view_row_t nextui_system_views[] = {
    { "Date-Time Settings", "Adjust the real time clock", MENU_MODE_RTC },
    { "Device Information", "Menu, flashcart and console details", MENU_MODE_CREDITS },
};

/** @brief NextUI-only rows appended after each shared tab's rows. */
static const struct {
    const nextui_view_row_t *rows;
    int count;
} nextui_tab_views[SETTINGS_TAB_COUNT] = {
    { nextui_general_views, SETTINGS_ROW_COUNT(nextui_general_views) },
    { NULL, 0 },
    { NULL, 0 },
    { nextui_system_views, SETTINGS_ROW_COUNT(nextui_system_views) },
#ifdef BETA_SETTINGS
    { NULL, 0 },
#endif
};

/** @brief Helper text shown under the list, keyed by the shared row label. */
static const struct {
    const char *label;
    const char *description;
} nextui_row_descriptions[] = {
    { "Default Directory", "Folder the browser opens on boot" },
    { "Menu Theme", "Switch between the Classic and NextUI look" },
    { "Use Saves Folder", "Store ROM saves in a separate saves folder" },
    { "Wrap File List", "Wrap the cursor around at the ends of lists" },
    { "Show Hidden Files", "Show system files and hidden entries in the browser" },
    { "Only Supported Files", "Hide files the menu cannot load or open" },
    { "Show Saves Folder", "Show the saves folder in the browser" },
    { "Show Save Files", "Show save files in the browser" },
    { "Show Cheat Files", "Show cheat files in the browser" },
    { "Sound Effects", "Play sounds when navigating the menu" },
    { "Background Music", "Play music while in the menu" },
    { "Background Music Track", "The track played while Background Music is on" },
    { "PAL60 Mode", "Use a 60 Hz signal on PAL consoles. May blank some displays" },
    { "Autoload ROM", "Set from a game's options menu" },
    { "ROM Loading Bar", "Show a progress bar while loading a ROM" },
    { "Fast Reboot ROM", "Reset button reloads the last game instead of the menu" },
    { "Show ROM Extensions", "Show file extensions in the browser" },
    { "Show ROM Tags", "Show region and version tags in the browser" },
    { "Rumble Feedback", "Rumble on menu actions" },
};

static int nextui_selected_tab = 0;
static int nextui_selected_rows[SETTINGS_TAB_COUNT];

static int nextui_tab_row_count (int tab) {
    return settings_tabs[tab].row_count + nextui_tab_views[tab].count;
}

/** @brief The shared row at a NextUI row index, or NULL for a view row. */
static const settings_row_t *nextui_shared_row (int tab, int index) {
    return (index < settings_tabs[tab].row_count) ? &settings_tabs[tab].rows[index] : NULL;
}

static const nextui_view_row_t *nextui_view_row (int tab, int index) {
    int view_index = index - settings_tabs[tab].row_count;
    if (view_index < 0 || view_index >= nextui_tab_views[tab].count) {
        return NULL;
    }
    return &nextui_tab_views[tab].rows[view_index];
}

static const char *nextui_row_label (int tab, int index) {
    const settings_row_t *row = nextui_shared_row(tab, index);
    return row ? row->label : nextui_view_row(tab, index)->label;
}

static const char *nextui_row_description (int tab, int index) {
    const nextui_view_row_t *view = nextui_view_row(tab, index);
    if (view) {
        return view->description;
    }
    const char *label = nextui_shared_row(tab, index)->label;
    for (size_t i = 0; i < SETTINGS_ROW_COUNT(nextui_row_descriptions); i++) {
        if (strcmp(nextui_row_descriptions[i].label, label) == 0) {
            return nextui_row_descriptions[i].description;
        }
    }
    return NULL;
}

/** @brief The next choice after the current one, wrapping at the end. */
static int nextui_next_choice (menu_t *menu, const settings_row_t *row) {
    int next = row->choices->get_default_selection(menu) + 1;
    if (row->choices->list[next].text == NULL) {
        next = 0;
    }
    return next;
}

static void nextui_row_activate (menu_t *menu, int tab, int index) {
    const nextui_view_row_t *view = nextui_view_row(tab, index);
    if (view) {
        menu->next_mode = view->view_mode;
        sound_play_effect(SFX_ENTER);
        return;
    }

    const settings_row_t *row = nextui_shared_row(tab, index);
    if (row->choices) {
        int next = nextui_next_choice(menu, row);
        if (row->description) {
            // Rows carrying a warning (PAL60) keep the shared confirmation.
            pending_settings_tab = tab;
            pending_settings_row = index;
            pending_setting_choice = next;
            show_setting_change_confirmation = true;
        } else {
            row->choices->list[next].action(menu, row->choices->list[next].arg);
        }
        sound_play_effect(SFX_SETTING);
    } else if (row->action) {
        row->action(menu, NULL);
        sound_play_effect(SFX_SETTING);
    }
}

/** @brief The list view Start was pressed in; B returns there. */
static menu_mode_t nextui_origin_mode = MENU_MODE_BROWSER;

static void process_nextui (menu_t *menu) {
    if (show_message_reset_settings) {
        if (menu->actions.enter) {
            settings_reset_to_defaults();
            menu_show_error(menu, "Reboot N64 to take effect!");
            show_message_reset_settings = false;
            sound_play_effect(SFX_SETTING);
        } else if (menu->actions.back) {
            show_message_reset_settings = false;
            sound_play_effect(SFX_EXIT);
        }
        return;
    }

    if (show_setting_change_confirmation) {
        if (menu->actions.enter) {
            if (pending_remove_background) {
                remove_background_image(menu, NULL);
            } else {
                const settings_row_t *row = &settings_tabs[pending_settings_tab].rows[pending_settings_row];
                row->choices->list[pending_setting_choice].action(menu, row->choices->list[pending_setting_choice].arg);
            }
            pending_remove_background = false;
            show_setting_change_confirmation = false;
            sound_play_effect(SFX_SETTING);
        } else if (menu->actions.back) {
            pending_remove_background = false;
            show_setting_change_confirmation = false;
            sound_play_effect(SFX_EXIT);
        }
        return;
    }

    if (ui_components_context_menu_process(menu, &options_context_menu)) {
        return;
    }

    int tab = nextui_selected_tab;
    int count = nextui_tab_row_count(tab);
    int *selected = &nextui_selected_rows[tab];

    if (menu->actions.go_up) {
        *selected = (*selected > 0) ? (*selected - 1) : (count - 1);
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_down) {
        *selected = (*selected < (count - 1)) ? (*selected + 1) : 0;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_left) {
        nextui_selected_tab = (nextui_selected_tab + SETTINGS_TAB_COUNT - 1) % SETTINGS_TAB_COUNT;
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.go_right) {
        nextui_selected_tab = (nextui_selected_tab + 1) % SETTINGS_TAB_COUNT;
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.enter) {
        nextui_row_activate(menu, tab, *selected);
    } else if (menu->actions.back) {
        menu->next_mode = nextui_origin_mode;
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.options) {
        sound_play_effect(SFX_SETTING);
        ui_components_context_menu_show(&options_context_menu);
    }
}

static void draw_nextui (menu_t *menu, surface_t *d) {
    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_nextui_title_draw(0, "Settings");

    int tab = nextui_selected_tab;
    int count = nextui_tab_row_count(tab);
    int selected_row = nextui_selected_rows[tab];

    float tabs_end = ui_components_nextui_tabs_draw(settings_tab_labels, SETTINGS_TAB_COUNT, tab, VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN);
    int list_y = tabs_end + NEXTUI_BUTTON_MARGIN;
    int visible_rows = (NEXTUI_HINT_Y - NEXTUI_BUTTON_MARGIN - NEXTUI_SETTINGS_ROW_HEIGHT - list_y) / NEXTUI_SETTINGS_ROW_HEIGHT;

    static int window_start = 0;
    if (selected_row < window_start) {
        window_start = selected_row;
    }
    if (selected_row >= (window_start + visible_rows)) {
        window_start = selected_row - visible_rows + 1;
    }
    if (window_start > (count - visible_rows)) {
        window_start = count - visible_rows;
    }
    if (window_start < 0) {
        window_start = 0;
    }

    for (int i = 0; i < visible_rows; i++) {
        int row_index = window_start + i;
        if (row_index >= count) {
            break;
        }

        const char *label = nextui_row_label(tab, row_index);
        const settings_row_t *row = nextui_shared_row(tab, row_index);
        const char *value = row ? setting_row_value(menu, row) : ">";
        float y = list_y + (i * NEXTUI_SETTINGS_ROW_HEIGHT);

        if (row_index == selected_row) {
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, VISIBLE_AREA_WIDTH, NEXTUI_SETTINGS_ROW_HEIGHT, theme_accent_color());
            float name_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, label);
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, name_w + (NEXTUI_BUTTON_PADDING * 2), NEXTUI_SETTINGS_ROW_HEIGHT, theme_color(THEME_COLOR_MAIN));
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_BLACK, NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y, 0, NEXTUI_SETTINGS_ROW_HEIGHT, ALIGN_LEFT, label);
        } else {
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_DEFAULT, NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y, 0, NEXTUI_SETTINGS_ROW_HEIGHT, ALIGN_LEFT, label);
        }

        float value_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, value);
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, (row_index == selected_row) ? STL_DEFAULT : STL_GRAY,
            VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - value_w, y, 0, NEXTUI_SETTINGS_ROW_HEIGHT,
            ALIGN_LEFT, value
        );
    }

    const char *description = nextui_row_description(tab, selected_row);
    if (description) {
        float desc_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, description);
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, STL_GRAY,
            DISPLAY_CENTER_X - (desc_w / 2), NEXTUI_HINT_Y - NEXTUI_SETTINGS_ROW_HEIGHT - NEXTUI_BUTTON_MARGIN, 0, NEXTUI_SETTINGS_ROW_HEIGHT,
            ALIGN_LEFT, description
        );
    }

    ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
        { "R", "OPTIONS" },
    }, 1);

    const settings_row_t *selected = nextui_shared_row(tab, selected_row);
    const char *enter_label = NULL;
    if (!selected) {
        enter_label = "OPEN";
    } else if (selected->choices || selected->action) {
        enter_label = "CHANGE";
    }
    if (enter_label) {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
            { "A", enter_label },
        }, 2);
    } else {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    }

    ui_components_context_menu_draw(&options_context_menu);

    if (show_message_reset_settings) {
        ui_components_messagebox_draw(
            "Reset settings?\n\n"
            "A: Yes, B: Back"
        );
    } else if (show_setting_change_confirmation) {
        if (pending_remove_background) {
            ui_components_messagebox_draw(
                "Remove the background image?\n\n"
                "A: Yes        B: No"
            );
        } else {
            const settings_row_t *row = &settings_tabs[pending_settings_tab].rows[pending_settings_row];
            int current_value = row->choices->get_default_selection(menu);
            ui_components_messagebox_draw(
                "Change %s from %s to %s?\n\n"
                "%s\n\n"
                "A: Yes        B: No",
                row->label,
                row->choices->list[current_value].text,
                row->choices->list[pending_setting_choice].text,
                row->description
            );
        }
    }

    rdpq_detach_show();
}

static void process (menu_t *menu) {
    if (theme_is_nextui()) {
        process_nextui(menu);
        return;
    }

    if (show_message_reset_settings) {
        if (menu->actions.enter) {
            settings_reset_to_defaults();
            menu_show_error(menu, "Reboot N64 to take effect!");
            show_message_reset_settings = false;
            sound_play_effect(SFX_ENTER);
        } else if (menu->actions.back) {
            show_message_reset_settings = false;
            sound_play_effect(SFX_EXIT);
        }
        return;
    }

    if (show_setting_change_confirmation) {
        if (menu->actions.enter) {
            if (pending_remove_background) {
                remove_background_image(menu, NULL);
            } else {
                const settings_row_t *row =
                    &settings_tabs[pending_settings_tab].rows[pending_settings_row];
                row->choices->list[pending_setting_choice].action(
                    menu,
                    row->choices->list[pending_setting_choice].arg
                );
            }
            pending_remove_background = false;
            show_setting_change_confirmation = false;
            sound_play_effect(SFX_ENTER);
        } else if (menu->actions.back) {
            pending_remove_background = false;
            show_setting_change_confirmation = false;
            sound_play_effect(SFX_EXIT);
        }
        return;
    }

    if (ui_components_context_menu_process(menu, &options_context_menu)) {
        return;
    }

    if (show_bgm_track_selection_menu) {
        ui_components_context_menu_process(menu, &bgm_track_selection_context_menu);
        if (menu->actions.back) {
            show_bgm_track_selection_menu = false;
        }
        return;
    }

    const settings_tab_t *tab = &settings_tabs[selected_settings_tab];

    if (menu->actions.go_left) {
        selected_settings_tab = (selected_settings_tab + SETTINGS_TAB_COUNT - 1) % SETTINGS_TAB_COUNT;
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.go_right) {
        selected_settings_tab = (selected_settings_tab + 1) % SETTINGS_TAB_COUNT;
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.go_up && tab->row_count > 0) {
        if (menu->settings.wrap_file_list_scrolling) {
            selected_settings_rows[selected_settings_tab] =
                (selected_settings_rows[selected_settings_tab] + tab->row_count - 1) % tab->row_count;
        } else if (selected_settings_rows[selected_settings_tab] > 0) {
            selected_settings_rows[selected_settings_tab]--;
        }
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_down && tab->row_count > 0) {
        if (menu->settings.wrap_file_list_scrolling) {
            selected_settings_rows[selected_settings_tab] =
                (selected_settings_rows[selected_settings_tab] + 1) % tab->row_count;
        } else if (selected_settings_rows[selected_settings_tab] < tab->row_count - 1) {
            selected_settings_rows[selected_settings_tab]++;
        }
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.enter && tab->row_count > 0) {
        int selected_row = selected_settings_rows[selected_settings_tab];
        const settings_row_t *row = &tab->rows[selected_row];
        if (row->choices) {
            if (row->choices == &set_bgm_track_type_context_menu) {
                ui_components_context_menu_init(&bgm_track_selection_context_menu);
                ui_components_context_menu_show(&bgm_track_selection_context_menu);
                bgm_track_selection_context_menu.row_selected = row->choices->get_default_selection(menu);
                show_bgm_track_selection_menu = true;
            } else {
                int current_value = row->choices->get_default_selection(menu);
                pending_settings_tab = selected_settings_tab;
                pending_settings_row = selected_row;
                pending_setting_choice = current_value + 1;
                if (row->choices->list[pending_setting_choice].text == NULL) {
                    pending_setting_choice = 0;
                }
                show_setting_change_confirmation = true;
            }
            sound_play_effect(SFX_SETTING);
        } else if (row->action) {
            pending_settings_tab = selected_settings_tab;
            pending_settings_row = selected_row;
            pending_setting_choice = -1;
            show_setting_change_confirmation = true;
            sound_play_effect(SFX_SETTING);
        }
    } else if (menu->actions.back) {
        menu->next_mode = MENU_MODE_BROWSER;
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.options) {
        sound_play_effect(SFX_SETTING);
        ui_components_context_menu_show(&options_context_menu);
    }
}

static void draw (menu_t *menu, surface_t *d) {
    if (theme_is_nextui()) {
        draw_nextui(menu, d);
        return;
    }

    rdpq_attach(d, NULL);

    ui_components_background_draw();
    const settings_tab_t *tab = &settings_tabs[selected_settings_tab];
    populate_settings_list(menu, tab);

    ui_components_tabs_draw(
        settings_tab_labels,
        SETTINGS_TAB_COUNT,
        selected_settings_tab,
        (VISIBLE_AREA_X1 - VISIBLE_AREA_X0) / (float)SETTINGS_TAB_COUNT
    );
    ui_components_layout_draw_tabbed();
    ui_components_file_list_draw(
        settings_entries,
        tab->row_count,
        selected_settings_rows[selected_settings_tab],
        SETTINGS_MAX_ROWS,
        false,
        "Setting                       Value",
        NULL
    );

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_LEFT, VALIGN_TOP,
        "A: Change\n"
        "B: Exit"
    );

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_RIGHT, VALIGN_TOP,
        "R: Options"
    );

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_CENTER, VALIGN_TOP,
        "◀ Tabs ▶ | ▼/▲: Settings"
    );

    if (show_bgm_track_selection_menu) {
        ui_components_context_menu_draw(&bgm_track_selection_context_menu);
    } else {
        ui_components_context_menu_draw(&options_context_menu);
    }

    if (show_message_reset_settings) {
        ui_components_messagebox_draw(
            "Reset settings?\n\n"
            "A: Yes, B: Back"
        );
    } else if (show_setting_change_confirmation) {
        if (pending_remove_background) {
            ui_components_messagebox_draw(
                "Remove the background image?\n\n"
                "A: Yes        B: No"
            );
        } else {
            const settings_row_t *row = &settings_tabs[pending_settings_tab].rows[pending_settings_row];
            if (row->description) {
                int current_value = row->choices->get_default_selection(menu);
                ui_components_messagebox_draw(
                    "Change %s from %s to %s?\n\n"
                    "%s\n\n"
                    "A: Yes        B: No",
                    row->label,
                    row->choices->list[current_value].text,
                    row->choices->list[pending_setting_choice].text,
                    row->description
                );
            } else {
                int current_value = row->choices->get_default_selection(menu);
                ui_components_messagebox_draw(
                    "Change %s from %s to %s?\n\n"
                    "A: Yes        B: No",
                    row->label,
                    row->choices->list[current_value].text,
                    row->choices->list[pending_setting_choice].text
                );
            }
        }
    }

    rdpq_detach_show();
}


void view_settings_init (menu_t *menu) {
    (void)menu;
    show_message_reset_settings = false;
    show_setting_change_confirmation = false;
    pending_remove_background = false;
    selected_settings_tab = 0;
    pending_settings_tab = 0;
    pending_settings_row = 0;
    pending_setting_choice = -1;
    for (int i = 0; i < SETTINGS_TAB_COUNT; i++) {
        selected_settings_rows[i] = 0;
    }
    ui_components_context_menu_init(&options_context_menu);

    // Under the NextUI theme, Start opens Settings from several list views;
    // remember which one so B returns there. Arriving from anywhere else
    // (e.g. back out of a settings sub-screen like RTC) keeps the last origin.
    switch (menu->previous_mode) {
        case MENU_MODE_BROWSER:
        case MENU_MODE_COLLECTIONS:
        case MENU_MODE_COLLECTION:
        case MENU_MODE_HISTORY:
        case MENU_MODE_FAVORITE:
            nextui_origin_mode = menu->previous_mode;
            break;
        default:
            break;
    }
}

void view_settings_display (menu_t *menu, surface_t *display) {
    process(menu);
    
    draw(menu, display);
}
