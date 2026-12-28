#!/usr/bin/env bash
set -euo pipefail
# Run from the patched R26 source tree with this fixture in audit/.
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for game in PS1 PS2; do
  "${CC:-gcc}" -DTEST_$game -DPORTABLE -O2 -g -fsanitize=undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Isource/ingame -Isource/portable/collection -Isource/portable/m68000 -I"$(dirname "$0")/stubs" audit/generations_fixture.c source/ingame/ui.c -o "$work/test"
  "$work/test"
done
