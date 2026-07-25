#include "utils/fs.h"
#include "../../flashcart/flashcart.h"
#include "../ui_components/theme.h"
#include "views.h"
#include <stdlib.h>
#include <string.h>


static void draw (menu_t *menu, surface_t *d) {
    rdpq_attach_clear(d, NULL);
    rdpq_detach_show();
}


void view_startup_init (menu_t *menu) {
    if (flashcart_has_voltage_temperature()) {
        uint16_t voltage_mv;
        int16_t temperature_deci_c;

        if (flashcart_get_voltage_temperature(&voltage_mv, &temperature_deci_c) == FLASHCART_OK && voltage_mv < 3000) {
            menu_show_error(menu, "ERROR: Low voltage detected\n\n"
                                  "The flashcart reports a voltage less than 3.0V.\n"
                                  "\n"
                                  "COMMON CAUSES:\n"
                                  "- Faulty power supply\n"
                                  "- Clone Flashcart modifications."
                                  );
            return;
        }
    }

#ifdef FEATURE_AUTOLOAD_ROM_ENABLED
    // FIXME: rather than use a controller button, would it be better to use the cart button?
    JOYPAD_PORT_FOREACH (port) {
        joypad_poll();
        joypad_buttons_t b_held = joypad_get_buttons_held(port);

        if (menu->settings.rom_autoload_enabled && b_held.start) {
            menu->settings.rom_autoload_enabled = false;
            // set_autoload_type() frees these, so they stay heap strings.
            free(menu->settings.rom_autoload_path);
            menu->settings.rom_autoload_path = strdup("");
            free(menu->settings.rom_autoload_filename);
            menu->settings.rom_autoload_filename = strdup("");
            settings_save(&menu->settings);
        }
    }
    if (menu->settings.rom_autoload_enabled) {
        menu->browser.directory = path_init(menu->storage_prefix, menu->settings.rom_autoload_path);
        menu->load.rom_path = path_clone_push(menu->browser.directory, menu->settings.rom_autoload_filename);
        menu->load_pending.rom_file = true;
        menu->next_mode = MENU_MODE_LOAD_ROM;

        return;
    }
#endif
    
    if (menu->settings.first_run) {
        menu->settings.first_run = false;
        settings_save(&menu->settings);
        menu->next_mode = MENU_MODE_CREDITS;
    }
    else {
        menu->next_mode = MENU_MODE_BROWSER;
    }

#ifdef DEV_INITIAL_MODE
    // Development aid: boot straight into a specific view so emulator-based
    // testing without input injection can screenshot any screen.
    menu->next_mode = DEV_INITIAL_MODE;
#ifdef DEV_INITIAL_ROM
#ifndef DEV_INITIAL_ROM_PATH
#define DEV_INITIAL_ROM_PATH "/games/GoldenEye 007 (USA).z64"
#endif
    // Prime the ROM load screen through the history mechanism so no browser
    // selection is required.
    path_t *dev_rom_path = path_init(menu->storage_prefix, DEV_INITIAL_ROM_PATH);
    bookkeeping_history_add(&menu->bookkeeping, dev_rom_path, NULL, BOOKKEEPING_TYPE_ROM);
    path_free(dev_rom_path);
    menu->load.load_history_id = 0;
    menu->load.rom_path = path_init(menu->storage_prefix, DEV_INITIAL_ROM_PATH);
#endif
#ifdef DEV_INITIAL_COLLECTION
#ifndef DEV_INITIAL_COLLECTION_NAME
#define DEV_INITIAL_COLLECTION_NAME "01) Racing.ini"
#endif
    // Prime the active collection so the contents view can boot directly.
    menu->collection.filename = strdup(DEV_INITIAL_COLLECTION_NAME);
    char collection_title[256];
    theme_display_name(DEV_INITIAL_COLLECTION_NAME, collection_title, sizeof(collection_title));
    menu->collection.title = strdup(collection_title);
    collections_load_items(menu->storage_prefix, DEV_INITIAL_COLLECTION_NAME, menu->collection.items);
#endif
#ifdef DEV_INITIAL_IMAGE
#define DEV_INITIAL_ENTRY
#define DEV_INITIAL_ENTRY_NAME ".media/bg.png"
#endif
#ifdef DEV_INITIAL_ENTRY
#ifndef DEV_INITIAL_ENTRY_NAME
#define DEV_INITIAL_ENTRY_NAME "Menu Jingle.mp3"
#endif
    // Prime a fake highlighted browser entry for views that read it directly.
    menu->browser.list = calloc(1, sizeof(entry_t));
    menu->browser.list[0].name = strdup(DEV_INITIAL_ENTRY_NAME);
    menu->browser.list[0].type = ENTRY_TYPE_MUSIC;
    menu->browser.entries = 1;
    menu->browser.selected = 0;
    menu->browser.entry = &menu->browser.list[0];
    menu->browser.valid = true;
#endif
#endif
}

void view_startup_display (menu_t *menu, surface_t *display) {
    draw(menu, display);
}
