# DtS-MoT-Controller
Gamepad support for Death to Spies: Moment of Truth (PC).

[Version française](README-FRENCH.md) · [Changelog](CHANGELOG.md)

**Status: 0.0.9, early version.** Menus and missions can be played with the controller, without mouse or keyboard, with
a wheel for weapons and items, a settings menu and an on-screen keyboard.

![Weapon and item wheel](docs/screenshots/wheel-inventory.jpg)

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

**In game**

| Pad | Short press | Long press |
|---|---|---|
| Left stick | Move: walk when slightly tilted, run when fully tilted | |
| Right stick | Camera | |
| RT / LT | Fire / aim | |
| A | Jump, climb | |
| B | Sneak | Crawl |
| X | Hide weapon | Reload |
| Y (hold) | | Action menu: D-pad up / down, then release |
| L-stick / R-stick click | Crouch / whistle | |
| LB | Inventory | Wheel: pick with the right stick, release LB to select |
| RB | Map size: small (bottom right) / large (centered) | |
| Back | Show / hide the map | Briefing |
| Start | Menu | |
| D-pad up / down | Handgun / SMG | |
| D-pad left / right | Garrotte, chloroform / knife | |
| LT + D-pad left / right | Lean | |
| LT + D-pad up / down | Mouse wheel | |

The wheel shows the name and ammo of your weapons (magazine / reserve) and how many items you have. What you do not carry is
grayed out.

**In menus**

| Pad | Action |
|---|---|
| D-pad or left stick | Move from one button, line or setting to the next; left / right changes a slider |
| Right stick | Mouse cursor |
| A | Confirm. In lists: goes to START (missions), loads or saves (saved games) |
| RT / X | Click / double click (moves an item in the inventory) |
| B | Back |
| Start | Back. In Select Mission: goes on with the mission under the cursor |
| Y | Inventory key, to close it. On a name to type: on-screen keyboard |
| LB / RB | Mouse wheel, for lists |

Saved games are named after the mission: A is enough. On-screen keyboard: A type, X backspace, Y lower case, Start confirm,
B close.

Shortcuts while holding LB, without the wheel: A first aid kit, B binoculars, X grenades, Y mines / dynamite,
D-pad up throw, down drop weapon, left plant dynamite, right inventory, RB brake in a car (the game calls it "Break").
After throw or grenades, D-pad up / down picks the item, RT throws, LT cancels.

## Tips

- **Odd colors, flat shadows, pink sky?** This is a bug of the game, not of the mod: turn off
  Options > Rendering Options > Depth of Field ([before and after](CHANGELOG.md#6-weapon-wheel-v004)).
- **Screenshots**: Steam's F12 does not work in this game, so the mod takes them itself. F12 saves a PNG in the
  `Screenshots` folder, next to `Truth.exe`, with a click and a short message.

## Settings

Options > Controls > CONTROLLER, from the main menu or the pause menu:

![CONTROLLER in the Controls menu](docs/screenshots/controls-menu.jpg)

![Controller menu](docs/screenshots/controller-menu-paper.jpg)

Dead zones, walk / run threshold, right stick curve, camera sensitivity (X and Y), Y axis inversion, menu cursor speed
and long press duration. The game's own mouse sensitivity also applies to the right stick. Changes apply at once and are saved in `dtspad.ini`.

`dtspad.log` is rewritten at each start. It holds technical information only, not what you type.

## Building

`Source/build.sh` (Linux, MinGW-w64) downloads SDL3 and builds the DLL.

## License

[GPLv3](LICENSE). SDL3, built into the DLL, is under the zlib license.
