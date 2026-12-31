#!/bin/bash
# Cuts the shapes of the game's files into triangles on the PC: files load several times faster on
# the Vita with them, the game's start most of all. Without them, or for a file that has none, the
# Vita does it itself at every load.
#   tools/cut_shapes.sh GAME_DIR [OUT_DIR]
# GAME_DIR has game/ and levels/. Copy OUT_DIR (GAME_DIR/cut without it) to
# ux0:data/CastleCrashers/cut/. Make them again when the game's files change; one left from other
# files does no harm. Needs gcc and zlib. They are made from the game's art: never commit them.
set -euo pipefail
game=$(realpath "$1")
out=$(realpath -m "${2:-$game/cut}")
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

engine=()
for f in src/*.c third_party/libtess2/Source/*.c; do
    case $f in src/main.c | src/audio.c | src/trophies.c) continue ;; esac   # the Vita's
    engine+=("$f")
done
jobs=$(($(nproc) > 1 ? $(nproc) - 1 : 1))
printf '%s\n' tools/cut_shapes.c "${engine[@]}" |
    xargs -P "$jobs" -I{} sh -c 'gcc -std=gnu11 -O2 -w -DNDEBUG -DCC_NET -Ithird_party/libtess2/Include -c "$1" -o "$2/$(basename "$1" .c).o"' _ {} "$work"
gcc "$work"/*.o -o "$work/cut_shapes" -lm -lz -lpthread

mkdir -p "$out"
# (a folder may have a file's name twice, in small letters and in capitals: once is enough)
find "$game/game" "$game/levels" -iname '*.swf' | sort -f | awk '{ k = tolower($0) } k != last { print; last = k }' |
    xargs -d '\n' -P "$jobs" -n 4 "$work/cut_shapes" "$out"
echo "$(find "$out" -name '*.cut' | wc -l) files, $(du -sh "$out" | cut -f1), in $out"
