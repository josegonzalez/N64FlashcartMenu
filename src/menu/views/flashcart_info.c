#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"
#include "../sound.h"
#include <libcart/cart.h>


static inline const char *format_boolean_type (bool bool_value) {
    return bool_value ? "Supported" : "Unsupported";
}

static const char *format_cart_type () {
    switch (cart_type) {
        case CART_CI:
            return "64drive";

        case CART_EDX:
            return "Series X EverDrive-64";

        case CART_ED:
            return "Series V EverDrive-64";

        case CART_SC:
            return "SummerCart64";

        default:        // Probably emulator
            return "Emulator?";
    }
}

static const char *format_cart_version () {
    flashcart_firmware_version_t version = flashcart_get_firmware_version();
    static char buffer[16];
    snprintf(buffer, sizeof(buffer), "%u.%u.%lu", version.major, version.minor, version.revision);
    return buffer;
}

static void process (menu_t *menu) {
    if (menu->actions.back) {
        sound_play_effect(SFX_EXIT);
        menu->next_mode = (menu->previous_mode == MENU_MODE_SETTINGS_EDITOR) ? MENU_MODE_SETTINGS_EDITOR : MENU_MODE_BROWSER;
    }
}

static void draw (menu_t *menu, surface_t *d) {
    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_layout_draw();

    if (theme_is_nextui()) {
        ui_components_nextui_title_pill_draw(false, "Flashcart Information");

        float row_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + (NEXTUI_BUTTON_MARGIN * 2);
        float right_edge = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING;
        ui_components_nextui_row_draw(row_y + (0 * 30), "Type", format_cart_type(), right_edge);
        ui_components_nextui_row_draw(row_y + (1 * 30), "Firmware version", format_cart_version(), right_edge);
        ui_components_nextui_row_draw(row_y + (2.5 * 30), "Virtual 64DD", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_64DD)), right_edge);
        ui_components_nextui_row_draw(row_y + (3.5 * 30), "Real Time Clock", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_RTC)), right_edge);
        ui_components_nextui_row_draw(row_y + (4.5 * 30), "USB Debugging", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_USB)), right_edge);
        ui_components_nextui_row_draw(row_y + (5.5 * 30), "Automatic CIC", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_AUTO_CIC)), right_edge);
        ui_components_nextui_row_draw(row_y + (6.5 * 30), "Region Detection", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_AUTO_REGION)), right_edge);
        ui_components_nextui_row_draw(row_y + (7.5 * 30), "Save Writeback", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_SAVE_WRITEBACK)), right_edge);
        ui_components_nextui_row_draw(row_y + (8.5 * 30), "Auto F/W Updates", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_BIOS_UPDATE_FROM_MENU)), right_edge);
        ui_components_nextui_row_draw(row_y + (9.5 * 30), "Fast ROM Reboots", format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_ROM_REBOOT_FAST)), right_edge);
    } else {
    ui_components_main_text_draw(
        STL_DEFAULT,
        ALIGN_CENTER, VALIGN_TOP,
        "FLASHCART INFORMATION"
        "\n"
        "\n"
    );

    ui_components_main_text_draw(
        STL_DEFAULT,
        ALIGN_LEFT, VALIGN_TOP,
        "\n"
        "\n"
        "Type:\n"
        "  %s\n\n"
        "Firmware:\n"
        "  Version: %s\n\n"
        "Features:\n"
        "  Virtual 64DD:     %s.\n"
        "  Real Time Clock:  %s.\n"
        "  USB Debugging:    %s.\n"
        "  Automatic CIC:    %s.\n"
        "  Region Detection: %s.\n"
        "  Save Writeback:   %s.\n"
        "  Auto F/W Updates: %s.\n"
        "  Fast ROM Reboots: %s.\n"
        "\n\n",
        format_cart_type(),
        format_cart_version(),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_64DD)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_RTC)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_USB)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_AUTO_CIC)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_AUTO_REGION)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_SAVE_WRITEBACK)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_BIOS_UPDATE_FROM_MENU)),
        format_boolean_type(flashcart_has_feature(FLASHCART_FEATURE_ROM_REBOOT_FAST))

        //TODO: display the battery and temperature information (if available).
        //format_diagnostic_data(flashcart_has_feature(FLASHCART_FEATURE_DIAGNOSTIC_DATA))
    );
    }

    if (theme_is_nextui()) {
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    } else {
        ui_components_actions_bar_text_draw(
            STL_DEFAULT,
            ALIGN_LEFT, VALIGN_TOP,
            "\n"
            "B: Back"
        );
    }

    rdpq_detach_show();
}


void view_flashcart_info_init (menu_t *menu) {
    // Nothing to initialize (yet)
}

void view_flashcart_info_display (menu_t *menu, surface_t *display) {
    process(menu);
    draw(menu, display);
}
