#!/bin/bash
# make_3ds_toolkit.sh FOLDER - makes what "build_portable.py --3ds" needs from the sources of devkitPro on GitHub, for a computer where
# their installer cannot be used.  Whoever has devkitARM and libctru does not need this.
#
# Needs: arm-none-eabi-gcc 13 or newer, g++, make, git.  About ten minutes.  Afterwards:
#     export PSC_3DS_TOOLKIT=FOLDER
# Nothing of this belongs into the repository.
set -eu
[ $# = 1 ] || { sed -n 2,8p "$0"; exit 2; }
mkdir -p "$1"; TO=$(cd "$1" && pwd); W=$TO/source; mkdir -p "$W" "$TO/lib" "$TO/bin" "$TO/include"; cd "$W"
get() { [ -d "$1" ] || git clone -q --depth 1 ${3:+-b "$3"} "https://github.com/devkitPro/$2" "$1"; }
get newlib newlib devkitPro; get libctru libctru; get crtls devkitarm-crtls; get tools 3dstools
PROCESSOR="-march=armv6k -mtune=mpcore -mfpu=vfpv2 -mfloat-abi=hard -mtp=soft"

# the C library, without its manuals
mkdir -p fake build_newlib
printf '#!/bin/sh\nfor a in "$@"; do case $p in -o) : > "$a";; esac; p=$a; done\n' > fake/makeinfo; chmod +x fake/makeinfo
if [ ! -f "$TO/arm-none-eabi/lib/libsysbase.a" ]; then
    (cd build_newlib; export PATH="$W/fake:$PATH"
     CFLAGS_FOR_TARGET="$PROCESSOR -O2 -ffunction-sections -fdata-sections" ../newlib/configure --disable-newlib-supplied-syscalls \
        --enable-newlib-mb --disable-newlib-wide-orient --enable-newlib-register-fini --disable-multilib --target=arm-none-eabi --prefix="$TO"
     make -j"$(nproc)" all MAKEINFO=makeinfo; make install MAKEINFO=makeinfo) > newlib.log 2>&1 || { tail -5 newlib.log; exit 1; }
fi

# the system library
CC="arm-none-eabi-gcc $PROCESSOR -isystem $TO/arm-none-eabi/include -Ilibctru/libctru/include -Ibuild_ctru -D__3DS__ -DNDEBUG=1 -O2 -fomit-frame-pointer -mword-relocations -ffunction-sections -fno-math-errno"
export CC; mkdir -p build_ctru; rm -f build_ctru/*.o "$TO/lib/libctru.a"
printf '.section .rodata\n.balign 4\n.global default_font_bin, default_font_bin_end, default_font_bin_size\ndefault_font_bin:\n.incbin "libctru/libctru/data/default_font.bin"\ndefault_font_bin_end:\n.balign 4\ndefault_font_bin_size: .int default_font_bin_end-default_font_bin\n' > build_ctru/font_data.s
printf 'extern const unsigned char default_font_bin[], default_font_bin_end[];\nextern const unsigned int default_font_bin_size;\n' > build_ctru/default_font_bin.h
find libctru/libctru/source build_ctru/font_data.s -name '*.c' -o -name '*.s' | xargs -P "$(nproc)" -I{} sh -c \
    'x=; case {} in *.s) x="-x assembler-with-cpp";; esac; $CC $x -c {} -o build_ctru/$(echo {} | tr / _).o' 2> ctru.log || { tail -5 ctru.log; exit 1; }
for f in $(find libctru/libctru/source -name '*.cpp'); do
    ${CC/gcc/g++} -fno-rtti -fno-exceptions -std=gnu++11 -c "$f" -o "build_ctru/$(echo "$f" | tr / _).o" 2>> ctru.log
done
arm-none-eabi-ar rcs "$TO/lib/libctru.a" build_ctru/*.o
cp -r libctru/libctru/include/. "$TO/include/"

# the first instructions of a program, and the tools that pack it
arm-none-eabi-gcc $PROCESSOR -x assembler-with-cpp -c crtls/3dsx_crt0.s -o "$TO/lib/3dsx_crt0.o"
cp crtls/3dsx.ld "$TO/lib/"
g++ -O2 -w -DPACKAGE_STRING='"3dstools"' -o "$TO/bin/3dsxtool" tools/src/3dsxtool.cpp tools/src/romfs.cpp
g++ -O2 -w -DPACKAGE_STRING='"3dstools"' -Itools/src -o "$TO/bin/smdhtool" tools/src/smdhtool.cpp tools/src/lodepng/*.cpp
echo "ready: export PSC_3DS_TOOLKIT=$TO"
