#!/bin/bash
# build.sh <folder of the original game>
# Builds console/vita/build/elma.vpk and puts the game data in console/vita/data.
set -e
GAME="$1"
if [ -z "$GAME" ]; then echo "usage: build.sh <folder with ELMA.RES and LGR>"; exit 1; fi
GAME="$(cd "$GAME" && pwd)"
cd "$(dirname "$0")"
for f in elma.res lgr; do
	[ -e "$GAME/$f" ] || { echo "$GAME/$f not found"; exit 1; }
done
export VITASDK="${VITASDK:-/usr/local/vitasdk}"
cmake -S . -B build
cmake --build build -j8
D=data/elma
mkdir -p $D/lgr $D/lev $D/rec
cp "$GAME/elma.res" $D/elma.res
cp -R "$GAME/lgr/." $D/lgr/
echo "Install $(pwd)/build/elma.vpk and copy $(pwd)/data/elma to ux0:data/"
