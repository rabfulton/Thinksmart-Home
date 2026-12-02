# ThinkSmart Home

A native Debian/Qt dashboard for the **Lenovo ThinkSmart View**: voice assistant,
radio, music, video, calls, weather, news, energy monitoring and games. Choose
which modules run and arrange their widgets or full-page views in either orientation.

![ThinkSmart Home on a ThinkSmart View](docs/screenshots/thinksmart-home-hero.png)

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

## Applications

- **Voice and personal tools:** [Assistant](docs/VOICE.md), [notes, timers and routines](docs/PERSONAL.md), [recipes](docs/RECIPES.md).
- **Listen and watch:** [radio](docs/RADIO.md), [audiobooks](docs/AUDIOBOOKS.md), [music](docs/MUSIC.md), [TV archive](docs/TV-ARCHIVE.md), [IPTV](docs/IPTV.md) and Jellyfin video.
- **Home information:** [weather](docs/WEATHER.md), [news](docs/NEWS.md), [markets](docs/MARKETS.md) and Victron VRM energy monitoring.
- **Play and connect:** [puzzles and 20 Questions](docs/PUZZLES.md), [controller games](docs/GAMES.md), chess, [calls](docs/CALLS.md) and [screen casting](docs/MIRACAST.md).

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

| Voice assistant | News |
| --- | --- |
| ![Voice assistant](docs/screenshots/assistant.png) | ![News feeds](docs/screenshots/news.png) |

| Chess | Portrait dashboard |
| --- | --- |
| ![Chess](docs/screenshots/chess.png) | ![Portrait dashboard](docs/screenshots/home-portrait.png) |

| Recipes | Markets |
| --- | --- |
| ![Recipes](docs/screenshots/recipes.png) | ![Markets](docs/screenshots/markets.png) |

Original code is [MIT](LICENSE). Imported material and linked dependencies retain
their own terms; see [Third-party notices](THIRD_PARTY.md). Firmware, credentials,
personal recordings and personalised wake models are not included.
