## File Browser

<!-- Could use a beauty screenshot here -->

The File Browser allows you to navigate and manage files on your N64 flashcart. Below are the key features and instructions on how to use the File Browser effectively.

### Features

- **File and folder navigation**: Browse through directories and files on your flashcart.
- **File operations**: Perform operations such as delete, show properties and add to favorites.
- **File information**: View detailed information about each file, including size and date modified.
- **Load files**: Load files from the file system.
- **Extract files**: Extract files from ZIP archives.
- **Switching tabs**: Switch between the file browser, favorites and history tabs.
- **Hide (system) files and folders**: Hides specific files/folders from view. See [menu settings documentation](./32_menu_settings.md#show-hidden-files).

### Large folders on a Jumper Pak

Without an Expansion Pak, the browser caps a directory listing at 1024 entries and a ZIP archive at 512 entries, so that scanning a very large folder cannot exhaust memory. Opening a folder past the cap shows an error suggesting an Expansion Pak rather than failing silently. With an Expansion Pak fitted there is no cap.

### Recognised emulator ROM types

Alongside N64 ROMs, disk images, saves, cheats, patches, images, music, text and archives, the browser recognises emulator ROMs with the extensions `nes`, `sfc`, `smc`, `gb`, `gbc`, `sms`, `gg`, `sg`, `chf`, `rzx`, `mx1`, `mx2` and `emu`. These count as supported files, so they stay visible when [Show Only Supported Files](./32_menu_settings.md#show-only-supported-files) is enabled. Images can be PNG or JPEG (`png`, `jpg`, `jpeg`) and open in the image viewer.
### Usage Instructions

<!-- Maybe all the Control pages could be merged into this section? -->

1. **Navigating Files**:
   - Use the directional `Up` and `Down` buttons (`C-Up` and `C-Down` for fast scrolling) to move through the list of files and directories.
   - Press the `A` Button to open a directory or load a supported file.

2. **Performing File Operations**:
   - Highlight the file or directory you want to operate on.
   - Press the `R` Button to open the operations menu.
   - Select the desired operation (show properties, add to favorites, delete, set as default, extract) and follow the on-screen prompts.

3. **Viewing Settings menu**:
   - Press the `Z` Button to display the menu.

4. **Switching tabs**:
   - Press the `C-Right` and `C-Left` Buttons to switch between the file browser, favorites and history tabs.
   - With the [NextUI theme](./20_nextui_theme.md) enabled there are no tabs: History and Favorites appear as folders at the SD card root whenever they have content, and `Left`/`Right` page through the list instead.

5. **Extract files**:
   - Press the `A` Button on a ZIP file to open the archive.
   - Navigate to the file you want to extract.
   - Press the `A` Button to open the file info and press `A` again to extract the file.
