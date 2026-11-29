# Contributing to ThinkSmart Home

ThinkSmart Home turns a small, existing device into a useful home appliance.
Its core is a native Qt dashboard that remains responsive, respects the user's
choices and runs within modest CPU, memory and storage limits. Optional media,
games, services and AI should fit around that core.

Bug reports, documentation, tests, usability improvements and new modules are
welcome. For a substantial feature, dependency or architectural change, start
with an issue describing the use case, proposed approach and resource costs.
Keep each pull request focused enough to review and test independently.

## Project standards

### Native, theme-aware and usable by touch

Build UI in Qt Quick and reuse `Theme`, `WidgetTile`, `UiButton`, `UiIcon` and
the existing layout patterns. Colours, text, icons, borders, selections and
disabled/error states must follow the selected theme and remain legible. Check
more than one theme, including contrast in selected and disabled states.

Check portrait and landscape with real touch interactions. Keep controls large
enough to tap, text readable and long content scrollable. Account for the
on-screen keyboard, loading states and error messages. Preserve circular page
navigation, vertical news scrolling and clear Back behaviour. Reuse appropriate
widget pages and respect the six-widget limit; users choose module placement.

### Modular features with clear ownership

Register integrations through the existing module catalogue, using stable IDs
and consistent configuration defaults. New integrations should be opt-in.
Several views of one module share one service, cache and lifecycle; adding a
second widget must not create another poller, player or engine.

A disabled module must stop its polling, processes and microphone activity,
release its resources, and omit its AI instructions and advertised tools.
Native dispatch must reject disabled actions even when called directly. Hiding
a view is separate from disabling a module. Runtime disabling does not remove
its code from the shared binary; optional engines and assets should be installed
only when needed.

For AI actions, implement typed native validation and permissions, usable
capability reporting, and the relevant Realtime, Live and backend instructions
together. Keep UI-only modules free of invented AI capabilities. See the
[module development guide](docs/MODULE-DEVELOPMENT.md) and
[pages and modules](docs/PAGES-AND-MODULES.md).

### Responsiveness and bounded resource use

Touch, navigation, volume and screen controls must remain responsive while a
service is slow or unavailable. Use asynchronous Qt I/O; keep blocking network
calls, process waits and expensive parsing or file work off the UI thread.
Show progress promptly, support cancellation where applicable and discard stale
results after a request is cancelled or its owner is disabled.

Bound request timeouts, retries, response sizes, caches and queues. Reuse data
and clients, respect service rate limits, and back off after failures. Avoid
unnecessary polling, repeated disk writes and excessive logging. Pause UI
animations and view-owned engines while hidden or asleep; give enabled services
an explicit refresh policy. Release timers, processes, audio and camera ownership
on stop, failure and disable, restoring the previous working state.

For changes affecting performance, report what was checked in idle and active
use, including navigation during the slow path. Distinguish measurements on the
device from host or headless results. Keep performance fixes scoped to the
observed problem.

### Few, justified dependencies

Prefer the existing C++17/Qt stack, reusable project code and installed system
facilities. A new library, daemon or framework needs a clear benefit and a
description of its runtime, memory, storage and maintenance costs. Keep optional
backends optional, and prefer shared implementations over per-view services.

Document package/build requirements and preserve licence notices. Pin and
verify downloaded source or asset archives using the existing build scripts.
Preserve the device's working graphics, audio and kernel drivers when adjusting
runtime packages. Building a feature must not silently provision an account,
start a paid service or add an always-running background process.

### Careful storage use on the device and host

The target device has only 8 GB of storage, shared with its OS and user data.
Report added installed size and ongoing cache growth when introducing a backend,
dataset, model or other substantial asset. Keep caches bounded and document how
users can remove optional data. Keep large model weights, media, firmware and
game packages out of the source repository.

Report peak host build/download space separately from installed device size.
Reuse current native and ARM64 build directories. After validation, remove
regenerable source/build caches, temporary exports, chroots and training data.
Preserve unique source changes, original recordings, final models, calibration
and verified recovery backups. Verify compressed firmware against the raw image
before removing the redundant raw copy; never clean a mounted firmware tree.

Aim for less than 2 GiB of disposable host data between tasks. Explain retained
large files and flag an operation before it exceeds 5 GiB of disposable data.
Use `python3 tools/clean-host.py` to preview known cleanup candidates; inspect
active jobs before adding `--apply`. Training and large downloads require a
deliberate decision about their cost and retained outputs. See
[host housekeeping](docs/DEVELOPMENT.md#host-disk-housekeeping).

### Privacy, user choice and safe upgrades

Generic module code is public; credentials and household data are private.
Use configuration templates and local fixtures. Keep real API keys, account
configuration, SSH/Wi-Fi credentials, prompts, recordings, saves and device
identities in the configured private directory or on the device. Keep private
directories mode 700 and credential files mode 600. Use demonstration data in
screenshots and inspect logs before sharing them. See
[public and private material](docs/PUBLIC-AND-PRIVATE.md).

Preserve layouts, settings, saved progress, credentials and SSH-edited prompts
on upgrades. Version persistent formats, validate inputs and save changes
atomically. A malformed configuration must fail safely without enabling a
disabled microphone or integration. Installation changes need a rollback path.
Inspect actual hardware and OS details; preserve calibration and identities.
Physical flashing requires explicit authorisation for the verified image and
target.

Cloud services remain optional. Enabling Assistant alone must not start a cloud
conversation. Paid API calls, real microphone/camera capture and device-changing
tests need explicit authorisation; normal development uses local mocks.

### Reliability when services fail

Make missing setup, unavailable servers and stale data visible. Preserve useful
cached data and its measurement time, and provide a clear recovery or retry
path. A request being accepted is not proof of successful playback, saving or
installation. Test slow replies, cancellation, malformed input and failure
recovery as well as the successful path. Keep SSH available as the independent
device recovery route.

### Tests, reproducibility and attribution

Build on the host with the documented Docker tooling. Run checks appropriate
to the change: focused module/configuration tests, both orientations for UI
changes, and mocked Realtime/Live tests for voice changes. Exercise disabled
inactivity and lifecycle cleanup when changing modules. Add regression coverage
for bugs and meaningful new behaviour; keep tests deterministic and independent
of real accounts, paid APIs and microphones.

State which checks passed and what remains unverified. A host build or mocked
test does not establish hardware graphics, audio, controller or network behaviour
on the device. See [development and tests](docs/DEVELOPMENT.md).

Our original code is MIT. Imported code, patches, dictionaries, artwork and
linked dependencies retain their own licences and attribution. Update
[THIRD_PARTY.md](THIRD_PARTY.md) and source/provenance notes when adding material.
Keep proprietary game assets and device-specific firmware out of public commits.

## Submitting a change

Read [AGENTS.md](AGENTS.md) and the relevant module guide before changing code.
Install the public-content checks once in a fresh clone:

```sh
python3 tools/check-git.py --install-hooks
git switch -c feature/describe-your-change
```

Use ordinary Git commits and push a branch to your fork for a pull request.
The hooks check staged contents and outgoing history, including deleted secrets,
and generate a checked public export. Review your diff as well; automated
checks support that review. Add a new host tool to the exporter's explicit
allowlist. Use [the Git workflow](docs/GIT-WORKFLOW.md) for screenshot review,
private paths and distributable archives. Keep this guide in public exports.

Include the following in the pull request:

- The user-visible problem and resulting behaviour, with a focused scope.
- Tests run and any hardware, service or failure paths still unverified.
- New dependencies, setup requirements and relevant CPU, memory, storage or
  background-work costs; say when the change has no runtime effect.
- Theme/orientation evidence for UI changes, using demonstration data, and any
  persistence migration or installation rollback instructions.

Coding-agent contributions follow the same requirements. Review generated code,
licences, behaviour and test evidence before submitting it.
