"""console.py - a GBA without a window, driven by the tests.

It loads the VBA-M core, the family of emulator that Delta uses.  The core is an ordinary libretro library; the path comes
from the environment variable PSC_VBAM_CORE or, if that is not set, from tests/emulator (see tests/README.md).

The portable version of the collection can be built as such a library, too (source/portable/front/libretro.c).  After
use_portable_version() every Console is one of these.  Its memory is found under the same addresses, but the pictures are larger
and the sound has 44,100 Hz.
"""
import _ctypes
import contextlib
import ctypes as c
import os
import random
import shutil
import tempfile
import weakref

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CORE = os.path.join(HERE, "..", "emulator", "vbam_libretro.so")

EWRAM, IWRAM, SAVE_MEMORY, ROM = 0x02000000, 0x03000000, 0x0E000000, 0x08000000
SAVE_SIZE = 0x8000

portable_core = None             # path of the portable version, if the tests shall use it


def use_portable_version(path):
    global portable_core
    portable_core = os.path.abspath(path)


@contextlib.contextmanager
def gba_version():
    """While this is open, a new Console is a GBA, also in a test of the portable version."""
    global portable_core
    core, portable_core = portable_core, None
    try:
        yield
    finally:
        portable_core = core


mgba_library = None              # path of emulator/mgba/probe.so, if the tests shall use mGBA


def use_mgba(path):
    global mgba_library
    mgba_library = os.path.abspath(path)


def core_path():
    return portable_core or mgba_library or os.environ.get("PSC_VBAM_CORE", DEFAULT_CORE)


BUTTONS = {"B": 0, "SELECT": 2, "START": 3, "UP": 4, "DOWN": 5, "LEFT": 6, "RIGHT": 7, "A": 8, "L": 10, "R": 11}

# ---- the parts of the libretro interface that are needed ----


class GameInfo(c.Structure):
    _fields_ = [("path", c.c_char_p), ("data", c.c_void_p), ("size", c.c_size_t), ("meta", c.c_char_p)]


class Variable(c.Structure):
    _fields_ = [("key", c.c_char_p), ("value", c.c_char_p)]


class MemoryDescriptor(c.Structure):
    _fields_ = [("flags", c.c_uint64), ("pointer", c.c_void_p), ("offset", c.c_size_t), ("start", c.c_size_t),
                ("select", c.c_size_t), ("disconnect", c.c_size_t), ("length", c.c_size_t), ("space", c.c_char_p)]


class MemoryMap(c.Structure):
    _fields_ = [("descriptors", c.POINTER(MemoryDescriptor)), ("count", c.c_uint)]


CALLBACKS = {
    "environment": c.CFUNCTYPE(c.c_bool, c.c_uint, c.c_void_p),
    "video_refresh": c.CFUNCTYPE(None, c.c_void_p, c.c_uint, c.c_uint, c.c_size_t),
    "audio_sample": c.CFUNCTYPE(None, c.c_int16, c.c_int16),
    "audio_sample_batch": c.CFUNCTYPE(c.c_size_t, c.POINTER(c.c_int16), c.c_size_t),
    "input_poll": c.CFUNCTYPE(None),
    "input_state": c.CFUNCTYPE(c.c_int16, c.c_uint, c.c_uint, c.c_uint, c.c_uint),
}
LOG_FUNCTION = c.CFUNCTYPE(None, c.c_int, c.c_char_p)

GET_CAN_DUPE, GET_OVERSCAN, GET_SYSTEM_DIRECTORY, SET_PIXEL_FORMAT = 3, 17, 9, 10
GET_VARIABLE, SET_VARIABLES, GET_LOG, GET_SAVE_DIRECTORY = 15, 16, 27, 31
SET_MEMORY_MAPS = 36 | 0x10000


power_on_noise = None


def use_noise(seed):
    """From now on the memory of a console holds random bytes when it is switched on, as on a real GBA after another program.
    An emulator begins with zeros, and so it hides a program that reads what it has never written."""
    global power_on_noise
    power_on_noise = seed


def make_noise(console):
    if power_on_noise is None or console.portable:
        return
    noise = random.Random(power_on_noise)
    for start, size in ((0x02000000, 0x40000), (0x03000000, 0x7F00), (0x05000000, 0x400), (0x06000000, 0x18000), (0x07000000, 0x400)):
        console.write(start, noise.randbytes(size))


class Console:
    """A GBA with a cartridge in it, switched on."""

    def __new__(cls, *_):
        return object.__new__(MgbaConsole if mgba_library and cls is Console else cls)

    def __init__(self, rom_path, save=None):
        self.portable = portable_core is not None
        self.frames = 0
        self.sound = None                # set this to a list to collect the sound: blocks of 16 bit stereo at 32,768 Hz
        self._buttons = 0
        self._memory = {}
        self._settings = {}
        self._picture = None
        self._pixel_format = 0
        self._load_core()
        self._insert_cartridge(rom_path)
        self.write(SAVE_MEMORY, bytes(save) if save is not None else b"\xff" * SAVE_SIZE)
        make_noise(self)

    def close(self):
        """Switches it off and gives its memory back, which is a lot: every console has the ROM twice."""
        core, self._core = getattr(self, "_core", None), None
        if core is not None:
            core.retro_unload_game()
            core.retro_deinit()
            _ctypes.dlclose(core._handle)

    __del__ = close                                       # as soon as nobody uses the console any more

    # ---- running ----

    def run(self, frames=1, buttons=""):
        """Runs some frames while the buttons ("A", "L+START", ...) are held."""
        self._buttons = sum(1 << BUTTONS[name] for name in buttons.replace("+", " ").split())
        for _ in range(frames):
            self._core.retro_run()
            self.frames += 1

    def press(self, buttons, hold=4, wait=14):
        """Holds the buttons for some frames, then waits without them."""
        self.run(hold, buttons)
        self.run(wait)

    # ---- memory (addresses of the GBA) ----

    def read(self, address, length):
        return c.string_at(self._locate(address, length), length)

    def write(self, address, data):
        data = bytes(data)
        c.memmove(self._locate(address, len(data)), data, len(data))

    def byte(self, address):
        return self.read(address, 1)[0]

    def half(self, address):
        return int.from_bytes(self.read(address, 2), "little")

    def word(self, address):
        return int.from_bytes(self.read(address, 4), "little")

    def save_memory(self):
        """What would be on the cartridge if the power went off now."""
        return self.read(SAVE_MEMORY, SAVE_SIZE)

    # ---- picture and state ----

    def screen(self):
        raw, width, height, pitch = self._picture
        four_bytes = self._pixel_format == 1
        words = np.ndarray((height, width), dtype="<u4" if four_bytes else "<u2", buffer=raw,
                           strides=(pitch, 4 if four_bytes else 2))
        if four_bytes:
            fields = ((16, 255), (8, 255), (0, 255))
        elif self._pixel_format == 2:
            fields = ((11, 31), (5, 63), (0, 31))
        else:
            fields = ((10, 31), (5, 31), (0, 31))
        channels = [((words >> shift) & mask).astype(np.uint32) * 255 // mask for shift, mask in fields]
        return Image.fromarray(np.stack(channels, axis=-1).astype(np.uint8), "RGB")

    def state(self):
        """Everything the machine holds in this moment, for restore()."""
        size = self._core.retro_serialize_size()
        buffer = c.create_string_buffer(size)
        if not self._core.retro_serialize(buffer, size):
            raise RuntimeError("the core cannot save its state")
        return buffer.raw

    def restore(self, state):
        if not self._core.retro_unserialize(c.create_string_buffer(state, len(state)), len(state)):
            raise RuntimeError("the core does not take this state")

    # ---- the core ----

    def _load_core(self):
        path = core_path()
        if not os.path.exists(path):
            raise FileNotFoundError(f"this core does not exist: {path} (see tests/README.md)")
        # The core keeps the machine in global variables: every console needs a copy of the library for itself.
        handle, copy = tempfile.mkstemp(suffix=".so")
        os.close(handle)
        shutil.copy(path, copy)
        self._core = c.CDLL(copy)
        os.unlink(copy)

        core = self._core
        core.retro_load_game.argtypes, core.retro_load_game.restype = [c.POINTER(GameInfo)], c.c_bool
        core.retro_serialize_size.restype = c.c_size_t
        core.retro_serialize.argtypes, core.retro_serialize.restype = [c.c_void_p, c.c_size_t], c.c_bool
        core.retro_unserialize.argtypes, core.retro_unserialize.restype = [c.c_void_p, c.c_size_t], c.c_bool

        this = weakref.ref(self)                          # otherwise the core would keep the console alive
        functions = {
            "environment": lambda command, data: this()._on_environment(command, data),
            "video_refresh": lambda data, width, height, pitch: this()._on_video(data, width, height, pitch),
            "audio_sample": lambda left, right: None,
            "audio_sample_batch": lambda data, count: this()._on_audio(data, count),
            "input_poll": lambda: None,
            "input_state": lambda port, device, index, button: this()._on_input(port, device, index, button),
        }
        self._keep_alive = [LOG_FUNCTION(lambda level, text: None)]
        for name, function in functions.items():
            callback = CALLBACKS[name](function)
            self._keep_alive.append(callback)
            setter = getattr(core, "retro_set_" + name)
            setter.argtypes = [CALLBACKS[name]]
            setter(callback)
        core.retro_init()

    def _insert_cartridge(self, rom_path):
        with open(rom_path, "rb") as rom_file:
            image = rom_file.read()
        self._image = c.create_string_buffer(image)
        info = GameInfo(os.fsencode(os.path.abspath(rom_path)), c.addressof(self._image), len(image), None)
        if not self._core.retro_load_game(c.byref(info)):
            raise RuntimeError(f"the core does not accept {rom_path}")
        self._core.retro_set_controller_port_device(0, 1)

    def _locate(self, address, length):
        for start, (pointer, size) in self._memory.items():
            if start <= address and address + length <= start + size:
                return pointer + address - start
        raise ValueError(f"no memory at {address:08X} ({length} bytes)")

    def _on_environment(self, command, data):
        if command in (GET_CAN_DUPE, GET_OVERSCAN):
            c.cast(data, c.POINTER(c.c_bool))[0] = command == GET_CAN_DUPE
        elif command in (GET_SYSTEM_DIRECTORY, GET_SAVE_DIRECTORY):
            c.cast(data, c.POINTER(c.c_char_p))[0] = b"."
        elif command == SET_PIXEL_FORMAT:
            self._pixel_format = c.cast(data, c.POINTER(c.c_int))[0]
        elif command == SET_VARIABLES:
            variables, i = c.cast(data, c.POINTER(Variable)), 0
            while variables[i].key:                       # "description; first choice|second choice|..."
                choices = variables[i].value.split(b";", 1)[-1].strip()
                self._settings[variables[i].key] = choices.split(b"|", 1)[0]
                i += 1
        elif command == GET_VARIABLE:
            variable = c.cast(data, c.POINTER(Variable)).contents
            variable.value = self._settings.get(variable.key)
            return variable.value is not None
        elif command == GET_LOG:
            c.cast(data, c.POINTER(c.c_void_p))[0] = c.cast(self._keep_alive[0], c.c_void_p)
        elif command == SET_MEMORY_MAPS:
            memory_map = c.cast(data, c.POINTER(MemoryMap)).contents
            for area in memory_map.descriptors[:memory_map.count]:
                if area.pointer and area.length:
                    self._memory[area.start] = (area.pointer + area.offset, area.length)
        else:
            return False
        return True

    def _on_video(self, data, width, height, pitch):
        if data:
            self._picture = c.string_at(data, pitch * height), width, height, pitch

    def _on_audio(self, data, count):
        if self.sound is not None:
            self.sound.append(c.string_at(data, count * 4))
        return count

    def _on_input(self, port, device, index, button):
        return int(port == 0 and device == 1 and bool(self._buttons & (1 << button)))


class MgbaConsole(Console):
    """The same with the other emulator, through emulator/mgba/probe.c.  Pictures have other colours."""

    def __init__(self, rom_path, save=None):
        self.portable, self.frames, self.sound = False, 0, None
        with tempfile.TemporaryDirectory() as folder:     # a copy for each console, and next to it the library that it needs
            for name in ("probe.so", "libmgba.so"):
                shutil.copy(os.path.join(os.path.dirname(mgba_library), name), folder)
            self._core = c.CDLL(os.path.join(folder, "probe.so"))
        self._core.mg_pixels.restype = c.c_void_p
        self._core.mg_mem_read.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32]
        self._core.mg_mem_write.argtypes = [c.c_uint32, c.c_char_p, c.c_uint32]
        if self._core.mg_load(os.fsencode(rom_path), 0x08000000):
            raise RuntimeError(f"mGBA does not accept {rom_path}")
        self.write(SAVE_MEMORY, bytes(save) if save is not None else b"\xff" * SAVE_SIZE)
        make_noise(self)

    def close(self):
        core, self._core = getattr(self, "_core", None), None
        if core is not None:
            _ctypes.dlclose(core._handle)

    __del__ = close

    def run(self, frames=1, buttons=""):
        keys = sum(1 << MGBA_BUTTONS.index(name) for name in buttons.replace("+", " ").split())
        if self.sound is None:
            self._core.mg_run(frames, keys)
        else:
            with tempfile.NamedTemporaryFile() as file:
                self._core.mg_pcm(os.fsencode(file.name))
                self._core.mg_run(frames, keys)
                self._core.mg_pcm(b"")
                self.sound.append(file.read())
        self.frames += frames

    def read(self, address, length):
        data = c.create_string_buffer(length)
        self._core.mg_mem_read(address, data, length)
        return data.raw

    def write(self, address, data):
        """By the largest units that fit: video memory does not take single bytes."""
        data, core = bytes(data), self._core
        while data:
            size = 4 if not address & 3 and len(data) >= 4 else 2 if not address & 1 and len(data) >= 2 else 1
            if address >> 24 >= 0x0E:
                size = 1
            {4: core.mg_wr32, 2: core.mg_wr16, 1: core.mg_wr8}[size](address, int.from_bytes(data[:size], "little"))
            address, data = address + size, data[size:]

    def screen(self):
        return Image.frombytes("RGBA", (240, 160), c.string_at(self._core.mg_pixels(), 240 * 160 * 4)).convert("RGB")

    def _file(self, use, data=b""):
        handle, path = tempfile.mkstemp()
        try:
            with os.fdopen(handle, "wb") as file:
                file.write(data)
            if not use(os.fsencode(path)):
                raise RuntimeError("mGBA does not take this state")
            with open(path, "rb") as file:
                return file.read()
        finally:
            os.unlink(path)

    def state(self):
        """The states of mGBA are without the save memory."""
        return self.save_memory() + self._file(self._core.mg_save)

    def restore(self, state):
        self._file(self._core.mg_restore, state[SAVE_SIZE:])
        self.write(SAVE_MEMORY, state[:SAVE_SIZE])


MGBA_BUTTONS = ("A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L")
