#!/usr/bin/env bash
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
TEST_BUILD="$(mktemp -d "${TMPDIR:-/tmp}/penumbra-tests.XXXXXX")"
trap 'rm -rf "$TEST_BUILD"' EXIT

compile_test() {
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic \
        -fsanitize=address,undefined -fno-omit-frame-pointer \
        -Itests/stubs -Ipenumbra/src "$@"
}

run_test() {
    local name="$1"
    shift
    compile_test "tests/$name.c" "$@" -o "$TEST_BUILD/$name"
    "$TEST_BUILD/$name"
}

cd "$REPO"
run_test test_paper_timer penumbra/src/paper_timer.c
run_test test_dilution penumbra/src/dilution.c

compile_test -Dmain=penumbra_main -c penumbra/src/main.c -o "$TEST_BUILD/menu.o"
run_test test_ui "$TEST_BUILD/menu.o" tests/stubs/display.c penumbra/src/ui.c \
    penumbra/src/dilution.c penumbra/src/dilution_screen.c
run_test test_paper_timer_ui tests/stubs/display.c penumbra/src/ui.c \
    penumbra/src/paper_timer.c penumbra/src/paper_timer_view.c penumbra/src/paper_timer_screen.c
