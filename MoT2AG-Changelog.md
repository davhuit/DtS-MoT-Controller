# MoT2AG Changelog

Side project: bringing **Death to Spies: Moment of Truth** content into **Alekhine's Gun**, with the official
level editor. This has nothing to do with the controller mod; the file is parked here for now.
Newest first. Still an experiment: nothing to download yet.

All code and analysis are done by Claude (Anthropic's AI assistant). Hiei- had the idea and does all the testing
in the editor and in the game. Advice on the editor and on missions: Liz Shaw.

![EXIT door: Moment of Truth, then Alekhine's Gun](docs/mot2ag/exit-now.jpg)

## 2026-12-30: VisAreas and portals (being tested)

- Goal from here on: the complete level first. Walking around freely, opening and closing every door, with the right
  lights and tints. Guards and the mission itself come after.
- Halving the lights helped, but the first room is still wrong: MoT's walls are a warm cream, ours are grey with a white spot.
- Measured on the screenshots: far from the lamp, the tint of the MoT wall is exactly the ambient color of its VisArea
  (145, 138, 107). Without VisAreas, the whole level had the same neutral grey.
- MoT's 48 VisAreas and 62 portals are now written into the level file, with their ambient colors and their visibility lists.
  The writer was checked against the official levels: 131 areas and 159 portals come out byte for byte identical.
- First try: every area and portal shows up in the right place in the editor, but the export complained about "not planar" and
  degenerate faces. MoT's areas contain doubled and aligned points, which the editor refuses when it rebuilds them. They are now cleaned up;
  the cleaned version exports without any message.
- In game, the VisAreas work: with MoT's own ambient colour the walls are cream and green like the original, even far from the lamps,
  and the room behind the open door is drawn correctly.
- Still different: the lamps make a small white ball instead of a wide glow. Two reasons: light fades faster in Alekhine's Gun, and its
  HDR bloom adds a halo to everything brighter than white. First attempt: range x1.25, intensity x1.5. Much worse,
  the halo covers half the wall. Next attempt goes the other way: range x1.4, intensity x0.6, to stay just below the bloom threshold.
- That one works: no more white ball, the light spreads softly and the EXIT sign is readable again. The walls near the lamps stay less
  bright than in MoT, and the bulbs still look switched off (light flares are next).
- **Light flares:** the 120 flares of the mission are now converted (position, colour, transparency and size). The bulbs look switched on.
- **HDR:** the real obstacle was Alekhine's Gun's HDR bloom. Official levels change some display settings from their own script, so ours now
  turns HDR off the same way (`System:SetVar( "r_hdri", false )`). Light now stops at white like in MoT, and the lamps can be strong again.
  This is by far the closest result so far: same glow on the wall, readable EXIT sign, lit bulbs.
- The side walls were still a bit too white in that test (range x1.2, intensity x2.1). Measured on the screenshots, the best match is MoT's
  original range with intensity x1.8. Tested on the stairs and the EXIT door: the glow has the right size and the walls are no longer burnt. This setting is kept.
- Remaining difference there: the upper half of the stairs is neutral grey in MoT but still yellowish here.
- First full tour of the level on video: corridors, offices, laboratory, decontamination room, showers, checkered basement and boiler room
  each have their own tint, and the rooms seen through the doors are drawn correctly.
- Compared room by room with the same tour in MoT. The tints are right, but MoT is brighter away from the lamps (offices, small laboratory,
  decontamination and boiler rooms), its lampshades glow, and it has soft shadows on the walls (behind the shower heads, for example).
- Bug found on the video: some bulbs go dark for a moment when the camera moves, while the walls stay lit. It is the light flare: the game
  traces a ray from the flare to the camera and hides the flare when something is in the way, probably the bulb model itself.
  Each flare has a flag to skip that test. It is now set on all 120. Tested on a second full tour: the bulbs stay lit.
- **Doors:** the 34 real doors now open and close, each linked to its portal, with MoT's 90 degree angle and automatic closing and the door
  sounds of Alekhine's Gun. Tested on a full tour: they work, including looking through the keyhole and picking a lock, and rooms that were
  out of reach can be visited (toilets, changing room, tiled laboratories).
- **Lightmaps (started):** MoT's lightmaps can now be extracted. They hold the baked light and soft shadows of each room, in colour.
  Alekhine's Gun only reads grey shadows and multiplies them by the ambient colour of the area, so they need to be converted.
- Comparing with fresh MoT screenshots: its soft shadows (behind bookcases, under pipes, above the bulbs) come from 105 precomputed
  lightmaps stored in the map. Porting them is probably the real way to get the same look.
- Also added: a small launcher for testing, which starts the game straight in a given level.

![VisAreas (orange) and portals (green and purple) from MoT in the editor](docs/mot2ag/visareas-editor.jpg)

![Left: Moment of Truth. Right: Alekhine's Gun with the VisAreas](docs/mot2ag/visareas-ingame.jpg)

![Working doors, lock picking and new rooms](docs/mot2ag/doors.jpg)

![The bulbs now stay lit while the camera moves](docs/mot2ag/bulbs-fixed.jpg)

![Room by room: Moment of Truth on the left, Alekhine's Gun on the right](docs/mot2ag/room-by-room.jpg)

![The tour in Alekhine's Gun](docs/mot2ag/tour-video.jpg)

![Some of the lightmaps extracted from Moment of Truth](docs/mot2ag/mot-lightmaps.jpg)

![Left: Moment of Truth. Right: Alekhine's Gun, final lamp setting](docs/mot2ag/lamps-final.jpg)

![Left: Moment of Truth. Right: Alekhine's Gun with HDR off, strong lamps and light flares](docs/mot2ag/lamps-hdr-off.jpg)

![Left: Moment of Truth. Right: Alekhine's Gun with wide, soft lamps](docs/mot2ag/lamps-soft.jpg)

![Failed attempt: stronger lamps, huge halo](docs/mot2ag/lamps-too-strong.jpg)

![The target: lighting in Moment of Truth](docs/mot2ag/mot-lighting-reference.jpg)

![The starting stairs](docs/mot2ag/stairs-now.jpg)

![The machine room, before and after halving the lights](docs/mot2ag/machine-room-now.jpg)

![The upper corridor and the office](docs/mot2ag/corridor-office-now.jpg)

## 2026-12-30: lights too bright

- The normal map fix works: walls are now lit evenly on both sides of each light, and the grain of the plaster shows up.
- White walls next to a light are still burnt out; the EXIT sign disappears in the glow.
- Cause, found by comparing the shaders of the two games: MoT caps the light a wall can receive, Alekhine's Gun does not.
  On top of that, 96 of the 101 lights had MoT's "Brightness2x" option on. It is now off, which halves those lights.
- The general ambient color is the same in both maps (0.6). MoT also has one per VisArea; those are not ported yet.

![EXIT door: MoT, wrong normal maps, normal maps fixed](docs/mot2ag/exit-lights.jpg)

![The machine room of Project Y in Alekhine's Gun](docs/mot2ag/machine-room.jpg)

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

- Real doors that open and close.
- Lightmaps (105), sounds (129) and music.
- Guards, waypoints, anchors, objectives and mission scripts.
- Drivable vehicles do not exist in Alekhine's Gun, so missions that need them would have to be reworked.
