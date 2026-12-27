#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run after building the firmware. Refresh the header with the generator
# command below if the bank changes, then rerun to check the new trims.
set -eu
cd "$(dirname "$0")/.."
out=build/host/levels
mkdir -p "$out"
probe() {
    "${CC:-cc}" -O1 -w -Ibuild/gen -Ifirmware/src -DGROOVE_TWO_CORE=1 \
        "$@" tests/preset_levels.c -lm -o "$out/probe"
}
probe -DUNDERTOW_UNTRIMMED_PROBE
"$out/probe" > "$out/raw"
python3 tools/preset_levels.py < "$out/raw" > "$out/preset_levels.h"
cmp "$out/preset_levels.h" firmware/src/preset_levels.h
"$out/probe" 104 > "$out/before"
probe
"$out/probe" 104 > "$out/after"
python3 tests/preset_levels_test.py "$out/before" "$out/after"
