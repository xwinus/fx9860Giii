"""Textual Pilot tests; all operations use temporary files and a fake USB device."""

import asyncio
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from textual.widgets import Button, Collapsible, Select, Static

from deploy_tool.app import DeployApp
from deploy_tool.service import AddIn, DeployService, UsbVolume


class FakeService(DeployService):
    def __init__(self, root: Path):
        super().__init__(root)
        project = root / "penumbra"
        project.mkdir()
        self.item = AddIn("Penumbra", project, "Penumbra.g1a")
        (project / self.item.filename).write_bytes(b"build")
        self.devices = []
        self.calls = []
        self.fail = ""
        self.empty = False
        self.installed = False
        self.gate = None
        self.running = set()

    def discover(self):
        return [] if self.empty else [self.item]

    def volumes(self):
        if self.fail == "scan":
            raise OSError("USB scan failed")
        return self.devices.copy()

    def inspect(self, apps, volume):
        status = "offline" if volume is None else "match" if self.installed else "absent"
        return [(status, 5) for _ in apps]

    async def build(self, app, output):
        self.calls.append("build")
        output("[100%] Build output with [literal brackets]")
        if self.gate is not None:
            await self.gate.wait()
        if self.fail == "build":
            raise RuntimeError("Compiler failed [details]")
        return app.artifact()

    def emulator_status(self, app):
        if app.artifact() in self.running:
            return "Running"
        return "Not installed" if self.fail == "emulate" else "Ready"

    def emulate(self, artifact, *, restart=False):
        self.calls.append(("restart" if restart else "emulate", artifact))
        if self.fail == "emulate":
            raise FileNotFoundError("Run ./install-emulator.sh first.")
        if self.fail == "restart":
            raise RuntimeError("Cannot restart window")
        launched = restart or artifact not in self.running
        self.running.add(artifact)
        return launched

    def install(self, artifact, volume):
        self.calls.append("install")
        if volume not in self.devices:
            raise OSError("USB disconnected")
        self.installed = True

    def verify(self, artifact, volume):
        self.calls.append("verify")
        if self.fail == "verify":
            raise OSError("Checksum mismatch")

    def remove(self, app, volume):
        self.calls.append("remove")
        self.installed = False


class DeployUITests(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.temp = TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.service = FakeService(self.root)

    async def settle(self, app, pilot):
        await pilot.pause()
        await app.workers.wait_for_complete()
        await pilot.pause()

    async def choose(self, app, pilot, index=0):
        app.query_one("#target", Select).value = self.service.devices[index]
        await self.settle(app, pilot)
        self.assertEqual(app.target, self.service.devices[index])

    async def test_offline_build_and_keyboard_shortcut(self):
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#install", Button).disabled)
            self.assertFalse(app.query_one("#build", Button).disabled)
            await pilot.press("b")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls, ["build"])
            self.assertEqual(str(app.query_one("#task-title", Static).content), "Build complete")

    async def test_connected_install_and_remove_buttons(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            self.assertIsNone(app.target)
            self.assertTrue(app.query_one("#target").display)
            self.assertTrue(app.query_one("#install", Button).disabled)
            await pilot.press("i", "r")
            self.assertEqual(self.service.calls, [])
            await pilot.press("t", "down", "enter")
            await self.settle(app, pilot)
            self.assertEqual(app.target, self.service.devices[0])
            self.assertTrue(app.query_one("#actions").has_class("usb"))
            await pilot.click("#install")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls, ["build", "install", "verify"])
            self.assertFalse(app.query_one("#remove", Button).disabled)
            self.assertEqual(str(app.query_one("#task-title", Static).content), "Installed & verified")
            await pilot.click("#remove")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls[-1], "remove")
            self.assertTrue(app.query_one("#remove", Button).disabled)

    async def test_emulate_offline_and_rebuild(self):
        app = DeployApp(self.service)
        async with app.run_test(size=(80, 24)) as pilot:
            await self.settle(app, pilot)
            self.assertFalse(app.query_one("#emulate", Button).disabled)
            self.assertFalse(app.query_one("#actions").has_class("usb"))
            self.assertEqual(str(app.query_one("#emulator-metric .metric-value", Static).content), "Ready")
            await pilot.press("e")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls, ["build", ("emulate", self.service.item.artifact())])
            self.assertEqual(str(app.query_one("#task-title", Static).content), "Emulator started")
            self.assertEqual(str(app.query_one("#emulator-metric .metric-value", Static).content), "Running")
            pipeline = str(app.query_one("#pipeline", Static).content)
            self.assertIn("EMULATE", pipeline)
            self.assertNotIn("TRANSFER", pipeline)
            await pilot.press("b")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls[-1], "build")

    async def test_emulate_button_with_usb_and_repeated_shortcut(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            await pilot.click("#emulate")
            await self.settle(app, pilot)
            await pilot.press("e")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls, ["build", ("emulate", self.service.item.artifact())] * 2)
            self.assertEqual(str(app.query_one("#task-title", Static).content), "Emulator already open")

    async def test_failed_build_never_launches_emulator(self):
        self.service.fail = "build"
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            await pilot.press("e")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls, ["build"])
            self.assertTrue(app.query_one("#activity").has_class("failed"))

    async def test_restart_rebuilds_and_reopens_only_when_running(self):
        app = DeployApp(self.service)
        async with app.run_test(size=(80, 24)) as pilot:
            await self.settle(app, pilot)
            self.assertFalse(app.query_one("#restart").display)
            await pilot.press("x")
            self.assertEqual(self.service.calls, [])
            await pilot.press("e")
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#restart").display)
            self.assertFalse(app.query_one("#emulate").display)
            self.assertIn("Restart emulator", [command.title for command in app.get_system_commands(app.screen)])
            await pilot.press("x")
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls[-2:], ["build", ("restart", self.service.item.artifact())])
            self.assertEqual(str(app.query_one("#task-title", Static).content), "Emulator restarted")
            self.assertLess(app.query_one("#progress").region.bottom, app.size.height)

    async def test_emulator_status_is_per_addin_and_refreshes_after_close(self):
        other = AddIn("Test", self.root, "Test.g1a")
        (self.root / other.filename).write_bytes(b"test")
        self.service.discover = lambda: [self.service.item, other]
        self.service.running.add(self.service.item.artifact())
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#restart").display)
            await pilot.press("down")
            await self.settle(app, pilot)
            self.assertEqual(app.selected, other)
            self.assertFalse(app.query_one("#restart").display)
            await pilot.press("up")
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#restart").display)
            self.service.running.clear()
            await app.refresh_devices().wait()
            self.assertFalse(app.query_one("#restart").display)
            self.assertTrue(app.query_one("#emulate").display)

    async def test_restart_failure_can_be_retried(self):
        self.service.running.add(self.service.item.artifact())
        self.service.fail = "restart"
        app = DeployApp(self.service)
        async with app.run_test(size=(60, 30)) as pilot:
            await self.settle(app, pilot)
            await pilot.click("#restart")
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#activity").has_class("failed"))
            self.assertIn("Cannot restart window", str(app.query_one("#task-detail", Static).content))
            self.assertFalse(app.query_one("#restart", Button).disabled)
            self.service.fail = ""
            await pilot.press("x")
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#activity").has_class("complete"))

    async def test_missing_emulator_reveals_setup_hint_and_recovers(self):
        self.service.fail = "emulate"
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            await pilot.press("e")
            await self.settle(app, pilot)
            self.assertIn("./install-emulator.sh", str(app.query_one("#task-detail", Static).content))
            self.assertEqual(str(app.query_one("#emulator-metric .metric-value", Static).content), "Not installed")
            self.assertFalse(app.query_one("#output", Collapsible).collapsed)
            self.assertFalse(app.query_one("#emulate", Button).disabled)
            self.assertFalse(app.busy)

    async def test_multiple_volumes_require_selection(self):
        self.service.devices = [UsbVolume(self.root / "Backup"), UsbVolume(self.root / "CASIO")]
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            self.assertIsNone(app.target)
            self.assertTrue(app.query_one("#install", Button).disabled)
            await self.choose(app, pilot, 1)
            self.assertFalse(app.query_one("#install", Button).disabled)

    async def test_build_failure_reveals_output(self):
        self.service.fail = "build"
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            await pilot.press("b")
            await self.settle(app, pilot)
            self.assertFalse(app.busy)
            self.assertFalse(app.query_one("#output", Collapsible).collapsed)
            self.assertTrue(app.query_one("#activity").has_class("failed"))
            self.assertIn("[details]", str(app.query_one("#task-detail", Static).content))

    async def test_disconnect_never_switches_target_or_restores_selection(self):
        calculator, backup = UsbVolume(self.root / "CASIO"), UsbVolume(self.root / "Backup")
        self.service.devices = [calculator, backup]
        self.service.installed = True
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            await self.choose(app, pilot)
            self.assertFalse(app.query_one("#remove", Button).disabled)
            self.service.devices = [backup]
            await app.refresh_devices().wait()
            self.assertIsNone(app.target)
            self.assertIs(app.query_one("#target", Select).value, Select.NULL)
            self.assertTrue(app.query_one("#install", Button).disabled)
            self.assertTrue(app.query_one("#remove", Button).disabled)
            await pilot.press("i", "r")
            self.assertEqual(self.service.calls, [])
            self.service.devices = [calculator]
            await app.refresh_devices().wait()
            self.assertIsNone(app.target)
            self.assertTrue(app.query_one("#install", Button).disabled)

    async def test_replacement_at_same_path_requires_new_selection(self):
        path = self.root / "CASIO"
        self.service.devices = [UsbVolume(path, "disk3s1", "first")]
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            await self.choose(app, pilot)
            self.service.devices = [UsbVolume(path, "disk3s1", "second")]
            await app.refresh_devices().wait()
            await self.settle(app, pilot)
            self.assertIsNone(app.target)
            self.assertTrue(app.query_one("#install", Button).disabled)
            await self.choose(app, pilot)

    async def test_unrelated_drive_changes_preserve_explicit_target(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            await self.choose(app, pilot)
            self.service.devices.append(UsbVolume(self.root / "Backup"))
            await app.refresh_devices().wait()
            self.service.devices.pop()
            await app.refresh_devices().wait()
            await self.settle(app, pilot)
            self.assertEqual(app.target, self.service.devices[0])
            self.assertEqual(app.query_one("#target", Select).value, app.target)

    async def test_volume_menu_closes_if_choices_change(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        app = DeployApp(self.service)
        async with app.run_test() as pilot:
            await self.settle(app, pilot)
            await pilot.press("t", "down")
            self.assertTrue(app.query_one("#target", Select).expanded)
            self.service.devices = [UsbVolume(self.root / "Backup")]
            await app.refresh_devices().wait()
            await self.settle(app, pilot)
            self.assertFalse(app.query_one("#target", Select).expanded)
            self.assertIsNone(app.target)
            self.assertIs(app.query_one("#target", Select).value, Select.NULL)

    async def test_duplicate_actions_blocked_and_device_unplugged(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        self.service.gate = asyncio.Event()
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            await self.choose(app, pilot)
            await pilot.press("i", "i", "b", "r", "e")
            await pilot.pause()
            self.assertTrue(app.busy)
            self.assertEqual(self.service.calls, ["build"])
            self.assertTrue(app.query_one("#build", Button).disabled)
            self.service.devices = []
            self.service.gate.set()
            await self.settle(app, pilot)
            self.assertEqual(self.service.calls, ["build", "install"])
            self.assertTrue(app.query_one("#activity").has_class("failed"))
            self.assertIsNone(app.target)

    async def test_verification_failure_does_not_report_success(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        self.service.fail = "verify"
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            await self.choose(app, pilot)
            await pilot.press("i")
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#activity").has_class("failed"))
            self.assertEqual(str(app.query_one("#task-title", Static).content), "Operation failed")

    async def test_empty_repository(self):
        self.service.empty = True
        app = DeployApp(self.service)
        async with app.run_test(size=(80, 24)) as pilot:
            await self.settle(app, pilot)
            self.assertTrue(app.query_one("#empty-library").display)
            self.assertTrue(app.query_one("#build", Button).disabled)
            self.assertTrue(app.query_one("#emulate", Button).disabled)
            await pilot.press("b", "i", "r", "e")
            self.assertEqual(self.service.calls, [])

    async def test_scan_error_and_recovery(self):
        self.service.devices = [UsbVolume(self.root / "CASIO")]
        app = DeployApp(self.service)
        async with app.run_test(size=(120, 44)) as pilot:
            await self.settle(app, pilot)
            await self.choose(app, pilot)
            self.service.fail = "scan"
            await app.refresh_devices().wait()
            self.assertIsNone(app.target)
            self.assertTrue(app.query_one("#install", Button).disabled)
            self.service.fail = ""
            await app.refresh_devices().wait()
            self.assertIsNone(app.target)
            self.assertIs(app.query_one("#target", Select).value, Select.NULL)
            await self.choose(app, pilot)

    async def test_compact_layout_output_and_command_palette(self):
        app = DeployApp(self.service)
        async with app.run_test(size=(80, 24)) as pilot:
            await self.settle(app, pilot)
            self.assertTrue(app.has_class("compact"))
            self.assertTrue(app.has_class("short"))
            self.assertLess(app.query_one("#build").region.bottom, app.size.height)
            self.assertLess(app.query_one("#task-detail").region.bottom, app.size.height)
            self.assertLess(app.query_one("#output").region.y, app.size.height - 1)
            await pilot.press("l")
            await pilot.pause()
            self.assertFalse(app.query_one("#output", Collapsible).collapsed)
            await pilot.press("ctrl+p")
            await pilot.pause()
            self.assertEqual(type(app.screen).__name__, "CommandPalette")
            await pilot.press("escape")
            await pilot.resize_terminal(60, 30)
            await pilot.pause()
            self.assertTrue(app.has_class("narrow"))
            self.assertTrue(app.query_one("#emulator-metric").display)


if __name__ == "__main__":
    unittest.main()
