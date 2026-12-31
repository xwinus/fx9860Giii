"""Desktop emulator discovery, launch, and window reuse."""

from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from deploy_tool.service import DeployService


class EmulatorTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.service = DeployService(self.root)
        self.artifact = self.root / "Test add-in.g1a"
        self.artifact.write_bytes(b"build")
        self.local = self.root / ".tools" / "emucasiocalc"
        self.local.parent.mkdir()

    @patch("deploy_tool.service.Thread")
    @patch("deploy_tool.service.subprocess.Popen")
    def test_local_binary_receives_model_and_artifact_as_separate_arguments(self, popen, thread):
        self.local.touch()
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        self.assertTrue(self.service.emulate(self.artifact))
        self.assertEqual(popen.call_args.args[0], [self.local, "--model", "fx9750g3", self.artifact])
        self.assertTrue(popen.call_args.kwargs["start_new_session"])
        self.assertEqual(popen.call_args.kwargs["stdin"], subprocess.DEVNULL)
        thread.return_value.start.assert_called_once()

    @patch("deploy_tool.service.shutil.which", return_value="/usr/bin/emucasiocalc")
    @patch("deploy_tool.service.Thread")
    @patch("deploy_tool.service.subprocess.Popen")
    def test_path_fallback_reuses_live_window_and_reopens_after_exit(self, popen, thread, which):
        process = popen.return_value
        process.wait.side_effect = subprocess.TimeoutExpired("emucasiocalc", 0.6)
        process.poll.side_effect = [None, 0]
        self.assertTrue(self.service.emulate(self.artifact))
        self.assertEqual(popen.call_args.args[0][0], which.return_value)
        self.assertFalse(self.service.emulate(self.artifact))
        self.assertTrue(self.service.emulate(self.artifact))
        self.assertEqual(popen.call_count, 2)

    def test_missing_executable_suggests_installer(self):
        with patch("deploy_tool.service.shutil.which", return_value=None):
            with self.assertRaisesRegex(FileNotFoundError, "install-emulator.sh"):
                self.service.emulate(self.artifact)

    def test_startup_error_includes_exit_code_and_diagnostics(self):
        self.local.write_text("#!/bin/sh\necho 'SDL failed' >&2\nexit 2\n")
        self.local.chmod(0o755)
        with self.assertRaisesRegex(RuntimeError, r"code 2.*SDL failed"):
            self.service.emulate(self.artifact)

    def test_missing_build_cannot_open_an_empty_window(self):
        self.artifact.unlink()
        with patch("deploy_tool.service.subprocess.Popen") as popen:
            with self.assertRaises(FileNotFoundError):
                self.service.emulate(self.artifact)
            popen.assert_not_called()
