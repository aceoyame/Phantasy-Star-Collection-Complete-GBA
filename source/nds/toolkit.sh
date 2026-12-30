#!/bin/bash
# toolkit.sh WORK - puts together what the build expects of devkitPro: rules, start code, libnds and a few tools, for the compiler of
# the system.  Whoever has devkitPro sets DEVKITPRO and DEVKITARM before; then nothing is made here (not tried yet).
set -e
here=$(cd "$(dirname "$0")" && pwd)
work=$1
. "$here/versions"
. "$here/fetch.sh"

if [ -n "$DEVKITARM" ]; then
    printf 'export DEVKITPRO=%q DEVKITARM=%q\n' "$DEVKITPRO" "$DEVKITARM" > "$work/environment"
    exit
fi
kit="$work/devkitPro"
arm="$kit/devkitARM"
cat > "$work/environment" <<X
export DEVKITPRO="$kit" DEVKITARM="$arm"
export PATH="$arm/bin:$kit/tools/bin:\$PATH"
X
[ -f "$kit/ready" ] && exit

for tool in arm-none-eabi-gcc autoreconf pkg-config make git; do
    command -v $tool > /dev/null || { echo "$tool is missing, see build.sh"; exit 1; }
done
P=https://github.com/devkitPro
fetch "$work/get/rules" $P/devkitarm-rules "$DEVKITARM_RULES"
fetch "$work/get/crtls" $P/devkitarm-crtls "$DEVKITARM_CRTLS"
fetch "$work/get/general-tools" $P/general-tools "$GENERAL_TOOLS"
fetch "$work/get/grit" $P/grit "$GRIT"
fetch "$work/get/ndstool" $P/ndstool "$NDSTOOL"
fetch "$kit/libnds" $P/libnds "$LIBNDS"

echo "tools"
mkdir -p "$arm/bin" "$arm/arm-none-eabi/lib" "$kit/tools/bin"
for tool in general-tools grit ndstool; do
    (cd "$work/get/$tool" && ./autogen.sh && ./configure --prefix="$kit/tools" && make && make install) > "$work/$tool.log" 2>&1 ||
        { tail -5 "$work/$tool.log"; exit 1; }
done
cp "$work"/get/rules/{base_rules,base_tools,ds_rules} "$arm/"

lib="$arm/arm-none-eabi/lib"
cp "$work"/get/crtls/{ds_*,dldi.ld} "$lib/"
: > "$lib/sync-none.specs"
cat > "$lib/plain.specs" <<'X'
*startfile:
crti%O%s crtbegin%O%s

*lib:
%{!nostdlib:--start-group -lgcc -lc --end-group}
X
for tool in "$(dirname "$(command -v arm-none-eabi-gcc)")"/arm-none-eabi-*; do
    ln -sf "$tool" "$arm/bin/"
done
for tool in gcc g++; do
    system=$(readlink "$arm/bin/arm-none-eabi-$tool")
    rm "$arm/bin/arm-none-eabi-$tool"
    printf '#!/bin/sh\nexec "%s" "-B%s/" "-L%s" "-specs=%s/plain.specs" "$@"\n' "$system" "$lib" "$lib" "$lib" > "$arm/bin/arm-none-eabi-$tool"
    chmod +x "$arm/bin/arm-none-eabi-$tool"
done
PATH="$arm/bin:$kit/tools/bin:$PATH"
arm-none-eabi-gcc -x assembler-with-cpp -marm -mthumb-interwork -mcpu=arm7tdmi -c "$lib/ds_arm7_crt0.s" -o "$lib/ds_arm7_crt0.o"
arm-none-eabi-gcc -x assembler-with-cpp -marm -mthumb-interwork -mcpu=arm946e-s -c "$lib/ds_arm9_crt0.s" -o "$lib/ds_arm9_crt0.o"

# libnds without its console and its files: they need parts of devkitPro's C library, and nothing here uses them.
echo "libnds"
nds="$kit/libnds"
mkdir -p "$nds/lib"
DEVKITPRO="$kit" DEVKITARM="$arm" make -s -C "$nds" include/nds/libversion.h
# library 7 or 9, its processor, more options
make_library()
{
    local objects="$work/libnds$1" flags="-mthumb -mthumb-interwork -mcpu=$2 -mtune=$2 -DARM$1 -Os -fomit-frame-pointer -ffast-math"
    flags="$flags -ffunction-sections -fdata-sections -fcommon -w -I$nds/include -I$nds/source/common -I$work/libnds$1"
    mkdir -p "$objects"
    if [ "$1" = 9 ]; then                       # the picture of its keyboard and letters are not used either
        cp "$here/toolkit_startup.c" "$objects/startup.c"
    fi
    for source in "$nds/source/arm$1"/{,system/,dldi/}*.{c,s} "$nds/source/common"/*.{c,s} "$objects"/*.c; do
        [ -f "$source" ] || continue
        local more="" name
        name=$(basename "$source")
        case $name in *.arm.c) more="-marm" ;; esac
        case $name in *.s) more="-x assembler-with-cpp" ;; esac
        arm-none-eabi-gcc $flags $more -c "$source" -o "$objects/$name.o" 2>> "$work/libnds$1.log" || echo "$name left out" >> "$work/libnds$1.log"
    done
    rm -f "$nds/lib/libnds$1.a"
    arm-none-eabi-ar rcs "$nds/lib/libnds$1.a" "$objects"/*.o
}
make_library 7 arm7tdmi
make_library 9 arm946e-s
touch "$kit/ready"
