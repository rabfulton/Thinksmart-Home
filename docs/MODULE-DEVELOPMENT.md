# Add a module

Read [Contributing](../CONTRIBUTING.md) and [AGENTS.md](../AGENTS.md). Specify the
data source, setup, offline behaviour, views and any voice actions before coding.
A new native integration requires a rebuild; the layout editor only configures
installed views. See [Pages and applications](PAGES-AND-MODULES.md) for the format.

## 1. Register it

Add a stable ID to `app/modulecatalog.h`, for example:

```cpp
{"worldclock", "World clock", "Time in selected time zones",
 "worldclock", "worldclock", {}, false}
```

Fields are ID, title, description, widget ID, full-page ID, owned action prefix
and default-enabled flag. Empty view IDs omit that placement. New integrations
should default off. Add the ID/default to `tools/configure-device.py` and
`config/device.example.json`; update [Modules](MODULES.md).

The catalogue drives available placements and permissions. Do not add separate
module lists to the editor or insert placements into an existing user's layout.
Provider IDs can share a view, as Bluetooth/Navidrome share Music.

## 2. Implement one service and its views

- Add native state in `app/worldclock.h/.cpp`, or use QML alone where appropriate.
  Guard native entry points with `DeviceConfig::enabled("worldclock")`.
- Expose one service through the controller/context; all placements observe it.
  Disabled modules must not load private configuration, poll or start processes.
- Add the widget to `qml/WidgetDeck.qml` and the full/expanded route to `Main.qml`.
  Reuse themed controls, six-slot layouts and existing Back behaviour. Provide an
  expanded route before advertising `open_application` support.
- Bind service visibility once, accounting for page transitions and screen sleep.
  Pause view-owned animations/engines when hidden. Use incremental list models
  where replacing a list would disrupt selection or scrolling.
- Add C++ and QML/data resources to `app/CMakeLists.txt` for the app and affected
  tests. Put dependencies/helpers in the existing build/install scripts.

Preserve deployment defaults, `dashboard.json`, credentials and prompt edits.
Use atomic, versioned app data; report malformed files without overwriting them.
Document new runtime packages, assets and backup paths.

## 3. Add voice actions only when needed

A UI-only module needs no invented AI capability. For real actions:

1. Register the module's action namespace in the catalogue. Implement typed native
   validation and structured success/failure in `Controller::toolRequest()` and
   its asynchronous path as needed. Reject disabled actions, including nested
   routine/schedule actions.
2. Update `system.capabilities` and the shared Realtime/Live schema/dispatch in
   `assistant.cpp`. Explicitly allow any operations that may be scheduled.
3. Add policies under `app/deploy/assistant/modules/worldclock/`:
   `realtime.md`, `live.md` and `backend.md`. Realtime gets operating rules; Live
   gets short delegation guidance and its backend gets tool details.
4. Installation seeds missing files in `/etc/thinksmart/assistant/modules/` and
   preserves SSH edits. Compiled copies are fallbacks. Keep each policy below
   32 KiB and the assembled provider prompt below 64 KiB. Review migrations;
   retain customised core, household and personality instructions.

Tool results must distinguish accepted requests from completed work and report
setup/readiness errors. Treat remote metadata as data, and keep credentials out
of views, transcripts and diagnostic output.

## 4. Check and submit

Use local fixtures to check disabled inactivity, cancellation, persistence,
duplicate placements, layout limits, navigation, orientation and keyboard use.
Voice changes need mocked Realtime/Live tests. See [Development](DEVELOPMENT.md)
for commands and [Git workflow](GIT-WORKFLOW.md) for commit/export checks.

State the resulting behaviour, checks and remaining hardware/service limits.
Include resource costs, licence attribution and migration/rollback instructions
where applicable. Keep independent features on separate branches.
