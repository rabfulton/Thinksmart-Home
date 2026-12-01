#!/usr/bin/env python3
"""Offline regressions for source/history boundaries and external private paths."""
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import wave
from unittest.mock import patch

import local_paths


def module(name):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).with_name(name + '.py'))
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


guard, exporter = module('check-git'), module('export-public')


class GitTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.storage = tempfile.TemporaryDirectory(prefix='thinksmart-git-tests-')
        cls.base = Path(cls.storage.name) / 'base'
        cls.base.mkdir()
        for source in exporter.files():
            target = cls.base / source.relative_to(exporter.ROOT)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
        (cls.base / '.gitignore').write_text('/private/\n/build/\n__pycache__/\n')
        cls.command(cls.base, 'init', '-q', '-b', 'main')
        cls.command(cls.base, 'config', 'user.name', 'Fixture')
        cls.command(cls.base, 'config', 'user.email', 'fixture@example.invalid')
        cls.command(cls.base, 'add', '--all')
        cls.command(cls.base, 'commit', '-qm', 'Public fixture')

    @classmethod
    def tearDownClass(cls):
        cls.storage.cleanup()

    @staticmethod
    def command(repo, *args):
        return subprocess.check_output(['git', '-C', str(repo), *args], stderr=subprocess.PIPE).decode().strip()

    def setUp(self):
        self.storage_test = tempfile.TemporaryDirectory(prefix='thinksmart-git-case-')
        self.addCleanup(self.storage_test.cleanup)
        self.repo = Path(self.storage_test.name) / 'source'
        subprocess.run(['git', 'clone', '-q', '--shared', str(self.base), str(self.repo)], check=True)
        self.command(self.repo, 'config', 'user.name', 'Fixture')
        self.command(self.repo, 'config', 'user.email', 'fixture@example.invalid')

    def stage(self, name, data):
        target = self.repo / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(data)
        self.command(self.repo, 'add', '-f', '--', name)

    def test_valid_public_index_exports_and_checks(self):
        self.assertEqual(guard.inspect(self.repo), [])

    def test_forced_private_file_and_credentials_are_rejected_without_values(self):
        token = 'sk-proj-' + 'x' * 48
        self.stage('private/account.json', json.dumps({'apiKey': token}))
        issues = guard.inspect(self.repo)
        self.assertTrue(any('outside the public source allowlist' in issue for issue in issues))
        self.assertTrue(any('credential' in issue or 'token' in issue for issue in issues))
        self.assertNotIn(token, '\n'.join(issues))

    def test_checks_staged_contents_instead_of_working_copy(self):
        self.stage('docs/fixture.md', 'Public test document.\n')
        (self.repo / 'docs/fixture.md').write_text('sk-proj-' + 'x' * 48)
        self.assertEqual(guard.inspect(self.repo), [])
        self.command(self.repo, 'add', 'docs/fixture.md')
        self.assertTrue(any('token' in issue for issue in guard.inspect(self.repo)))

    def test_personal_household_file_is_rejected(self):
        self.stage('app/deploy/assistant/household.md', 'Private household notes.\n')
        self.assertTrue(any('personal notes' in issue for issue in guard.inspect(self.repo)))

    def test_symlink_is_rejected(self):
        (self.repo / 'docs/shortcut.md').symlink_to('../private/notes')
        self.command(self.repo, 'add', 'docs/shortcut.md')
        self.assertTrue(any('only regular' in issue for issue in guard.inspect(self.repo)))

    def test_image_review_is_bound_to_exact_staged_contents(self):
        name = 'docs/screenshots/home-landscape.png'
        target = self.repo / name
        target.write_bytes(target.read_bytes() + b'fixture')
        self.command(self.repo, 'add', name)
        self.assertTrue(any('visual review' in issue for issue in guard.inspect(self.repo)))
        guard.review_asset(self.repo, name)
        self.assertEqual(guard.inspect(self.repo), [])
        target.write_bytes(target.read_bytes() + b'changed')
        self.command(self.repo, 'add', name)
        self.assertTrue(any('visual review' in issue for issue in guard.inspect(self.repo)))

    def test_push_checks_secret_in_earlier_commit_even_after_deletion(self):
        base = self.command(self.repo, 'rev-parse', 'HEAD')
        self.stage('private/notes.txt', 'Private fixture.\n')
        self.command(self.repo, 'commit', '-qm', 'Unsafe fixture')
        bad = self.command(self.repo, 'rev-parse', 'HEAD')
        self.command(self.repo, 'rm', 'private/notes.txt')
        self.command(self.repo, 'commit', '-qm', 'Delete unsafe fixture')
        head = self.command(self.repo, 'rev-parse', 'HEAD')
        commits = guard.outgoing(self.repo, [f'refs/heads/main {head} refs/heads/main {base}'])
        self.assertIn(bad, commits)
        self.assertTrue(any('private/notes.txt' in issue for issue in guard.inspect(self.repo, bad, bad + '^')))

    def test_history_does_not_require_tools_added_by_later_commits(self):
        name = 'tools/Dockerfile.wipeout'
        source = self.repo / 'tools/export-public.py'
        self.stage('tools/export-public.py', source.read_text().replace("'Dockerfile.wipeout', ", ''))
        self.command(self.repo, 'rm', name)
        self.command(self.repo, 'commit', '-qm', 'Fixture before the new builder')
        earlier = self.command(self.repo, 'rev-parse', 'HEAD')
        self.assertEqual(guard.inspect(self.repo, earlier, earlier + '^'), [])

    def test_history_still_requires_its_declared_tools(self):
        self.command(self.repo, 'rm', 'tools/Dockerfile.wipeout')
        self.command(self.repo, 'commit', '-qm', 'Missing declared tool fixture')
        commit = self.command(self.repo, 'rev-parse', 'HEAD')
        with self.assertRaisesRegex(ValueError, 'Missing file or symlink in export allowlist'):
            guard.inspect(self.repo, commit, commit + '^')

    def test_history_exporter_is_not_executed(self):
        source = self.repo / 'tools/export-public.py'
        self.stage('tools/export-public.py', source.read_text() + '\nraise RuntimeError("Historical exporter must not run")\n')
        self.command(self.repo, 'commit', '-qm', 'Historical code fixture')
        commit = self.command(self.repo, 'rev-parse', 'HEAD')
        self.assertEqual(guard.inspect(self.repo, commit, commit + '^'), [])

    def test_private_directory_configuration_and_environment_override(self):
        with patch.dict(os.environ, {}, clear=True):
            self.assertEqual(local_paths.private_dir(self.repo), self.repo / 'private')
            self.command(self.repo, 'config', 'thinksmart.privateDirectory', '../private')
            self.assertEqual(local_paths.private_dir(self.repo), self.repo.parent / 'private')
            with patch.dict(os.environ, {'THINKSMART_PRIVATE_DIR': '../alternate'}):
                self.assertEqual(local_paths.private_dir(self.repo), self.repo.parent / 'alternate')

    def test_config_and_silent_voice_previews_stay_outside_source(self):
        private = self.repo.parent / 'private'
        self.command(self.repo, 'config', 'thinksmart.privateDirectory', str(private))
        environment = os.environ.copy()
        environment.pop('THINKSMART_PRIVATE_DIR', None)
        subprocess.run(['python3', str(self.repo / 'tools/configure-device.py')],
                       env=environment, check=True, stdout=subprocess.PIPE)
        self.assertEqual(private.stat().st_mode & 0o777, 0o700)
        self.assertEqual((private / 'device.json').stat().st_mode & 0o777, 0o600)
        clips = self.repo.parent / 'clips'
        clips.mkdir()
        with wave.open(str(clips / 'fixture.wav'), 'wb') as clip:
            clip.setparams((1, 2, 16000, 0, 'NONE', 'not compressed'))
            clip.writeframes(bytes(3200))
        subprocess.run(['python3', str(self.repo / 'tools/prepare-voice-previews.py'),
                        '--source', str(clips)], env=environment, check=True, stdout=subprocess.PIPE)
        self.assertTrue((private / 'voice-previews/fixture.wav').is_file())
        self.assertEqual((private / 'voice-previews/fixture.wav').stat().st_mode & 0o777, 0o600)
        self.assertFalse((self.repo / 'private').exists())
        self.assertFalse((self.repo / 'app/deploy/voice-previews/fixture.wav').exists())

    def test_ssh_uses_external_directory_and_preserves_legacy_paths_and_overrides(self):
        private = self.repo.parent / 'private'
        private.mkdir(mode=0o700)
        legacy = self.repo.parent / 'legacy'
        self.command(self.repo, 'config', 'thinksmart.privateDirectory', str(private))
        self.command(self.repo, 'config', 'thinksmart.legacyProjectDirectory', str(legacy))
        (private / 'ssh.env').write_text('THINKSMART_HOST=fixture.invalid\nTHINKSMART_KNOWN_HOSTS="$project_dir/private/known_hosts"\n')
        (private / 'ssh.env').chmod(0o600)
        fake = self.repo.parent / 'bin'
        fake.mkdir()
        capture = self.repo.parent / 'ssh-arguments.json'
        (fake / 'ssh').write_text('#!/usr/bin/env python3\nimport json,os,sys\nopen(os.environ["THINKSMART_TEST_CAPTURE"],"w").write(json.dumps(sys.argv[1:]))\n')
        (fake / 'ssh').chmod(0o755)
        environment = os.environ | {'PATH': str(fake) + os.pathsep + os.environ['PATH'],
                                   'THINKSMART_TEST_CAPTURE': str(capture), 'THINKSMART_HOST': 'override.invalid'}
        environment.pop('THINKSMART_PRIVATE_DIR', None)
        environment.pop('THINKSMART_KNOWN_HOSTS', None)
        subprocess.run(['bash', str(self.repo / 'tools/thinksmart-ssh'), 'true'], env=environment, check=True)
        args = json.loads(capture.read_text())
        self.assertIn('root@override.invalid', args)
        self.assertIn('UserKnownHostsFile=' + str(legacy / 'private/known_hosts'), args)


if __name__ == '__main__':
    unittest.main()
