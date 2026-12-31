"""Desktop emulator discovery, launch, and window reuse."""

from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch

from deploy_tool.service import AddIn, DeployService


class EmulatorTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.service = DeployService(self.root)
        self.artifact = self.root / "Test add-in.g1a"
        self.artifact.write_bytes(b"build")
        self.app = AddIn("Test", self.root, self.artifact.name)
        self.local = self.root / ".tools" / "emucasiocalc"
        self.local.parent.mkdir()

    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_local_binary_receives_model_and_artifact_as_separate_arguments(self, popen, thread):
        self.local.touch(mode=0o755)
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        self.assertTrue(self.service.emulate(self.artifact))
        self.assertEqual(popen.call_args.args[0], [self.local, "--model", "fx9750g3", self.artifact])
        self.assertTrue(popen.call_args.kwargs["start_new_session"])
        self.assertEqual(popen.call_args.kwargs["stdin"], subprocess.DEVNULL)
        thread.return_value.start.assert_called_once()

    @patch("deploy_tool.emulator.shutil.which", return_value="/usr/bin/emucasiocalc")
    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_path_fallback_reuses_live_window_and_reopens_after_exit(self, popen, thread, which):
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        process.poll.side_effect = [None, 0]
        self.assertTrue(self.service.emulate(self.artifact))
        self.assertEqual(popen.call_args.args[0][0], Path(which.return_value))
        self.assertFalse(self.service.emulate(self.artifact))
        self.assertTrue(self.service.emulate(self.artifact))
        self.assertEqual(popen.call_count, 2)

    def test_missing_executable_suggests_installer(self):
        with patch("deploy_tool.emulator.shutil.which", return_value=None):
            with self.assertRaisesRegex(FileNotFoundError, "install-emulator.sh"):
                self.service.emulate(self.artifact)

    def test_startup_error_includes_exit_code_and_diagnostics(self):
        self.local.write_text("#!/bin/sh\necho 'SDL failed' >&2\nexit 2\n")
        self.local.chmod(0o755)
        with self.assertRaisesRegex(RuntimeError, r"code 2.*SDL failed"):
            self.service.emulate(self.artifact)

    def test_missing_build_cannot_open_an_empty_window(self):
        self.artifact.unlink()
        with patch("deploy_tool.emulator.subprocess.Popen") as popen:
            with self.assertRaises(FileNotFoundError):
                self.service.emulate(self.artifact)
            popen.assert_not_called()

    @patch("deploy_tool.emulator.shutil.which", return_value=None)
    def test_status_before_build_requires_executable_permissions(self, which):
        self.artifact.unlink()
        self.local.touch(mode=0o644)
        self.assertEqual(self.service.emulator_status(self.app), "Not installed")
        self.local.chmod(0o755)
        self.assertEqual(self.service.emulator_status(self.app), "Ready")

    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_status_tracks_selected_artifact_and_window_exit(self, popen, thread):
        self.local.touch(mode=0o755)
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        process.poll.side_effect = [None, 0]
        self.service.emulate(self.artifact)
        self.assertEqual(self.service.emulator_status(self.app), "Running")
        other = AddIn("Other", self.root, "Other.g1a")
        (self.root / other.filename).touch()
        self.assertEqual(self.service.emulator_status(other), "Ready")
        self.assertEqual(self.service.emulator_status(self.app), "Ready")

    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_restart_replaces_only_the_selected_process_without_rebuilding(self, popen, thread):
        self.local.touch(mode=0o755)
        first, second, replacement = Mock(), Mock(), Mock()
        popen.side_effect = [first, second, replacement]
        other = self.root / "Other.g1a"
        other.touch()
        for process in (first, second, replacement):
            process.wait.side_effect = [subprocess.TimeoutExpired("emucasiocalc", 0.6), 0]
            process.poll.return_value = None
        self.service.emulate(self.artifact)
        self.service.emulate(other)
        self.assertTrue(self.service.emulate(self.artifact, restart=True))
        first.terminate.assert_called_once()
        self.assertEqual(first.wait.call_count, 2)
        second.terminate.assert_not_called()
        self.assertFalse(self.service.emulate(self.artifact))
        replacement.poll.assert_called_once()

    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_restart_after_window_closes_does_not_signal_dead_process(self, popen, thread):
        self.local.touch(mode=0o755)
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        process.poll.return_value = 0
        self.service.emulate(self.artifact)
        self.assertTrue(self.service.emulate(self.artifact, restart=True))
        process.terminate.assert_not_called()
        self.assertEqual(popen.call_count, 2)

    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_restart_timeout_keeps_existing_window_without_duplicates(self, popen, thread):
        self.local.touch(mode=0o755)
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 3)
        process.poll.return_value = None
        self.service.emulate(self.artifact)
        with self.assertRaisesRegex(RuntimeError, "Close the existing emulator"):
            self.service.emulate(self.artifact, restart=True)
        self.assertEqual(self.service.emulator_status(self.app), "Running")
        popen.assert_called_once()

    @patch("deploy_tool.emulator.Thread")
    @patch("deploy_tool.emulator.subprocess.Popen")
    def test_missing_executable_does_not_close_existing_window(self, popen, thread):
        self.local.touch(mode=0o755)
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        process.poll.return_value = None
        self.service.emulate(self.artifact)
        self.local.unlink()
        with patch("deploy_tool.emulator.shutil.which", return_value=None):
            with self.assertRaises(FileNotFoundError):
                self.service.emulate(self.artifact, restart=True)
        process.terminate.assert_not_called()
        popen.assert_called_once()
