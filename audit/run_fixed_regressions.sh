#!/usr/bin/env bash
set -euo pipefail
ROOT=$(pwd)
[[ -d "$ROOT/source" && -d "$ROOT/audit" ]] || { echo 'Run from the extracted ASTRA2 root.'; exit 2; }
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
CC=${CC:-gcc}
flags=(-O2 -g -ffunction-sections -fdata-sections -Wl,--gc-sections -fsanitize=undefined -fno-sanitize-recover=all -Isource/ingame -Isource/portable/collection -Isource/portable/m68000 -Isource/portable/front -Iaudit/stubs)
for tree in source desktop_overlay; do
    echo "=== $tree ==="
    "$CC" "${flags[@]}" -DSOURCE_MAIN="\"$ROOT/$tree/portable/front/main.c\"" audit/save_fixture.c source/portable/front/save_atomic.c -o "$WORK/save"
    "$WORK/save" "$WORK/${tree}.sav" "$WORK/${tree}_more.sav"
    "$CC" "${flags[@]}" -DPORTABLE -DSOURCE_MAIN="\"$ROOT/$tree/portable/collection/collection.c\"" audit/state_fixture.c -o "$WORK/state"
    "$WORK/state"
done
for fixture in ta_commit_fixture ta_decode_fixture cartridge_fixture gaiden_checksum_fixture options_fixture debug_points_fixture; do
    "$CC" "${flags[@]}" "audit/$fixture.c" -o "$WORK/$fixture"
    echo "=== $fixture ==="
    "$WORK/$fixture"
done
for game in PS2 PS3; do
    "$CC" "${flags[@]}" -D"$game" audit/plus_checksum_fixture.c -o "$WORK/plus"
    echo "=== $game NG+ ==="
    "$WORK/plus"
done
"$CC" "${flags[@]}" -DPORTABLE audit/nei_gear_fixture.c source/ingame/ps2_nei.c source/ingame/ps2_things.c -o "$WORK/nei_gear_fixture"
"$WORK/nei_gear_fixture"
echo 'All 13 fixture executions passed with UBSan enabled.'
