#include <libdragon.h>

#include "actions.h"


#define ACTIONS_REPEAT_DELAY    (8)


static int dir_repeat_delay;
static joypad_8way_t last_dir = JOYPAD_8WAY_NONE;


static void actions_clear (menu_t *menu) {
    menu->actions.go_up = false;
    menu->actions.go_down = false;
    menu->actions.go_left = false;
    menu->actions.go_right = false;
    menu->actions.go_fast = false;

    menu->actions.enter = false;
    menu->actions.back = false;
    menu->actions.options = false;
    menu->actions.settings = false;
    menu->actions.lz_context = false;
}

static void actions_update_direction (menu_t *menu) {
    joypad_8way_t held_dir = JOYPAD_8WAY_NONE;
    joypad_8way_t fast_dir = JOYPAD_8WAY_NONE;

    JOYPAD_PORT_FOREACH (i) {
        held_dir = joypad_get_direction(i, JOYPAD_2D_DPAD | JOYPAD_2D_STICK);
        fast_dir = joypad_get_direction(i, JOYPAD_2D_C);
        if (held_dir != JOYPAD_8WAY_NONE || fast_dir != JOYPAD_8WAY_NONE) {
            break;
        }
    }

    if (fast_dir != JOYPAD_8WAY_NONE) {
        held_dir = fast_dir;
        menu->actions.go_fast = true;
    }

    joypad_8way_t final_dir = held_dir;

    if ((last_dir != held_dir) && (last_dir == JOYPAD_8WAY_NONE)) {
        dir_repeat_delay = ACTIONS_REPEAT_DELAY;
    } else if (dir_repeat_delay > 0) {
        final_dir = JOYPAD_8WAY_NONE;
    }

    switch (final_dir) {
        case JOYPAD_8WAY_NONE:
            break;
        case JOYPAD_8WAY_RIGHT:
            menu->actions.go_right = true;
            break;
        case JOYPAD_8WAY_UP_RIGHT:
            menu->actions.go_up = true;
            menu->actions.go_right = true;
            break;
        case JOYPAD_8WAY_UP:
            menu->actions.go_up = true;
            break;
        case JOYPAD_8WAY_UP_LEFT:
            menu->actions.go_up = true;
            menu->actions.go_left = true;
            break;
        case JOYPAD_8WAY_LEFT:
            menu->actions.go_left = true;
            break;
        case JOYPAD_8WAY_DOWN_LEFT:
            menu->actions.go_down = true;
            menu->actions.go_left = true;
            break;
        case JOYPAD_8WAY_DOWN:
            menu->actions.go_down = true;
            break;
        case JOYPAD_8WAY_DOWN_RIGHT:
            menu->actions.go_down = true;
            menu->actions.go_right = true;
            break;
    }

    if (dir_repeat_delay > 0) {
        dir_repeat_delay -= 1;
    }

    last_dir = held_dir;
}

static void actions_update_buttons (menu_t *menu) {    
    joypad_buttons_t pressed = {0};

    JOYPAD_PORT_FOREACH (i) {
        pressed = joypad_get_buttons_pressed(i);
        if (pressed.raw) {
            break;
        }
    }

    if (pressed.a) {
        menu->actions.enter = true;
    } else if (pressed.b) {
        menu->actions.back = true;
    } else if (pressed.r) {
        menu->actions.options = true;
    } else if (pressed.start) {
        menu->actions.settings = true;
    } else if (pressed.l || pressed.z) {
        menu->actions.lz_context = true;
    }
}


void actions_init (void) {
    JOYPAD_PORT_FOREACH (port) {
        joypad_set_rumble_active(port, false);
    }
}

#ifdef DEV_INPUT_INJECT
/**
 * @brief Development aid: emulator-injected input.
 *
 * A debugger (e.g. ares' NCI `WRITE_CORE_MEMORY`) pokes a bitmask into this
 * word and the next frame processes it as a single button press. Accessed
 * through an uncached pointer because debugger writes bypass the CPU cache;
 * padded and aligned so the word owns its whole cache line and cannot be
 * clobbered by a neighboring writeback. Bits: 0 up, 1 down, 2 left,
 * 3 right, 4 fast, 5 enter (A), 6 back (B), 7 options (R),
 * 8 settings (Start), 9 L/Z context.
 */
uint32_t dev_input_inject[4] __attribute__((aligned(16)));

static void actions_apply_injected (menu_t *menu) {
    volatile uint32_t *inject = (volatile uint32_t *) (UncachedAddr(&dev_input_inject[0]));
    uint32_t bits = *inject;
    if (!bits) {
        return;
    }
    *inject = 0;

    if (bits & (1 << 0)) { menu->actions.go_up = true; }
    if (bits & (1 << 1)) { menu->actions.go_down = true; }
    if (bits & (1 << 2)) { menu->actions.go_left = true; }
    if (bits & (1 << 3)) { menu->actions.go_right = true; }
    if (bits & (1 << 4)) { menu->actions.go_fast = true; }
    if (bits & (1 << 5)) { menu->actions.enter = true; }
    if (bits & (1 << 6)) { menu->actions.back = true; }
    if (bits & (1 << 7)) { menu->actions.options = true; }
    if (bits & (1 << 8)) { menu->actions.settings = true; }
    if (bits & (1 << 9)) { menu->actions.lz_context = true; }
}
#endif

void actions_update (menu_t *menu) {
    joypad_poll();

    actions_clear(menu);
    actions_update_direction(menu);
    actions_update_buttons(menu);

#ifdef DEV_INPUT_INJECT
    actions_apply_injected(menu);
#endif
}
