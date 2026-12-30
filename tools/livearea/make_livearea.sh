#!/bin/bash
# LiveArea art from the user's own game files: renders MENU.swf's title and LEGAL.swf's bird with
# hosttest at twice the Vita size, then make_livearea.py lays them out.
#   tools/livearea/make_livearea.sh GAME_DIR FONTS_DIR OUT_DIR [BACKGROUND.png]
# GAME_DIR has game/MENU.swf and game/LEGAL.swf (and MENU_VIGNETTES.swf: the 2026 build's title
# scenes); FONTS_DIR has synjUnicode_20.{fnt,dds}. HOSTTEST: a hosttest built already.
# Then build with cmake -DLIVEAREA_DIR=OUT_DIR. The PNGs are made from game art: never commit them.
set -e
GAME=$(realpath "$1"); FONTS=$(realpath "$2"); OUT=$(realpath -m "$3"); BG=${4:+$(realpath "$4")}
REPO=$(cd "$(dirname "$0")/../.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
cd "$REPO"
if [ -n "$HOSTTEST" ]; then
  cp "$HOSTTEST" "$W/hosttest"
else
  engine=()
  for f in src/*.c third_party/libtess2/Source/*.c; do
    case $f in src/main.c | src/audio.c | src/trophies.c) continue ;; esac   # the Vita's
    engine+=("$f")
  done
  gcc -O2 -w -DCC_NET -Ithird_party/libtess2/Include -o "$W/hosttest" tools/hosttest.c "${engine[@]}" -lm -lz -lpthread
fi
cd "$W"
export CC_SCALE=2 CC_FONT_DIR="$FONTS"
run() {   # file out frame
  CC_SNAP_FROM=$3 timeout 300 ./hosttest --as "$GAME" "$1" "$2" $(($3 + 1)) "$3" > "$2.log" 2>&1 ||
    { echo "rendering $1 failed:" >&2; tail -5 "$2.log" >&2; return 1; }
}
# MENU.swf: sprite 626 = news bar, shape 354 = logo, shape 600 = backdrop. The scene with grey
# buttons: that takes the Steam Edition badge off; the logo without them: no Vita Edition badge
CC_PS_BUTTONS=grey AS_HIDE_CHAR=626 AS_HIDE_SHAPES=354 run MENU.swf scene 120
AS_HIDE_CLIPS=1 AS_HIDE_SHAPES=600 CC_BG=0,0,0 run MENU.swf logok 120
AS_HIDE_CLIPS=1 AS_HIDE_SHAPES=600 CC_BG=255,255,255 run MENU.swf logow 120
# The 2026 build's MENU.swf has no painted scene: its title plays MENU_VIGNETTES.swf. Frame 1826
# is the beach ball match, the Red and Blue Knights on either side of the gate
if [ -e "$GAME/game/MENU_VIGNETTES.swf" ]; then run MENU_VIGNETTES.swf match 1826; fi
# LEGAL.swf frame 150: the bird sitting still (with grey buttons, as checked); sprite 15 = white backdrop, "legal" = the small print
CC_PS_BUTTONS=grey AS_HIDE_CHAR=15 AS_HIDE=legal CC_BG=0,0,0 run LEGAL.swf behk 150
CC_PS_BUTTONS=grey AS_HIDE_CHAR=15 AS_HIDE=legal CC_BG=255,255,255 run LEGAL.swf behw 150
python3 -I - "$W" <<'PY'
import os
import sys
import numpy as np
from PIL import Image
d = sys.argv[1]
for name in ('scene', 'match'):
    if os.path.exists(f'{d}/{name}_000.ppm'):
        Image.open(f'{d}/{name}_000.ppm').save(f'{d}/{name}.png')
for name in ('logo', 'behemoth'):
    p = 'logo' if name == 'logo' else 'beh'
    k = np.asarray(Image.open(f'{d}/{p}k_000.ppm')).astype(float)   # over black
    w = np.asarray(Image.open(f'{d}/{p}w_000.ppm')).astype(float)   # over white
    a = np.clip(1 - (w - k).mean(axis=2) / 255, 0, 1)
    rgb = np.clip(np.where(a[..., None] > 0.01, k / np.maximum(a[..., None], 1e-3), 0), 0, 255)
    Image.fromarray(np.dstack([rgb, a * 255]).astype(np.uint8), 'RGBA').save(f'{d}/{name}.png')
PY
V=$(sed -n 's/.*VITA_VERSION *"\([0-9]*\)\.\([0-9]*\)".*/\1 \2/p' "$REPO/CMakeLists.txt")
python3 -I "$REPO/tools/livearea/make_livearea.py" "$W" "$FONTS" "$OUT" "$(echo $V | awk '{printf "V%d.%s", $1, $2}')" "$BG"
