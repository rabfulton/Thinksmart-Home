# Games

Games is an optional native launcher for small locally built games, with
Bluetooth controller pairing and a live button/stick test. Add it through
**Settings → Pages & modules → Add application → Games** and choose a widget
page with space. The module is disabled by default. A full widget page holds
six widgets; use a new widget page when necessary.

Games run as the unprivileged dashboard user in separate SDL2/LÖVE processes.
Starting one stops media and pauses local wake-word detection; closing it
restores the assistant's previous enabled state. Calls and Screen Cast cannot
take the audio device while a game is running. The input helper runs only while
browsing Games with a connected controller, during controller setup or while a
game is running. It stops when you leave Games; no game or Bluetooth discovery
runs in the background. Runtime disabling does not remove installed files.

This repository does **not** bundle complete games, game binaries, game artwork
or arcade ROMs. It supplies the launcher, pinned build recipes and selected
integration patches with their original licence notices. Game sources/assets
are downloaded separately for a local build, or supplied privately where needed.

## Tested games

These results are from a ThinkSmart View CD-18781Y with the Himax panel, Debian
13 and a Flydigi Vader 5 in Xbox-compatible Bluetooth mode. Other controller
modes and device variants need their own checks.

| Game | Result / requirements |
| --- | --- |
| Celeste Classic (`ccleste`) | Gameplay and controller confirmed; small SDL2 port, no PICO-8 runtime needed |
| Hydra Castle Labyrinth (`hcl`) | Gameplay and controller confirmed; includes reconnect/input fixes |
| OpenGW (`opengw`) | Gameplay and twin-stick controls confirmed |
| Gunroar (`gunroar`) | Gameplay and controller confirmed; native SDL2/D build |
| Ascent DX (`ascentdx`) | Gameplay and controller confirmed; requires a privately supplied PortMaster package and LÖVE |
| Puzzle Uo Poko (`uopoko`) | Gameplay confirmed with the World ROM set and MAME 2003-Plus |
| Darius Gaiden (`dariusg`) | Gameplay tested at full speed with MAME 2003-Plus; stick-click menu shortcut disabled |

Space Cadet Pinball has a portrait-aware integration described below; portrait
rotation, gameplay, controller input and sound have also been confirmed. RayForce and Golden Axe have optional
recipes but are **not confirmed playable** here. They require compatible user-supplied data and further
testing. Original Darius, AM2R and PICO-8/FAKE-08 remain ideas, without recipes.

## Start with Celeste Classic

First install the current dashboard and configure SSH using [INSTALL.md](INSTALL.md).
The [pinned ccleste source port](https://github.com/lemon32767/ccleste/tree/261d96f15af430b8111abc7a5250229246654f52)
is a small first game to try. It has been tested on this device; see the licence
note below before redistributing anything built from it.

Create or edit ignored `private/games.json`:

```json
{"version": 1, "games": ["ccleste"]}
```

On an existing installation, keep any other wanted IDs in this array: it defines
the visible game selection. Build on the Linux host with Docker:

```sh
mkdir -p private
chmod 700 private
chmod 600 private/games.json
docker build -t thinksmart-games-builder:debian13 -f tools/Dockerfile.games tools
python3 tools/build-games.py --config private/games.json --arch arm64
```

This downloads checksum-verified source/data, cross-compiles the SDL2 version and
builds the controller helper. No PICO-8 runtime or arcade ROM is needed.
Inspect/install the SDL2 and SDL2_mixer runtimes described below on the device,
preserving its working graphics and audio packages. Stop any game, call or cast,
then deploy:

```sh
python3 tools/install-games.py --config private/games.json --ssh-wrapper ./tools/thinksmart-ssh
```

Enable **Settings → Pages & modules → Add application → Games** and choose an
existing widget page with space. Open Games, pair/connect a controller through
**Controllers**, then select Celeste Classic and press **A** or tap **Play**.
Move with the D-pad/left stick, **A** jumps, **B** dashes and **Start** pauses.
Hold **Back + Start** for one second to exit; both device volume buttons are a
fallback. The launcher starts the game fullscreen and pauses Sheila's wake word
until it closes. Controller settings live in the user's `games/ccleste/` profile.

## Browsing and recently played

The most recently launched game moves to the top. The bounded order is saved in
`~thinksmart/.local/share/ThinkSmart/Home/games/recent.json`, so it survives a
restart. Unplayed games keep their catalogue order. Only a successful process
start writes this small file; browsing and input do not write history.

On the expanded Games screen, use **D-pad up/down** or the **left stick** to
select, **A** to play and **B** to go back. The selected row has a theme-coloured
outline and scrolls into view. Holding a direction repeats after a short delay.
Release buttons/stick after opening Games or exiting a game before selecting
again. Touch controls remain available. Controller navigation is suppressed
while a game or a dialog is active; the controller tester continues to work in
its own dialog. There is no controller-driven launch behind another settings
window, or without a connected controller.

## Reusing PortMaster ports

Check [PortMaster's catalogue](https://portmaster.games/all-games/) and
[port sources](https://github.com/PortsMaster/PortMaster-New) before adapting
another game. Existing ports can supply ARM build fixes, controller mappings,
fullscreen handling, performance work and dependency information.
[Port metadata](https://portmaster.games/contribute/porting/packaging/) records
architecture, runtimes, genres and any required original game files.

Keep ThinkSmart's native Games launcher and adapt selected ports to it. The
ThinkSmart is not an officially listed PortMaster device; ARM64 alone does not
guarantee graphics, library or controller compatibility. Prefer small native
SDL ports, pin source revisions/checksums, and check each licence and asset notice.
Build on the host and verify both rendering and real controller input.

Do not run a handheld's launch script unchanged: it may assume `/roms/ports`,
EmulationStation, a different display/audio backend, root access or CPU governor
changes. Preserve our Wayland compositor, drivers, audio handoff, wake-word pause
and exit shortcuts. Keep optional libraries local to a game when required;
install only the runtimes selected games need. Retain the per-game writable
profile across upgrades. PortMaster's installer and full runtime collection are
not required for these curated integrations.

## Select, build and install

Build on the host in Docker, rather than installing a compiler on the device:

```sh
cp config/games.example.json private/games.json
chmod 600 private/games.json
docker build -t thinksmart-games-builder:debian13 -f tools/Dockerfile.games tools
python3 tools/build-games.py --config private/games.json --list
python3 tools/build-games.py --config private/games.json --arch arm64
```

The Games image extends `thinksmart-qt-builder:debian13`; build the normal
dashboard builder first as described in [INSTALL.md](INSTALL.md). The small
selection file contains game IDs, not arbitrary shell commands:

```json
{"version": 1, "games": ["hcl", "ccleste"]}
```

| ID | Game | Notes |
| --- | --- | --- |
| `hcl` | Hydra Castle Labyrinth | SDL2 action adventure, approximately 30 MB installed |
| `ccleste` | Celeste Classic C port | Small platform game, approximately 2 MB installed; see licence note below |
| `opengw` | OpenGW / Open Geometry Wars | Twin-stick arcade shooter using an SDL2 ARM port; approximately 74 MB of assets |
| `ascentdx` | Ascent DX | LÖVE adventure; user supplies the supported PortMaster ZIP, about 6 MB plus runtime |
| `gunroar` | Gunroar | SDL2/D boat shooter with direct controller support, about 10 MB |
| `dariusg` | Darius Gaiden | Optional MAME 2003-Plus core; private compatible ROM required |
| `rayforce` | RayForce | Experimental recipe; physical play testing still required |
| `uopoko` | Puzzle Uo Poko | Arcade puzzle game; private compatible ROM required |
| `goldnaxe` | Golden Axe | Optional recipe; needs a complete compatible ROM set |
| `pinball` | Space Cadet Pinball | Adaptive portrait table-only view; user-supplied original data; see below |

Sources and controller mappings are pinned by revision and SHA-256 in
`app/data/games/build-catalogue.json`. Downloads, source trees and binaries stay
in ignored `upstream/` and `build/`; they are not bundled in the public release.
The installer retains source provenance and available upstream licence notices.

Inspect the device's existing packages first. The current SDL2 builds need
`libsdl2-2.0-0` and `libsdl2-mixer-2.0-0`. Use an apt simulation and avoid driver
upgrades or removals:

```sh
apt-get -s --no-remove --no-upgrade --no-install-recommends install libsdl2-2.0-0 libsdl2-mixer-2.0-0
apt-get install --no-remove --no-upgrade --no-install-recommends libsdl2-2.0-0 libsdl2-mixer-2.0-0
```

Then install using your configured SSH wrapper:

```sh
python3 tools/install-games.py --config private/games.json --ssh-wrapper ./tools/thinksmart-ssh
```

Installation checks ARM64 ELF headers and shared-library dependencies before
replacing the catalogue, and prints a rollback script path. It does not change
credentials, module flags, pages or save files. Close Games and restart the
dashboard after replacing installed packages, or reopen Games to reload the
catalogue. Changing the selection hides games omitted from the new catalogue;
it preserves saved progress and leaves omitted game files available for manual cleanup. Installation files belong to root at
`/usr/local/share/thinksmart/games/`.

## Controllers and controls

Open **Games → Controllers → Pair new**, put the controller in Bluetooth
pairing mode, select it and accept any pairing confirmation. Already paired
controllers can reconnect without discovery. USB receivers work through the
same SDL input system. This first version uses standard buttons, sticks and
triggers; extra paddles, vendor configuration and rumble are not configured.
The pinned SDL controller mapping database includes Flydigi Vader 5 variants.
A Vader 5 in Xbox-compatible Bluetooth mode has been tested with Celeste and
Hydra Castle; check other controller modes with the live tester.

Play is disabled until a controller is connected. The launcher checks kernel
input-device presence again immediately before starting a game, so a disconnect
between displaying the list and tapping Play cannot bypass this check. Linux
input-device notifications detect controller connections even while the screen
is asleep. With Games enabled, connecting a paired Bluetooth controller wakes
the display and opens Games. It does not start a game, interrupt an active call,
cast, game, voice conversation or video, or wake for an already-connected pad
when the dashboard starts. This wakes screen sleep, not a powered-off device.
The shared SDL input helper reads buttons/sticks only during active controller
browsing, testing or gameplay. Leaving Games stops the helper when no game is
running; only the lightweight connection notification remains. Disabling Games
also removes that notification watch.

The tester displays the detected controller and live input. Pair before
starting a game: some older game ports only check for a controller at launch.
Hold **Back + Start for one second**, or hold **both physical volume buttons
for one second**, to close a game and return to the dashboard. Closing via this shortcut terminates the game; use its own save or
exit menu first when appropriate. There are no touch game controls yet.

Celeste: D-pad/left stick to move, A to jump, B to dash, Start for the menu.
Hydra Castle: D-pad/left stick to move, A to jump, X to attack or select, and Start to select or pause. The Games page shows these controls too.

Per-game working folders are under the dashboard user's application data
directory, normally `/var/lib/thinksmart-home/.local/share/ThinkSmart/Home/games/`.
Celeste writes its controller settings there. Hydra Castle uses its upstream
save folder `/var/lib/thinksmart-home/.hydracastlelabyrinth/`. Keep these folders
when changing or removing installed games. Neither game runs as root.

The assistant can open an enabled Games launcher with `open_application`.
Game selection and launch use touch or the controller. No shell command execution is
exposed to the voice assistant.

## Licences and additional games

Our launcher, input helper and build/install tools are MIT. Hydra Castle
Labyrinth retains its upstream GPL-2.0 terms. Full Tilt! Pinball's engine is
MIT, with original game data supplied separately. The pinned ccleste repository
does not include an explicit licence: its source availability does not grant
permission to redistribute its code or game assets. The recipe downloads it
for a private installation; do not include it in a public binary bundle without
resolving upstream permissions. SDL_GameControllerDB retains its zlib licence.

Darius Gaiden and Uo Poko use the optional arcade integration below. The original
Darius remains a future candidate: its triple-screen layout is particularly wide
on this display. No ROMs are downloaded or included.

Hydra Castle's SDL2 build includes a small GPL-2.0 patch for controller
instance IDs and reconnect handling. The build runs a local virtual-controller
regression before compiling the ARM binary; `SOURCE.json` records the patch
checksum. Both games accept controller input while their window lacks keyboard
focus, which avoids input loss to the fullscreen launcher.

## OpenGW integration

OpenGW uses the checksum-pinned
[SDL2 RGB30/ROCKNIX port](https://github.com/felipecomparim/opengw-rgb30-macos)
of Peter Hirschberg's Open Geometry Wars r42. It supplies controller menus,
reconnect handling, configurable controls/volume, saved high scores and ARM
performance optimisations. A small GPL-3.0 integration patch initialises entity
rotations and bounds trigonometry lookups; the build runs a numeric regression.
A second GPL-3.0 patch opens controllers before main-menu processing, with a
virtual-controller New Game event regression in the port’s self-test.
A third GPL-3.0 patch adds a saved portrait camera view. **Settings → Portrait Camera**
is available from the main menu and the Start/pause menu; use left/right or A
to choose **Original**, **Wide** (default) or **Wider**. Wide shows 50% more
arena in each direction and makes the ship about a third smaller; Wider doubles
the visible span. The choice applies only in portrait (height greater than
width); landscape always uses the original zoom, and rotating back to portrait
restores the saved choice. The score display, movement and collisions retain their usual
size and behaviour. Old profiles start with Wide and retain their controls,
volume and high scores. The choice is saved in `controls.cfg` as `camera_view`
(`0`, `1` or `2`). Settings replaces the former Controls menu and includes the
same keyboard/gamepad options.
A fourth GPL-3.0 patch initialises the bomb cooldown on every new game; the
upstream uninitialised timer could block valid bomb presses despite available
stock. The self-test checks LB/RB and LT/RT through a virtual controller,
actual bomb consumption/blast creation, cooldown, empty stock and both stick
layouts. Single-player starts with five bombs (small icons at the top); a bomb
creates an expanding blast. The Settings screen also lists the bomb buttons.
We build its CMake target directly with our Debian
builder and system OpenGL; its handheld launcher, governor changes and GL4ES
binary are not installed.

Left stick moves, right stick aims/fires, face buttons also fire, shoulder
buttons/triggers use a bomb, A confirms menus and Start pauses. Game settings
and high scores live in the dashboard user's `games/opengw/` profile. Assets
are read-only symlinks to the installed package; `OPENGW_DATA_DIR` points at the
profile so upstream startup does not write beside its root-owned executable.

OpenGW remains GPL-3.0, with LodePNG's zlib attribution retained. No original
commercial game files are needed. The public release includes our build recipe
and provenance only; game source, executable, images and sound files are fetched
separately. Actual performance and controller behaviour must be checked on each
device.

OpenGW saves `controls.cfg` and `highscores.txt` in the dashboard user’s
application-data `games/opengw/` folder. Its `images` and `sounds` entries link
to read-only installed assets; `OPENGW_DATA_DIR` points to this writable profile.

## Arcade candidates

Darius Gaiden and Uo Poko have MAME 2003-Plus recipes described below. RayForce
is experimental and still needs physical play testing.
Golden Axe additionally needs a complete ROM set. The original Darius is still
a candidate; its triple-screen layout is particularly wide on this display.
User-supplied ROM archives belong in ignored `private/roms/`; no ROM files are
fetched, exported or published by this project.

Other earlier candidates are AM2R through AM2ARM and PICO-8/FAKE-08. Grid Wars 2 was also considered; OpenGW is now a working
twin-stick shooter in the catalogue. These remaining candidates are not
advertised as installed or supported until tested.

## Ascent DX and Gunroar

Add `ascentdx` and/or `gunroar` to the `games` array in your private selection.
Ascent DX uses the Debian `love` 11.5 runtime. Inspect an apt simulation first,
then install `love` with `--no-remove --no-upgrade --no-install-recommends`.
Gunroar additionally needs `libglu1-mesa`; it uses the device's existing Mesa
OpenGL driver, without PortMaster's bundled GL4ES/GLU libraries.

For Ascent DX, place your downloaded [PortMaster package](https://portmaster.games/port/?name=ascentdx)
at `private/portmaster-games/ascentdx.zip`. The build verifies the supported ZIP
checksum in the catalogue and repacks its LÖVE game without the Windows runner.
The game remains proprietary; permission recorded in the package is specific
to PortMaster distribution. Our public release contains only an adapter/build
recipe, never Ascent DX code, assets or packages. Preserve the package's notices
for your private install and do not include it in public binary bundles.
The adapter starts fullscreen, keeps the square pixel-art canvas proportional,
and suppresses diagnostic log writes while retaining settings/progress.
Saves are beneath the private `games/ascentdx/love/ascent_dx/` profile directory.
A jumps/selects, B dashes, and Start pauses; both sticks/D-pad can move.

[Gunroar's source port](https://github.com/Cebion/gunroar_pm) is checksum-pinned
and built with the D cross compiler in Docker. Its native joystick handling was
disabled in favour of keyboard emulation. Our small controller bridge instead
reads SDL's mapped gamepads directly in the game process: left stick/D-pad
moves, A fires/selects, B fires the lance, Start pauses and Back returns to the
title. Select TWIN STICK on the title screen to use right-stick aiming.
Both shared exit shortcuts still return to the dashboard. Writable high scores
(`gr.prf`) and `replay/` live in `games/gunroar/`, separate from read-only assets.
The game and integration patch retain BSD-2-Clause terms; its SDL bindings are
Boost-1.0. No downloaded executable, GL replacement or keyboard-emulation daemon
is installed by this recipe.

## MAME arcade games

The optional `dariusg` and `uopoko` recipes use **MAME 2003-Plus**, loaded by
our small native SDL2 player. No RetroArch interface or service is installed.
This older emulator trades newer accuracy improvements for lower CPU use;
modern MAME proved too slow in active Darius Gaiden scenes on this device.
The emulator retains its **classic MAME non-commercial licence**; it is not
covered by our MIT licence. See [third-party notices](../THIRD_PARTY.md).

Put compatible user-supplied archives in ignored `private/roms/`, named
`dariusg.zip`, `uopoko.zip`, or the matching optional recipe ID. No ROMs are
fetched, supplied or exported. Each selected set must load and execute a frame
with the actual compiled core before packaging; a matching filename alone is
insufficient. The Uo Poko recipe targets the World set, packaged as `uopokow.zip`.
A source patch registers its verified program/EEPROM checksums separately from
the upstream Japan set. It contains no ROM or EEPROM bytes.

Use the normal Games Docker builder described above, then add arcade IDs to
your existing selection:

```sh
# Example selection: {"version":1,"games":["ccleste","dariusg","uopoko"]}
python3 tools/build-games.py --config private/games.json --arch arm64
python3 tools/install-games.py --config private/games.json --ssh-wrapper ./tools/thinksmart-ssh
```

The initial core build is larger than a small native game; subsequent builds
reuse intermediate objects. Its revision and checksum are pinned in
`app/data/games/mame.json`. Downloaded sources stay on the host. Installed files
include shared `games/mame/engine` (our MIT SDL player), `core.so` (the upstream
emulator), its licence and source provenance, plus fixed game launch wrappers.
Wrappers accept no arbitrary systems, paths or command-line options.

The player reuses the existing SDL2, ALSA and Wayland/Mesa runtimes; no additional
font runtime or graphics/audio driver replacement is required. GPU acceleration
presents and scales the picture; the arcade CPU and graphics-chip emulation run
on the CPU. The core uses its normal 100% emulated CPU clock and no frame skipping.
Pictures fit their original aspect ratio, including rotated portrait games.
Benchmark actual gameplay separately from build/ROM checks.

D-pad/left stick moves, **Back inserts a coin**, **Start starts**, A/B/X are the
first three arcade buttons, and **Y pauses**. Stick clicks are ignored to prevent
accidental opening of the emulator settings menu. A disconnected controller pauses
the player until reconnection. Hold Back + Start for one second, or both physical
volume buttons, to exit. There is no automatic coin insertion/start during normal
play. The same SDL controller database is used as for native games, with the
usual audio handoff and wake-word pause.

Each game keeps a writable application-data `games/ID/` profile. Core settings
and supported EEPROM/NVRAM live inside its `mame2003-plus/` subdirectory. Normal
exit and SIGTERM unload the game cleanly so those small files can be saved.
Large automatic save states are disabled; persistent high scores depend on the
individual driver. Installed ROMs and engine files remain read-only. No emulator
or ROM scanning runs while Games is idle or disabled.

`rayforce` and `goldnaxe` are additional recipes requiring compatible ROM sets
and their own physical play verification. The original Darius is not currently
in the catalogue. Build success, a ROM load or an attract-mode benchmark alone
does not establish gameplay speed, sound or physical controller support.

## Space Cadet Pinball

`pinball` builds the pinned [FullTiltPinball-Native engine](https://github.com/Excelsies/FullTiltPinball-Native)
with a small MIT integration patch. In **portrait**, the complete table is fitted
without its score/message panel or menu bar. Aspect ratio is preserved, so some
black margin may remain. **Landscape** keeps the normal table and score panel.
The viewport follows the actual SDL output size, including orientation changes.

Supply your own original data in ignored `private/pinball/` before building:

- Full Tilt: `CADET.DAT` and the `SOUND/` directory with its WAV/MID/MDS files.
- Windows Space Cadet: `PINBALL.DAT` and the accompanying sound/music files.

Names are normalised to uppercase during packaging; originals stay untouched.
Only data/audio files are copied, not original executables. Add `pinball` to your
existing `private/games.json`, then use the usual build/install commands above.
The fixed launcher selects Space Cadet and starts fullscreen. It does not expose
the other Full Tilt tables or accept arbitrary command-line options. Updates
preserve existing table data and sound files on the device when not supplied
again. No original data, private captures or built game is publicly exported.

**LT or LB** operates the left flipper; **RT or RB** operates the right. Triggers
and shoulders can be used together: releasing either keeps the flipper raised
until both are released. Triggers have a small deadzone with hysteresis to avoid
resting noise or flicker. Hold and release **A** for the plunger, **X** starts
a new game, **Start** pauses, and the D-pad nudges. **Back** alone is unbound so
it cannot open an exit popup while using the shared Back + Start hold shortcut.
Both physical volume buttons remain an alternative exit. Use the controller
before launching; touch-only play is not supported.

Settings and high scores live in
`~thinksmart/.local/share/ThinkSmart/Home/games/pinball/SpaceCadetPinball/imgui_pb.ini`.
The installed engine/data are read-only; the user profile survives upgrades.
Sound effects use SDL2_mixer. Music retains upstream's default of off; enabling
MIDI music may require a system SoundFont and uses more memory. The standard
recipe uses SDL_mixer's backend, without a separately linked synthesizer.

The viewport helper is checked without original assets for cropping, complete
board fit, aspect ratio and rotation. Native private captures verify the actual
Full Tilt table in both orientations. An on-device OpenGL ES check also reached
active play with synthetic controller input and saved settings on clean exit.
Physical controller input, rotation and sound have been confirmed on the test
device. Other hardware and original data sets still need their own checks.
