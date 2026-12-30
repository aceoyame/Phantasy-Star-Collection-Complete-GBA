"""rompatch.py - changing a finished ROM step by step.

The collection has parts without source (the original GBA collection, the port of Phantasy Star IV).  They are changed in the
finished ROM.  Two rules keep that safe:

    1. Every change names the bytes that it expects to find.  If something else is there, the build stops.
    2. New code and data only go to places that are empty (zero), and never outside the room that was named for them.

Addresses are those of the GBA (08000000 to 09FFFFFF).
"""
import os
import re
import subprocess
import tempfile
import zlib

ROM_BASE = 0x08000000


class PatchError(Exception):
    pass


def words(*values):
    """32 bit numbers as they stand in memory."""
    return b"".join((value & 0xFFFFFFFF).to_bytes(4, "little") for value in values)


def arm_branch(at, target, link=False):
    """The ARM instruction B or BL at one address to another."""
    distance = (target - (at + 8)) >> 2
    if not -(1 << 23) <= distance < 1 << 23:
        raise PatchError(f"{target:08X} is too far from {at:08X}")
    return words((0xEB000000 if link else 0xEA000000) | (distance & 0xFFFFFF))


def thumb_call(at, target):
    """The Thumb instruction BL at one address to another (4 bytes)."""
    distance = ((target & ~1) - (at + 4)) >> 1
    if not -(1 << 21) <= distance < 1 << 21:
        raise PatchError(f"{target:08X} is too far from {at:08X}")
    high, low = 0xF000 | (distance >> 11 & 0x7FF), 0xF800 | (distance & 0x7FF)
    return high.to_bytes(2, "little") + low.to_bytes(2, "little")


def arm_jump(target):
    """An ARM jump to any address: LDR PC,[PC,#-4] and the address behind it (8 bytes)."""
    return words(0xE51FF004, target)


class Rom:
    """A ROM image and the changes made to it."""

    def __init__(self, data, lane):
        self.data = bytearray(data)
        self.lane = lane                                  # "MAINLINE" or "STAGE26"
        self.changes = 0

    def by_lane(self, mainline, stage26):
        """Some parts stand at different addresses in the two ROMs."""
        return mainline if self.lane == "MAINLINE" else stage26

    def read(self, address, length):
        return bytes(self.data[address - ROM_BASE:address - ROM_BASE + length])

    def replace(self, address, old, new):
        """Changes bytes of the original program.  old and new: bytes, or hexadecimal digits in a string."""
        old = bytes.fromhex(old) if isinstance(old, str) else bytes(old)
        new = bytes.fromhex(new) if isinstance(new, str) else bytes(new)
        found = self.read(address, len(old))
        if found != old:
            raise PatchError(f"{address:08X}: found {found.hex()}, expected {old.hex()}")
        if len(new) != len(old):
            raise PatchError(f"{address:08X}: {len(new)} new bytes for {len(old)} old ones")
        self._write(address, new)

    def place(self, address, data, room_end):
        """Puts new code or data into an empty place.  room_end: the first address that does not belong to the room."""
        if address + len(data) > room_end:
            raise PatchError(f"{address:08X}: {len(data)} bytes do not fit before {room_end:08X}")
        if any(self.read(address, len(data))):
            raise PatchError(f"{address:08X}: this place is not empty")
        self._write(address, data)

    def reuse(self, start, end, crc32, data, clear_rest=False):
        """Puts new code over old code that nobody runs any more.

        The area from start to end is named by the CRC32 of its old contents.  clear_rest: fill what is left with zeros.
        """
        found = zlib.crc32(self.read(start, end - start))
        if found != crc32:
            raise PatchError(f"{start:08X}: this area has the CRC32 {found:08X}, expected {crc32:08X}")
        if len(data) > end - start:
            raise PatchError(f"{start:08X}: {len(data)} bytes do not fit before {end:08X}")
        self._write(start, data + bytes(end - start - len(data)) if clear_rest else data)

    def find_once(self, pattern, start=ROM_BASE):
        """The only place behind start with these bytes."""
        at = self.data.find(pattern, start - ROM_BASE)
        if at < 0 or self.data.find(pattern, at + 1) >= 0:
            raise PatchError(f"{pattern.hex()} is not there exactly once")
        return ROM_BASE + at

    def _write(self, address, data):
        self.data[address - ROM_BASE:address - ROM_BASE + len(data)] = data
        self.changes += 1


def assemble(source, sections, symbols=None):
    """Assembles an ARM source file whose sections belong to fixed addresses.

    sections: {section name: address}, symbols: {name: value}.  Returns {section name: bytes}.
    """
    with tempfile.TemporaryDirectory() as folder:
        object_file, linked, binary = (os.path.join(folder, name) for name in ("a.o", "a.elf", "a.bin"))
        subprocess.run(["arm-none-eabi-as", "-mcpu=arm7tdmi", "-o", object_file, source], check=True)
        command = ["arm-none-eabi-ld", "-o", linked, object_file, "-e", "0"]
        command += [f"--section-start={name}={address:#x}" for name, address in sections.items()]
        command += [f"--defsym={name}={value:#x}" for name, value in (symbols or {}).items()]
        subprocess.run(command, check=True, stderr=subprocess.DEVNULL)
        result = {}
        for name in sections:
            subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", name, linked, binary], check=True)
            with open(binary, "rb") as binary_file:
                result[name] = binary_file.read()
        return result


def assemble_at(source, address):
    """Assembles an ARM source file for one address.  Returns (bytes, {symbol: address})."""
    with tempfile.TemporaryDirectory() as folder:
        object_file, linked, binary = (os.path.join(folder, name) for name in ("a.o", "a.elf", "a.bin"))
        subprocess.run(["arm-none-eabi-as", "-mcpu=arm7tdmi", "-o", object_file, source], check=True)
        subprocess.run(["arm-none-eabi-ld", f"-Ttext={address:#x}", "-e", f"{address:#x}", "-o", linked, object_file],
                       check=True)
        subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", linked, binary], check=True)
        with open(binary, "rb") as binary_file:
            return binary_file.read(), symbols_of(linked)


def symbols_of(elf_file):
    listing = subprocess.run(["arm-none-eabi-nm", elf_file], check=True, capture_output=True, text=True).stdout
    return {line.split()[2]: int(line.split()[0], 16) for line in listing.splitlines() if len(line.split()) == 3}


def link(sources, script, c_flags=(), generated=None):
    """Compiles C and ARM assembler files and links them with a linker script.

    generated: {file name: text} of files that the sources include and that a program makes.
    Returns ({section name: bytes}, {symbol: address}).  Everything runs on the ARM7TDMI; C becomes Thumb code.
    """
    with tempfile.TemporaryDirectory() as folder:
        for name, text in (generated or {}).items():
            with open(os.path.join(folder, name), "w", encoding="ascii") as generated_file:
                generated_file.write(text)
        common = ["arm-none-eabi-gcc", "-c", "-mcpu=arm7tdmi", "-mthumb-interwork", f"-I{folder}", f"-Wa,-I,{folder}"]
        objects = []
        for source in sources:
            objects.append(os.path.join(folder, os.path.basename(source) + ".o"))
            flags = ["-mthumb", "-ffreestanding", "-fno-tree-loop-distribute-patterns", *c_flags] if source.endswith(".c") else []
            subprocess.run([*common, *flags, "-o", objects[-1], source], check=True)
        linked, binary = os.path.join(folder, "linked.elf"), os.path.join(folder, "section.bin")
        subprocess.run(["arm-none-eabi-gcc", "-nostdlib", "-nostartfiles", "-T", script, "-Wl,-e,0",
                        "-Wl,--no-warn-rwx-segments", "-o", linked, *objects, "-lgcc"], check=True)

        listing = subprocess.run(["arm-none-eabi-objdump", "-h", linked], check=True, capture_output=True, text=True).stdout
        names = re.findall(r"^ *\d+ (\S+).*\n.*\bALLOC\b", listing, re.M)
        with open(script, encoding="ascii") as script_file:
            planned = re.findall(r"^ *(\.\S+) [^{}]*: *\{", script_file.read(), re.M)
        if set(names) - set(planned):
            raise ValueError(f"{script} has no place for {sorted(set(names) - set(planned))}")
        sections = {}
        for name in names:
            subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", name, linked, binary], check=True)
            with open(binary, "rb") as binary_file:
                sections[name] = binary_file.read()

        return sections, symbols_of(linked)
