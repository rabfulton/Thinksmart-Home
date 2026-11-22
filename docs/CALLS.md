# Private device-to-device calls

Calls is an optional native Qt application built on Baresip 4.13.0. It connects
saved ThinkSmart peers directly over Tailscale, without a SIP provider, account
password, cloud service or public port forwarding. It is disabled by default.

ThinkSmart-to-ThinkSmart calling uses hardware H.264 encoding and decoding,
retains the camera's 4:3 picture and supports both screen orientations. Start
with two configured devices and audio, then add the optional camera stack below.
Android Baresip+ interoperability is experimental; its setup and known rendering
limitation are documented separately below.

For an installation agent:

```text
Add the optional Calls module to this ThinkSmart Home installation.
Read AGENTS.md and docs/CALLS.md. Inspect the device model/panel, kernel,
existing camera stack and actual Tailscale address before changing anything.
Configure the intended peers and their SIP ports; keep configuration in private/.
Build the dashboard and pinned Baresip backend with Docker on the host.
Preserve graphics/audio drivers, credentials, prompts and the existing layout.
Add Calls to an existing widget page or make it available on request.
For the optional camera stack, follow the documented prepare/trial/commit
sequence and arrange any reboot with me. Verify restoration before committing.
Use mocked tests first; ask before making real microphone/camera test calls.
Record the installed versions, test results, limitations and rollback in admin.md.
```

Add **Calls** to an existing widget page in **Settings → Pages & modules** after
installing the backend. The card opens a camera preview beside a compact contacts list. Select a contact,
choose whether **Video** is enabled, and tap the single **Call** button. Local
preview is mirrored for positioning and uses 640×480 at 15 fps; it stays on this
device, opens no microphone and does not start a network call. It stops when you
leave Calls, turn Video off, sleep the screen, or start/receive a call. The lens
cover is enforced; after opening a previously closed cover, tap **Preview** to
retry. Incoming calls never start a camera preview automatically.

Back floats at the top left of the picture. Settings and Add share the contacts
panel, so there is no separate header row. Contacts are one line each, with an
edit button for the selected contact. Portrait stacks preview and contacts.

Ringing, connecting and active calls use the full screen, with no system top or
bottom bar or contacts panel. A floating toolbar offers the incoming **Audio
only**, **Answer with video** and **Decline** choices, then microphone mute,
speaker mute, call volume and **Hang up**. Video is fitted without stretching or
cropping. Media stops on ringing/outgoing calls and does not automatically
resume. On hang-up the calling process is retired and restarted; wake listening
resumes only after its microphone descriptors have actually closed.

Use **+** to add a contact by name and Tailscale IPv4 address. The optional
**SIP port** defaults to 5060; use a different value when a phone listens on a
different port. The **…** button
edits the selected contact or deletes it after confirmation. At most 16 contacts are saved;
removing the last one closes incoming call ports and leaves Add available.
The gear opens **Call settings**: choose Soft, Classic, Chime or Silent ringing,
and 640×480, 1024×768 (default), or 1280×960 outgoing video. All retain 4:3 at
15 fps; the corresponding bitrate targets are 0.6, 1.2 and 2 Mbit/s. Preferences
are saved on the device and apply to the next call. Incoming tones are generated
in RAM, repeat while ringing and stop on answer/decline. No audio asset or call
history is written to disk.

Sheila releases her microphone while a call is ringing/active and local wake
listening resumes afterwards if Assistant was enabled. Calls also work with
Assistant disabled. Human call audio never goes to the speech API, transcripts or
Assistant memory. There is no recording, auto-answer or AI telephone bridge.
For this first version calls are made through touch, not AI tools; Sheila can
open the Calls application. Disabling Calls and restarting stops its process,
network listener, microphone/camera capture and frame polling. Disabling does
not remove code or installed libraries from the device.

## Backend and peer setup

Inspect both devices first as described in [INSTALL.md](INSTALL.md). Do not
reuse the example IPs: get each device's actual `tailscale ip -4` address and
confirm the devices can reach one another. Tailnet ACLs must allow the peers'
UDP 5060 and UDP 40000–40015. Signalling and RTP are protected by Tailscale's
encrypted transport; this direct-peer prototype does not separately enable
SIP TLS/SRTP. There is no LAN listener or STUN/TURN dependency.

Build on the host with Docker:

```sh
./tools/build-calls.sh
```

This verifies and fetches pinned libre/Baresip source archives and statically
links those libraries with our native video bridge. FFmpeg, ALSA, Opus,
GStreamer and WebRTC AEC remain system dependencies. No camera driver, firmware
or secret is bundled in the public source. See [THIRD_PARTY.md](../THIRD_PARTY.md)
before distributing binaries, including the FFmpeg build's applicable terms.

Copy [calls.example.json](../config/calls.example.json) into ignored `private/`,
mode 600, and fill in this device's address and the other device's name/address.
Configure the other device with the addresses reversed. Each contact ID must be
unique; at most 16 are accepted. IPv4 tailnet addresses are required initially.
For a peer listening on a different port, add `"port": 50600` to that peer's
object; an omitted port means 5060. This example is a remote destination, not a
change to this Lenovo's own listener.

```sh
./tools/install-calls.py --config private/calls.json --ssh-wrapper ./tools/thinksmart-ssh
```

Select a different inspected SSH wrapper for the other device. This checks the
local address is assigned to `tailscale0`, checks runtime libraries and installs:

| Path | Purpose |
| --- | --- |
| `/usr/local/libexec/thinksmart-calls/baresip` | Optional unprivileged backend |
| `~thinksmart/.config/ThinkSmart/Home/calls.json` | Saved peers; mode 600 |
| `/usr/local/libexec/thinksmart-calls-firewall` | Root-only peer firewall manager |
| `thinksmart-calls-firewall.service` | Apply the peer restrictions at boot |
| `thinksmart-calls-update.path` / `.service` | Apply saved contact/preferences changes on demand |
| `/run/thinksmart-calls-firewall.ready` | Root-owned acknowledgement of the applied configuration hash |
| `/run/thinksmart-ui/calls/` | Private generated runtime config/current remote frame |

The installer leaves the dashboard binary, module selection, layout and boot
configuration alone. Install the current dashboard separately, then enable Calls.
The backend will not start without its firewall marker. Its controller is bound
to localhost TCP 4444; SIP binds only the configured Tailscale address. The root
firewall allows only saved peers and also adds a labelled narrow exception to
the upstream appliance's existing default-drop chain. It refuses unknown
default-drop input chains for manual inspection. It never flushes other rules.
The root systemd path unit watches the saved JSON and applies a validated,
atomic firewall transaction when it changes; there is no permanent polling
process. The dashboard stops its backend during edits and waits for a root-owned
acknowledgement matching the exact saved file before restarting. A pending UI save retries a coalesced file notification at most twice, without
overwriting an intervening SSH edit. If applying fails, calling stays offline
with an error and the saved settings can be retried.
This also supports editing the JSON over SSH (restart the dashboard afterwards).
Backend upgrades preserve an existing calls.json, including touch-edited contacts
and preferences; the installer uses the supplied file only on first setup.
It prints a device-local backup/rollback path. Remove Calls before rolling the
backend back. Existing credential/prompt files are not deployed or overwritten.

## Android with Baresip+

Direct audio calls in both directions and H.264 video negotiation have been
tested with Baresip+ 83.1.13 on Android 16 over Tailscale. This is still an
experimental client combination: verify picture, duplex audio and incoming calls
on your own phone, including while the screen is locked. A Linphone account is
not required for these direct tailnet calls. Provider registration is a separate
configuration and is not implemented on the dashboard.

1. Connect both endpoints to the same tailnet and find their actual IPv4
   addresses. Keep Tailscale connected while using Calls.
2. In Baresip+ **Settings**, choose IPv4. Set **Listen Address** to
   `YOUR_PHONE_TAILNET_IP:50600` and restart Baresip when prompted. This high port
   worked on the tested phone, which returned “Operation not permitted” with
   5060. An empty listen address starts successfully but chooses changing ports,
   making it unsuitable for a saved incoming contact. Do not substitute a mobile
   carrier's CGNAT address just because it also starts with `100.`: inspect the
   Tailscale tunnel address.
3. Add and save a Baresip+ account with SIP URI
   `sip:thinksmart@YOUR_PHONE_TAILNET_IP:5060`. Leave **Register** off, passwords
   and outbound proxies empty, and Media encryption / Media NAT traversal unset
   for this private tunnel setup. The account must actually be saved and selected
   on the main screen before the call controls can place a call.
4. Turn **Check Origin** off for this direct account. Baresip+ can retain this
   registrar-only filter while hiding its switch when Register is off, causing
   direct incoming requests to receive `403 Forbidden`. To reveal it, temporarily
   switch Register on in the account editor, turn Check Origin off, then switch
   Register off again **before saving**. No provider registration is needed.
5. On each Lenovo, save the phone as a Calls contact with its Tailscale address
   and SIP port **50600**. This also permits its incoming calls through the
   device's peer firewall. The port changes only the remote destination: local
   SIP remains 5060 and local RTP remains 40000–40015. Saved phone identities
   using their default account port, explicit destination port or no port are
   accepted for that saved address and the fixed `thinksmart` user.
6. On the phone, enter `sip:thinksmart@YOUR_LENOVO_TAILNET_IP:5060`. The left
   handset places an audio call; the right camera places a video call. Answer
   with video explicitly at the other endpoint. On incoming phone video calls,
   the middle camera button answers with video; the handset answers audio only.

Keep the phone's normal SIP trace disabled. Tailnet ACLs must permit the chosen
phone signalling port as well as the Lenovo's signalling/media ports and the
phone's negotiated media ports. The phone account uses no SIP authentication:
restrict access through your tailnet policy, and do not expose it publicly.
Use Baresip+'s own account backup before replacing or rebuilding that app.

One phone-side rendering issue was observed: the central video was correct, but
the surrounding letterbox areas showed noise. In the inspected Baresip+
[OpenGL renderer](https://github.com/juha-h/baresip-studio/blob/video/app/src/main/cpp/vidisp.c),
the framebuffer is cleared during initialisation and only the picture viewport
is drawn on later swaps. Clearing the full colour buffer before each frame is
the proposed client fix; a patched Android build has not been installed or
verified. This symptom alone does not indicate a failed Lenovo hardware decoder.

## Optional CD-18781Y camera stack

The camera is a 5 MP Samsung S5KC505A RAW10 sensor, with 2608×1960 usable pixels
(2624×1976 native array including borders). Its raw V4L2
node cannot be sent directly as a colour SIP picture. We use libcamera 0.7.1's
GPU ISP, then GStreamer to supply NV12 at the selected outgoing size and 15 fps (1024×768 by default). Both H.264 encoding
and decoding use the Qualcomm Venus hardware through FFmpeg's `h264_v4l2m2m`
codec wrappers. The highest setting targets 2 Mbit/s. The decoder and encoder device nodes are discovered
by the driver; their `/dev/video*` numbers can change after a reboot. Existing
playback, graphics and audio drivers are preserved.
Capture (1280×960) and scaled transmission retain the camera's approximately
4:3 picture. The call view fits it proportionally in both screen orientations,
leaving empty space rather than stretching or cropping it to fill the panel.

The pinned Baresip build applies our small [Venus compatibility patch](../app/calls/patches/baresip-venus.patch).
It requests baseline H.264 with no B-frames, joins SPS/PPS headers to keyframes,
uses the correct microsecond timestamp base and waits for valid SPS dimensions
before opening the stateful hardware decoder. Starting with unknown dimensions
or experimenting with smaller decoder buffer counts caused driver errors during
development; the decoder retains the standard FFmpeg buffer counts. A 960×720
encoder test also stalled this stack; the middle preset uses the verified,
aligned 1024×768 size instead. The patch
is in userspace and does not replace the kernel or device firmware.

This is hardware codec acceleration with frames copied through RAM, not a
zero-copy path. Colour conversion, camera processing, audio AEC and display work
still consume CPU. The local `status` response includes configured codec names
and `hardwareEncoderOpen` / `hardwareDecoderOpen`, derived from actual owned Venus
descriptors during a connected call. Inspect received frame progress as well:
an open codec descriptor alone does not establish successful playback.

The preparation below is restricted to the inspected Himax CD-18781Y with
`7.1.3-msm8953` and the exact original DTB checksum. Other kernels/panel variants
need their own upstream validation. Read the [upstream camera research and
licensing](https://github.com/m0s4ik/thinksmart-view-debian/tree/0b481a39d1fd0c223efa1851bc79f3df48782450/driver/s5kc505a)
before changing camera power/device-tree settings. Do not change sensor rails.

```sh
./tools/build-calls-camera.sh
./tools/install-calls-camera.py prepare --ssh-wrapper ./tools/thinksmart-ssh
./tools/install-calls-camera.py trial --ssh-wrapper ./tools/thinksmart-ssh
```

The builder follows the pinned upstream LLVM 22/kernel configuration and checks
both the original and camera DTB hashes. Prepare installs the verified module,
camera DTB and libcamera backports packages, refusing upgrades/removals of
existing packages. A narrow udev rule grants the video group access to the
`reserved` and `default_cma_region` DMA heaps for unprivileged capture. It leaves
the current boot selected and blacklists sensor
autoload. Trial selects a camera DTB and `cma=128M` for the next boot and enables
a restore service with an explicit `/boot` mount dependency. It does not reboot.
This changes normal boot files, not raw partitions or device calibration.

Reboot one device at a time. Check its restore service succeeded and the original
`extlinux.conf` is restored **before** manually running `modprobe s5kc505a`.
Keep the cover closed until deliberately testing the camera. Verify the sensor's
chip ID and an unprivileged discard-sink capture; do not save personal test images
in the repository. Then:

```sh
./tools/install-calls-camera.py commit --ssh-wrapper ./tools/thinksmart-ssh
```

Commit selects the tested camera DTB for subsequent boots and removes the
temporary autoload blacklist. Record the printed rollback path in private admin
notes. To revert camera boot, run that rollback script and reboot. The original
DTB remains unchanged. The helper's package dependencies may stay installed.
A kernel failure before the restore service runs can still require physical
recovery; blacklisting the sensor keeps its first probe a separate action.

The source checks the physical lens-cover switch before capture and every 250 ms
during capture. Covering the lens stops capture; a fresh Video call is needed to
start it again. Unknown/unreadable cover state fails closed. This switch is a
software signal: it does not itself disconnect sensor power.

## Development checks

```sh
python3 tools/test-calls-firewall.py
# Inside the Qt Docker builder, after configuring/building:
ctest --test-dir build/home-native -R '^(calls-tests|layout-tests)$' --output-on-failure
```

`calls-tests` covers disabled lifecycle, peer/address validation, fragmented and
oversized control messages, explicit answering, audio handover, call IDs,
timeouts, optional SIP port validation/routing, private runtime files and bounded video frames. The native UI test
`callsModuleNativePage` checks both orientations. Generated audio/colour-bar
sources can test SIP/H.264 in isolation without opening microphones/cameras.
Use separate, explicitly authorised on-device tests for capture, AEC, shutter
behaviour and real calls; a synthetic video pass does not establish those.

The current device validation used two Himax CD-18781Y units on Debian 13 with
kernel `7.1.3-msm8953`: local preview and two-way hardware video at 1024×768/15 fps,
fullscreen controls, microphone handover and wake resumption were exercised.
Android testing established audio calls in both directions and video negotiation
with a correct central picture on the phone; the Baresip+ black-bar issue above
remains. Long calls, Android locked-screen/background reception and other
device/panel/kernel combinations still need their own verification.

## Frame-rate limits

The S5KC505A driver includes 30 fps sensor modes, and the platform has hardware
video codecs; that does not establish a 30 fps camera-to-call pipeline. The
[upstream camera notes](https://github.com/m0s4ik/thinksmart-view-debian/blob/main/driver/s5kc505a/README.md)
measure approximately 25 fps at 1280×960 through GPU debayering, before our
colour conversion, audio AEC, codec, network and display work. Calls retain the
verified 15 fps setting. Sustained 30 fps remains unverified and would need
capture/ISP and copy-path measurements, possibly a smaller camera stream; simply
raising the output cap can duplicate frames rather than improve motion.
