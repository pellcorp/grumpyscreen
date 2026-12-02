"""Exercise silent scan failures over the fake supplicant's real control socket."""
from contextlib import contextmanager
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import unittest

import fake_wpa_supplicant as wpa


SUPPLICANT = Path(__file__).with_name("fake_wpa_supplicant.py")


class WifiScanModeTests(unittest.TestCase):
    @contextmanager
    def supplicant(self, mode):
        with tempfile.TemporaryDirectory(prefix="grumpy-wpa-test-") as directory:
            directory = Path(directory)
            with tempfile.TemporaryFile(mode="w+") as log:
                process = subprocess.Popen(
                    [sys.executable, "-u", str(SUPPLICANT), "--dir", str(directory),
                     "--scan-mode", mode], stdout=log, stderr=subprocess.STDOUT)
                try:
                    server = directory / "wlan0"
                    deadline = time.monotonic() + 5
                    while not server.exists():
                        if process.poll() is not None or time.monotonic() >= deadline:
                            log.seek(0)
                            self.fail("fake supplicant did not start: " + log.read())
                        time.sleep(0.01)
                    with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as command, \
                            socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as monitor:
                        command.bind(str(directory / "command"))
                        monitor.bind(str(directory / "monitor"))
                        command.connect(str(server))
                        monitor.connect(str(server))
                        command.settimeout(1)
                        monitor.settimeout(3)
                        monitor.send(b"ATTACH")
                        self.assertEqual(monitor.recv(4096), b"OK\n")
                        yield command, monitor, log
                finally:
                    process.terminate()
                    try:
                        process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait(timeout=5)

    def test_normal_scan_still_completes(self):
        with self.supplicant("normal") as (command, monitor, _log):
            command.send(b"SCAN")
            self.assertEqual(command.recv(4096), b"OK\n")
            self.assertTrue(monitor.recv(4096).startswith(b"<3>CTRL-EVENT-SCAN-STARTED"))
            self.assertTrue(monitor.recv(4096).startswith(b"<3>CTRL-EVENT-SCAN-RESULTS"))
            command.send(b"SCAN_RESULTS")
            results = command.recv(4096)
            self.assertTrue(results.startswith(b"bssid / frequency"))
            self.assertIn(b"HomeNet", results)
            self.assertIn(br"\xd0\xa5\xd0\xbe\xd1\x80\xd0\xb8\xd0\xb7\xd0\xbe\xd0\xbd\xd1\x82", results)

    def test_no_results_accepts_scans_without_completion_or_error(self):
        with self.supplicant("no-results") as (command, monitor, log):
            # Retry must remain silent too; none of the normal delayed events
            # may leak through after the fake's usual two-second scan duration.
            for _ in range(2):
                command.send(b"SCAN")
                self.assertEqual(command.recv(4096), b"OK\n")
            monitor.settimeout(2.3)
            with self.assertRaises(socket.timeout):
                monitor.recv(4096)
            command.send(b"PING")
            self.assertEqual(command.recv(4096), b"PONG\n")
            log.seek(0)
            self.assertIn("SCAN accepted; withholding scan events", log.read())

    def test_no_reply_suppresses_only_scans_without_blocking_server(self):
        with self.supplicant("no-reply") as (command, monitor, log):
            command.settimeout(0.1)
            for _ in range(2):
                command.send(b"SCAN")
                with self.assertRaises(socket.timeout):
                    command.recv(4096)
            command.settimeout(1)
            command.send(b"PING")
            self.assertEqual(command.recv(4096), b"PONG\n")
            monitor.settimeout(2.3)
            with self.assertRaises(socket.timeout):
                monitor.recv(4096)
            log.seek(0)
            self.assertIn("withholding SCAN reply and scan events", log.read())


class SsidTests(unittest.TestCase):
    def setUp(self):
        wpa.reset()

    def test_scan_results_escape_utf8_bytes(self):
        original = wpa.ACCESS_POINTS
        try:
            wpa.ACCESS_POINTS = [("Хоризонт", -42), ('A"B\\C', -50)]
            results = wpa.scan_results()
            self.assertIn(r"\xd0\xa5\xd0\xbe\xd1\x80\xd0\xb8\xd0\xb7\xd0\xbe\xd0\xbd\xd1\x82", results)
            self.assertIn(r'A\"B\\C', results)
        finally:
            wpa.ACCESS_POINTS = original

    def test_hex_ssid_round_trips_through_saved_networks(self):
        nid = wpa.handle("ADD_NETWORK", None)
        for ssid in ["Хоризонт", "Café", 'A"B\\C', r"\xd0\xa5", "A\x00B", "\udcff"]:
            raw = ssid.encode("utf-8", errors="surrogateescape")
            self.assertEqual(wpa.handle(f"SET_NETWORK {nid} ssid {raw.hex()}", None), "OK")
            self.assertEqual(wpa.networks[int(nid)]["ssid"], ssid)
            self.assertIn(wpa.ssid_text(ssid), wpa.handle("LIST_NETWORKS", None))

    def test_invalid_ssid_hex_is_rejected(self):
        nid = wpa.handle("ADD_NETWORK", None)
        for value in ["abc", "zz", "00 11", "ff" * 33]:
            self.assertEqual(wpa.handle(f"SET_NETWORK {nid} ssid {value}", None), "FAIL")


if __name__ == "__main__":
    unittest.main()
