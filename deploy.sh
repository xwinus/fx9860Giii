#!/usr/bin/env bash
#
# deploy.sh — launcher for the fx-9860GIII add-in deployment TUI.
#
# Provisions a private virtualenv with Textual (one-time) and runs deploy_tui.py,
# a full-screen TUI to build / detect / install / remove this repo's add-ins on
# the calculator over USB.
#
set -euo pipefail

REPO="$(cd "$(dirname "$0")" && pwd)"
VENV="$REPO/.venv"
PY="$VENV/bin/python"
TEXTUAL_REQUIREMENT="textual==8.2.8"

if ! command -v python3 >/dev/null 2>&1; then
    echo "python3 is required (install it via Homebrew: brew install python3)." >&2
    exit 1
fi

# Create the venv and install Textual on first run (macOS python is PEP 668
# externally-managed, so an isolated venv is the clean way to add packages).
if [ ! -x "$PY" ]; then
    echo "Setting up the TUI environment (one-time)…"
    python3 -m venv "$VENV"
    "$VENV/bin/pip" install --quiet --upgrade pip
fi

# Keep existing environments on the version used for UI and Pilot validation.
if ! "$PY" -c 'import sys, textual; from importlib.metadata import version; name, expected = sys.argv[1].split("=="); sys.exit(version(name) != expected)' "$TEXTUAL_REQUIREMENT" >/dev/null 2>&1; then
    echo "Installing $TEXTUAL_REQUIREMENT…"
    "$VENV/bin/pip" install --quiet "$TEXTUAL_REQUIREMENT"
fi

exec "$PY" "$REPO/deploy_tui.py" "$@"
