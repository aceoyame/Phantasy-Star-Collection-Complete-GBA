"""A Nintendo DS for the tests: libds.so (melonDS core) through ctypes."""
import ctypes as c, os, subprocess, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
KEYS = {n: 1 << i for i, n in enumerate("A B SELECT START RIGHT LEFT UP DOWN R L X Y".split())}

def make_card(path, files, megabytes=64):
    """A FAT32 card with these files: {"/rom.gba": "/path/here"}"""
    if os.path.exists(path): os.remove(path)
    subprocess.run(["truncate", "-s", f"{megabytes}M", path], check=True)
    subprocess.run(["mkfs.vfat", "-F", "32", "-s", "1", path], check=True, stdout=subprocess.DEVNULL)
    made = set()
    for name, source in files.items():
        folder = os.path.dirname(name)
        parts = [p for p in folder.split("/") if p]
        for i in range(len(parts)):
            d = "/".join(parts[:i + 1])
            if d not in made: subprocess.run(["mmd", "-i", path, "::" + d], check=True); made.add(d)
        subprocess.run(["mcopy", "-i", path, source, "::" + name], check=True)

class DS:
    def __init__(self, program, card, log=3, library=os.path.join(HERE, "libds.so")):
        self.k = c.CDLL(library)
        self.k.ds_picture.restype = c.POINTER(c.c_uint32); self.k.ds_register.restype = c.c_uint32
        self.k.ds_log(log); data = open(program, "rb").read(); self.frames = 0
        if not self.k.ds_open(data, len(data), card.encode()): raise RuntimeError("no such program")
    def run(self, frames=1, keys="", touch=None):
        mask = sum(KEYS[n] for n in keys.replace("+", " ").split()); x, y = touch or (-1, -1)
        for _ in range(frames):
            if not self.k.ds_frame(mask, x, y): raise RuntimeError("the console has stopped")
            self.frames += 1
    def press(self, keys, hold=4, wait=14): self.run(hold, keys); self.run(wait)
    def picture(self, screen):
        a = np.ctypeslib.as_array(self.k.ds_picture(screen), (192, 256)).astype(np.uint32)
        return Image.fromarray(np.stack([a >> 16 & 255, a >> 8 & 255, a & 255], -1).astype(np.uint8), "RGB")
    def both(self):
        p = Image.new("RGB", (256, 388)); p.paste(self.picture(0), (0, 0)); p.paste(self.picture(1), (0, 196)); return p
    def read(self, address, size): b = c.create_string_buffer(size); self.k.ds_read(address, b, size); return b.raw
    def write(self, address, data): self.k.ds_write(address, data, len(data))
    def word(self, address): return int.from_bytes(self.read(address, 4), "little")
    def regs(self, cpu=9): return [self.k.ds_register(cpu, i) & 0xFFFFFFFF for i in range(17)]

    # the last instructions of the game: (pc, sp, lr, r0)
    def trace(self, on=True): self.k.ds_trace(int(on))
    def traced(self, count=200):
        b = (c.c_uint32 * (4 * 65536))(); self.k.ds_traced.restype = c.c_uint32; n = self.k.ds_traced(b); r = [tuple(b[4 * (i & 65535):4 * (i & 65535) + 4]) for i in range(max(0, n - count), n)]
        return r
