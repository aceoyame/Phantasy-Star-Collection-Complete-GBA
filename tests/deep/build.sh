#!/bin/sh
# Builds the emulator that looks over the program's shoulder: tests/emulator/vbam_deep.so.  First run tests/emulator/build.sh.
set -e
cd "$(dirname "$0")/../emulator"
if [ ! -d vbam-deep ]; then
    cp -RL vbam-libretro vbam-deep
    make -C vbam-deep/src/libretro clean > /dev/null
    patch -d vbam-deep/src -p1 < ../deep/vbam_deep.patch
fi
make -C vbam-deep/src/libretro -j2
cp vbam-deep/src/libretro/vbam_libretro.so vbam_deep.so
echo "tests/emulator/vbam_deep.so is ready"
