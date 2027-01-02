#!/bin/bash
# build.sh - builds the DS program phantasy_star.nds.  See docs/NINTENDO_DS.md.
#
#     ./build.sh [WORK]        WORK: a folder for everything that is fetched and built, "work" if left out
#
# It fetches GBARunner3 (https://github.com/Gericom/GBARunner3), puts the files of this folder into it and builds it.  The compiler is
# that of the system: on Ubuntu or Debian (also in WSL)
#
#     sudo apt install git make g++ automake autoconf pkg-config gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
#                      libfreeimage-dev
#
# toolkit.sh makes a small copy of devkitPro's tools for it.
# PSC_NDS_STANDALONE=1 builds the experimental cartridge reader/EEPROM runner.
# It requires the patch utility and a separate work folder (see docs/NINTENDO_DS.md).
set -e
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "${1:-$here/work}"
work=$(cd "${1:-$here/work}" && pwd)
. "$here/versions"
. "$here/fetch.sh"

"$here/toolkit.sh" "$work"
. "$work/environment"

# An old runner keeps its old patched main.cpp even when the collection files change.
inputs=$(cd "$here" && sha256sum versions changes.py changes.txt removed)
standalone=${PSC_NDS_STANDALONE:-0}
case "$standalone" in
    0) ;;
    1) inputs="$inputs
$(cd "$here" && sha256sum standalone/runtime.patch standalone/mixer.patch standalone/Bios.c standalone/Translator.c)" ;;
    *) echo "PSC_NDS_STANDALONE must be 0 or 1" >&2; exit 1 ;;
esac
if [ ! -d "$work/GBARunner3" ]; then
    runner=$(mktemp -d "$work/runner.XXXXXX")
    trap 'rm -rf "$runner"' EXIT
    fetch "$runner/GBARunner3" https://github.com/Gericom/GBARunner3 "$GBARUNNER3"
    rmdir "$runner/GBARunner3/code/libs/libtwl" 2>/dev/null || true
    fetch "$runner/GBARunner3/code/libs/libtwl" https://github.com/Gericom/libtwl "$LIBTWL"
    (cd "$runner/GBARunner3" && xargs rm < "$here/removed" && find code -type d -empty -delete)
    python3 "$here/changes.py" apply "$runner/GBARunner3" < "$here/changes.txt"
    if [ "$standalone" = 1 ]; then
        (cd "$runner/GBARunner3" && patch --batch --forward --fuzz=0 -p1 < "$here/standalone/runtime.patch")
    fi
    printf '%s\n' "$inputs" > "$runner/GBARunner3/.psc-inputs"
    mv "$runner/GBARunner3" "$work/GBARunner3"
elif [ ! -f "$work/GBARunner3/.psc-inputs" ] || [ "$(cat "$work/GBARunner3/.psc-inputs")" != "$inputs" ]; then
    echo "The cached DS runner is from a different build. Use a fresh work folder, e.g. bash source/nds/build.sh work/ds-r26." >&2
    exit 1
fi
code="$work/GBARunner3/code"
mkdir -p "$code/core/arm9/source/Collection" "$code/core/arm7/source/Collection"
cp "$here"/collection/arm9/* "$code/core/arm9/source/Collection/"
if [ "$standalone" = 1 ]; then
    cp "$here"/standalone/{Bios,Translator}.c "$code/core/arm9/source/Collection/"
    patch --batch --forward --fuzz=0 "$code/core/arm9/source/Collection/TranslatorAsm.s" < "$here/standalone/mixer.patch"
fi
cp "$here"/collection/arm7/* "$code/core/arm7/source/Collection/"
cp "$here"/collection/common/* "$code/core/common/"
cp "$here"/collection/icon.bmp "$code/bootstrap/"

make -C "$code/libs/libtwl" > "$work/build.log" 2>&1 || { tail -20 "$work/build.log"; exit 1; }
COLLECTION="$here/../ingame" make -C "$code/bootstrap" >> "$work/build.log" 2>&1 || { tail -20 "$work/build.log"; exit 1; }
cp "$code/bootstrap/GBARunner3.nds" "$work/phantasy_star.nds"
cp "$code/core/arm9/arm9.elf" "$work/"                                # for tests/nds
ls -l "$work/phantasy_star.nds"
