#!/usr/bin/env python3
"""Resolve host-only paths without storing machine configuration in source."""
import argparse
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parent.parent


def configured_path(key, default, root=None, environment=None):
    root = Path(root or ROOT).resolve()
    value = os.environ.get(environment) if environment else None
    if not value:
        result = subprocess.run(['git', '-C', str(root), 'config', '--get', key],
                                capture_output=True, text=True)
        value = result.stdout.strip() if result.returncode == 0 else None
    path = Path(value).expanduser() if value else Path(default)
    return (root / path).resolve()


def private_dir(root=None):
    return configured_path('thinksmart.privateDirectory', 'private', root,
                           'THINKSMART_PRIVATE_DIR')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--legacy-root', action='store_true',
                        help='Compatibility base for existing SSH env files')
    args = parser.parse_args()
    print(configured_path('thinksmart.legacyProjectDirectory', '.', ROOT)
          if args.legacy_root else private_dir())
