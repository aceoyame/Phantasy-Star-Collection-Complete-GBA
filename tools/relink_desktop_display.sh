#!/usr/bin/env bash
# Rebuild ONLY the original standalone window frontend with the already
# compiled engines from the December 30 R26 desktop package. No ROM input,
# conversion or game asset generation is done here.
set -euo pipefail
if [[ $# != 2 ]]; then
    echo "Usage: $0 /path/to/extracted-desktop/Ready /path/to/output" >&2
    exit 2
fi
source_root="$(cd "$(dirname "$0")/.." && pwd)"
ready="$(cd "$1" && pwd)"
mkdir -p "$2"
out="$(cd "$2" && pwd)"
mkdir -p "$out/Linux" "$out/Windows"
f="$source_root/source/portable/front"
inc=(-I"$source_root/source/portable/collection" -I"$source_root/source/ingame")
(
    cd "$ready"
    echo "27833480c806a836d901520919a5897d64dae6bf6147b86e989ba4b5722a048a  Linux/phantasy_star_libretro.so" | sha256sum -c -
    echo "6bead191e675c1e17e69571100eb5c23994dd60b7e40e9e48a87db2d7c0176ee  Windows/phantasy_star_libretro.dll" | sha256sum -c -
)
if [[ -n "${SDL_CFLAGS:-}" ]]; then
    read -r -a sdl_flags <<< "$SDL_CFLAGS"
else
    read -r -a sdl_flags <<< "$(sdl2-config --cflags)"
fi
"${CC:-gcc}" -O2 -Wall -Wextra -Wno-missing-field-initializers -fPIC -pie "${inc[@]}" "${sdl_flags[@]}" \
    "$f"/{main,window_sdl,scale,save_atomic}.c -L"$ready/Linux" -l:phantasy_star_libretro.so \
    -L"$ready/Linux/lib" -l:libSDL2-2.0.so.0 -Wl,-rpath,'$ORIGIN:$ORIGIN/lib' \
    -Wl,--enable-new-dtags -lm -lpthread -o "$out/Linux/phantasy_star"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 "$source_root/tools/relink_display_windows.py" "$ready/Windows/phantasy_star_libretro.dll" \
    "$out/Windows/phantasy_star_engine.dll" "$tmp/psc.def"
"${DLLTOOL:-x86_64-w64-mingw32-dlltool}" -d "$tmp/psc.def" -l "$tmp/libpsc.dll.a"
"${CC_WINDOWS:-x86_64-w64-mingw32-gcc}" -O2 -Wall -Wextra -Wno-missing-field-initializers "${inc[@]}" \
    "$f"/{main,window_windows,scale,save_atomic}.c "$tmp/libpsc.dll.a" -static -mwindows -Wl,--no-insert-timestamp \
    -lgdi32 -lmsimg32 -lwinmm -lcomdlg32 -o "$out/Windows/phantasy_star.exe"
echo "Updated window frontends are in $out"
echo "Copy to the corresponding Ready/Linux and Ready/Windows directories. Keep the original libretro files."
