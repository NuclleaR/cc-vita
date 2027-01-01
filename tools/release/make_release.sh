#!/bin/bash
# The VPK that may be given to others, and what has to be published beside it.
#
#   tools/release/make_release.sh [OUT]    OUT: build/release if not said; needs VITASDK, Python and
#                                          the internet (the libraries' sources, fetched once)
#
# OUT/publish gets cc-vita.vpk, the sources of the LGPL libraries in it and SHA256SUMS. Put all of
# them in one GitHub release, its tag on the very commit this was built from: the LGPL wants
# everyone to be able to build the program again with other versions of those libraries.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${VITASDK:?VITASDK is not set}"
out=${1:-build/release}
mkdir -p "$out"
out=$(realpath "$out")

python3 tools/release/sources.py "$out" "$VITASDK"

# each option said, so that nothing stays from another build in the same folder
cmake -S . -B "$out/build" -DCMAKE_BUILD_TYPE=Release -DLICENSES_DIR="$out/licenses" \
    -DLIVEAREA_DIR= -DTROPHY_ICONS= -DCC_TROPHIES=OFF -DCC_BENCH=OFF -DCC_NET=ON >"$out/build.log"
cmake --build "$out/build" -j "$(nproc)" >>"$out/build.log" 2>&1 || { tail -20 "$out/build.log"; exit 1; }

python3 tests/vpk_test.py "$out/build/cc_vita.vpk" "$out/build/cc_vita.map"

mkdir -p "$out/publish"
cp "$out/build/cc_vita.vpk" "$out/publish/cc-vita.vpk"
cp "$out"/sources/* "$out/publish/"
cd "$out/publish"
rm -f SHA256SUMS
sha256sum -- * >"$out/SHA256SUMS"
mv "$out/SHA256SUMS" .
echo "ready: $out/publish"
ls -l
