# CLAUDE.md

Guidance for Claude Code when working in this repository.

## What this is

Custom add-ins for the **Casio fx-9860GIII** graphing calculator, written in **C**
on top of the **gint** kernel and built with the **fxSDK** cross-toolchain.
Each program compiles to a `.g1a` add-in transferred to the calculator over USB.

The user (repo owner) is Czech — **reply in Czech** unless asked otherwise.
Repository files (code, README, comments) are written in **English**.

## Hardware constraints (keep these in mind for any code)

- CPU: SuperH SH-4A (SH7305), 32-bit, no FPU worth relying on — prefer integer math.
- Display: monochrome, **128×64 px**. Design UIs for that size; text is ~21×8 chars.
- ~61 kB user RAM — keep memory footprint small.
- `.g1a` internal add-in name is limited to **8 characters** (e.g. `PENUMBRA`).
- Runs in a darkroom: consider the backlight / a dim, high-contrast UI.

## Toolchain

- Installed via `./install-toolchain.sh` (Homebrew + GiteaPC) into `~/.local`.
- Requires `~/.local/bin` on `PATH` (`fxsdk`, `sh-elf-gcc`, `fxlink`).
- gint / fxSDK come from Planète Casio's Gitea forge (not GitHub); update with
  `giteapc install -u`.

## Common commands

```bash
cd penumbra                # work inside an add-in project
fxsdk build-fx             # build -> Penumbra.g1a
./deploy.sh                # TUI: build + install / reinstall / remove on the calc
```

- `fxsdk new` does **not** work here (needs Bash 4+; macOS ships 3.2). Scaffold a new
  add-in by copying an existing project's `CMakeLists.txt`, `src/`, `assets-fx/`.
- The G-III is **USB Mass Storage**: installing an add-in = copying its `.g1a` to the
  volume macOS auto-mounts under `/Volumes` (`deploy.sh` does this). `fxsdk send` is
  only for older, non-mass-storage models.

A gint add-in project uses CMake (`CMakeLists.txt`) with `find_package(Gint)`, sources
in `src/`, and the fx-9860 menu icon at `assets-fx/icon.png` (**30×19**, 1-bit; the OS
draws the menu-position letter over the icon's bottom-right corner, so leave a dark
block there).

## Deploy tool

`deploy.sh` provisions Textual 8.2.8 in `.venv` and launches `deploy_tui.py`.
The implementation is in `deploy_tool/`: `app.py` orchestrates the workspace,
`widgets.py` contains visual elements, `deploy.tcss` owns responsive styling, and
`service.py` handles discovery, USB, builds, and checksum verification.
Blocking device/file operations run through `asyncio.to_thread`; builds stream
output asynchronously. Multiple USB candidates require target selection. Keep
actions serialized and errors visible in the activity panel and expandable log.
Test with `.venv/bin/python -m unittest discover -s tests -p 'test_deploy_*.py'`.

## UI conventions (penumbra code)

- Default font is `gint_font5x7`: 5×7 px glyphs (~6 px advance, ~7 px line height).
  On 128×64 that's ~21 chars wide. The footer occupies rows ~57–63 — keep content above.
- `ui.c` / `ui.h`: shared helpers — `ui_title()` (centered title + rule at y=10),
  `ui_footer()` (bottom hint), `ui_intfield` (editable non-negative integer input).
- `main.c`: data-driven menu that dispatches to `screen_*()` functions declared in
  `screens.h`. Each feature is its own `src/<feature>.c` with a `screen_<feature>()`
  event loop that returns on `KEY_EXIT`.
- **No FPU**: format decimals with integer math (compute tenths, print with `%d.%d`).
- Paper processing: `paper_timer.c` / `.h` contain the host-testable state machine;
  `paper_timer_screen.c` handles settings, RTC reads, and keys;
  `paper_timer_view.c` draws 32-pixel digits. Time comes from `rtc_ticks()` at
  128 Hz with midnight wrap; a separate timer only wakes the UI. Each next bath
  starts manually with EXE, which can also advance during countdown or pause.
  EXE in the final active bath finishes the print; another press restarts it.
  Settings persist only while the add-in stays open.

## Testing

There is **no reliable macOS emulator** for gint add-ins (gint bypasses the Casio OS
and drives hardware directly). Do not assume code can be run/verified locally — it is
tested on a **physical calculator**. When making changes, reason carefully about
correctness rather than relying on execution, and flag anything that can only be
confirmed on-device.

Run `./tests/run.sh` from the repository root for native C assertion tests with
address/undefined-behavior sanitizers. These cover timer logic and screen flows
using gint stubs; actual clock accuracy and LCD readability still need hardware.

## Projects

- **penumbra/** — darkroom companion (the flagship app). Menu-driven add-in for black &
  white film and prints. **Built:** main menu, chemistry dilution (`1+X` notation),
  four-bath paper timer (developer, stop bath, fixer 1, fixer 2).
  **Stubs** (`screen_soon`): temperature compensation. **Planned:**
  f-stop printing, exposure rescaling. Scope is strictly darkroom (no in-camera/shooting
  features).

The repo may hold other, unrelated fx-9860GIII add-ins over time — `install-toolchain.sh`
and the toolchain are generic, not tied to any single app.
