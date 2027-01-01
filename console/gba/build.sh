#!/bin/bash
# Builds console/gba/build/elma.gba with the data of the original game in it:
#   console/gba/build.sh [folder of the game]
# Without a folder it takes the files from console/gba/game:
#   console/gba/game/ELMA.RES
#   console/gba/game/LGR/DEFAULT.LGR
# elma-batteryless.gba is the same with the save in the flash chip of the ROM.
set -e
GAME="${1:-$(dirname "$0")/game}"
[ -d "$GAME" ] || { echo "No folder $GAME" >&2; exit 1; }
GAME="$(cd "$GAME" && pwd)"
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"

find_file() { # Case does not matter
	local f
	f="$(cd "$GAME" && find . -maxdepth 2 -ipath "./$1" -type f | head -1)"
	[ -n "$f" ] || { echo "No $1 in $GAME, see console/gba/README.md" >&2; exit 1; }
	echo "$GAME/$f"
}
RES="$(find_file elma.res)"
LGR="$(find_file lgr/default.lgr)"
mkdir -p build/data/lgr
cp "$RES" build/data/elma.res
cp "$LGR" build/data/lgr/default.lgr

# The tools for this computer, they contain the loading and the drawing of the game:
cmake -S tools -B build/tools -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/tools -j4 --target bake | grep -v "^\[" || true

# Levels, pictures and sounds, then the ROM:
( cd build/data && ../tools/bake ../pack.new )
if cmp -s build/pack.new build/pack.bin; then rm build/pack.new; else mv build/pack.new build/pack.bin; fi
make -j4
make -j4 BATTERYLESS=1
echo "Ready: $(pwd)/build/elma.gba and elma-batteryless.gba"
