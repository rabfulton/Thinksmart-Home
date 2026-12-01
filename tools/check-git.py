#!/usr/bin/env python3
"""Check staged source or outgoing Git history using the public export checks."""
import argparse
import ast
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / 'tools' / (name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def git(repo, *args, data=None):
    return subprocess.check_output(['git', '-C', str(repo), *args], input=data,
                                   stderr=subprocess.PIPE)


def receipt_path(repo):
    path = Path(git(repo, 'rev-parse', '--git-path', 'thinksmart-reviewed-assets.json').decode().strip())
    return path if path.is_absolute() else Path(repo) / path


def entries(repo, revision=None):
    command = ('ls-tree', '-r', '-z', revision) if revision else ('ls-files', '--stage', '-z')
    result = {}
    for row in git(repo, *command).split(b'\0'):
        if not row:
            continue
        info, name = row.split(b'\t', 1)
        fields = info.decode().split()
        mode, sha = (fields[0], fields[2]) if revision else fields[:2]
        if not revision and fields[2] != '0':
            raise ValueError('Resolve merge conflicts before committing')
        result[name.decode('utf-8')] = (mode, sha)
    return result


def review_asset(repo, name):
    row = entries(repo).get(name)
    if not row or not name.startswith('docs/screenshots/') or not name.endswith('.png') or row[0] != '100644':
        raise ValueError('Stage a regular public screenshot before recording its visual review')
    path = receipt_path(repo)
    reviewed = json.loads(path.read_text()) if path.exists() else []
    path.write_text(json.dumps(sorted(set(reviewed) | {row[1]})) + '\n')
    path.chmod(0o600)


def inspect(repo, revision=None, parent='HEAD'):
    exporter, checker = load('export-public'), load('check-public')
    rows = entries(repo, revision)
    issues = []
    try:
        previous = entries(repo, parent)
    except subprocess.CalledProcessError:
        previous = {}
    path = receipt_path(repo)
    reviewed = set(json.loads(path.read_text())) if path.exists() else set()
    with tempfile.TemporaryDirectory(prefix='thinksmart-git-check-') as directory:
        snapshot = Path(directory)
        for name, (mode, sha) in rows.items():
            relative = Path(name)
            if relative.is_absolute() or '..' in relative.parts or mode not in {'100644', '100755'}:
                issues.append(f'{name}: only regular source files may be committed')
                continue
            target = snapshot / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(git(repo, 'cat-file', 'blob', sha))
            target.chmod(0o755 if mode == '100755' else 0o644)
            if name.endswith('.png') and previous.get(name) != (mode, sha) and sha not in reviewed:
                issues.append(f'{name}: record visual review of this staged image with --review-asset')
        exporter.ROOT = snapshot
        if revision:
            # Keep today's public policy, but do not require tools introduced
            # after this commit. Read its declaration without executing old code.
            tree = ast.parse((snapshot / 'tools/export-public.py').read_text())
            declaration = next((node.value for node in tree.body if isinstance(node, ast.Assign)
                                and any(isinstance(target, ast.Name) and target.id == 'TOOLS'
                                        for target in node.targets)), None)
            declared_tools = ast.literal_eval(declaration)
            if not isinstance(declared_tools, (tuple, list)) or not all(isinstance(name, str) for name in declared_tools):
                raise ValueError('Historical export tool declaration must be a literal list')
            exporter.TOOLS = tuple(name for name in exporter.TOOLS if name in declared_tools)
        allowed = {p.relative_to(snapshot).as_posix() for p in exporter.files()}
        allowed |= {'.gitignore', '.dockerignore', 'PUBLIC_MANIFEST.json'}
        for name in rows.keys() - allowed:
            issues.append(f'{name}: outside the public source allowlist')
        household = snapshot / 'app/deploy/assistant/household.md'
        if household.exists() and household.read_text() != exporter.HOUSEHOLD_DEFAULT:
            issues.append('app/deploy/assistant/household.md: keep personal notes in the private directory')
        issues += checker.inspect(snapshot)
        if not issues:
            # Exercise the same exporter and scan the actual history-free result.
            destination = snapshot / 'build/public/git-check'
            exporter.export(destination)
            issues += checker.inspect(destination)
    return issues


def outgoing(repo, updates):
    commits = set()
    zero = '0' * 40
    for update in updates:
        local_ref, local_sha, remote_ref, remote_sha = update.split()
        if local_sha == zero:
            continue
        args = ('rev-list', local_sha, '--not', '--remotes') if remote_sha == zero else (
            'rev-list', remote_sha + '..' + local_sha)
        commits.update(git(repo, *args).decode().splitlines())
    return sorted(commits)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--staged', action='store_true')
    parser.add_argument('--pre-push', action='store_true')
    parser.add_argument('--review-asset', metavar='PATH')
    parser.add_argument('--install-hooks', action='store_true')
    args = parser.parse_args()
    if sum(bool(x) for x in vars(args).values()) != 1:
        parser.error('Choose exactly one action')
    repo = Path(git(ROOT, 'rev-parse', '--show-toplevel').decode().strip())
    if args.install_hooks:
        current = subprocess.run(['git', '-C', str(repo), 'config', '--get', 'core.hooksPath'],
                                 capture_output=True, text=True)
        if current.returncode == 0 and current.stdout.strip() != 'tools/git-hooks':
            raise ValueError('Existing core.hooksPath must be integrated explicitly')
        git(repo, 'config', 'core.hooksPath', 'tools/git-hooks')
        print('Installed public-source pre-commit and pre-push checks.')
        return
    if args.review_asset:
        review_asset(repo, args.review_asset)
        print('Recorded review of the exact staged image contents.')
        return
    if args.pre_push:
        problems = []
        for commit in outgoing(repo, sys.stdin.read().splitlines()):
            problems += [commit[:12] + ': ' + issue for issue in inspect(repo, commit, commit + '^')]
    else:
        problems = inspect(repo)
    for problem in problems:
        print(problem, file=sys.stderr)
    if problems:
        raise SystemExit(1)
    print('Public source checks passed.')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        # Git command errors can contain file contents: report only the error type.
        print('Public source check failed: ' + type(error).__name__, file=sys.stderr)
        raise SystemExit(1) from None
