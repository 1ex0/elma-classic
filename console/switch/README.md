# Elasto Mania for Nintendo Switch

[All ports](../../README.md) · [Shared code](../../port/README.md)

Homebrew `.nro` on plain libnx: the system framebuffer, audout and hid. All
drawing is done by the original software renderer, at the native 1280x720.
No SDL or other framework is used.

<p>
  <img src="docs/title.gif" width="400" alt="Title screen and main menu">
  <img src="docs/levels.gif" width="400" alt="Choosing a level">
  <img src="docs/gameplay.gif" width="400" alt="Warm Up: the apple, then the flower">
</p>

Made with the code and the 1280x720 picture of this port on a computer, as no
emulator was used; `port/capture` has the program.

## Install

The [releases](https://github.com/1ex0/elma-classic/releases) have the program
without the data of the game. Put it next to the files of your own copy of the full
version (`ELMA.RES`, and `DEFAULT.LGR` in the folder `LGR`):

```
sdmc:/switch/elma/
    elma.nro              the file elma-switch.nro
    elma.res
    lgr/default.lgr
```

## Build

	console/switch/build.sh <folder with ELMA.RES and LGR>

Needs devkitPro with `switch-dev` and `switch-mbedtls`, and CMake. The result is `console/switch/sdcard`:
copy its contents to the root of the SD card and start *Elasto Mania* from the
homebrew menu. Only the levels of the original game are included. External
ones can be put in `switch/elma/lev`.

## Controls

| Game | Button |
|---|---|
| Gas | A or ZR |
| Brake | B or ZL |
| Rotate left / right | D-pad, left stick, L / R |
| Turn around | X or Y |
| Minimap / timer | Minus / right stick click |
| Hide the rider | left stick click |
| Leave the level | Plus |

Menus: D-pad or stick, A to choose, B to go back, L / R for pages, X for the
on-screen keyboard. Editor: the left stick or the touch screen moves the
pointer, A and B are the mouse buttons. The second controller is player 2. A
single Joy-Con is held sideways.

These are fixed: *Customize controls* in the options has no effect here.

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

The new program takes the place of the old `.nro` and starts right away.

## Testing

An earlier build was played on a real console. `elma_test.nro` plays a script and takes screenshots, see
`port/console_test.h`. Updating was not tried on a console yet.
