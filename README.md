# DtS-MoT-Controller
Gamepad support for Death to Spies: Moment of Truth (PC).

[Version française](README-FRENCH.md) · [Changelog](CHANGELOG.md)

**Status: 0.0.14, early version.** Menus and missions can be played with the controller, without mouse or keyboard, with
a wheel for weapons and items, a settings menu and an on-screen keyboard.

![Weapon and item wheel](docs/screenshots/wheel-inventory.jpg)

**Tested on:** the Steam and GOG versions, without mods, with an Xbox One controller. Other controllers known to
SDL3 (PlayStation, Switch Pro...) should work, with Xbox button names on screen. It also
works with MoTmod 1.11 and Liz Shaw's Addon v15.0 (only a quick test so far).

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

**Sniper scope**

| Pad | Action |
|---|---|
| LT | Press to look through the scope, press again to leave |
| D-pad up / down | Zoom x3 / x4.5 / x9, if turned on in Gameplay assists |
| RB, held | Hold your breath: the scope is steady for 3 seconds, while the gauge empties |
| RT | Fire |

**Driving**

| Pad | Action |
|---|---|
| RT | Accelerate (the first press starts the engine) |
| LT | Brake, then reverse once stopped |
| Left stick | Steer |
| Y | Stop the engine, then get out |
| RB | Horn |
| R-stick click | Map size |

**In menus**

| Pad | Action |
|---|---|
| D-pad or left stick | Move from one button, line or setting to the next; left / right changes a slider |
| Right stick | Mouse cursor |
| A | Confirm. In lists: goes to START (missions), loads or saves (saved games) |
| RT / X | Click / double click (moves an item in the inventory) |
| B | Back, close the inventory |
| Start | Before a mission: next screen (mission, difficulty, briefing, equipment). During a mission: closes the menu |
| Y | On a name to type: on-screen keyboard. Also closes the inventory |
| LB / RB | Mouse wheel, for lists |

Saved games are named after the mission: A is enough. On-screen keyboard: A type, X backspace, Y lower case, Start confirm,
B close.

Shortcuts while holding LB, without the wheel: A (held) first aid kit, B binoculars, X grenades, Y mines / dynamite,
D-pad up throw, down drop weapon, left plant dynamite, right inventory.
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

**Gameplay assists**, below, holds the changes to the game itself. Both are off by default:

- *Sniper zoom levels*: x3, x4.5 and x9 instead of x9 only. The scope opens at x3.
- *Hold LT to use the scope*: hold LT to stay in the scope, release it to leave.

**Cheats**, on the last line, for testing or for fun. Everything is off each time the game starts:

![Cheats page](docs/screenshots/cheats-page.jpg)

- Yes / No: god mode, invisible, silent, AI disabled, perfect disguise, infinite ammo, infinite breath, steady scope,
  no weight limit, all vehicles usable, no minefield (Lightning), HUD hidden.
- Actions, done once back in the game: refill health, receive an item (LB / RB to choose), go to the next vehicle, remember a
  place and return to it, unlock all missions, complete the mission. The last two ask for a second press; unlocked missions
  may stay unlocked in your profile.

`dtspad.log` is rewritten at each start. It holds technical information only, not what you type.

## Building

`Source/build.sh` (Linux, MinGW-w64) downloads SDL3 and builds the DLL.

## License

[GPLv3](LICENSE). SDL3, built into the DLL, is under the zlib license.
