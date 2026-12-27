# Appliance logging and on-demand Archive proxy

On the first dashboard install, `tools/install-home.sh` applies low-write
logging. Use `--persistent-logs` to keep the base image's logging policy.
If the dashboard service already exists, upgrades leave logging alone.
For an existing device, use the [manual procedure](#manual-installation)
to apply low-write logging.

On each install, the script also checks for a compatible local WARP proxy.
It considers only enabled Audiobooks and TV Archive modules with adapters
in the ARM64 build, including saved dashboard overrides. To leave proxy
settings alone, pass `--no-auto-warp`. Neither switch removes settings
installed previously.

The installer runs changes independently of SSH, reconnects and checks the
dashboard and affected services before cancelling a five-minute rollback
timer. It prints the backup directory for later rollback. Save that path in
your private admin notes. The rollback covers appliance settings only.
Saved configuration, credentials, prompts, notes, schedules, listening progress
and device registrations remain on disk.

## Low-write logging

`tools/install-appliance.py --logging` installs:

- A warning/error-only system journal in RAM, limited to approximately 8 MiB,
  with rate limiting and no syslog/console forwarding. Journals disappear at
  reboot. The filename `zz-thinksmart-appliance.conf` sorts after the base
  Debian image's `thinksmart.conf`; check the effective configuration rather
  than assuming a numbered drop-in wins.
- Tailscale's supported `TS_NO_LOGS_NO_SUPPORT=true` option, which disables its
  diagnostic uploads and on-disk diagnostic ring buffer. This also opts out of
  Tailscale support that needs those diagnostics. Its persistent identity and
  remote SSH access are retained.
- Quieter Qt logging on the next normal dashboard restart.

Existing archived log files are left alone. This reduces routine logging writes;
it does not make the filesystem read-only or remove application cache/progress
writes. The installer refuses an active rsyslog/syslog-ng sink so an agent can
review it instead of silently leaving another disk logger running.

## On-demand WARP for Audiobooks / TV Archive

First install and register Cloudflare's client separately, in **proxy mode** as
described in [Audiobooks](AUDIOBOOKS.md). This project bundles no WARP software,
account data or registration. Connect and verify WARP on port 40000 before
installing the dashboard. If you add WARP later, rerun the dashboard install
with the correct private configuration or follow the manual procedure below.

Automatic setup requires a connected WARP proxy on port 40000 or an active
project socket. It skips full-device VPNs, incomplete first-boot registration,
custom configuration paths and service environment files. It preserves explicit
module endpoints and adds missing ones in the dashboard service's drop-in
directory as `50-thinksmart_audiobooks_proxy.conf` or
`50-thinksmart_tvarchive_proxy.conf`. Only the selected modules use
`http://127.0.0.1:40000`. If you configure WARP manually, set those module
endpoints yourself before running `tools/install-appliance.py --archive-proxy`.

On-demand setup works as follows.

1. Moves WARP's backend proxy to `127.0.0.1:40001`, preserving its registration.
2. Enables `thinksmart-archive-proxy.socket` on `127.0.0.1:40000`. A connection
   starts WARP, waits up to 18 seconds for it to connect, then forwards bytes
   using systemd's native `systemd-socket-proxyd`. There is no persistent Python
   process or polling timer. Startup on the tested connection took about three
   seconds; poor connectivity can take longer or fail with the module's normal
   network error. A later request can retry.
3. Stops the forwarding process and WARP two minutes after all client
   connections close. An open media tunnel, including one retained by a paused
   player, keeps them alive; this timeout never cuts an active stream.
4. Disables eager WARP startup and the optional completed first-boot initializer.
   Its routine diagnostic journal output is filtered, and its diagnostic file
   directory is a private, bounded 32 MiB tmpfs, discarded when the daemon stops.
   `/var/lib/cloudflare-warp` remains persistent. `LogsDirectory=` is cleared
   because its implicit bind mount otherwise hides this RAM filesystem;
   `LOGS_DIRECTORY` still tells the vendor daemon where to write its diagnostics.

No proxy process or WARP daemon is resident between uses; PID1 keeps only the
listening socket. Covers/catalogue requests to Archive can also wake it. A
loopback port probe counts as a connection, so use `systemctl` to inspect idle
state instead of repeatedly probing port 40000. The proxy has no LAN listener.

## Manual installation

Inspect the actual device, current WARP mode, service drop-ins and credentials
first. Wait until playback/conversations are stopped. Configure your own SSH
destination as in [Configuration](CONFIGURATION.md), then stage only our sources:

```sh
tar -cf - tools/install-appliance.py tools/thinksmart-warp-ready.py \
  tools/test-appliance.py app/deploy/appliance |
  ./tools/thinksmart-ssh 'umask 077; install -d -m700 /opt/thinksmart/staging/appliance; tar -xf - -C /opt/thinksmart/staging/appliance'
./tools/thinksmart-ssh 'python3 /opt/thinksmart/staging/appliance/tools/test-appliance.py'
./tools/thinksmart-ssh 'systemd-run --unit=thinksmart-appliance-install --collect --property=Type=oneshot /usr/bin/python3 /opt/thinksmart/staging/appliance/tools/install-appliance.py --logging --archive-proxy'
```

Use only `--logging` for an existing dashboard that needs low-write logging.
Use only `--archive-proxy` to convert an existing proxy. These explicit commands
require Python 3 and systemd with socket-proxyd idle exit. Review any custom
on-demand installation before replacing it.

The Tailscale restart can briefly disconnect SSH. The installation is detached
from SSH and saves a root-only backup under `/opt/thinksmart/backups/`. A
five-minute rollback timer protects remote access. Reconnect immediately and read:

```sh
cat /run/thinksmart-appliance-install.json
systemctl is-active ssh tailscaled thinksmart-home thinksmart-archive-proxy.socket
systemctl is-enabled warp-svc thinksmart-initialize-warp thinksmart-archive-proxy.socket
systemd-analyze cat-config systemd/journald.conf
```

After confirming access and health, stop the **exact** `rollbackTimer` named in
the JSON report with `systemctl stop TIMER_NAME`. If access fails, allow five
minutes for automatic restoration.

## Rollback and verification

To restore an installation's appliance settings, use its saved backup.
Run the rollback detached so that a Tailscale restart can finish if SSH drops.

```sh
backup=/opt/thinksmart/backups/YOUR-BACKUP
systemd-run --collect /usr/bin/python3 "$backup/install-appliance.py" --rollback "$backup"
```

Verify an HTTPS Archive request through port 40000 without disabling TLS
verification. On paths with the previously observed large-key-share TLS issue,
`curl --curves X25519 --proxy http://127.0.0.1:40000 https://archive.org/robots.txt`
uses the same compact TLS group as the module adapters. Check WARP's mount from
inside its namespace while it is running:

```sh
nsenter -t "$(systemctl show warp-svc -p MainPID --value)" -m -- \
  findmnt /var/log/cloudflare-warp
```

Expect `tmpfs`. Confirm both services become inactive after connections close and
the idle period passes; keep the socket enabled. Confirm the module can reconnect
afterward. Record your device, installed options, checks and backup path in your
private `admin.md`. Reboot/startup behaviour is configured persistently; perform
a physical reboot check when convenient.

For temporary troubleshooting, review/remove the appliance journal drop-in and
raise logging before reproducing a fault, then restore it. Routine diagnostics
will otherwise be sparse and limited to the current boot. Local checks:

```sh
python3 tools/test-appliance.py
```

These tests use simulated WARP responses and a loopback echo backend.
They need no paid APIs or microphones.
