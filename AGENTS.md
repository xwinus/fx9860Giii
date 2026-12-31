# Repository Guidelines

## Project Structure & Module Organization

Keep each Casio fx-9860GIII add-in in a separate top-level directory. The deployment tool discovers `generate_g1a()` in each project's `CMakeLists.txt`.

Penumbra is a darkroom companion written in C with gint. In `penumbra/src/`, `main.c` dispatches screens, `ui.c` provides shared helpers, and `dilution.c` handles chemistry dilution. The four-bath timer separates logic (`paper_timer.c`), input and timing (`paper_timer_screen.c`), and drawing (`paper_timer_view.c`). Register sources in `penumbra/CMakeLists.txt`, which packages `assets-fx/icon.png`.

`deploy_tui.py` launches the Textual app in `deploy_tool/`. Keep UI changes in `app.py`, `widgets.py`, and `deploy.tcss`. Put build and USB operations in `service.py`.

## Build & Deployment

Run commands from the repository root.

- `./install-toolchain.sh` installs fxSDK, the SH cross-compiler, and gint on macOS. Add `~/.local/bin` to `PATH`. Use `--help` for options.
- `(cd penumbra && fxsdk build-fx)` builds `penumbra/Penumbra.g1a`.
- `./deploy.sh` prepares `.venv` and launches Textual. Press `b` to build offline or `q` to quit. Select the calculator's USB volume before pressing `i` to build, install, and verify.

## Coding Style & Naming Conventions

Use English for code, comments, and documentation. C uses tabs, snake_case identifiers, uppercase macros, and function opening braces on separate lines. Python uses four spaces, snake_case functions, and PascalCase classes. C builds enable `-Wall -Wextra`. No formatter or linter is configured.

Keep files focused and under 500 lines. Declare `screen_<feature>()` in `screens.h` and handle `KEY_EXIT`. Conserve RAM, prefer integer arithmetic, and reserve footer space on the 128×64 display. Limit internal names to eight characters. Check dependency versions and APIs in Context7.

## Testing Guidelines

- `./tests/run.sh` runs C11 timer and UI tests with assertions, AddressSanitizer, UndefinedBehaviorSanitizer, and gint stubs in `tests/stubs/gint/`. Set `CC` to override the host compiler.
- After running `./deploy.sh`, use `.venv/bin/python -m unittest discover -s tests -p 'test_deploy_*.py'` for deployment service and headless Textual Pilot tests.

Add at least three unit tests per feature covering expected behavior, a boundary, and an error. Use `tests/test_<module>.c` or `tests/test_deploy_<module>.py`. Update tests alongside logic. No coverage threshold is configured.

Build changed add-ins and follow [the hardware checklist](tests/README.md) on a physical calculator. Report device checks separately from automated results.

## Commit & Pull Request Guidelines

Use concise imperative subjects such as `Penumbra: add four-bath paper processing timer`. PRs should explain changes, link relevant issues, report build and test results, and include UI photos when available. Exclude binaries, build directories, and virtual environments. Commit and push only when explicitly requested.
