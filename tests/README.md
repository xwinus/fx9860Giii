# Penumbra tests

Run `./tests/run.sh` from the repository root. Requires a host C11 compiler with
AddressSanitizer and UndefinedBehaviorSanitizer support (macOS Clang works).
Temporary executables are removed automatically. No third-party test framework
is required; assertions stay enabled.

- `test_paper_timer.c`: thirteen unit tests covering the four-stage sequence, repeat
  prints, fractional seconds, manual transfers, pause/resume, midnight rollover,
  delayed updates, duration boundaries, invalid arguments, early advancement,
  and finishing the last bath without restarting at the expiry boundary.
- `test_paper_timer_ui.c`: eight tests using `stubs/gint/` for a complete session,
  held-key filtering, pause/abort cleanup, input correction, unavailable hardware
  timers, all displayed times from 00:00 to 99:59, equal-duration transitions,
  and early EXE transitions while running or paused.
  Drawing stubs check screen bounds with the standard 5×7 font metrics.

The stubs test application behavior, not the real keyboard scanner, LCD, or RTC.
There is no numerical coverage threshold. Add expected, boundary, and error tests
for new functionality; keep tests in this directory as `test_<module>.c`.

## Deployment workspace

After `./deploy.sh` provisions its environment, run:

```bash
.venv/bin/python -m unittest discover -s tests -p 'test_deploy_*.py'
```

The Python tests use standard-library `unittest`, temporary directories, and
Textual's headless Pilot. `test_deploy_service.py` covers discovery, file status,
USB filtering, build output/errors, transfer verification, and removal.
`test_deploy_emulator.py` checks emulator discovery, launch arguments, window
reuse, and startup failures without opening a desktop window.
`test_deploy_ui.py` covers keyboard/mouse actions, empty/offline states, explicit
USB selection, offline emulation, failure recovery, disconnected devices, duplicate actions, the
command palette, and terminal resizing. Device operations use a fake service;
these tests never write to a connected calculator.

For visual review, use `DeployApp.run_test(size=(120, 44))` and
`app.export_screenshot()` to export SVG; also inspect 80×24 and 60×30 layouts.
Test a real build with `b`. Physical USB detection, copying, and removal still
need a connected calculator for end-to-end validation.

For a desktop smoke test, run `./install-emulator.sh` once, start `./deploy.sh`,
select Penumbra, and press `e`. Check the Paper timer in the separate window.
Press `e` again in the TUI and confirm that only one window is open. Close the
window and press `e` to check that it reopens.

## Physical calculator checks

1. Build with `(cd penumbra && fxsdk build-fx)` and install using `./deploy.sh`.
2. Set all four baths to a few seconds. Confirm the bath order, held-EXE behavior,
   persistent completion banner, full duration after each manual transfer, and
   repeat-print action. Test EXE advancement, pause/resume, and EXIT while running
   and paused; EXE in the last bath should finish without starting another print.
3. Compare a longer countdown (for example, ten minutes) with a reference clock.
   Record observed offset; automated tests establish no physical accuracy claim.
4. Check the large digits and completion banner under the actual darkroom light,
   at the intended viewing distance. Confirm small labels and hints do not overlap.
5. Exit and reopen the timer repeatedly, then use chemistry dilution to check
   that timer resources and navigation remain usable.
