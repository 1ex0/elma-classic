# Shared code of the ports

[All ports](../README.md)

| Folder | System | Screen | Checked on |
|---|---|---|---|
| [console/switch](../console/switch/README.md) | Nintendo Switch, libnx | 1280x720 | console |
| [console/vita](../console/vita/README.md) | PlayStation Vita, VitaSDK | 960x544 | Vita3K |
| [console/3ds](../console/3ds/README.md) | Nintendo 3DS, libctru | 400x240 + touch screen | Azahar |
| [console/gba](../console/gba/README.md) | Game Boy Advance | 240x160 | mGBA |

Switch, Vita and 3DS have the complete game with its software renderer and share
everything here. The GBA version has its own program for the console and uses
this code for the tools that convert the game.

- `game.cmake`: the list of source files and the compiler flags
- `shim/`, `compat.cpp`, `win_shim.h`: names of Visual C++ and Windows. `long`
  is defined as `int`, as the data files need 32 bits
- `console.cpp`: what the consoles have in common (buttons, on-screen keyboard,
  pointer of the editor, sound); each has its own `platform_*.cpp`
- `console_test.h`: scripted buttons, screenshots and films, for the `elma_test`
  builds
- `version.h`: the version of the ports
- `update.cpp`, `updatemenu.cpp`: updates from the releases on GitHub, over HTTPS
  with mbedTLS
- `capture/`: makes the GIFs of the READMEs
- `icon.py`: draws the icons

## GIFs

`capture/mkride` rides level 1 with the keys of `capture/warmup.txt` and the
original physics, and writes a replay, a `state.dat` and a save file for the GBA.
The `elma_test` builds then play `capture/script.txt` and write a film, which
`capture/gif.py` turns into GIFs:

```sh
cmake -S port/capture -B build-capture && cmake --build build-capture
cd <folder with elma.res and lgr>
<repository>/build-capture/mkride <repository>/port/capture/warmup.txt warmup
mkdir test && cp <repository>/port/capture/script.txt test/
<repository>/build-capture/film .        # or elma_test in an emulator
python3 <repository>/port/capture/gif.py test/film.raw 0 90 title.gif
```

For the GBA, `console/gba/tools/play.lua` films in mGBA.

## Releases

1. set the version in `version.h`, two numbers with a dot: 1.01 is newer than 1.00
2. `port/release.sh <folder of the game>` builds all and puts these files in
   `build-release`. Consoles look for exactly these names:

| File | For |
|---|---|
| `elma-switch.nro` | Switch |
| `elma-3ds.3dsx` | 3DS |
| `elma-vita.vpk` | Vita, to install |
| `elma-vita-eboot.bin` | Vita, for updates |
| `LICENSE.md`, `THIRD_PARTY.txt` | have to be there as well |

3. publish them with the tag `v1.01`. Consoles take the newest release that is not
   a draft or a pre-release

`tests/update/run.sh <mbedTLS 2.28>` tries the updates with damaged files, wrong
certificates and lost connections.

## Changes in the original files

- C++ of today: the scope of `for` variables, pointers that were kept in `int`
- the size of the screen comes from `SCREEN.H` (`ELMA_SCREEN=WxH`), and what was
  drawn for 640x480 is scaled or centered
- bugs: reading behind the end of the ground texture on screens narrower than
  640 pixels (`ECSET.CPP`), and using a palette after it was deleted at small
  scales (`LGRFILE.CPP`)
- `OPTIONS.CPP`, `MAINMENU.CPP`, `VALASZT2.CPP`: updates
- `TOPOL`, `KIRAJ320`: best times and the time of the game for the second screen
- the files are in `src` and `desktop/F_WIN`, not in the root
- `ALL.H`, `ADATOK.CPP`: a few lines for the GBA version, under `ELMA_GBA`

The physics is not changed.

## License

[LICENSE.md](../LICENSE.md) applies to the ports as well: CC BY-NC-SA 4.0 with
the additional limits in its preamble. No commercial use, no cheats. Elasto
Mania is a trademark of its owners, who have nothing to do with these ports.
