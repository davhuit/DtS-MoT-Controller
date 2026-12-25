# DtS-MoT-Controller
Gamepad support for Death to Spies: Moment of Truth (PC).

[Version française](README-FRENCH.md) · [Changelog](CHANGELOG.md)

**Status: 0.0.2, early version.** The missions can be played with the controller. Menus work with a cursor on the
right stick; real menu navigation, a weapon wheel and a settings menu are planned.

**Tested on:** the Steam version, without mods, with an Xbox One controller.
MoTmod, its Addon and the GOG version have not been tested yet.

## Credits

- The code was written by Claude (Anthropic's AI assistant). Hiei- had the idea, makes the
  decisions and does the in-game testing.
- [SDL3](https://github.com/libsdl-org/SDL) reads the controller (built into the DLL).

## How it works

The game reads the keyboard and mouse through DirectInput 8. This mod is a `dinput8.dll` placed
next to `Truth.exe`: it passes everything on to the real DirectInput and adds the controller as
key presses and mouse movements. No game file is modified, and keyboard and mouse still work.

## Installation

1. Copy `dinput8.dll` and `dtspad.ini` from [Install](Install) next to `Truth.exe`.
2. In Steam, disable Steam Input for the game (Properties > Controller).
3. Plug in the controller and start the game.

To uninstall, delete `dinput8.dll`, `dtspad.ini` and `dtspad.log`.

## Controls

Based on Alekhine's Gun, the third game of the series. The mod reads your own key assignments from the
most recent profile, so it follows your changes.

| Pad | Short press | Long press |
|---|---|---|
| Left / right stick | Move / camera, cursor in menus | |
| RT / LT | Fire, click in menus / aim | |
| A | Jump, climb | Left Shift: walk |
| B | Sneak | Crawl |
| X | Hide weapon | Reload |
| Y (hold) | | Action menu: D-pad up / down, then release |
| L-stick / R-stick click | Crouch / whistle | |
| RB | Mini / full map | |
| Back | Map | Briefing |
| Start | Menu | |
| D-pad up / down | Handgun / SMG | |
| D-pad left / right | Garrotte, chloroform / knife | |
| LT + D-pad left / right | Lean | |
| LT + D-pad up / down | Mouse wheel | |

Hold LB (temporary, until the weapon wheel): A first aid kit, B binoculars, X grenades, Y mines / dynamite,
D-pad up throw, down drop weapon, left plant dynamite, right inventory, RB "Break".

## Settings

`dtspad.ini`: camera speed and curve, stick dead zone, vertical inversion, long press duration.
`dtspad.log` is rewritten at each start. It holds technical information only, not what you type.

## Building

`Source/build.sh` (Linux, MinGW-w64) downloads SDL3 and builds the DLL.

## License

[GPLv3](LICENSE). SDL3, built into the DLL, is under the zlib license.
