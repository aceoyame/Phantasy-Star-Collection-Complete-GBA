#!/bin/sh
# Gets the VBA-M core (the family of emulator that Delta uses) and builds it as tests/emulator/vbam_libretro.so.
# Needs git, make and g++.  Tested with exactly this version of its source.
set -e
cd "$(dirname "$0")"
mkdir -p emulator
cd emulator
version=115defb3a318258ab84746d45258a1aec19d0b4b
if [ ! -d vbam-libretro ]; then
    if [ -f vbam-libretro-115defb3.bundle ]; then
        git clone -q vbam-libretro-115defb3.bundle vbam-libretro
    else
        git clone https://github.com/libretro/vbam-libretro
    fi
fi
cd vbam-libretro
git checkout -q $version
make -C src/libretro -j2
cp src/libretro/vbam_libretro.so ..
echo "tests/emulator/vbam_libretro.so is ready"
