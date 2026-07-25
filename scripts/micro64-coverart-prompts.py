#!/usr/bin/env -S uv run
# /// script
# requires-python = ">=3.11"
# dependencies = ["requests", "beautifulsoup4"]
# ///
"""Emit N64-themed cover-art prompts, one per micro-64 genre category.

Fetches http://micro-64.com/database/genrerundown.shtml (the same page as
scripts/micro64-collections.py), then prints an image-generation prompt for a
600x900 (2:3 portrait) cover for each genre section. Sports is split into its
subgenres ("Sports - Baseball", ...), matching the collection files. Every
prompt embeds the full game list of its category as thematic reference and
describes a single genre-representative scene rather than a per-title collage.

Pick the target generator with --generator (model-agnostic, midjourney, sd) and
the look with --style (lowpoly, boxart, modern). Choose what the cover depicts
with --composition: genre (a genre-representative scene, default), collage (a
multi-game montage) or hero (the category's signature game as the hero). The
collage and hero compositions depict game-specific characters; genre stays
generic. Restrict output to specific categories with repeatable --category NAME
(case-insensitive substring), or see every name with --list.

Examples:
    uv run scripts/micro64-coverart-prompts.py --list
    uv run scripts/micro64-coverart-prompts.py --category Racing \\
        --generator midjourney --style boxart
    uv run scripts/micro64-coverart-prompts.py --generator sd --style lowpoly \\
        --out prompts.md
"""

import argparse
import math
import pathlib
import re
import sys
import tempfile

import requests
from bs4 import BeautifulSoup

URL = "http://micro-64.com/database/genrerundown.shtml"

DEFAULT_WIDTH = 600
DEFAULT_HEIGHT = 900


def fetch_page(cache: pathlib.Path) -> str:
    if cache.exists() and cache.stat().st_size > 0:
        return cache.read_text(encoding="utf-8", errors="replace")
    resp = requests.get(URL, timeout=30)
    resp.raise_for_status()
    cache.write_bytes(resp.content)
    return resp.content.decode("utf-8", errors="replace")


HEADING_RE = re.compile(r"^(.*?)\s*\((\d+)\)\s*$")


def parse_sections(html: str) -> dict[str, dict]:
    """Return {section name: {"expected": int, "titles": [str]}} in page order.

    Sections are <h2> headings; the Sports section is subdivided by
    <p><strong>Subgenre (n)</strong></p> blocks, which become "Sports - X".
    """
    soup = BeautifulSoup(html, "html.parser")
    sections: dict[str, dict] = {}
    current = None
    in_sports = False

    for el in soup.find_all(["h2", "strong", "ul"]):
        if el.name in ("h2", "strong"):
            m = HEADING_RE.match(el.get_text(" ", strip=True))
            if not m:
                continue
            name, count = m.group(1).strip(), int(m.group(2))
            if el.name == "h2":
                in_sports = name.lower() == "sports"
                if in_sports:
                    current = None  # titles live in the subsections
                    continue
            elif in_sports:
                name = f"Sports - {name}"
            else:
                continue  # a stray <strong> outside Sports is not a section
            current = name
            sections[current] = {"expected": count, "titles": []}
        elif el.name == "ul" and current is not None:
            for li in el.find_all("li"):
                title = li.get_text(" ", strip=True)
                if title:
                    sections[current]["titles"].append(title)

    return sections


# One-line, genre-representative scene per section. Keys match parse_sections()
# output (Sports subgenres carry the "Sports - " prefix). Deliberately generic
# imagery - no specific game characters - so the prompts stay reusable art.
GENRE_SCENES = {
    "Action/Adventure": "a lone armed hero silhouetted against a crumbling ancient temple, explosions and drifting smoke, cinematic wide vista",
    "Beat 'Em Up": "a tough brawler wading through a mob of thugs on a gritty neon-lit city street, fists swinging, debris flying",
    "Board/Table": "a whimsical oversized board-game world of dice, spinning tokens and winding tile paths under a festive sky",
    "Compilation": "a nostalgic row of glowing arcade cabinets in a dark room, a mosaic of colorful classic pixel-art game screens",
    "Edutainment": "a cheerful cartoon classroom scene with friendly smiling mascots and playful learning props in bright primary colors",
    "Fighting": "two rival fighters locked mid-clash in a spotlit arena, sparks and shockwaves rippling from the impact",
    "First-Person Shooter": "a first-person view down a raised rifle through a smoky corridor, muzzle flash lighting the dark",
    "Life Simulation": "a cozy sunlit farm-and-village scene with rolling fields, a small house and a gentle pastoral mood",
    "Platformer": "a bright cartoon hero mid-leap between floating platforms over a candy-colored world, coins and clouds around",
    "Puzzle": "a cascade of glowing interlocking blocks and shapes tumbling into place against a vivid abstract backdrop",
    "Racing": "a pack of chunky race cars blasting around a sweeping neon speedway, sparks flying, low dramatic camera",
    "Rail Shooter": "a sleek starfighter banking through a barrage of laser fire and exploding enemy craft in deep space",
    "RPG": "a small band of adventurers crossing an epic fantasy landscape toward a distant castle, glowing magic and rolling hills",
    "Shoot Em' Up": "a lone ship weaving through a dense storm of enemy bullets and explosions, streaking energy trails",
    "Static Shooter": "a fixed cannon at the base of the screen blasting waves of descending invaders, retro glowing projectiles",
    "Strategy": "a commander's overhead view of armies and bases spread across a war-torn battlefield map, unit markers glowing",
    "Third-Person Shooter": "an over-the-shoulder hero with a big gun advancing through a hostile alien base, weapon fire streaking",
    "Trivia/Game Show": "a glitzy game-show stage of spinning prize wheels, buzzers and glowing panels under dazzling stage lights",
    "Vehicle Simulation": "a detailed cockpit view banking over sweeping terrain, instrument dials glowing, horizon tilting",
    "Sports - Baseball": "a batter connecting with a fastball under stadium floodlights, the ball streaking off into the night",
    "Sports - Basketball": "a player soaring for a slam dunk above the rim, arena crowd blurred behind glowing court lines",
    "Sports - Bowling": "a bowling ball thundering down a glossy lane toward a fresh rack of pins, sparks of motion behind it",
    "Sports - Boxing": "two boxers trading a heavy blow in a spotlit ring, sweat and impact spray frozen in the air",
    "Sports - Extreme Sports": "a snowboarder or skater caught mid-air in a huge trick against a bright sky, board grabbed, motion streaks",
    "Sports - Fishing": "an angler leaning back against a bent rod as a big bass leaps from a sunlit lake, water spray flying",
    "Sports - Football": "a running back breaking a tackle under stadium lights, turf kicking up, crowd roaring in the dark",
    "Sports - Golf": "a golfer at the top of a powerful swing on a lush green fairway, ball launching toward a distant flag",
    "Sports - Hockey": "a skater firing a slap shot in a spray of ice, goalie lunging, arena glass and lights behind",
    "Sports - Soccer": "a striker unleashing a bicycle kick in a packed stadium, the ball blazing toward the goal",
    "Sports - Tennis": "a player mid-serve reaching high on a sunlit court, racket blurring through a powerful swing",
    "Sports - Wrestling": "two burly wrestlers clashing in a spotlit ring, ropes shaking, crowd roaring in the dark",
    "Sports - Misc. Sports": "a dynamic montage of track, pool and field athletes in mid-motion under bright competition lights",
}


# Style presets. `phrase` is descriptive prose (model-agnostic / midjourney);
# `sd_tags` is the comma-tag equivalent and `negative` its negative prompt.
STYLES = {
    "lowpoly": {
        "label": "N64-era low-poly 3D",
        "phrase": ("rendered in an authentic N64-era low-poly 3D style, chunky "
                   "low-resolution textures, hard-edged flat-shaded polygons, "
                   "late-1990s Nintendo 64 render aesthetic, vibrant saturated palette"),
        "sd_tags": ("low-poly 3D render, N64 aesthetic, PS1 era graphics, chunky "
                    "low-res textures, flat-shaded hard-edged polygons, retro "
                    "late-90s console render, vibrant saturated colors"),
        "negative": ("photorealistic, smooth high-poly, ray tracing, 4k textures, "
                     "modern AAA graphics, blurry, watermark, text artifacts"),
    },
    "boxart": {
        "label": "retro box-art painting",
        "phrase": ("painted as vibrant airbrushed 1990s video-game box-art "
                   "illustration, dynamic high-energy cover composition, bold "
                   "outlines, dramatic lighting and rich saturated color"),
        "sd_tags": ("1990s video game box art, airbrushed illustration, painted "
                    "cover art, dynamic composition, bold outlines, dramatic "
                    "lighting, vibrant saturated colors"),
        "negative": ("photograph, 3d render, low quality, flat, dull colors, "
                     "blurry, watermark, text artifacts"),
    },
    "modern": {
        "label": "modern N64-palette illustration",
        "phrase": ("as a clean modern flat vector illustration with bold graphic "
                   "shapes and crisp edges, in the classic Nintendo 64 "
                   "charcoal-and-primary color palette (red, blue, green and yellow "
                   "on near-black)"),
        "sd_tags": ("clean modern flat vector illustration, bold graphic shapes, "
                    "crisp edges, charcoal and primary color palette, red blue green "
                    "yellow on near-black"),
        "negative": ("photograph, cluttered, noisy, gritty texture, low quality, "
                     "blurry, watermark, text artifacts"),
    },
}

FRAMING = ("portrait cover art, tall vertical composition, single focal subject, "
           "clear negative space near the top of the frame")

# Blanket exclusions applied to every prompt, in both prose (model-agnostic /
# midjourney) and negative-token (midjourney --no / SD negative prompt) forms.
EXCLUSIONS = ("Do not include any text, letters, words, numbers, titles, captions, "
              "logos or watermarks, and do not include any game consoles, "
              "controllers, gamepads, joysticks, cartridges or their silhouettes.")
NO_LIST = ("text, letters, words, numbers, title, caption, logo, watermark, "
           "signature, game console, controller, gamepad, joystick, cartridge, "
           "silhouette")

# Alternate framing for the collage composition, which fills the frame instead
# of centering on a single subject.
COLLAGE_FRAMING = ("portrait cover art, tall vertical composition, dense "
                   "full-frame montage of many elements")

# Signature game per category, spotlighted by the "hero" composition. Falls
# back to the first title in the category when a section has no entry here.
HERO_GAMES = {
    "Action/Adventure": "Legend of Zelda: Ocarina of Time",
    "Beat 'Em Up": "Fighting Force 64",
    "Board/Table": "Mario Party",
    "Compilation": "Namco Museum 64",
    "Edutainment": "Elmo's Letter Adventure",
    "Fighting": "Super Smash Bros.",
    "First-Person Shooter": "GoldenEye 007",
    "Life Simulation": "Harvest Moon 64",
    "Platformer": "Super Mario 64",
    "Puzzle": "Tetrisphere",
    "Racing": "Mario Kart 64",
    "Rail Shooter": "Star Fox 64",
    "RPG": "Paper Mario",
    "Shoot Em' Up": "Star Soldier: Vanishing Earth",
    "Static Shooter": "Space Invaders",
    "Strategy": "Pokemon Stadium",
    "Third-Person Shooter": "Jet Force Gemini",
    "Trivia/Game Show": "Jeopardy!",
    "Vehicle Simulation": "Pilotwings 64",
    "Sports - Baseball": "Ken Griffey Jr.'s Slugfest",
    "Sports - Basketball": "Kobe Bryant in NBA Courtside",
    "Sports - Bowling": "Milo's Astro Lanes",
    "Sports - Boxing": "Ready 2 Rumble Boxing",
    "Sports - Extreme Sports": "1080 Snowboarding",
    "Sports - Fishing": "Bass Hunter 64",
    "Sports - Football": "NFL Blitz",
    "Sports - Golf": "Mario Golf",
    "Sports - Hockey": "Wayne Gretzky's 3D Hockey",
    "Sports - Soccer": "International Superstar Soccer 64",
    "Sports - Tennis": "Mario Tennis",
    "Sports - Wrestling": "WWF: No Mercy",
    "Sports - Misc. Sports": "Nagano Winter Olympics '98",
}


def compose(name: str, games: list[str], composition: str) -> tuple[str, str, str]:
    """Return (subject, framing, games_label) for the chosen composition.

    - genre:   a generic genre-representative scene; games ride along as
               thematic reference and are not individually depicted.
    - collage: the games themselves are the subject - a montage of their
               characters and iconography.
    - hero:    the genre scene with the category's signature game and its
               characters spotlighted in the foreground.
    """
    scene = GENRE_SCENES.get(
        name, f"a dynamic scene capturing the essence of the {name} genre")
    if composition == "collage":
        subject = (f"a busy full-frame cover montage packed with characters, "
                   f"creatures, vehicles and iconography drawn from the {name} "
                   f"genre's games")
        return subject, COLLAGE_FRAMING, ("weave in recognizable characters and "
                                          "elements from as many of these games as "
                                          "possible")
    if composition == "hero":
        hero = HERO_GAMES.get(name) or (games[0] if games else None)
        if hero:
            subject = (f"{scene}, with {hero} and its characters featured "
                       f"prominently as the hero of the composition in the foreground")
            return subject, FRAMING, (f"spotlight {hero}; the rest as supporting "
                                      f"background reference")
        return scene, FRAMING, "thematic reference"
    return scene, FRAMING, "thematic reference"


def aspect_ratio(w: int, h: int) -> str:
    g = math.gcd(w, h) or 1
    return f"{w // g}:{h // g}"


def build_prompt(name: str, games: list[str], style_key: str, generator: str,
                 composition: str, w: int, h: int) -> str:
    """Compose one cover-art prompt for a category in the chosen generator's form."""
    style = STYLES[style_key]
    subject, framing, games_label = compose(name, games, composition)
    games_clause = f"Games in this collection ({games_label}): {', '.join(games)}."
    ratio = aspect_ratio(w, h)

    if generator == "midjourney":
        core = (f"N64-themed cover art for the {name} genre: {subject}, "
                f"{style['phrase']}, {framing}. {EXCLUSIONS} {games_clause}")
        return f"{core} --no {NO_LIST} --ar {ratio} --v 6"

    if generator == "sd":
        positive = (f"{name} genre cover art, {subject}, {style['sd_tags']}, "
                    f"{framing}, portrait {w}x{h}, masterpiece, best quality, "
                    f"highly detailed, sharp focus")
        return (f"{positive}\n"
                f"Negative prompt: {style['negative']}, {NO_LIST}\n"
                f"Settings: portrait {w}x{h} ({ratio}).\n"
                f"{games_clause}")

    # model-agnostic (default)
    return (f"N64-themed cover art for the {name} genre. "
            f"{subject[0].upper()}{subject[1:]}, {style['phrase']}, {framing}. "
            f"{EXCLUSIONS} Portrait orientation, {ratio} aspect ratio "
            f"({w}x{h} pixels). {games_clause}")


def main() -> int:
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--generator", choices=["model-agnostic", "midjourney", "sd"],
                    default="model-agnostic",
                    help="Prompt style for the target image generator")
    ap.add_argument("--style", choices=list(STYLES), default="lowpoly",
                    help="Art style for the covers")
    ap.add_argument("--composition", choices=["genre", "collage", "hero"],
                    default="genre",
                    help="What the cover depicts: genre-representative scene "
                         "(default), a multi-game collage, or the signature game "
                         "as hero. collage/hero depict game-specific characters")
    ap.add_argument("--category", action="append", default=[], metavar="NAME",
                    help="Only emit categories whose name contains NAME "
                         "(case-insensitive; repeatable). Default: all")
    ap.add_argument("--list", action="store_true",
                    help="List every category name and exit")
    ap.add_argument("--width", type=int, default=DEFAULT_WIDTH,
                    help=f"Cover width in pixels (default {DEFAULT_WIDTH})")
    ap.add_argument("--height", type=int, default=DEFAULT_HEIGHT,
                    help=f"Cover height in pixels (default {DEFAULT_HEIGHT})")
    ap.add_argument("--format", choices=["markdown", "text"], default="markdown",
                    help="Output format (default markdown)")
    ap.add_argument("--out", type=pathlib.Path,
                    help="Write prompts to this file (default: stdout)")
    ap.add_argument("--cache", type=pathlib.Path,
                    default=pathlib.Path(tempfile.gettempdir()) / "genrerundown.html",
                    help="Cached copy of the genre rundown page")
    args = ap.parse_args()

    sections = parse_sections(fetch_page(args.cache))
    if not sections:
        print("error: no genre sections parsed from the page", file=sys.stderr)
        return 1

    for name, sec in sections.items():
        if len(sec["titles"]) != sec["expected"]:
            print(f"warning: '{name}' lists {len(sec['titles'])} titles, "
                  f"heading says {sec['expected']}", file=sys.stderr)

    if args.list:
        for name in sections:
            print(f"{name} ({len(sections[name]['titles'])})")
        return 0

    wanted = [n.lower() for n in args.category]
    selected = [name for name in sections
                if not wanted or any(w in name.lower() for w in wanted)]
    if not selected:
        print(f"error: no category matched {args.category}", file=sys.stderr)
        return 1

    blocks = []
    for name in selected:
        prompt = build_prompt(name, sections[name]["titles"], args.style,
                              args.generator, args.composition,
                              args.width, args.height)
        if args.format == "markdown":
            blocks.append(f"## {name}\n\n{prompt}")
        else:
            blocks.append(f"{name}\n{prompt}")

    out = "\n\n".join(blocks) + "\n"
    if args.out:
        args.out.write_text(out, encoding="utf-8")
        print(f"wrote {len(selected)} prompt(s) to {args.out}", file=sys.stderr)
    else:
        sys.stdout.write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
