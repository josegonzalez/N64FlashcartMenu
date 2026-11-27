## Menu Settings

N64FlashcartMenu automatically creates a `config.ini` file in `sd:/menu/`, which contains various settings that can be set within the menu's Settings editor.
If required, you can manually adjust the file (required for some advanced settings) on the SD card using your computer.

### Using the Settings Editor

Press `START` in the File Browser to open the settings menu, then select `Menu settings` to open the Settings Editor.

- Use `C or D-Pad Left` and `C or D-Pad Right` to switch between the General, Browser, Audio, and System tabs. Builds with beta settings enabled also have a Beta tab for beta-only options.
- Use `C or D-Pad Up` and `C or D-Pad Down` to select a setting.
- Press `A` to review and confirm a setting change; press `B` to cancel.
- Press `B` to return to the File Browser.
- Press `R` to open Settings Options, where you can reset settings or remove the background.

Under the [NextUI theme](./20_nextui_theme.md#settings), `Start` opens the same tabs directly in the NextUI style; `A` changes a value without a confirmation prompt (PAL60 Mode still asks).

### Menu Theme

On the General tab. Switches between the classic look and the [NextUI theme](./20_nextui_theme.md). This setting is `classic` by default.

### Menu Colors

NextUI theme only, on the General tab. Opens the NextUI theme's color editor: pick one of the built-in or SD-card palettes, or edit any of the seven theme colors directly. Changes apply immediately. The colors are stored in `config.ini` as `theme_color1` through `theme_color7` (RGB hex) plus `theme_palette`; the older `theme_accent_color` key is still honored. See [Colors and palettes](./20_nextui_theme.md#colors-and-palettes) for details and the palette file format.

### Show Hidden Files

Shows any N64FlashcartMenu system-related and hidden files/folders. This setting is OFF by default.

> [!WARNING]
> FAT hidden attributes are **not currently honored**: the check exists in the code but is disabled, so files hidden with the methods below still appear in the browser. Files and folders whose names start with a dot are hidden, as are the system-related entries listed above. The instructions below are kept for when the FAT attribute check is re-enabled.

#### Setting Hidden Attribute on Windows

1. Right-click the file or folder you want to hide.
2. Select **Properties**.
3. In the **General** tab, check the **Hidden** checkbox.
4. Click **Apply** and then **OK**.

#### Setting Hidden Attribute on Linux

Use the `fatattr` command-line tool to manage FAT attributes:

```bash
# Set a file or folder as hidden
fatattr +h /path/to/file

# Remove the hidden attribute
fatattr -h /path/to/file

# View current attributes
fatattr /path/to/file
```

#### Setting Hidden Attribute on macOS

Use the `chflags` command-line tool to manage FAT attributes:

```bash
# Set a file or folder as hidden
chflags hidden /path/to/file

# Remove the hidden attribute
chflags nohidden /path/to/file

# View current attributes
ls -lO /path/to/file
```

### Show Only Supported Files

Hides files the menu cannot load or open (anything that is not a ROM, disk image, save, cheat, patch, image, music, text or archive file). Directories are always shown. This setting is OFF by default and applies to both themes.

### Wrap File List

Makes the file browser wrap around when you scroll past the first or last entry instead of stopping there. This setting is OFF by default and governs the **classic** browser.

The NextUI theme always wraps at the list edges, regardless of this setting - wrapping is part of the theme's navigation feel. The setting still applies to the NextUI browser when fast-scrolling with the C buttons.

### Show Full ROM Descriptions

On the General tab. When a game's `metadata.ini` names a full description file (`long-desc`), pressing `Down` on its ROM load screen opens the complete text in a scrollable viewer; `B` returns to the load screen. The classic load screen marks such games with `... ▼` after the short description, and the NextUI load screen shows a `Down: full description` cue. This setting is OFF by default.

### Remove Background

Clears a background image previously set from the image viewer. See [Background Images](./16_background_images.md).

### Use Save Folders

Controls whether N64FlashcartMenu should use `/saves` folders to store ROM save data. This setting is ON by default.
ON: ROM saves are saved in separate subfolders (called `\saves`, will create one `\saves` subfolder per folder).
OFF: ROM saves are saved alongside the ROM file.

### Sound Effects

The menu has default sound effects to improve the user experience. See the [sound documentation](./40_sound.md) for details. This setting is OFF by default.

### Background Music

Background Music turns menu music on or off and is OFF by default. Background Music Track selects between Flying Dreams, Warm Waves, Blue Horizon, and White Stones; Flying Dreams is selected by default.

### Fast ROM reboots

Certain flashcarts support the ability to use the N64 `RESET` button for re-loading the last game, rather than returning to the menu. When enabled (and if supported by your flashcart), the power switch must be toggled to return to the menu.

> [!TIP]
> if a USB cable is connected to the flashcart, the last game will continue to be re-loaded. If debugging the menu, make sure this option is off!

Fast Rebooting a 64DD disk once will result in a blank screen. Twice will return to menu. This is expected until disk swapping is implemented.
This setting is OFF by default.
