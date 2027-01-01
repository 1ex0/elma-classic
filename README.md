# Game release
This is NOT a playable release of Elasto Mania. If you're looking to play any of the Elasto Mania games, visit https://elastomania.com.

# Elasto Mania (2000) Source Code
This repository was uploaded in good faith for the purpose of exploring the original source code of this classic game. Non-source-code game assets (sounds, graphics, tools, etc.) are not part of this open source release.

See [LICENSE.md](LICENSE.md) for license information.

If you'd like to use this source code in ways other than permitted by the license and this document, contact us at info@elastomania.com.

If you'd like to support continued development of the Elasto Mania franchise, you can do so by buying our games on any store front linked on our website.

*The Elasto Mania Team*

https://elastomania.com


---

# Elma console ports

Version 1.00, by [1ex0](https://github.com/1ex0).

Unofficial ports of the original game to Nintendo Switch, PlayStation Vita,
Nintendo 3DS and Game Boy Advance. They run the original C++ code with its
original double precision physics; there are no rewritten or simplified
physics engines here. All of them need the files of your own copy of the full
version of the game. Each platform's README covers requirements, building and
use.

## Download

[Releases](https://github.com/1ex0/elma-classic/releases) have the programs for
Switch, Vita and 3DS, without the data of the game. These three can also update
themselves: they look for a new version after the start and ask in the main menu,
or use *Options* / *Updates*. The GBA version has to be built, as its ROM
contains the data of the game.

## Nintendo Switch

The complete game, with the level editor, at the native 1280x720. Plain libnx,
without SDL. Runs on a real console.

<p>
  <img src="console/switch/docs/title.gif" width="400" alt="Title screen and main menu of the Switch port">
  <img src="console/switch/docs/gameplay.gif" width="400" alt="Riding Warm Up in the Switch port">
</p>

[Requirements, build and controls →](console/switch/README.md)

## PlayStation Vita

The complete game, with the level editor, at the native 960x544. Runs on a
real console, and updates itself there.

<p>
  <img src="console/vita/docs/title.gif" width="400" alt="Title screen and main menu of the Vita port">
  <img src="console/vita/docs/gameplay.gif" width="400" alt="Riding Warm Up in the Vita port">
</p>

[Requirements, build and controls →](console/vita/README.md)

## Nintendo 3DS

The complete game at the native 400x240. The touch screen has a map of the
whole level, the best times and buttons, and the level editor is used on it
with the stylus. Runs on a real console, and updates itself there.

<p>
  <img src="console/3ds/docs/title.gif" width="400" alt="Title screen and main menu on both screens of the 3DS port">
  <img src="console/3ds/docs/gameplay.gif" width="400" alt="Riding Warm Up, with the map of the level on the touch screen">
</p>

[Requirements, build and controls →](console/3ds/README.md)

## Game Boy Advance

A port, not a demake: the original physics code, equal to the PC version in
every bit, and all 54 levels, pictures and sounds prerendered from your own
copy of the game while the ROM is built. There is also a
[batteryless version](console/gba/README.md#the-batteryless-version) for cartridges
without a battery. Tested in mGBA only.

<p>
  <img src="console/gba/docs/title.gif" width="360" alt="Title screen and main menu of the GBA port">
  <img src="console/gba/docs/gameplay.gif" width="360" alt="Riding Warm Up in the GBA port at 240x160">
</p>

[Requirements, build and controls →](console/gba/README.md)

The gameplay pictures show the same ride on all four: a list of pressed keys
([`warmup.txt`](port/capture/warmup.txt)) that finishes Warm Up in 16.00
seconds with the original physics.

## Source layout

| Directory | Content |
|-----------|---------|
| [`src`](src) | The game and its physics, shared by all ports |
| [`desktop/F_WIN`](desktop/F_WIN) | Original Windows DirectX layer. The ports use its key table and sound mixer |
| [`port`](port/README.md) | What the ports share: compatibility with Visual C++ and Windows, buttons, pointer, sound, tests |
| [`tests/update`](tests/update) | Tests of the updates with an own server |
| [`third_party`](third_party) | Root certificates, licenses of libraries |
| [`port/capture`](port/capture) | Makes the pictures above |
| [`console/switch`](console/switch/README.md) | Nintendo Switch |
| [`console/vita`](console/vita/README.md) | PlayStation Vita |
| [`console/3ds`](console/3ds/README.md) | Nintendo 3DS |
| [`console/gba`](console/gba/README.md) | Game Boy Advance, with the tools that convert the game |

Every port has a `build.sh` that takes the folder of the game:

```sh
console/gba/build.sh "/path/to/Elasto Mania"
```

What was changed in the original files is listed in
[port/README.md](port/README.md#changes-in-the-original-files).

## License

The ports are under the same [license](LICENSE.md) as the source code: CC
BY-NC-SA 4.0 with the additional limits in its preamble. No commercial use. The
game data is not part of this repository, and packages or ROMs with game data
must not be published. Elasto Mania is a trademark of its owners, who did not
make and do not support these ports.

Libraries in the programs have their own licenses, see
[THIRD_PARTY.txt](third_party/THIRD_PARTY.txt).
