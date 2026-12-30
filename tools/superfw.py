"""Generate a SuperFW sidecar using davidgfnet/gba-patch-gen's local Python package.
Run with PYTHONPATH pointing at that project's tools folder. No ROM is uploaded.
Leave the optional in-game menu and RTC rewrites off for PSC.
"""
import hashlib
import json
from pathlib import Path
import struct
import sys

from patchtool import generator, layout, save, swi1, waitcnt


def make(path):
    rom = path.read_bytes()
    if len(rom) != 32 * 1024 * 1024 or rom[0xb47500:0xb47508] != b'PSCGEN1\0':
        raise ValueError("expected a 32 MiB R26 Script build")
    info = waitcnt.process_rom(rom)
    targets = info["targets"]
    other = swi1.process_rom(rom)
    if other:
        targets["waitcnt"]["patch-sites"].extend(other["targets"]["waitcnt"]["patch-sites"])
    for tool in (layout, save):
        extra = tool.process_rom(rom)
        if extra:
            targets.update(extra["targets"])
    print(path, json.dumps(targets), flush=True)
    if "sram" not in targets or {"flash", "eeprom"} & targets.keys():
        raise ValueError("Unexpected save detection. Inspect this ROM before patching.")
    gp = generator.GamePatch(info["game-code"], info["game-version"], targets, len(rom))
    words = gp.waitcnt_patches()
    if not 0 < len(words) <= 128 or gp.save_type != 1 or gp.save_patches():
        raise ValueError("Unexpected SuperFW patch layout")
    raw = b'SUPERFWPATCHV01\0' + struct.pack('<BBBBBxIxxxxxx', len(words), 0, 1, 0, 0, (gp.layout_patches() or [0])[0])
    for index in range(4):
        program = generator.PROGRAMS[index]
        if len(program) > 60:
            raise ValueError("SuperFW program size changed")
        raw += struct.pack('<I60s', len(program), program)
    raw += struct.pack(f'<{len(words)}I', *words).ljust(512, b'\0')
    out = path.with_suffix('.patch')
    out.write_bytes(raw)
    print(hashlib.sha256(rom).hexdigest(), hashlib.sha256(raw).hexdigest(), out, len(words), flush=True)


if __name__ == "__main__":
    for arg in sys.argv[1:]:
        make(Path(arg))
