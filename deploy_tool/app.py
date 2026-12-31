"""The interactive deployment workspace."""

from __future__ import annotations

import asyncio
from datetime import datetime
from time import monotonic

from rich.text import Text
from textual import events, on, work
from textual.app import App, ComposeResult, SystemCommand
from textual.binding import Binding
from textual.containers import Horizontal, Vertical, VerticalScroll
from textual.screen import Screen
from textual.theme import Theme
from textual.widgets import Button, Collapsible, Footer, Label, ListView, ProgressBar, RichLog, Select, Static

from .service import AddIn, DeployService, UsbVolume
from .widgets import AppItem, Metric, WorkspaceFooter

STEPS = {
    "install": ("BUILD", "TRANSFER", "VERIFY"),
    "build": ("BUILD",),
    "emulate": ("BUILD", "EMULATE"),
    "restart": ("BUILD", "RESTART"),
    "remove": ("REMOVE",),
}


class DeployApp(App):
    TITLE = "fx deploy"
    SUB_TITLE = "Calculator workspace"
    CSS_PATH = "deploy.tcss"
    BINDINGS = [
        Binding("i", "install", "Install"),
        Binding("b", "build", "Build"),
        Binding("e", "emulate", "Emulate"),
        Binding("x", "restart", "Restart"),
        Binding("r", "remove", "Remove"),
        Binding("t", "target_volume", "Choose USB target", show=False),
        Binding("d", "detect", "Scan"),
        Binding("l", "output", "Output"),
        Binding("q", "quit", "Quit"),
    ]

    def __init__(self, service: DeployService | None = None) -> None:
        super().__init__()
        self.service = service or DeployService()
        self.discovery_error = ""
        try:
            self.addins = self.service.discover()
        except (OSError, ValueError) as error:
            self.addins = []
            self.discovery_error = str(error)
        self.target: UsbVolume | None = None
        self.candidates: list[UsbVolume] = []
        self.statuses = [("offline", None) for _ in self.addins]
        self.emulator_running = False
        self.busy = False
        self.steps = STEPS["install"]
        self.scanning = False
        self.selected_index = 0
        self.register_theme(Theme(
            name="darkroom", primary="#8ae9b4", secondary="#a9bfff",
            accent="#ffc77a", foreground="#e6edf3", background="#10151c",
            surface="#171f29", panel="#1c2733", success="#8ae9b4",
            warning="#ffc77a", error="#ff8c96", dark=True,
            variables={"footer-key-foreground": "#8ae9b4",
                       "footer-description-foreground": "#a3b2c2"},
        ))
        self.theme = "darkroom"

    def compose(self) -> ComposeResult:
        with Horizontal(id="masthead"):
            yield Static("[b]▧  fx[/b] [#8ae9b4]deploy[/]", id="brand")
            yield Static("CALCULATOR WORKSPACE", id="masthead-caption")
            yield Static("○  SCANNING USB", id="connection-badge")
        with Horizontal(id="workspace"):
            with Vertical(id="library"):
                yield Label(f"LIBRARY  /  {len(self.addins):02d}", classes="eyebrow", id="library-title")
                yield ListView(*(AppItem(item, i + 1) for i, item in enumerate(self.addins)), id="apps")
                yield Static("No add-ins yet.\nAdd a project with a CMakeLists.txt and generate_g1a().",
                             id="empty-library", markup=False)
                yield Static("↑ ↓  Browse\nTab  Next panel\n^P   Commands", id="library-help")
                yield Static("CASIO fx-9860GIII\nSH4  /  gint  /  .g1a", id="hardware-note")
            with VerticalScroll(id="detail"):
                with Horizontal(id="metrics"):
                    yield Metric("PACKAGE", id="package-metric")
                    yield Metric("BUILD SIZE", id="size-metric")
                    yield Metric("EMULATOR", id="emulator-metric")
                with Vertical(id="device-panel"):
                    yield Label("01  /  DESTINATION", classes="eyebrow")
                    yield Static("Looking for your calculator…", id="device-title", markup=False)
                    yield Static("USB detection runs in the background.", id="device-help", markup=False)
                    yield Select([], prompt="Choose calculator volume (t)", id="target", compact=True)
                with Horizontal(id="actions"):
                    yield Button("Install", id="install", variant="success")
                    yield Button("Build", id="build")
                    yield Button("Emulate", id="emulate", classes="emulator-action")
                    yield Button("Restart", id="restart", classes="emulator-action")
                    yield Button("Remove", id="remove", variant="error")
                with Vertical(id="activity"):
                    yield Label("02  /  ACTIVITY", classes="eyebrow")
                    yield Static("Ready", id="task-title", markup=False)
                    yield Static("Build or emulate locally. Select USB to install.", id="task-detail", markup=False)
                    yield Static("", id="pipeline")
                    yield ProgressBar(total=1, show_eta=False, show_percentage=False, id="progress")
                with Collapsible(title="Build output", collapsed=True, id="output"):
                    yield RichLog(id="log", wrap=True, markup=False, highlight=False, max_lines=2000)
        yield WorkspaceFooter()

    def on_mount(self) -> None:
        self.query_one("#empty-library").display = not self.addins
        self.query_one("#apps").display = bool(self.addins)
        self.query_one("#target").display = False
        self.query_one("#progress").display = False
        self.query_one("#pipeline").display = False
        self.query_one("#install").tooltip = "Build, transfer, and verify the selected add-in (i)"
        self.query_one("#build").tooltip = "Build locally without a calculator (b)"
        self.query_one("#emulate").tooltip = "Build and run locally in emuCasioCalc (e)"
        self.query_one("#restart").tooltip = "Rebuild and restart this emulator window (x)"
        self.query_one("#remove").tooltip = "Remove the selected add-in from the chosen USB volume (r)"
        self.show_addin()
        self.query_one("#apps", ListView).focus()
        if self.discovery_error:
            self.log_line(self.discovery_error, "error")
            self.query_one("#output", Collapsible).collapsed = False
        self.refresh_devices()
        self.set_interval(2, self.refresh_devices)

    def on_resize(self, event: events.Resize) -> None:
        self.set_class(event.size.width < 95, "compact")
        self.set_class(event.size.width < 65, "narrow")
        self.set_class(event.size.width < 59 or 65 <= event.size.width < 80, "wrap-actions")
        self.query_one(Footer).compact = event.size.width < 95
        self.set_class(event.size.height < 34, "short")

    @property
    def selected(self) -> AddIn | None:
        return self.addins[self.selected_index] if self.addins else None

    @on(ListView.Highlighted, "#apps")
    def select_addin(self, event: ListView.Highlighted) -> None:
        if event.list_view.index is not None:
            self.selected_index = event.list_view.index
            self.show_addin()

    def show_addin(self) -> None:
        item = self.selected
        if item:
            status, size = self.statuses[self.selected_index]
            self.query_one("#package-metric", Metric).set_value(item.filename)
            self.query_one("#size-metric", Metric).set_value(f"{size / 1024:.1f} KiB" if size is not None else "Not built yet")
            self.query_one("#install", Button).label = "Reinstall" if status in ("match", "present") else "Install"
            self.show_emulator(item)
        else:
            self.query_one("#restart").display = False
        self.sync_actions()

    def show_emulator(self, item: AddIn) -> None:
        state = self.service.emulator_status(item)
        self.emulator_running = state == "Running"
        metric = self.query_one("#emulator-metric", Metric)
        metric.set_value(state)
        metric.set_class(self.emulator_running, "running")
        metric.set_class(state == "Not installed", "missing")
        self.query_one("#emulate").display = not self.emulator_running
        self.query_one("#restart").display = self.emulator_running

    def sync_actions(self) -> None:
        for action in STEPS:
            self.query_one(f"#{action}", Button).disabled = not self.check_action(action, ())
        self.query_one("#target", Select).disabled = self.busy
        self.query_one("#apps", ListView).disabled = self.busy
        self.query_one("#actions").set_class(self.target is not None, "usb")
        self.refresh_bindings()

    def check_action(self, action: str, parameters: tuple[object, ...]) -> bool | None:
        if action in STEPS:
            if action == "restart" and not self.emulator_running:
                return False
            if self.busy or not self.selected:
                return None
            if action in ("install", "remove") and not self.target:
                return None
            if action == "remove" and self.statuses[self.selected_index][0] not in ("match", "differ", "present"):
                return None
        return True

    @work(group="detection")
    async def refresh_devices(self) -> None:
        if self.busy or self.scanning:
            return
        self.scanning = True
        try:
            candidates = await asyncio.to_thread(self.service.volumes)
            if self.busy:
                return
            if candidates != self.candidates:
                self.candidates = candidates
                if self.target is not None and self.target not in candidates:
                    self.set_target(None)
                selector = self.query_one("#target", Select)
                selector.expanded = False
                with selector.prevent(Select.Changed):
                    selector.set_options([(Text(str(drive.path)), drive) for drive in candidates])
                    selector.value = self.target or Select.NULL
            self.show_device()
            target = self.target
            statuses = await asyncio.to_thread(self.service.inspect, self.addins, target)
            if self.busy or target != self.target:
                return
            self.statuses = statuses
            for widget, (status, _) in zip(self.query(AppItem), statuses):
                widget.set_status(status)
            self.show_addin()
        except Exception as error:
            self.candidates = []
            self.set_target(None)
            self.show_device(str(error))
        finally:
            self.scanning = False

    def set_target(self, target: UsbVolume | None) -> None:
        self.target = target
        if target is None:
            selector = self.query_one("#target", Select)
            selector.expanded = False
            with selector.prevent(Select.Changed):
                selector.clear()
        self.statuses = [("offline", size) for _, size in self.statuses]
        for widget in self.query(AppItem):
            widget.set_status("offline")
        self.show_addin()

    def show_device(self, error: str = "") -> None:
        if error:
            badge, title, detail = "!  SCAN FAILED", "USB scan unavailable", error
        elif self.target:
            badge, title = "●  USB SELECTED", "Calculator volume"
            detail = "Eject the calculator after transferring."
        elif self.candidates:
            badge, title = "◇  CHOOSE TARGET", "USB volumes detected"
            detail = "Check the drive name before installing."
        else:
            badge, title = "○  USB OFFLINE", "No USB target"
            detail = "Connect the calculator and choose ‘USB Flash’."
        self.query_one("#connection-badge", Static).update(badge)
        self.query_one("#connection-badge").set_class(bool(self.target), "connected")
        self.query_one("#device-title", Static).update(title)
        self.query_one("#device-help", Static).update(detail)
        self.query_one("#device-panel").set_class(bool(self.target), "connected")
        self.query_one("#target").display = bool(self.candidates)

    @on(Select.Changed, "#target")
    def choose_target(self, event: Select.Changed) -> None:
        if self.busy or event.value != event.select.value:
            return
        target = None if event.value is Select.NULL else event.value
        if target is not None and target not in self.candidates:
            return
        self.set_target(target)
        self.show_device()
        self.refresh_devices()

    def log_line(self, message: str, style: str = "") -> None:
        text = Text(f"{datetime.now():%H:%M:%S}  ", style="#718498")
        line = Text.from_ansi(message)
        if style:
            line.stylize({"error": "#ff8c96", "success": "#8ae9b4"}.get(style, ""))
        text.append(line)
        self.query_one("#log", RichLog).write(text)

    def set_phase(self, title: str, detail: str, phase: int = 0) -> None:
        self.query_one("#task-title", Static).update(title)
        self.query_one("#task-detail", Static).update(detail)
        text = Text()
        for i, label in enumerate(self.steps, 1):
            if i > 1:
                text.append("  ───  ", style="#435264")
            text.append(f"{i:02d}  {label}", style="#8ae9b4 bold" if i == phase else "#718498")
        self.query_one("#pipeline", Static).update(text)
        self.log_line(title)

    @on(Button.Pressed)
    def press_action(self, event: Button.Pressed) -> None:
        if event.button.id in STEPS:
            self.start_operation(event.button.id)

    def action_install(self) -> None:
        self.start_operation("install")

    def action_build(self) -> None:
        self.start_operation("build")

    def action_emulate(self) -> None:
        self.start_operation("emulate")

    def action_restart(self) -> None:
        self.start_operation("restart")

    def action_remove(self) -> None:
        self.start_operation("remove")

    def action_target_volume(self) -> None:
        if self.candidates and not self.busy:
            selector = self.query_one("#target", Select)
            selector.scroll_visible()
            selector.action_show_overlay()

    def action_detect(self) -> None:
        self.refresh_devices()

    def action_output(self) -> None:
        panel = self.query_one("#output", Collapsible)
        panel.collapsed = not panel.collapsed
        panel.scroll_visible()

    def action_quit(self) -> None:
        if self.busy:
            self.notify("Wait for the current operation to finish.", title="Task in progress")
        else:
            self.exit()

    def get_system_commands(self, screen: Screen):
        yield from super().get_system_commands(screen)
        if self.emulator_running:
            yield SystemCommand("Restart emulator", "Rebuild and restart this emulator window", self.action_restart)
        for title, help_text, callback in (
            ("Install add-in", "Build, transfer, and verify on the selected USB volume", self.action_install),
            ("Build add-in", "Compile locally with fxSDK", self.action_build),
            ("Emulate add-in", "Build and run locally in emuCasioCalc", self.action_emulate),
            ("Scan USB volumes", "Refresh connected devices", self.action_detect),
            ("Toggle build output", "Show or hide the full activity log", self.action_output),
        ):
            yield SystemCommand(title, help_text, callback)

    def start_operation(self, operation: str) -> None:
        if not self.check_action(operation, ()):
            return
        item = self.selected
        if item is None:
            return
        self.busy = True
        self.steps = STEPS[operation]
        self.query_one("#pipeline").display = True
        self.sync_actions()
        self.query_one("#activity").remove_class("failed", "complete")
        progress = self.query_one("#progress", ProgressBar)
        progress.display = True
        progress.update(total=None, progress=0)
        self.call_after_refresh(self.query_one("#activity").scroll_visible)
        self.run_operation(operation, item, self.target)

    @work(group="operation")
    async def run_operation(self, operation: str, item: AddIn, target: UsbVolume | None) -> None:
        started = monotonic()
        try:
            if operation == "remove":
                assert target is not None
                self.set_phase(f"Removing {item.name}", f"From {target.path}", 1)
                await asyncio.to_thread(self.service.remove, item, target)
                result = "Add-in removed"
                detail = f"{item.filename} removed from {target.path.name}."
            else:
                self.set_phase(f"Building {item.name}", "fxSDK is compiling your add-in. Output is available below.", 1)
                artifact = await self.service.build(item, self.log_line)
                result, detail = "Build complete", f"{artifact.name} is ready to install."
                if operation in ("emulate", "restart"):
                    restart = operation == "restart"
                    title = "Restarting emuCasioCalc" if restart else "Starting emuCasioCalc"
                    self.set_phase(title, f"{artifact.name} · fx-9750GIII profile", 2)
                    launched = await asyncio.to_thread(self.service.emulate, artifact, restart=restart)
                    result = "Emulator restarted" if restart else "Emulator started"
                    if not launched:
                        result = "Emulator already open"
                    detail = f"{artifact.name} · b rebuild · x restart"
                elif operation == "install":
                    assert target is not None
                    self.set_phase("Transferring to calculator", f"{artifact.name} → {target.path.name}", 2)
                    await asyncio.to_thread(self.service.install, artifact, target)
                    self.set_phase("Verifying transfer", "Comparing the local and installed file checksums.", 3)
                    await asyncio.to_thread(self.service.verify, artifact, target)
                    result, detail = "Installed & verified", f"Eject {target.path.name} before unplugging."
            self.set_phase(result, f"{detail}  ·  {monotonic() - started:.1f}s")
            self.query_one("#activity").add_class("complete")
            self.query_one("#progress", ProgressBar).update(total=1, progress=1)
            self.notify(detail, title=result, timeout=4)
        except Exception as error:
            self.set_phase("Operation failed", str(error))
            self.log_line(str(error), "error")
            self.query_one("#activity").add_class("failed")
            self.query_one("#progress").display = False
            self.query_one("#output", Collapsible).collapsed = False
            self.call_after_refresh(self.query_one("#output").scroll_visible)
            self.notify(str(error), title="Operation failed", severity="error", timeout=6)
        finally:
            self.busy = False
            self.show_addin()
            self.refresh_devices()
