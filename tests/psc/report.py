"""report.py - results of the tests, and pictures and data to compare with.

A picture is compared with tests/expected/NAME.png.  If they differ, the new one is written to tests/results/NAME.png, so
that a person can look at both.  Pieces of memory are compared with tests/expected/TEST.json in the same way.  Is the new
result right?  Then  run.py --accept  makes it the expected one.

The portable version has larger pictures, which have a folder of their own.  The memory of the games is the same.
"""
import json
import os

from PIL import ImageChops, Image

HERE = os.path.dirname(os.path.abspath(__file__))
EXPECTED = os.path.join(HERE, "..", "expected")
RESULTS = os.path.join(HERE, "..", "results")


class Report:
    """Collects the results of one test on one ROM.  portable: it is the portable version that runs."""

    def __init__(self, test_name="", accept=False, portable=False, mgba=False):
        self.portable = portable
        self.pictures = "portable" if portable else ""
        self.mgba = mgba
        self.passed = 0
        self.failures = []
        self.accept = accept
        self._data_path = os.path.join(EXPECTED, test_name + ".json")
        self._data, self._data_changed = {}, False
        if os.path.exists(self._data_path):
            with open(self._data_path, encoding="utf-8") as data_file:
                self._data = json.load(data_file)

    def check(self, condition, message):
        if condition:
            self.passed += 1
        else:
            self.failures.append(message)
        return bool(condition)

    def equal(self, value, expected, message):
        return self.check(value == expected, f"{message}: {value!r} instead of {expected!r}")

    def data(self, name, memory, start=0, ignore=()):
        """Compares a piece of memory with the expected one.  start: its address, for the message; ignore: addresses that
        may differ, for example clocks."""
        memory = bytearray(memory)
        for address in ignore:
            if 0 <= address - start < len(memory):
                memory[address - start] = 0
        if self.accept and not self.portable:            # the GBA version decides what is right
            self._data[name] = memory.hex()
            self._data_changed = True
        if name not in self._data:
            self.failures.append(f"{name}: there is no expected data yet")
            return False
        expected = bytes.fromhex(self._data[name])
        if len(expected) != len(memory):
            self.failures.append(f"{name}: {len(memory)} bytes instead of {len(expected)}")
            return False
        different = [i for i in range(len(memory)) if memory[i] != expected[i]]
        if different:
            shown = ", ".join(f"{start + i:X}: {memory[i]:02X} instead of {expected[i]:02X}" for i in different[:8])
            self.failures.append(f"{name}: {len(different)} bytes differ ({shown})")
            return False
        self.passed += 1
        return True

    def finish(self):
        """Writes the expected data if they were accepted."""
        if self._data_changed:
            os.makedirs(EXPECTED, exist_ok=True)
            with open(self._data_path, "w", encoding="utf-8") as data_file:
                json.dump(self._data, data_file, indent=0, sort_keys=True)

    def picture(self, image, name, areas=()):
        """Compares a picture with the expected one.  areas: the parts (left, top, right, bottom) that count; all if empty.

        The areas are given for the screen of the GBA, 240 x 160 dots.  II, III and IV have larger pictures in the portable version,
        and the menus stand in their middle."""
        image = image.convert("RGB")
        if areas:
            x, y = ((image.width - 240) // 2, (image.height - 160) // 2) if self.portable else (0, 0)
            whole, image = image, Image.new("RGB", image.size)
            for left, top, right, bottom in areas:
                image.paste(whole.crop((left + x, top + y, right + x, bottom + y)), (left + x, top + y))
        if self.mgba:
            os.makedirs(os.path.join(RESULTS, "mgba"), exist_ok=True)
            image.save(os.path.join(RESULTS, "mgba", name + ".png"))
            return True
        expected_path = os.path.join(EXPECTED, self.pictures, name + ".png")
        if self.accept:
            os.makedirs(os.path.dirname(expected_path), exist_ok=True)
            image.save(expected_path)
        if not os.path.exists(expected_path):
            return self._keep(image, name, "there is no expected picture yet")
        with Image.open(expected_path) as expected:
            expected = expected.convert("RGB")
            if expected.size != image.size or ImageChops.difference(expected, image).getbbox():
                return self._keep(image, name, "the picture differs")
        self.passed += 1
        return True

    def picture_soon(self, console, name, areas=(), frames=64):
        """Like picture(), for places where something blinks: the expected picture has to come within so many frames."""
        if not self.accept:
            failures, passed = len(self.failures), self.passed
            for _ in range(frames):
                if self.picture(console.screen(), name, areas):
                    return True
                del self.failures[failures:]
                self.passed = passed
                console.run(1)
        return self.picture(console.screen(), name, areas)

    def _keep(self, image, name, reason):
        os.makedirs(os.path.join(RESULTS, self.pictures), exist_ok=True)
        image.save(os.path.join(RESULTS, self.pictures, name + ".png"))
        self.failures.append(f"{reason}: tests/results/{os.path.join(self.pictures, name)}.png")
        return False
