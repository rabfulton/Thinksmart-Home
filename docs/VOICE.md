# Voice and wake word

Assistant supports the Realtime and GPT Live models offered in Settings. It
requires your API account and key. Each model remembers its selected voice.
Enabling Assistant permits local wake listening; **Start** or **“Sheila”** opens
a cloud conversation. Audio is sent to the provider during active conversations.
Disabling Assistant stops local listening and conversations.

![Assistant ready to start a conversation](screenshots/assistant.png)

Local wake detection pauses during a conversation and resumes afterwards when
Assistant remains enabled. Speech interruptions during a conversation use the
selected provider's turn detection. The audio path supports echo cancellation
and media ducking.

## Build and install

Build the dashboard first using [Installation](INSTALL.md), then build the helpers:

```sh
./tools/build-audio.sh
./tools/build-wakeword.sh
./tools/build-shared-audio.sh
```

The wake build verifies pinned libraries/models. Public setup uses the phonetic
Sheila model; personalised models and recordings are not included. Optional local
test clips can go in private `wakeword/fixtures/{sheila,unrelated}.wav`.

Inspect the device's working audio setup before installing. Shared audio needs
PipeWire, WirePlumber, ALSA PipeWire plugins, SpeexDSP and WebRTC audio processing,
plus the device image's physical `speaker` PCM and microphone input. The installer
backs up routing and provides rollback.

```sh
./tools/install-wakeword.sh
./tools/install-shared-audio.sh
```

Create the configured private directory's `voice.json` from
`config/voice.example.json`, mode 600. Fill credentials privately, inspect changes,
then run `tools/install-voice.sh`; it also redeploys the launcher. Existing
credentials and SSH-edited prompts must be preserved. Test local audio/wake first;
paid conversations and real microphone tests require authorisation.

## Everyday controls

- **Activation sound** plays a short local tone when a wake detection starts a
  conversation. Manual Start does not play it.
- **Wake sensitivity:** lower values reduce false wakes; higher values make
  activation easier. Default reloads the configured threshold. Settings cannot
  be changed during a conversation. TV audio can cause false activations;
  echo cancellation covers the device's own speaker, not another television.
- Say **“go to sleep”** to end the conversation without disabling future wake
  listening. This leaves the screen and media selection unchanged. Stop also
  ends the session. Quiet timeout is eight seconds after activity finishes;
  active speech, answers and tool work are protected from that timeout.
- A wake-opened conversation returns to the previous view when finished. Opening
  another app keeps that new view on screen. **“Open chess”**, for example,
  opens an enabled app without changing its placement.

The model may end a false activation silently. This is model judgement, not
reliable identification of a speaker or television. For unexpected cutoffs,
inspect `lastStop`, `lastResponse` and `lastInterrupt` in local `status`; they
contain diagnostic codes/timings, not transcripts. See [Administration](ADMIN.md).

## Prompts and local settings

See [Configuration](CONFIGURATION.md) for provider, personality and household
prompt files. Files reload for new conversations. Module instructions/tools are
included only when their modules are enabled.

Wake defaults are in `/etc/thinksmart/assistant/wakeword.json`. The UI stores
`assistant/wakeThreshold` and `assistant/wakeSoundEnabled` overrides in `Home.conf`.
The public phonetic detector and optional trained streaming detector have
different model settings; retain the installed configuration when upgrading.

## Voice previews

Voice previews play locally without opening a conversation or microphone.
Missing samples do not prevent selecting a voice. To prepare permitted personal
clips, place `<voice>.wav` in private `voice-preview-inputs/` and run
`python3 tools/prepare-voice-previews.py`. Clips must be at most twelve seconds.
The prepared files go in private `voice-previews/`. Playback stops on navigation, screen
sleep and before conversation startup.

## Recent context and learned memory

New conversations use new cloud sessions. A temporary, device-wide buffer can
carry the last two completed requests and answers for up to fifteen minutes.
It contains text only, stays in RAM and clears on restart, Assistant disable or
**Reset memory**. Notes dictation does not use it. This context is sent to the
selected provider; it does not identify household members.

Realtime requests input transcription when recent context is enabled, adding
transcription usage. Configure private `voice.json`:

```json
{
  "recentContext": true,
  "realtimeTranscriptionModel": "gpt-transcribe"
}
```

Set `recentContext` to false to disable/clear it and avoid enabling that
transcription. An empty transcription model leaves Realtime input transcription
off. Start a new session after configuration edits.

For longer-term preferences, ask **“remember …”**. Selected facts are stored in
`/var/lib/thinksmart-home/personal/memory.md` and sent as context to subsequent
conversations. Saving is model judgement; use [household notes](CONFIGURATION.md)
for important fixed information. Memory is separate on each device. Do not store
credentials; neither background speech nor dictated/quoted material should be
learned as personal facts.

**Assistant settings → Reset memory** confirms before clearing learned memory and
temporary context. It leaves notes, recipes and prompts intact. Context already
sent to an active provider is removed at the next conversation.

SSH edits use UTF-8 Markdown with `## entry_id` headings. Keep ownership
`thinksmart`, file mode 600 and directory mode 700. Limits are 8 KiB total,
32 entries and 1 KiB per entry; excessive or malformed files are preserved.
Back up the personal directory to retain memory and other personal data.
