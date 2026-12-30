#!/bin/bash
# build.sh - makes libds.so, a Nintendo DS without a window, from the core of melonDS (GPL 3; https://github.com/melonDS-emu/melonDS).
# melonds.patch lets it do some things as a real console does (what an aborted instruction leaves behind, the caches) and lets the tests
# see them.  Needs git, g++ and make's friends; takes some minutes.
set -e
cd "$(dirname "$0")"
here=$PWD
if [ ! -d melonDS ]; then
    git init -q melonDS
    git -C melonDS fetch -q --depth 1 https://github.com/melonDS-emu/melonDS 068ef39083b4983819ee4ee25c748ff4be59f049
    git -C melonDS -c advice.detachedHead=false checkout -q FETCH_HEAD
    git -C melonDS apply "$here/melonds.patch"
fi
mkdir -p objects
M=melonDS/src
export FLAGS="-O2 -fPIC -w -DMELONDS_VERSION_SUFFIX=\"\" -I$here -I$M -I$M/teakra/include -I$M/net"
sources="$(sed -n '/add_library(core STATIC/,/^)/p; /blip_buf.c)/p' $M/CMakeLists.txt | grep -oE '[A-Za-z0-9_/-]+\.(cpp|c)\b' | sort -u | sed "s|^|$M/|")
$(find $M/teakra/src -name '*.cpp' | grep -v 'main.cpp\|test\|makedsp\|dsp1_reader\|coff_reader\|step2\|mod_test\|verifier')"
compile()
{
    object=objects/$(echo "$1" | tr / _).o
    [ "$object" -nt "$1" ] && return
    case $1 in *.c) gcc $FLAGS -c "$1" -o "$object" ;; *) g++ -std=c++17 $FLAGS -c "$1" -o "$object" ;; esac
}
export -f compile
echo "$sources" | grep -vE "OpenGL|Compute|ARMJIT|dolphin|Arm64|Texcache.cpp.x|teakra_c|Expression" | xargs -P "$(nproc)" -I{} bash -c 'compile {} || exit 255'
g++ -std=c++20 $FLAGS -c ds_console.cpp -o objects/ds_console.o
g++ -shared -o libds.so objects/*.o -lpthread
ls -l libds.so
