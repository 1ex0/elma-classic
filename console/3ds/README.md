# Elasto Mania for Nintendo 3DS

[All ports](../../README.md) · [Shared code](../../port/README.md)

Homebrew `.3dsx` on plain libctru. The top screen has the game at its native
400x240, drawn by the original software renderer.

The touch screen (`bottom.cpp`):

- **in a game**: map of the whole level with the bike, apples, killers and the
  flower; touch the map or ZOOM for a closer view that follows the bike. Time,
  apples left, the three best times of the level, and RESTART, NAVI (the small
  map on the top screen) and EXIT buttons
- **in menus**: the player's progress and total time, and buttons for the menu
- **in the editor**: the whole editor, used with the stylus. The top screen is a
  magnifier around the pointer

<p>
  <img src="docs/title.gif" width="400" alt="Title screen and main menu">
  <img src="docs/levels.gif" width="400" alt="Choosing a level">
  <img src="docs/gameplay.gif" width="400" alt="Warm Up: the apple, then the flower">
</p>

Filmed in Azahar, both screens. The bar over the map shows the apples that are
left and the time.

## Install

The [releases](https://github.com/1ex0/elma-classic/releases) have the program
without the data of the game. Put it next to the files of your own copy of the full
version (`ELMA.RES`, and `DEFAULT.LGR` in the folder `LGR`):

```
sdmc:/3ds/elma/
    elma.3dsx             the file elma-3ds.3dsx
    elma.res
    lgr/default.lgr
```

## Build

	console/3ds/build.sh <folder with ELMA.RES and LGR>

Needs devkitPro with `3ds-dev` and `3ds-mbedtls`, and CMake. Copy the contents of `console/3ds/sdcard` to
the root of the SD card and start it from the Homebrew Launcher. Sound needs
the DSP firmware dumped to `sdmc:/3ds/dspfirm.cdc` (Rosalina: *Miscellaneous
options* / *Dump DSP firmware*); without it the game runs silently.

## Controls

| Game | Button |
|---|---|
| Gas | A or ZR |
| Brake | B or ZL |
| Rotate left / right | D-pad, circle pad, L / R |
| Turn around | X or Y |
| Minimap | Select |
| Timer / hide the rider | C-stick down / up |
| Leave the level | Start |

Menus: D-pad, A to choose, B to go back, L / R for pages, X for the keyboard.
*Customize controls* in the options has no effect here.

## Updates

*Options* / *Updates* shows the version of the port, and looks for a newer one in
the [releases](https://github.com/1ex0/elma-classic/releases) of this repository.
The game also looks once after every start, in the background: loading does not wait
for it, and without a network nothing happens. If there is a new version, the main
menu asks whether to install it, never during a ride. Nothing is downloaded without a
yes. An empty file `noupdate.txt` next to `elma.res` turns the check at the start off.
The connection is encrypted, the certificate of the server is checked, and the
file is installed only if its size and SHA-256 are those GitHub gives. The old
version stays if anything fails. If it says *Check the date and time of the
console*, they are wrong: certificates are valid for a certain time.

The new program takes the place of the old `.3dsx`. The game closes then, start it
again from the Homebrew Launcher.

## Testing

`elma_test.3dsx` plays a script and takes screenshots of both screens, see
`port/console_test.h`. It was checked in Azahar and on a real console.
The game needs the speed of a New 3DS for a steady 60 fps; speed on an old 3DS
has not been measured.
