# Elasto Mania for Game Boy Advance

[All ports](../../README.md) · [Shared code](../../port/README.md)

A port, not a remake: all 54 levels, the pictures, the sounds and the physics
are those of the original. The ROM is built from the files of your own copy of
the game and is about 14 MB.

<p>
  <img src="docs/title.gif" width="240" alt="Title screen and main menu">
  <img src="docs/levels.gif" width="240" alt="Choosing a level">
  <img src="docs/gameplay.gif" width="240" alt="Warm Up: the apple, then the flower">
</p>

Filmed in mGBA at the native 240x160, 20 of the 60 frames in a second.

## Files of the game

Two files of the original game are baked into the ROM. They are not in this
repository. Take them from the folder of your own copy of the full (registered)
version of Elasto Mania and put them here:

```
console/gba/game/
    ELMA.RES              levels, menus, fonts and sounds
    LGR/
        DEFAULT.LGR       the bike, the ground, the sky and all other pictures
```

Upper or lower case does not matter. Nothing else is needed: the 54 levels are
inside `ELMA.RES`, and the `LEV` and `REC` folders are not used. Git ignores what
is put there. The shareware version has another format of `ELMA.RES` and does not
work. Version 1.11h was used for testing.

## Build

```sh
console/gba/build.sh                          # with the files in console/gba/game
console/gba/build.sh "/path/to/Elasto Mania"  # or right from an installed game
```

Needs devkitPro with `gba-dev`, CMake and a C++ compiler for the computer. The
result is two ROMs in `console/gba/build`:

| ROM | The save is in | For |
|---|---|---|
| `elma.gba` | SRAM, 32 KB | emulators, flash cards, cartridges with a battery or FRAM |
| `elma-batteryless.gba` | the flash chip of the ROM | rewritable cartridges whose SRAM has no battery, see [below](#the-batteryless-version) |

They contain the data of the game, so **do not publish them**.

What happens:

1. `tools/bake.cpp` is compiled for the computer, together with the original
   code that loads and draws levels. It draws every level at 24 pixels for a
   meter (the scale of the original at 320x240), cuts it into 8x8 tiles, scales
   the parts of the bike, the animations, menus and the font, converts the
   sounds to 10512 Hz and writes all of it to `build/pack.bin` (see `src/pack.h`)
2. the ROM is compiled from `src/`, with the original physics files `VEKT2`,
   `ADATOK`, `UTKOZES`, `BEALLIT` and `LEPTET` and with `pack.bin`

The same files always give the same ROM.

## Controls

| Game | Button |
|---|---|
| Gas | A (or Up) |
| Brake | B (or Down) |
| Rotate left / right | Left / Right |
| Turn around | L or R |
| Minimap | Select |
| Leave the level | Start |

Menus: A to choose, B to go back, L / R for pages.

Up to 8 players, the five best times of each level, and 6 replays are kept in
the save. A replay is the list of pressed buttons, the ride is
calculated again from it.

The version of the port is on the second page of *Help* and in the header of the
ROM (1.00 as 100). There are no ROMs in the releases, as they would contain the data
of the game: for a new version, build it again. Saves stay valid.

## The batteryless version

Many cheap rewritable cartridges have SRAM but no battery, so a usual save is lost
when the power goes off. `elma-batteryless.gba` writes the save into the flash chip
that holds the game itself. Everything else is the same as in `elma.gba`.

**Is it for my cartridge?** Use it if `elma.gba` runs but forgets everything after
the power was off. It needs a flash chip of at least 16 MB that the console can
write to. For a flash card with an SD card (EverDrive, EZ-Flash and the like) use
`elma.gba`. Do not put a batteryless patch on either of them: this ROM has it built
in, and a patcher would change it a second time.

**Does it work?** *Help* in the main menu, third page, shows what was found at the
start:

| Shown | Meaning |
|---|---|
| `ROM flash, AMD A9/56` | AMD commands, lines D0 and D1 swapped |
| `ROM flash, AMD AA/55` | AMD commands |
| `ROM flash, Intel` | Intel commands |
| `SRAM` | no chip answered. The save goes to the SRAM as in `elma.gba`, and without a battery it will be lost. This is normal in an emulator |

To be sure, make a player, turn the console off for some seconds and look if the
player is still there.

**What is different in use**

- *Saving... Do not turn the power off* is shown while it writes. The chip has to
  erase a whole sector first, so the game and the sound stop, from a part of a
  second to some seconds, depending on the chip
- it writes only when something has changed: after a finished level, a skipped level,
  a new or another player, a saved replay, and when leaving *Options*. Never during
  a ride
- *Saving failed!* means that the chip did not take the data. The last good save
  stays
- writing the ROM to the cartridge again may erase the save. To keep it, make a copy
  of the whole cartridge first: the save is its last 256 KB
- a `.sav` file of `elma.gba` can not be taken over, and a backup of the SRAM does not
  have the save

**How it works**

- the two last 128 KB of the 16 MB, at `0xFC0000` and `0xFE0000`, hold one save each,
  with a counter and a checksum. Saves go to them in turns, and the head that makes
  one valid is written last. If the power goes off during writing, the save before is
  used
- the ROM has to end before `0xFC0000`. It is about 13.8 MB, and the build stops if it
  gets too big
- the chip can not be read while it works, so `src/flash.cpp` runs from EWRAM with
  interrupts and sound DMA off. The build checks that it calls nothing outside
- a sector can be erased about 100 000 times, which is not a limit in practice

`make BATTERYLESS=1` in `console/gba` builds only this ROM, when `build/pack.bin` is
there.

It was tested with imitated chips only, **not yet on a real cartridge**:
`build/tools/flashtest` tries all three kinds of commands, different sectors, and the
power going off at many points of a save, and `tools/flash.lua` imitates a chip for the
whole ROM in mGBA.

## The physics

It is the original code with the original 64 bit floating point numbers, only
the searches around it (near lines, apples) were rewritten. Two things had to be
exact for that:

- the addition of libgcc for ARM rounds wrongly in a rare case, see
  `src/softfp.s`
- `sin` and `cos` are those of fdlibm (`src/trig.cpp`), the same everywhere.
  Drawing uses a table

One step is 0.0055 in the time of the game, which is 79.4 steps in a second or
1.33 in a frame. Steps are counted by the time that has passed, and the picture
is moved forward by what is left.

`tools/verify.sh` rides randomly on all levels and compares every bit of the
state after every step:

	original game = GBA core on this computer, 4000 steps: 54 of 54 levels
	GBA core on this computer = on the GBA, 400 steps: 54 of 54 levels
	a step takes 92054 cycles, 44% of the processor

The first line uses the original game with the same `sin` and `cos`; those of
another system may differ in the last bit, as they do between PCs.

## What is different

- no editor, external levels, two player games or `.rec` files: they need a
  keyboard, a disk, or a second screen
- the view is 240x160 pixels, 10 x 6.7 meters, so less of a level is visible;
  the minimap helps
- pictures have 15 bit colors, and the sky moves only sideways

## Testing

- `make PROFILE=1` measures the parts of a frame. In the levels tried it has 48
  to 60 frames in a second, most of them 60; the speed of the game does not
  depend on it
- `cmake --build build/tools --target flashtest && build/tools/flashtest` and
  `tools/flash.lua` test the batteryless saves
- `tools/play.lua` plays a script in mGBA and takes screenshots

It was checked in mGBA, not yet on a real console.
