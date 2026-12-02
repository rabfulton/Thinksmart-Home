# Energy / Victron VRM

The Energy card shows battery charge, solar generation and power consumption
reported by a Victron installation. Enable **Energy** in Settings → Pages &
modules and open its card for individual readings and timestamps.

![Energy view showing demonstration battery, solar and load readings](screenshots/energy.png)

Use a read-only VRM token. Create the private `vrm.json` from the template and
deploy it with `./tools/install-vrm-config.sh`. See [Configuration](CONFIGURATION.md#credentials)
for the file locations and permissions.

## Reading the timestamps

The Energy/VRM card’s stale badge follows its main battery SoC report (or the
latest available power report when SoC is absent). Each metric retains its own
measurement time in the expanded view, so an old/disconnected AC device does
not label a current battery report as stale. Unknown or old battery timestamps
still produce the stale badge. A successful cloud fetch alone never refreshes
measurement timestamps.

The Energy view shows **measurement age** separately from the **last successful
VRM check**. Refresh fetches the latest logged diagnostics; it cannot force a
GX upload or reset the source timestamp. The check time includes seconds and is
shown next to the measurement time, even when no new measurements are available.
Victron documents a default 15-minute database logging interval; its real-time
portal dashboard uses a separate live data path. See the
[VRM real-time data guide](https://www.victronenergy.com/media/pg/VRM_Portal_manual/en/real-time-data.html).
VRM uses HTTPS with TLS certificate verification and read-only authentication.
After a transport failure it clears failed connections, queries fresh A/AAAA
records through the configured system resolver, and tries up to four distinct
returned addresses with five-second timeouts. HTTPS still authenticates the
original VRM hostname. A recovered address can be reused within its DNS TTL
(capped at five minutes); no server IP is hardcoded. Candidate order rotates on
later recovery cycles so a larger DNS answer cannot pin it to failing servers.
DNS recovery is bounded to five seconds. Exhausted recovery cycles back off
for one, two, four and then five minutes, returning to normal one-minute polling
after success. Invalid credentials, certificate errors and rate limits do not
trigger address retries; VRM's rate-limit delay is honoured. Connection failures
preserve saved readings and their actual measurement times. A DNS re-query can
still return cached records from the system/router resolver within their TTL.
Requests also have absolute deadlines (15 seconds initially, five seconds per
recovery address), so a trickling response cannot block later refreshes forever.
