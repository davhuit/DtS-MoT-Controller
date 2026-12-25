# Changelog

[Version française](CHANGELOG-FRENCH.md) · [README](README.md)

History of the controller support for Death to Spies: Moment of Truth, including the dead ends.
Newest last.

All code, analysis and fixes are done by Claude (Anthropic's AI assistant). Hiei- had the
original idea, makes the decisions and does all the in-game testing (Xbox One pad); "works",
"does nothing" etc. below are his reports.

## 0. Starting point

- The first two Death to Spies games have no controller support. The third one, Alekhine's Gun, has it.
- Target: Moment of Truth alone, without mods. MoTmod, which brings the missions of the first game
  into this one, comes later.
- Question: can it be done like [DXController-Revision](https://github.com/davhuit/DXController-Revision),
  with a DLL and without touching the executable?

## 1. Feasibility study

- `Truth.exe` is a 32-bit program: in-house engine, DirectX 9, ODE physics, Lua 5.0 scripts.
- The `.vfs` archives were decoded (file index compressed with zlib at the end of the file). `Scripts` and
  `UI` were unpacked outside the game folder to be read.
- The code of `Truth.exe` is encrypted on disk by the Steam wrapper. Only its texts, imports and data
  were read; the executable is neither unpacked nor modified.
- Input goes through DirectInput 8, for the keyboard and the mouse only. No trace of a controller.
- The 38 key assignments are stored in the profile (`settings.scg`).
- **Lua scripts ruled out**: no function was found to read a controller or drive the camera, and changing
  them would conflict with MoTmod.
- Idea: the game imports `DINPUT8.dll` directly, so Windows loads the one placed next to `Truth.exe` first.

## 2. Proof of concept `dinput8.dll` (v0.0.1)

Built from Linux with MinGW-w64, with SDL3 linked in: a single DLL to install.

- The DLL passes everything on to the real DirectInput and adds the controller to what the game reads:
  buttons as keys and clicks, D-pad as the mouse wheel, right stick as mouse movement.
- SDL's own DirectInput reading is turned off, so that it does not go through this DLL.
- Checked first with a small program that reads the keyboard and mouse like a game, and a simulated
  controller: keys, clicks, wheel and movement all arrive.
- First in-game test: **the character moves, Start and A work in the menus, and some buttons work**.
- The log shows how the game reads its devices: buffered events (`GetDeviceData`, 64 at most), with the
  mouse in exclusive mode.

**Feasibility confirmed**: controller support with the stock `Truth.exe`, one DLL and one ini file.

## 3. Repository and layout

- Repository `DtS-MoT-Controller` created (GPLv3, like DXController-Revision).
- The layout of the proof of concept is temporary. The next one will follow Alekhine's Gun, the closest
  reference, rather than Deus Ex.

## Known gaps

- Right stick camera: speed not confirmed in game yet.
- Some buttons do nothing yet; the exact key of each action has to be checked.
- Fixed keys: the DLL does not read the player's own key assignments yet.
- Menus, inventory and map have no real controller navigation; no weapon wheel yet.
- Not tested: MoTmod, its Addon, the GOG version, other controllers.
