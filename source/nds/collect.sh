#!/bin/bash
# collect.sh WORK - for whoever changes the DS program: takes the files in WORK/GBARunner3 (made by build.sh) back into this folder.
set -e
cd "$(dirname "$0")"
code=$(cd "$1" && pwd)/GBARunner3/code
base=$(sed -n 's/^GBARUNNER3=//p' versions)
rm -rf collection/arm9 collection/arm7; mkdir -p collection/arm9 collection/arm7 collection/common
cp "$code"/core/arm9/source/Collection/* collection/arm9/
cp "$code"/core/arm7/source/Collection/* collection/arm7/
cp "$code"/core/common/LowerScreenShared.h collection/common/
cp "$code"/bootstrap/icon.bmp collection/
git -C "$code/.." add -A
git -C "$code/.." diff --cached --diff-filter=D --name-only "$base" -- code > removed
git -C "$code/.." diff --cached --diff-filter=d --name-only "$base" -- code ':(glob,exclude)code/core/*/source/Collection/**' \
    ':!code/core/common/LowerScreenShared.h' ':!code/bootstrap/icon.bmp' > list.tmp
old=$(mktemp -d)
git -C "$code/.." archive "$base" code | tar x -C "$old"
python3 changes.py make "$old" "$code/.." list.tmp > changes.txt
rm -r list.tmp "$old"
