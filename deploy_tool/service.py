"""Filesystem, build, emulator, and USB operations."""

from __future__ import annotations

import asyncio
import hashlib
import os
import plistlib
import re
import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path
from tempfile import TemporaryFile
from threading import Thread
from typing import Callable

REPO = Path(__file__).resolve().parents[1]


@dataclass(frozen=True)
class AddIn:
    name: str
    directory: Path
    filename: str

    def artifact(self) -> Path | None:
        for path in (self.directory / self.filename,
                     self.directory / "build-fx" / self.filename):
            if path.is_file():
                return path
        return None


def discover_apps(root: Path) -> list[AddIn]:
    apps = []
    for cmake in sorted(root.glob("*/CMakeLists.txt")):
        source = cmake.read_text(errors="replace")
        source = re.sub(r"#[^\n]*", "", source)
        block = re.search(r"generate_g1a\((.*?)\)", source, re.S)
        if not block:
            continue
        output = re.search(r'OUTPUT\s+"([^"\n]+\.g1a)"', block[1])
        name = re.search(r'NAME\s+"([^"\n]+)"', block[1])
        filename = output[1] if output else f"{cmake.parent.name}.g1a"
        if Path(filename).name != filename:
            raise ValueError(f"Add-in output must be a filename: {filename}")
        apps.append(AddIn(name[1] if name else cmake.parent.name,
                          cmake.parent, filename))
    return apps


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def artifact_status(app: AddIn, volume: Path | None) -> tuple[str, int | None]:
    local = app.artifact()
    size = local.stat().st_size if local else None
    if volume is None:
        return "offline", size
    installed = volume / app.filename
    if not installed.is_file():
        return "absent", size
    if local is None:
        return "present", size
    return ("match" if sha256(local) == sha256(installed) else "differ"), size


class DeployService:
    def __init__(self, root: Path = REPO) -> None:
        self.root = root
        self._emulators: dict[Path, subprocess.Popen] = {}

    def discover(self) -> list[AddIn]:
        return discover_apps(self.root)

    def volumes(self) -> list[Path]:
        root = Path("/Volumes")
        if not root.exists():
            return []
        candidates = []
        for path in sorted(root.iterdir()):
            if not path.is_dir():
                continue
            result = subprocess.run(
                ["diskutil", "info", "-plist", str(path)],
                capture_output=True, timeout=5, check=False,
            )
            if result.returncode:
                continue
            info = plistlib.loads(result.stdout)
            if info.get("RemovableMedia") and info.get("BusProtocol") == "USB":
                candidates.append(path)
        return candidates

    def inspect(self, apps: list[AddIn], volume: Path | None) -> list[tuple[str, int | None]]:
        results = []
        for app in apps:
            try:
                results.append(artifact_status(app, volume))
            except OSError:
                results.append(("unreadable", None))
        return results

    async def build(self, app: AddIn, output: Callable[[str], None]) -> Path:
        env = dict(os.environ)
        env["PATH"] = str(Path.home() / ".local/bin") + os.pathsep + env.get("PATH", "")
        process = await asyncio.create_subprocess_exec(
            "fxsdk", "build-fx", cwd=app.directory, env=env,
            stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT,
        )
        try:
            assert process.stdout is not None
            async for line in process.stdout:
                output(line.decode(errors="replace").rstrip())
            code = await process.wait()
            if code:
                raise RuntimeError(f"Build exited with code {code}. See build output.")
        finally:
            if process.returncode is None:
                process.terminate()
                await process.wait()
        artifact = app.artifact()
        if artifact is None:
            raise FileNotFoundError(f"Build completed without {app.filename}.")
        return artifact

    def emulate(self, artifact: Path) -> bool:
        """Launch a separate window, or return False if it already watches this file."""
        artifact = artifact.resolve(strict=True)
        previous = self._emulators.get(artifact)
        if previous is not None and previous.poll() is None:
            return False

        local = self.root / ".tools" / "emucasiocalc"
        executable = local if local.is_file() else shutil.which("emucasiocalc")
        if not executable:
            raise FileNotFoundError("emuCasioCalc not found. Run ./install-emulator.sh first.")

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
                self._emulators[artifact] = process
                Thread(target=process.wait, daemon=True).start()
                return True
            log.seek(0)
            reason = log.read(2000).decode(errors="replace").strip()
            raise RuntimeError(f"emuCasioCalc exited during startup (code {code}). {reason}")

    def _check_target(self, volume: Path) -> None:
        if volume not in self.volumes():
            raise OSError("The selected USB volume is no longer connected.")

    def install(self, artifact: Path, volume: Path) -> None:
        self._check_target(volume)
        shutil.copy2(artifact, volume / artifact.name)
        subprocess.run(["sync"], check=True)

    def verify(self, artifact: Path, volume: Path) -> None:
        if sha256(artifact) != sha256(volume / artifact.name):
            raise OSError("The transferred file does not match the build. Install again.")

    def remove(self, app: AddIn, volume: Path) -> None:
        self._check_target(volume)
        target = volume / app.filename
        if not target.is_file():
            raise FileNotFoundError(f"{app.filename} is not installed on this volume.")
        target.unlink()
        subprocess.run(["sync"], check=True)
