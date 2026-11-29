#!/usr/bin/env python3
"""Offline checks for public export boundaries and configuration validation."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


def module(name):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).with_name(name + '.py'))
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


check = module('check-public')
configure = module('configure-device')
exporter = module('export-public')


class PublicTests(unittest.TestCase):
    def test_credentials_and_private_files_are_flagged_without_values(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'private').mkdir()
            (root / 'private' / 'config.json').write_text(json.dumps({'apiKey': 'sk-proj-' + 'x' * 48}))
            issues = check.inspect(root)
            self.assertTrue(any('private/generated directory' in issue for issue in issues))
            self.assertTrue(any('populated credential' in issue for issue in issues))
            self.assertFalse(any('x' * 48 in issue for issue in issues))

    def test_symlinks_and_broken_links_are_flagged(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'README.md').write_text('[Missing](docs/missing.md)')
            (root / 'outside').symlink_to('/etc/hostname')
            issues = check.inspect(root)
            self.assertTrue(any('symlinks' in issue for issue in issues))
            self.assertTrue(any('broken or external local link' in issue for issue in issues))

    def test_allowlist_excludes_recordings_models_and_local_state(self):
        self.assertIn(exporter.ROOT / 'CONTRIBUTING.md', set(exporter.files()))
        for path in exporter.files():
            relative = path.relative_to(exporter.ROOT)
            self.assertFalse(set(relative.parts) & {'private', 'build', 'artifacts', 'upstream'})
            self.assertNotIn(path.suffix, {'.wav', '.onnx', '.tflite', '.img', '.key', '.pem'})
            self.assertNotIn(path.name, {'admin.md', 'SETUP.md', 'spec.md'})

    def test_invalid_module_and_location_configuration_is_rejected(self):
        for value in ({'modules': {'assistant': 'false'}}, {'modules': {'unknown': True}},
                      {'weather': {'latitude': 91}}, {'weather': {'timezone': 'Invalid/Zone'}},
                      {'apiKey': 'belongs-in-a-private-file'}):
            with self.assertRaises(ValueError):
                configure.validate(value)
        configure.validate({'version': 1, 'modules': {'assistant': False}, 'weather': {'latitude': 1, 'longitude': 2, 'timezone': 'UTC'}})

    def test_calling_export_has_its_optional_installers_and_no_camera_binary(self):
        included={p.relative_to(exporter.ROOT).as_posix() for p in exporter.files()}
        self.assertTrue({'tools/build-calls.sh','tools/fetch-calls.py','tools/install-calls.py',
                         'tools/build-calls-camera.sh','tools/install-calls-camera.py',
                         'app/deploy/calls/install.py','app/deploy/calls/firewall.py',
                         'app/deploy/calls/camera-install.py','app/calls/qtvideo/qtvideo.c',
                         'app/qml/CallsPage.qml','config/calls.example.json','docs/CALLS.md',
                         'app/calls/patches/baresip-venus.patch','app/calls/qtvideo/venus.c'}<=included)
        self.assertFalse(any(p.endswith(('.ko','.dtb')) for p in included))

    def test_cast_export_includes_recovery_and_reproducible_build_sources(self):
        included={p.relative_to(exporter.ROOT).as_posix() for p in exporter.files()}
        self.assertTrue({'tools/Dockerfile.cast','tools/fetch-cast.py','tools/build-cast.sh',
                         'tools/install-cast.py','tools/test-cast.py','app/deploy/cast/SOURCE',
                         'app/deploy/cast/receiver.py','app/deploy/cast/recovery.py',
                         'app/deploy/cast/viewer.py','app/deploy/cast/install.py',
                         'app/deploy/cast/miraclecast-integration.patch',
                         'app/qml/CastPage.qml','config/cast.example.json','docs/MIRACAST.md'}<=included)
        self.assertFalse(any(p.rsplit('/',1)[-1] in {'miracle-wifid','miracle-sinkctl','miracle-dhcp'} for p in included))


if __name__ == '__main__':
    unittest.main()
