# MoT2AG Changelog

Side project: bringing **Death to Spies: Moment of Truth** content into **Alekhine's Gun**, with the official
level editor. This has nothing to do with the controller mod; the file is parked here for now.
Newest first. Still an experiment: nothing to download yet.

All code and analysis are done by Claude (Anthropic's AI assistant). Hiei- had the idea and does all the testing
in the editor and in the game. Advice on the editor and on missions: Liz Shaw.

![The machine room of Project Y in Alekhine's Gun](docs/mot2ag/machine-room.jpg)

## 2026-12-30: lights too bright (fix being tested)

- The normal map fix works: walls are now lit evenly on both sides of each light, and the grain of the plaster shows up.
- White walls next to a light are still burnt out; the EXIT sign disappears in the glow.
- Cause, found by comparing the shaders of the two games: MoT caps the light a wall can receive, Alekhine's Gun does not.
  On top of that, 96 of the 101 lights had MoT's "Brightness2x" option on. It is now off, which halves those lights.
- The general ambient color is the same in both maps (0.6). MoT also has one per VisArea; those are not ported yet.

![EXIT door: MoT, wrong normal maps, normal maps fixed](docs/mot2ag/exit-lights.jpg)

![The office upstairs](docs/mot2ag/office-projecty.jpg)

![The upper corridor, normal maps fixed](docs/mot2ag/lights-corridor-fixed.jpg)

## 2026-12-30: half-lit walls, and MoT2AG 2.1

- The 101 lights work in the game, but near each light one half of the wall was burnt white and the other half grey.
- Cause: the two games store normal maps differently. MoT keeps X in the red channel of a plain BMP. Alekhine's Gun
  reads X from the alpha channel of a DXT5 texture, which a plain BMP does not have, so every surface leaned to one side.
- Checked on a suitcase texture that exists in both games: X in alpha, Y in green, same direction.
- **MoT2AG 2.1** converts normal maps along with the models. The 92 already copied for Project Y have been converted too.

![EXIT door: MoT, then Alekhine's Gun with the wrong normal maps](docs/mot2ag/lights-normal-maps-wrong.jpg)

![The upper corridor with its original lights, before the fix](docs/mot2ag/lights-corridor.jpg)

## 2026-12-30: Project Y, the 101 original lights

![Project Y with its original lights in the level editor](docs/mot2ag/projecty-lights-editor.jpg)

- Position, color, range and brightness of all 101 lights are read from the MoT map.
- Creating them with an editor script crashed the editor. One cause was found: `create("light")` builds an
  incomplete light. Fixing that in a copy of the editor was not enough.
- What works: writing the lights straight into the level file (`.slp`). The format was checked on 570 lights from
  the official level sources, which are read and written back identically.
- The level opens in the editor with every light in its place, and exports.
- Known limit: three large rooms are touched by more than 10 lights, the editor's maximum per object. VisAreas should help.

## 2026-12-30: Project Y, sunlight and doors

- White walls and ceilings: the sun was shining indoors, because the level has no VisAreas yet. Sunlight is now
  turned off on all 1260 objects. The result is flat and grey, as expected without lights.
- 18 decorative doors, such as EXIT, had been opened by mistake. They are closed again, as in MoT.
- The 34 real doors stay open for now. They are moved aside by 20 cm, because the player got stuck on them.

![The starting stairs: MoT, first try, sun off](docs/mot2ag/stairs-comparison.jpg)

![The EXIT door: MoT, first try, sun off](docs/mot2ag/exit-comparison.jpg)

![The upper corridor with the sun off](docs/mot2ag/projecty-corridor.jpg)

## 2026-12-30: Project Y, a whole mission map

- Project Y was picked as the first mission: all indoors, no terrain, no vehicles.
- 214 models converted, 1260 objects placed by a generated script at their original position and rotation.
- **The map can be walked through in Alekhine's Gun**, with solid floors and walls.

![The whole map in the editor](docs/mot2ag/projecty-editor.jpg)

![First visit in the game](docs/mot2ag/projecty-first-visit.jpg)

## 2026-12-30: MoT2AG, the converter

- **1.0 / 1.1**: command-line converter. Confusing when started with a double click: it closed at once.
- **2.0**: a real Windows program. Pick a source and a destination, click, read the log.
- **2.0.1**: interface in English, log display fixed.
- Converts models (`.smf` version 201 or 202 to 203), copies the textures they use, and can add a simple collision box to
  furniture that has none. Files already in the destination are kept by default.
- Conversion checked on all 3874 models of MoT and all 2403 of the first Death to Spies: no errors.

![MoT2AG 2.0 after converting 290 pieces of furniture](docs/mot2ag/mot2ag-window.jpg)

## 2026-12-30: first test, an office and a billiard table

- The editor opens MoT models as they are, but **the game refuses them**: it only accepts version 203.
- The two versions are almost identical: 203 adds an alignment field to two blocks of data.
- First room rebuilt and visited in the game: an office from a MoT cutscene, plus a billiard table.

![The office in the editor](docs/mot2ag/office-editor.jpg)

![The billiard table in Alekhine's Gun](docs/mot2ag/office-in-game.jpg)

## Still to do

- VisAreas (48) and portals (62), and the ambient colors.
- Real doors that open and close.
- Guards, waypoints, anchors, sounds, objectives and mission scripts.
- Drivable vehicles do not exist in Alekhine's Gun, so missions that need them would have to be reworked.
