"""native8 - Phantasy Star I, Phantasy Star Adventure and Phantasy Star Gaiden as native code in the GBA ROM.

The three games are programs for the Z80.  The collection has an engine for them, whose heart is an interpreter in ARM code.
Here the programs are translated to C by the same translator that makes the portable version (source/portable/z80), compiled
for the GBA and connected with the engine: it goes on doing the picture, the sound, the memory banks and the saves, and its
interpreter still runs single instructions where the exact moment counts (ports, interrupts, the end of a time slice).

    machine_gba.h   the GBA part of z80.h: where the registers, the memory and the ports of the Z80 are
    runtime.c       finds the function for a place in the program, runs a time slice
    core.s          the way in and out, and three short helpers
    *.machine       loops of a game that the engine does with one instruction of its own
    link.ld         where everything goes; the rooms are chosen here

The images are taken from the finished ROM, so this step comes after everything that changes the games (ingame/, repairs/).
docs/parts/NATIVE8.md explains the measurements and how to look for mistakes.
"""
import functools
import os
import re
import subprocess
import sys
import tempfile

from rompatch import arm_jump

HERE = os.path.dirname(os.path.abspath(__file__))
PORTABLE = os.path.join(HERE, "..", "portable")
Z80 = os.path.join(PORTABLE, "z80")
sys.path.insert(1, PORTABLE)
import programs                                            # noqa: E402  (portable/programs.py: the images)

ENGINE_ENTRY = 0x086D47C0                                  # the interpreter; the engine copies it to 03000000
ENGINE_FIRST = "f04f2de9"                                  # PUSH {R4-R11,LR}

# Free places, (start, end).  The first is the room of the small story pictures of PSIV, which window/ has emptied (in Mainline its
# code stands before it).  Behind it Stage26 had some at full size; Mainline never used the rest.  The last one: Stage26 behind the code of
# the battles (window/, BATTLEFIELDS[1]), Mainline the end of the room for the pictures of Nei's story (art/psc_art.py).
ROOMS = {
    "STAGE26": [(0x091A10CC, 0x09202A34), (0x0922B000, 0x0924CE40), (0x08BE0000, 0x08BF5FC0)],
    "MAINLINE": [(0x091A3400, 0x09202A34), (0x0922DC00, 0x09237FF0), (0x09247B00, 0x0924D900), (0x0924DC00, 0x092501A0),
                 (0x09260000, 0x0926FAC0), (0x08B95E00, 0x08B96600)],
}
# More room: instructions of the 68000 in the old cartridge image of PSIV, see dead_code.txt.  The image stands backwards.
DEAD_CODE = os.path.join(HERE, "dead_code.txt")
MORE_DEAD_CODE = os.path.join(HERE, "dead_code_small.txt")
SMALL_ROOMS_FOR_GAMES = 140
LONGEST_CHAIN = 400                                        # bytes of stack, runtime.c counts on it
LARGE = 0x8000                                             # rooms of this size are for everything
IMAGE_END = 0x08BA815B                                     # this minus the address in the original cartridge

FLAGS = ("-mcpu=arm7tdmi -mthumb -ffreestanding -fno-builtin -fomit-frame-pointer -fno-unwind-tables "
         "-fno-asynchronous-unwind-tables -ffunction-sections -DGBA").split()
FIXED = [f"-ffixed-r{number}" for number in range(6, 12)]  # machine_gba.h: registers with a meaning of their own
SMALL = ("-Os -fno-gcse -fno-tree-dominator-opts -fno-cse-follow-jumps -mabi=apcs-gnu "
         "-mstructure-size-boundary=8 -mno-thumb-interwork").split()


def far_rooms(taken=(), path=DEAD_CODE):
    """taken: rooms that something else is in, (start, end)"""
    with open(path, encoding="utf-8") as list_file:
        runs = [line.split() for line in list_file if not line.startswith("#")]
    rooms = [((IMAGE_END - int(place, 16) - int(length) + 1 + 3) & ~3, (IMAGE_END - int(place, 16) + 1) & ~3) for place, length in runs]
    return [(start, end) for start, end in rooms if not any(start < last and first < end for first, last in taken)]


def run(*command):
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    if result.returncode:
        raise RuntimeError(result.stderr or result.stdout)
    return result.stdout


def more_options(name, folder):
    """What the translator has to know about this game besides the image and the places."""
    options = []
    if name == "phantasy_star_1":                          # our own code, which the game sees as bank 7Eh
        window = os.path.join(folder, "ps1_window.bin")
        run("z80asm", "-o", window, os.path.join(HERE, "..", "ingame", "ps1_window.asm"))
        options += ["--bank", "7E", window]
    machine = os.path.join(HERE, name + ".machine")
    if os.path.exists(machine):                            # loops for which the engine has an instruction of its own
        options += ["--machine", machine]
    return options


def translate(rom, folder):
    """One C file for each game."""
    names = []
    for program in programs.PROGRAMS:
        image, source = os.path.join(folder, program.name + ".bin"), os.path.join(folder, program.name + ".c")
        with open(image, "wb") as image_file:
            image_file.write(programs.cartridge_image(rom.data, program))
        run(sys.executable, os.path.join(Z80, "translate.py"), image, source, program.name, "--places",
            os.path.join(PORTABLE, "places", program.name + ".txt"), *more_options(program.name, folder))
        names.append(program.name)
    return names


def compile_all(folder, names):
    include = ["-I", Z80, "-I", HERE]
    ports = {name: [] if name == "phantasy_star_1" else ["-DPORT_LISTS_IN_RECORD"] for name in names}
    jobs = [subprocess.Popen(["arm-none-eabi-gcc", *FLAGS, *FIXED, *SMALL, *include, *ports[name], "-w", "-fstack-usage", "-c", os.path.join(folder, name + ".c"),
                              "-o", os.path.join(folder, name + ".o")]) for name in names]
    if any(job.wait() for job in jobs):
        raise RuntimeError("the translated programs could not be compiled")
    run("arm-none-eabi-gcc", *FLAGS, *FIXED, *include, "-O2", "-Wall", "-Wextra", "-Werror", "-c", os.path.join(HERE, "runtime.c"),
        "-o", os.path.join(folder, "runtime.o"))
    run("arm-none-eabi-gcc", "-c", "-mcpu=arm7tdmi", os.path.join(HERE, "core.s"), "-o", os.path.join(folder, "core.o"))


def check_stack(folder, names):
    """The longest chain of direct calls must not need more stack than runtime.c expects (LOWEST_STACK).  There are no circles:
    translate.py makes them go through z80_go, which looks at the stack."""
    for name in names:
        with open(os.path.join(folder, name + ".su"), encoding="utf-8") as usage:
            frames = {line.split("\t")[0].split(":")[-1]: int(line.split("\t")[1]) for line in usage}
        calls = {section.replace(".text.", ""): targets for section, targets in calls_of(os.path.join(folder, name + ".o")).items()}

        @functools.cache
        def depth(function):
            return frames[function] + max((depth(target) for target in calls.get(function, ()) if target in frames), default=0)

        deepest = max(frames, key=depth)
        if depth(deepest) > LONGEST_CHAIN:
            raise ValueError(f"{name}: {deepest} needs {depth(deepest)} bytes of stack, see LOWEST_STACK in runtime.c")


def sections_of(path):
    """(name, size, alignment) of every section with code or constants."""
    listing = run("arm-none-eabi-objdump", "-h", path)
    found = re.findall(r"^ *\d+ (\S+) +([0-9a-f]+) +[0-9a-f]+ +[0-9a-f]+ +[0-9a-f]+ +2\*\*(\d+)", listing, re.M)
    return [(name, int(size, 16), 1 << int(power)) for name, size, power in found
            if int(size, 16) and name.startswith((".text", ".rodata", ".glue", ".v4_bx", ".data", ".bss", ".room"))]


def calls_of(path):
    """{section: the functions that it calls}"""
    calls, section = {}, None
    for line in run("arm-none-eabi-objdump", "-r", path).splitlines():
        if line.startswith("RELOCATION RECORDS FOR ["):
            section = calls.setdefault(line.split("[")[1].split("]")[0], set())
        elif "_CALL" in line or "_JUMP" in line:
            section.add(line.split()[2])
    return calls


def distribute(rooms, wanted, calls, reserve):
    """Puts the pieces into the rooms.  The small rooms are filled first, each with the largest pieces that fit; a call from there
    needs up to 16 bytes more (a veneer, made by the linker).  The rest goes into the large rooms, the parts of the runtime first,
    then each game as close together as possible."""
    free = [[start, end, []] for start, end in rooms]
    waiting = [(size + align + 16 * (len(calls[file].get(name, ())) + 1), file, name) for file, name, size, align in wanted
               if file not in ("core", "runtime")]
    waiting.sort(reverse=True)
    placed = set()
    for room in free:
        if room[1] - room[0] < LARGE:
            for piece in waiting[:]:
                size, file, name = piece
                if room[0] + size <= room[1]:
                    room[2].append(f"{file}.o({name})")
                    room[0] += size
                    placed.add((file, name))
                    waiting.remove(piece)
    for file, name, size, align in wanted:
        if (file, name) in placed:
            continue
        for index, room in enumerate(free):
            original_capacity = rooms[index][1] - rooms[index][0]
            margin = reserve if index == 0 else 2048 if original_capacity >= LARGE else 0
            if room[1] - room[0] >= 256 and room[0] + size + align + 32 <= room[1] - margin:
                room[2].append(f"{file}.o({name})")
                room[0] += size + align + 4
                break
        else:
            raise ValueError(f"no room for {file} {name}, {size} bytes")
    return free


def link(folder, rooms, names, reserve):
    wanted = [("core", name, size, align) for name, size, align in sections_of(os.path.join(folder, "core.o"))]
    wanted += [("runtime", name, size, align) for name, size, align in sections_of(os.path.join(folder, "runtime.o"))]
    for game in names:
        pieces = sections_of(os.path.join(folder, game + ".o"))
        wanted += [(game, name, size, align) for name, size, align in sorted(pieces, key=lambda piece: -piece[1])]
    calls = {file: calls_of(os.path.join(folder, file + ".o")) for file in ["core", "runtime", *names]}
    lines = ["SECTIONS", "{"]
    for number, ((start, end), (_, _, pieces)) in enumerate(zip(rooms, distribute(rooms, wanted, calls, reserve))):
        if pieces:
            if number == 0:                                # small helpers of the compiler, for "switch"
                pieces.append("*libgcc.a:*(.text* .glue*)")
            lines += [f"    .room{number} {start:#x} : {{", *(f"        {piece}" for piece in pieces), "    }",
                      f'    ASSERT(. <= {end:#x}, "room {number} is too small")']
    lines += ["    /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) }", "}"]
    with open(os.path.join(folder, "rooms.ld"), "w", encoding="utf-8") as script:
        script.write("\n".join(lines) + "\n")
    program = os.path.join(folder, "native.elf")
    subprocess.run(["arm-none-eabi-gcc", "-mcpu=arm7tdmi", "-mthumb", "-nostdlib", "-nostartfiles", "-Wl,-T," + os.path.join(HERE, "link.ld"), "-Wl,-L," + folder,
                    "-Wl,-e,native_entry", "-Wl,--no-warn-rwx-segments", "-Wl,--no-warn-mismatch", "-o", program,
                    *(name + ".o" for name in ["core", "runtime", *names]), "-lgcc"], check=True, cwd=folder)
    lost = [name for name, _, _ in sections_of(program) if not name.startswith(".room")]
    if lost:
        raise ValueError(f"these parts have no room: {lost}")
    return program


def without(rooms, taken):
    """The rooms without the parts that something else is in."""
    for first, last in taken:
        rooms = [part for start, end in rooms for part in
                 ([(start, first), (last, end)] if start <= first and last <= end else [(start, end)]) if part[1] > part[0]]
    return rooms


def small_rooms(taken=()):
    """(for the native games of Mainline, for the texts of ps3_improved.py): no more for the games than they need, because a call into a
    far room takes a detour.  taken: what something else is in; the last of these rooms are behind the code of the menus, which grows."""
    rooms = far_rooms((), MORE_DEAD_CODE)
    return [[(start, end) for start, end in part if not any(start < last and first < end for first, last in taken)]
            for part in (rooms[2:SMALL_ROOMS_FOR_GAMES], rooms[:2] + rooms[SMALL_ROOMS_FOR_GAMES:])]


def apply(rom, taken=()):
    """Returns what is left at the ends of the rooms, (start, end)."""
    rooms = without(ROOMS[rom.lane], taken) + far_rooms(taken)
    reserve = 2048
    if taken and rom.lane == "MAINLINE":
        rooms += small_rooms(taken)[0]
        reserve += 4096
    with tempfile.TemporaryDirectory() as folder:
        names = translate(rom, folder)
        compile_all(folder, names)
        check_stack(folder, names)
        program = link(folder, rooms, names, reserve)
        symbols = {name: int(address, 16) for address, _, name in
                   (line.split() for line in run("arm-none-eabi-nm", program).splitlines() if len(line.split()) == 3)}
        used, left = 0, []
        near = len(rooms) - len(far_rooms(taken)) - (len(small_rooms(taken)[0]) if reserve > 2048 else 0)
        for number, (start, end) in enumerate(rooms):
            binary = os.path.join(folder, "room")
            if os.path.exists(binary):
                os.remove(binary)
            subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", f".room{number}", program, binary], check=True)
            with open(binary, "rb") as room_file:
                code = room_file.read()
            if number >= near:             # the 68000's instructions are simply written over
                rom.replace(start, rom.read(start, end - start), bytes(end - start))
            rom.place(start, code, end)
            used += len(code)
            left.append(((start + len(code) + 3) & ~3, end))
    rom.replace(ENGINE_ENTRY, rom.read(ENGINE_ENTRY, 8), arm_jump(symbols["native_entry"]))
    print(f"{rom.lane}: I, Adventure and Gaiden are native code, {used} bytes, {sum(end - start for start, end in rooms) - used} free")
    return [(start, end) for start, end in left if end - start >= 64]
