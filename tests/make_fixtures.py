#!/usr/bin/env python3
"""Generate test fixtures for emulator (ares) testing of the menu.

Creates fake N64 ROM files with valid headers, sidecar box art, a per-folder
background, and menu config files under tests/fixtures/. The fixtures are
baked into the ROM filesystem with `TEST_FS=1 make`, where the emulator
storage fallback (rom:/) makes them visible to the file browser.

Requires ImageMagick (`magick`) for the PNG generation.
"""

import os
import shutil
import struct
import subprocess
import zipfile

FIXTURES_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fixtures")
FONT_PATH = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "fonts", "BPreplayBold.ttf")
GAMES_DIR = os.path.join(FIXTURES_DIR, "games")
MEDIA_DIR = os.path.join(GAMES_DIR, ".media")
MENU_DIR = os.path.join(FIXTURES_DIR, "menu")
COLLECTIONS_DIR = os.path.join(FIXTURES_DIR, "Collections")
ROOT_MEDIA_DIR = os.path.join(FIXTURES_DIR, ".media")

Z64_MAGIC = 0x80371240

# The GoldenEye fixture's full description: long enough to scroll in the text viewer.
FULL_DESCRIPTION = "\n".join(
    [f"Paragraph {i + 1}: a fixture full description line that the text viewer wraps and scrolls." for i in range(24)]
) + "\n"

# (filename, game code, sidecar art color, art size)
# Art must fit within the browser art decode limit (288x288).
ROMS = [
    ("Banjo-Kazooie (USA)", "NBKE", "#2E7D32", (216, 288)),
    ("Donkey Kong 64 (USA)", "NDOE", None, None),
    ("F-Zero X (USA)", "NFZE", None, None),
    ("GoldenEye 007 (USA)", "NGEE", "#B71C1C", (280, 200)),
    ("Mario Kart 64 (USA)", "NKTE", "#1565C0", (280, 200)),
    # Ordering prefixes: sorted by raw name (prefix first), displayed clean.
    ("02) Perfect Dark (USA)", "NPDE", None, None),
    ("Star Fox 64 (USA)", "NFXE", None, None),
    # Same game in a second format: display names collide, so the browser
    # must fall back to showing both full filenames.
    ("Star Fox 64 (Europe)", "NFXP", None, None),
    ("Super Mario 64 (USA)", "NSME", None, None),  # metadata fallback art instead
    ("The Legend of Zelda - Ocarina of Time (USA)", "CZLE", "#6A1B9A", (216, 288)),
    ("01) Wave Race 64 (USA)", "NWRE", None, None),
]


def make_rom(path, title, game_code):
    header = bytearray(4096)
    struct.pack_into(">I", header, 0x00, Z64_MAGIC)
    encoded_title = title.encode("ascii", "replace")[:20].ljust(20, b" ")
    header[0x20:0x34] = encoded_title
    header[0x3B:0x3F] = game_code.encode("ascii")
    header[0x3F] = 0
    with open(path, "wb") as f:
        f.write(header)


def make_art(path, label, color, size):
    subprocess.run([
        "magick",
        "-size", f"{size[0]}x{size[1]}",
        f"gradient:{color}-black",
        "-fill", "white",
        "-gravity", "center",
        "-font", FONT_PATH,
        "-pointsize", "28",
        "-annotate", "0", label.replace(" ", "\n", 1),
        path,
    ], check=True)


def make_background(path):
    subprocess.run([
        "magick",
        "-size", "640x480",
        "gradient:#0D1B2A-#1B263B",
        "-fill", "#33415C",
        "-draw", "circle 520,120 620,120",
        "-fill", "#22303F",
        "-draw", "circle 140,400 260,400",
        path,
    ], check=True)


def make_embedded_meta(path, title):
    """Write a .meta ZIP sidecar holding metadata.ini plus embedded images."""
    images = [
        ("boxart_front.png", "Embedded front", "#AD1457"),
        ("boxart_back.png", "Embedded back", "#880E4F"),
        ("cartart_front.png", "Embedded cart", "#4A148C"),
        ("screenshot1.png", "Embedded shot", "#1A237E"),
    ]
    tmp_dir = path + ".parts"
    os.makedirs(tmp_dir, exist_ok=True)
    try:
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("metadata.ini", "\n".join([
                "[meta]",
                f"name={title}",
                "author=Fixture Homebrew",
                "short-desc=A homebrew fixture whose box art, cart art and "
                "screenshot all live inside its metadata ZIP.",
                "screenshots=screenshot1.png",
                "",
                "[boxart]",
                "front=boxart_front.png",
                "back=boxart_back.png",
                "",
                "[cartart]",
                "front=cartart_front.png",
                "",
            ]))
            for name, label, color in images:
                part = os.path.join(tmp_dir, name)
                make_art(part, label, color, (158, 112))
                z.write(part, name)
    finally:
        shutil.rmtree(tmp_dir)


def write_collection(path, names):
    with open(path, "w") as f:
        f.write("[collection]\n")
        for i, name in enumerate(names):
            f.write(f"{i}_primary_path=rom:/games/{name}.z64\n")
            f.write(f"{i}_secondary_path=\n")
            f.write(f"{i}_type=1\n")


def main():
    os.makedirs(MEDIA_DIR, exist_ok=True)
    os.makedirs(MENU_DIR, exist_ok=True)

    for title, game_code, color, art_size in ROMS:
        make_rom(os.path.join(GAMES_DIR, f"{title}.z64"), title, game_code)
        if color:
            make_art(os.path.join(MEDIA_DIR, f"{title}.png"), title, color, art_size)

    # A folder whose display name overflows the row: the selected-row
    # marquee should scroll it. Sorts first, so it is the boot selection.
    marquee_dir = os.path.join(GAMES_DIR, "A Longer Folder Name For Marquee Testing")
    os.makedirs(marquee_dir, exist_ok=True)
    make_rom(os.path.join(marquee_dir, "Placeholder.z64"), "Placeholder", "NPHE")

    # A subfolder with no art at all: the browser should show the folder
    # placeholder glyph for it. Sorts before Homebrew, so it is the boot
    # selection in captures.
    demos_dir = os.path.join(GAMES_DIR, "Demos")
    os.makedirs(demos_dir, exist_ok=True)
    make_rom(os.path.join(demos_dir, "Tech Demo.z64"), "Tech Demo", "NTDE")

    # A subfolder with sidecar art in the parent's .media folder, matching
    # NextUI's folder art convention.
    homebrew_dir = os.path.join(GAMES_DIR, "Homebrew")
    os.makedirs(homebrew_dir, exist_ok=True)
    make_rom(os.path.join(homebrew_dir, "N64brew Demo.z64"), "N64brew Demo", "NBDE")
    make_art(os.path.join(MEDIA_DIR, "Homebrew.png"), "Homebrew", "#37474F", (280, 200))

    # A homebrew ROM whose .meta sidecar is a ZIP with embedded art: box art
    # front/back, a cart art front and a screenshot. The load screen must
    # prefer these over SD-card metadata art and cycle through all four. The
    # game code follows the homebrew xEDx convention, which the built-in game
    # database never matches.
    make_rom(os.path.join(homebrew_dir, "Embedded Art Demo.z64"), "Embedded Art Demo", "NEDE")
    make_embedded_meta(os.path.join(homebrew_dir, "Embedded Art Demo.meta"), "Embedded Art Demo")

    # Note: .media/Homebrew.sprite is a checked-in fixture generated with
    # libdragon's mksprite (--format RGBA16 --compress 1) from a visually
    # distinct source image; it must take priority over Homebrew.png.

    # A large folder to stress directory loading: display-name cleaning,
    # collision detection and list growth over a few hundred entries. Every
    # tenth game also exists as a second-region copy so its cleaned display
    # name collides and both must fall back to their full filenames.
    stress_dir = os.path.join(GAMES_DIR, "Stress")
    stress_media = os.path.join(stress_dir, ".media")
    os.makedirs(stress_media, exist_ok=True)
    # Sprite art (a copy of the small Homebrew fixture sprite) for most
    # entries so the .media index covers a large folder; odd USA entries stay
    # artless to exercise the no-art path between them.
    sprite_src = os.path.join(MEDIA_DIR, "Homebrew.sprite")
    for i in range(200):
        title = f"Stress Game {i:03d}"
        make_rom(os.path.join(stress_dir, f"{title} (USA).z64"), title, "NSTE")
        if i % 2 == 0:
            shutil.copyfile(sprite_src, os.path.join(stress_media, f"{title} (USA).sprite"))
        if i % 10 == 0:
            make_rom(os.path.join(stress_dir, f"{title} (Europe).z64"), title, "NSTP")
            shutil.copyfile(sprite_src, os.path.join(stress_media, f"{title} (Europe).sprite"))

    # Collections: history.ini-format files browsed from the Collections
    # virtual root entry. "01) Racing" tests the ordering prefix (sorted
    # first, displayed clean) and has sidecar art; "Shooters" has neither.
    collections_media = os.path.join(COLLECTIONS_DIR, ".media")
    os.makedirs(collections_media, exist_ok=True)
    os.makedirs(ROOT_MEDIA_DIR, exist_ok=True)
    write_collection(os.path.join(COLLECTIONS_DIR, "01) Racing.ini"), [
        "Mario Kart 64 (USA)",
        "F-Zero X (USA)",
        "01) Wave Race 64 (USA)",
    ])
    write_collection(os.path.join(COLLECTIONS_DIR, "Shooters.ini"), [
        "GoldenEye 007 (USA)",
        "02) Perfect Dark (USA)",
        "Star Fox 64 (USA)",
    ])
    make_art(os.path.join(collections_media, "01) Racing.png"), "Racing", "#00695C", (280, 200))
    # Art for the Collections virtual entry at the storage root.
    make_art(os.path.join(ROOT_MEDIA_DIR, "Collections.png"), "Collections", "#4527A0", (280, 200))

    make_background(os.path.join(MEDIA_DIR, "bg.png"))

    # A JPEG image in the games folder: listed as an image entry, opened by
    # the image viewer through the JPEG decoder, and kept by the Show Only
    # Supported Files filter.
    make_background(os.path.join(GAMES_DIR, "Wallpaper.jpg"))

    # A short tagged MP3 so the music player can be captured in both themes
    # (DEV_INITIAL_ENTRY's default entry name). Requires ffmpeg.
    subprocess.run([
        "ffmpeg", "-y", "-loglevel", "error",
        "-f", "lavfi", "-i", "sine=frequency=440:duration=6",
        "-metadata", "title=Menu Jingle", "-metadata", "artist=Fixture Band",
        "-metadata", "album=Fixture Sounds", "-metadata", "date=2026",
        "-b:a", "64k", os.path.join(GAMES_DIR, "Menu Jingle.mp3"),
    ], check=True)

    # Metadata-scheme fallback art for Super Mario 64 (game code NSME).
    metadata_dir = os.path.join(MENU_DIR, "metadata", "N", "S", "M", "E")
    os.makedirs(metadata_dir, exist_ok=True)
    make_art(os.path.join(metadata_dir, "boxart_front.png"), "Super Mario 64", "#E65100", (158, 112))

    # Metadata art for GoldenEye (NGEE) so the ROM load screen shows box art,
    # plus a metadata.ini whose long description proves the load screen's
    # 3-line hard cut and whose players/publisher keys prove the ini
    # overrides of the compiled-in game database.
    metadata_dir = os.path.join(MENU_DIR, "metadata", "N", "G", "E", "E")
    os.makedirs(metadata_dir, exist_ok=True)
    make_art(os.path.join(metadata_dir, "boxart_front.png"), "GoldenEye 007", "#B71C1C", (158, 112))
    with open(os.path.join(metadata_dir, "metadata.ini"), "w") as f:
        f.write("[meta]\n")
        f.write("num-players=2\n")
        f.write("publisher=Fixture Publishing\n")
        f.write("short-desc=A deliberately overlong fixture description for the "
                "load screen that keeps going well past the point where any "
                "reasonable summary would have stopped, because the three line "
                "hard cut needs several full lines of text to prove that the "
                "fourth line never renders and nothing collides with the art "
                "panel or the footer pills below.\n")
        # A full description file, opened from the load screen with Down when
        # Show Full ROM Descriptions is on.
        f.write("long-desc=description.txt\n")
    with open(os.path.join(metadata_dir, "description.txt"), "w") as f:
        f.write(FULL_DESCRIPTION)

    # Metadata art for Mario Kart 64 (NKTE): front and back box art so the
    # load screen's Left/Right image cycling and its hint have two images.
    metadata_dir = os.path.join(MENU_DIR, "metadata", "N", "K", "T", "E")
    os.makedirs(metadata_dir, exist_ok=True)
    make_art(os.path.join(metadata_dir, "boxart_front.png"), "Mario Kart 64", "#1565C0", (158, 112))
    make_art(os.path.join(metadata_dir, "boxart_back.png"), "Mario Kart 64 back", "#0D47A1", (158, 112))

    # Bookkeeping content so the History and Favorites virtual folders appear
    # at the browser root under the NextUI theme.
    with open(os.path.join(MENU_DIR, "history.ini"), "w") as f:
        f.write("[history]\n")
        for i, name in enumerate(["GoldenEye 007 (USA)", "Banjo-Kazooie (USA)", "Mario Kart 64 (USA)"]):
            f.write(f"{i}_primary_path=rom:/games/{name}.z64\n")
            f.write(f"{i}_secondary_path=\n")
            f.write(f"{i}_type=1\n")
        f.write("[favorite]\n")
        for i, name in enumerate(["GoldenEye 007 (USA)", "The Legend of Zelda - Ocarina of Time (USA)"]):
            f.write(f"{i}_primary_path=rom:/games/{name}.z64\n")
            f.write(f"{i}_secondary_path=\n")
            f.write(f"{i}_type=1\n")

    for theme in ("nextui", "classic"):
        with open(os.path.join(MENU_DIR, f"config.{theme}.ini"), "w") as f:
            f.write("[menu]\n")
            f.write(f"theme={theme}\n")
            f.write("first_run=false\n")
            f.write("default_directory=/games\n")
            f.write("show_full_rom_descriptions=true\n")

    # A user palette so the SD-card palette scan path is exercised alongside
    # the palettes embedded in the ROM.
    palettes_dir = os.path.join(MENU_DIR, "palettes")
    os.makedirs(palettes_dir, exist_ok=True)
    with open(os.path.join(palettes_dir, "Test_Custom.txt"), "w") as f:
        f.write("version=1\n")
        f.write("name=Test Custom\n")
        f.write("color1=0x00FF88FF\n")
        f.write("color2=0x005533FF\n")
        f.write("color3=0x00221AFF\n")
        f.write("color4=0xCCFFEEFF\n")
        f.write("color5=0x002211FF\n")
        f.write("color6=0x88CCAAFF\n")
        f.write("color7=0x001108FF\n")

    # Variant that boots inside the large stress folder, for directory
    # loading performance work.
    with open(os.path.join(MENU_DIR, "config.stress.ini"), "w") as f:
        f.write("[menu]\n")
        f.write("theme=nextui\n")
        f.write("first_run=false\n")
        f.write("default_directory=/games/Stress\n")

    # Variant with the Catppuccin Mocha palette applied, to demonstrate a
    # fully recolored theme.
    with open(os.path.join(MENU_DIR, "config.mocha.ini"), "w") as f:
        f.write("[menu]\n")
        f.write("theme=nextui\n")
        f.write("first_run=false\n")
        f.write("default_directory=/games\n")
        f.write("theme_palette=Catppuccin Mocha\n")
        for i, color in enumerate(["CBA6F7", "181825", "1E1E2E", "CDD6F4", "1E1E2E", "A6ADC8", "1E1E2E"]):
            f.write(f"theme_color{i + 1}={color}\n")

    # Variant that boots at the storage root, where the virtual folders live.
    with open(os.path.join(MENU_DIR, "config.nextuiroot.ini"), "w") as f:
        f.write("[menu]\n")
        f.write("theme=nextui\n")
        f.write("first_run=false\n")
        f.write("default_directory=/\n")
        f.write("show_only_supported_files=true\n")

    print(f"fixtures written to {FIXTURES_DIR}")


if __name__ == "__main__":
    main()
