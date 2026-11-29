# Development

The application is C++17/Qt 6.8 Quick under `app/`, with QML views and a small
procedural shader. Audio helpers are under `app/audio/`. No device credentials
are needed to compile or run the mocked UI/protocol tests.

## Builders

```sh
./tools/build-home.sh
```

The base Dockerfile supplies Debian's ARM64 cross compiler; Dockerfile.qt adds
Qt and libmpv. Runtime drivers remain on the device. Optional audio/chess builders
are separate scripts and assets stay under ignored `build/`.

For native tests, using the same builder:

```sh
docker run --rm --network none --user "$(id -u):$(id -g)" \
  --mount type=bind,src="$PWD",dst=/workspace \
  thinksmart-qt-builder:debian13 sh -ec '
    cmake -S app -B build/home-native -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build/home-native --parallel 4
    QT_QPA_PLATFORM=offscreen QSG_RHI_BACKEND=software QT_QUICK_BACKEND=software \
      QT_QUICK_CONTROLS_STYLE=Basic ctest --test-dir build/home-native --output-on-failure
  '
```

Focused tests can be selected by QtTest function name, for example:

```sh
build/home-native/home-ui-tests moduleProfiles \
  deviceConfigurationChangesLocationAndRejectsInvalidFlags \
  dashboardPagesButtonsSwipesAndAppReturn \
  voiceSessionStreamsInterruptsAndDisables liveManagedToolsAndFullDuplex
```

Module creation and third-party contribution are covered in
[MODULE-DEVELOPMENT.md](MODULE-DEVELOPMENT.md). Stream compatibility and
measured decoder limitations are in [VIDEO-COMPATIBILITY.md](VIDEO-COMPATIBILITY.md).

`markets-tests` covers quote/session normalization, rolling crypto comparisons,
atomic watchlists, one-shot crossing alerts, replay/stale suppression, free-feed
backoff and disabled-module inactivity. Markets UI and both voice tool paths use
local fixtures in `home-ui-tests`. See [MARKETS.md](MARKETS.md).

`personal-tests` covers atomic personal-data edits, theme validation/undo,
schedule persistence, missed events, weekday/DST handling and allowed actions.
The UI tests exercise notes, touch deletion, scheduler execution and dictation
through local mock Realtime/Live servers. They create no paid sessions.

`network-tests` runs against an isolated D-Bus NetworkManager mock. The Wi-Fi UI
test uses synthetic access points and actual Qt Virtual Keyboard key taps in
both orientations. `thinksmart-keyboard-check` is a short standalone device
probe: a synthetic field and one programmatic keypress, with no Wi-Fi or voice
activity. The builder creates a user entry for the supplied `BUILDER_UID`/GID so
the private D-Bus test daemon can authenticate the normal unprivileged test user.

Run those inside the builder with the same offscreen environment. Voice tests
use a loopback mock WebSocket, dummy credentials and fake audio processes; they
do not contact OpenAI or capture a microphone. Public tests generate silent WAV
fixtures instead of relying on the developer's voice-preview collection.

## Host disk housekeeping

Keep one current native and ARM64 build, final trained models, original inputs
and verified compressed recovery images. Build outputs do not belong in Git.
Estimate peak space before firmware/training jobs and clean intermediates when
validation finishes. Aim for less than 2 GiB of disposable data between tasks;
report exceptions before exceeding 5 GiB. Do not duplicate backups of caches.

```sh
python3 tools/clean-host.py                  # dry run: obsolete build caches
python3 tools/clean-host.py --apply
python3 tools/clean-host.py --group training # opt-in: datasets and training venvs
python3 tools/clean-host.py --group downloads
python3 tools/clean-host.py --group firmware-work
```

Inspect active jobs first. The tool refuses symlinks, tracked files and mounted
trees. Root-owned firmware chroots need administrative cleanup through a scoped
builder container or administrator; never delete mounted chroots. Firmware
images, calibration, credentials, final models, original recordings, purchased
game assets and device backup archives are not cleanup candidates. Verify a
compressed image by decompressed hash before removing its redundant raw copy.
Training environments and generated datasets can be recreated from retained
scripts/package receipts; training itself remains opt-in. Run
`python3 tools/test-clean-host.py` when changing these boundaries.

If a cache contains local Git edits, cleanup stops. Preserve it with
`--keep PATH` while reviewing or committing those edits; do not force-delete it.

## Public screenshots

`capturePublicScreenshots` renders the real UI with synthetic London weather,
energy readings, news fixtures, example recipes and synthetic market prices.
It starts no cloud conversation. Render with
Xvfb/OpenGL for the GPU orb, or offscreen/software for the Canvas fallback:

```sh
./tools/render-screenshots.sh
# Refresh only selected images:
THINKSMART_PUBLIC_SCREENSHOT_SET=recipes,markets,chess ./tools/render-screenshots.sh
```

Review the generated PNGs before publishing; use no real household data, server
artwork, account identifiers or microphone recordings.

## Git workflow and public snapshots

Develop and commit in the clean public checkout. Keep machine configuration and
personal prompts in the separately configured private directory. Install the
commit/push checks once with `python3 tools/check-git.py --install-hooks`, then
use ordinary `git add`, `git commit` and `git push`. Independent unfinished
features belong on separate branches/worktrees. See [Git workflow](GIT-WORKFLOW.md).

For a distributable source archive:

```sh
python3 tools/export-public.py --output build/public/thinksmart-home
python3 tools/check-public.py build/public/thinksmart-home
```

The exporter uses an explicit source/tool/document allowlist and creates a clean
snapshot. It excludes private data, build/firmware images, historical personal
docs, recordings, preview collections, model weights and Git history. It does
not publish anything. The check scans the actual export, validates linked local
documentation/assets and flags credentials or forbidden file types/locations.

Publish only reviewed public source. The Git hooks export and check staged and
outgoing contents automatically. Keep imported licence notices
and source provenance. Root MIT licensing applies to our original work; see
[THIRD_PARTY.md](../THIRD_PARTY.md) before distributing linked binaries.

News source presets and one/two-column preferences are covered by `news-tests`;
`newsColumnSettingsEditor` and `newsPanelsReaderAndReplies` in `home-ui-tests`
cover the editor, orientation, article reader, HN replies and vertical scrolling.
See [News configuration](NEWS.md).

`audiobooks-tests` uses a local HTTP fixture and playback event signals to check
chapter-aware resume, failed loads, EOF-only advancement, cancellation, discovery
caching and disabled-module inactivity. Audiobook UI and both speech protocols
have mocked tests in home-ui-tests; no book audio or paid calls are used.

`THINKSMART_ENABLE_AUDIOBOOKS_PROXY` is a CMake option, OFF by default. The
optional adapter works with a separately installed local HTTP proxy such as
WARP; no vendor software or registration data is shipped. Configure with
`-DTHINKSMART_ENABLE_AUDIOBOOKS_PROXY=ON` to include it. The build-home script
forwards additional CMake arguments and explicitly resets this option to OFF
unless overridden, even when reusing an existing build cache.

Run `audiobooks-tests` in both configurations when changing proxy support. OFF
checks that the environment setting has no effect. ON checks module-specific
routing of Archive artwork, discovery and unrelated requests staying direct,
invalid settings and proxy failure without direct fallback. Both configurations
also check the bundled 100-link list survives a failed update. The app,
audiobook tests and UI/voice mocks receive the
same compile definition. TLS verification remains enabled in either build.

`tvarchive-tests` checks derivative selection, stable IDs, season ordering, unsafe
paths, persistence, failed resumes, EOF-only advancement, autoplay, random scope,
cache failures and disabled-module inactivity. `tvArchiveBrowserAndProgressControls`
and `tvArchiveVoiceTools` in home-ui-tests cover both orientations and mocked
Realtime/Live integration. Tests use synthetic metadata and no TV streams.

`THINKSMART_ENABLE_TVARCHIVE_PROXY` is separately OFF by default. Test ON and OFF
when editing this adapter. The proxy tests check invalid configuration and failure
without direct fallback; unrelated networking must remain direct. Existing
Audiobooks proxy tests also cover the shared loopback proxy validator.

Weather location lookup uses local HTTP fixtures in `weather-radio-tests`, including
location persistence, separate caches, cancellation of an old forecast and local
sunrise/sunset times. `weatherIconsLocationAndSolarLayout` in `home-ui-tests`
checks WMO/day-night icon states, the location picker and card bounds in both
orientations. Set `THINKSMART_WEATHER_SCREENSHOTS` to an output directory to render
its synthetic forecast screens. No live geocoding or voice calls are used.

`python3 tools/test-appliance.py` checks the optional on-demand Archive proxy's
readiness handling and systemd socket forwarding against a local echo fixture.
It also checks that an open connection survives the idle timeout and that the
forwarder exits and can be activated again after clients disconnect. No vendor
client, microphone or external service is used. See [appliance setup](APPLIANCE.md).

Recipe storage/generation tests: `recipes-tests`; reader/task-list/settings checks:
`recipesReaderHistorySettingsAndTouchTasks`; mocked Realtime/Live tools:
`recipesVoiceTools`. See [Recipes](RECIPES.md) for files, API behaviour and adaptation.

`layout-tests` covers guided application placement/removal, shared Music providers,
full pages, capacity limits and atomic drafts. `layoutEditorDraftAndApply`,
`applicationWidgetsAndTemporaryViews` and `applicationOpenVoiceTools` cover the
new flow, News/Notes/Chess launcher cards and expanded views in both orientations.
The app-opening voice tests use local Realtime/Live mocks, verify disabled apps
are absent/rejected, preserve the layout and allow acknowledgement after navigation.

`library-tests` covers Navidrome authentication/queues and Jellyfin playback, plus
private connection edits, account-to-token login, cancellation and preserving
the other server configuration. `mediaConnectionSettingsEditor` in `home-ui-tests`
checks masked fields, cancellation, validation and keyboard-sized layouts in both
orientations. All use local fixtures, with no real server credentials.

Music browsing: `navidromeLazyLoadingFiltersAndSearch` in `library-tests` covers
append-only album/search paging, genre and year-range parameters, album return,
end-of-list and failed loads with private cached entries. `musicLibraryCompactBrowsing`
in `home-ui-tests` checks both orientations, stable scrolling, compact controls,
genre/decade selection, album Back navigation and search submission using local fixtures.

Music queues: `musicQueuePersistsReplaysAndClears` in `library-tests` checks
append-only selections, duplicates, browsing independence, completion versus
manual navigation, stale completion events, account separation, private atomic
persistence and failed clears. `musicQueueControls` in `home-ui-tests` exercises
track/album enqueue, automatic startup/radio handoff, append without restarting
active music, the Queue tab, bottom transport, replay and clear in both
orientations. A dummy media process is used, with no speaker or cloud calls.

`vrm-tests` also checks widget freshness with current battery/solar and retired
AC readings, old or unknown battery timestamps, and solar-only fallback. These
cache fixtures enter no network event loop and do not contact VRM.
The same suite uses loopback DNS and HTTPS fixtures for stalled-request recovery,
fresh A/AAAA queries, alternate IPv4/IPv6 addresses, rotating bounded candidate
lists, DNS TTL expiry, backoff/reset, account discovery, rate-limit/auth errors,
certificate hostname validation, oversized replies and cancellation when disabled.
It generates a temporary localhost certificate/key with OpenSSL; no real token,
external DNS or cloud API is used. Keep these tests inside the Docker builder.

`musicAgentSearchSelectionAndCancellation` in `library-tests` covers bounded
artist/album/song discovery, typed IDs, queue replacement versus append, genre
filtering, malformed IDs, network failures and cancelled lookups preserving the
queue. `musicVoiceTools` exercises Realtime, Live delegation and legacy Realtime
audio handoff through mock WebSockets and a dummy player. It also checks that
ending a conversation discards a late playback result. `moduleSpeechSchemas`
and `layout-tests` verify disabled-module tools and prompt filtering. No paid
speech calls or real microphone tests are used.

`voiceDismissal` covers explicit dismissal, false activation, dialogue no longer
addressed to Sheila and clear conversation completion through both Realtime/Live
mock protocols. `liveSilenceDoesNotHoldMediaOrIdleSession` now exercises both
providers and checks the actual eight-second quiet cutoff and return to local
wake listening, including silent Live output packets. No cloud calls are made.

`memory-tests` covers bounded UTF-8 Markdown persistence, exact patches, external
SSH edits, malformed-file preservation, confirmed reset scope, locking, private
permissions, symlinks, credential-pattern rejection and disabled-module gating.
`memoryVoiceTools` tests both mock voice protocols across successive sessions:
save/patch, load the next wake, reject an unconfirmed reset, clear, then verify
the next session excludes the erased fact. `assistantMemoryResetButton` covers
cancel/confirm in both orientations with local temporary files.

`keyword-worker-test` (the native `app/audio` build) exercises the production
keyword thread using a fake detector and synthetic PCM: pausing during inference,
discarding queued and in-flight positives, resetting partial/model state before
fresh resume, and repeated connection/end cycles. It opens no microphone or
network. `sharedWakeSurvivesMediaAndConversations` covers both Realtime and Live
with a dummy audio worker: microphone levels persist while wake status is paused,
late keyword events cannot cancel a reply, and local wake resumes after stop.
Existing turn-detection, dismissal and quiet-timeout mocks cover normal voice
interruptions and automatic endings.

`recent-context-tests` checks monotonic 15-minute expiry (reads never refresh it),
two-exchange/UTF-8/JSON limits, delayed transcription pairing, cancelled and
incomplete replies, discarded sessions, reset and fresh-process state.
`recentConversationContext` uses both mocked voice APIs, switches models between
sessions, and checks that only two exchanges carry forward. It covers separately
configured Realtime ASR, false-activation/dictation exclusion, partial replies,
voice/native and touch reset, and disabling context without requesting ASR.

`live11SelectionConfigurationAndVoice` checks removal of the old model choice,
legacy selected-model/voice migration, per-model voice retention and interpreting
an old private config without rewriting credentials. Live protocol, memory,
recent-context, wake and tool tests now exercise gpt-live-1.1 and assert that the
selected model ID reaches session.start. API probes accept only the supported
Live 1.1 ID; they remain opt-in paid checks and are not invoked during tests.

## Calling module

See [CALLS.md](CALLS.md) for the pinned backend and optional camera builds.
Run `calls-tests`, `layout-tests`, the `callsModuleNativePage`, `callsContactAndSettingsDialogsAreThemedAndTouchSized`,
`callsOwnMicrophoneAndRestoreWake`, `callsCompactSelectionUsesOneCallButtonAndReturnsFromFullscreen`,
`callsLocalPreviewRendersAndStopsWhenLeaving` and `callsVideoActuallyRendersBackendPixels` UI tests and
`python3 tools/test-calls-firewall.py` for changes here. Shared voice ownership
changes also need the mocked Realtime/Live and wake-word tests. Generated media
can test the peer video path without opening cameras or microphones; verify
real capture and audio handover separately with authorisation.

## Screen Cast

See [MIRACAST.md](MIRACAST.md). Run `python3 tools/test-cast.py`, `cast-tests`,
`layout-tests`, `castNativePageAndFullscreen` and `castOwnsAudioAndRestoresWake`.
Changes to shared audio ownership also need the mocked Realtime/Live and Calls
checks. Offline tests must never take a real Wi-Fi interface offline; keep the
network lease/recovery tests separate from user-authorised phone casting.

## Games

See [GAMES.md](GAMES.md). Run `games-tests`, `layout-tests`, mocked voice/Live
checks, and the `gamesNativePageAndControllerDialog` and
`gamesOwnAudioAndRestoreWake` UI cases. These use a local sleeping process,
no controller discovery, paid API, or microphone. Hardware tests must separately
check pairing, mappings, fullscreen graphics/audio, exit and saved progress.
Optional game sources, downloaded mappings and built binaries remain ignored.

OpenGW integration checks also cover a writable asset/profile directory and
persistent settings, plus scrolling to the third game in both orientations.
The game build runs its numeric boundary regression. Test the actual ARM
executable with dummy SDL devices and `--self-test` (QEMU is available in the
builder), then check real rendering separately. The OpenGW fork's self-test
covers controller layout, audio initialisation, high scores, pause/settings and
simulation. The camera regression also checks legacy profile migration, saved
Original/Wide/Wider choices through both main/pause menus, controller adjustment,
invalid values, failed-save rollback and actual world-view distances without
changing camera tracking. Check the rendered view and menu legibility in both
orientations separately. Never treat headless checks as proof of hardware rendering.
The camera test also checks that landscape and square views ignore the saved
zoom and that portrait uses it after a resize. The bomb regression injects
LB/RB and LT/RT with both stick layouts into real player simulation, checks
consumption and blast creation, cooldown and empty stock, and poisons a previous
cooldown before new-game initialisation. It fails without the cooldown reset.

Check gamepad input from the initial menu as well as during gameplay. Automated
gameplay can bypass controller-initialisation bugs in menu-only paths. OpenGW’s
menu-controller regression opens New Game through SDL virtual-controller button
events before gameplay polls a stick.

Gunroar builds run `app/games/tests/gunroar-pad-test.c` with a virtual SDL pad:
initial-menu A, movement, twin-stick aiming, pause/back, deadzone, disconnect and
reconnect. `games-tests` checks both new IDs use writable profiles, save files
survive replay, and untrusted catalogue arguments are ignored. Hardware render
checks can use the optional `render-probe.c` LD_PRELOAD helper with
`THINKSMART_GAME_PROBE_DIR` pointing to a private temporary directory; it creates
a virtual pad, captures frames and exits after 300 frames (600 for the optional arcade coin/start/input probe). Never ship the probe
or generated game screenshots as a dashboard asset. An Xvfb server without a
window manager may clip SDL fullscreen windows; verify actual Wayland rendering
on the device separately from host build/input tests.

MAME launch wrappers are checked by `python3 tools/test-games.py` inside the
builder: fixed curated system, ignored caller arguments, trusted engine/ROM
paths and a preserved working directory. `games-tests` covers missing engine,
core and ROM files, plus writable profiles and controller launch guards.
Build/run `app/games/tests/arcade-player-test.cpp` against SDL2 in the Games
builder for virtual-pad coin/start/fire, pause, disconnect/reconnect, pixel
format rejection and normal emulated CPU clock checks. Stick-click regressions
check that L3/R3 never reach the core, while movement/fire still work.

`tools/build-mame.py` loads each packaged ROM and executes one frame through
the actual MAME 2003-Plus core under QEMU for ARM64 builds. This is a compatibility
check, not a performance measurement. The player has development-only
`--bench-frames N` (headless, no audio) and `--render-frames N` modes. These send
synthetic coin/start/fire input; a later Start pulse allows for longer boot
sequences. Use private profiles, verify a capture actually shows gameplay, and
include time after boot in benchmarks. `THINKSMART_GAME_PROBE_DIR` captures
selected frames; `THINKSMART_ARCADE_MUTE=1` avoids speaker output during rendering
checks. The dashboard's fixed wrappers never forward those test arguments.

Test on the physical device with no active game/call/cast/conversation. Check
Wayland presentation, rotated picture orientation, coin/start/fire mappings,
sound and SIGTERM saving config/NVRAM. Synthetic or virtual input does not replace
physical controller verification. Keep captures and all ROMs private, and do not
open the microphone for emulator tests. No emulator binary or game artwork
belongs in public dashboard assets.

Games navigation regressions cover saved last-played order after launch (and no
history write on denied audio handoff), active-page/controller-only helper
lifetime, neutral input after transitions, press edges, held-direction repeat,
disconnect and dialog suppression. `gamesControllerBrowsesLaunchesAndRespectsDialogs`
exercises actual QML selection, scrolling, launch guards, sorting after return,
controller setup and global settings popups with local stub games. No actual
game, microphone or paid API is required for those checks.

Run `gamesControllerBrowsesLaunchesAndRespectsDialogs` separately: its test
entry point enables Qt Virtual Keyboard, matching the device, and feeds the
controller state through JSON conversion. A hidden InputPanel can keep the
shared Overlay visible; only visible overlay children should suppress Games
navigation. The regression covers both this hidden-keyboard case and genuinely
visible controller/settings dialogs.

Pinball tests include `pinball-layout-test.cpp` (portrait source cropping without
losing the table, fit/aspect/rotation), `tools/test-games.py` (private-data
normalisation, executable/symlink exclusion and fixed launcher arguments), and
`games-tests` (both original DAT formats and isolated writable settings).
`pinball-probe.c` is an optional native-only LD_PRELOAD helper: with
`THINKSMART_PINBALL_PROBE` pointing to a private capture folder, it creates a
virtual controller, drives new-game/plunger/flippers, captures frames and exits.
`THINKSMART_PINBALL_PORTRAIT=1` forces an 800×1280 test window; otherwise 1280×800.
Use Xvfb large enough for either window and the packaged engine beside its DAT
files, with `-table=cadet -fullscreen -noaudio -quick` for a muted local check.
The probe must never be installed or used for performance measurements. Keep
all resulting game artwork/captures private. Check actual gameplay and sound
on the device independently.

`pinball-flippers-test.cpp` covers analog trigger hysteresis, mixed trigger/shoulder
holds in both orders, independent sides, multiple controllers, disconnect, focus
loss and UI capture. The engine routes these inputs through one aggregation
helper so one release cannot cancel another held control. The optional probe
initialises virtual trigger axes at rest and exercises overlapping holds.

`puzzles-tests` checks disabled inactivity, touch entry, pencil toggling,
undo/redo, separate saves and damaged-save recovery.
`home-ui-tests puzzlesTouchAndLayout` checks real number-pad/board taps, new-game
confirmation and landscape/portrait placement with local puzzle engines.
Puzzle tests also cover the persisted screen-awake preference, scoped activation,
disabled-module inactivity and on/off restoration after recreating the client.
`puzzlesScreenAwakePreferenceRestoresWithoutBlockingManualSleep` exercises the
lock icon, picker/re-entry and manual screen-off/wake through the real QML bindings.

`game2048-tests` checks all four directions, one merge per tile per turn, exact
undo/redo and restart persistence, blocked moves, wins/game-over and damaged-save
recovery. Puzzle tests also check the saved last-played ordering and migration
from the prior last-game field. The focused display inhibitor test checks that
auto dim/sleep pauses without changing timers or blocking manual screen-off.

Net is covered by `puzzles-tests netRotationsLocksAndResume` and
`home-ui-tests puzzlesNetTouchAndLayout`: rotations/inverse turns, locked-tile
protection, touch-and-hold without an extra turn, undo/redo, independent
resume/last-played ordering, wrapping generation and both orientations.

`wordguess-tests` checks the pinned vocabulary, duplicate-letter feedback, invalid
and repeated guesses, wins/losses, drafts and result persistence, old-mode migration,
letter/position hints with repeated letters, exhausted hints, disabled inactivity and
preserved malformed saves. `home-ui-tests puzzlesWordGuessTouchAndLayout` checks touch keys,
New confirmation, Hint without spending a guess, recency and keyboard bounds in both
orientations. Word data is generated with `tools/build-wordlists.py`; see [Puzzles](PUZZLES.md).


`wordgames-tests` checks connected crossword layouts without stray word runs, letter
limits and bonus words, Codeword propagation/givens/undo/hints, independent saved
progress, malformed-file preservation, disabled inactivity and one-count synonym
answers. `home-ui-tests puzzlesNewWordGamesTouchAndLayout` covers all three new
games through real touch controls, both orientations, New confirmation, last-played
ordering and the temporary screen lock. Generate packs with `tools/build-word-games.py`;
full source dictionaries remain on the build host.


`wordfall-tests` covers letter/length scoring, exact gravity order, diagonal tracing,
English-frequency sampling (exhaustive probability checks without random tests),
wildcard probability/matching, zero-point scoring, old-save migration and
wildcard Undo/Retry/resume,
backtracking and tile-reuse limits, rejected words, Undo/Retry, saved games, independent
Normal/Endless/Titan modes, timer guards, top-out and malformed-save preservation. Timer
ticks are invoked directly in local tests; no timed gameplay or network is required.
`home-ui-tests puzzlesWordFallTouchAndLayout` checks real drag selection, score changes,
New/Retry controls, mode switching, pause and lock release in both orientations.
The existing word-game UI test checks the enlarged synonym definition under the word.
`puzzlesWordFallWildcardsTouchAndThemes` checks wildcard rendering, automatic word
resolution and touch submission/Undo in portrait/landscape with Spring and Dusk
themes. Wildcard matching reuses the existing dictionary buffer and scans its
matching prefix range, with one cached selection result; it does not build an
exponential list of substitutions or download another dictionary.


Word Fall gesture checks include noisy corner crossings in both diagonal directions,
off-centre horizontal/vertical starts, rapid strokes, direction changes, tap editing
and backtracking. `puzzlesWordFallDiagonalJitterAndTapEditing` routes actual pointer
events through QML in both orientations. Speed tests seed elapsed active time to
verify the ramp, persistence, pause and Retry without waiting for timed gameplay.

Titan regressions cover longest-word scoring (including wildcards), shorter words
without score accumulation, separate mode bests, legacy-save loading, Undo/Retry
and the absence of falling tiles. `puzzlesWordFallTitanAndModeGoals` tests the
third mode, letter-count preview and changing goal text in both orientations
and two themes.


### 20 Questions

`python3 tools/test-twenty-questions.py` checks deterministic generation, provenance,
choice uniqueness and independently solves all 108 logic questions and checks all 64 visual sequences. Run
`python3 tools/build-twenty-questions.py --check` after editing the generator or
editorial content. No download, external solver or cloud service is used.

Build and run `twentyquestions-tests` with the existing native Docker builder.
It covers exact twenty-question quotas, one-count answers/completion, scores,
separate practice bests, missed-question selection, exact save/resume, distinct-day
security, malformed-save preservation, private permissions, disabled inactivity
and Puzzles lifecycle. `home-ui-tests puzzlesTwentyQuestionsTouchThemesAndResume`
uses real pointer events through complete rounds in Spring/Dusk and both
orientations; it checks explanations, results, progress, practice confirmation,
picker re-entry and visible touch controls. Use THINKSMART_CAPTURE_DIR for private
synthetic preview images. Run existing puzzles/wordgames/wordfall tests when
changing their shared catalogue or build resources.

Question editing standards and actual source licences are recorded in
[app/questions/SOURCE](../app/questions/SOURCE). Automated checks do not replace
reviewing sentence meaning, grammar, distractors and teaching explanations.

Visual-sequence regressions verify two patterns per new round, graphical option
data/scoring, original-round compatibility, stable earlier answer sets and
rotation/count/shape/corner rules. The touch UI test also checks larger centred
labels without letter prefixes, hidden submitted choices, retained chosen-answer
text and correct-symbol feedback in both orientations/themes.

Sourced-logic checks cover 36 attributed textbook exercises, published-answer
references, dice enumeration and formal examples. New-round/practice selection
excludes all retired generated queue/deduction IDs. Version-1/2 save tests
cover replacing only unanswered retired items with a .before-sourced backup,
while preserving completed answers and scores. UI tests open the book-source
view in both orientations/themes and compare its displayed answer excerpt.
Full source books are host-only; selected CC BY 4.0 excerpts and document hashes
are in app/questions/sourced-logic.json. No automatic downloads on build/device.
