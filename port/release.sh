#!/bin/bash
# Builds the files of a release in build-release, see README.md:
#   port/release.sh <folder of the game>
set -e
GAME="$(cd "${1:?Usage: port/release.sh <folder of the game>}" && pwd)"
cd "$(dirname "$0")/.."
for p in switch vita 3ds; do
	console/$p/build.sh "$GAME" >/dev/null
done
D=build-release
rm -rf $D
mkdir $D
cp console/switch/build/elma.nro $D/elma-switch.nro
cp console/3ds/build/elma.3dsx $D/elma-3ds.3dsx
cp console/vita/build/elma.vpk $D/elma-vita.vpk
cp console/vita/build/elma.self $D/elma-vita-eboot.bin
cp LICENSE.md third_party/THIRD_PARTY.txt $D/
# The data of the game must not be in them:
python3 - "$GAME" $D/elma-* <<'X'
import os, sys
parts = []
for folder, _, files in os.walk(sys.argv[1]):
    for f in files:
        if f.lower() in ("elma.res", "default.lgr"):
            d = open(os.path.join(folder, f), "rb").read()
            parts += [d[i:i+48] for i in range(0, len(d)-48, 997) if len(set(d[i:i+48])) > 12]
assert len(parts) > 500, "the files of the game were not found"
for f in sys.argv[2:]:
    d = open(f, "rb").read()
    if any(p in d for p in parts):
        sys.exit(f + " contains data of the game")
X
ls -l $D
