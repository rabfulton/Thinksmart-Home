#!/usr/bin/env python3
"""Offline checks for destructive-cleanup boundaries."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
import subprocess

spec = importlib.util.spec_from_file_location('clean_host', Path(__file__).with_name('clean-host.py'))
clean = importlib.util.module_from_spec(spec)
spec.loader.exec_module(clean)


class CleanupTests(unittest.TestCase):
    def test_private_data_and_final_outputs_are_never_candidates(self):
        with tempfile.TemporaryDirectory() as folder:
            for path in ('private', 'artifacts', 'build/home-arm64', 'build/debian/out',
                         'build/wake-training/sheila-v2', 'build/games-dist-arm64', '../other'):
                with self.assertRaises(ValueError):
                    clean.validate(Path(folder), path, [])

    def test_cache_symlink_cannot_delete_external_data(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / '.venv-wake-data').symlink_to('/tmp')
            with self.assertRaises(ValueError):
                clean.validate(root, '.venv-wake-data', [])

    def test_nested_mount_prevents_cleanup(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            with self.assertRaises(ValueError):
                clean.validate(root, 'build/debian/chroot', [root / 'build/debian/chroot/proc'])

    def test_ancestor_symlink_cannot_escape_checkout(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'build').symlink_to('/tmp')
            with self.assertRaises(ValueError):
                clean.validate(root, 'build/calls-kernel', [])

    def test_size_walk_does_not_follow_symlinks(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'source').write_bytes(b'abc')
            (root / 'external').symlink_to('/tmp', target_is_directory=True)
            self.assertEqual(clean.sizes(root)[0], 3)

    def test_modified_cached_source_is_preserved(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q', str(root)], check=True)
            (root / 'source.c').write_text('original')
            subprocess.run(['git', '-C', str(root), 'add', 'source.c'], check=True)
            subprocess.run(['git', '-C', str(root), '-c', 'user.name=Fixture',
                            '-c', 'user.email=fixture@example.invalid', 'commit', '-qm', 'Fixture'], check=True)
            clean.check_cached_repositories(root)
            (root / 'source.c').write_text('unique changes')
            with self.assertRaises(ValueError):
                clean.check_cached_repositories(root)
            self.assertEqual((root / 'source.c').read_text(), 'unique changes')

    def test_package_cache_exclusion_marker_is_not_a_git_repository(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / '.git').write_text('uv exclusion marker')
            clean.check_cached_repositories(root)


if __name__ == '__main__':
    unittest.main()
