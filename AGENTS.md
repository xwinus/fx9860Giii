# Repository Guidelines

## Project Structure & Module Organization

This repository contains Casio fx-9860GIII add-ins written in C using gint and fxSDK. `penumbra/` is a darkroom companion:

- `penumbra/src/main.c`: menu and screen dispatch.
- `penumbra/src/ui.c` and `ui.h`: shared drawing and input helpers.
- `penumbra/src/<feature>.c`: feature screens, declared in `screens.h`.
- `penumbra/assets-fx/icon.png`: calculator menu icon.
- `penumbra/CMakeLists.txt`: source registration, compiler options, and `.g1a` packaging.

Root scripts provide toolchain installation (`install-toolchain.sh`) and deployment (`deploy.sh`, `deploy_tui.py`). Keep future add-ins in separate top-level directories. No dedicated tests directory currently exists.

## Build, Test, and Development Commands

Run these from the repository root:

- `./install-toolchain.sh --help`: inspect macOS toolchain setup options.
- `./install-toolchain.sh`: install fxSDK, the SH cross-compiler, and gint into `~/.local`.
- `fxsdk --version` and `sh-elf-gcc --version`: verify tool availability; include `~/.local/bin` on `PATH`.
- `(cd penumbra && fxsdk build-fx)`: build `penumbra/Penumbra.g1a`.
- `./deploy.sh`: launch the Textual TUI; `b` builds and `i` installs onto the USB-mounted calculator. The launcher provisions `.venv` automatically.

## Coding Style & Naming Conventions

Use English for code, comments, and documentation. Match existing C style: tab indentation, snake_case identifiers, uppercase macros, and function opening braces on separate lines. Python uses four spaces, snake_case functions, and PascalCase classes. No formatter or linter is configured; C builds enable `-Wall -Wextra`.

Keep files focused and below 500 lines. Implement screens as `screen_<feature>()`, returning on `KEY_EXIT`, and register sources in CMake. Prefer integer arithmetic; respect the 128×64 display, footer space, limited RAM, and eight-character internal add-in name. Consult Context7 for dependency versions and API documentation when changing integrations.

## Testing Guidelines

No automated framework, test command, or coverage threshold is configured. For new functionality, add at least three unit tests under `tests/`: expected behavior, a boundary case, and error handling. Update affected tests after logic changes and document their runner.

Build changed add-ins and verify navigation, input limits, calculations, and layout on a physical calculator. Report checks requiring hardware separately from completed validation.

## Commit & Pull Request Guidelines

History uses concise imperative subjects, optionally scoped, such as `Penumbra: add main menu and chemistry dilution screen`. Follow that pattern. PRs should explain behavior changes, link relevant issues, and record build/test results; include device photos for UI changes when available. Exclude generated binaries, build directories, and virtual environments. Commit and push only when explicitly requested.
