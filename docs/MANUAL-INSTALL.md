# Install ThinkSmart Home manually

Use this guide for a Lenovo ThinkSmart View CD-18781Y already running **ARM64
Debian 13** with working display, audio and SSH. If it still runs Lenovo
firmware, start with [Debian setup](INSTALL.md#1-establish-the-base-system).

Run the commands below on an **x86-64 Linux computer** with Git, OpenSSH,
Python 3.11+ and Docker. Plan for several GiB
of space in Docker's storage and the checkout for the builder images and ARM64
build files. Check available space on the device before adding packages.

## 1. Download the source and connect

```sh
git clone https://github.com/rabfulton/ThinkSmart-Home.git
cd ThinkSmart-Home
git config thinksmart.privateDirectory "$(pwd)-private"
private_dir=$(python3 tools/local_paths.py)
install -d -m 700 "$private_dir"
test -e "$private_dir/ssh.env" || install -m 600 config/ssh.env.example "$private_dir/ssh.env"
```

Open `ssh.env` in the directory printed by `python3 tools/local_paths.py`. Set
`THINKSMART_HOST` to your device's address and `THINKSMART_SSH_KEY` to your own
key path. The installer uses root SSH. Follow [SSH setup](CONFIGURATION.md#ssh)
to verify the device's fingerprint and add it to the known-hosts file. Use the
same key, port and known-hosts file in both places. Then check the target:

```sh
./tools/thinksmart-ssh 'id -u; uname -m; cat /etc/os-release; df -h /'
```

Expect user ID `0`, architecture `aarch64` and Debian version `13`.

## 2. Choose the starter modules

This creates a first-install configuration with Radio, Weather, News and Notes.
These modules work without an account or voice API key.

```sh
python3 tools/configure-device.py --disable assistant --disable bluetooth --disable chess
```

Set your location and timezone in the new `device.json` in the private
directory, or set the location from **Weather → Location** after installation.
See [Configuration](CONFIGURATION.md) for the fields. If `device.json` already
exists, keep it and review its module choices and location.

## 3. Prepare the device and build

Refresh Debian's package lists and preview the runtime packages:

```sh
./tools/thinksmart-ssh 'apt-get update'
./tools/install-runtime.sh
```

The helper checks the Debian release and architecture, uses packages already
installed, and stops if APT's plan changes any installed packages. Review the
plan before applying it. If the plan is blocked, check the device's APT sources
and installed graphics/audio packages before proceeding. Keep the device's
working Mesa, kernel and audio stack.

```sh
./tools/install-runtime.sh --apply
docker info
./tools/build-home.sh
```

Docker must be running and accessible to your host user. The build puts the
ARM64 launcher in `build/home-arm64/`.

## 4. Install and check

On an existing installation, back up the current application and its private
settings before upgrading. See [Administration](ADMIN.md) for file locations
and [Development](DEVELOPMENT.md#builders) for optional build flags to preserve.
The installer seeds missing prompts and preserves existing prompts, credentials
and on-device module overrides.

On a first installation, record the current boot target and tty1 setting with
`./tools/thinksmart-ssh 'systemctl get-default; systemctl is-enabled getty@tty1.service'`.
ThinkSmart Home takes over tty1 for the display and starts automatically on boot.

First installs use an 8 MiB warning/error journal in RAM and disable Tailscale
diagnostics. Use `--persistent-logs` to retain base logging. Upgrades preserve
the existing logging policy. A connected WARP loopback proxy can be switched
to on-demand use for enabled Archive modules. Pass `--no-auto-warp` to skip
that step. Review [appliance settings and rollback](APPLIANCE.md) before
installing. SSH may briefly reconnect.

```sh
./tools/install-home.sh
./tools/thinksmart-ssh 'systemctl status thinksmart-home.service --no-pager'
./tools/thinksmart-ssh 'thinksmart-home --command status'
```

Touch the display or press a volume key to wake it. Try touch in both
orientations, radio playback, the volume keys and screen sleep. Reboot the
device and check that the dashboard and SSH return. Record your installed
modules, configuration paths and checks in `admin.md` in the private directory.
If the dashboard fails to start, read its log:

```sh
./tools/thinksmart-ssh 'journalctl -u thinksmart-home.service -b -n 100 --no-pager'
```

To undo automatic startup after a first install, disable and stop the
dashboard services. Restore the boot target with `systemctl set-default` and,
if tty1 was enabled before, restore it with
`systemctl enable --now getty@tty1.service`. Package files and app settings remain
available for recovery.

```sh
./tools/thinksmart-ssh 'systemctl disable --now thinksmart-home.service thinksmart-power.service thinksmart-actions.service thinksmart-network.service'
```

Once the dashboard works, use **Settings → Pages & modules** to arrange pages and
enable modules. Follow [Optional components](INSTALL.md#optional-components) for
integrations that need a helper or account. NetworkManager provides the touch
[Wi-Fi settings](WIFI.md).
