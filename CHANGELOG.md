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

## 4. Layout based on Alekhine's Gun (v0.0.2)

- Source of the layout: the "Xbox controller" screen of Alekhine's Gun (v1.02). Kept as is: LT / RT, crouch on
  the left stick click, whistle on the right one, Back for the map, weapons on the D-pad, reload by holding X.
- Changed: Y opens the Action Menu, which this game requires to be held; RB (Instinct there) shows the
  mini-map; LB will open a weapon wheel, and for now works as a modifier.
- **Keys read from the profile**: the order of the 38 keys in `settings.scg` was checked against photos of the
  in-game "Keyboard Configuration" screen. The mod follows the player's keys, even if changed during the game.
- The French version calls both Crouch and Crawl "Ramper"; the English one settled which key is which.
- The proof of concept had the two map keys mixed up: Map is Tab, Mini/Full Map is the other one.
- Short and long presses. A button keeps the action chosen when it was pressed, so that releasing LB or LT first
  leaves no key stuck.
- Camera speed 900, "a bit fast", lowered to 650.
- Checked with a simulated controller running through the combinations, then in a mission: movement, stances,
  leaning, whistle, briefing, weapons, aiming and firing, Action Menu, inventory all work.
- Findings for the next version:
  - A no longer confirms in menus (RT clicks); it should click, and B go back.
  - Holding A makes the character walk: running is the default and Shift slows down. The stick deflection will
    choose between the two instead.
  - The camera is still a little fast at 650.
  - The inventory shortcut (LB + D-pad right) works but is not convenient.
- Steam's F12 screenshots do not work in this game. Same without the DLL, so the mod is not the cause.

## 5. Menus (v0.0.3)

- Goal: other buttons in menus than in game, so the DLL has to know when a menu is open. The game's code cannot be
  read on disk, but its cursor is a separate image (`ui\cursor.dds`). The DLL recognizes that image when the game
  loads it, then watches when it is drawn: cursor on screen = menu open.
- **First try**: image recognized, but no menu ever detected: "menus don't work, before or during the mission".
- **Second try** (wrong guess): assumed the cursor was handed to the graphics card as a hardware cursor. Still
  nothing, but this version logged what the game does every second: 108 images seen in the first second, then none.
- **Real cause**: DirectX puts its own functions back shortly after startup, which removed the watch. The DLL now
  checks at every frame and hooks itself again. Menus detected. The failure was reproduced in the test program.
- Both sticks first moved the cursor. Hiei- noticed that the keyboard's up / down arrows work in the menus, so the
  D-pad and left stick now send the arrow keys, A sends Enter (a click if the cursor was used last), B Escape.
- Walk / run now depends on the left stick; A jumps at once; short LB opens the inventory; camera speed 500.
- Throwing did nothing useful in 0.0.2: the game opens a list to scroll with the mouse wheel. The D-pad now
  scrolls it after LB + up or grenades, until RT or LT.
- A click that closes a menu does not fire a shot when the game resumes.
- In game: menus with the D-pad, A and B, movement, Start and back, inventory and binoculars all work.

## 6. Weapon wheel (v0.0.4)

- Hold LB to open the wheel, pick with the right stick, release LB to select. Ten items; the camera stays still
  while choosing, the character can still walk. The LB shortcuts still work and close the wheel.
- The DLL draws it over the game just before each frame is shown, then puts back all the DirectX settings it changed.
  In game: "SMG" picked, the Sten comes out, and the picture is unchanged once the wheel is closed.

  ![Wheel with the SMG selected](docs/screenshots/wheel.jpg)

- Throwing works from the wheel: pick "Throw object", choose with the D-pad, throw with RT.
- **Screenshots**: Steam's F12 does nothing in this game, a known problem reported by other players. Since the DLL
  already draws in the game, it now saves the screenshots itself (F12, `Screenshots` folder).
- **Pink sky and flat shadows**: seen on the first screenshots, and first suspected to come from the wheel. It is the
  game's Depth of Field option; Hiei- found the fix on the forums: turn it off.

  | Depth of Field on | Depth of Field off |
  |---|---|
  | ![On](docs/screenshots/depth-of-field-on.jpg) | ![Off](docs/screenshots/depth-of-field-off.jpg) |

## 7. Controller menu (v0.0.5)

- Modeled on the Controller screen of DXController-Revision: dead zones, right stick curve with its graph, sensitivity,
  Y axis. Specific to this game: walk / run threshold (there is no speed in between), menu cursor speed, long press.
  Two dots show the live position of the sticks.

  ![Controller menu](docs/screenshots/controller-menu.jpg)

- Opened by clicking the right stick in any menu, with a reminder at the bottom right. The game receives nothing from
  the controller while it is open. A real entry in the game's own Controls menu would be easier to find; to be studied.
- In game: sensitivity changes apply at once ("1000 makes the camera go crazy").
- Fixed: F12 closed the menu. Saving the picture froze the game for 0.7 s, during which the cursor was no longer drawn,
  so the menu looked closed.

## 8. A real CONTROLLER entry and menus without the mouse (v0.0.6 and v0.0.7)

- **GOG version**: the Steam `Truth.exe` is encrypted on disk, the GOG one is not. Same build (24 January 2009) and same
  addresses, so the game's code can now be read. The DLL checks the code in memory before using any address, and
  leaves everything alone if it differs. No file on disk is changed.
- **CONTROLLER** is now a line of the game's own Controls menu, in the main menu and in the pause menu. Clicking the right
  stick no longer opens it.

  ![CONTROLLER in the Controls menu](docs/screenshots/controls-menu.jpg)

- **First try**: the line was there, but the Controller menu closed as soon as it opened. Drawing it froze the game long
  enough for the menu to look closed. Menus are now detected by counting frames instead of time, and drawing is faster.
- **Menus without the mouse**: missions, saved games, options, briefing, equipment and inventory only react to the mouse.
  The DLL now reads the buttons, lists and sliders of the open window and puts the cursor on the next one. Lists scroll
  by themselves, and each window remembers the last choice.

  ![Choosing a mission with the D-pad](docs/screenshots/mission-select.jpg)

- In game: menus, options and inventory all work with the D-pad.
- Fixed: "sometimes it moves a bit fast". Windows' clock only advances every 16 ms, so one press could be sent twice.
  One press is now always one step, and holding the D-pad scrolls more slowly.
- Default camera speed: 350 / 350 instead of 500 / 500.

## 9. Save and profile names without the keyboard (v0.0.8)

- Naming a saved game or a profile was the last place that needed a real keyboard.
- **Saved games**: a name is filled in, so A is enough. The first version used the date and time, but the game already shows
  them in its list. It is now the title of the mission, with a number if that name is taken: "Lightning", "Lightning 2".
- Hiei- asked for the date and time under the name, so that the player does not think all his saves will look the same.
  They are only displayed, not part of the name.

  ![Save name filled in](docs/screenshots/save-name.jpg)

- **Profiles**: an on-screen keyboard opens by itself, with the same rows and buttons as in DXController-Revision. For saved
  games, Y opens it to change the name.

  ![On-screen keyboard](docs/screenshots/on-screen-keyboard.jpg)

- In game: profile created, games saved and listed under the right mission names.

## 10. The game's colors and what you carry (v0.0.9)

- **"Y: change the name"** was already on screen in v0.0.8, but in a strip at the very bottom: Hiei- did not see it. It is
  now inside the window, under OK and CANCEL.

  ![Y hint under OK and CANCEL](docs/screenshots/save-name-hint.jpg)

- **Wheel**: it now reads the inventory in memory, without changing anything. Real weapon names, rounds in the magazine
  and in reserve ("32 / 64"), quantities of items. What the player does not carry is grayed out.

  Before, then after:

  ![Wheel before](docs/screenshots/wheel.jpg)

  ![Wheel with the inventory](docs/screenshots/wheel-inventory.jpg)

- **Select Mission**: Start goes straight on with the mission under the cursor. A selects it and moves to START in one press.
- **Credits**: B closes them too. The game only accepts the Space key there; the mod was sending Escape.
- **Colors**: the Controller menu, the keyboard and the wheel now look like the game's own windows: paper, black typewriter
  text, leather border.
- **Filter**: Hiei- noticed that the grain and scratches of the game's menus did not cover ours, which are drawn after them.
  The mod now applies the game's own filter images to its menus, in the same way.

  Before, then after:

  ![Controller menu before](docs/screenshots/controller-menu.jpg)

  ![Controller menu after](docs/screenshots/controller-menu-paper.jpg)

  ![On-screen keyboard after](docs/screenshots/on-screen-keyboard-paper.jpg)

- **F12** made no sound, so there was no way to know if it had worked: it used Windows' default sound. It now has its own
  shutter click, and "Screenshot saved" is shown for a moment. First try: the message was missing about half the time,
  because of a mistake in its timer. Fixed.
- **Map buttons**, now clear: Back shows the map, small, at the bottom right. RB switches it to large, in the center, and back.

  ![Small and large map](docs/screenshots/map-sizes.jpg)

- **Sniper rifles** checked in game: LT looks through the scope. There is a single zoom level, set by the game.

  ![SVT-40 scope](docs/screenshots/sniper-scope.jpg)

## 11. Driving and scope zoom (v0.0.10)

- Driving is now fully checked in game: accelerate, brake, reverse, horn on RB.
- "Break", in the game's key list, is the car brake, misspelled.
- Hiei- suggested RT to accelerate and LT to brake. The game does not listen to the fire button in a car, so nothing is
  lost. LT brakes, then reverses once stopped. It used to send the right click, which makes the player get out.
- The left stick only steers. B also braked at first, but Hiei- found it of little use unless it was a handbrake. It is not:
  the game has a single brake, the one LT already uses. B no longer brakes.
- Hiei-'s next idea: B, held, to look behind, and the horn on RB. The game stops the camera at 90 degrees on each side; the mod
  turns it right around while B is held, then gives back the previous view. It is a third line in Gameplay assists, off by
  default. In a car, map size moves from RB to the right stick click; Back still shows the map. In game: it works.

  ![Normal view, then rear view](docs/screenshots/rear-view.jpg)

- **LT braked but never reversed.** The mod waited for the car to be under 2 km/h, but what it read was not the speed: it was
  the direction the car faces, which always gave 3.6 km/h. It now uses the game's
  own speedometer function, which also tells forward from backward. In game: it brakes, then reverses. With the engine off, LT also starts it and reverses at once.
- Hiei- then noticed that the game slowly swings its camera round by itself when reversing. The rear view on B is therefore
  less needed than we thought: it is instant, and also works while driving forward.
  Hiei- kept it at first. But B only turned the camera half a turn: once the game had swung it, holding B while reversing showed the front.

  ![Holding B while reversing: the wrong side](docs/screenshots/rear-view-wrong.jpg)

- B now always shows the back of the car, whatever the game does with its camera. In game: the same view as
  without B, since the game already does it. Option removed, B does nothing in a vehicle.
- **Scope zoom**: the game has a single level, x9, and Hiei- found it hard to aim with. As in DXController-Revision, there are
  now three: x3, x4.5 and x9, never more than the original. The scope opens at x3, D-pad up / down changes it. Aiming speed follows the zoom. This is the first change to how the game itself behaves; it is only made in memory.

  ![The three zoom levels](docs/screenshots/scope-zooms.jpg)

- In game: the three levels work. First version: the D-pad only zoomed while LT was held, but the game lets go of LT once in
  the scope. Fixed.
- **Holding LT**: in the game, one press enters the scope, another leaves it, and holding the same button once inside holds the
  breath for 3 seconds. Hiei- found it odd on a controller. LT can now be held to stay in the scope, and RB holds the breath.
- **Gameplay assists**: a new page in the Controller menu, also his idea, to turn the zoom levels and the held LT on or off.
  Both work in game. They are off by default, so that the game stays as it was unless the player asks for them.

  ![Gameplay assists page](docs/screenshots/gameplay-assists.jpg)

## 12. Cheats page (v0.0.10)

- Hiei- asked whether the game had cheats, first of all to reach a car and test driving. It does: its hidden console has a
  "cheat" command (invisible, silent, no AI, disguises, mission complete), an invincibility setting and a command that opens
  every mission.
- They are now in a **Cheats** page of the Controller menu, with others that the game does not have: infinite ammo and breath,
  steady scope, no weight limit, items on demand, vehicles unlocked, HUD hidden, a remembered place to return to, and
  **Go to the next vehicle**.

  ![Cheats page](docs/screenshots/cheats-page.jpg)

- First try of "Go to the next vehicle": Hiei- appeared inside the car, and it blew up. The game counts about 10 units per
  meter, not 1, so he landed 26 cm from its center. He now lands where the game itself puts a driver who gets out.
- Second try, in Lightning: Hiei- lands next to the vehicle, gets in and drives. Then it blows up. The likely culprit is the
  mission itself: the airfield is surrounded by a minefield, which sets off an explosion under the player five times a second.
  God mode protects him, not the vehicle. New cheat: **No minefield**. The log now also notes where he gets out, to be sure.
- Third try, without the new cheat: it blew up again in the same area. Hiei-'s screenshot shows why, on the right of the path:
  "Achtung Minen!".

  ![Minefield sign](docs/screenshots/minefield-sign.jpg)

- Fourth try, with "No minefield": 46 seconds of driving, forward and backward, and no explosion.
  Then the decisive test, at the same spot: without the cheat the vehicle blows up, with it nothing happens.

- Everything goes back to No when the game restarts, and nothing is written in `dtspad.ini`.
- Left out: showing everyone on the map. In the game's code, the map already draws everyone on the current floor, except
  those the mission hides on purpose.

## 13. First aid kit from the wheel (v0.0.11)

- Hiei- could not use a first aid kit, from the wheel or otherwise. Two causes:
  - with god mode on, health stays full, and the game then ignores the kit without a word;
  - the game wants the key held until the healing gauge is full, but the wheel only sent a short press, so healing was cancelled
    at once.
- After choosing First Aid Kit in the wheel, the mod now holds the key until health is full. Any button cancels. If health is
  already full, a message says so. LB + A still works, but must be held to the end. In game: it works, a full treatment takes
  14 seconds.
- **Refill health** cheat: health went back up, but the bar on screen did not follow. The game redraws it with a separate call,
  now made. In game: it works.
- Action menu (hold Y) on a body, checked in game: pick up the body, open its inventory, arm a trap on it and disarm it.
- The main menu now shows the name and version of the mod at the bottom right, asked by Hiei- to know at a glance which one is
  installed.

  ![Version at the bottom right of the main menu](docs/screenshots/version-main-menu.jpg)

## 14. GOG version and a small fix (v0.0.12)

- **GOG version**: first test, with the same DLL as on Steam. The log shows that all the game code it needs is recognized, and
  Hiei- found everything working: menus, a mission, driving, cheats and F12. One DLL is enough for both versions.

  ![First screenshot on the GOG version](docs/screenshots/gog-version.jpg)

- After the wheel starts a treatment, the mod lets go of the key by itself after a while, in case something goes wrong. That limit
  was 15 seconds, one more than a full treatment: too close. It is now 30.

## 15. Disguise, vehicles and inventory (v0.0.13)

- Hiei- tried "Always in uniform", then "Perfect disguise", in his starting clothes: a guard caught him both times. In the game's
  code, the first makes guards take you for one of them, but they can still unmask you. The second stops the unmasking, but
  does nothing if you are not in uniform.
- "Perfect disguise" now does both, and the menu explains the difference. In game, in civilian clothes: a guard talks to Hiei- but
  leaves him alone.
- "Always in uniform" is no longer of any use: removed.
- "All vehicles usable", tried in a mission that locks its two vehicles: "Go to the next vehicle" says "(locked)", and with the cheat Hiei-
  gets in. In a garage, the landing spot can be tight, but it still works.

  ![Between a car and a truck](docs/screenshots/tight-garage.jpg)

- After loading a saved game, the vehicle count could read "3 of 2". Fixed.
- The cheat unlocked the vehicles without a word. It now says how many it opened, or that none was locked.
- "No weight limit": Hiei- carries what he wants, the game shows a limit of 999 kg.
- **Inventory**: Hiei- did not know how to take an item from a body, and nothing in the game says so. A reminder now shows at the
  bottom of the screen: X moves the item, RT held drags it, B closes.
  In game: it hides nothing. It first said Y, the game's inventory key; Hiei- pointed out that B closes everything else, so B now
  closes the inventory too. Checked in game.

  ![Reminder under the inventory, first version](docs/screenshots/inventory-reminder.jpg)

## 16. Start before a mission (v0.0.14)

- In Select Mission, Start goes on to the briefing, where the difficulty is chosen. There, a second press of Start went back: Hiei-
  noticed that the same button moved forward, then backward. In the main menu and all the screens before a mission, Start no longer
  goes back: only B does. During a mission, Start still opens and closes the menu.
- **Select Difficulty**: the page opened with the pointer on nothing, and one had to press Down first. The game keeps the mission
  window and just swaps its contents, so the mod did not see a new page. The pointer now goes to **Normal**, as asked by Hiei-.
  Checked in game: Normal is highlighted and A confirms.

  ![Select Difficulty: the pointer on nothing](docs/screenshots/difficulty-pointer.jpg)

- Start doing nothing felt wrong too: Hiei- expected it to go to the **next screen**. v0.0.14c does that everywhere before a mission:
  it confirms the difficulty, then presses CONTINUE in the briefing and in the equipment screen. One can go from the mission list
  to the mission with Start alone. Checked in game, all the way to the mission.
- Equipment: nothing to add for those who press Start all the way. The game already fills in the recommended equipment when the
  screen opens, in every mission that has one. If you change it yourself, Start keeps your choice.

## 17. Running, walking, and the garrotte (v0.0.15, being tested)

- In the training mission, Hiei- could no longer run. The game switches between walking and running with **Caps Lock**, and he had
  pressed it by accident. On the controller, no button could undo it.
- The mod walked by holding Shift, but in this game Shift **reverses** the current speed. After Caps Lock, everything was therefore
  the wrong way round: stick fully tilted to walk, slightly tilted to run.
- Reading the code showed something worse: while **sneaking**, a slightly tilted stick made the character run crouched, right when
  creeping up on a guard.
- The mod no longer uses Shift: it calls the game's own function that sets the speed. Fully tilted = run, slightly tilted = walk,
  whatever Caps Lock says, and sneaking always stays slow. The keyboard works as before.
- **Garrotte and chloroform** share one key. When carrying both, the game wants that key held and the item picked with the mouse
  wheel, which was impossible on the controller. Holding D-pad left and pushing the right stick up or down now does it.
- After comparing with the help screens of Alekhine's Gun, Hiei- keeps the current buttons, and the idea of an aim assist is
  dropped: Alekhine has no auto-aim either.

## 18. Taking down a guard from further away (v0.0.16, being tested)

- Hiei-'s feedback on v0.0.15 in a mission: running works even with Caps Lock, and sneaking stays slow. First full takedown on the
  controller, on video: sneaking, chloroform with RT behind a guard, then his uniform with the Y menu.
- Comparing with a video of Alekhine's Gun, Hiei- noticed that one has to **almost touch the guard** in Moment of Truth. The code
  confirms it: the game only accepts the takedown within 1.1 m.
- New option in Gameplay assists, No by default: **Longer takedown reach**. It raises the distance to 1.8 m to stun, strangle,
  chloroform or stab a guard from behind, with RT as well as with the Action menu. Bodies and items keep their distance.
- Garrotte / chloroform list: D-pad up / down also scrolls it while D-pad left is held, on top of the right stick. In the video, D-pad
  down pulled out the SMG instead.

- First test on video... with the option forgotten on No. The video still shows something else: "Use the chloroform" appears when Hiei-
  moves and disappears when he stops, leaving only Stun. The game wants the character to look the same way as the guard, within 60°.
  When moving, he turns towards the guard; when standing still, he turns back to face where the camera looks, and the angle gets too wide.
- v0.0.17 therefore adds the angle to the same option: up to 90° instead of 60°. One still has to be behind the guard.

- Checked in game with the option on Yes: standing still, more than a step away from the guard, the chloroform stays available, and RT
  goes through without sliding.
- Hiei- had to reload several times: the **Invisible** cheat was on Yes, and a guard still walked straight up to him. The game's own
  "cheat invisible" switch does not cut the guards' sight. v0.0.18 also uses the function the game keeps for areas where the player must
  not be seen, which really does (being tested).
- Gameplay assists page: the tip about the scope was also shown for the new option. Spotted by Hiei-, fixed.

## Known gaps

- MoTmod 1.11 and Liz Shaw's Addon v15.0 (Steam and GOG versions): both work with the controller. Not played through yet.
- If MoTmod closes by itself after a few seconds: the text files in its GitHub download have Unix line endings (LF), which the game
  cannot read. Convert its `.txt`, `.lua` and `Scripts/startup.shad` files to Windows line endings (CRLF), and copy `intro_3.vid`
  from the first Death to Spies. This has nothing to do with the controller mod.
- Only tested with an Xbox One controller. Others (PlayStation, Switch Pro...) should work too, since SDL3 knows them, but the
  button names shown on screen are always the Xbox ones.
