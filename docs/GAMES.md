# Games

Enable **Games** through **Settings → Pages & modules → Add application**.
Games require a connected Bluetooth or USB controller. Use **Controllers** to
pair a pad and test its buttons/sticks before launching.

![Games launcher with controller controls and Play buttons](screenshots/games.png)

Starting a game stops media and pauses local wake detection; closing it restores
the prior Assistant state. Hold **Back + Start** or **both device volume buttons**
for one second to exit. Save through the game's own menu first when appropriate.
Calls and casting cannot take audio while a game runs.

## Available games

The following games are installed on the CD-18781Y/Himax devices running Debian
13. Controller testing used a Flydigi Vader 5 in Xbox-compatible Bluetooth mode.
The status column records the checks completed for each game.

| ID | Game | Requirements/status |
| --- | --- | --- |
| `ccleste` | Celeste Classic | Tested; about 2 MB; no PICO-8 runtime; redistribution licence unresolved |
| `hcl` | Hydra Castle Labyrinth | Tested; about 30 MB |
| `opengw` | Open Geometry Wars | Tested; about 74 MB of assets |
| `gunroar` | Gunroar | Tested; about 10 MB; requires `libglu1-mesa` |
| `ascentdx` | Ascent DX | Tested; private PortMaster ZIP and LÖVE 11.5 required |
| `dariusg` | Darius Gaiden | Tested; compatible private ROM and MAME 2003-Plus required |
| `uopoko` | Puzzle Uo Poko | Tested with the World ROM set and MAME 2003-Plus |
| `pinball` | Space Cadet Pinball | Tested, including portrait and sound; original game data required |
| `deadcells` | Dead Cells v1.2 | Installed on both devices; user reports it runs well; about 569 MiB; owned Steam Linux v1.2 data and a privately prepared ARM64/GLES package required |
| `wipeoutxl` | Wipeout XL / 2097 | Device-tested with PC data; original disc or extracted PC copy required |
| `neverball` | Neverball | Menu/level rendering checked; controller gameplay/audio unverified; see size options below |

The repository contains integration code and build recipes, not complete games,
ROMs, proprietary data or game artwork. See [Third-party notices](../THIRD_PARTY.md)
before redistributing built packages.

## Build and install

Set up the dashboard/SSH first using [Installation](INSTALL.md). On first setup,
create a private selection file; preserve it on upgrades:

```sh
private_dir=$(python3 tools/local_paths.py)
mkdir -p "$private_dir"
chmod 700 "$private_dir"
cp config/games.example.json "$private_dir/games.json"
chmod 600 "$private_dir/games.json"
```

Edit its `games` array to contain the wanted IDs, for example:

```json
{"version": 1, "games": ["ccleste", "hcl"]}
```

Build on the host with Docker:

```sh
docker build -t thinksmart-games-builder:debian13 -f tools/Dockerfile.games tools
python3 tools/build-games.py --config "$private_dir/games.json" --list
python3 tools/build-games.py --config "$private_dir/games.json" --arch arm64
```

The Games builder extends the Qt builder. Sources/checksums are pinned in
`app/data/games/build-catalogue.json`; downloads and binaries stay ignored.
Dead Cells uses the separately prepared package described under
[Private game data](#private-game-data).

Inspect installed device packages before adding runtimes. SDL2 games require
`libsdl2-2.0-0` and `libsdl2-mixer-2.0-0`. Simulate package changes first and
preserve working graphics/audio drivers:

```sh
apt-get -s --no-remove --no-upgrade --no-install-recommends install libsdl2-2.0-0 libsdl2-mixer-2.0-0
apt-get --no-remove --no-upgrade --no-install-recommends install libsdl2-2.0-0 libsdl2-mixer-2.0-0
```

Ascent DX additionally needs `love`; Gunroar needs `libglu1-mesa`. Install only
runtimes required by the selected games. Neverball needs `libsdl2-ttf-2.0-0`,
`libgl1`, `libpng16-16t64`, `libjpeg62-turbo` and `libvorbisfile3` in addition to
SDL2. Close active games/calls/casting, then
deploy from the host:

```sh
python3 tools/install-games.py --config "$private_dir/games.json" --ssh-wrapper ./tools/thinksmart-ssh
```

The installer checks binaries/dependencies and prints a rollback path. Reopen
Games to reload its catalogue. Omitted IDs disappear from the list; their files
and saves remain. Installation does not change module flags or page placement.
To add native games to an existing collection, build a selection containing only
the new IDs and pass `--add` to the installer. It preserves the existing catalogue,
shared helpers and other games, and backs up only the replaced selection. Shared
arcade-engine updates still require the complete selection.

## Controls and saves

In the launcher, use D-pad/left stick to select, **A** to play and **B** to go
back. Touch selection also works. Recently launched games appear first.
Connecting a paired controller can wake screen sleep and open Games when idle;
it does not power on a shut-down device or interrupt active media/calls.

| Game | Main controls |
| --- | --- |
| Celeste | D-pad/left stick moves; A jumps; B dashes; Start pauses |
| Hydra Castle | D-pad/left stick moves; A jumps; X attacks/selects; Start selects/pauses |
| OpenGW | Left stick moves; right stick aims/fires; shoulders/triggers use bombs; A confirms; Start pauses |
| Gunroar | Left stick/D-pad moves; A fires/selects; B fires lance; Start pauses; Back returns to title; choose Twin Stick for right-stick aiming |
| Ascent DX | D-pad/sticks move; A jumps/selects; B dashes; Start pauses |
| Arcade | D-pad/left stick moves; Back inserts a coin; Start starts; A/B/X act; Y pauses |
| Pinball | LT/LB left flipper; RT/RB right flipper; hold/release A for plunger; X new game; Start pause; D-pad nudge |
| Dead Cells | Use the in-game controller settings to view or change bindings |
| Wipeout | D-pad/left stick steers; A accelerates/selects; B uses a weapon; X discards it; Y changes view; LT/RT airbrake left/right; Start pauses |
| Neverball | Left stick tilts/selects; right stick or LB/RB rotates the camera; A confirms; B returns; Start pauses |

OpenGW's Settings offers Original/Wide/Wider portrait camera views. Arcade games
pause on controller disconnection; stick clicks are ignored. Pinball supports
using shoulders and triggers together. Shared exit shortcuts apply to all games.
In Wipeout, collect a weapon pickup and check for its HUD icon before pressing B.
LT/RT are the lower triggers; LB/RB are not assigned to the airbrakes.

Installed packages are under `/usr/local/share/thinksmart/games/`. Writable
profiles are normally in `~thinksmart/.local/share/ThinkSmart/Home/games/`:

- OpenGW: `opengw/controls.cfg` and `highscores.txt`.
- Gunroar: `gunroar/gr.prf` and `replay/`.
- Ascent DX: `ascentdx/love/ascent_dx/`.
- Pinball: `pinball/SpaceCadetPinball/imgui_pb.ini`.
- Dead Cells: `deadcells/save/`. Preserve this folder and its controller preferences
  when upgrading the prepared package.
- Arcade: `ID/mame2003-plus/` for supported settings/NVRAM; high-score persistence
  depends on the driver. Automatic large save states are disabled.
- Hydra Castle uses `~thinksmart/.hydracastlelabyrinth/`.
- Neverball: `neverball/neverballrc`, scores and replays. Initial controller
  bindings follow the connected SDL-mapped pad; existing preferences survive upgrades.

Preserve profiles on upgrades. Games run as the dashboard user, not root.

## Neverball size options

Add `neverball` to the private Games selection. Its optional `neverball` object
controls packaged assets, for example:

```json
{
  "version": 1,
  "games": ["neverball"],
  "neverball": {
    "textureScale": 0.5,
    "previewScale": 0.5,
    "music": ["track1.ogg"]
  }
}
```

Defaults are half-width/half-height textures and level previews, with no music.
Use `1` for either scale to keep its original resolution. Menu graphics, fonts,
sound effects and gameplay geometry retain their original quality. Both binaries
are stripped; level data is compressed in an upstream-supported archive. Neverputt
courses and authoring files are omitted. Rebuild and
install to change these choices; runtime settings cannot restore omitted assets.

Audition music in the [upstream soundtrack folder](https://github.com/Neverball/neverball/tree/neverball-1.6.0/data/bgm).
Select any of `title.ogg`, `inter.ogg`, or `track1.ogg` through `track6.ogg`, or
use `[]` for none. Only named files are installed. Each song plays where upstream
assigns it; scenes assigned an omitted song are silent. Track 1 takes about
0.88 MiB; all eight take about 7.6 MiB. Upstream originals stay unchanged on the host.

## Private game data

**Ascent DX:** supply the supported [PortMaster package](https://portmaster.games/port/?name=ascentdx)
as `portmaster-games/ascentdx.zip` inside the configured private directory. The
recipe checks its checksum. Its proprietary assets and PortMaster-specific
permission do not grant general redistribution rights.

**Arcade:** supply compatible `dariusg.zip` or `uopoko.zip`
under private `roms/`. Uo Poko's World set is packaged as `uopokow.zip`. The build
checks a ROM load against its pinned core; a matching filename is insufficient.
MAME 2003-Plus uses its classic non-commercial licence. ROMs are never downloaded
or exported. Check actual gameplay speed separately from build/ROM validation.

**Pinball:** supply `pinball/CADET.DAT` with `SOUND/` for Full Tilt, or
`PINBALL.DAT` with accompanying audio for Windows Space Cadet. Packaging normalises
names without changing originals and copies no original executables. Portrait
shows the table; landscape includes the score panel. Music defaults off; MIDI
music may require a SoundFont and extra memory. Original data stays private.

**Dead Cells v1.2:** the installed version uses owned Steam Linux v1.2 data with
an adapted ARM64/GLES engine and a controller compatibility adapter. The prepared
runtime takes about 569 MiB, with saves stored separately in the Games profile.
The launcher supports this package, while its build recipe and game data remain
private. The public Games builder currently has no Dead Cells recipe. Keep the
prepared engine, data and local runtime libraries together when upgrading, and
back up the save folder first. Compatibility with newer game versions, DLC and
existing desktop Steam saves has not been established.

**Wipeout XL / 2097:** put your own `.cue` and all its `.bin`/PCM `.wav` files in
`wipeoutxl/disc/` inside the configured private directory. Single-BIN and split-track
images are supported. Run `python3 tools/prepare-wipeout.py` to create a separate
`wipeoutxl/prepared/` copy containing the data track and every song as a 128 kbps
MP3. Originals remain untouched. Compressed music takes about 58 MB per hour;
the data track is typically about 86 MB. CHD/archive inputs must first be converted
to BIN/CUE on the host; do not copy the full image onto the device as well.

An extracted PC copy is also supported: use
`python3 tools/prepare-wipeout.py --pc-folder /path/to/your/game` with its `COMMON`,
`TRACKnn`, `PICS`, `SOUND`, `TEXTURES` and `Music` folders. This route needs host
FFmpeg and xorriso. It creates a data-only ISO, converts every soundtrack file to
128 kbps MP3, handles European title filenames and reduces the sound-effect bank
to fit the engine. Windows executables and duplicate raw music are omitted.

Build the [optional Wipeout builder](DEVELOPMENT.md#wipeout-xl--2097), then add
`wipeoutxl` to the private Games selection and follow the installation steps above.
It needs the SDL3 runtime (`libsdl3-0`); inspect/simulate package changes
before installing it and preserve the device's graphics drivers. Archives are
prepared on the host; the engine omits libarchive and online update checks. The game is
unavailable in Games until its engine and prepared data are present. Engine-only
upgrades preserve previously installed game data and writable saves.

Widescreen is enabled by default: it shows more scenery at the sides. Rendering
starts at console resolution, scaled to the display, with the original draw
distance and a 30 fps presentation cap. In the game's debug settings (`~` on a
keyboard), change Resolution to raise/lower the internal resolution; Auto follows
the display.
Preferences persist in `wipeoutxl/Psygnosis/WipeoutXL/wipeoutxl.ini` under the
Games profile directory. Memory cards are directly under that profile. Upstream
game/platform redistribution terms are unresolved; keep game data/music private
and review upstream terms before distributing binaries.

## Extending Games

Review [PortMaster's catalogue](https://portmaster.games/all-games/) and each
port's licence, assets and dependencies. ThinkSmart is not an officially supported
PortMaster device; do not run handheld launch scripts unchanged. Preserve the
Wayland/audio setup, exit shortcuts and writable profiles. Pin revisions and
checksums, build on the host, and test the menu, gameplay and real controller.
See [Development](DEVELOPMENT.md) for checks.

Our launcher/tools are MIT. HCL is GPL-2.0; OpenGW is GPL-3.0; Gunroar is
BSD-2-Clause with Boost-licensed SDL bindings; the Pinball engine is MIT with
separate original data. The pinned ccleste source has no explicit licence:
source availability alone does not permit public binary/asset redistribution.
Keep upstream notices and provenance with every package.
