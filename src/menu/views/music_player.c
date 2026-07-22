#include "../mp3_player.h"
#include "../sound.h"
#include "../ui_components/constants.h"
#include "../ui_components/theme.h"
#include "views.h"


#define SEEK_SECONDS        (5)
#define SEEK_SECONDS_FAST   (60)


static char *convert_error_message (mp3player_err_t err) {
    switch (err) {
        case MP3PLAYER_ERR_OUT_OF_MEM: return "MP3 player failed due to insufficient memory";
        case MP3PLAYER_ERR_IO: return "I/O error during MP3 playback";
        case MP3PLAYER_ERR_NO_FILE: return "No MP3 file is loaded";
        case MP3PLAYER_ERR_INVALID_FILE: return "Invalid MP3 file";
        default: return "Unknown MP3 player error";
    }
}

static void format_elapsed_duration (char *buffer, float elapsed, float duration) {
    strcpy(buffer, "");

    if (duration >= 3600) {
        sprintf(buffer + strlen(buffer), "%02ld:", (uint32_t) (elapsed) / 3600);
    }
    sprintf(buffer + strlen(buffer), "%02ld:%02ld", ((uint32_t) (elapsed) % 3600) / 60, (uint32_t) (elapsed) % 60);

    strcat(buffer, " / ");

    if (duration >= 3600) {
        sprintf(buffer + strlen(buffer), "%02ld:", (uint32_t) (duration) / 3600);
    }
    sprintf(buffer + strlen(buffer), "%02ld:%02ld", ((uint32_t) (duration) % 3600) / 60, (uint32_t) (duration) % 60);
}


static void process (menu_t *menu) {
    mp3player_err_t err;

    err = mp3player_process();
    if (err != MP3PLAYER_OK) {
        menu_show_error(menu, convert_error_message(err));
    } else if (menu->actions.back) {
        sound_play_effect(SFX_EXIT);
        menu->next_mode = MENU_MODE_BROWSER;
    } else if (menu->actions.enter) {
        err = mp3player_toggle();
        if (err != MP3PLAYER_OK) {
            menu_show_error(menu, convert_error_message(err));
        }
        sound_play_effect(SFX_ENTER);
    } else if (menu->actions.go_left || menu->actions.go_right) {
        int seconds = menu->actions.go_fast ? SEEK_SECONDS_FAST : SEEK_SECONDS;
        err = mp3player_seek(menu->actions.go_left ? (-seconds) : seconds);
        if (err != MP3PLAYER_OK) {
            menu_show_error(menu, convert_error_message(err));
        }
    }
}

static void draw (menu_t *menu, surface_t *d) {
    rdpq_attach(d, NULL);

    ui_components_background_draw();

    ui_components_layout_draw();

    ui_components_seekbar_draw(mp3player_get_progress());

    if (!theme_is_nextui()) {
        ui_components_main_text_draw(
            STL_DEFAULT,
            ALIGN_CENTER, VALIGN_TOP,
            "MUSIC PLAYER\n"
            "\n"
            "%s",
            menu->browser.entry->name
        );
    }

    char formatted_track_elapsed_length[64];

    format_elapsed_duration(
        formatted_track_elapsed_length,
        mp3player_get_duration() * mp3player_get_progress(),
        mp3player_get_duration()
    );

    if (theme_is_nextui()) {
        char clean_name[256];
        theme_display_name(menu->browser.entry->name, clean_name, sizeof(clean_name));
        ui_components_nextui_title_pill_draw(false, clean_name);

        char formatted_bitrate[24];
        char formatted_samplerate[24];
        snprintf(formatted_bitrate, sizeof(formatted_bitrate), "%.0f kbps", mp3player_get_bitrate() / 1000);
        snprintf(formatted_samplerate, sizeof(formatted_samplerate), "%d Hz", mp3player_get_samplerate());

        float row_y = VISIBLE_AREA_Y0 + NEXTUI_PILL_HEIGHT + (NEXTUI_BUTTON_MARGIN * 2);
        float right_edge = VISIBLE_AREA_X1 - NEXTUI_BUTTON_PADDING;
        ui_components_nextui_row_draw(row_y + (0 * 32), "Elapsed / length", formatted_track_elapsed_length, right_edge);
        ui_components_nextui_row_draw(row_y + (1 * 32), "Average bitrate", formatted_bitrate, right_edge);
        ui_components_nextui_row_draw(row_y + (2 * 32), "Samplerate", formatted_samplerate, right_edge);
    } else {
        ui_components_main_text_draw(
            STL_DEFAULT,
            ALIGN_LEFT, VALIGN_TOP,
            "\n"
            "\n"
            "\n"
            "\n"
            " Track elapsed / length:\n"
            "  %s\n"
            "\n"
            " Average bitrate:\n"
            "  %.0f kbps\n"
            "\n"
            " Samplerate:\n"
            "  %d Hz",
            formatted_track_elapsed_length,
            mp3player_get_bitrate() / 1000,
            mp3player_get_samplerate()
        );
    }

    if (theme_is_nextui()) {
        ui_components_nextui_hint_group_draw(false, (ui_components_nextui_hint_t []) {
            { "A", mp3player_is_playing() ? "PAUSE" : "PLAY" },
        }, 1);
        ui_components_nextui_hint_group_draw(true, (ui_components_nextui_hint_t []) {
            { "B", "BACK" },
        }, 1);
    } else {
        ui_components_actions_bar_text_draw(
            STL_DEFAULT,
            ALIGN_LEFT, VALIGN_TOP,
            "A: %s\n"
            "B: Exit\n",
            mp3player_is_playing() ? "Pause" : mp3player_is_finished() ? "Play again" : "Play"
        );

        ui_components_actions_bar_text_draw(
            STL_DEFAULT,
            ALIGN_CENTER, VALIGN_TOP,
            "◀ Rewind | Fast forward ▶\n"
        );
    }

    rdpq_detach_show();
}

static void deinit (void) {
    sound_init_default();
    mp3player_deinit();
}


void view_music_player_init (menu_t *menu) {
    mp3player_err_t err;

    err = mp3player_init();
    if (err != MP3PLAYER_OK) {
        menu_show_error(menu, convert_error_message(err));
        mp3player_deinit();
        return;
    }

    path_t *path = path_clone_push(menu->browser.directory, menu->browser.entry->name);

    err = mp3player_load(path_get(path));
    if (err != MP3PLAYER_OK) {
        menu_show_error(menu, convert_error_message(err));
        mp3player_deinit();
    } else {
        sound_init_mp3_playback();
        mp3player_mute(false);
        err = mp3player_play();
        if (err != MP3PLAYER_OK) {
            menu_show_error(menu, convert_error_message(err));
            mp3player_deinit();
        }
    }

    path_free(path);
}

void view_music_player_display (menu_t *menu, surface_t *display) {
    process(menu);

    draw(menu, display);

    if (menu->next_mode != MENU_MODE_MUSIC_PLAYER) {
        deinit();
    }
}
