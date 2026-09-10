#!/usr/bin/env bash
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
TEST_BUILD="$(mktemp -d "${TMPDIR:-/tmp}/penumbra-tests.XXXXXX")"
trap 'rm -rf "$TEST_BUILD"' EXIT

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I"$REPO/penumbra/src" \
    "$REPO/penumbra/src/paper_timer.c" "$REPO/tests/test_paper_timer.c" \
    -o "$TEST_BUILD/test_paper_timer"
"$TEST_BUILD/test_paper_timer"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I"$REPO/tests/stubs" -I"$REPO/penumbra/src" \
    "$REPO/penumbra/src/paper_timer.c" \
    "$REPO/penumbra/src/paper_timer_view.c" \
    "$REPO/penumbra/src/paper_timer_screen.c" "$REPO/penumbra/src/ui.c" \
    "$REPO/tests/test_paper_timer_ui.c" -o "$TEST_BUILD/test_paper_timer_ui"
"$TEST_BUILD/test_paper_timer_ui"
