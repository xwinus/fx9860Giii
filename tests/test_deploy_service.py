"""Host tests for package discovery, status, and USB operations."""

import asyncio
from pathlib import Path
import plistlib
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

from deploy_tool.service import AddIn, DeployService, UsbVolume, artifact_status, discover_apps


class ServiceTests(unittest.TestCase):
    def setUp(self):
        self.temp = TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.project = self.root / "penumbra"
        self.project.mkdir()
        self.app = AddIn("Penumbra", self.project, "Penumbra.g1a")
        self.volume = self.root / "USB"
        self.volume.mkdir()
        self.drive = UsbVolume(self.volume, "disk3s1", "original")
        self.service = DeployService(self.root)

    def test_discovery_expected(self):
        (self.project / "CMakeLists.txt").write_text(
            'generate_g1a(TARGET penumbra OUTPUT "Penumbra.g1a" NAME "Penumbra")'
        )
        self.assertEqual(discover_apps(self.root), [self.app])

    def test_discovery_empty_and_commented_project(self):
        self.assertEqual(discover_apps(self.root), [])
        (self.project / "CMakeLists.txt").write_text('# generate_g1a(NAME "Ignored")')
        self.assertEqual(discover_apps(self.root), [])

    def test_discovery_rejects_output_outside_volume(self):
        (self.project / "CMakeLists.txt").write_text('generate_g1a(OUTPUT "../bad.g1a")')
        with self.assertRaises(ValueError):
            discover_apps(self.root)

    def test_artifact_status_matches_and_changes(self):
        local = self.project / self.app.filename
        local.write_bytes(b"build")
        self.assertEqual(artifact_status(self.app, None), ("offline", 5))
        self.assertEqual(artifact_status(self.app, self.volume), ("absent", 5))
        installed = self.volume / self.app.filename
        installed.write_bytes(b"build")
        self.assertEqual(artifact_status(self.app, self.volume), ("match", 5))
        installed.write_bytes(b"older")
        self.assertEqual(artifact_status(self.app, self.volume), ("differ", 5))

    def test_installed_without_local_build(self):
        (self.volume / self.app.filename).write_bytes(b"installed")
        self.assertEqual(artifact_status(self.app, self.volume), ("present", None))

    def test_status_io_error_is_reported(self):
        with patch("deploy_tool.service.artifact_status", side_effect=PermissionError):
            self.assertEqual(self.service.inspect([self.app], self.drive), [("unreadable", None)])

    def test_detect_only_removable_usb(self):
        external = self.root / "external"
        external.mkdir()
        internal = self.root / "internal"
        internal.mkdir()
        records = [
            {"RemovableMedia": True, "BusProtocol": "USB",
             "DeviceIdentifier": "disk3s1", "VolumeUUID": "original"},
            {"RemovableMedia": False, "BusProtocol": "USB"},
            {"RemovableMedia": False, "BusProtocol": "Apple Fabric"},
        ]
        responses = [SimpleNamespace(returncode=0, stdout=plistlib.dumps(item)) for item in records]
        with patch.object(Path, "exists", return_value=True), patch.object(
            Path, "iterdir", return_value=iter([self.volume, external, internal])
        ), patch("deploy_tool.service.subprocess.run", side_effect=responses):
            self.assertEqual(self.service.volumes(), [self.drive])

    def test_detect_empty_and_failed_disk_info(self):
        with patch.object(Path, "exists", return_value=False):
            self.assertEqual(self.service.volumes(), [])
        with patch.object(Path, "exists", return_value=True), patch.object(
            Path, "iterdir", return_value=iter([self.volume])
        ), patch("deploy_tool.service.subprocess.run", return_value=SimpleNamespace(returncode=1)):
            self.assertEqual(self.service.volumes(), [])

    def test_detect_malformed_response_raises(self):
        with patch.object(Path, "exists", return_value=True), patch.object(
            Path, "iterdir", return_value=iter([self.volume])
        ), patch("deploy_tool.service.subprocess.run", return_value=SimpleNamespace(returncode=0, stdout=b"broken")):
            with self.assertRaises(plistlib.InvalidFileException):
                self.service.volumes()

    def test_install_verify_and_remove(self):
        artifact = self.project / self.app.filename
        artifact.write_bytes(b"new build")
        with patch.object(self.service, "volumes", return_value=[self.drive]), patch("deploy_tool.service.subprocess.run"):
            self.service.install(artifact, self.drive)
            self.service.verify(artifact, self.drive)
            self.service.remove(self.app, self.drive)
        self.assertFalse((self.volume / self.app.filename).exists())

    def test_disconnected_target_is_not_written(self):
        artifact = self.project / self.app.filename
        artifact.write_bytes(b"build")
        with patch.object(self.service, "volumes", return_value=[]):
            with self.assertRaises(OSError):
                self.service.install(artifact, self.drive)
            with self.assertRaises(OSError):
                self.service.remove(self.app, self.drive)
        self.assertEqual(list(self.volume.iterdir()), [])

    def test_remove_rejects_another_device_at_the_same_path(self):
        installed = self.volume / self.app.filename
        installed.write_bytes(b"other disk")
        swapped = UsbVolume(self.volume, "disk4s1", "original")
        with patch.object(self.service, "volumes", return_value=[swapped]):
            with self.assertRaisesRegex(OSError, "changed"):
                self.service.remove(self.app, self.drive)
        self.assertEqual(installed.read_bytes(), b"other disk")

    def test_verify_mismatch_and_remove_missing_file(self):
        artifact = self.project / self.app.filename
        artifact.write_bytes(b"new build")
        installed = self.volume / self.app.filename
        installed.write_bytes(b"wrong")
        with self.assertRaises(OSError):
            self.service.verify(artifact, self.drive)
        installed.unlink()
        with patch.object(self.service, "volumes", return_value=[self.drive]):
            with self.assertRaises(FileNotFoundError):
                self.service.remove(self.app, self.drive)


class StagedInstallTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.volume = root / "USB"
        self.volume.mkdir()
        self.drive = UsbVolume(self.volume, "disk3s1", "original")
        self.artifact = root / "Demo.g1a"
        self.artifact.write_bytes(b"new")
        self.target = self.volume / self.artifact.name
        self.target.write_bytes(b"old")
        self.service = DeployService(root)
        devices = patch.object(self.service, "volumes", return_value=[self.drive])
        devices.start()
        self.addCleanup(devices.stop)
        commands = patch("deploy_tool.service.subprocess.run")
        self.run_command = commands.start()
        self.addCleanup(commands.stop)

    def assert_original_preserved(self):
        self.assertEqual(self.target.read_bytes(), b"old")
        self.assertEqual(list(self.volume.iterdir()), [self.target])
        self.run_command.assert_not_called()

    def test_reinstall_replaces_verified_file_on_same_volume(self):
        verify = self.service._verify_copy

        def check_staged(artifact, staged):
            self.assertEqual(staged.parent, self.volume)
            self.assertEqual(staged.suffix, ".tmp")
            self.assertEqual(self.target.read_bytes(), b"old")
            verify(artifact, staged)

        with patch.object(self.service, "_verify_copy", side_effect=check_staged) as check:
            self.service.install(self.artifact, self.drive)
            check.assert_called_once()
        self.assertEqual(self.target.read_bytes(), b"new")
        self.assertEqual(list(self.volume.iterdir()), [self.target])
        self.run_command.assert_called_once_with(["sync"], check=True)

    def test_truncated_copy_fails_verification_before_replacement(self):
        with patch("deploy_tool.service.shutil.copyfileobj", return_value=None):
            with self.assertRaisesRegex(OSError, "does not match"):
                self.service.install(self.artifact, self.drive)
        self.assert_original_preserved()

    def test_out_of_space_cleans_up_partial_copy(self):
        def partial_copy(source, destination):
            destination.write(source.read(1))
            raise OSError("no space")

        with patch("deploy_tool.service.shutil.copyfileobj", side_effect=partial_copy):
            with self.assertRaisesRegex(OSError, "no space"):
                self.service.install(self.artifact, self.drive)
        self.assert_original_preserved()

    def test_failed_flush_preserves_installed_version(self):
        with patch("deploy_tool.service.os.fsync", side_effect=OSError("write failed")):
            with self.assertRaisesRegex(OSError, "write failed"):
                self.service.install(self.artifact, self.drive)
        self.assert_original_preserved()

    def test_volume_change_during_copy_aborts_before_replace(self):
        swapped = UsbVolume(self.volume, "disk3s1", "different")
        with patch.object(self.service, "volumes", side_effect=[[self.drive], [swapped]]):
            with self.assertRaisesRegex(OSError, "changed"):
                self.service.install(self.artifact, self.drive)
        self.assert_original_preserved()

    def test_failed_rename_cleans_up_verified_staging_file(self):
        with patch.object(Path, "replace", side_effect=PermissionError):
            with self.assertRaises(PermissionError):
                self.service.install(self.artifact, self.drive)
        self.assert_original_preserved()


class BuildTests(unittest.IsolatedAsyncioTestCase):
    async def run_build(self, *, code=0, artifact=True):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            app = AddIn("Demo", root, "Demo.g1a")
            if artifact:
                (root / app.filename).write_bytes(b"build")
            stream = asyncio.StreamReader()
            stream.feed_data(b"[100%] Built target [demo]\n")
            stream.feed_eof()
            process = SimpleNamespace(stdout=stream, returncode=code, wait=AsyncMock(return_value=code))
            output = []
            with patch("deploy_tool.service.asyncio.create_subprocess_exec", new=AsyncMock(return_value=process)):
                result = await DeployService(root).build(app, output.append)
                self.assertEqual(result.name, app.filename)
                self.assertEqual(output, ["[100%] Built target [demo]"])

    async def test_build_success(self):
        await self.run_build()

    async def test_build_success_without_artifact(self):
        with self.assertRaises(FileNotFoundError):
            await self.run_build(artifact=False)

    async def test_build_failure(self):
        with self.assertRaisesRegex(RuntimeError, "code 2"):
            await self.run_build(code=2)


if __name__ == "__main__":
    unittest.main()
