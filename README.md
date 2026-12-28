# ThinkSmart Home

A native Debian/Qt dashboard for the **Lenovo ThinkSmart View**: voice assistant,
radio, music, video, calls, weather, news, energy monitoring and games. Choose
which modules run and arrange their widgets or full-page views in either orientation.

![ThinkSmart View displaying the Sheila voice assistant on a kitchen counter, with icons for voice, media, news, weather and games](docs/screenshots/thinksmart-home-hero.png)

*AI-generated product illustration with a demo screen. Screenshots below use demonstration data.*

## Get started

You need a supported ThinkSmart View and an x86-64 Linux build host with Docker.
Follow the [manual installation guide](docs/MANUAL-INSTALL.md) to set it up
yourself. If the device still runs Lenovo firmware, start with the
[Debian setup](docs/INSTALL.md#1-establish-the-base-system).

To work with a coding agent, open this repository and use:

```text
Install ThinkSmart Home for my device. Read AGENTS.md, docs/INSTALL.md and
docs/CONFIGURATION.md. Inspect the device and ask for missing access details,
module choices and location. Build with Docker, preserve my settings and working
drivers, test the installation, and record configuration and rollback privately.
Do not flash firmware or start paid voice/microphone tests without my approval.
```

## Modules

| Module | What it does |
| --- | --- |
| [Assistant](docs/VOICE.md) | Realtime and GPT Live voice with local wake-word detection |
| [Aquarium](docs/AQUARIUM.md) | Living GLES 3 fish tanks with procedural soundscapes |
| [Audiobooks](docs/AUDIOBOOKS.md) | Discover LibriVox books and resume listening |
| [Bluetooth speaker](docs/MUSIC.md#bluetooth-speaker) | Play audio from a paired phone |
| [Calls](docs/CALLS.md) | Make private audio and video calls |
| [Cards](docs/CARDS.md) | Play six offline touchscreen games including FreeCell, Hearts and Cribbage |
| [Chess](docs/CHESS.md) | Play on a touch chessboard against a local engine |
| [Energy / Victron VRM](docs/ENERGY.md) | View battery, solar and power readings |
| [Games](docs/GAMES.md) | Launch games with a Bluetooth or USB controller |
| [IPTV](docs/IPTV.md) | Browse and save live internet TV channels |
| [Markets](docs/MARKETS.md) | Track prices, charts and alerts |
| [Music / Navidrome](docs/MUSIC.md) | Browse albums and queue songs from a music server |
| [News](docs/NEWS.md) | Read configurable feeds and Hacker News discussions |
| [Notes](docs/PERSONAL.md) | Save notes and manage routines, timers and schedules |
| [Puzzles](docs/PUZZLES.md) | Play offline number, word and logic games, including 20 Questions |
| [Radio](docs/RADIO.md) | Find stations worldwide and save favourites |
| [Recipes](docs/RECIPES.md) | Read recipes and save checklists and other AI outputs |
| [Screen Cast](docs/MIRACAST.md) | Mirror a phone screen over Miracast |
| [TV Archive](docs/TV-ARCHIVE.md) | Browse classic series and resume episodes |
| [Video / Jellyfin](docs/JELLYFIN.md) | Browse films and series and play them fullscreen |
| [Weather](docs/WEATHER.md) | View local conditions and forecasts |

See [Modules](docs/MODULES.md) for requirements and setup. Use **Settings → Pages &
modules** to add applications, choose their placement or disable them. A widget
page holds up to six widgets. [Pages and modules](docs/PAGES-AND-MODULES.md) explains
layout editing; [Wi-Fi](docs/WIFI.md) covers network settings and the touch keyboard.

## Maintain and contribute

[Configuration](docs/CONFIGURATION.md) · [Administration](docs/ADMIN.md) ·
[Development and tests](docs/DEVELOPMENT.md) · [Git workflow](docs/GIT-WORKFLOW.md)

Contributions should preserve responsiveness, theme-aware touch controls,
modularity, low dependency and resource use, and user privacy. Read
[CONTRIBUTING.md](CONTRIBUTING.md) for standards and
[Module development](docs/MODULE-DEVELOPMENT.md) to add an integration.

## Screenshots

| [Home screen](docs/PAGES-AND-MODULES.md) | [Voice assistant](docs/VOICE.md) |
| --- | --- |
| ![Home screen with tiles for Sheila, weather, energy, radio, music and video](docs/screenshots/home-landscape.png) | ![Sheila voice assistant](docs/screenshots/assistant.png) |

| [News](docs/NEWS.md) | [Markets](docs/MARKETS.md) |
| --- | --- |
| ![News feeds](docs/screenshots/news.png) | ![Markets](docs/screenshots/markets.png) |

| [Aquarium (Kelp Forest)](docs/AQUARIUM.md) | [Chess](docs/CHESS.md) |
| --- | --- |
| ![Kelp Forest aquarium tank](docs/screenshots/aquarium-kelp.png) | ![Chess](docs/screenshots/chess.png) |

| [Net puzzle](docs/PUZZLES.md) | [FreeCell](docs/CARDS.md#try-freecell-deal-42) |
| --- | --- |
| ![Net logic puzzle](docs/screenshots/puzzles-net.png) | ![FreeCell in full screen](docs/screenshots/cards-freecell.png) |

Original code is [MIT](LICENSE). Imported material and linked dependencies retain
their own terms; see [Third-party notices](THIRD_PARTY.md). Firmware, credentials,
personal recordings and personalised wake models are not included.
