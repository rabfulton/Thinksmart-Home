#!/usr/bin/env python3
"""Offline provisioning, WARP readiness and loopback forwarding tests."""
import importlib.util
import json
from pathlib import Path
import subprocess
import os
import socket
import threading
import tempfile
import time
import unittest
from unittest.mock import MagicMock, patch

spec = importlib.util.spec_from_file_location("ready", Path(__file__).with_name("thinksmart-warp-ready.py"))
ready = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ready)

spec = importlib.util.spec_from_file_location("install", Path(__file__).with_name("install-appliance.py"))
install = importlib.util.module_from_spec(spec)
spec.loader.exec_module(install)


class ProvisionTests(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.multiple(install, SYSTEM=root, RUN=root, DEVICE=root / "device.json",
                                         DASHBOARD=root / "dashboard.json"))
        self.access = self.enterContext(patch.object(install.os, "access", return_value=True))
        self.run = self.enterContext(patch.object(install, "command", side_effect=self.command))
        self.adapters = ["audiobooks", "tvarchive"]
        self.env = ""
        self.mode = "Mode: WarpProxy on port 40000"
        self.status = "Status update: Connected"
        self.enabled = True
        install.DEVICE.write_text(json.dumps({"modules": {"audiobooks": True}}))

    def command(self, *args, **kwargs):
        result = subprocess.CompletedProcess(args, 0, "")
        if args[0] == "warp-cli":
            result.stdout = {"settings": self.mode, "status": self.status}[args[-1]]
        elif args[1] == "show":
            result.stdout = self.env if args[-2] == "Environment" else ""
        elif args[1] == "cat":
            result.returncode = 1
        elif args[1] == "is-active":
            result.returncode = int(not self.enabled)
        else:
            self.fail("Unexpected command in automatic setup")
        return result

    def test_module_selection_and_overrides(self):
        self.assertEqual(install.automatic_archive(self.adapters), (True, ["THINKSMART_AUDIOBOOKS_PROXY"]))
        install.DASHBOARD.write_text('{"modules":{"audiobooks":false,"tvarchive":true}}')
        self.assertEqual(install.automatic_archive(self.adapters), (True, ["THINKSMART_TVARCHIVE_PROXY"]))
        self.run.reset_mock()
        self.assertEqual(install.automatic_archive(["audiobooks"]), (False, []))
        self.assertEqual(install.automatic_archive([]), (False, []))
        self.run.assert_not_called()

    def test_absent_warp_does_not_start_anything(self):
        self.access.return_value = False
        self.assertEqual(install.automatic_archive(self.adapters), (False, []))
        self.run.assert_not_called()

    def test_preserves_custom_proxy_and_existing_endpoint(self):
        self.env = "THINKSMART_AUDIOBOOKS_PROXY=http://localhost:3128"
        self.assertEqual(install.automatic_archive(self.adapters), (False, []))
        self.env = "THINKSMART_AUDIOBOOKS_PROXY=" + install.ENDPOINT
        self.assertEqual(install.automatic_archive(self.adapters), (True, []))

    def test_preserves_nonstandard_or_inactive_warp(self):
        for mode in ("Mode: Warp", "Mode: WarpProxy on port 400001", "Mode: WarpProxy on port 9000"):
            self.mode = mode
            self.assertEqual(install.automatic_archive(self.adapters), (False, []))
        self.mode = "Mode: WarpProxy on port 40000"
        self.status = "Status update: Disconnected"
        self.assertEqual(install.automatic_archive(self.adapters), (False, []))
        self.enabled = False
        self.status = "Status update: Connected"
        self.assertEqual(install.automatic_archive(self.adapters), (False, []))

    def test_existing_socket_never_wakes_warp(self):
        target = install.SYSTEM / install.SOCKET
        target.write_bytes((install.ASSETS / install.SOCKET).read_bytes())
        self.assertEqual(install.automatic_archive(self.adapters), (False, ["THINKSMART_AUDIOBOOKS_PROXY"]))
        self.env = "THINKSMART_AUDIOBOOKS_PROXY=" + install.ENDPOINT
        self.assertEqual(install.automatic_archive(self.adapters), (False, []))
        self.env = ""
        target.write_text("custom")
        self.assertEqual(install.automatic_archive(self.adapters), (False, []))
        self.assertFalse(any(call.args[0] == "warp-cli" for call in self.run.call_args_list))

    def test_confirmation_requires_matching_job_and_healthy_services(self):
        report = install.job_report("current")
        report.write_text(json.dumps({"backup": str(install.RUN), "logging": True,
                                      "rollbackTimer": "current.timer"}))
        (install.RUN / "manifest.json").write_text(json.dumps({
            "units": {"tailscaled.service": {"active": True}}}))
        with self.assertRaises(FileNotFoundError):
            install.confirm("different")
        with patch.object(install, "active", side_effect=lambda unit: unit != "tailscaled.service"), \
                patch.object(install.time, "sleep"), self.assertRaises(RuntimeError):
            install.confirm("current")
        self.run.assert_not_called()
        self.assertTrue(report.exists())
        self.run.side_effect = None
        self.run.return_value.returncode = 0
        with patch("builtins.print"):
            install.confirm("current")
        self.run.assert_called_with("systemctl", "stop", "current.timer")
        self.assertFalse(report.exists())


class ReadinessTests(unittest.TestCase):
    def exercise(self, states, backend=True, ipc_failures=0):
        elapsed = [0.0]
        calls = []
        statuses = iter(states)
        failures = [ipc_failures]

        def run(command, **kwargs):
            calls.append(command[-1])
            if command[-1] == "connect":
                if failures[0]:
                    failures[0] -= 1
                    raise subprocess.TimeoutExpired(command, 2)
                return subprocess.CompletedProcess(command, 0)
            return subprocess.CompletedProcess(command, 0, next(statuses, "Status update: Connecting"))

        def connect(address, **kwargs):
            self.assertEqual(address, ("127.0.0.1", 40001))
            if not backend:
                raise ConnectionRefusedError()
            return MagicMock()

        def sleep(seconds):
            elapsed[0] += seconds

        result = ready.wait_ready(timeout=1, run=run, connect=connect,
                                  clock=lambda: elapsed[0], sleep=sleep)
        return result, calls, elapsed[0]

    def test_waits_for_connected_and_listening(self):
        result, calls, _ = self.exercise(["Status update: Connecting", "Status update: Connected\nNetwork: healthy"])
        self.assertTrue(result)
        self.assertEqual(calls, ["connect", "status", "status"])

    def test_disconnected_does_not_match_connected(self):
        self.assertFalse(self.exercise(["Status update: Disconnected"])[0])

    def test_connected_without_backend_fails_bounded(self):
        result, _, elapsed = self.exercise(["Status update: Connected"] * 5, backend=False)
        self.assertFalse(result)
        self.assertEqual(elapsed, 1)

    def test_retries_early_daemon_ipc_failure(self):
        result, calls, _ = self.exercise(["Status update: Connected"], ipc_failures=1)
        self.assertTrue(result)
        self.assertEqual(calls, ["connect", "connect", "status"])

    def test_unavailable_tunnel_fails_bounded_without_reconnecting_loop(self):
        result, calls, elapsed = self.exercise([])
        self.assertFalse(result)
        self.assertEqual(calls.count("connect"), 1)
        self.assertEqual(elapsed, 1)


@unittest.skipUnless(Path('/usr/lib/systemd/systemd-socket-proxyd').exists(), 'systemd proxy unavailable')
class NativeProxyTests(unittest.TestCase):
    def test_socket_activation_idle_exit_and_open_connection_retention(self):
        with socket.socket() as backend, socket.socket() as frontend:
            backend.bind(('127.0.0.1', 0))
            backend.listen()
            backend.settimeout(5)
            frontend.bind(('127.0.0.1', 0))
            frontend.listen()
            frontend.set_inheritable(True)
            errors = []

            def echo():
                try:
                    for _ in range(2):
                        conn, _ = backend.accept()
                        with conn:
                            while data := conn.recv(4096):
                                conn.sendall(data)
                except Exception as error:
                    errors.append(error)

            worker = threading.Thread(target=echo, daemon=True)
            worker.start()
            # PID1 normally supplies fd 3. This child wrapper supplies the same
            # activation contract without needing a running systemd in tests.
            wrapper = ('import os,sys; os.dup2(int(sys.argv[1]),3); os.set_inheritable(3,True); '
                       'os.environ.update(LISTEN_PID=str(os.getpid()),LISTEN_FDS="1"); '
                       'os.execv(sys.argv[2],sys.argv[2:])')
            for _ in range(2):
                with subprocess.Popen([os.sys.executable, '-c', wrapper, str(frontend.fileno()),
                                       '/usr/lib/systemd/systemd-socket-proxyd',
                                       '--exit-idle-time=0.2s',
                                       '127.0.0.1:' + str(backend.getsockname()[1])],
                                      pass_fds=(frontend.fileno(),), stdout=subprocess.DEVNULL,
                                      stderr=subprocess.PIPE) as process:
                    with socket.create_connection(frontend.getsockname(), timeout=3) as client:
                        client.sendall(b'archive fixture')
                        self.assertEqual(client.recv(4096), b'archive fixture')
                        time.sleep(0.4)
                        self.assertIsNone(process.poll(), 'An open, idle media tunnel must stay alive')
                        client.sendall(b'resume')
                        self.assertEqual(client.recv(4096), b'resume')
                    self.assertEqual(process.wait(timeout=3), 0)
            worker.join(timeout=5)
            self.assertFalse(worker.is_alive())
            self.assertEqual(errors, [])


if __name__ == "__main__":
    unittest.main()
