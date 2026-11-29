# Contributing

ThinkSmart Home is a native home appliance for modest hardware, including an
8 GB device. Changes should make it more useful without making it slower,
heavier or harder to maintain. Keep each contribution focused; discuss substantial
features or dependencies in an issue first.

## Project standards

- **Native, themed touch UI.** Reuse Qt Quick, `Theme`, `WidgetTile`, `UiButton`
  and `UiIcon`. Check readable text, contrast, touch targets and scrolling in
  portrait and landscape with more than one theme. Preserve circular page
  navigation, vertical news scrolling, Back behaviour and the six-widget limit.
- **Modularity.** Register integrations in the module catalogue. New integrations
  should be opt-in. Share one service across views; disabling a module must stop
  its background work and remove its AI tools and instructions. Native dispatch
  must reject disabled actions. Runtime disabling does not remove compiled code.
- **Responsiveness.** Keep blocking I/O and expensive work off the UI thread.
  Bound requests, retries, caches and queues. Support cancellation, discard stale
  results and release timers, processes and audio ownership when no longer needed.
  Show useful progress and recovery when services fail.
- **Few dependencies.** Prefer the existing C++17/Qt stack. Justify a new package
  with its runtime, memory, storage and maintenance costs. Keep optional engines
  and assets optional; preserve working device graphics and audio drivers.
- **Careful resource use.** Bound device caches and avoid repeated writes or
  unnecessary polling. Reuse the current native/ARM64 build directories. Estimate
  large downloads/builds first and clean regenerable intermediates after checking
  them. See [host housekeeping](docs/DEVELOPMENT.md#host-disk-housekeeping).
- **Privacy and safe upgrades.** Keep credentials and household data private.
  Preserve settings, prompts, layouts and saved progress. Use versioned data and
  atomic writes, preserve malformed files, and provide installation rollback.
  See [public and private files](docs/GIT-WORKFLOW.md#public-and-private-files).
- **Honest verification.** Use local fixtures and mocked voice protocols. Paid
  API calls and real microphone/camera tests need authorisation. Report which
  checks passed and what remains unverified; host tests do not prove hardware
  behaviour. See [Development](docs/DEVELOPMENT.md).
- **Licences.** Original code is MIT. Imported code, data and artwork keep their
  licences and attribution; update [THIRD_PARTY.md](THIRD_PARTY.md).

## Documentation

Write for the reader's task. Lead with the action, requirements and relevant
limits. Keep each procedure in one place and link to it elsewhere. Put build/test
commands in Development and implementation explanations beside the code or tests.
Do not append task histories, exhaustive test inventories, generation prompts or
incidental algorithm details to user guides. Retain necessary source attribution,
setup, recovery and compatibility information. Remove stale instructions when
behaviour changes.

## Submit a change

Read [AGENTS.md](AGENTS.md) and the relevant module guide. Install the public-source
checks once, then use ordinary Git:

```sh
python3 tools/check-git.py --install-hooks
git switch -c feature/my-change
# Make the change and run its focused checks.
git add app/example.cpp docs/EXAMPLE.md
git diff --cached
git commit -m "Describe the change"
git push -u origin feature/my-change
```

The hooks check staged and outgoing contents. Keep private history out of public
commits and add new host tools to the exporter's allowlist. Inspect changed
screenshots and record their staged review as described in
[Git workflow](docs/GIT-WORKFLOW.md).

A pull request should state the resulting behaviour, relevant checks, unverified
limits, and any new dependencies, resource costs or migration/rollback steps.
For a new integration, follow [Module development](docs/MODULE-DEVELOPMENT.md).
