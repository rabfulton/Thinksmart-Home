# Screen Cast / Miracast

Screen Cast is an optional, on-demand phone-screen receiver. Open its widget and
choose **Start receiving**, then select the displayed receiver name in your
phone's wireless-display feature. On Motorola use **Smart Connect → Display**;
on Samsung use **Smart View**. An application's Chromecast button is a different
protocol. Casting is local Wi-Fi Direct, not a connection across Tailscale.

![Screen Cast ready to receive a Miracast connection](screenshots/cast.png)

The first implementation temporarily dedicates the Wi-Fi interface to Miracast.
Normal Wi-Fi, SSH/Tailscale and Internet services on the ThinkSmart pause during
casting. The phone supplies the picture/audio and needs its own Internet path
for online content. **Stop**, leaving the casting view, screen sleep, a failed
connection or a lost dashboard connection ends the receiver and returns the
interface to NetworkManager. Saved network passwords and priorities are not
rewritten. The previous connection is requested again; if that access point is
unavailable, the existing NetworkManager autoconnect rules apply.

The widget opens an instruction page; opening it does not change Wi-Fi or start
a receiver. While receiving, the picture is fullscreen and retains its aspect
ratio. Tap the picture to reveal Stop; it hides again after four seconds.
Stop stays visible while waiting for a phone. Adjust volume on the phone.
Radio, music and local Assistant audio/wake listening yield while a casting session is active. The
Assistant remains enabled and resumes local listening afterwards. Calls and
new media playback cannot take over an active cast. The Assistant can open the
application with the existing app tool, but starting Wi-Fi Direct needs the
explicit Start receiving action on the device.

## Setup

Start with [INSTALL.md](INSTALL.md), inspect the actual Wi-Fi driver/P2P modes
and preserve working audio/graphics. The feature is disabled by default. It
requires a Wi-Fi Direct-capable adapter, NetworkManager, wpa_supplicant, nftables
and the matching device's existing mpv/FFmpeg hardware-decoder stack.
Install the launcher first: the optional backend installer checks the running
dashboard through its local control socket. Existing installations can upgrade
the dashboard through the normal workflow before adding the receiver.

```sh
mkdir -p private
chmod 700 private
./tools/build-cast.sh
cp config/cast.example.json private/cast.json
chmod 600 private/cast.json
# Edit the actual interface and the advertised display name first.
./tools/install-cast.py --config private/cast.json --ssh-wrapper ./tools/thinksmart-ssh
```

The build uses a checksum-pinned MiracleCast revision with a small integration
patch. It builds ARM64 binaries in a host Docker container. Runtime dependencies
are inspected; the installer does not replace the kernel, Wi-Fi/audio/graphics
drivers or install/upgrade runtime packages. Existing cast configuration is
preserved. The installer prints a backend rollback script.

For an installation agent, start with:

```text
Add the optional Screen Cast module to this ThinkSmart Home installation.
Read AGENTS.md and docs/MIRACAST.md. Inspect the actual Wi-Fi interface/P2P
support and existing Debian drivers; preserve working graphics, audio, saved
networks, credentials and Tailscale identity. Build the dashboard and pinned
receiver with Docker, keep local configuration in private/, and use the supplied
installers. Place the widget on a suitable existing page with a free slot.
Explain the temporary loss of Wi-Fi/SSH during casting, arrange a phone test,
verify picture/audio and automatic network recovery after disconnect, and
record the installed configuration, checks and rollback in ignored admin.md.
```

Build/install the current dashboard using the normal upgrade workflow, then use
**Settings → Pages & modules → Add application → Screen Cast** to put the widget
on an existing page or make it available on request. Enabling the module does
not start advertising or claim the radio. Runtime disabling leaves the code and
optional installed backend on disk.

Private configuration is `/etc/thinksmart/cast.json`:

- `interface`: the actual Wi-Fi interface, such as `wlan0`.
- `name`: the receiver name shown to phones, up to 64 characters.
- `discoverySeconds`: the waiting-for-phone timeout, default 180 seconds.

## Recovery and service boundaries

The dashboard communicates over `/run/thinksmart-cast/control.sock`. A
socket-activated root helper accepts only root/the dashboard UID and fixed
start/stop/heartbeat actions. It has no Internet listener and does not accept
shell commands, network credentials, arbitrary paths or stream URLs. While
idle, no receiver process, microphone, media engine or discovery poll is started.

The helper records the original NetworkManager ownership/connection UUID in
`/var/lib/thinksmart-cast/recovery.json` before releasing the interface. This
small recovery record contains no Wi-Fi password. Receiver subprocesses are
supervised as a systemd control group. EOF/heartbeat loss and a discovery timeout
trigger cleanup; `ExecStopPost` independently retries recovery after a crash.
A boot recovery unit also handles an interrupted session. Phone disconnect
events are delivered immediately through a line-buffered control pipe; a
15-second playback-progress watchdog also ends a stalled stream. The helper
never stops NetworkManager globally or changes the Tailscale identity.

The appliance integration permits five seconds for supplicant control requests:
the upstream 500ms limit can expire on `ATTACH` while the SDIO radio starts.
Discovery waits for completed supplicant setup and confirmed P2P/WFD support,
with a 25-second startup watchdog, rather than relying on a fixed delay.
Before launching, the helper also removes a stale receiver control socket only
after checking its ownership, type, unchanged inode and absence of a listener.

Temporary firewall exceptions cover only the chosen interface/P2P children and
DHCP, RTSP and the fixed media ports. They are removed before normal Wi-Fi is
restored. Unknown default-drop chains are refused for manual inspection rather
than broadly weakening another firewall. Frame/audio packets are not recorded;
private, bounded failure metadata is held only in `/run/thinksmart-cast/`.

```sh
# On the device, after stopping a cast:
systemctl status thinksmart-cast.socket --no-pager
sudo python3 /usr/local/libexec/thinksmart-cast/recovery.py
```

Remove/disable the module before using an installer-provided rollback. For a
networking failure, use local/USB access if available; casting temporarily makes
Wi-Fi SSH unavailable by design. Normal reboot should run the recovery unit.

## Video and compatibility

The initial advertisement offers H.264 Constrained Baseline level 3.1 with
1280×720/30 fps preferred and mandatory VGA fallback. LPCM/AAC audio is offered.
The normal native libmpv surface receives the MPEG-TS-over-RTP stream. H.264
Venus decoding is selected from the first packet, with software fallback allowed.
Switching decoders after a software-probed first frame stalls this live stream
on the tested stack. The stream probe allows up to one second to identify audio
headers as well as video. Negotiated dimensions are checked by the receiver;
the player also checks reported codec, dimensions, bit depth and frame rate.
Unexpected formats stop the session and restore Wi-Fi. Actual hardware use must
be confirmed from decoder diagnostics; the preference alone is not proof.

Phone playback and audio, 720p30 Venus decoding, phone-side disconnect and
normal Wi-Fi/wake-listening restoration have been verified on a CD-18781Y.
Compatibility still depends on the particular phone/driver/firmware.
Advertised P2P concurrency alone does not prove a reliable connection, hence the
exclusive-interface approach. Mirroring latency and audio synchronisation need
real testing. Protected apps may show a blank picture; this receiver does not
implement an HDCP-protected display or bypass secure content restrictions. No
UIBC touch-control backchannel is enabled in this first version.

## Development and licences

```sh
python3 tools/test-cast.py
# In the Qt Docker builder:
build/home-native/cast-tests
build/home-native/home-ui-tests castNativePageAndFullscreen castOwnsAudioAndRestoresWake
```

Tests use fake networking/media and local sockets; they do not disconnect a
radio, open a microphone or make paid API calls. Real device tests need a
verified recovery path and separate user-authorised casting.

Our module/helper code is MIT. MiracleCast and the integration patch retain its
LGPL-2.1-or-later terms, with upstream notices installed alongside the backend.
Qt/mpv/FFmpeg and other linked libraries retain their terms; see
[THIRD_PARTY.md](../THIRD_PARTY.md).
