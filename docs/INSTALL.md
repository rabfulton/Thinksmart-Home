# Installation

Supported target: Lenovo ThinkSmart View CD-18781Y, ARM64 Debian 13, working
device kernel/firmware and Mesa. Development and device testing used the Himax
panel variant. Check another panel/device variant against upstream documentation.

The build host can run Arch/Manjaro or another x86-64 Linux distribution with
Docker, Git, OpenSSH and Python 3.11+. FFmpeg is needed for optional audio
preparation. Builders use Debian containers.

For an existing Debian device, follow the [manual installation](MANUAL-INSTALL.md).

## For installation agents

Start with [AGENTS.md](../AGENTS.md), [configuration](CONFIGURATION.md) and the
[module list](MODULES.md). The README's copyable prompt is the short handoff;
use this guide to carry it through to a working device.

1. **Discover:** inspect the host tools and the device's current OS, model/panel,
   storage and working graphics/audio. Use existing local setup records where
   available. Ask for missing SSH access, location/timezone and service details;
   help the user choose modules and their placement before installing components.
2. **Prepare:** choose the existing-Debian or stock-firmware path below. Create
   private configuration from templates, explicitly review every module flag,
   and build with Docker. Keep the existing device drivers. For stock firmware,
   verify the image, physical target and calibration handling before requesting
   approval to flash; preparing a build does not authorise flashing it.
3. **Install and verify:** use the repository scripts, deploy only the selected
   optional helpers/assets, and preserve current settings and prompts. On an
   upgrade, inspect saved on-device module overrides and page layout as well as
   the host configuration. Reuse the user's pages for new widgets. Record a
   rollback for changes to an existing install.
4. **Hand over:** run the [installation checks](MANUAL-INSTALL.md#4-install-and-check),
   document any unverified hardware/services, and save actual module choices,
   paths, access instructions and rollback in ignored `admin.md`. Reference private
   credential files without copying their contents. Do not run cloud voice/microphone
   tests incidentally.

The app, services and third-party accounts are separate setup steps. A compiled
launcher does not establish that Bluetooth audio, hardware video decoding,
server authentication or local wake-word assets work on a particular device.

## 1. Establish the base system

**Already running Debian with working SSH, graphics and audio:** go to the
[manual installation](MANUAL-INSTALL.md).

**Stock firmware:** start with [m0s4ik/thinksmart-view-debian](https://github.com/m0s4ik/thinksmart-view-debian)
and its [installation guide at the revision used during development](https://github.com/m0s4ik/thinksmart-view-debian/blob/0b481a39d1fd0c223efa1851bc79f3df48782450/docs/install.md).
Check upstream updates and the hardware notes for your panel variant.
[rickx/ubuntu-thinksmart](https://github.com/rickx/ubuntu-thinksmart) is another
device/bootstrap reference, with its own per-directory licences.

This repository does not ship the developer's firmware image or automated
repartitioning script. That image contains private device identities and is not
portable. Inspect your device's GPT, panel and calibration, prepare your own
configuration and SSH keys, and verify the built image against the upstream guide.
Preserve calibration and the complete stock firmware backup. Review the verified
image and target before flashing. Each new device needs its own host keys, machine
identity and Tailscale enrolment.

Once Debian boots with working SSH, graphics and audio, continue with
[manual installation](MANUAL-INSTALL.md).

### Power loss recovery

For new installations, the [upstream v0.6 generic image](https://github.com/m0s4ik/thinksmart-view-debian/releases/tag/v0.6)
already includes automatic ext4 recovery and the camera stack. Deselect the
optional Alfred application during setup. Verify the camera as described in
[Calls](CALLS.md#optional-cd-18781y-camera-stack). Keep a separate recovery
copy for each device.

Older installations can stop before SSH starts if the normal boot check
cannot repair the root filesystem. For the specific 3.7.2 boot archive used
during development, see [preparing an offline recovery image](DEVELOPMENT.md#ext4-recovery).
Automatic repair prioritises returning to service and can discard damaged
files or move them to `lost+found`. It cannot recover failed storage or an
unreadable boot partition. Back up important data separately.

To reduce writes to an ext2 `/boot`, add `ro` to its existing mount options in
`/etc/fstab` after all boot and camera trials have been committed. Preserve
the original file and verify with `findmnt --verify` before rebooting. Check
`findmnt /boot` after reboot. Remount it read-write before any planned boot
file update or rollback, then return it to read-only.

## Optional components

Use the [module list](MODULES.md) to choose what to enable and place each module
through Settings → Pages & modules. Disabling a module stops its background work
and tools. The shared app binary still includes the module code.

- **Chess:** run `./tools/build-chess-engine.sh`, then `./tools/install-chess-engine.sh`.
- **Bluetooth:** requires working BlueZ and a `bluealsa.service`/`bluealsa-aplay`
  installation. The launcher installer checks for that service when selected.
- **Voice:** follow the [Assistant guide](VOICE.md) before enabling conversations.
- **Screen Cast:** follow the [receiver setup](MIRACAST.md) after installing the launcher.
- **Games:** follow the [Games guide](GAMES.md) for packages and private game data.
- **VRM/media:** prepare and review the selected private JSON files as described in
  [Configuration](CONFIGURATION.md#credentials). Deploy them with
  `tools/install-vrm-config.sh` and `tools/install-media-config.sh`.
