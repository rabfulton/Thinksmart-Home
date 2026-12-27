# Private device-to-device calls

Calls connects saved ThinkSmart peers over Tailscale using Baresip 4.13.0.
It needs no SIP provider or public port forwarding and is disabled by default.
Start with audio between two configured devices; add the optional camera stack
below for video. Android Baresip+ support is experimental.

![Calls screen with a demonstration contact](screenshots/calls.png)

## Using Calls

After installing the backend, enable Calls in **Settings → Pages & modules**.
Select a contact, choose **Video** if wanted, and tap **Call**. Incoming calls offer
**Audio only**, **Answer with video** and **Decline**; answering never starts video
automatically. Active calls have microphone/speaker mute, volume and Hang up.

The local preview uses 640×480 at 15 fps, stays on this device and opens no
microphone or network call. It stops when you leave Calls, disable Video, sleep
the screen or start/receive a call. The lens cover must be open; tap **Preview**
to retry after opening it. Pictures retain their proportions in both orientations.

Use **+** to add a contact's name and Tailscale IPv4 address. **SIP port** defaults
to 5060; **…** edits or deletes the selected contact. Up to 16 contacts are saved.
Removing the last contact closes incoming call ports. Call settings offers ring
tones and outgoing video at 640×480, 1024×768 (default) or 1280×960, all at 15 fps.
Changes apply to the next call.

Calls stops media playback and pauses Sheila's microphone; wake listening resumes
afterwards if Assistant is enabled. Calls also works with Assistant disabled.
Human call audio never goes to the speech API or Assistant memory. There is no
recording or auto-answer. Disabling Calls and restarting stops its backend,
listener and capture. Sheila can open Calls; placing calls uses touch controls.

## Backend and peer setup

Inspect both devices using [Installation](INSTALL.md). Get each actual
`tailscale ip -4` address and confirm mutual connectivity. Tailnet ACLs must allow
UDP 5060 and UDP 40000–40015 between peers. Tailscale encrypts transport; Calls
does not separately enable SIP TLS/SRTP. Do not expose these ports publicly.

Build on the host with Docker:

```sh
./tools/build-calls.sh
```

The pinned backend needs FFmpeg, ALSA, Opus, GStreamer and WebRTC AEC at runtime.
See [Third-party notices](../THIRD_PARTY.md) before distributing binaries.

Copy [calls.example.json](../config/calls.example.json) into ignored `private/`
as `calls.json`, mode 600. Fill in this device's address and its peers; reverse
the addresses on the other device. Contact IDs must be unique. An optional
`"port": 50600` selects that peer's destination port; local SIP remains 5060.

```sh
./tools/install-calls.py --config private/calls.json --ssh-wrapper ./tools/thinksmart-ssh
```

Use the inspected SSH wrapper for each device. The installer checks the local
Tailscale address and runtime dependencies, then installs:

| Path | Purpose |
| --- | --- |
| `/usr/local/libexec/thinksmart-calls/baresip` | Unprivileged backend |
| `~thinksmart/.config/ThinkSmart/Home/calls.json` | Contacts/preferences; mode 600 |
| `/usr/local/libexec/thinksmart-calls-firewall` | Root-only peer firewall manager |
| `thinksmart-calls-firewall.service` | Apply peer restrictions at boot |
| `thinksmart-calls-update.path` / `.service` | Apply saved changes |
| `/run/thinksmart-calls-firewall.ready` | Applied-configuration acknowledgement |
| `/run/thinksmart-ui/calls/` | Private temporary configuration/video frame |

The installer preserves an existing `calls.json` and prints a rollback path.
Install the dashboard separately, then enable Calls; module selection, layout
and boot configuration are preserved. Remove Calls before rolling back its backend.

Only saved peers can call. Firewall setup preserves other rules and refuses
unknown default-drop chains for inspection. Calling stays offline until the
firewall acknowledges the saved settings; failed changes show an error and can
be retried. SSH edits are supported; restart the dashboard afterwards.

## Android with Baresip+

Audio in both directions and video negotiation were tested with Baresip+ 83.1.13
on Android 16. Verify your own phone, including locked-screen/background incoming
calls. This is a direct tailnet account; no provider registration is needed.

1. Connect both endpoints to the same tailnet and inspect their actual IPv4
   addresses. A carrier address beginning with `100.` is not necessarily the
   Tailscale address.
2. In Baresip+ Settings, choose IPv4 and set **Listen Address** to
   `YOUR_PHONE_TAILNET_IP:50600`; restart when prompted. The tested phone refused
   5060. An empty address chooses changing ports and is unsuitable for contacts.
3. Save and select an account with SIP URI
   `sip:thinksmart@YOUR_PHONE_TAILNET_IP:5060`. Leave **Register** off, passwords
   and proxies empty, and Media encryption / Media NAT traversal unset.
4. Turn **Check Origin** off. If hidden, temporarily enable Register, disable
   Check Origin, then disable Register again **before saving**. Otherwise direct
   incoming calls can receive `403 Forbidden`.
5. Save the phone as a Lenovo contact with its tailnet address and port **50600**.
   This also permits it through the peer firewall. Local Lenovo SIP/RTP ports
   remain unchanged.
6. On the phone, call `sip:thinksmart@YOUR_LENOVO_TAILNET_IP:5060`. The handset
   places/answers audio; the camera places/answers video. Explicitly answer with
   video at the other endpoint.

Tailnet ACLs must also permit the phone's signalling and negotiated media ports.
This account has no SIP authentication: restrict it through tailnet policy.
Keep normal SIP tracing disabled and back up the account before replacing the app.

Known limitation: the tested phone showed a correct central picture with noisy
letterbox areas. A client renderer fix has not been verified.

## Optional CD-18781Y camera stack

Calls uses libcamera's GPU ISP and Qualcomm Venus H.264 hardware codecs with a
userspace [compatibility patch](../app/calls/patches/baresip-venus.patch). The
verified default is 1024×768 at 15 fps. Sustained 30 fps is unverified. Working
graphics, playback and audio drivers must be preserved.

If the base image already provides a working camera (such as upstream v0.6
with `CAMERA=1`), skip preparation, trial and commit. Check the sensor,
DMA heap permissions and unprivileged capture before enabling video.

Preparation is restricted to the inspected **Himax CD-18781Y**, kernel
**7.1.3-msm8953**, and the exact original DTB checksum. Other variants need their
own validation. Read the pinned [upstream camera research and licensing](https://github.com/m0s4ik/thinksmart-view-debian/tree/0b481a39d1fd0c223efa1851bc79f3df48782450/driver/s5kc505a).
Do not change sensor power rails.

```sh
./tools/build-calls-camera.sh
./tools/install-calls-camera.py prepare --ssh-wrapper ./tools/thinksmart-ssh
./tools/install-calls-camera.py trial --ssh-wrapper ./tools/thinksmart-ssh
```

The builder checks original and camera DTB hashes. Prepare installs the verified
module, camera DTB and libcamera 0.8 with its matching IPA and GStreamer
packages from trixie-backports, refusing upgrades/removals of existing
packages. It preserves the current boot selection and blacklists sensor autoload.
Trial selects the camera DTB and `cma=128M` for the next boot and enables automatic
boot-configuration restoration. It does not reboot or alter raw partitions or
calibration.

Arrange the reboot, one device at a time. Verify that restoration succeeded and
original `extlinux.conf` is restored **before** manually running
`modprobe s5kc505a`. Keep the cover closed until deliberately testing. Verify the
sensor chip ID and unprivileged discard-sink capture; keep personal images out
of the repository. After a successful trial:

```sh
./tools/install-calls-camera.py commit --ssh-wrapper ./tools/thinksmart-ssh
```

Commit selects the tested camera DTB for future boots and removes the temporary
autoload blacklist. Record the printed rollback path privately. To revert, run
that rollback script and reboot; the original DTB is preserved. Helper packages
may remain. A kernel failure before restoration can require physical recovery.

Capture requires a readable, open lens-cover switch. Closing it stops capture;
a fresh Video call is needed to restart. The switch is a software signal, not
a sensor-power disconnect.

## Verification

Use the mocked [development checks](DEVELOPMENT.md) first. Real microphone/camera
calls need authorisation. Synthetic audio/video does not establish physical
capture, echo cancellation or lens-cover behaviour.

Two Himax CD-18781Y units on Debian 13 / kernel `7.1.3-msm8953` were checked for
local preview, two-way 1024×768/15 fps hardware video, controls and microphone/wake
handover. Long calls, Android background reception and other variants remain
unverified. Check received frame progress; an open hardware codec alone does not
prove successful playback.
