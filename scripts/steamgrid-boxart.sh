#!/usr/bin/env bash
#
# steamgrid-boxart.sh - batch-fetch SteamGridDB covers for a folder of N64 ROMs
# and write them where the N64FlashcartMenu NextUI theme reads sidecar art.
#
# For each ROM directly inside <games folder>, it searches SteamGridDB by the
# cleaned-up filename, downloads a portrait cover, resizes it to fit the menu's
# 288px art box, and (by default) converts it to a libdragon .sprite via
# mksprite - writing to <games folder>/.media/<rom name>.sprite. Games it cannot
# match are reported at the end.
#
# Requires: curl, jq, magick (ImageMagick); mksprite unless --format png.

set -euo pipefail

readonly PROG="${0##*/}"
readonly API_BASE="https://www.steamgriddb.com/api/v2"

# Defaults
FORMAT="rgba16"          # rgba16 | ci8 | png
COMPRESS="1"             # mksprite --compress level
EXT="z64,n64,v64"        # ROM extensions treated as games
DIMENSIONS="600x900"     # SteamGridDB grid dimensions to request (2:3 cover)
SIZE="288x288"           # resize bounding box (menu caps art at 288px)
FORCE=0
DRY_RUN=0
SLEEP="0"
KEY="${STEAMGRIDDB_API_KEY:-${SGDB_API_KEY:-}}"
VERBOSE=0
FOLDER=""

usage() {
    cat <<EOF
Usage: $PROG [options] <games folder>

Fetch SteamGridDB covers for every ROM in <games folder> and write NextUI
sidecar art into <games folder>/.media/.

Options:
  -k, --key KEY        SteamGridDB API key. Falls back to env
                       STEAMGRIDDB_API_KEY or SGDB_API_KEY.
  -f, --format FMT     rgba16 (default) | ci8 | png
  -c, --compress LVL   mksprite compression level. Default 1. Ignored for png.
      --ext LIST       Comma-separated ROM extensions to treat as games.
                       Default: $EXT
      --force          Re-fetch and overwrite even if art already exists.
                       Default: skip games that already have a .sprite or .png.
      --dimensions WH  SteamGridDB grid dimensions to request. Default 600x900.
      --size WH        Resize bounding box, WxH. Default 288x288.
      --sleep SECS     Delay between games (politeness for big libraries).
      --dry-run        Show what would be done; no network calls or writes.
  -v, --verbose        Log each step.
  -h, --help           Show this help.

Hidden files (anything starting with '.', including macOS ._* shadow files and
the .media output folder) are always ignored. Subfolders are not descended.

Examples:
  export STEAMGRIDDB_API_KEY=xxxx
  $PROG "/Volumes/NO NAME/games"
  $PROG --dry-run "/Volumes/NO NAME/games"
  $PROG --format ci8 --force "/Volumes/NO NAME/games"
EOF
}

log()  { [ "$VERBOSE" -eq 1 ] && printf '%s\n' "$*" >&2 || true; }
err()  { printf '%s: error: %s\n' "$PROG" "$*" >&2; }
die()  { err "$*"; exit 1; }
need() { command -v "$1" >/dev/null 2>&1 || die "required tool '$1' not found on PATH"; }

# --- Parse arguments ---------------------------------------------------------
args=()
while [ $# -gt 0 ]; do
    case "$1" in
        -k|--key)       KEY="${2:-}"; shift 2 ;;
        -f|--format)    FORMAT="${2:-}"; shift 2 ;;
        -c|--compress)  COMPRESS="${2:-}"; shift 2 ;;
        --ext)          EXT="${2:-}"; shift 2 ;;
        --force)        FORCE=1; shift ;;
        --dimensions)   DIMENSIONS="${2:-}"; shift 2 ;;
        --size)         SIZE="${2:-}"; shift 2 ;;
        --sleep)        SLEEP="${2:-}"; shift 2 ;;
        --dry-run)      DRY_RUN=1; shift ;;
        -v|--verbose)   VERBOSE=1; shift ;;
        -h|--help)      usage; exit 0 ;;
        --)             shift; while [ $# -gt 0 ]; do args+=("$1"); shift; done ;;
        -*)             die "unknown option: $1 (try --help)" ;;
        *)              args+=("$1"); shift ;;
    esac
done

[ "${#args[@]}" -gt 0 ] || { usage >&2; echo >&2; die "missing <games folder>"; }
[ "${#args[@]}" -eq 1 ] || die "expected one <games folder>, got ${#args[@]} arguments"
FOLDER="${args[0]}"

# --- Validate ----------------------------------------------------------------
case "$FORMAT" in
    rgba16|ci8|png) ;;
    *) die "invalid --format '$FORMAT' (expected rgba16, ci8, or png)" ;;
esac

[ -d "$FOLDER" ] || die "games folder does not exist: $FOLDER"

need curl
need jq
need magick
[ "$FORMAT" = "png" ] || need mksprite

if [ "$DRY_RUN" -eq 0 ] && [ -z "$KEY" ]; then
    die "no API key (pass -k/--key or set STEAMGRIDDB_API_KEY / SGDB_API_KEY)"
fi

MEDIA="$FOLDER/.media"

# Lowercase, comma-split extension set as a space-padded string for matching.
ext_set=" $(printf '%s' "$EXT" | tr 'A-Z,' 'a-z ') "

# --- Temp workspace ----------------------------------------------------------
workdir="$(mktemp -d "${TMPDIR:-/tmp}/steamgrid-boxart.XXXXXX")"
cleanup() { rm -rf "$workdir"; }
trap cleanup EXIT

# --- Name helpers ------------------------------------------------------------
# Strip a leading "NN) " sort-order prefix (display-only in the menu).
strip_sort_prefix() { printf '%s' "$1" | sed -E 's/^[0-9]+\)[[:space:]]*//'; }

# Remove (...) and [...] groups, then collapse and trim whitespace.
strip_tags() {
    printf '%s' "$1" \
        | sed -E 's/\([^)]*\)//g; s/\[[^]]*\]//g; s/[[:space:]]+/ /g; s/^[[:space:]]+//; s/[[:space:]]+$//'
}

# --- SteamGridDB request helper ----------------------------------------------
# Echoes the JSON body on success (return 0). Returns 1 on a non-fatal failure
# (writing a short reason to stderr). Dies on auth failure (affects every game).
sgdb_get() {
    local url="$1" resp code body
    resp="$(curl -sSL -w $'\n%{http_code}' -H "Authorization: Bearer $KEY" "$url")" \
        || { echo "network error" >&2; return 1; }
    code="${resp##*$'\n'}"
    body="${resp%$'\n'*}"

    if [ "$code" = "401" ] || [ "$code" = "403" ]; then
        die "SteamGridDB auth failed (HTTP $code) - check your API key"
    fi
    # API error envelope ({"success":false,...}). jq's `//` treats false like
    # null, so test `.success == false` explicitly.
    if [ "$(printf '%s' "$body" | jq -r 'if .success == false then "false" else "true" end' 2>/dev/null)" = "false" ]; then
        printf '%s' "$body" | jq -r '(.errors // ["api error"]) | join("; ")' >&2
        return 1
    fi
    if [ "$code" = "429" ]; then
        echo "rate limited (HTTP 429)" >&2
        return 1
    fi
    if [ "$code" -lt 200 ] || [ "$code" -ge 300 ]; then
        echo "HTTP $code" >&2
        return 1
    fi
    printf '%s' "$body"
}

# Resolve a SteamGridDB game id for a search term. Echoes the id, or empty on no
# match. Always returns 0 so a miss never trips `set -e` in the caller.
resolve_id() {
    local term="$1" encoded json
    encoded="$(jq -rn --arg s "$term" '$s|@uri')"
    json="$(sgdb_get "$API_BASE/search/autocomplete/$encoded")" || { printf ''; return 0; }
    printf '%s' "$json" | jq -r '.data[0].id // empty'
}

# Resolve a cover URL for a game id. Echoes the URL, or empty. Always returns 0.
resolve_cover() {
    local id="$1" json url
    json="$(sgdb_get "$API_BASE/grids/game/$id?dimensions=$DIMENSIONS&types=static&nsfw=false&humor=false")" \
        || { printf ''; return 0; }
    url="$(printf '%s' "$json" | jq -r '.data[0].url // empty')"
    if [ -z "$url" ]; then
        # Fall back to any dimension.
        json="$(sgdb_get "$API_BASE/grids/game/$id?types=static&nsfw=false&humor=false")" \
            || { printf ''; return 0; }
        url="$(printf '%s' "$json" | jq -r '.data[0].url // empty')"
    fi
    printf '%s' "$url"
}

# --- Per-game processing -----------------------------------------------------
# Tallies and unmatched report list.
n_matched=0
n_skipped=0
n_unmatched=0
unmatched=()

# process_game <rom-path>; sets progress via echo, updates tallies.
process_game() {
    local rom="$1" file base term1 term2 id url out out_sprite out_png
    file="${rom##*/}"
    base="${file%.*}"          # output basename: raw name minus extension

    out_sprite="$MEDIA/$base.sprite"
    out_png="$MEDIA/$base.png"

    # Skip if art already exists (either form), unless forced.
    if [ "$FORCE" -eq 0 ] && { [ -e "$out_sprite" ] || [ -e "$out_png" ]; }; then
        n_skipped=$((n_skipped + 1))
        printf '[skip] %s (art exists)\n' "$file" >&2
        return 0
    fi

    term1="$(strip_sort_prefix "$base")"
    term2="$(strip_tags "$term1")"

    if [ "$DRY_RUN" -eq 1 ]; then
        local dest="$out_sprite"
        [ "$FORMAT" = "png" ] && dest="$out_png"
        printf '[dry]  %s\n         search: "%s"%s\n         -> %s\n' \
            "$file" "$term1" \
            "$([ "$term2" != "$term1" ] && printf ' (retry: "%s")' "$term2" || true)" \
            "$dest" >&2
        n_matched=$((n_matched + 1))
        return 0
    fi

    # Resolve game id (primary, then tag-stripped retry).
    id="$(resolve_id "$term1")"
    if [ -z "$id" ] && [ -n "$term2" ] && [ "$term2" != "$term1" ]; then
        log "  no hit for \"$term1\"; retrying \"$term2\""
        id="$(resolve_id "$term2")"
    fi
    if [ -z "$id" ]; then
        n_unmatched=$((n_unmatched + 1)); unmatched+=("$file  (no game match)")
        printf '[miss] %s (no game match)\n' "$file" >&2
        return 0
    fi
    log "  game id $id"

    url="$(resolve_cover "$id")"
    if [ -z "$url" ]; then
        n_unmatched=$((n_unmatched + 1)); unmatched+=("$file  (no cover art)")
        printf '[miss] %s (no cover art)\n' "$file" >&2
        return 0
    fi
    log "  cover $url"

    # Download.
    local dl="$workdir/download"
    if ! curl -fsSL -o "$dl" "$url" || [ ! -s "$dl" ]; then
        n_unmatched=$((n_unmatched + 1)); unmatched+=("$file  (download failed)")
        printf '[miss] %s (download failed)\n' "$file" >&2
        return 0
    fi

    # Resize (fit within box, preserve aspect, downscale only).
    local resized="$workdir/$base.png"
    if ! magick "$dl" -resize "$SIZE" "$resized"; then
        n_unmatched=$((n_unmatched + 1)); unmatched+=("$file  (resize failed)")
        printf '[miss] %s (resize failed)\n' "$file" >&2
        return 0
    fi

    mkdir -p "$MEDIA"

    if [ "$FORMAT" = "png" ]; then
        mv -f "$resized" "$out_png"; out="$out_png"
    else
        local mkfmt="RGBA16"; [ "$FORMAT" = "ci8" ] && mkfmt="CI8"
        if ! mksprite --format "$mkfmt" --compress "$COMPRESS" -o "$MEDIA" "$resized"; then
            n_unmatched=$((n_unmatched + 1)); unmatched+=("$file  (mksprite failed)")
            printf '[miss] %s (mksprite failed)\n' "$file" >&2
            return 0
        fi
        out="$out_sprite"
    fi

    n_matched=$((n_matched + 1))
    printf '[ok]   %s -> %s\n' "$file" "${out##*/}" >&2
}

# --- Main loop ---------------------------------------------------------------
shopt -s nullglob
found_any=0
for rom in "$FOLDER"/*; do
    [ -f "$rom" ] || continue
    file="${rom##*/}"
    case "$file" in .*) continue ;; esac          # ignore hidden files
    ext="${file##*.}"
    ext="$(printf '%s' "$ext" | tr 'A-Z' 'a-z')"
    case "$ext_set" in *" $ext "*) ;; *) continue ;; esac
    found_any=1
    process_game "$rom"
    [ "$SLEEP" != "0" ] && sleep "$SLEEP" || true
done
shopt -u nullglob

[ "$found_any" -eq 1 ] || die "no ROM files (${EXT}) found in: $FOLDER"

# --- Report ------------------------------------------------------------------
echo >&2
if [ "$DRY_RUN" -eq 1 ]; then
    printf '%s: dry run - %d game(s) would be processed, %d skipped (art exists).\n' \
        "$PROG" "$n_matched" "$n_skipped" >&2
else
    printf '%s: %d matched, %d skipped, %d unmatched.\n' \
        "$PROG" "$n_matched" "$n_skipped" "$n_unmatched" >&2
    if [ "$n_unmatched" -gt 0 ]; then
        echo "Unmatched games:" >&2
        for u in "${unmatched[@]}"; do printf '  %s\n' "$u" >&2; done
    fi
fi
