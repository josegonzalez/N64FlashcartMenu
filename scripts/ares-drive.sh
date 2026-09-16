#!/bin/bash
# Drive the menu ROM in the ares emulator with injected controller input.
#
# Requires a ROM built with -DDEV_INPUT_INJECT (see docs/99_developer_guide.md)
# and an ares build whose NCI READ/WRITE_CORE_MEMORY commands target RDRAM.
# Reads a script of "press <button>" / "shot <label>" / "wait <seconds>"
# lines from stdin, presses buttons by poking the ROM's injection word over
# ares' Network Control Interface, and collects named screenshots.
#
# Usage:
#   scripts/ares-drive.sh [rom [shots-dir]] < script.txt
#
# Environment:
#   ARES_APP       Path to ares.app (required if not at the default below)
#   ARES_SHOT_DIR  ares' configured screenshot directory
#   NCI_PORT       UDP port for ares' NCI (default 55359)
set -u

REPO="$(cd "$(dirname "$0")/.." && pwd)"
ROM="${1:-${REPO}/output/N64FlashcartMenu.n64}"
SHOTS_DIR="${2:-${REPO}/tmp/claude/shots}"
ELF="${REPO}/build/N64FlashcartMenu.elf"
ARES_APP="${ARES_APP:-/Applications/ares.app}"
ARES_SHOT_DIR="${ARES_SHOT_DIR:-${HOME}/Downloads/Nintendo 64}"
NCI_PORT="${NCI_PORT:-55359}"

# open(1) hands ares its own working directory, so a relative ROM path would
# never resolve and the failure looks like a broken emulator (rejected memory
# writes, no screenshots). Normalise both paths up front.
ROM="$(cd "$(dirname "${ROM}")" && pwd)/$(basename "${ROM}")"
mkdir -p "${SHOTS_DIR}"
SHOTS_DIR="$(cd "${SHOTS_DIR}" && pwd)"

nci() { echo -n "$1" | nc -u -w2 localhost "${NCI_PORT}"; }

# Resolve the injection word's address from the ELF symbol table. NCI routes
# addresses through the N64 memory map, so the KSEG0 address is used as-is.
addr=$(docker run --rm --platform linux/amd64 -v "${REPO}:/workspace" -w /workspace \
    n64fcm-toolchain:libdragon /opt/libdragon/bin/mips64-elf-nm build/N64FlashcartMenu.elf \
    | grep " dev_input_inject$" | awk '{print $1}')
if [ -z "${addr}" ]; then
    echo "dev_input_inject not found in ${ELF} - built without -DDEV_INPUT_INJECT?" >&2
    exit 1
fi
echo "dev_input_inject at 0x${addr}"

press() {
    local value
    case "$1" in
        up) value=1 ;;
        down) value=2 ;;
        left) value=4 ;;
        right) value=8 ;;
        fast) value=16 ;;
        a) value=32 ;;
        b) value=64 ;;
        r) value=128 ;;
        start) value=256 ;;
        lz) value=512 ;;
        *) echo "unknown button $1" >&2; return 1 ;;
    esac
    local b2=$(( (value >> 8) & 0xFF ))
    local b3=$(( value & 0xFF ))
    local reply
    reply=$(nci "WRITE_CORE_MEMORY ${addr} 00 00 $(printf "%02X" ${b2}) $(printf "%02X" ${b3})")
    case "${reply}" in
        *-1*) echo "press $1 REJECTED: ${reply}" >&2 ;;
    esac
}

marker=$(mktemp)
shot() {
    local label="$1"
    # Re-activate before every capture: losing foreground mid-run stalls
    # frame presentation again (see the activate above).
    osascript -e 'tell application "ares" to activate' 2>/dev/null || true
    touch "${marker}"
    sleep 0.5
    nci "SCREENSHOT" >/dev/null
    sleep 2
    local newest
    newest=$(find "${ARES_SHOT_DIR}" -name "*.png" -newer "${marker}" -type f | head -1)
    if [ -n "${newest}" ]; then
        cp "${newest}" "${SHOTS_DIR}/${label}.png"
        echo "shot: ${label}.png"
    else
        echo "shot FAILED: ${label}" >&2
    fi
}

# Input/Defocus defaults to Pause, which stops emulation whenever the ares
# window is unfocused: injected presses then pile up in the (paused) inject
# word and merge into one. Allow keeps the core running in the background.
open -n "${ARES_APP}" --args \
    --system "Nintendo 64" \
    --setting NCI/Enabled=true \
    --setting NCI/Port="${NCI_PORT}" \
    --setting Input/Defocus=Allow \
    "${ROM}"

sleep 12

# An unfocused ares window can be throttled by macOS to the point where no
# video frames are presented, which silently breaks SCREENSHOT. Activating
# the app restores presentation.
osascript -e 'tell application "ares" to activate' 2>/dev/null || true
sleep 1

while read -r cmd arg; do
    case "${cmd}" in
        press) press "${arg}"; sleep 0.6 ;;
        shot) shot "${arg}" ;;
        wait) sleep "${arg}" ;;
        "") ;;
        \#*) ;;
        *) echo "unknown command ${cmd}" >&2 ;;
    esac
done

nci "QUIT" >/dev/null
sleep 2
rm -f "${marker}"
echo "done"
