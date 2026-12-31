"""Reusable visual elements for the deployment workspace."""

from rich.text import Text
from textual.app import ComposeResult
from textual.containers import Vertical
from textual.widgets import Label, ListItem, Static

from .service import AddIn

STATUS = {
    "offline": ("LOCAL ONLY", "#8b9bac"),
    "absent": ("NOT INSTALLED", "#8b9bac"),
    "match": ("UP TO DATE", "#8ae9b4"),
    "differ": ("UPDATE AVAILABLE", "#ffc77a"),
    "present": ("ON DEVICE", "#a9bfff"),
    "unreadable": ("UNAVAILABLE", "#ff8c96"),
}


class AppItem(ListItem):
    def __init__(self, app: AddIn, number: int) -> None:
        super().__init__()
        self.addin = app
        self.number = number

    def compose(self) -> ComposeResult:
        yield Label(Text(f"{self.number:02d}  {self.addin.name}", style="bold"), classes="app-name")
        yield Label("LOCAL ONLY", classes="app-badge")

    def set_status(self, status: str) -> None:
        label, color = STATUS[status]
        self.query_one(".app-badge", Label).update(Text(f"    {label}", style=color))


class Metric(Vertical):
    def __init__(self, title: str, *, id: str) -> None:
        super().__init__(id=id, classes="metric")
        self.caption = title

    def compose(self) -> ComposeResult:
        yield Label(self.caption, classes="eyebrow")
        yield Static("—", classes="metric-value", markup=False)

    def set_value(self, value: str) -> None:
        self.query_one(".metric-value", Static).update(value)


class DeviceArt(Static):
    def render(self) -> Text:
        return Text(
            "╭────────────────────╮\n"
            "│  CASIO             │\n"
            "│  ┌──────────────┐  │\n"
            "│  │  fx-9860GIII │  │\n"
            "│  │  ADD-IN .g1a │  │\n"
            "│  └──────────────┘  │\n"
            "│  ▪ ▪ ▪ ▪ ▪ ▪       │\n"
            "│  ▪ ▪ ▪ ▪ ▪ ▪       │\n"
            "╰────────────────────╯", style="#8ae9b4",
        )
