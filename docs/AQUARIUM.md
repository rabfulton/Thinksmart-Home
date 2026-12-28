# Aquarium

Enable **Aquarium** through **Settings → Pages & modules → Add application**.
Tap the **Aquarium** card to launch fullscreen in landscape mode using your last
saved tank, auto-cycle and soundscape settings.

Includes four living habitats adapted for OpenGL ES 3.0:

| Mangrove Roots | Kelp Forest |
| --- | --- |
| ![Mangrove Roots](screenshots/aquarium-mangrove.png) | ![Kelp Forest](screenshots/aquarium-kelp.png) |

| Sunlit Reef | Open Voyage |
| --- | --- |
| ![Sunlit Reef](screenshots/aquarium-reef.png) | ![Open Voyage](screenshots/aquarium-voyage.png) |

Audio defaults to the procedural **Synthesizer** soundscape mixed to mono for
the device speaker, with **Acoustic** and **Sakura** soundscapes also available.
The display stays awake while the aquarium is running. Starting Aquarium stops
active dashboard media and pauses local wake detection; exiting restores the
prior Assistant state.

## Controls

- **Tap anywhere** to show or hide the menu bar (auto-hides after a few seconds):
  switch tanks, toggle **Auto-Cycle** (every 3 minutes), cycle sound themes
  (**Synth / Acoustic / Sakura**), mute or adjust volume, or **Quit**.
- **Device volume buttons** adjust system volume; hold **both volume buttons**
  for one second as a fallback exit.

Preferences persist in `~thinksmart/.local/share/ThinkSmart/Home/aquarium/aquarium.conf`.

## Build and install

Build on the host using the Games builder (`thinksmart-games-builder:debian13`),
which provides ARM64 SDL2 and GLES 3 headers:

```sh
./tools/build-aquarium.sh arm64
```

To include the passing sea turtle in Kelp Forest and the 3D hero sea turtle in
Open Voyage, prepare compact mesh assets from a local
[Digital Fish Tank](https://github.com/rabfulton/digital-fish-tank) checkout
(read-only; downscales the 28 MiB Open Voyage turtle maps to 1024×1024 + 512×512):

```sh
python3 tools/prepare-aquarium-assets.py --source /path/to/digital-fish-tank --output build/aquarium-data
```

Check that `libsdl2-2.0-0` is installed on the device (already present if Games
is installed), then deploy the binary and prepared assets:

```sh
python3 tools/install-aquarium.py --ssh-wrapper ./tools/thinksmart-ssh
```

To benchmark frame times directly over SSH on the device:

```sh
THINKSMART_AQUARIUM_DATA_DIR=/usr/local/share/thinksmart/aquarium/data \
  /usr/local/share/thinksmart/aquarium/thinksmart-aquarium --tank voyage --no-audio --benchmark 60
```

Use `--scale 0.5..1.0` or `--fps 15..60` to tune performance; `--turtle-tex 512`
in `prepare-aquarium-assets.py` reduces Open Voyage's turtle asset further to
~2.5 MiB.
