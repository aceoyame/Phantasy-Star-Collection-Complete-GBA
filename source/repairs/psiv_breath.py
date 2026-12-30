"""IV-16. Restore breath sequences and remove Mainline background row stalls."""
from pathlib import Path
import hashlib
import json
import struct
from rompatch import PatchError, arm_branch, assemble, words

HERE = Path(__file__).resolve().parent
DRAW, FRAME, OBJ = 0x088A6358, 0x088A38B0, 0x088A19F0
ART = 0x09475028


def install_poses(rom):
    """Use two runs per drawing, one for the windup and one for the extended breath."""
    checks = json.loads((HERE / "psiv_input_hashes.json").read_text())

    def check(name, addr, count):
        if hashlib.sha256(rom.read(addr, count)).hexdigest() != checks[name]:
            raise PatchError(f"Unexpected {name} input at {addr:08X}")

    for key, address in (("draw", DRAW), ("frame", FRAME), ("obj", OBJ)):
        check(key, address, 12 * 260)

    def write(address, data):
        rom.replace(address, rom.read(address, len(data)), data)

    # Source art was converted from the supplied MD reference, in 32x32 and 32x64 tiles.
    fire, acid = 0x4604C, 0x4784C
    for name, offset, holds, length in (
        ("fire", fire, [5, 6, 3, 4, 5, 5], 5120),
        ("acid", acid, [4] * 7, 5632),
    ):
        check(name, ART + offset, 6144)
        pixels = (HERE / f"psiv_{name}.4bpp").read_bytes()
        if len(pixels) != length:
            raise PatchError(f"Wrong {name} pose size")
        write(ART + offset, pixels)
        write(ART + offset + 6144 - 8, bytes(holds))

    # Each variant retains its own enemy identity, colour selector, sound and skill.
    # The two plants emit acid higher than the two Piercer variants.
    for draw, frame, obj, stride, offset, y in (
        (95, 228, 242, 3, fire, -34),
        (98, 235, 249, 3, acid, -34),
        (85, 202, 203, 4, acid, -48),
    ):
        split = 2 if offset == fire else 3
        for variant in (0, 1):
            rom.replace(DRAW + (draw + variant) * 10 + 2, "03", "02")
            for j, (start, count, size, shape) in enumerate(((0, split, 512, 8), (split, 4, 1024, 14))):
                slot = obj + variant * stride + j
                timing = offset + 6144 - 8 + start
                write(FRAME + (frame + variant * 3 + j) * 12, struct.pack("<HBBI", slot, 1, count, timing))
                write(OBJ + slot * 12, struct.pack("<IHBBbb", offset + start * 512, size, shape, 0, -16, y))


def unpack_row(rom, addr):
    """The original row codec has a one-byte back-reference and overlapping matches."""
    data = rom.read(addr, 512)
    pos = 0
    output = bytearray()

    def length(n):
        nonlocal pos
        if n == 15:
            while True:
                extra = data[pos]
                pos += 1
                n += extra
                if extra != 255:
                    break
        return n

    while len(output) < 240:
        token = data[pos]
        pos += 1
        count = length(token >> 4)
        output.extend(data[pos:pos + count])
        pos += count
        if len(output) == 240:
            break
        distance = data[pos]
        pos += 1
        if not 0 < distance <= len(output):
            raise PatchError(f"Bad back-reference at {addr:08X}")
        for _ in range(4 + length(token & 15)):
            output.append(output[-distance])
    if len(output) != 240:
        raise PatchError(f"Bad row length at {addr:08X}")
    return output


def install_rows(rom):
    """Expand the three measured background slices into fixed, checked padding."""
    entry, center = 0x09F5B338, 0x09F6E700
    slots = [int(s, 16) for s in (HERE / "psiv_row_slots.txt").read_text().splitlines()]
    if len(slots) != 138:
        raise PatchError("Missing row slots")

    def place(addr, data):
        if addr % 4 or addr < 0x09F40000 or addr + len(data) > 0x0A000000:
            raise PatchError("Invalid mainline row placement")
        rom.replace(addr, b"\xff" * len(data), data)

    rows = bytearray()
    base = 0x08BA815C
    for page, x, width in ((18, 0, 240), (6, 100, 40), (16, 100, 40)):
        ptr = base + int.from_bytes(rom.read(base + page * 4, 4), "little")
        for y in range(40, 86):
            src = ptr + int.from_bytes(rom.read(ptr + 2 * y, 2), "little")
            dst = slots[len(rows) // 8]
            place(dst, unpack_row(rom, src)[x:x + width])
            rows += words(src, dst)
    flash_data = 0x09F463FC
    flash_ptr = base + int.from_bytes(rom.read(base + 10 * 4, 4), "little")
    flash_rows = bytearray()
    for y in range(40, 86):
        src = flash_ptr + int.from_bytes(rom.read(flash_ptr + 2 * y, 2), "little")
        flash_rows += unpack_row(rom, src)[100:140]
    place(flash_data, flash_rows)
    # Rajago and its related enemy request the same immutable 64-byte
    # center crop on page 4, rows 29..85. Split across checked free ranges.
    rajago_a, rajago_b = 0x09FAE454, 0x09F8436C
    rajago_ptr = base + int.from_bytes(rom.read(base + 4 * 4, 4), "little")
    rajago_rows = bytearray()
    for y in range(29, 86):
        src = rajago_ptr + int.from_bytes(rom.read(rajago_ptr + 2 * y, 2), "little")
        rajago_rows += unpack_row(rom, src)[88:152]
    place(rajago_a, rajago_rows[:32*64])
    place(rajago_b, rajago_rows[32*64:])
    code = assemble(HERE / "psiv_rows.s", {".text": entry})[".text"]
    shortcut = assemble(HERE / "psiv_center.s", {".text": center}, {"ROW_TABLE": entry + len(code), "FLASH_DATA": flash_data, "RAJAGO_A": rajago_a, "RAJAGO_B": rajago_b})[".text"]
    place(entry, code + rows)
    place(center, shortcut)
    rom.replace(0x08CB0D58, "3abcfdeb", arm_branch(0x08CB0D58, entry, link=True))
    rom.replace(0x08CAC3F8, "fa3ea0e3", arm_branch(0x08CAC3F8, center))


def apply(rom):
    install_poses(rom)
    if rom.lane == "MAINLINE":
        install_rows(rom)
