# Git and private files

The ThinkSmart folder is the public Git checkout. Use ordinary Git commits and
pushes there. Keep machine configuration and personal data outside tracked source.

## Public and private files

| Material | Location |
| --- | --- |
| Generic application/module code, tests, tools and documentation | Public repository |
| Imported code, word lists and puzzle data | Public with original licences/attribution |
| Screenshots using demonstration data | Public after visual review |
| Credentials, device/account configuration, prompts, contacts, saves and recordings | Configured private directory or device |
| Purchased assets/ROMs, firmware identities and calibration backups | Private; excluded from distribution |
| Binaries, model weights, downloaded sources and caches | Ignored `build/`, `upstream/` or private storage |

All generic VRM code is public; the real token and household readings are private.
The public `household.md` remains a blank template. Preserve users' device prompt
edits and credentials on upgrades. Never import private workspace Git history.

## Set up paths and checks

```sh
mkdir -p ../private
chmod 700 ../private
git config thinksmart.privateDirectory "$(cd ../private && pwd)"
python3 tools/check-git.py --install-hooks
python3 tools/local_paths.py
```

`THINKSMART_PRIVATE_DIR` overrides the local Git setting. Existing standalone
clones fall back to ignored `private/`. Use mode 600 for credential files; do
not put tokens in Git URLs. See [Configuration](CONFIGURATION.md).

## Commit and push

```sh
git switch -c feature/my-change
# Make changes and run the relevant checks.
git add app/example.cpp docs/EXAMPLE.md
git diff --cached
git commit -m "Describe the change"
git push -u origin feature/my-change
```

Use `git add -p` to separate changes sharing a file. Keep independent unfinished
features on their own branches or worktrees:

```sh
git worktree add ../worktrees/my-feature -b feature/my-feature main
```

The pre-commit hook checks the staged source and a clean export. The pre-push
hook checks every outgoing commit, including content later deleted. Hooks must
be installed in each fresh clone; do not bypass them. New host tools need an
entry in `tools/export-public.py`.

For a changed screenshot, inspect the staged image and record its exact bytes:

```sh
git add docs/screenshots/example.png
python3 tools/check-git.py --review-asset docs/screenshots/example.png
```

Changing the image invalidates its review. Receipts stay in local Git metadata.

## Export an archive

```sh
python3 tools/export-public.py --output build/public/release
python3 tools/check-public.py build/public/release
```

Exports contain allowlisted source and a generated hash manifest, without Git
history or private data. Review the result before distributing it; exporting
does not publish it. Run `tools/test-git.py` and `tools/test-public.py` when
changing the hooks or source/private boundary.
