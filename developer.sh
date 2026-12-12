#!/usr/bin/env bash
# Native KotOR: CE development entry point for Linux and macOS.
set -euo pipefail

fail() { printf 'KotOR: CE: %s\n' "$*" >&2; exit 1; }

if [[ ${1:-} == --help ]]; then
    printf '%s\n' 'Usage: bash developer.sh <KotOR game-data folder> <expanded CE test profile>' \
        'Build with cmake --preset k1-host-pc and cmake --build --preset k1-host-pc.'
    exit 0
fi
[[ $# == 2 ]] || fail 'Run bash developer.sh --help for usage.'

case $(uname -s) in
    Linux) platform=linux ;;
    Darwin) platform=macos ;;
    *) fail 'This entry point requires a native Linux or macOS build.' ;;
esac

root=$(cd -- "$(dirname -- "$0")" && pwd -P)
game=$(cd -- "$1" && pwd -P) || fail 'KotOR game-data folder does not exist.'
profile=$(cd -- "$2" && pwd -P) || fail 'CE test profile does not exist.'
case "$profile/" in
    "$game/"*) fail 'Use a separate writable CE profile outside the game-data folder.' ;;
esac
[[ -r "$game/chitin.key" && -r "$game/dialog.tlk" && -d "$game/streamwaves" ]] ||
    fail 'Select the KotOR 1 folder containing chitin.key, dialog.tlk and streamwaves.'
[[ -w "$profile" ]] || fail 'The CE test profile must be writable.'
if [[ -f "$profile/swkotor.ini" ]] && grep -Eiq '^[[:space:]]*SAVES[[:space:]]*=' "$profile/swkotor.ini"; then
    fail 'Use a CE test profile without a custom SAVES alias.'
fi

engine="$root/platforms/out/k1-host-pc/$platform/k1"
[[ -x "$engine" ]] || fail "Build the native k1-host-pc preset first (expected $engine)."
[[ -s "$profile/modules/sandbox.txt" ]] || fail 'The CE profile is missing its Sandbox module manifest.'
for model in k1jarig k1jared k1jablue; do
    for ext in mdl mdx; do
        file="$profile/override/$model.$ext"
        [[ -s "$file" ]] || fail "Missing CE asset: override/$model.$ext"
        if head -c 5 "$file" | grep -Eaq '^KLM[12]$'; then
            fail 'The Windows compact profile uses Windows-only model patches. Use an expanded CE test profile.'
        fi
    done
done

unset K2_DATA_DIR K1_ENGAGE_ARENA K2_INPUT
export K2_ASSET_DIR="$game" K2_USER_DIR="$profile" K2_CLOUDSAVES=0 K2_WORKSHOP=0
export K1_ENGAGE_PROTOTYPE=1 K1_ENGAGE_STORY=1 K1_ENGAGE_SANDBOX=1 K1_SANDBOX_DEVELOPER=1
export K1_ENGAGE_RED=1 K1_ENGAGE_PURPLE=1 K1_ENGAGE_DISMEMBERMENT=1 K1_ENGAGE_ANATOMICAL_RIG=1
export K1_ENGAGE_VIEW_PITCH=1 K1_ENGAGE_ENEMY_AI=1 K1_ENGAGE_DARK_JEDI=1 K1_ENGAGE_NPC_TYPE=dark-jedi
exec "$engine"
