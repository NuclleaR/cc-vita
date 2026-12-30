#!/bin/bash
# Builds the engine for the PC in build/host and runs the tests; hosttest is built there too.
#
# tests/run.sh [GAME_DIR]    GAME_DIR: your own copy's folder with game/ and levels/ (some
#                            tests look at the game's own files, and are left out without it)
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/host
mkdir -p "$out/obj"

cc=(gcc -std=gnu11 -O2 -g -Wall -DCC_NET -Ithird_party/libtess2/Include)
engine=()
for f in src/*.c third_party/libtess2/Source/*.c; do
    case $f in src/main.c | src/audio.c | src/trophies.c) continue ;; esac   # the Vita's
    engine+=("$f")
done
printf '%s\n' "${engine[@]}" tools/hosttest.c tests/*_test.c |
    xargs -P "$(($(nproc) - 1))" -I{} sh -c '"$@" -c {} -o "$0/$(basename {} .c).o"' "$out/obj" "${cc[@]}"

objs=()
for f in "${engine[@]}"; do objs+=("$out/obj/$(basename "$f" .c).o"); done
gcc "$out/obj/hosttest.o" "${objs[@]}" -o "$out/hosttest" -lm -lz -lpthread

failed=0
for t in tests/*_test.c; do
    name=$(basename "$t" .c)
    gcc "$out/obj/$name.o" "${objs[@]}" -o "$out/$name" -lm -lz -lpthread
    echo "== $name"
    "$out/$name" "$@" || failed=1
done

# The LiveArea page; its art too, where there are game files and Python has Pillow and NumPy
# (uv run --with pillow --with numpy tests/run.sh GAME_DIR)
echo "== livearea_test"
art=()
if [ $# -gt 0 ] && python3 -c 'import numpy, PIL' 2>/dev/null; then
    rm -rf "$out/livearea"
    HOSTTEST=$out/hosttest tools/livearea/make_livearea.sh "$1" "$1/fonts" "$out/livearea" && art=("$out/livearea") || failed=1
else
    echo "(the art is left out: it needs GAME_DIR, Pillow and NumPy)"
fi
python3 tests/livearea_test.py "${art[@]}" || failed=1
exit "$failed"
