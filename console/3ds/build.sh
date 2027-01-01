#!/bin/bash
# build.sh <folder of the original game>
# Builds elma.3dsx and puts everything the console needs in console/3ds/sdcard.
# Copy the contents of console/3ds/sdcard to the root of the SD card.
set -e
GAME="$1"
if [ -z "$GAME" ]; then echo "usage: build.sh <folder with ELMA.RES and LGR>"; exit 1; fi
GAME="$(cd "$GAME" && pwd)"
cd "$(dirname "$0")"
for f in elma.res lgr; do
	[ -e "$GAME/$f" ] || { echo "$GAME/$f not found"; exit 1; }
done
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="${DEVKITPRO:-/opt/devkitpro}/cmake/3DS.cmake"
cmake --build build -j8 --target elma_3dsx
D=sdcard/3ds/elma
mkdir -p $D/lgr $D/lev $D/rec
cp build/elma.3dsx $D/
cp "$GAME/elma.res" $D/elma.res
cp -R "$GAME/lgr/." $D/lgr/
echo "Ready: $(pwd)/sdcard"
