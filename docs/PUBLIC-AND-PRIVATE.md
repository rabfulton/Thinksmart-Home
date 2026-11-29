# What belongs in the public repository

All generic application and module source belongs in the public repository,
including VRM networking/recovery, UI, tests, documentation and reusable host
tools. A feature being unpublished does not make it private. Keep independent
work on branches while it is being developed, then merge completed changes.

| Material | Treatment |
| --- | --- |
| C++/QML application code, module logic, shaders, icons and tests | Public source |
| Generic build/install scripts, config templates and documentation | Public source; add new tools to the explicit exporter allowlist |
| Original game-launcher/integration code | Public source |
| Imported open-source patches, word lists and puzzle data | Public with their original licences and attribution |
| Screenshots using demonstration data | Public after visual review |
| API tokens, passwords, SSH keys, network enrolment and Wi-Fi credentials | Private directory only |
| Actual device/account configuration, household notes, contacts, personal prompts and saves | Private directory or device only |
| Personal recordings, voice previews, captures, device screenshots and installation receipts | Private/local data; excluded from exports |
| Purchased game assets/ROMs, firmware with device identities and calibration backups | Excluded from public distribution |
| Build outputs, downloaded dependencies, model weights and development caches | Ignored generated/downloaded data; not public source |
| Older private-workspace scripts, research notes and design drafts | Preserve locally; review for personal data/licensing before publishing useful generic material |

## VRM

Publish the complete generic VRM implementation, connection-recovery changes,
tests and documentation. Authentication is supplied at runtime; no personal key
belongs in the source. The public `config/vrm.example.json` has an empty token
and an example installation ID. The real token-bearing `vrm.json` stays in the
configured private directory, even though an installation ID is not itself an
authentication secret. Do not include household VRM readings or diagnostic
captures in demonstration screenshots or test fixtures.

## Public defaults and private overrides

Keep `app/deploy/assistant/household.md` as the blank public template. Keep a
user's personalised copy in their private directory/on the device; installers
preserve existing device prompt edits. Host voice previews are prepared into
the private directory's `voice-previews/` and optionally transferred during
installation. Do not replace a private credential file during a code upgrade.

Private-directory paths and Git authentication belong in local configuration,
not in committed files. Existing standalone clones can still use ignored
`private/`; a separated workspace configures an external directory. See
[Git workflow](GIT-WORKFLOW.md) and [Configuration](CONFIGURATION.md).

The exporter and Git hooks enforce an allowlist and check contents. Exclusion
by the old allowlist alone does not prove a file is sensitive: generic tools and
documentation can be added after review. Never import the old private Git
history to publish them.
