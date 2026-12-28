#!/usr/bin/env bash
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
python3 audit/input_selection_fixture.py
W=$(mktemp -d);trap 'rm -rf "$W"' EXIT
flags=(-DPORTABLE -O2 -g -ffunction-sections -fdata-sections -Wl,--gc-sections -fsanitize=undefined -fno-sanitize-recover=all -Isource/ingame -Isource/portable/collection -Isource/portable/m68000 -Isource/adventures -Iaudit/stubs)
for mask in 0 0x84 0xff; do
    crc=$(python3 - "$mask" <<'PY'
import sys,struct,zlib
rom=bytearray(0x2000000);mask=int(sys.argv[1],0)
for i in range(8):
 if mask & (1<<i):
    tab=0x10000+256*i
    struct.pack_into("<I",rom,0x5414+16*i+4,0x8000000+tab)
    struct.pack_into("<64I",rom,tab,*([0x8020000]*64))
print(hex(zlib.crc32(rom)))
PY
)
    "${CC:-gcc}" "${flags[@]}" -DPSC_TA_MASK="$mask" -DPSC_COLLECTION_CRC32="$crc" audit/partial_registry_fixture.c -o "$W/registry"
    "$W/registry"
    # Compile the actual adventure translation unit and inspect its references.
    "${CC:-gcc}" "${flags[@]}" -DPSC_TA_MASK="$mask" -c source/portable/collection/adventures.c -o "$W/adventures.o"
    python3 - "$mask" "$W/adventures.o" <<'PY'
import subprocess,sys
mask=int(sys.argv[1],0)
symbols=set(subprocess.check_output(["nm","-u",sys.argv[2]],text=True).split())
for i,n in enumerate(["anne","rudger","kinds","shilka","amia","huey","eusis","nei"]):
 assert (n+"_program" in symbols)==bool(mask & (1<<i)),n
assert ("adventure_driver_program" in symbols)==bool(mask)
print("PASS exact selected program references",hex(mask))
PY
done
