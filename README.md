# Julius 3D (Caesar III in 3D, with a trainer / mod menu)

This repository is a fork of [Julius v1.8.0](https://github.com/bvschaik/julius/wiki/Julius-release),
the open-source Caesar III engine, with a **[3D view of the city](#3d-view)** and a **built-in trainer /
mod menu** added. It builds for Android (APK), Windows and Linux. Like Julius, it still needs the
original Caesar III game files.

## Download

<p align="center">
  <a href="../../releases/download/v1.8.0.43-3d-stable/julius-3d-stable-v1.8.0.43-android.apk"><img src=".github/buttons/stable-android.svg" width="236" alt="Download the stable version for Android"></a>
  <a href="../../releases/download/v1.8.0.43-3d-stable/julius-3d-stable-v1.8.0.43-windows-64bit.zip"><img src=".github/buttons/stable-windows.svg" width="236" alt="Download the stable version for Windows"></a>
  <a href="../../releases/download/v1.8.0.43-3d-stable/julius-3d-stable-v1.8.0.43-linux-x64"><img src=".github/buttons/stable-linux.svg" width="236" alt="Download the stable version for Linux"></a>
</p>
<p align="center">
  <a href="../../releases/download/3d-beta-latest/julius-3d-beta-android.apk"><img src=".github/buttons/beta-android.svg" width="236" alt="Download the beta for Android"></a>
  <a href="../../releases/download/3d-beta-latest/julius-3d-beta-windows-64bit.zip"><img src=".github/buttons/beta-windows.svg" width="236" alt="Download the beta for Windows"></a>
  <a href="../../releases/download/3d-beta-latest/julius-3d-beta-linux-x64"><img src=".github/buttons/beta-linux.svg" width="236" alt="Download the beta for Linux"></a>
</p>

**Stable** changes only now and then. **Beta** is the newest work, always the latest build
([what is new](../../releases)). See [Getting the builds](#getting-the-builds) for how to install them.

## Opening the trainer

- **Android / touch:** tap **Options** in the top menu bar, then **Trainer / mod menu (F11)**.
- **Desktop:** press **F11** in the city view (press it again to close), or use the same Options menu entry.

The game is paused while the trainer is open.

## Features

| Actions (one-shot) | Toggles (stay on until switched off) |
| --- | --- |
| Add 1,000 / 10,000 / 100,000 Dn to the treasury | Infinite money (treasury kept at 50,000 Dn or more) |
| Add 5,000 Dn to your personal savings | Free construction |
| Max all ratings (culture, prosperity, peace, favor) | Lock all ratings at 100 |
| Please all gods | Happy citizens (sentiment 100, no crime) |
| Fill all granaries with food (wheat, vegetables, fruit, meat) | Perfect health (no plague) |
| Stock all warehouses (pottery, furniture, oil, wine, marble, weapons, timber, iron) | Happy gods (no wrath) |
| Unlock all buildings | No fires or collapses |
| Kill all enemies on the map | No invasions (scheduled, Caesar's legions, uprisings) |
| Start an invasion | Turn all toggles ON / OFF |
| Win the mission now | |

Notes:
- Toggles last for the current session. They are not stored in save games and reset when the game restarts.
- Saved games stay compatible with normal Julius and Caesar III.
- Money added by the trainer is also counted in the game's internal "cheated money" counter, as the original cheat did.

## Map zoom

- **Touch:** pinch with two fingers on the map to zoom (50% to 400%); move both fingers together to pan.
  Zooming snaps to exactly 100% when you let go close to it. A two-finger tap still cancels construction.
- **Desktop:** use the mouse wheel over the map; it zooms around the cursor.

Building, clicking buildings and dragging the map all work at any zoom level. The map editor always
stays at 100%.

## Smooth rotation

The rotate buttons (and their hotkeys) now turn the map in a 0.4 second animation instead of
jumping. It still ends at one of the four original views: the game art is flat pictures drawn
for those four angles, so the map cannot stop in between. During the turn the pictures are
briefly stretched, which is expected.

## Drag to place (touch)

With a building chosen on the 2D map, drag it with your finger: its ghost turns green where it
fits and shows red tiles where something is in the way. Lift your finger on a green spot to build
it. A quick tap still shows the ghost first, and a second tap on it builds it.

## Autosave

The city is saved at the start of every game month, and on phones also when the app goes to the
background (where the system may close it without asking). Every city has its own autosave, called
after the saved game it was loaded from or last saved to: **Citizen** is autosaved as
**Citizen(autosave)**. Your own save is never touched, so you can always go back to it. A new city
that you have not saved yet is called after its map, or after your rank in the campaign.

Load an autosave like any other saved game. Autosave is on by default; switch it with
**Options > Monthly autosave**.

## Follow cam

Click a walker (citizen, cart pusher, soldier, animal...) to open its info window, then press
**Follow this walker**. The map zooms in to at least 200% and the camera keeps that walker in the
middle of the screen. A banner at the bottom shows who you are following. To stop, tap or click the
banner, drag or scroll the map yourself, or press Esc. It also stops when the walker disappears.

## 3D view

A full 3D view of the city, drawn by a small software 3D engine (`src/render3d`) into the same
screen the game already uses, so it works the same on Android, Windows and Linux. Every building,
tree, rock, wall, aqueduct, bridge, walker, animal, boat and fire has a detailed 3D model made in
code: columns with bases and capitals, tiled roofs with ridges and eaves, porticoes, courtyards with
gardens and pools, arena seating, market stalls with goods, workshops with their tools, every house
level from tent to palace, and walkers with arms, legs and what they carry.

**Light and shadow.** The sun casts soft shadows from buildings, trees and walls onto the ground
and onto each other, corners and narrow streets get darker (ambient occlusion), and the sky has a
glowing sun and drifting clouds. Far away the engine draws simpler copies of the models, so large
cities stay smooth.

**Plain and Art looks.** By default the models and the ground are painted with textures generated
in code (plaster, bricks, roof tiles, stone, wood, grass, water and more), which look right from
every side. The **3D ground** setting (Plain / HD art / Art) switches the ground (grass, roads, plazas, water,
coast) to the pictures from your own Caesar III files, the same ones the 2D map shows; the
buildings, trees and walkers stay 3D models, because the original pictures were drawn from one
fixed camera and smear when wrapped around a model seen from another angle.

**HD art.** In the HD art look, pictures seen from near are remastered on your device from your
own game files: the checkerboard dithering of the original art is smoothed into the colour it
stands for, the picture is enlarged four times with a Lanczos filter and sharpened, so it keeps
the crisp, hand-drawn look of the original instead of turning into big squares or a blur. The HD
versions are made in the background while you play, the first time a picture is seen from near,
and only kept while there is room for them; nothing is stored or shipped. **Art** shows the
original pictures as they are.

**Colours from the original pictures.** When your Caesar III files are there, every model takes
its palette from the game's own picture of that building, tree or rock: the engine draws the model
as the 2D map's camera sees it, looks at which pixels of the picture each part covers, and gives
walls, roofs, trim and leaves the colours those pixels have (in both looks). So the houses get the
warm plaster and terracotta of the original art, the temples their slate roofs, and so on, while
the shapes and the fine texture stay 3D.

**Street-level detail.** Plaster walls are weathered and dirtier near the ground, roofs show rows
of rounded Roman tiles, stone has bevelled blocks, and close up the ground pictures get fine grain
and crisp edges. Roads have kerb stones, houses have amphorae, plants, benches and crates along
their walls, and palaces have painted bases, shutters and pilasters like their pictures.

**Detailed walkers.** Walkers within a few tiles of the camera switch to a detailed model: a face
with eyes, brows, nose, ears and lips, hair and helmets shaped over it, hands with thumbs, knees
and elbows, sandals with straps, folded tunics and robes, and woolly sheep. Walkers further away
keep the light model, so the city stays fast.

No game files are part of this repository or its builds: the pictures are read at run time from
the Caesar III folder you point Julius to, exactly like the 2D game does.

Turn it on with **F10**, **Options > Graphics settings > City view**, or the **3D** button on a
touch screen. Press F10 again, or switch City view back to 2D map, to go back to the normal map at
the same place.

**Options > Screenshots** takes isometric pictures in full detail: the part of the city in view by day
or by night, or the whole map on a background colour of your choice. They are PNG files of up to 200
million pixels, saved in the gallery on Android 10 and later and in the game's folder elsewhere.

**Options > Graphics settings** holds the view and the look, all remembered between games:

- **City view**: 2D map or 3D city.
- **3D picture**: Sharp (full resolution) or Fast (half resolution). Until you choose, slow devices
  switch to Fast by themselves.
- **3D ground**: Plain (the generated textures), HD art (the game's own pictures remastered in HD)
  or Art (the game's own pictures as they are).
- **3D day and night**: on or off (always day).

The camera buttons at the bottom of the 3D view use the game's own stone buttons:

- **Aerial view**: turn to any angle and tilt from almost flat to straight down.
  Mouse: left-drag to move, right-drag to turn and tilt, wheel to zoom. Touch: drag to move, pinch
  to zoom, twist two fingers to turn, move two fingers up or down to tilt. The arrow keys and the
  rotate hotkeys work too, and so do the on-screen buttons (Left, Right, Tilt+, Tilt-, +, -).
- **Street view**: walk the streets at eye height. It starts on the nearest road, facing down it.
  Walk with the arrow keys, the mouse wheel, a pinch or the Walk/Back buttons; drag to look around.
  You cannot walk through buildings, walls or water.
- **Follow cam**: following a walker in 3D keeps it in the middle of the aerial view, and in street
  view you ride along just behind it.
- Click or tap a building or walker to open its info window. Choose something from the build menu
  and click, or drag for roads, walls and aqueducts, to build in 3D. Right-click or Esc cancels.
- **Placing buildings**: the tiles under the pointer or finger turn green where the building fits
  and red, raised over the tree, house or walker in the way, where it does not, and a see-through
  ghost of the building shows where it will stand. On a touch screen, drag the building to a green
  spot and lift your finger to build it.
- **Overlays** (water, fire, damage, crime, entertainment, education, health, desirability...)
  work in 3D like on the 2D map: the buildings they are not about lie flat with a red risk or blue
  coverage column for their value, and the water, desirability and native overlays colour the
  ground.
- **Day and night**: the 3D city has its own day, following the game's clock (a day and night every
  two months; it stands still while the game is paused). The sun goes down in gold, the lamps come
  on at dusk, and at night the city is lit by moonlight, candle light in the windows, which
  flickers and spills out onto the walls and streets around each window, lanterns on posts along
  the streets and braziers at the temples and other grand buildings. When the city holds a
  festival, its night is a festival night: darker, with more lanterns in several colours. The
  **3D day and night** setting turns it off and on.

Known limit: in the Art look the original ground pictures are coarse close up in street view because
they are small.

## Getting the builds

Everything is on this repository's **Releases** page. There are two branches:

| | Stable (main branch, `3d-stable`) | Beta (`3d-beta`) |
| --- | --- | --- |
| What it is | The last beta version, once it has been moved to `3d-stable` | The newest work, built on every push |
| Release | **"Julius 3D Stable 1.8.0.&lt;build&gt;"**, marked **Latest** | **"Julius 3D beta 1.8.0.&lt;build&gt;"**, marked **Pre-release** |
| Tag | `v1.8.0.<build>-3d-stable` | `v1.8.0.<build>-3d-beta` |
| Files | `julius-3d-stable-v1.8.0.<build>-...` | `julius-3d-beta-v1.8.0.<build>-...` |

The stable files are the beta's own files under a new name, not a second build, so the game's main
menu still says "3d-beta" after the number.

**"Julius 3D beta (latest build)"** (tag `3d-beta-latest`) always holds the files of the newest beta.
They are replaced in place, so GitHub goes on showing the date it was first published.
It has each file twice: with the version in its name, and without it (such as `julius-3d-beta-android.apk`),
for the download buttons at the top of this page.
**"Julius Trainer v2"** (tag `trainer-latest`) is the last version from before the 3D view and is no
longer updated.

Every beta build gets the next version number, `1.8.0.<build>`, where the build number goes up by one
with each build. The number is in the file names, in the game's main menu (bottom left) and in the
Android app version, so you can always tell which build you have and a newer APK installs over an
older one. For stable build 43:

- `julius-3d-stable-v1.8.0.43-android.apk`: install it on your phone (allow installs from unknown sources).
  It installs **next to** the official Julius app (app id `com.github.bvschaik.julius.trainer`,
  shown as "Julius Trainer"). On first start, select the folder that holds your Caesar III files.
- `julius-3d-stable-v1.8.0.43-windows-64bit.zip`: `julius-trainer.exe` plus the SDL DLLs. Extract into your Caesar III folder.
- `julius-3d-stable-v1.8.0.43-linux-x64`: Linux binary (needs SDL2 and SDL2_mixer installed).

Beta files are also uploaded as workflow artifacts when the account's artifact storage quota allows it.
Pushes to other branches are built and tested but not released.

To release a new stable version, merge `3d-beta` into `3d-stable` once its build has finished. The
**Release stable version** workflow then publishes that beta's files as the new latest release.

### APK signing key

Android only installs an update over an app signed with the same key. Add these three repository
secrets (Settings > Secrets and variables > Actions > New repository secret) and every build is
signed with your own fixed key, so new APKs install over old ones:

- `ANDROID_KEYSTORE_BASE64`: the keystore file (key alias `julius`), base64-encoded on one line
- `ANDROID_KEYSTORE_PASSWORD`: the keystore password
- `ANDROID_KEYSTORE_KEY_PASSWORD`: the key password (for a PKCS12 keystore, the same as the keystore password)

Never commit the keystore file itself. Keep a copy somewhere safe: if it is lost, the next APK
needs an uninstall first. Without the secrets the workflow builds a debug APK with a random key
each time; if Android then refuses to install a newer APK over an older one, uninstall the old one
first. Your saves stay in your Caesar III folder either way.

## Code

- `src/game/trainer.c`: trainer logic (actions and per-tick toggles)
- `src/window/trainer.c`: the trainer window
- `test/trainer/trainer_test.c`: automated checks that load real saves and verify every action/toggle (`ctest`)
- Map zoom: `src/city/view.c` (zoom level and coordinate conversion), `src/widget/city.c` (zoomed drawing,
  pinch and mouse-wheel input), `src/graphics/graphics.c` (off-screen canvas and scaled copy), tested by `test/zoom/zoom_test.c`
- Smooth rotation: `src/city/view.c` (animation), `src/graphics/graphics.c` (`graphics_draw_rotated_from_buffer`),
  also tested by `test/zoom/zoom_test.c`
- Follow cam: `src/widget/city.c` (camera and banner), `src/widget/city_figure.c` (where the walker was drawn),
  `src/window/building/figures.c` (Follow button)
- 3D view: `src/render3d/` (`raster.c` triangle drawing with depth buffer, fog, shadows and perspective-correct
  textures, `mesh.c` basic shapes, `shapes.c` building parts (columns, roofs, windows, stairs, trees...),
  `models_*.c` the 3D models by group, `texture.c` textures from the game's pictures and
  generated patterns, `artmap.c` projecting the pictures onto the models and fitting the models to them,
  `scene.c` terrain and city in 16x16 tile chunks, `camera.c` aerial and street cameras, `view3d.c` sky
  and frame), `src/widget/city_3d.c` (input, buttons, building in 3D), tested by
  `test/render3d/render3d_test.c` (renders real saves from several angles and checks walking and picking).
  `render3dart <Caesar III folder> [save] [output folder]` (built with the tests) does the same with the
  game's pictures, for anyone who has the game files. `modelgallery <output folder> [all|houses|buildings|nature|figures]`
  or `modelgallery <output folder> building <type> [size] [level]` renders contact sheets of the models.

The original Julius README follows.

---

# Julius ![](res/julius_48.png)

[![Github Actions](https://github.com/bvschaik/julius/workflows/Build%20Julius/badge.svg)](https://github.com/bvschaik/julius/actions)

Download:
[![Download release version](https://julius.biancavanschaik.nl/badge/release.svg)](https://github.com/bvschaik/julius/wiki/Julius-release)
[![Download development version](https://julius.biancavanschaik.nl/badge/development.svg)](https://julius.biancavanschaik.nl/)

Android version on Google Play: [install release](https://play.google.com/store/apps/details?id=com.github.bvschaik.julius) or [sign up for test builds](https://play.google.com/apps/testing/com.github.bvschaik.julius)

Chat: [Discord](http://www.discord.gg/GamerZakh) (kindly hosted by GamerZakh)

## Julius: an open source re-implementation of Caesar III

Julius is a fully working open-source version of Caesar 3, with the same logic
as the original, but with some UI enhancements, that can be played on multiple platforms.

Julius will not run without the original Caesar 3 files. You can buy a digital copy from [GOG](https://www.gog.com/game/caesar_3) or
[Steam](https://store.steampowered.com/app/517790/Caesar_3/), or you can use an original CD-ROM version.

The goal of the project is to have exactly the same game logic as Caesar 3, with the same look
and feel. This means that the saved games are 100% compatible with Caesar 3, and any gameplay bugs
present in the original Caesar 3 game will also be present in Julius.

Enhancements for Julius include:
- Support for widescreen resolutions
- Windowed mode support for 32-bit desktops
- A lot of small in-game [quality of life improvements](https://github.com/bvschaik/julius/wiki/Improvements-from-Caesar-3)
- Support for the [high-quality MP3 files](https://github.com/bvschaik/julius/wiki/MP3-Support) once provided on the Sierra website

Supported platforms:
- Windows
- Linux AppImage
- MacOS
- PS Vita
- Nintendo Switch
- Android
- Any compatible browser (Emscripten)

While Julius does not implement any gameplay changes, a fork of Julius named [Augustus](https://github.com/Keriew/augustus) is implementing many long-wanted gameplay changes, such as roadblocks. So use Julius for a more vanilla experience with some visual improvements, or Augustus for a different gameplay experience.

Note: Julius save games are fully compatible with the original Caesar 3 save files and vice versa. Augustus can load original/Julius save games, but save games made with Augustus cannot be loaded in Julius or original Caesar 3.

![](res/vita/bg.png)

## Running the game

First, download the game for your platform from the list above. Alternatively, you can [build Julius](doc/BUILDING.md) yourself.

Then you can either copy the game to the Caesar 3 folder, or run the game from an independent
folder, in which case the game will ask you to point to the Caesar 3 folder.

Note that you must have permission to write in the game data directory as the saves will be
stored there. Also, your game must be patched to 1.0.1.0 to use Julius. If Julius tells you that
you are missing it, you can [download the update here](https://github.com/bvschaik/julius/wiki/Patches).

See [Running Julius](https://github.com/bvschaik/julius/wiki/Running-Julius) for further instructions and startup options.

## Bugs

Julius recreates many bugs that you can find in original Caesar 3 game, to preserve 100% saves compatibility. See the list of [Bugs & idiosyncrasies](https://github.com/bvschaik/julius/wiki/Caesar-3-bugs) to find out more.
