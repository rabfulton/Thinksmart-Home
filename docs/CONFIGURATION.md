# Configuration

Keep local data outside the public source checkout. Set
`git config thinksmart.privateDirectory /path/to/your/private-directory` once,
or set `THINKSMART_PRIVATE_DIR` in the environment. Resolve the selected path
with `python3 tools/local_paths.py`; the fallback for existing standalone
installations is ignored `private/`. Keep the directory mode 700 and credential
files mode 600. The `private/...` paths below name files within this selected
directory. See [Git workflow](GIT-WORKFLOW.md).

Prepare your local settings without contacting a device:

```sh
python3 tools/configure-device.py --disable vrm --disable navidrome --disable jellyfin
```

This copies `config/device.example.json` to `device.json` in the selected private directory.
Edit the copy to select modules and set your weather name, latitude, longitude
and IANA timezone. `true`/`false` values are JSON booleans. Missing module flags
default to enabled for compatibility, except IPTV, Markets, Audiobooks, TV Archive,
Recipes, Calls, Screen Cast, Games and Puzzles which default to disabled. The example explicitly lists every module.

```sh
python3 tools/configure-device.py --config "$(python3 tools/local_paths.py)/device.json" --check
```

The installer deploys this non-secret file to `/etc/thinksmart/device.json`.
Changing it requires an app restart. Device-side edits in Settings → Pages &
modules save a separate `dashboard.json` override; it takes precedence over the
deployment module defaults and is preserved on upgrades. Invalid configuration disables optional
modules and displays an error, leaving SSH available to fix the file.

## SSH

Copy `config/ssh.env.example` to `private/ssh.env`. Supply your device's LAN or
tailnet address, administrative user and the path to your client SSH key. The
helper supports `THINKSMART_HOST`, `THINKSMART_USER`, `THINKSMART_SSH_KEY`,
`THINKSMART_KNOWN_HOSTS`, `THINKSMART_SSH_PORT` and optional
`THINKSMART_HOST_KEY_ALIAS`.

Verify the device's SSH fingerprint through your installation process. Establish
the initial trusted connection using your chosen known-hosts file; subsequent
helper connections require an existing match:

```sh
private_dir=$(python3 tools/local_paths.py)
mkdir -p "$private_dir"
chmod 700 "$private_dir"
ssh -i ~/.ssh/id_ed25519 -o UserKnownHostsFile="$private_dir/known_hosts" root@YOUR_DEVICE
./tools/thinksmart-ssh 'hostname'
```

## Credentials

Create only the files needed by your selected modules:

| Local file | Template | Installed file |
| --- | --- | --- |
| `private/voice.json` | `config/voice.example.json` | `~thinksmart/.config/ThinkSmart/Home/voice.json` |
| `private/media.json` | `config/media.example.json` | `~thinksmart/.config/ThinkSmart/Home/media.json` |
| `private/vrm.json` | `config/vrm.example.json` | `~thinksmart/.config/ThinkSmart/Home/vrm.json` |

These local files are ignored. Use mode 600 and fill credentials in your editor,
not chat. Device files are owned by `thinksmart:thinksmart`, mode 600.
Navidrome/Jellyfin and VRM do not require an OpenAI key. Disabling Assistant stops
its microphone and API activity. OpenAI keys are needed only for cloud voice.

Music and Video connections can also be edited on the device: **Settings →
Pages & modules → Music / Navidrome or Video / Jellyfin → Edit**. Enter the full
server URL (including `http://` or `https://` and any port). Navidrome accepts
an account/password or API key. Jellyfin accepts an account/password or a user
access token; account login saves its issued token, not the password, and detects
the user ID automatically. A Tailscale server address works when reachable from
the device; if a short hostname does not resolve, use its tailnet IP or full DNS
name. HTTP requires the explicit private-network option.

**Test connection** checks access without saving. **Save & restart** first
checks access, then atomically updates only that service in the private
`media.json` and restarts the dashboard, stopping current playback/conversation.
Other connections, prompts and the page layout are preserved. Back discards
unsaved edits. Saved secrets are never displayed; a blank credential keeps the
saved one only for the same server/account. Changing server requires a new
credential. Connections are not periodically tested in the background.

`voice.json` supplies defaults; saved UI model and per-model voice selections
take priority. GPT Live uses `gpt-live-1.1`; saved `gpt-live-1` selections are upgraded
automatically and its voice preference is retained. Version 1 is no longer a
selectable model. Supported model IDs come from `VoiceAssistant::models()`; check
availability in your own API account. New API protocols need an implementation,
not just a model-name edit.

## Prompts and personalisation

On the device, edit `/etc/thinksmart/assistant/`:

- `live.md`: conversation, interruptions and delegation.
- `backend.md`: GPT Live reasoning/tool workflows.
- `system.md`: Realtime instructions.
- `household.md`: your household notes, initially blank of personal facts.
- `personalities/*.md`: selectable personalities named by filename.
- `wakeword.json`: local wake sensitivity.

Live gets its policy, personality and household notes. Its backend gets the
backend policy and household notes. Realtime gets system/personality/household.
The application also supplies the configured location and enabled capabilities.
Keep Live's SpawnThinking policy headings intact. Files reload at each new
conversation; Settings → Reload updates the personality list. No build is needed.

Prompt files use UTF-8, at most 32 KiB each and 64 KiB per assembled prompt.
Keep them readable by `thinksmart` and private. Upgrades seed missing defaults
and preserve existing prompts. See [ADMIN.md](ADMIN.md) for all file locations.

Learned facts and conversation handoffs use
`/var/lib/thinksmart-home/personal/memory.md` (mode 600, 8 KiB / 32 entries).
A separate RAM buffer carries up to two recent exchanges for 15 minutes.
`recentContext` (default true) controls that buffer; `realtimeTranscriptionModel`
(default `gpt-transcribe`) in private `voice.json` supplies Realtime user captions
with additional transcription usage. Live uses its existing captions. Set the
model to an empty string to avoid Realtime transcription, or set `recentContext`
to false to disable recent history entirely. No extra summarising model is used.
Sheila can list/add/patch/remove learned entries; Assistant settings has a confirmed
**Reset memory** button. This is separate from your SSH-edited household file.
See [voice memory](VOICE.md#recent-context-and-learned-memory) for the format and limits.

Themes, notes, routines and schedules live in
`/var/lib/thinksmart-home/personal/`. They can be edited by the built-in assistant
or over SSH and survive application upgrades. See [personal actions](PERSONAL.md).
Cycle through themes with the **Theme** button in **Settings → Display settings**.
Changes preview immediately; **Save** keeps the choice and **Cancel** restores it.

TV Archive is an optional `tvarchive` widget, off by default. Add it to an existing
page after enabling it. Its progress, autoplay and optional module-only proxy are
described in [TV-ARCHIVE.md](TV-ARCHIVE.md).

Weather location can also be changed on the device: **Weather → Location**. The
selection is saved separately in `~thinksmart/.config/ThinkSmart/Home/weather.json`
and takes precedence over the installed default. See [Weather](WEATHER.md).

## Private calling peers

Calls is optional and off by default. Its saved peer list is in
`/var/lib/thinksmart-home/.config/ThinkSmart/Home/calls.json` (mode 600).
Use the [Calls installer and camera guide](CALLS.md) so the root firewall
allowlist agrees with the configured Tailscale addresses. No SIP account or
AI credential is needed for device-to-device calls. Add/edit/delete contacts in
the Calls view; its gear sets the ringtone and outgoing resolution (default
1024×768 at 15 fps). The saved `ringtone` and `resolution` fields share calls.json
with `localAddress` and `peers`. The installed systemd path unit reapplies the
peer firewall automatically. Backend upgrades preserve this file.
