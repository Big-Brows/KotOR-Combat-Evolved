#!/usr/bin/env bash
set -euo pipefail

fail() { printf 'KotOR CE: %s\n' "$*" >&2; exit 1; }
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
profile=${K2_USER_DIR:-"$root/user-data"}
game=
academy=
prepare_only=0
while (($#)); do
    case "$1" in
        --game-dir) (($# >= 2)) || fail 'Missing KotOR folder.'; game=$2; shift 2 ;;
        --jka-dir) (($# >= 2)) || fail 'Missing Jedi Academy folder.'; academy=$2; shift 2 ;;
        --prepare-only) prepare_only=1; shift ;;
        *) fail "Unknown option: $1" ;;
    esac
done
[[ -n "$game" && -r "$game/chitin.key" && -r "$game/dialog.tlk" ]] ||
    fail 'Supply your owned KotOR game data using --game-dir.'
[[ -n "$academy" && -r "$academy/base/assets0.pk3" && -r "$academy/base/assets1.pk3" ]] ||
    fail 'Supply your owned Jedi Academy GameData folder using --jka-dir.'
[[ -f "$root/data/patches.tsv" ]] || fail 'The native CE patch payload is missing.'
command -v python3 >/dev/null || fail 'Python 3 is required for first-run setup.'
python3 "$root/setup-native-ce.py" --data "$root/data" --profile "$profile" \
    --game-dir "$game" --jka-dir "$academy" --lazy-models
((prepare_only == 0)) || exit 0
game=$(cd -- "$game" && pwd -P)
academy=$(cd -- "$academy" && pwd -P)
cd -- "$profile"
if [[ -f swkotor.ini ]] && grep -Eiq '^[[:space:]]*SAVES[[:space:]]*=' swkotor.ini; then
    fail 'Remove the custom SAVES alias from this CE profile before launching.'
fi
unset K2_DATA_DIR K1_ENGAGE_ARENA K2_INPUT
export K2_ASSET_DIR="$game" K2_USER_DIR="$PWD" K2_CLOUDSAVES=0 K2_WORKSHOP=0
export K1_ENGAGE_PROTOTYPE=1 K1_ENGAGE_STORY=1 K1_ENGAGE_SANDBOX=1 K1_SANDBOX_DEVELOPER=1
export K1_ENGAGE_RED=1 K1_ENGAGE_PURPLE=1 K1_ENGAGE_DISMEMBERMENT=1 K1_ENGAGE_ANATOMICAL_RIG=1
export K1_ENGAGE_VIEW_PITCH=1 K1_ENGAGE_ENEMY_AI=1 K1_ENGAGE_DARK_JEDI=1 K1_ENGAGE_NPC_TYPE=dark-jedi
export K1_NATIVE_PATCH_DIR="$root/data" K1_NATIVE_JKA_DIR="$academy"
export K1_NATIVE_MODEL_HELPER="$root/setup-native-ce.py"
export K1_NATIVE_PYTHON="$(command -v python3)"
cache=$(mktemp -d "${TMPDIR:-/tmp}/kotor-ce-cache.XXXXXXXX")
cleanup() {
    rm -f -- "$cache"/kotor-ce-model-*
    rmdir -- "$cache"
}
trap cleanup EXIT
export K1_NATIVE_MODEL_CACHE="$cache"
"$root/bin/k1"
