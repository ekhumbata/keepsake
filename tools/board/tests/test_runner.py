"""Runs the board checks against a fake board that speaks the console protocol, so the
runner itself is tested without hardware."""
import sys
import tempfile
import types
import unittest
from unittest import mock
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import keepsake_board as kb  # noqa: E402
import run_board_tests as runner  # noqa: E402


class FakeBoard:
    """Home -> (down, fn) opens Books; back returns home. Files live in a dict."""

    def __init__(self):
        self.port_name = "/dev/fake"
        self.log = ["I (1) TestConsole: Board test console ready"]
        self.screen = "home"
        self.files = {}

    def _frame(self):
        # 800x480 landscape, mostly white with a black band (a "drawn" screen).
        stride = 800 // 8
        raw = bytearray([0xFF] * (stride * 480))
        for y in range(100, 140):
            for x in range(stride):
                raw[y * stride + x] = 0x00
        return bytes(raw)

    def command(self, *words, timeout=10.0):
        cmd = words[0]
        if cmd == "version":
            version = (runner.REPO / "firmware" / "version.txt").read_text().strip()
            return kb.Reply({"cmd": cmd, "ok": True, "version": version, "partition": "ota_0", "uptime_ms": 5000})
        if cmd == "selftest":
            return kb.Reply({"cmd": cmd, "ok": True, "checks": [
                {"name": "sd", "status": "pass", "detail": "write/read ok"},
                {"name": "climate", "status": "warn", "detail": "SHTC3 unreadable"}]})
        if cmd == "screen":
            return kb.Reply({"cmd": cmd, "ok": True, "screen": self.screen})
        if cmd == "press":
            if words[1] == "action":
                self.screen = "home"
            elif words[1] == "fn" and self.screen == "home":
                self.screen = "book_list"
            return kb.Reply({"cmd": cmd, "ok": True, "screen": self.screen})
        if cmd == "rm":
            self.files.pop(words[1], None)
            return kb.Reply({"cmd": cmd, "ok": True})
        return kb.Reply({"cmd": cmd, "ok": False, "error": "unknown"})

    def screenshot(self, path=None):
        reply = kb.Reply({"cmd": "screenshot", "ok": True, "width": 800, "height": 480, "screen": self.screen},
                         self._frame())
        width, height, pixels = kb.raw_to_portrait(reply.payload, 800, 480)
        if path is not None:
            Path(path).parent.mkdir(parents=True, exist_ok=True)
            Path(path).write_bytes(kb.png_bytes(width, height, pixels))
        return reply, pixels

    def put_file(self, path, data):
        self.files[path] = data
        return kb.Reply({"cmd": "put", "ok": True})

    def get_file(self, path):
        return self.files.get(path)

    def close(self):
        pass


class FakeOtaBoard:
    """Runs 1.0.0; the newest release is 1.1.0. Updates restart instantly."""

    def __init__(self):
        self.version = "1.0.0"
        self.slot = "ota_0"
        self.phase = 0
        self.bad = ""
        self.fail_next = False

    def command(self, *words, timeout=10.0):
        sub = words[1] if len(words) > 1 else ""
        if sub == "check":
            self.phase = runner.OTA_UP_TO_DATE if self.bad == "1.1.0" or self.version == "1.1.0" else runner.OTA_READY
        elif sub == "fail-next":
            self.fail_next = True
        elif sub == "clear-bad":
            self.bad = ""
        elif sub == "restart":
            if self.fail_next:  # the health check fails and the bootloader goes back
                self.fail_next = False
                self.bad = "1.1.0"
            else:
                self.version, self.slot = "1.1.0", "ota_1"
            self.phase = 0
        return kb.Reply({"cmd": "ota", "ok": True, "version": self.version, "running": self.slot,
                         "state": "valid", "verifying": False, "bad_version": self.bad,
                         "phase": self.phase, "status": "..."})

    def reconnect(self, timeout=30.0):
        pass

    def wait_ready(self, timeout=40.0):
        return True


class FakeSleepyBoard:
    """Sleeps and wakes; restarts (its uptime starts over) after the wakes in `restart_on`."""

    def __init__(self, restart_on=()):
        self.uptime, self.sleeps, self.restart_on, self.screen = 100000, 0, restart_on, "home"

    def command(self, *words, timeout=10.0):
        if words[0] == "press":
            self.screen = "home" if self.screen == "lock_screen" else "lock_screen"
        if words[0] == "sleep":
            self.sleeps += 1
            if self.sleeps in self.restart_on:
                self.uptime, self.screen = 0, "home"
        self.uptime += 1000
        return kb.Reply({"cmd": words[0], "ok": True, "uptime_ms": self.uptime, "screen": self.screen,
                         "interrupts": 2})

    def reconnect(self, timeout=30.0):
        pass

    def wait_ready(self, timeout=40.0):
        return True


class RunnerTest(unittest.TestCase):
    def test_sleep_cycles_notice_a_restart(self):
        for restart_on, status in (((), "pass"), ((3,), "fail")):
            run = runner.Run(FakeSleepyBoard(restart_on), Path("."), types.SimpleNamespace(sleep=6))
            with mock.patch.object(runner.time, "sleep", lambda _seconds: None):
                runner.check_sleep_cycles(run)
            self.assertEqual(run.results[0].status, status)
            self.assertIn("6 sleeps", run.results[0].detail)
            self.assertEqual("[3]" in run.results[0].detail, status == "fail")

    def test_ota_rehearsal_rolls_back_then_installs(self):
        with tempfile.TemporaryDirectory() as folder:
            run = runner.Run(FakeOtaBoard(), Path(folder), types.SimpleNamespace())
            with mock.patch.object(runner.time, "sleep", lambda _seconds: None):
                runner.check_ota_rollback(run)
                runner.check_ota_install(run)
            statuses = {r.name: r.status for r in run.results}
            self.assertEqual(statuses["ota/rollback"], "pass")
            self.assertEqual(statuses["ota/install"], "pass")
            self.assertEqual(run.board.version, "1.1.0")

    def test_standard_checks_against_a_fake_board(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            (out / "screens").mkdir()
            run = runner.Run(FakeBoard(), out, types.SimpleNamespace())
            with mock.patch.object(runner.time, "sleep", lambda _seconds: None):  # no waiting
                for check in (runner.check_version, runner.check_selftest, runner.check_screenshot,
                              runner.check_card_round_trip, runner.check_ui_tour):
                    check(run)
            runner.write_report(run)
            statuses = {r.name: r.status for r in run.results}
            self.assertEqual(statuses["version"], "pass")
            self.assertEqual(statuses["selftest/climate"], "warn")
            self.assertEqual(statuses["screenshot"], "pass")
            self.assertEqual(statuses["sd/round-trip"], "pass")
            self.assertEqual(statuses["ui/tour"], "pass")
            report = (out / "report.md").read_text()
            self.assertIn("ui/tour", report)
            self.assertTrue(list((out / "screens").glob("*.png")))


if __name__ == "__main__":
    unittest.main()
