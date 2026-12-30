"""Index-stable availability gate for the existing 'More games' launcher.

The R2 parents have a ten-row table (Adventure, Gaiden and eight TA rows).
Disabled TA entries retain their original slot number; attempting to select
one returns to the input loop before cartridge parameters are written.
No game data is erased or relocated. The aggregate parent is still required.
"""
from struct import pack, unpack_from
from rompatch import ROM_BASE, PatchError

TABLE = ROM_BASE + 0x53F4
HOOK = ROM_BASE + 0x5180
CAVE = ROM_BASE + 0x5770
CAVE_END = ROM_BASE + 0x5890
LOOP = ROM_BASE + 0x510C
CONTINUE = ROM_BASE + 0x5184
NAMES = ("ANNE", "RUDGER", "KINDS", "SHILKA", "AMIA", "HUEY", "EUSIS", "NEI")
MARKER = b"PTA1"

def branch(src, dst):
    delta = dst - (src + 4)
    if delta % 2 or not -2048 <= delta <= 2046:
        raise PatchError("launcher branch out of range")
    return 0xE000 | ((delta // 2) & 0x7FF)

def ldr_literal(at, rd, target):
    delta = target - ((at + 4) & ~3)
    if delta < 0 or delta > 1020 or delta % 4:
        raise PatchError("launcher literal out of range")
    return 0x4800 | rd << 8 | delta // 4

def conditional(src, dst, opcode):
    delta = dst - (src + 4)
    if delta % 2 or not -256 <= delta <= 254:
        raise PatchError("launcher conditional branch out of range")
    return opcode | ((delta // 2) & 0xff)

def gate_code(mask):
    if not 0 <= mask <= 0xFF:
        raise ValueError("TA mask must fit eight bits")
    nav, literal, disabled = CAVE + 28, CAVE + 32, CAVE + 22
    code = (
        ldr_literal(CAVE, 1, nav), 0x6848,                   # r1=menu state, r0=selected row
        0x2809, conditional(CAVE+6, disabled, 0xD800),    # reject invalid index
        ldr_literal(CAVE+8, 2, literal), 0x40C2,           # r2=availability >> row
        0x2101, 0x420A,                                   # test low bit
        conditional(CAVE+16, disabled, 0xD000),
        ldr_literal(CAVE+18, 1, nav), branch(CAVE+20, CONTINUE),
        0x0030, branch(CAVE+24, LOOP), 0x46C0,             # restore held keys; stay in menu
    )
    return pack("<14HII", *code, 0x02000000, (mask << 2) | 3) + MARKER + bytes([mask, mask ^ 0xff])

def apply(rom, mask):
    if mask == 0xFF:
        return
    # Full parent SHA-256 is checked by build.py. Also fail closed on a relocated
    # launcher or already-used cave, and verify the expected dispatcher bytes.
    if rom.read(HOOK, 4) != bytes.fromhex("1a494868"):
        raise PatchError("additional-games launcher hook not recognized")
    if any(rom.read(CAVE, CAVE_END-CAVE)):
        raise PatchError("additional-games launcher cave is occupied")
    data = bytearray(gate_code(mask))
    names = []
    for i, name in enumerate(NAMES):
        if mask & (1 << i):
            continue
        at=TABLE + 16*(i+2)
        old=rom.read(at,4)
        pointer,=unpack_from("<I",old)
        if not ROM_BASE+0x5600 <= pointer < CAVE:
            raise PatchError("additional-games title pointer not recognized")
        names.append((at,old,pack("<I",CAVE+len(data))))
        data.extend(("MISSING " + name).encode("ascii")+b"\0")
    if CAVE + len(data) > CAVE_END:
        raise PatchError("additional-games gate does not fit")
    rom.place(CAVE,bytes(data),CAVE_END)
    for at,old,new in names:
        rom.replace(at,old,new)
    rom.replace(HOOK,bytes.fromhex("1a494868"),pack("<HH",branch(HOOK,CAVE),0x46C0))
