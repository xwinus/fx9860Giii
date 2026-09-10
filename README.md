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

### Paper processing timer

Penumbra's **Paper timer** follows four baths: **Developer → Stop bath → Fixer 1 →
Fixer 2**. On the setup screen, select a bath with the up/down arrows and type its
duration in seconds (1–5999); the first digit replaces the selected value and `DEL`
deletes a digit. Settings last until the add-in closes.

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
- `F1` pauses/resumes. `EXIT` stops the session and returns to setup.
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

It auto-discovers every add-in in the repo, builds them, and copies the `.g1a` to the
calculator. A fixed status bar shows the USB connection state live — **green** when the
calculator is mounted, **red** when it isn't (with on-screen guidance). Keys: `i` install,
`b` build only, `r` remove, `d` re-detect, `q` quit.

The TUI is built with [Textual](https://textual.textualize.io/); `./deploy.sh` provisions
a private `.venv` with it automatically on first run (needs `python3`).

> **Note on testing:** there is no reliable emulator for gint add-ins on macOS —
> gint bypasses the Casio OS and drives the hardware directly, so the official Casio
> emulator does not run them correctly. The primary test device is a **physical
> calculator** (the USB iteration loop is fast, at least).

## Automated tests

Run `./tests/run.sh` from the repository root with a host C compiler (`cc`, or set
`CC`). The tests use standard C assertions and AddressSanitizer/UndefinedBehaviorSanitizer;
no calculator toolchain is needed. They cover the timer state machine and scripted
screen interactions using gint stubs. See [tests/README.md](tests/README.md) for
coverage and the physical-device checklist.

## License

[MIT](LICENSE) © 2026 Vaclav Svejcar
