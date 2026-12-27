#!/usr/bin/env python3
"""Exercise the pre-mount check only on unmounted files and simulated errors."""
import runpy
import subprocess
import tempfile
import unittest
from pathlib import Path

tool = runpy.run_path(str(Path(__file__).with_name('prepare-ext4-recovery.py')))
check = tool['CHECK'].decode().replace('> /dev/kmsg', '>&2')


class RecoveryTests(unittest.TestCase):
    def test_reject_unknown_and_double_patch(self):
        with self.assertRaises(ValueError):
            tool['build'](b'unknown')
        with self.assertRaises(ValueError):
            tool['patch'](b'check_filesystem() { return 0; }')

    def simulated(self, probe, preen, repair, expected, commands):
        fake = """
e2fsck() {
    printf '%s\\n' "$1" >&3
    case "$1" in
        -n) return "$probe_code" ;;
        -p) rc=$preen; preen=0; return "$rc" ;;
        -fy) return "$repair" ;;
    esac
}
thinksmart_root_check test.img
"""
        env = f'exec 3>&2; probe_code={probe}; preen={preen}; repair={repair}\n'
        result = subprocess.run(['sh', '-c', env + check + fake],
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, expected)
        self.assertEqual([l for l in result.stderr.splitlines() if l.startswith('-')], commands)

    def test_recheck_and_stop_on_failure(self):
        self.simulated(0, 4, 1, 0, ['-n', '-p', '-fy', '-p'])
        self.simulated(0, 8, 0, 8, ['-n', '-p'])
        self.simulated(0, 4, 4, 4, ['-n', '-p', '-fy'])
        self.simulated(8, 0, 0, 8, ['-n'])

    def test_filesystem(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'test.img'
            path.touch()
            with path.open('wb') as f:
                f.truncate(32 * 1024**2)
            subprocess.run(['mkfs.ext4', '-q', '-F', '-b', '1024', '-O', '^metadata_csum', path], check=True)

            def debug(cmd):
                return subprocess.check_output(['debugfs', '-w', '-R', cmd, path],
                                               stderr=subprocess.DEVNULL)
            def run():
                return subprocess.run(['sh', '-c', check + '\nthinksmart_root_check "$1"', 'sh', path],
                                      capture_output=True, timeout=20)
            marker = Path(d) / 'marker'
            marker.write_bytes(b'still here')
            debug(f'write {marker} /marker')
            debug('feature needs_recovery')
            result = run()
            self.assertEqual(result.returncode, 0, result)
            self.assertNotIn(b"starting automatic", result.stderr)
            debug('set_inode_field /marker dtime 42')
            debug('set_super_value state 2')
            result = run()
            self.assertEqual(result.returncode, 0, result)
            self.assertIn(b'starting automatic', result.stderr, result)
            subprocess.run(['e2fsck', '-fn', path], capture_output=True, check=True)
            self.assertEqual(debug('cat /marker'), marker.read_bytes())

            # Damage only the primary group descriptor in this scratch image.
            with path.open('r+b') as f:
                f.seek(2048)
                f.write(bytes(32))
            result = run()
            self.assertEqual(result.returncode, 0, result)
            self.assertIn(b'starting automatic', result.stderr, result)
            subprocess.run(['e2fsck', '-fn', path], capture_output=True, check=True)
            self.assertEqual(debug('cat /marker'), marker.read_bytes())


if __name__ == '__main__':
    unittest.main()
