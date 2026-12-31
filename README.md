# fx-9860GIII

A collection of custom programs (add-ins) for the **Casio fx-9860GIII** graphing calculator.

Programs are written in **C** on top of the **[gint](https://git.planet-casio.com/Lephenixnoir/gint)**
kernel and built with the **[fxSDK](https://git.planet-casio.com/Lephenixnoir/fxsdk)** (a SuperH SH4
cross-compiler). The output is a `.g1a` add-in that is transferred to the calculator over USB.

## About the calculator

| | |
|---|---|
| CPU | SuperH SH-4A (SH7305), 32-bit |
| Display | monochrome, 128×64 px |
| RAM | ~61 kB for user programs |
| Add-in format | `.g1a` (internal name max. 8 characters) |

## Projects

| Project | Description | Status |
|---------|-------------|--------|
| [**penumbra/**](penumbra/) | A darkroom companion — a menu of calculations for black & white film and prints (chemistry dilution, development time/temperature compensation, development timer, f-stop printing, exposure rescaling…). | 🚧 in progress |

### Menu and number entry

Select a tool with the arrows and `EXE`, or press `F1` (MIX) for chemistry
dilution and `F2` (TMR) for the paper timer. `EXIT` goes back one screen.
The highlighted value is ready for replacement. Type the first digit to
replace it and additional digits to append. `DEL` deletes the last digit.
A `!` marks an invalid value. Correct it with `DEL` or reselect the field
and type again. Leaving a screen with invalid inputs discards those edits.
Valid settings are remembered until the add-in closes.

### Chemistry dilution

Use `F1` or up for the water parts in a 1+X mix (0–999). Use `F2` or down
for the total volume (1–9999 ml). Stock and water amounts update as you type.
For example, 1+19 at 1000 ml gives 50.0 ml stock and 950.0 ml water.
If the stock would round to 0.0 ml, the screen warns about the small amount
instead of showing a zero-stock recipe.

### Paper processing timer

Penumbra's **Paper timer** follows four baths: **Developer → Stop bath → Fixer 1 →
Fixer 2**. On the setup screen, select a bath with the up/down arrows and type its
duration in seconds (1–5999). The right column previews the time as `MM:SS`.
Pressing `EXE` with invalid times selects the first invalid bath for correction.

**Blinking is on by default.** At the end of each bath, including the last
fixer, the screen alternates between normal and inverted colors every half
second until you continue or exit. Press `F1` on the setup screen to toggle
blinking for this session. With blinking off, the completion banner stays
visible and steady.

The user-selected defaults target **ILFORD MULTIGRADE FB paper at 20°C**, with
working-strength chemistry prepared at these dilutions (concentrate + water):

| Bath | Chemistry | Dilution | Default time |
|------|-----------|----------|--------------|
| Developer | ILFORD MULTIGRADE | 1+9 | 120 seconds |
| Stop bath | ILFORD ILFOSTOP | 1+19 | 30 seconds |
| Fixer 1 | ILFORD RAPID FIXER | 1+4 | 60 seconds |
| Fixer 2 | ILFORD RAPID FIXER | 1+4 | 60 seconds |

ILFORD recommends two minutes for FB paper in MULTIGRADE 1+9 at 20°C (range
1½–3 minutes), and ten seconds in ILFOSTOP 1+19. See the
[B&W Paper Developers technical sheet, page 3](https://www.ilfordphoto.com/amfile/file/download/file/1828/product/719/).

The [RAPID FIXER technical sheet, pages 2–3](https://www.ilfordphoto.com/amfile/file/download/file/1833/product/711/)
gives one minute for FB paper in fresh 1+4 fixer at 20°C, and specifies splitting
the recommended time equally between two baths. This gives **30 + 30 seconds**.
The app uses the user's preferred longer times: **30 seconds in the stop bath**
and **60 seconds in each fixer bath**.
Use equal solution volumes; when bath 1 reaches capacity, discard it, move bath 2
to position 1, and prepare a fresh bath 2. Times remain editable for other
dilutions or processes; washing follows the final fixing bath.

- `EXE` opens the ready screen; another `EXE` starts the developer countdown.
- The running screen shows **32-pixel-tall MM:SS digits** and the bath number/name.
- During the countdown, `F1` pauses or resumes. A paused timer uses a steady
  inverted display. `EXIT` stops the session and returns to setup.
- `EXE` also advances immediately from a running or paused bath, starting the
  next bath with its full duration. In Fixer 2, it finishes the current print;
  a separate press starts another print.
- At zero, a contrasting **BATH DONE** banner stays visible. Transfer the paper,
  then press `EXE` once to start the next bath with its full duration. Holding
  `EXE` does not advance multiple steps.
- After Fixer 2, **PRINT DONE** appears; `EXE` starts another print with the same
  times. `EXIT` from setup returns to the main menu.

Elapsed time comes from gint's hardware RTC counter (128 ticks/second), including
midnight rollover. A separate 50 ms timer wakes the UI; redraw delays do not
accumulate in the countdown. RTC resolution is not a guarantee of clock accuracy:
check the actual device against a reference clock. While the timer screen is open,
OS menu/power-off shortcuts are disabled; use `EXIT` to leave it.

## Environment setup (macOS)

Install the full toolchain (fxSDK + SH4 cross-GCC + gint) with the bundled script:

```bash
./install-toolchain.sh          # interactive install
./install-toolchain.sh --help   # options
```

The script uses Homebrew and [GiteaPC](https://git.planet-casio.com/Lephenixnoir/GiteaPC),
is idempotent (just re-run it after a failure) and installs into `~/.local`.
Building the cross-compiler takes **30–60 minutes**.

After installation, open a new terminal and verify:

```bash
fxsdk --version
sh-elf-gcc --version
```

## Development workflow

```bash
cd <app>                   # e.g. cd penumbra
fxsdk build-fx             # compile -> .g1a
```

> `fxsdk new` is unavailable here (it relies on Bash 4+; macOS ships Bash 3.2).
> New add-ins are scaffolded by hand — copy an existing project's `CMakeLists.txt`,
> `src/` and `assets-fx/icon.png` as a starting point.

## Deploying to the calculator

The fx-9860GIII (G-III series) connects as **USB Mass Storage**; on macOS its storage
mounts as a removable volume under `/Volumes`, and installing an add-in means copying
its `.g1a` onto that volume. The bundled TUI handles build + detect + copy:

```bash
./deploy.sh                # full-screen TUI: install / reinstall / remove
```

The **fx deploy** workspace discovers add-ins and shows a library, package details,
build size, and installation status. A dark theme with mint accents, clickable
actions, focus states, and tooltips supports both mouse and keyboard use. The
layout adapts to smaller terminals; the detail panel scrolls when needed.

- USB detection runs in the background. **Select the calculator volume explicitly**
  even when only one drive is available. Press `t`, choose the volume with
  the arrow keys, and press Enter. If it disappears, the available disk
  identifiers change, or a scan fails, select the volume again.
- Install builds the add-in, writes a temporary file on the selected volume,
  verifies its checksum, and replaces the installed file. A final checksum
  verifies the installed copy. Allow enough space for both files during an update.
- Build output is collapsible and opens automatically on failure. Builds work
  without a calculator; device actions become available when a target is selected.
- Press `i` to install or reinstall, `b` to build, `e` to emulate, `x` to restart
  the emulator, `r` to remove, `d` to scan USB, `l` to toggle output, and `q` to quit.
  Use `Tab` to move focus, arrows to select an add-in, and `Ctrl+P` for the
  command palette. Wait for the current operation to finish before quitting.

The TUI uses [Textual](https://textual.textualize.io/) **8.2.8**. `./deploy.sh`
provisions a private `.venv` and installs that version when needed (requires
Python 3.10+). `deploy_tui.py` is the entry point; `deploy_tool/` separates the
interface, widgets, stylesheet, emulator management, and build/USB services.

### Emulating an add-in on macOS

The optional [emuCasioCalc](https://github.com/joserodpt/emuCasioCalc)
emulator runs the same `.g1a` file you would copy to the calculator. After
setting up fxSDK, run these commands from the repository root.

```bash
brew install cmake sdl3 python3   # if missing
./install-emulator.sh             # one-time setup
./deploy.sh
```

Select an add-in and press **`e`** or click **Emulate**. The TUI builds it
and opens a separate window without using USB. The `fx9750g3` profile covers
the fx-9860GIII. Press **`b`** after editing to rebuild. With **File → Reload
when the file changes** enabled, the emulator reloads the updated file.
Pressing `e` again in the same TUI session reuses the running window for
that file. The emulator indicator shows **Not installed**, **Ready**, or
**Running** for the selected add-in. While its window is running, press
**`x`** or click **Restart** to rebuild and open a fresh emulator process,
even when the file has not changed. Restart discards the emulated session.
Close the emulator separately when finished.

The setup script downloads a pinned source archive, verifies its SHA-256
checksum, and builds `.tools/emucasiocalc`. If that file is absent, the TUI
looks for `emucasiocalc` on `PATH`. Building and USB deployment work without
the emulator. Use the physical calculator for timing accuracy, keyboard
behavior, and LCD readability checks.

## Automated tests

Run `./tests/run.sh` from the repository root with a host C compiler (`cc`, or set
`CC`). The tests use standard C assertions and AddressSanitizer/UndefinedBehaviorSanitizer;
no calculator toolchain is needed. They cover dilution arithmetic, input handling,
the timer state machine, and scripted screen interactions using gint stubs. See [tests/README.md](tests/README.md) for
coverage and the physical-device checklist.

For the deployment tool, run
`.venv/bin/python -m unittest discover -s tests -p 'test_deploy_*.py'` after the
launcher has provisioned its environment. These tests use temporary files and
Textual's headless Pilot; they do not install or remove anything on a calculator.

## License

[MIT](LICENSE) © 2026 Vaclav Svejcar
