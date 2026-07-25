#!/usr/bin/env -S uv run
# /// script
# requires-python = ">=3.11"
# dependencies = ["requests", "beautifulsoup4"]
# ///
"""Populate N64FlashcartMenu collection files from micro-64's genre rundown.

Fetches http://micro-64.com/database/genrerundown.shtml, fuzzy-matches each
genre's game list against the ROMs found anywhere on the SD card, and fills
the existing .ini files in <sd-root>/Collections using the menu's
[collection] format with sd:/-prefixed paths.

Only existing .ini files are filled: create an empty file per genre you want
(named after the genre, optionally with an "NN) " ordering prefix) before
running. Page genres without a file, and files without a page genre, are
reported rather than created or deleted.

Dry-run by default; pass --write to update the files. A report of every
match (with its score) and everything unmatched on either side is printed
to collections-report.md.

Example:
    uv run scripts/micro64-collections.py --sd-root "/Volumes/NO NAME" --write
"""

import argparse
import difflib
import pathlib
import re
import sys
import tempfile
import unicodedata
from collections import defaultdict

import requests
from bs4 import BeautifulSoup

URL = "http://micro-64.com/database/genrerundown.shtml"

# Extensions the menu treats as loadable N64 content (browser.c).
ROM_EXTENSIONS = {".z64", ".n64", ".v64", ".rom"}
DISK_EXTENSIONS = {".ndd"}

COLLECTION_ITEMS_COUNT = 64
FUZZY_THRESHOLD = 0.85
AMBIGUITY_MARGIN = 0.03

# Tags marking non-release dumps; deprioritized when picking a copy.
PRERELEASE_RE = re.compile(r"\((?:[^)]*\b(?:beta|proto|sample|demo|unl)\b[^)]*)\)", re.I)

ROMAN_NUMERALS = {"ii": "2", "iii": "3", "iv": "4", "vi": "6", "vii": "7", "viii": "8"}

# Titles whose retail name differs too much for any generic heuristic.
KNOWN_ALIASES = {
    "san francisco rush 2": "rush 2 extreme racing usa",
}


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


def normalize(name: str) -> str:
    name = unicodedata.normalize("NFKD", name)
    name = "".join(c for c in name if not unicodedata.combining(c))
    name = name.replace("°", "").replace("&", " and ")
    name = re.sub(r"\([^)]*\)|\[[^\]]*\]", " ", name)  # drop tag groups
    name = name.lower()
    name = re.sub(r"[^a-z0-9]+", " ", name)
    name = " ".join(ROMAN_NUMERALS.get(tok, tok) for tok in name.split())
    name = re.sub(r"^the\s+", "", name)
    return name


def strip64(norm: str) -> str:
    out = re.sub(r"\b64\b", " ", norm)
    return re.sub(r"\s+", " ", out).strip()


def region_rank(filename: str) -> tuple:
    """Sort key: preferred release first (USA > Europe > Japan > other)."""
    tags = " ".join(re.findall(r"\(([^)]*)\)", filename)).lower()
    if "usa" in tags or "world" in tags:
        region = 0
    elif "europe" in tags:
        region = 1
    elif "japan" in tags:
        region = 2
    else:
        region = 3
    prerelease = 1 if PRERELEASE_RE.search(filename) else 0
    return (prerelease, region, filename.lower())


def scan_card(sd_root: pathlib.Path) -> list[pathlib.Path]:
    """All supported ROM/disk files anywhere on the card, as relative paths."""
    skip_top = {"collections", "menu"}
    found = []
    for path in sorted(sd_root.rglob("*")):
        if not path.is_file():
            continue
        rel = path.relative_to(sd_root)
        parts = rel.parts
        if parts[0].lower() in skip_top:
            continue
        if any(p.startswith(".") for p in parts):
            continue
        if path.suffix.lower() in ROM_EXTENSIONS | DISK_EXTENSIONS:
            found.append(rel)
    return found


def main() -> int:
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sd-root", required=True, type=pathlib.Path,
                    help="Path to the root of the SD card")
    ap.add_argument("--write", action="store_true",
                    help="Write the collection files (default: dry run)")
    ap.add_argument("--report", type=pathlib.Path,
                    default=pathlib.Path("collections-report.md"),
                    help="Where to write the match report")
    ap.add_argument("--cache", type=pathlib.Path,
                    default=pathlib.Path(tempfile.gettempdir()) / "genrerundown.html",
                    help="Cached copy of the genre rundown page")
    args = ap.parse_args()

    sd_root = args.sd_root
    collections_dir = sd_root / "Collections"
    if not collections_dir.is_dir():
        print(f"error: {collections_dir} does not exist", file=sys.stderr)
        return 1

    ini_files = sorted(p for p in collections_dir.iterdir()
                       if p.suffix.lower() == ".ini" and not p.name.startswith("."))
    if not ini_files:
        print(f"error: no .ini files in {collections_dir}; create one per genre first",
              file=sys.stderr)
        return 1

    sections = parse_sections(fetch_page(args.cache))
    total_listed = sum(len(s["titles"]) for s in sections.values())
    print(f"page sections: {len(sections)}, titles listed: {total_listed}")
    for name, sec in sections.items():
        if len(sec["titles"]) != sec["expected"]:
            print(f"  warning: '{name}' lists {len(sec['titles'])} titles, "
                  f"heading says {sec['expected']}")

    # Map page sections onto the existing ini filenames: score every pair,
    # then assign globally by descending score so a section can't steal a
    # file that fits another section better.
    stem_norms = {p: normalize(p.stem) for p in ini_files}
    pairs = []
    for name in sections:
        norm = normalize(re.sub(r"[/]", " and ", name))
        for p, snorm in stem_norms.items():
            score = 1.0 if snorm == norm else difflib.SequenceMatcher(
                None, snorm, norm).ratio()
            if score >= 0.6:
                pairs.append((score, name, p))
    section_for_file: dict[pathlib.Path, str] = {}
    assigned_sections: set[str] = set()
    for score, name, p in sorted(pairs, key=lambda t: -t[0]):
        if name in assigned_sections or p in section_for_file:
            continue
        section_for_file[p] = name
        assigned_sections.add(name)
    unmatched_sections = [n for n in sections if n not in assigned_sections]
    files_without_section = [p for p in ini_files if p not in section_for_file]

    # Index the card's games under several normalized keys. Variant maps
    # (no-space, token-sort, 64-stripped) resolve to a canonical norm and are
    # kept only where unambiguous.
    games = scan_card(sd_root)
    print(f"card games found: {len(games)}")
    by_norm: dict[str, list[pathlib.Path]] = defaultdict(list)
    for rel in games:
        by_norm[normalize(rel.stem)].append(rel)
    all_norms = list(by_norm)

    def variant_map(key_of) -> dict[str, str]:
        buckets: dict[str, set[str]] = defaultdict(set)
        for norm in all_norms:
            key = key_of(norm)
            if key:
                buckets[key].add(norm)
        return {k: next(iter(v)) for k, v in buckets.items() if len(v) == 1}

    by_nospace = variant_map(lambda n: n.replace(" ", ""))
    by_tokensort = variant_map(lambda n: " ".join(sorted(n.split())))
    by_strip64 = variant_map(strip64)

    used_files: set[pathlib.Path] = set()
    report: list[str] = ["# Collections build report", ""]
    per_genre_out: dict[pathlib.Path, list[tuple]] = {}
    unmatched_titles: dict[str, list[str]] = defaultdict(list)
    skipped_copies: list[str] = []
    overflow: dict[str, list[str]] = defaultdict(list)

    def choose(rels: list[pathlib.Path]) -> pathlib.Path:
        ranked = sorted(rels, key=lambda r: region_rank(r.name))
        for other in ranked[1:]:
            skipped_copies.append(f"{other} (kept {ranked[0].name})")
        return ranked[0]

    def containment_score(a: str, b: str) -> float:
        """Word-boundary containment either way; 0 when not contained."""
        short, long_ = (a, b) if len(a) <= len(b) else (b, a)
        if len(short) < 6 or f" {short} " not in f" {long_} ":
            return 0.0
        return 0.86 + 0.1 * (len(short) / len(long_))

    def token_subset_score(a: str, b: str) -> float:
        """One side's tokens all appear in the other's (e.g. 'FIFA 99' within
        'FIFA Soccer 99'); requires at least two tokens on the smaller side."""
        ta, tb = set(a.split()), set(b.split())
        small, big = (ta, tb) if len(ta) <= len(tb) else (tb, ta)
        if len(small) < 2 or not small <= big:
            return 0.0
        return 0.86 + 0.1 * (len(small) / len(big))

    def tokensort_ratio(a: str, b: str) -> float:
        """Fuzzy over alphabetized tokens, for reordered titles."""
        sa, sb = " ".join(sorted(a.split())), " ".join(sorted(b.split()))
        return difflib.SequenceMatcher(None, sa, sb).ratio() * 0.98

    for ini in ini_files:
        section = section_for_file.get(ini)
        if section is None:
            continue
        entries: list[tuple] = []  # (rel_path, title, score, kind)
        claimed: dict[str, str] = {}  # norm -> title that claimed it (this section)

        # Pass 1: high-confidence variants claim files outright.
        pending: list[str] = []
        for title in sections[section]["titles"]:
            norm = normalize(title)
            hit = None
            if norm in by_norm:
                hit = (norm, 1.0, "exact")
            elif norm in KNOWN_ALIASES and KNOWN_ALIASES[norm] in by_norm:
                hit = (KNOWN_ALIASES[norm], 1.0, "alias")
            elif norm.replace(" ", "") in by_nospace:
                hit = (by_nospace[norm.replace(" ", "")], 0.97, "no-space")
            elif " ".join(sorted(norm.split())) in by_tokensort:
                hit = (by_tokensort[" ".join(sorted(norm.split()))], 0.93, "token-sort")
            elif strip64(norm) and strip64(norm) in by_strip64:
                hit = (by_strip64[strip64(norm)], 0.95, "64-variant")
            if hit and hit[0] in claimed:
                unmatched_titles[section].append(
                    f"{title} - collides with '{claimed[hit[0]]}' on '{hit[0]}'")
            elif hit:
                claimed[hit[0]] = title
                entries.append((choose(by_norm[hit[0]]), title, hit[1], hit[2]))
            else:
                pending.append(title)

        # Pass 2: containment and fuzzy over names this section hasn't
        # claimed, assigned globally by descending score so the strongest
        # claim wins (e.g. a bare series title can't steal a sequel's file).
        candidates: list[tuple] = []
        for title in pending:
            norm = normalize(title)
            for n in all_norms:
                if n in claimed:
                    continue
                scored = {
                    "contains": containment_score(norm, n),
                    "token-subset": token_subset_score(norm, n),
                    "token-sort-fuzzy": tokensort_ratio(norm, n),
                    "fuzzy": difflib.SequenceMatcher(None, n, norm).ratio(),
                }
                kind, score = max(scored.items(), key=lambda kv: kv[1])
                if score >= FUZZY_THRESHOLD:
                    candidates.append((score, title, n, kind))
        candidates.sort(key=lambda t: -t[0])
        resolved: set[str] = set()
        best_by_title: dict[str, tuple] = {}
        for score, title, n, kind in candidates:
            best_by_title.setdefault(title, (score, n, kind))
        for score, title, n, kind in candidates:
            if title in resolved or n in claimed:
                continue
            best_score, best_n, _ = best_by_title[title]
            if n != best_n and best_score - score < AMBIGUITY_MARGIN:
                unmatched_titles[section].append(
                    f"{title} - ambiguous between '{best_n}' ({best_score:.3f}) "
                    f"and '{n}' ({score:.3f})")
                resolved.add(title)
                continue
            claimed[n] = title
            resolved.add(title)
            entries.append((choose(by_norm[n]), title, score, kind))
        for title in pending:
            if title not in resolved and title not in claimed.values():
                unmatched_titles[section].append(title)

        for rel, _, _, _ in entries:
            used_files.add(rel)

        entries.sort(key=lambda e: str(e[0]).lower())
        if len(entries) > COLLECTION_ITEMS_COUNT:
            for rel, title, _, _ in entries[COLLECTION_ITEMS_COUNT:]:
                overflow[section].append(f"{title} ({rel})")
            entries = entries[:COLLECTION_ITEMS_COUNT]
        per_genre_out[ini] = entries

    # Write the ini files.
    if args.write:
        for ini, entries in per_genre_out.items():
            lines = ["[collection]"]
            for i, (rel, _, _, _) in enumerate(entries):
                sd_path = "sd:/" + rel.as_posix()
                item_type = 2 if rel.suffix.lower() in DISK_EXTENSIONS else 1
                lines.append(f"{i}_primary_path={sd_path}")
                lines.append(f"{i}_secondary_path=")
                lines.append(f"{i}_type={item_type}")
            ini.write_text("\n".join(lines) + "\n", encoding="utf-8")

    # Build the report.
    mode = "written" if args.write else "dry run - nothing written"
    report.append(f"Mode: {mode}. Card: `{sd_root}`. Games found: {len(games)}. "
                  f"Page titles: {total_listed}.")
    report.append("")
    report.append("## Collections")
    report.append("")
    for ini in ini_files:
        section = section_for_file.get(ini)
        if section is None:
            continue
        entries = per_genre_out.get(ini, [])
        listed = len(sections[section]["titles"])
        report.append(f"### {ini.stem} <- \"{section}\" "
                      f"({len(entries)}/{listed} matched)")
        for rel, title, score, kind in entries:
            report.append(f"- {title} -> `{rel}` (score {score:.3f}, {kind})")
        report.append("")

    if unmatched_titles:
        report.append("## Page titles with no matching game on the card")
        report.append("")
        for section, titles in unmatched_titles.items():
            report.append(f"### {section}")
            for t in titles:
                report.append(f"- {t}")
            report.append("")

    unused = [rel for rel in games if rel not in used_files]
    report.append(f"## Games on the card matched by no genre entry ({len(unused)})")
    report.append("")
    for rel in unused:
        report.append(f"- `{rel}`")
    report.append("")

    if skipped_copies:
        report.append("## Regional copies skipped (one copy kept per game)")
        report.append("")
        for line in sorted(set(skipped_copies)):
            report.append(f"- {line}")
        report.append("")

    if overflow:
        report.append("## Entries dropped by the 64-entry cap")
        report.append("")
        for section, titles in overflow.items():
            report.append(f"### {section}")
            for t in titles:
                report.append(f"- {t}")
            report.append("")

    if unmatched_sections or files_without_section:
        report.append("## Page/file mapping gaps")
        report.append("")
        for name in unmatched_sections:
            report.append(f"- page section with no file: {name}")
        for p in files_without_section:
            report.append(f"- file with no page section: {p.name}")
        report.append("")

    non_ascii = sorted({rel.as_posix() for rel in used_files
                        if not rel.as_posix().isascii()})
    if non_ascii:
        report.append("## Non-ASCII paths written (verify on hardware)")
        report.append("")
        for p in non_ascii:
            report.append(f"- `{p}`")
        report.append("")

    args.report.write_text("\n".join(report) + "\n", encoding="utf-8")
    print(f"report: {args.report}")

    matched_total = sum(len(e) for e in per_genre_out.values())
    unmatched_total = sum(len(t) for t in unmatched_titles.values())
    print(f"matched entries {'written' if args.write else 'planned'}: "
          f"{matched_total} across {len(per_genre_out)} files")
    print(f"unmatched page titles: {unmatched_total}; unused card games: {len(unused)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
