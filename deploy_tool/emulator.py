"""Manage emuCasioCalc windows opened by this deployment session."""

from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryFile
from threading import Thread


class Emulator:
    def __init__(self, root: Path) -> None:
        self.local = root / ".tools" / "emucasiocalc"
        self.processes: dict[Path, subprocess.Popen] = {}

    def _executable(self) -> Path | None:
        if self.local.is_file() and os.access(self.local, os.X_OK):
            return self.local
        path = shutil.which("emucasiocalc")
        return Path(path) if path else None

    def _running(self, artifact: Path) -> subprocess.Popen | None:
        process = self.processes.get(artifact)
        return process if process is not None and process.poll() is None else None

    def status(self, artifact: Path | None) -> str:
        if artifact and self._running(artifact.resolve()) is not None:
            return "Running"
        return "Ready" if self._executable() else "Not installed"

    def launch(self, artifact: Path, *, restart: bool = False) -> bool:
        """Return False when reusing an existing window for the selected file."""
        artifact = artifact.resolve(strict=True)
        previous = self._running(artifact)
        if previous is not None and not restart:
            return False

        executable = self._executable()
        if not executable:
            raise FileNotFoundError("emuCasioCalc not found. Run ./install-emulator.sh first.")

        if previous is not None:
            previous.terminate()
            try:
                previous.wait(timeout=3)
            except subprocess.TimeoutExpired as error:
                raise RuntimeError("Close the existing emulator window and try again.") from error
            del self.processes[artifact]

        # Keep SDL output off the terminal and surface immediate startup failures.
        with TemporaryFile() as log:
            process = subprocess.Popen(
                [executable, "--model", "fx9750g3", artifact],
                stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            try:
                code = process.wait(timeout=0.6)
            except subprocess.TimeoutExpired:
                self.processes[artifact] = process
                Thread(target=process.wait, daemon=True).start()
                return True
            log.seek(0)
            reason = log.read(2000).decode(errors="replace").strip()
            raise RuntimeError(f"emuCasioCalc exited during startup (code {code}). {reason}")
