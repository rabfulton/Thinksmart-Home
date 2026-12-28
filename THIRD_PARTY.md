# Third-party code and assets

The root MIT licence applies to original ThinkSmart Home code and documentation.
It does not replace the licences of imported files, downloaded components,
drivers, models or linked libraries. Preserve their notices when redistributing.

## Included source and artwork

| Files | Upstream / terms | Included notice |
| --- | --- | --- |
| `app/third_party/libretro/` | Libretro API header from the pinned MAME 2003-Plus tree; MIT | [LICENSE](app/third_party/libretro/LICENSE), [SOURCE](app/third_party/libretro/SOURCE) |
| `app/wordlists/` | English word data generated from pinned ESDB/SCOWL, with sourced additions; upstream permissive permission notices | [LICENSE](app/wordlists/LICENSE), [SOURCE](app/wordlists/SOURCE) |
| `app/wordlists/games/` | Synonyms and definitions derived from Princeton WordNet 3.0; original WordNet licence. Crossword spellings retain the parent ESDB/SCOWL notice; generated layouts and game code are original MIT | [LICENSE](app/wordlists/games/LICENSE), [SOURCE](app/wordlists/games/SOURCE) |
| `app/questions/bank.json` | Selected definitions and synonym questions derived from the existing Princeton WordNet 3.0 pack retain the WordNet licence. Selected exercises/original-answer excerpts from Matthew J. Van Cleave and forall x: Calgary are CC BY 4.0 with attribution and adaptation notices. Original editorial, visual and retired compatibility material is MIT | [WordNet LICENSE](app/wordlists/games/LICENSE), [sources and policy](app/questions/SOURCE) |
| `app/third_party/puzzles/` | Simon Tatham’s Portable Puzzle Collection; pinned Solo/Keen/Net engines and shared C code; MIT | [LICENSE](app/third_party/puzzles/LICENSE), [SOURCE](app/third_party/puzzles/SOURCE) |
| `app/third_party/chess/` | Disservin chess-library 0.9.11; MIT | [LICENSE](app/third_party/chess/LICENSE), [SOURCE](app/third_party/chess/SOURCE) |
| `app/third_party/microfrontend/tensorflow/` | TensorFlow Lite Micro frontend, via pinned rhasspy/pymicro-features; Apache-2.0 | [LICENSE](app/third_party/microfrontend/LICENSE), [provenance](app/third_party/microfrontend/SOURCE.json); copyright headers retained |
| `app/third_party/microfrontend/kissfft/` | KissFFT; BSD-style licence | [LICENSE](app/third_party/microfrontend/kissfft/LICENSE) |
| `app/iptv-stations.json` | IPTV-org channel/stream metadata and links; CC0-1.0 | [IPTV-org](https://github.com/iptv-org/iptv), [API](https://github.com/iptv-org/api); no television content bundled |
| `app/assets/chess/` | Colin M. L. Burnett chess artwork; selected BSD-3-Clause terms | [LICENSE and source links](app/assets/chess/LICENSE) |

Word Fall letter sampling uses rounded letter-frequency statistics from
[English Letter Frequency Counts: Mayzner Revisited](https://www.norvig.com/mayzner.html)
by Peter Norvig, based on English Google Books word counts. The sampling
implementation is original project code.

## Dependencies fetched or installed separately

- **Optional games:** checksum-pinned build recipes download Hydra Castle Labyrinth
  (upstream GPL-2.0), ccleste (no explicit licence in the pinned repository;
  redistribution permission unresolved), and Full Tilt! Pinball (MIT engine,
  original game data supplied separately). No complete game source tree, executable or assets
  are included in this repository's public export. The installer preserves
  available notices and records the exact source revision. The SDL2 Hydra input
  patch retains GPL-2.0 terms; see its [provenance](app/games/patches/SOURCE).
  Its bundled xBRZ scaler retains GPL-3.0 terms and the upstream MAME linking
  exception; both scaler notices are kept in installed game packages.
  The virtual-controller regression is separate original MIT test code.
  See [GAMES.md](docs/GAMES.md).
- **Space Cadet Pinball:** the optional pinned FullTiltPinball-Native engine
  retains upstream MIT terms. Its portrait/controller patch keeps those notices;
  see [provenance](app/games/patches/pinball/SOURCE) and
  [licence](app/games/patches/pinball/LICENSE). Installed engine notices also
  retain the embedded [Dear ImGui MIT licence](app/games/patches/pinball/imgui/LICENSE).
  Our separate viewport helper, launcher, packaging and tests are MIT. Original
  table data/audio are user-supplied and excluded from the public repository.
- **OpenGW:** the optional SDL2 ARM port by Felipe Comparim, based on Peter
  Hirschberg’s Open Geometry Wars r42, retains GPL-3.0. The installer keeps its
  COPYING/LICENSE notices and LodePNG zlib attribution. Source is pinned in the
  Games build catalogue. Our numeric-initialisation/lookup, controller-startup,
  saved portrait camera view and bomb cooldown patches retain GPL-3.0;
  see its [provenance](app/games/patches/opengw/SOURCE). No game binary, complete
  source tree, artwork or audio is exported.
- **Gunroar:** optional Kenta Cho game via the pinned Cebion SDL2/D port;
  BSD-2-Clause, with Boost-1.0 SDL bindings. Its source patch retains the original
  terms; see [provenance](app/games/patches/gunroar/SOURCE) and
  [licence](app/games/patches/gunroar/LICENSE). The separate controller bridge,
  launcher and tests are original MIT code. Downloaded game source/assets are
  excluded from public exports.
- **Neverball:** optional checksum-pinned Neverball 1.6.0 source build under
  GPL-2.0-or-later, with upstream font/artwork exceptions. Packages retain
  `LICENSE.md`, author credits and all upstream `doc/legal/` notices. Archive
  support bundles zlib-licensed PhysicsFS, with its system copyright notice. Our compiler
  compatibility patch retains those GPL terms; see its
  [provenance](app/games/patches/neverball/SOURCE) and
  [licence](app/games/patches/neverball/LICENSE). Packaged game textures/previews
  can be resized and music omitted; original assets remain in the source archive.
  The separate launcher, packaging and tests are original MIT code. No game
  executable, complete upstream source, soundtrack or artwork is exported.
- **Ascent DX:** proprietary game by Apskeppet AB/Johan Peitz, with music/sound
  by Brent Houston. Only our MIT LÖVE adapter and build recipe are included.
  Users supply the PortMaster ZIP privately; its permission to distribute via
  PortMaster is not a general open-source licence. Game code, art, audio and
  PortMaster's permission correspondence are never exported. LÖVE is a
  separately installed zlib-licensed runtime, with its own dependency notices.
- **MAME 2003-Plus:** optional emulator core, pinned by revision/checksum in
  `app/data/games/mame.json`. It retains the classic MAME non-commercial licence,
  with individual upstream/backport notices; it is not MIT or GPL-2.0. Installed
  packages include `LICENSE.core.md` and exact source provenance. The Uo Poko
  World-set patch retains the emulator source's terms; see its
  [provenance](app/games/patches/mame2003/SOURCE) and
  [licence](app/games/patches/mame2003/LICENSE). ROM checksum metadata was checked
  against BSD-3-Clause official MAME source. Our separate SDL player, launchers,
  build tools and tests are original MIT code. No complete emulator source tree,
  binary, ROM content or game artwork is included in the public export.
- **SDL_GameControllerDB:** optional zlib-licensed controller mappings fetched
  and checksum-verified by `tools/build-games.py`; its licence is installed
  alongside the database. SDL2 and SDL2_mixer are system dependencies under
  their upstream zlib terms. Our launcher, build tools and input helper are MIT.

- **Wipeout XL / 2097:** optional pinned Yash-Singh1/wipeout-xl-rewrite engine,
  based on decompiled game code. No explicit overall redistribution licence was
  found in the pinned source; source availability does not establish permission
  to redistribute game/platform code or combined binaries. The Linux GLES and
  controller-save patches retain those terms; see their [provenance](app/games/patches/wipeout/SOURCE).
  Local packages retain upstream third-party notices, including Dear ImGui,
  miniaudio/stb, LZMA and the audio/movie decoders. SDL3 keeps its upstream zlib
  licence; this recipe disables libarchive and libcurl. The separate ThinkSmart launcher, build recipe,
  disc conversion tool and tests are original MIT code. Original disc assets,
  soundtracks, complete upstream source and binaries are excluded from exports.

- **MiracleCast:** optional Miracast receiver, pinned and checksum-verified by
  `tools/fetch-cast.py`, under LGPL-2.1-or-later. The installer retains its
  upstream COPYING notice. Our separate native Screen Cast module and supervised
  Wi-Fi recovery helper are MIT. The small configuration/friendly-name patch
  retains the upstream source's LGPL terms; see its
  [provenance](app/deploy/cast/SOURCE). No upstream receiver binary, Android app,
  Wi-Fi firmware or device credentials are included in the public export.
- **Baresip and libre 4.13.0:** optional SIP calling backend, fetched as
  checksum-pinned official source archives by `tools/fetch-calls.py`, under
  their BSD-3-Clause licences. The installer retains both upstream licence
  files. Our Qt/GStreamer frame bridge and calling UI are original MIT code.
  `app/calls/patches/baresip-venus.patch` modifies the pinned BSD source for the
  ThinkSmart's stateful V4L2 codecs; upstream copyright/licence notices remain
  intact. Our separate userspace control helper remains MIT; no kernel or
  firmware code is copied into it. See the patch's [source note](app/calls/patches/SOURCE).
  FFmpeg's system build includes H.264 support through libx264; a combined
  backend binary must follow the applicable FFmpeg/libx264 GPL terms as well
  as its other dependencies. Do not label the combined binary MIT-only.
- **Optional ext4 recovery:** the recovery shell fragment in
  `tools/prepare-ext4-recovery.py` adapts Andrea Mattera's
  [v0.6 repair logic](https://github.com/m0s4ik/thinksmart-view-debian/blob/v0.6/image/initramfs/10-thinksmart-fsck.sh)
  under [GPL-3.0-or-later](https://github.com/m0s4ik/thinksmart-view-debian/blob/v0.6/LICENSE).
  Boot archives are supplied locally and retain their components' licences.
- **Optional camera driver/device tree:** built from the pinned
  `m0s4ik/thinksmart-view-debian` and `msm8953-mainline/linux` sources, not
  vendored in this release. The S5KC505A driver retains Jetha Chan's and
  upstream contributors' GPL-2.0-only terms; the device-tree source retains
  its BSD-3-Clause terms. libcamera/GStreamer and their installed plugins keep
  their package licences. See [camera provenance](docs/CALLS.md).
- **Qt 6:** this project uses the system's Qt libraries. Observe the licences of
  the particular Qt modules/build being distributed; see [Qt licensing](https://doc.qt.io/qt-6/licensing.html).
- **Qt Virtual Keyboard:** the embedded keyboard uses this separately installed
  module under its GPLv3 or commercial terms; see the [module notices](https://doc.qt.io/qt-6.8/qtvirtualkeyboard-index.html#licenses-and-attributions).
  Our original QML keyboard style remains MIT. Preserve the installed module's
  notices and applicable source/distribution obligations when supplying binaries.
- **mpv/libmpv:** mpv defaults to GPL-2.0-or-later; an LGPL build is a separate
  build configuration with restrictions described in its [Copyright file](https://github.com/mpv-player/mpv/blob/master/Copyright).
  This application links libmpv. An MIT licence on our source does not make a
  combined executable linked to GPL libmpv MIT-only. The supplied Debian-based
  build uses the distribution package. Binary distributors must review that
  build and provide the source, notices and other materials its licences require.
- **Arasan and Fathom:** fetched at the revision pinned in
  `tools/build-chess-engine.sh`. The inspected Arasan source/network and Fathom
  have MIT notices; the installer retains their upstream `LICENSE` files.
- **Sherpa-ONNX and ONNX Runtime:** optional downloaded wake-word libraries. The
  fetcher verifies hashes and retains their Apache-2.0 and MIT licence files.
  Downloaded model archives retain their own notices and terms.
- **TensorFlow Lite:** optional runtime for a user-supplied streaming wake model;
  not bundled in this source release. Preserve its upstream terms if supplied.
- **Debian, labwc, PipeWire, WirePlumber, ALSA, BlueALSA, SpeexDSP and WebRTC audio
  processing:** installed/built separately under their respective upstream terms.
  System package copyright files are under `/usr/share/doc/<package>/copyright`.
- **Device firmware, bootloader tools, kernel and Mesa:** supplied by the device
  and upstream Debian/device projects. This release ships no firmware image or
  copied device calibration/identity. Upstream repositories retain their licences.

## Services and optional media

Weather attribution is shown in the UI (Open-Meteo, CC BY 4.0). News/feed content,
Radio Browser metadata, station streams and server artwork remain their owners'
content and are fetched at runtime. Follow the relevant services' terms.

Voice-preview recordings, personal wake recordings, personalised model weights
and demo firmware images are excluded from the public export. Users may install
their own appropriately licensed previews and models locally. The included PNG
screenshots are rendered from our UI with synthetic demonstration data. The
README hero, `docs/screenshots/thinksmart-home-hero.png`, is an AI-generated
product illustration using the demo assistant screenshot as a visual reference;
it is not a photograph or an exact screen capture. Lenovo and ThinkSmart names
and marks remain their owners' trademarks.

Useful upstream projects:
[ThinkSmart Debian](https://github.com/m0s4ik/thinksmart-view-debian),
[ThinkSmart device research](https://github.com/rickx/ubuntu-thinksmart),
[Sherpa-ONNX](https://github.com/k2-fsa/sherpa-onnx),
[microWakeWord](https://github.com/OHF-Voice/micro-wake-word).

Audiobooks use LibriVox API/podcast metadata and Internet Archive audio at runtime;
Top 100 discovery uses [bstjohn.net](https://www.bstjohn.net/audiobooks/) ranking
data. A compact factual index of 100 catalogue links, book/author names, genres,
approximate durations and source ranks is bundled for offline discovery, with
attribution in `app/data/audiobooks/SOURCE`. Website code/prose, download counts,
Guardian list tags, recordings and cover art are excluded. Remote material and
source metadata are not relicensed as our MIT code. See [Audiobooks](docs/AUDIOBOOKS.md).

Cloudflare WARP is an optional, separately installed network service, governed by
Cloudflare's terms. No WARP binaries, packages, source, registration state or
account data are distributed here. Our generic Audiobooks and TV Archive local-proxy adapters are
original MIT code, compiled out unless explicitly enabled.

TV Archive fetches file metadata and programmes from the user-selected Internet
Archive collection at runtime. No programmes, artwork or remote catalogue are
bundled or relicensed as our code. See [TV Archive](docs/TV-ARCHIVE.md).

Weather location search uses the [Open-Meteo Geocoding API](https://open-meteo.com/en/docs/geocoding-api), which credits GeoNames location data. No geocoding database is bundled; users select their own per-device location.

ThinkSmart Aquarium (`app/aquarium/`) adapts simulation, shader and procedural
soundscape code from [Digital Fish Tank](https://github.com/rabfulton/digital-fish-tank)
(MIT licence) for OpenGL ES 3.0 on ThinkSmart View hardware. Optional mesh assets
(`turtle.mesh`, `voyage_turtle.vmesh`) are prepared separately on the build host
and are not committed to this repository. See [Aquarium](docs/AQUARIUM.md).
