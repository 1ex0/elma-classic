#!/bin/bash
# Compares the physics, after build.sh: the same random rides on all levels
# with the unchanged game, with the GBA core on this computer, and with the GBA
# core in mGBA. The hashes cover every bit of the state after every step.
set -e
cd "$(dirname "$0")/.."
MGBA="${MGBA:-/Applications/mGBA.app/Contents/MacOS/mGBA}"
T=build/tools
make -s test >/dev/null
cmake --build build/tools -j4 >/dev/null
( cd build/data && ../tools/physorig_sametrig 4000 > ../orig.txt ) &
$T/physhost build/pack.bin 4000 > build/host.txt &
$T/physhost build/pack.bin 400 > build/host400.txt &
ELMA_OUT=build/gba.txt "$MGBA" -C audioSync=0 -C videoSync=0 -C fpsTarget=6000 -C mute=1 \
	--script tools/verify.lua build/phystest.gba >/dev/null 2>&1 &
wait
same() { # file file: how many levels are the same
	join <(awk '{print $1,$2}' "$1" | sort) <(awk '{print $1,$2}' "$2" | sort) | awk '$2==$3' | wc -l
}
echo "original game = GBA core on this computer, 4000 steps: $(same build/orig.txt build/host.txt) of 54 levels"
echo "GBA core on this computer = on the GBA, 400 steps: $(same build/host400.txt build/gba.txt) of 54 levels"
awk '{s+=$NF} END {c=s/NR; printf "a step takes %d cycles, %.0f%% of the processor\n", c, c*79.42/167772.16}' build/gba.txt
