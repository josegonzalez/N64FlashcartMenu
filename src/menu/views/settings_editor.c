#include <stdbool.h>
#include "../fonts.h"
#include "../sound.h"
#include "../settings.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"

static bool show_message_reset_settings = false;
static int nextui_selected_row = 0;

static const char *format_switch (bool state) {
    switch (state) {
        case true: return "On";
        case false: return "Off";
    }
}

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

static component_context_menu_t options_context_menu = { .list = {
    { .text = "Menu Theme", .submenu = &set_theme_type_context_menu },
    { .text = "Show Hidden Files", .submenu = &set_protected_entries_type_context_menu },
    { .text = "Only Supported Files", .submenu = &set_show_only_supported_files_type_context_menu },
    { .text = "Sound Effects", .submenu = &set_soundfx_enabled_type_context_menu },
    { .text = "Background Music", .submenu = &set_bgm_enabled_type_context_menu },
    { .text = "Use Saves Folder", .submenu = &set_use_saves_folder_type_context_menu },
    { .text = "Show Saves Folder", .submenu = &set_show_saves_folder_type_context_menu },
    { .text = "Show Save Files", .submenu = &set_show_save_files_type_context_menu },
    { .text = "Show Cheat Files", .submenu = &set_show_cheat_files_type_context_menu },
    { .text = "PAL60 Mode", .submenu = &set_pal60_type_context_menu },
    { .text = "Wrap File List", .submenu = &set_wrap_file_list_scrolling_context_menu },
    #ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    { .text = "ROM Loading Bar", .submenu = &set_loading_progress_bar_enabled_context_menu },
#else
    { .text = "Fast Reboot ROM", .submenu = &set_use_rom_fast_reboot_context_menu },
#endif
#ifdef BETA_SETTINGS
    { .text = "Hide ROM Extensions", .submenu = &set_show_browser_file_extensions_context_menu },
    { .text = "Hide ROM Tags", .submenu = &set_show_browser_rom_tags_context_menu },
    { .text = "Rumble Feedback", .submenu = &set_rumble_enabled_type_context_menu },
    // { .text = "Restore Defaults", .action = set_use_default_settings },
#endif
    { .text = "Remove Background", .action = remove_background_image },

    COMPONENT_CONTEXT_MENU_LIST_END,
}};


/** @brief Kind of a NextUI settings row. */
typedef enum {
    ROW_TOGGLE, /**< Boolean setting toggled with A / left / right */
    ROW_THEME,  /**< The Classic/NextUI theme selector */
    ROW_VIEW,   /**< Opens another view (RTC, credits, info screens) */
} settings_row_kind_t;

/** @brief One row of the NextUI settings list. */
typedef struct {
    const char *name;
    const char *description;
    settings_row_kind_t kind;
    bool (*get)(menu_t *menu);
    void (*set)(menu_t *menu, void *arg);
    menu_mode_t view_mode;
} settings_row_t;

static bool get_protected_entries (menu_t *menu) { return menu->settings.show_protected_entries; }
static bool get_show_only_supported_files (menu_t *menu) { return menu->settings.show_only_supported_files; }
static bool get_soundfx_enabled (menu_t *menu) { return menu->settings.soundfx_enabled; }
static bool get_bgm_enabled (menu_t *menu) { return menu->settings.bgm_enabled; }
static bool get_use_saves_folder (menu_t *menu) { return menu->settings.use_saves_folder; }
static bool get_show_saves_folder (menu_t *menu) { return menu->settings.show_saves_folder; }
static bool get_show_save_files (menu_t *menu) { return menu->settings.show_save_files; }
static bool get_show_cheat_files (menu_t *menu) { return menu->settings.show_cheat_files; }
static bool get_pal60 (menu_t *menu) { return menu->settings.pal60_enabled; }
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
static bool get_loading_progress_bar (menu_t *menu) { return menu->settings.loading_progress_bar_enabled; }
#else
static bool get_rom_fast_reboot (menu_t *menu) { return menu->settings.rom_fast_reboot_enabled; }
#endif
#ifdef BETA_SETTINGS
static bool get_show_browser_file_extensions (menu_t *menu) { return menu->settings.show_browser_file_extensions; }
static bool get_show_browser_rom_tags (menu_t *menu) { return menu->settings.show_browser_rom_tags; }
static bool get_rumble_enabled (menu_t *menu) { return menu->settings.rumble_enabled; }
#endif

static const settings_row_t nextui_rows[] = {
    { "Date-Time Settings", "Adjust the real time clock", ROW_VIEW, NULL, NULL, MENU_MODE_RTC },
    { "Menu Information", "Version and credits", ROW_VIEW, NULL, NULL, MENU_MODE_CREDITS },
    { "Flashcart Information", "Details about the flashcart", ROW_VIEW, NULL, NULL, MENU_MODE_FLASHCART },
    { "N64 Information", "Details about the console", ROW_VIEW, NULL, NULL, MENU_MODE_SYSTEM_INFO },
    { "Menu Theme", "Switch between the Classic and NextUI look", ROW_THEME, NULL, set_theme_type, 0 },
    { "Menu Colors", "Choose a palette or edit the theme colors", ROW_VIEW, NULL, NULL, MENU_MODE_NEXTUI_COLORS },
    { "Show Hidden Files", "Show system files and hidden entries in the browser", ROW_TOGGLE, get_protected_entries, set_protected_entries_type, 0 },
    { "Show Only Supported Files", "Hide files the menu cannot load or open", ROW_TOGGLE, get_show_only_supported_files, set_show_only_supported_files_type, 0 },
    { "Sound Effects", "Play sounds when navigating the menu", ROW_TOGGLE, get_soundfx_enabled, set_soundfx_enabled_type, 0 },
    { "Background Music", "Play music while in the menu", ROW_TOGGLE, get_bgm_enabled, set_bgm_enabled_type, 0 },
    { "Use Saves Folder", "Store ROM saves in a separate saves folder", ROW_TOGGLE, get_use_saves_folder, set_use_saves_folder_type, 0 },
    { "Show Saves Folder", "Show the saves folder in the browser", ROW_TOGGLE, get_show_saves_folder, set_show_saves_folder_type, 0 },
    { "Show Save Files", "Show save files in the browser", ROW_TOGGLE, get_show_save_files, set_show_save_files_type, 0 },
    { "Show Cheat Files", "Show cheat files in the browser", ROW_TOGGLE, get_show_cheat_files, set_show_cheat_files_type, 0 },
    { "PAL60 Mode", "Use a 60 Hz signal on PAL consoles. May blank some displays", ROW_TOGGLE, get_pal60, set_pal60_type, 0 },
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    { "ROM Loading Bar", "Show a progress bar while loading a ROM", ROW_TOGGLE, get_loading_progress_bar, set_loading_progress_bar_enabled_type, 0 },
#else
    { "Fast Reboot ROM", "Reset button reloads the last game instead of the menu", ROW_TOGGLE, get_rom_fast_reboot, set_use_rom_fast_reboot_enabled_type, 0 },
#endif
#ifdef BETA_SETTINGS
    { "Hide ROM Extensions", "Hide file extensions in the browser", ROW_TOGGLE, get_show_browser_file_extensions, set_show_browser_file_extensions_type, 0 },
    { "Hide ROM Tags", "Hide region and version tags in the browser", ROW_TOGGLE, get_show_browser_rom_tags, set_show_browser_rom_tags_type, 0 },
    { "Rumble Feedback", "Rumble on menu actions", ROW_TOGGLE, get_rumble_enabled, set_rumble_enabled_type, 0 },
#endif
};

#define NEXTUI_SETTINGS_ROW_TOTAL (sizeof(nextui_rows) / sizeof(nextui_rows[0]))

static void nextui_row_activate (menu_t *menu, const settings_row_t *row) {
    switch (row->kind) {
        case ROW_TOGGLE:
            row->set(menu, (void *)(uintptr_t)(!row->get(menu)));
            sound_play_effect(SFX_SETTING);
            break;
        case ROW_THEME:
            row->set(menu, (void *)(uintptr_t)(!theme_is_nextui()));
            sound_play_effect(SFX_SETTING);
            break;
        case ROW_VIEW:
            menu->next_mode = row->view_mode;
            sound_play_effect(SFX_ENTER);
            break;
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

    int count = NEXTUI_SETTINGS_ROW_TOTAL;

    if (menu->actions.go_up) {
        nextui_selected_row = (nextui_selected_row > 0) ? (nextui_selected_row - 1) : (count - 1);
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.go_down) {
        nextui_selected_row = (nextui_selected_row < (count - 1)) ? (nextui_selected_row + 1) : 0;
        sound_play_effect(SFX_CURSOR);
    } else if (menu->actions.enter || menu->actions.go_left || menu->actions.go_right) {
        const settings_row_t *row = &nextui_rows[nextui_selected_row];
        if (row->kind == ROW_VIEW && !menu->actions.enter) {
            // Left/right only cycles values; views open with A.
        } else {
            nextui_row_activate(menu, row);
        }
    } else if (menu->actions.back) {
        menu->next_mode = nextui_origin_mode;
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.options) {
        show_message_reset_settings = true;
    }
}

static void draw_nextui (menu_t *menu, surface_t *d) {
    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_nextui_title_pill_draw(false, "Settings");

    int count = NEXTUI_SETTINGS_ROW_TOTAL;
    int list_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + NEXTUI_BUTTON_MARGIN;
    int visible_rows = (NEXTUI_HINT_Y - NEXTUI_BUTTON_MARGIN - NEXTUI_SETTINGS_ROW_HEIGHT - list_y) / NEXTUI_SETTINGS_ROW_HEIGHT;

    static int window_start = 0;
    if (nextui_selected_row < window_start) {
        window_start = nextui_selected_row;
    }
    if (nextui_selected_row >= (window_start + visible_rows)) {
        window_start = nextui_selected_row - visible_rows + 1;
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

        const settings_row_t *row = &nextui_rows[row_index];
        float y = list_y + (i * NEXTUI_SETTINGS_ROW_HEIGHT);

        const char *value = "";
        switch (row->kind) {
            case ROW_TOGGLE: value = row->get(menu) ? "On" : "Off"; break;
            case ROW_THEME: value = theme_is_nextui() ? "NextUI" : "Classic"; break;
            case ROW_VIEW: value = ">"; break;
        }

        if (row_index == nextui_selected_row) {
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, VISIBLE_AREA_WIDTH, NEXTUI_SETTINGS_ROW_HEIGHT, theme_accent_color());
            float name_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, row->name);
            ui_components_nextui_pill_draw(NEXTUI_LIST_X, y, name_w + (NEXTUI_BUTTON_PADDING * 2), NEXTUI_SETTINGS_ROW_HEIGHT, theme_color(THEME_COLOR_MAIN));
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_BLACK, NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y, 0, NEXTUI_SETTINGS_ROW_HEIGHT, ALIGN_LEFT, row->name);
        } else {
            ui_components_nextui_pill_text_draw(FNT_NEXTUI_SMALL, STL_DEFAULT, NEXTUI_LIST_X + NEXTUI_BUTTON_PADDING, y, 0, NEXTUI_SETTINGS_ROW_HEIGHT, ALIGN_LEFT, row->name);
        }

        float value_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, value);
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, (row_index == nextui_selected_row) ? STL_DEFAULT : STL_GRAY,
            VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING - value_w, y, 0, NEXTUI_SETTINGS_ROW_HEIGHT,
            ALIGN_LEFT, value
        );
    }

    const settings_row_t *selected = &nextui_rows[nextui_selected_row];
    if (selected->description) {
        float desc_w = ui_components_nextui_text_width(FNT_NEXTUI_SMALL, selected->description);
        ui_components_nextui_pill_text_draw(
            FNT_NEXTUI_SMALL, STL_GRAY,
            DISPLAY_CENTER_X - (desc_w / 2), NEXTUI_HINT_Y - NEXTUI_SETTINGS_ROW_HEIGHT - NEXTUI_BUTTON_MARGIN, 0, NEXTUI_SETTINGS_ROW_HEIGHT,
            ALIGN_LEFT, selected->description
        );
    }

    ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
        { "R", "RESET" },
    }, 1);

    ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
        { "B", "BACK" },
        { "A", "CHANGE" },
    }, 2);

    if (show_message_reset_settings) {
        ui_components_messagebox_draw(
            "Reset settings?\n\n"
            "A: Yes, B: Back"
        );
    }

    rdpq_detach_show();
}

static void process (menu_t *menu) {
    if (theme_is_nextui()) {
        process_nextui(menu);
        return;
    }

    if (ui_components_context_menu_process(menu, &options_context_menu)) {
        return;
    }

    if (menu->actions.enter) {
        if (show_message_reset_settings) {
            settings_reset_to_defaults();
            menu_show_error(menu, "Reboot N64 to take effect!");
            show_message_reset_settings = false;
        } else {
            ui_components_context_menu_show(&options_context_menu);
        }
        sound_play_effect(SFX_SETTING);
    } else if (menu->actions.back) {
        if (show_message_reset_settings) {
            show_message_reset_settings = false;
        } else {
            menu->next_mode = MENU_MODE_BROWSER;
        }
        sound_play_effect(SFX_EXIT);
    } else if (menu->actions.options){
        show_message_reset_settings = true;
    }
}

static void draw (menu_t *menu, surface_t *d) {
    if (theme_is_nextui()) {
        draw_nextui(menu, d);
        return;
    }

    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_layout_draw();

	ui_components_main_text_draw(
        STL_DEFAULT,
        ALIGN_CENTER, VALIGN_TOP,
        "MENU SETTINGS EDITOR\n"
        "\n"
    );

    ui_components_main_text_draw(
        STL_DEFAULT,
        ALIGN_LEFT, VALIGN_TOP,
        "\n\n"
        "  Default Directory : %s\n\n"
        "To change the following menu settings, press 'A':\n"
        "     Show Hidden Files : %s\n"
        "     Sound Effects     : %s\n"
        "     Background Music  : %s\n"
        "     Use Saves folder  : %s\n"
        "     Show Saves folder : %s\n"
        "     Show Save files   : %s\n"
        "     Show Cheat files  : %s\n"
        "*    PAL60 Mode        : %s\n"
        "     Wrap File List    : %s\n"
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
        "     Autoload ROM      : %s\n\n"
        "     ROM Loading Bar   : %s\n"
#else
        "     Fast Reboot ROM   : %s\n"
#endif
#ifdef BETA_SETTINGS
        "     Hide ROM Extension: %s\n"
        "     Hide ROM Tags     : %s\n"
        "     Rumble Feedback   : %s\n"
#endif
        "\n\n"
        "* NOTE: This setting may cause the display to go dark. If you get it wrong, you must manually edit the menu/config.ini on the SD card to re-disable it.\n"
        ,
        menu->settings.default_directory,
        format_switch(menu->settings.show_protected_entries),
        format_switch(menu->settings.soundfx_enabled),
        format_switch(menu->settings.bgm_enabled),
        format_switch(menu->settings.use_saves_folder),
        format_switch(menu->settings.show_saves_folder),
        format_switch(menu->settings.show_save_files),
        format_switch(menu->settings.show_cheat_files),
        format_switch(menu->settings.pal60_enabled),
        format_switch(menu->settings.wrap_file_list_scrolling),
#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
        format_switch(menu->settings.rom_autoload_enabled),
        format_switch(menu->settings.loading_progress_bar_enabled)
#else
        format_switch(menu->settings.rom_fast_reboot_enabled)
#endif
#ifdef BETA_SETTINGS
        ,
        format_switch(menu->settings.show_browser_file_extensions),
        format_switch(menu->settings.show_browser_rom_tags),
        format_switch(menu->settings.rumble_enabled)
#endif
    );

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_LEFT, VALIGN_TOP,
        "A: Change\n"
        "B: Back"
    );

    ui_components_actions_bar_text_draw(
        STL_DEFAULT,
        ALIGN_RIGHT, VALIGN_TOP,
        "R: Reset settings\n"
        "\n"
    );

    ui_components_context_menu_draw(&options_context_menu);

    if (show_message_reset_settings) {
        ui_components_messagebox_draw(
            "Reset settings?\n\n"
            "A: Yes, B: Back"
        );
    }

    rdpq_detach_show();
}


void view_settings_init (menu_t *menu) {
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
