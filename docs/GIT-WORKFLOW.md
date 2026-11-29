# Source, private data and Git

The ThinkSmart folder itself is the public Git checkout. Keep device credentials,
household prompts, personal notes, firmware images, game data and experimental
private tools in ignored private directories or outside the checkout. Never add the old private workspace's Git
history as a parent of a public commit.

See [Public and private material](PUBLIC-AND-PRIVATE.md) for the classification.
A completed module fix belongs in public source; only its private credentials
and device/account data belong outside Git.

A workspace can contain:

```text
thinksmart/           public repository; run git commands here
  app/ tools/ docs/   public source
  worktrees/          ignored feature working directories
  private/            ignored credentials/tools/archive (mode 700)
  admin.md            ignored private installation notes
```

Use ordinary `git status`, `git add`, `git commit` and `git push` directly in
that folder. Private files never need to be copied into a separate release repo.

Build outputs and downloaded dependencies remain ignored under each checkout's
`build/` and `upstream/`. They are not source or credentials. Existing builds in
an old workspace can be kept for rollback; configure fresh builds after moving
source because CMake caches contain absolute paths.

## Set up local paths and checks

For a fresh clone, install checks and resolve the private directory:

```sh
mkdir -p private
chmod 700 private
python3 tools/check-git.py --install-hooks
python3 tools/local_paths.py
```

The private-directory setting is local Git configuration; it is not committed
or pushed. Use an absolute path if sharing it between Git worktrees. The optional
`THINKSMART_PRIVATE_DIR` environment variable overrides that setting. Existing
standalone clones still default to `private/` inside the checkout.

The SSH helper, configuration creator, credential installers and optional game
packagers use this directory. Existing `ssh.env` overrides and prompt edits are
preserved. An optional local `thinksmart.legacyProjectDirectory` setting preserves
the `$project_dir` base used by older `ssh.env` files. New files should use
`$THINKSMART_PRIVATE_DIR` instead. Do not copy private prompts over the public
`app/deploy/assistant/household.md` template.

## Commit and push

```sh
git switch -c feature/my-change
# Edit source, then run the focused checks described in DEVELOPMENT.md.
git add app/example.cpp docs/EXAMPLE.md
git diff --cached
git commit -m "Describe the change"
git push -u origin feature/my-change
```

Use `git add -p` when separate changes share a file. Git handles blobs, trees,
commits and transfers; no manual GitHub object uploads are needed. Use the host's
existing Git authentication. Configure authentication separately if a new host
does not have access; never put a token in a remote URL.

The pre-commit hook checks the complete staged tree, exports a clean snapshot
with `tools/export-public.py` and scans that actual export. It rejects files
outside the public allowlist, private/generated paths, credential patterns,
personal household notes and symlinks. It checks staged contents even when the
working copy differs. Generated `PUBLIC_MANIFEST.json` belongs to exports and
does not need to be maintained in the source checkout.

The pre-push hook checks each outgoing commit, including earlier versions of
files subsequently deleted. This prevents an accidental secret from becoming
safe-looking merely because it was removed in a later commit. These checks help
catch mistakes; they do not replace reviewing diffs, licences and screenshots.
They are local hooks and must be installed in each fresh clone. Do not bypass
them to publish a private file or private history.

For a new or changed public screenshot, inspect the staged image, then record
the review of those exact bytes:

```sh
git add docs/screenshots/example.png
python3 tools/check-git.py --review-asset docs/screenshots/example.png
git commit -m "Update demonstration screenshot"
```

Changing the image again invalidates the recorded review. Review receipts are
stored in Git metadata and are not published. Unchanged public images retain
their existing review status.

## Keep unfinished features separate

```sh
git worktree add ../worktrees/my-feature -b feature/my-feature main
```

Make and test the change there. Each worktree has its own index and build output;
the local private-directory configuration and hook setting are shared. Merge or
cherry-pick a reviewed feature onto `main` when it is ready. Do not assemble
releases by repeatedly copying selected files from a mixed private workspace.

## Export an archive

```sh
python3 tools/export-public.py --output build/public/release
python3 tools/check-public.py build/public/release
```

The exporter creates a history-free allowlisted source archive with a generated
hash manifest. Use a clean, intended checkout and review binary assets before
distributing it. Exporting does not push or publish anything.

Run `python3 tools/test-git.py` and `python3 tools/test-public.py` when changing
the source/private boundary or hooks. Tests use temporary repositories, dummy
credentials and a fake SSH command; no device or paid API is contacted.
