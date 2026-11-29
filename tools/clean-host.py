#!/usr/bin/env python3
"""Remove explicit regenerable host caches; dry run unless --apply is supplied."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent
GROUPS = {
    'builds': (
        'build/mame-src-arm64', 'build/mame2003plus-src-arm64', 'build/calls-kernel',
        'build/games-build-native', 'build/games-build-arm64',
        'build/games-src-native', 'build/games-src-arm64',
        'build/opengw-asan', 'build/opengw-bomb-work', 'build/opengw-camera-base',
        'build/opengw-camera-patch-check', 'build/opengw-camera-work',
        'build/opengw-camera-check', 'build/opengw-bomb-check',
        'build/puzzles-public-native', 'build/puzzles-public-arm64',
        'build/public-verify-native', 'build/public-verify-arm64',
        'build/controller-wake-public-native', 'build/home-native-audiobooks-proxy',
        'build/tvarchive-proxy-tests',
    ),
    'training': (
        '.venv-wake-training', '.venv-wake-data', '.venv-wake-tts',
        'build/wake-training/cache', 'build/wake-training/downloads',
        'build/wake-training/features', 'build/wake-training/generated',
        'build/wake-training/negatives', 'build/wake-training/subset-tmp',
        'build/wake-training/uv-metadata',
    ),
    'downloads': ('upstream/games', 'upstream/calls', 'upstream/miraclecast'),
    'firmware-work': (
        'build/debian/chroot', 'build/debian/cache', 'build/debian/mnt',
        'build/debian-thinksmart-2/chroot', 'build/debian-thinksmart-2/cache',
        'build/debian-thinksmart-2/mnt',
    ),
}


def mount_paths():
    def decode(path):
        return re.sub(r'\\([0-7]{3})', lambda m: chr(int(m[1], 8)), path)
    return [Path(decode(row.split()[4])) for row in Path('/proc/self/mountinfo').read_text().splitlines()]


def validate(root, relative, mounts):
    root = Path(root).resolve()
    if relative not in {p for paths in GROUPS.values() for p in paths}:
        raise ValueError('Path is not an explicitly disposable cache')
    target = root / relative
    if target.is_symlink() or target.resolve() != target or not target.is_relative_to(root):
        raise ValueError('Refusing a cache symlink or path outside this checkout')
    if any(p == target or p.is_relative_to(target) for p in mounts):
        raise ValueError('Unmount the firmware/build tree before cleanup')
    return target


def sizes(path):
    logical = allocated = 0
    for base, dirs, files in os.walk(path, followlinks=False):
        for name in files:
            p = Path(base) / name
            if p.is_symlink():
                continue
            stat = p.stat()
            logical += stat.st_size
            allocated += stat.st_blocks * 512
    return logical, allocated


def check_cached_repositories(path):
    for base, dirs, files in os.walk(path, followlinks=False):
        if '.git' not in dirs and '.git' not in files:
            continue
        marker = Path(base) / '.git'
        # uv uses a plain .git exclusion marker; it is not a source repository.
        if marker.is_file() and not marker.read_bytes().startswith(b'gitdir:'):
            continue
        result = subprocess.run(['git', '-C', base, 'status', '--porcelain', '--untracked-files=normal'],
                                capture_output=True, check=True)
        if result.stdout:
            raise ValueError('Cached source has local changes; preserve them before cleanup: ' + base)
        if '.git' in dirs:
            dirs.remove('.git')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--group', action='append', choices=GROUPS,
                        help='Select a cache group; default: builds only')
    parser.add_argument('--apply', action='store_true', help='Delete the listed cache paths')
    parser.add_argument('--keep', action='append', default=[], metavar='PATH',
                        help='Keep a cache path, for example one containing local source edits')
    args = parser.parse_args()
    groups = list(dict.fromkeys(args.group or ['builds']))
    candidates = [validate(ROOT, name, mount_paths()) for group in groups for name in GROUPS[group]
                  if name not in args.keep]
    # Refuse deleting anything tracked, even if somebody changed ignore rules.
    result = subprocess.run(['git', '-C', str(ROOT), 'ls-files', '-z', '--',
                             *[str(p.relative_to(ROOT)) for p in candidates]],
                            capture_output=True, check=True)
    if result.stdout:
        raise ValueError('A selected cache contains tracked source')
    for path in candidates:
        if path.exists():
            check_cached_repositories(path)
    total_logical = total_allocated = 0
    for path in candidates:
        if not path.exists():
            continue
        logical, allocated = sizes(path)
        total_logical += logical
        total_allocated += allocated
        print(f'{path.relative_to(ROOT)}: {logical / 2**30:.2f} GiB logical, '
              f'{allocated / 2**30:.2f} GiB allocated', flush=True)
        if args.apply:
            shutil.rmtree(path)
    print(f'{"Removed" if args.apply else "Selected"}: {total_logical / 2**30:.2f} GiB logical, '
          f'{total_allocated / 2**30:.2f} GiB allocated.')
    if not args.apply:
        print('Dry run only. Inspect active jobs/mounts, then add --apply to delete these caches.')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        raise SystemExit('Cleanup stopped: ' + str(error)) from None
