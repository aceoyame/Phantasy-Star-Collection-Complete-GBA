#!/usr/bin/env bash
set -euo pipefail
ROOT=$(pwd)
[[ -d "$ROOT/source" && -d "$ROOT/audit" ]] || { echo 'Run from extracted ASTRA2 root.'; exit 2; }
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
CC=${CC:-gcc}
flags=(-O2 -g -DPORTABLE -ffunction-sections -fdata-sections -Wl,--gc-sections -fsanitize=undefined -fno-sanitize-recover=all -Isource/ingame -Isource/portable/collection -Isource/portable/m68000 -Isource/portable/front -Iaudit/stubs)
for test in GAIDEN PS1 PS4; do
    "$CC" "${flags[@]}" -DTEST_$test audit/party_validation_fixture.c -o "$WORK/party"
    "$WORK/party"
done
"$CC" "${flags[@]}" audit/ui_bounds_fixture.c source/ingame/{ui,plus_ui,ps4_ui}.c -o "$WORK/ui"
"$WORK/ui"
for tree in source desktop_overlay; do
    "$CC" "${flags[@]}" -DSOURCE_MAIN="\"$ROOT/$tree/portable/collection/collection.c\"" audit/state_bounds_fixture.c -o "$WORK/state"
    echo "=== $tree ==="
    "$WORK/state"
done
for test in MD SMS; do
    "$CC" "${flags[@]}" -DTEST_$test audit/audio_state_fixture.c -o "$WORK/audio"
    echo "=== $test ==="
    "$WORK/audio"
done
echo "All 8 second-pass fixture executions passed under UBSan."
