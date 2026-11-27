# Test Plan Matrix

To properly test all variants we need to prove working over all console regions, memory types, flashcarts and commercial carts.

## Testing Dimensions

The N64FlashcartMenu requires comprehensive testing across multiple hardware and software configurations:

- **Console Regions**: NTSC (US/JP), PAL (EU), MPAL (BR)
- **Memory Configurations**: Jumper Pak (4MB), Expansion Pak (8MB)
- **Flashcarts**: 64drive, EverDrive64 (V3/X7), SummerCart64
- **ROM/Content Types**: N64 Games, 64DD Disks, Emulator ROMs (NES/SNES/GB/SMS)
- **Display Mods**: PixelFX, UltraHDMI, Analogue3D

## Test Baseline & Starting Point

Before starting a full test cycle, document the current baseline status to track progress and identify regressions.

### Baseline Entry Template

| Property | Value |
|---|---|
| **Test Date** | YYYY-MM-DD |
| **Menu Version** | (e.g., v2.10.0) |
| **Build Commit** | (git commit hash) |
| **Known Passing** | (List working configurations) |
| **Known Failing** | (List broken configurations) |
| **Regressions Since Last** | (Identify new failures) |
| **Tester Notes** | (Hardware used, emulator version, etc.) |

### Example Baseline

| Property | Value |
|---|---|
| **Test Date** | 2026-05-01 |
| **Menu Version** | v2.10.0 |
| **Build Commit** | abc1234 |
| **Known Passing** | NTSC-US + Jumper Pak on 64drive; NTSC-US + Exp.Pak on SummerCart64 |
| **Known Failing** | PAL60 with HDMI mods (awaiting libdragon fix) |
| **Regressions Since Last** | None identified |
| **Tester Notes** | Ares emulator v149; Real hardware: 64drive v2.0 |

---

## Test Matrix

| Console Region | Jumper Pak (4MB) | Exp.Pak (8MB) | Notes |
|---|---|---|---|
| **NTSC (US)** | ✓ Primary | ✓ Secondary | Baseline testing region |
| **NTSC (JP)** | ✓ Primary | ✓ Secondary | Asian market variant |
| **PAL (EU)** | ✓ Primary | ✓ Secondary | European market testing |
| **MPAL (BR)** | ✓ Primary | ✓ Secondary | South American regional variant |

## Flashcart Compatibility Matrix

| Feature | 64drive | ED64 V3 | ED64 X7 | SummerCart64 |
|---|---|---|---|---|
| **N64 ROM Loading** | ✓ | ✓ | ✓ | ✓ |
| **64DD Disk Loading** | ✓ | ⚠ | ⚠ | ✓ |
| **Emulator ROM Loading** | ✓ | ✓ | ✓ | ✓ |
| **Save Data Persistence** | ✓ | ⚠ | ⚠ | ✓ |
| **Cheat Codes** | ✓ | ✓ | ✓ | ✓ |
| **ROM Patches** | ⚠ | ⚠ | ⚠ | ⚠ |
| **USB Communication** | ✓ | Limited | ✓ | ✓ |
| **RTC Support** | ✓ | ✓ | ✓ | ✓ |
| **Controller Pak** | ✓ | ✓ | ✓ | ✓ |
| **Auto CIC/Region Detection** | ✓ | Manual | ✓ | ✓ |
| **Fast Reboot** | ✓ | - | - | ✓ |
| **Diagnostics** | - | - | - | ✓ |

**Notes:**
- ED64 V3: Limited USB support (older revision)
- ED64 V3: Requires manual CIC/region setting
- SummerCart64: Most feature-complete (includes diagnostics & BIOS updates)

## Display Mod Compatibility Matrix

This matrix verifies that the menu displays correctly at boot and when launching ROM content on different display mods.

| Display Mod | Version | Menu Display | ROM Boot Display | NTSC (60Hz) | PAL (50Hz) | PAL (60Hz) |MPAL (60Hz) | Notes |
|---|---|---|---|---|---|---|---|---|
| **N64Digital** | Vx.x.x | ✓⚠ | ✓⚠ | ✓⚠ | ✓⚠ | ✓⚠ | ? | timing issues due to libdragon changes WiP |
| **UltraHDMI** | Vx.x.x | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | |
| **Analogue3D** | Vx.x.x | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | |

**Test Checklist per Display Mod:**
- [ ] Menu screen renders at correct resolution on boot
- [ ] Menu screen renders at correct resolution when launching ROM
- [ ] No visual artifacts or timing glitches during transitions
- [ ] Game ID data transmitted correctly (PixelFX - check OSD after game boots)

## Menu Feature Testing

| Feature | Test Type | Jumper Pak | Exp. Pak | Notes |
|---|---|---|---|---|
| **N64 ROM Loading** | Boot Commercial ROMs | ✓ | ✓ | Tests ROM loading infrastructure |
| **64DD Disk Loading** | Boot 64DD Disks | - | ✓ | Requires Expansion Pak |
| **Emulator ROM Loading** | Boot NES/SNES/GB/SMS ROMs | ✓ | ✓ | Tests multi-system support |
| **Cheat Codes** | Datel Cheat Application | ✓ | ✓ | Parser & installation validation |
| **ROM Patches** | Patch Application | ✓ | ✓ | Feature validation |
| **Save Data** | Game Save Persistence | ✓ | ✓ | Critical system feature |
| **NextUI Theme** | Theme toggle, browser art, backgrounds | ✓ | ✓ | Art caching under memory pressure needs Jumper Pak testing |
| **Art Cache Write-back** | `.cache` sidecar creation on SD | ✓ | ✓ | Cannot be tested in emulators (read-only storage) |

## Test Coverage Checklist

**Core Menu Functionality:**
- [ ] File browser navigation across all flashcarts
- [ ] ROM detection (region, CIC type, save type)
- [ ] Settings persistence across power cycles
- [ ] Audio playback (menu sounds & MP3 player)

**NextUI Theme:**
- [ ] Theme toggle (classic <-> NextUI) persists and applies immediately
- [ ] Browser box art (`.sprite`, `.media` PNG, metadata fallback) and `.cache` write-back on SD
- [ ] Per-folder backgrounds and folder art
- [ ] History/Favorites virtual folders at root
- [ ] Collections: virtual entry shown only when `sd:/Collections` exists, ordered after History and Favorites
- [ ] Collections: list ordering via `NN) ` prefix, cleaned names, per-collection art, empty-folder message
- [ ] Collections: contents view plays entries, `R` removes from the current collection, box art shown
- [ ] Collections: "Add to collection" in the browser options menu (dedupe, full-collection error)
- [ ] Box art for the highlighted item in History and Favorites
- [ ] Up/Down wrap at the list edges in Collections, collection contents, History and Favorites (classic still clamps)
- [ ] Load screen: description hero (3-line hard cut), byline, icon ledger with dimmed rows, player-count icons
- [ ] Load screen: game database values with `metadata.ini` overrides (players, publisher, description)
- [ ] Load screen: box art panel, Left/Right image cycling with hint only when 2+ images, NO IMAGE placeholder
- [ ] Load screen: with Show Full ROM Descriptions on, GoldenEye shows the `Down: full description` cue as the hero's third line, Down opens the full text, B returns to the load screen (History/Favorites/collection origin kept); no `▼` glyph in the NextUI hero
- [ ] Browser: `.meta` sidecars are hidden under NextUI (Homebrew folder lists only `Embedded Art Demo`), shown with Show Hidden Files; classic still lists them
- [ ] Load screen: images embedded in a `.meta` ZIP (box art, cart art, screenshots) load first and cycle with Left/Right (`Homebrew/Embedded Art Demo` fixture)
- [ ] Load screen: classic theme layout unchanged
- [ ] Hint groups render one pill per button pair on all NextUI screens
- [ ] Load screen: Developer/Publisher/Released rows; art and image scan load lazily after first frame
- [ ] Tinted icons render in color on real hardware (accent, muted and white states)
- [ ] Start -> Settings -> B keeps the selection in History, Favorites and collection contents
- [ ] R removal in collections and Favorites shows an A-confirm/B-cancel prompt (classic removes instantly)
- [ ] Menu Colors: per-slot RGB editing applies live without a reboot
- [ ] Menu Colors: built-in palette selection recolors text, chrome and background together
- [ ] Menu Colors: `sd:/menu/palettes/*.txt` palettes appear in the picker and apply
- [ ] Menu Colors: `R` resets the seven colors and title pills to NextUI stock without touching other settings
- [ ] Title Pills: toggle swaps bare hint-colored titles for the accent pill, persists, `title_pill=1` palettes enable on apply, picker preview/restore honors it
- [ ] Palette picker: live full-screen preview follows the highlight; B restores prior colors, A persists
- [ ] Load screen: `Clear RDRAM on boot` is absent from the eight-slot ledger but settable from the `R` options menu
- [ ] Load screen: Players reads `metadata.ini` `num-players` when above one, otherwise the game database
- [ ] Expansion Pak warning renders inside the NextUI messagebox and A continues / B cancels
- [ ] Music player: title, artist/album/year and format lines sit above the cover art and queue without overlapping them (`Menu Jingle.mp3` fixture)
- [ ] Music player: format summary, play queue and seek bar behave as in the classic look
- [ ] Image viewer: per-folder background survives entering and leaving the viewer
- [ ] Settings: NextUI tab strip, Left/Right switches tabs, A steps choices (Background Music Track cycles all four), PAL60 confirms, R opens reset/remove-background options
- [ ] Controller Pak manager: NextUI port tabs, status line, note rows, A note / Z Pak backups, R options, corrupted Pak offers format
- [ ] Device Information: NextUI tab strip across Menu/Flashcart/N64 Info, B returns to Settings from any tab, Z diagnostics hint only when supported
- [ ] Image viewer: JPEG files (`games/Wallpaper.jpg` fixture) are listed as images, open with the NextUI loader and hints, and survive Show Only Supported Files
- [ ] Dialogs: confirmations and results show their answers as pills inside the NextUI panel (PAL60, remove background, Pak manager format/delete/restore, advanced ROM info), with the full message text
- [ ] Low-voltage warning (`-DDEV_FAKE_LOW_VOLTAGE`): NextUI panel with a `B BACK` footer pill; classic unchanged
- [ ] Text viewer: NextUI title (game name for full descriptions, file name for `.txt`), theme-font body, `UP/DOWN SCROLL` pill only when scrollable
- [ ] Datel editor: NextUI On/Off values readable on the selected row; Off dimmed elsewhere
- [ ] Box art larger than the documented limits is scaled to fit instead of falling back to the placeholder
- [ ] Jumper Pak (4MB): directory listings cap at 1024 entries and archives at 512, with an Expansion Pak hint (**not emulator-testable** - ares reports expanded memory)- [ ] Marquee scrolling of long selected names
- [ ] Settings tree navigation (B returns to settings from RTC/info screens)
- [ ] Show Only Supported Files filter (both themes)

**ROM & Content Loading:**
- [ ] N64 ROM loading and execution on all regions
- [ ] 64DD disk loading (Expansion Pak only)
- [ ] Emulator ROM loading (NES, SNES, GB/GBC, SMS/GG, Fairchild Channel F)
- [ ] Save data persistence for various ROM types

**Advanced Features:**
- [ ] Datel cheat code application and validation
- [ ] ROM patch application
- [ ] Controller Pak operations
- [ ] RTC functionality where supported
- [ ] Display Mod compatibility (PixelFX HDMI Game ID, UltraHDMI, Analogue3D)
- [ ] USB communication (where applicable)
- [ ] Background image customization

**Memory & Performance:**
- [ ] Memory pressure testing with Jumper Pak (4MB)
- [ ] Extended features with Expansion Pak (8MB)
- [ ] Metadata
