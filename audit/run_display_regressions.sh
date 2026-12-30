#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
inc=(-Isource/portable/front -Isource/portable/collection -Isource/ingame)
"${CC:-gcc}" -std=c11 -Wall -Wextra -g -fsanitize=undefined -fno-sanitize-recover=all "${inc[@]}" audit/display_fixture.c source/portable/front/{scale,second_screen}.c -o "$work/display"
"$work/display"
PYTHONPATH=source python3 - <<'PY'
import tempfile
from pathlib import Path
from types import SimpleNamespace
from build import base_path, file_name, LANES
from battle_choice import PRESETS, every_combination
assert LANES == ("RESIZED", "SCALED")
assert PRESETS["resized"].lane() == "RESIZED"
assert PRESETS["scaled"].lane() == "SCALED"
assert PRESETS["merged-experiment"].lane() == "SCALED"
assert PRESETS["proportional"].lane() == "RESIZED"
assert len({choice.name() for choice in every_combination()}) == len(every_combination())
args=SimpleNamespace(generations=True, script_key="5ae4fbbac78a", production=True)
for lane in LANES:
    assert file_name(lane,None,args,0xff) == f"PSC_R26-{lane.lower()}-verbatim-5ae4fbbac78a-production.gba"
with tempfile.TemporaryDirectory() as folder:
    for lane, old in zip(LANES, ("MAINLINE", "STAGE26")):
        oldfile=Path(folder, f"PSC_0608_FM_R2_{old}.gba")
        oldfile.touch()
        assert Path(base_path(folder,lane)) == oldfile
        newfile=Path(folder, f"PSC_0608_FM_R2_{lane}.gba")
        newfile.touch()
        assert Path(base_path(folder,lane)) == newfile
print("PASS: renamed preset selection, filenames and old archive aliases")
PY

if command -v sdl2-config >/dev/null; then
    "${CC:-gcc}" -std=gnu11 -Wall -Wextra "${inc[@]}" $(sdl2-config --cflags) audit/display_sdl_fixture.c source/portable/front/scale.c $(sdl2-config --libs) -o "$work/sdl"
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$work/sdl"
else
    echo "SDL2 development files not installed; skipped the SDL runtime test."
fi
