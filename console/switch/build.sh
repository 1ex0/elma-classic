#!/bin/bash
# build.sh <folder of the original game>
# Builds elma.nro and puts everything the console needs in console/switch/sdcard.
# Copy the contents of console/switch/sdcard to the root of the SD card.
set -e
GAME="$1"
if [ -z "$GAME" ]; then echo "usage: build.sh <folder with ELMA.RES and LGR>"; exit 1; fi
GAME="$(cd "$GAME" && pwd)"
cd "$(dirname "$0")"
for f in elma.res lgr; do
	[ -e "$GAME/$f" ] || { echo "$GAME/$f not found"; exit 1; }
done
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="${DEVKITPRO:-/opt/devkitpro}/cmake/Switch.cmake"
cmake --build build -j8 --target elma_nro
D=sdcard/switch/elma
mkdir -p $D/lgr $D/lev $D/rec
cp build/elma.nro $D/
cp "$GAME/elma.res" $D/elma.res
cp -R "$GAME/lgr/." $D/lgr/
# The levels of the game are in elma.res. lev is for external ones, if wanted.
echo "Ready: $(pwd)/sdcard"
