# Development

The app uses C++17 and Qt 6.8 Quick under `app/`; audio helpers are in
`app/audio/`. Build on the host with Docker. Device credentials are not needed
for compilation or mocked tests. Read [Contributing](../CONTRIBUTING.md) first.

## Builders

Build the ARM64 application:

```sh
./tools/build-home.sh
```

The ARM64 script includes the Audiobooks and TV Archive local proxy adapters.
Pass `-DTHINKSMART_ENABLE_AUDIOBOOKS_PROXY=OFF` or
`-DTHINKSMART_ENABLE_TVARCHIVE_PROXY=OFF` to omit either one. The script
resets both flags on every build. Direct CMake builds default to OFF.
Only a configured module endpoint enables proxy traffic. Keep the matching
CMake cache alongside the ARM64 binary for [automatic setup](APPLIANCE.md).
Test both ON/OFF configurations when changing these adapters.
Optional audio, camera, chess and game builders are documented
in their module guides.

Build and run native tests in the same Qt builder:

```sh
docker run --rm --network none --user "$(id -u):$(id -g)" \
  --mount type=bind,src="$PWD",dst=/workspace --workdir /workspace \
  thinksmart-qt-builder:debian13 sh -ec '
    cmake -S app -B build/home-native -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build/home-native --parallel 4
    QT_QPA_PLATFORM=offscreen QSG_RHI_BACKEND=software QT_QUICK_BACKEND=software \
      QT_QUICK_CONTROLS_STYLE=Basic ctest --test-dir build/home-native --output-on-failure
  '
```

For a focused run, add `-R 'test-name'` to `ctest`. Inside the builder, run
`build/home-native/home-ui-tests -functions` to list UI cases, then pass selected
names to that executable. Use the same offscreen/software environment.

## Choose checks for the change

| Area | Main checks |
| --- | --- |
| Module registration, settings and placement | `layout-tests`, relevant module tests and `home-ui-tests` |
| Voice, wake and audio ownership | Mocked Realtime/Live and wake cases in `home-ui-tests` |
| Memory, notes, routines and schedules | `memory-tests`, `recent-context-tests`, `personal-tests` and relevant UI cases |
| Music and video libraries | `library-tests` and relevant UI cases |
| Radio and weather | `weather-radio-tests` and relevant UI cases |
| Energy | `vrm-tests` |
| News, Markets, Recipes | `news-tests`, `markets-tests`, `recipes-tests` and relevant UI cases |
| Audiobooks and TV Archive | `audiobooks-tests`, `tvarchive-tests`; proxy ON/OFF checks when applicable |
| IPTV and chess | `iptv-tests`, `chess-tests` and relevant UI cases |
| Calls | `calls-tests`, `layout-tests`, Calls UI cases and `python3 tools/test-calls-firewall.py` |
| Screen Cast | `cast-tests`, `layout-tests`, Cast UI cases and `python3 tools/test-cast.py` |
| Cards | `cards-tests`, `layout-tests` and `cards*` in `home-ui-tests` |
| Games | `games-tests`, Games UI cases and `python3 tools/test-games.py` in the Games builder |
| Puzzles | Tests in the section below, plus relevant touch UI cases |
| Wi-Fi and keyboard | `network-tests`, Wi-Fi UI cases; `thinksmart-keyboard-check` for a device probe |
| Display and screen-awake controls | `display-tests` and relevant puzzle/voice UI cases |
| Git/export or cleanup tools | `tools/test-git.py`, `tools/test-public.py`, `tools/test-clean-host.py` |
| On-demand Archive proxy | `python3 tools/test-appliance.py` |

Tests use local fixtures and temporary storage. Keep voice tests mocked: no paid
sessions or real microphone/camera capture. Check disabled-module inactivity,
cancellation, persistence and failure recovery where affected. Shared audio
ownership changes also need the voice, Calls, Cast and Games handoff checks.
UI changes need both orientations, multiple themes and real pointer events.

Headless checks do not establish physical graphics, audio, controller or network
behaviour. Report device checks separately. Game builds run their included engine
regressions; check the initial menu as well as gameplay on a real controller.
Keep ROMs, purchased assets and resulting captures private. Development probes
must not be installed or used as performance measurements.

### Wipeout XL / 2097

The optional SDL3 builder extends the existing Games builder. It uses the pinned
upstream GLES 3 renderer on Linux; no device driver replacement is required.

```sh
docker build -t thinksmart-wipeout-builder:debian13 -f tools/Dockerfile.wipeout tools
python3 tools/build-games.py --config "$(python3 tools/local_paths.py)/games.json" --arch arm64
python3 tools/test-games.py
```

Select `wipeoutxl` in that private config. The engine can be built without disc
data; [private asset preparation](GAMES.md#private-game-data) makes it playable.
Conversion tests use generated audio/data fixtures and need host FFmpeg/ffprobe.
Run `games-tests` and the Games UI cases after changing launcher integration.
Check widescreen rendering, soundtrack playback, frame pacing, saves, controller
input and the shared exit shortcuts on hardware with the user's own disc.

## Ext4 recovery

Use this only for the matching postmarketOS 3.7.2 initramfs with ext4 root
at `/dev/mapper/system2`. The tool refuses other input hashes. Current generic
images have [their own recovery mechanism](INSTALL.md#power-loss-recovery).
Keep an untouched copy of the device's original `/boot/initramfs` and a
verified USB recovery path. Place a working copy at `build/resilience/initramfs`.

```sh
python3 tools/test-ext4-recovery.py
docker run --rm --network none --user "$(id -u):$(id -g)" \
  --mount type=bind,src="$PWD/tools",dst=/tools,readonly \
  --mount type=bind,src="$PWD/build/resilience",dst=/out --workdir /out \
  thinksmart-camera-builder:debian13 \
  python3 /tools/prepare-ext4-recovery.py initramfs initramfs.recovery
```

The host tests require e2fsprogs. The [camera builder](CALLS.md#optional-cd-18781y-camera-stack)
provides Python and Bash. This produces a local boot file only. Compare the
archives and verify only `init_functions.sh` changed. Check the original
hash again on the target, keep the old file and replace the initramfs
atomically on the mounted boot filesystem. Sync and verify the installed
hash before reboot. Leave the kernel, DTB and boot selection unchanged.
Check `dmesg | grep 'thinksmart: checking ext4 root'` and confirm SSH and the
dashboard work before repeating on another unit. To roll back, restore the
saved initramfs and original mount options, sync and reboot. Failure before
SSH starts may require physical recovery.

## Puzzles and question data

Run `puzzles-tests`, `game2048-tests`, `wordguess-tests`, `wordgames-tests`,
`wordfall-tests` or `twentyquestions-tests` as appropriate. Select related
`puzzles*` cases from `home-ui-tests` for touch and orientation checks.

Question-bank checks require no download:

```sh
python3 tools/build-twenty-questions.py --check
python3 tools/test-twenty-questions.py
```

Edit curated questions under `app/questions/`, regenerate with
`tools/build-twenty-questions.py`, and retain source/licence details. Changed
answers need new stable IDs. Checks cover source references, mathematical answers,
visual rules and save migration; they do not replace editorial review.
See [question sources](../app/questions/SOURCE).

To rebuild spelling/crossword data on the host:

1. Check out ESDB/SCOWL revision
   `1e5b7d3a72f47a71da5d28686c1dd4b397178485` from
   [en-wl/wordlist](https://github.com/en-wl/wordlist) into `build/wordlists-upstream`.
2. In the Qt builder, run `make -C build/wordlists-upstream`, then
   `python3 tools/build-wordlists.py --source build/wordlists-upstream`.
3. For crossword/synonym packs, prepare `build/wordnet-source` with the official
   [WordNet 3.0 database](https://wordnetcode.princeton.edu/3.0/WNdb-3.0.tar.gz),
   extracted `data.*`, `index.sense` and original `LICENSE`. The
   [source distribution](https://wordnetcode.princeton.edu/3.0/WordNet-3.0.tar.gz)
   includes the licence. Run:

   ```sh
   python3 tools/build-word-games.py --scowl build/wordlists-upstream --wordnet build/wordnet-source
   ```

Generators verify pinned inputs. Keep the notices and manifests in
`app/wordlists/` and `app/wordlists/games/`. Preserve existing answer ordering,
pack IDs and layouts; changing them requires a new version and save-compatibility
plan. Full dictionaries remain host-only.

After vocabulary or Codeword clue changes, run `python3 tools/check-codewords.py`
to verify that every existing board still has one solution.

## Public screenshots

Render the real UI with demonstration data:

```sh
./tools/render-screenshots.sh
THINKSMART_PUBLIC_SCREENSHOT_SET=recipes,markets,chess ./tools/render-screenshots.sh
```

Use Xvfb/OpenGL for the GPU orb or offscreen/software for its fallback. Review
PNGs before publishing and record their staged review as described in
[Git workflow](GIT-WORKFLOW.md). Do not include household data or server artwork.

## Host disk housekeeping

Reuse one current native and ARM64 build. Aim to retain less than 2 GiB of
disposable data; estimate large operations first and flag growth beyond 5 GiB.
Preview cleanup before applying it:

```sh
python3 tools/clean-host.py
python3 tools/clean-host.py --apply
python3 tools/clean-host.py --group training
python3 tools/clean-host.py --group downloads
python3 tools/clean-host.py --group firmware-work
```

Inspect active jobs and mounts. Preserve credentials, original recordings, final
models, purchased assets, calibration and device backups. Verify compressed
firmware against the raw image before removing redundant copies. Never delete a
mounted chroot. If cleanup finds local Git edits, preserve the path with
`--keep PATH` until those edits are reviewed. Training remains opt-in.

For commits and distributable source archives, use [Git workflow](GIT-WORKFLOW.md).
