# Elasto Mania for PlayStation Vita

[All ports](../../README.md) · [Shared code](../../port/README.md)

A `.vpk` built with VitaSDK. All drawing is done by the original software
renderer at the native 960x544; GXM only shows the finished picture. No SDL or
other framework is used.

<p>
  <img src="docs/title.gif" width="400" alt="Title screen and main menu">
  <img src="docs/levels.gif" width="400" alt="Choosing a level">
  <img src="docs/gameplay.gif" width="400" alt="Warm Up: the apple, then the flower">
</p>

Filmed in Vita3K, from the native 960x544.

## Install

The [releases](https://github.com/1ex0/elma-classic/releases) have the program
without the data of the game. Install `elma-vita.vpk` with
VitaShell, and copy the files of your own copy of the full
version (`ELMA.RES`, and `DEFAULT.LGR` in the folder `LGR`) here:

```
ux0:data/elma/
    elma.res
    lgr/default.lgr
```

VitaShell warns that the package asks for extended permissions. They are needed
only to replace the program when it updates itself.

## Build

	console/vita/build.sh <folder with ELMA.RES and LGR>

Needs VitaSDK (`VITASDK`, `/usr/local/vitasdk` if not set) with its package
`mbedtls` (`vdpm mbedtls`), and CMake. Then, on
a console with HENkaku / Ensō:

1. install `console/vita/build/elma.vpk` with VitaShell
2. copy `console/vita/data/elma` to `ux0:data/`, so that there is `ux0:data/elma/elma.res`

The `.vpk` itself has no game data. Saves and replays are in `ux0:data/elma`
too; external levels can be put in `ux0:data/elma/lev`.

## Controls

| Game | Button |
|---|---|
| Gas | Cross |
| Brake | Circle |
| Rotate left / right | D-pad, left stick, L / R |
| Turn around | Square or Triangle |
| Minimap | Select |
| Timer / hide the rider | right stick up / down |
| Leave the level | Start |

Menus: D-pad or stick, L / R for pages, Triangle for the on-screen keyboard.
Cross and Circle follow the confirm button of the console's region. Editor:
the left stick or the front touch screen moves the pointer.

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

The new program, `elma-vita-eboot.bin` of the release, takes the place of
`ux0:app/ELMA00001/eboot.bin` and starts right away. The LiveArea still shows the
number of the installed package; the one in *Options* is right.

## Testing

`elma_test.vpk` plays a script and takes screenshots, see
`port/console_test.h`. It was checked in Vita3K and on a real console.
