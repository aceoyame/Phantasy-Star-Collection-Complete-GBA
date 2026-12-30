#!/bin/bash
# Run after installing the Debian development packages in README.md.
set -euo pipefail
cd "$(dirname "$0")"
export PSC_JOBS=${PSC_JOBS:-1} PYTHONDONTWRITEBYTECODE=1
if [ -d "$PWD/dependencies/nds" ]; then export PSC_NDS_ARCHIVES="$PWD/dependencies/nds"; fi
export PSC_VBAM_CORE="$PWD/tests/emulator/vbam_libretro.so"
export PSC_3DS_TOOLKIT="$PWD/work/toolkit"
rom=out/PSC_R26-merged-experiment-verbatim-5ae4fbbac78a-production.gba
mkdir -p out work
case "${1:-gba}" in
  gba)
    python3 source/build.py BASE out --production --preset merged-experiment
    echo "f5cb0beed8f42c0f43a93e7bf9ed971d01d90e539d9e94bf72d7232ab0e7b877  $rom" | sha256sum -c -
    ;;
  gba-all)
    bash rebuild.sh gba
    python3 source/build.py BASE out --production --preset proportional
    python3 source/build.py BASE out --production --require-all-lanes
    ;;
  superfw)
    bash rebuild.sh gba
    PYTHONPATH=tools/gba-patch-gen/tools python3 tools/superfw.py "$rom"
    python3 tools/gba-patch-gen/tools/dump_patch.py "${rom%.gba}.patch"
    ;;
  ds) bash source/nds/build.sh work/ds ;;
  windows|linux|3ds)
    bash rebuild.sh gba
    [ -f "$PSC_VBAM_CORE" ] || bash tests/build_vbam.sh
    args=(program libretro)
    if [ "$1" = windows ]; then args+=(--windows); fi
    if [ "$1" = 3ds ]; then
      args=(--3ds)
      for part in newlib libctru crtls tools; do
        dst="$PSC_3DS_TOOLKIT/source/$part"
        if [ ! -d "$dst" ] && [ -f "dependencies/3ds/$part.tgz" ]; then
          mkdir -p "$dst"
          tar -xzf "dependencies/3ds/$part.tgz" -C "$dst" --strip-components=1
        fi
      done
      if [ ! -x "$PSC_3DS_TOOLKIT/bin/3dsxtool" ]; then bash tools/make_3ds_toolkit.sh "$PSC_3DS_TOOLKIT"; fi
    fi
    python3 source/portable/build_portable.py "$rom" "out/$1" "${args[@]}" --originals donors --require-all-games
    cp "$rom" "out/$1/collection.gba"
    ;;
  *) echo "Use gba, gba-all, superfw, ds, linux, windows or 3ds"; exit 2 ;;
esac
