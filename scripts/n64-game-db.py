#!/usr/bin/env -S uv run
# /// script
# requires-python = ">=3.10"
# dependencies = [
#     "requests",
# ]
# ///
"""Generate the compiled-in N64 game database for the menu.

Joins the libretro-database No-Intro dat (game-code serials) with the
libretro max-users metadata and OpenVGDB's per-serial release records
(developer, publisher, release date, description), and emits
`src/menu/rom_game_db.c` / `.h`: a sorted table keyed by game code that
`rom_info` looks up at ROM load time.

Sources are cached in --cache-dir so reruns are offline.
"""

import argparse
import html
import re
import sqlite3
import sys
import unicodedata
import zipfile
from pathlib import Path

import requests

LIBRETRO_RAW = "https://raw.githubusercontent.com/libretro/libretro-database/master"
NOINTRO_DAT = f"{LIBRETRO_RAW}/metadat/no-intro/Nintendo - Nintendo 64.dat"
MAXUSERS_DAT = f"{LIBRETRO_RAW}/metadat/maxusers/Nintendo - Nintendo 64.dat"
DEVELOPER_DAT = f"{LIBRETRO_RAW}/metadat/developer/Nintendo - Nintendo 64.dat"
PUBLISHER_DAT = f"{LIBRETRO_RAW}/metadat/publisher/Nintendo - Nintendo 64.dat"
RELEASEYEAR_DAT = f"{LIBRETRO_RAW}/metadat/releaseyear/Nintendo - Nintendo 64.dat"
OPENVGDB_ZIP = "https://github.com/OpenVGDB/OpenVGDB/releases/download/v29.0/openvgdb.zip"

DESCRIPTION_LIMIT = 300
REGION_PREFERENCE = ["E", "P", "J", "D", "F", "I", "S", "U", "X", "Y", "A"]


def fetch(url: str, cache_dir: Path) -> Path:
    cache_dir.mkdir(parents=True, exist_ok=True)
    name = re.sub(r"[^A-Za-z0-9._-]+", "_", url.split("/", 3)[-1])
    target = cache_dir / name
    if target.exists() and target.stat().st_size > 0:
        return target
    print(f"fetching {url}")
    response = requests.get(url, timeout=120)
    response.raise_for_status()
    target.write_bytes(response.content)
    return target


def parse_dat(path: Path) -> list[dict]:
    """Parse a ClrMamePro-style dat into a list of key/value dicts per game."""
    text = path.read_text(encoding="utf-8", errors="replace")
    games = []
    for block in re.finditer(r"^game \(\n(.*?)^\)$", text, re.S | re.M):
        body = block.group(1)
        entry = {}
        for m in re.finditer(r'^\s*(\w+)\s+(?:"((?:[^"\\]|\\.)*)"|(\S+))\s*$', body, re.M):
            entry[m.group(1)] = m.group(2) if m.group(2) is not None else m.group(3)
        rom = re.search(r'rom \((.*?)\)', body, re.S)
        if rom:
            for m in re.finditer(r'(\w+)\s+(?:"((?:[^"\\]|\\.)*)"|(\S+))', rom.group(1)):
                entry.setdefault(m.group(1), m.group(2) if m.group(2) is not None else m.group(3))
        if not entry.get("name") and entry.get("comment"):
            # The libretro metadat files carry the game name in `comment`.
            entry["name"] = entry["comment"]
        if entry.get("name"):
            games.append(entry)
    return games


def serial_to_code(serial: str) -> str | None:
    """Map a serial like NUS-NSME-USA (or bare NSME) to the 4-char game code."""
    if not serial:
        return None
    parts = serial.strip().upper().split("-")
    for part in parts:
        if re.fullmatch(r"[A-Z0-9]{4}", part) and part not in ("NUS",):
            return part
    if re.fullmatch(r"[A-Z0-9]{3}", parts[-1]):
        return None
    return None


def latin1_sanitize(text: str) -> str:
    text = html.unescape(text)
    text = unicodedata.normalize("NFKC", text)
    text = text.replace("’", "'").replace("‘", "'")
    text = text.replace("“", '"').replace("”", '"')
    text = text.replace("–", "-").replace("—", "-")
    text = text.replace("…", "...")
    text = re.sub(r"\s+", " ", text).strip()
    return text.encode("latin-1", errors="ignore").decode("latin-1")


def trim_description(text: str) -> str:
    text = latin1_sanitize(text)
    if len(text) <= DESCRIPTION_LIMIT:
        return text
    cut = text[:DESCRIPTION_LIMIT]
    cut = cut[: cut.rfind(" ")] if " " in cut else cut
    return cut.rstrip(" ,;:.") + "..."


def c_escape(text: str) -> str:
    out = []
    for ch in text:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ord(ch) < 32:
            out.append(" ")
        elif ord(ch) > 126:
            out.append(f"\\x{ord(ch):02x}" "\" \"")
        else:
            out.append(ch)
    return "".join(out)


def load_openvgdb(cache_dir: Path, crc_to_code: dict[str, str],
                  name_to_codes: dict[str, list[str]]) -> dict[str, dict]:
    zip_path = fetch(OPENVGDB_ZIP, cache_dir)
    db_path = cache_dir / "openvgdb.sqlite"
    if not db_path.exists():
        with zipfile.ZipFile(zip_path) as zf:
            member = next(n for n in zf.namelist() if n.endswith(".sqlite"))
            db_path.write_bytes(zf.read(member))
    conn = sqlite3.connect(db_path)
    rows = conn.execute(
        """
        SELECT ROMs.romHashCRC, ROMs.romExtensionlessFileName,
               RELEASES.releaseDeveloper, RELEASES.releasePublisher,
               RELEASES.releaseDate, RELEASES.releaseDescription
        FROM ROMs
        JOIN SYSTEMS ON SYSTEMS.systemID = ROMs.systemID
        JOIN RELEASES ON RELEASES.romID = ROMs.romID
        WHERE SYSTEMS.systemName LIKE '%Nintendo 64%'
        """
    ).fetchall()
    conn.close()
    by_code: dict[str, dict] = {}
    for crc, filename, developer, publisher, date, description in rows:
        # OpenVGDB's N64 rows carry no serials; join by dump CRC against the
        # No-Intro dat, falling back to the No-Intro-style filename.
        code = crc_to_code.get((crc or "").upper())
        if not code and filename:
            codes = name_to_codes.get(filename)
            code = codes[0] if codes else None
        if not code:
            continue
        year = None
        if date:
            m = re.search(r"(19|20)\d\d", str(date))
            if m:
                year = int(m.group(0))
        record = {
            "developer": latin1_sanitize(developer) if developer else None,
            "publisher": latin1_sanitize(publisher) if publisher else None,
            "year": year,
            "description": trim_description(description) if description else None,
        }
        existing = by_code.get(code)
        if not existing or (not existing.get("description") and record.get("description")):
            by_code[code] = record
    return by_code


def build_database(cache_dir: Path) -> list[dict]:
    nointro = parse_dat(fetch(NOINTRO_DAT, cache_dir))
    name_to_codes: dict[str, list[str]] = {}
    crc_to_code: dict[str, str] = {}
    for game in nointro:
        code = serial_to_code(game.get("serial", ""))
        if not code:
            continue
        codes = name_to_codes.setdefault(game["name"], [])
        if code not in codes:
            codes.append(code)
        if game.get("crc"):
            crc_to_code.setdefault(game["crc"].upper(), code)

    def metadat_by_code(url: str, field: str) -> dict[str, str]:
        result: dict[str, str] = {}
        for game in parse_dat(fetch(url, cache_dir)):
            value = game.get(field)
            if not value:
                continue
            codes = name_to_codes.get(game["name"], [])
            if not codes and game.get("crc"):
                code = crc_to_code.get(game["crc"].upper())
                codes = [code] if code else []
            for code in codes:
                result.setdefault(code, value)
        return result

    users_by_code = metadat_by_code(MAXUSERS_DAT, "users")
    developer_by_code = metadat_by_code(DEVELOPER_DAT, "developer")
    publisher_by_code = metadat_by_code(PUBLISHER_DAT, "publisher")
    year_by_code = metadat_by_code(RELEASEYEAR_DAT, "releaseyear")
    openvgdb = load_openvgdb(cache_dir, crc_to_code, name_to_codes)

    codes = set(users_by_code) | set(openvgdb) | set(developer_by_code)
    entries: dict[str, dict] = {}
    for code in codes:
        ovg = openvgdb.get(code, {})
        players = users_by_code.get(code)
        year = ovg.get("year")
        if not year and year_by_code.get(code):
            m = re.search(r"(19|20)\d\d", year_by_code[code])
            year = int(m.group(0)) if m else None
        entry = {
            "code": code,
            "players": int(players) if players and players.isdigit() else 0,
            "year": year or 0,
            "developer": ovg.get("developer") or latin1_sanitize(developer_by_code.get(code, "")) or None,
            "publisher": ovg.get("publisher") or latin1_sanitize(publisher_by_code.get(code, "")) or None,
            "description": ovg.get("description"),
        }
        if any([entry["players"], entry["year"], entry["developer"], entry["publisher"], entry["description"]]):
            entries[code] = entry

    # Collapse region variants: when every known region of a 3-char stem agrees,
    # emit one region-less entry the lookup matches by prefix.
    by_stem: dict[str, list[dict]] = {}
    for entry in entries.values():
        by_stem.setdefault(entry["code"][:3], []).append(entry)

    final: list[dict] = []
    for stem, variants in by_stem.items():
        def data_of(e):
            return (e["players"], e["year"], e["developer"], e["publisher"], e["description"])
        if len({data_of(e) for e in variants}) == 1:
            merged = dict(variants[0])
            merged["code"] = stem
            final.append(merged)
        else:
            variants.sort(key=lambda e: REGION_PREFERENCE.index(e["code"][3])
                          if e["code"][3] in REGION_PREFERENCE else 99)
            preferred = variants[0]
            merged = dict(preferred)
            merged["code"] = stem
            final.append(merged)
    final.sort(key=lambda e: e["code"])
    return final


def emit(entries: list[dict], out_c: Path, out_h: Path) -> None:
    h = """// Generated by scripts/n64-game-db.py - do not edit by hand.
#ifndef ROM_GAME_DB_H__
#define ROM_GAME_DB_H__

#include <stddef.h>
#include <stdint.h>

/** @brief Generated per-game metadata, keyed by the 3-char game code stem. */
typedef struct {
    const char *id;          /**< Category + unique code (3 chars) */
    uint8_t players;         /**< Maximum players, 0 when unknown */
    uint16_t release_year;   /**< First release year, 0 when unknown */
    const char *developer;   /**< Developer name, NULL when unknown */
    const char *publisher;   /**< Publisher name, NULL when unknown */
    const char *description; /**< Short description, NULL when unknown */
} rom_game_db_entry_t;

extern const rom_game_db_entry_t rom_game_db[];
extern const int rom_game_db_count;

#endif
"""
    lines = [
        "// Generated by scripts/n64-game-db.py - do not edit by hand.",
        "// Sources: libretro-database (No-Intro, maxusers, developer, publisher,",
        "// releaseyear) and OpenVGDB release records.",
        "",
        '#include "rom_game_db.h"',
        "",
        "const rom_game_db_entry_t rom_game_db[] = {",
    ]
    for e in entries:
        developer = f'"{c_escape(e["developer"])}"' if e["developer"] else "NULL"
        publisher = f'"{c_escape(e["publisher"])}"' if e["publisher"] else "NULL"
        description = f'"{c_escape(e["description"])}"' if e["description"] else "NULL"
        lines.append(
            f'    {{ "{e["code"]}", {e["players"]}, {e["year"]}, {developer}, {publisher}, {description} }},'
        )
    lines += [
        "};",
        "",
        "const int rom_game_db_count = sizeof(rom_game_db) / sizeof(rom_game_db[0]);",
        "",
    ]
    out_h.write_text(h, encoding="ascii")
    out_c.write_text("\n".join(lines), encoding="ascii")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache-dir", type=Path, default=Path("tmp/claude/gamedb-cache"))
    parser.add_argument("--out-dir", type=Path, default=Path("src/menu"))
    args = parser.parse_args()

    entries = build_database(args.cache_dir)
    with_players = sum(1 for e in entries if e["players"])
    with_description = sum(1 for e in entries if e["description"])
    with_developer = sum(1 for e in entries if e["developer"])
    print(f"{len(entries)} entries: {with_players} with players, "
          f"{with_developer} with developer, {with_description} with descriptions")

    emit(entries, args.out_dir / "rom_game_db.c", args.out_dir / "rom_game_db.h")
    size = (args.out_dir / "rom_game_db.c").stat().st_size
    print(f"wrote {args.out_dir / 'rom_game_db.c'} ({size / 1024:.0f}KB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
