# DtS-MoT-Controller
Gamepad support for Death to Spies: Moment of Truth (PC).

[Version française](README-FRENCH.md) · [Changelog](CHANGELOG.md)

**Status: 0.0.1, proof of concept.** Movement, menus and several buttons work in game.
The button layout is temporary and will change.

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

## Temporary controls

These send the keys of the profile used for testing. If you changed your keys, some buttons will not match.

| Pad | Sends | Action |
|---|---|---|
| Left stick / click | W A S D / Caps Lock | Move / run or walk |
| Right stick / click | Mouse / B | Camera / binoculars |
| RT / LT | Left / right mouse button | Attack / aim |
| A | Space | Jump, climb; confirm in menus |
| B / X | C / R | Crouch / reload |
| Y (hold) | E | Action menu, pick with D-pad up / down, release to confirm |
| LB / RB | F / V | Stances (to be confirmed) |
| D-pad up / down | Mouse wheel | Stance, zoom, action menu |
| D-pad left / right | Tab / I | Mini-map / inventory |
| Start / Back | Esc / M | Menu / map |

Key names are for a QWERTY keyboard; the physical keys are the same on AZERTY.

## Settings

`dtspad.ini`: camera speed and curve, stick dead zone, vertical inversion.
`dtspad.log` is rewritten at each start. It holds technical information only, not what you type.

## Building

`Source/build.sh` (Linux, MinGW-w64) downloads SDL3 and builds the DLL.

## License

[GPLv3](LICENSE). SDL3, built into the DLL, is under the zlib license.
