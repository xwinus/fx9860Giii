#!/usr/bin/env bash
# Build the optional desktop emulator without changing the system PATH.
set -euo pipefail

repo="$(cd "$(dirname "$0")" && pwd)"
revision=3790b4a0c64614d1d35ffea8b7d85de505b4babf
checksum=c6acc0040e91315d0fa4bee99239d20b529ef3bd9949689937d5835d22d710c4
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

cd "$work"
echo "Downloading emuCasioCalc ($revision)…"
curl -fsSL --retry 2 "https://codeload.github.com/joserodpt/emuCasioCalc/tar.gz/$revision" -o emulator.tar.gz
echo "$checksum  emulator.tar.gz" | shasum -a 256 -c -
tar -xzf emulator.tar.gz
cmake -S "emuCasioCalc-$revision" -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4 --target emucasiocalc
mkdir -p "$repo/.tools"
install -m 755 build/emucasiocalc "$repo/.tools/emucasiocalc"
echo "Emulator ready. Press e in ./deploy.sh to build and run an add-in."
