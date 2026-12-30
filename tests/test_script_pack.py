"""Check the bundled tables and exercise the importer on synthetic cases."""
import contextlib
import hashlib
import io
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

SOURCE = pathlib.Path(__file__).resolve().parents[1] / "source"
sys.path.insert(0, str(SOURCE / "ingame"))
import gen_script
import script_pack


def write(path, data):
    path.write_text(json.dumps(data), encoding="utf-8")
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture(root):
    pack = {"version": 1, "games": {}}
    expected = {}
    for game in (1, 2):
        routes = gen_script.read_script(f"generations_ps{game}.txt")
        name = routes[0][0]
        dialogue = "The test preserves all words, and punctuation! " * 7
        export = {"edition": "synthetic unit test", "entries": [{"id": "dialogue", "text": dialogue}, {"id": "unused", "text": "Unused."}, {"id": "line", "text": "A test replacement line."}]}
        src = root / f"g{game}.json"
        mapping = {r[0]: None for r in routes}
        mapping[name] = [{"id": "dialogue", "speaker": "Tester" if game == 1 else 0}]
        if game == 2:
            mapping[next(r[0] for r in routes if r[0].startswith("TEXT "))] = [{"id": "line", "speaker": None}]
        pack["games"][str(game)] = {"source": src.name, "sha256": write(src, export), "mapping": mapping}
        expected[game, name] = " ".join(dialogue.split())
    path = root / "pack.json"
    write(path, pack)
    return path, pack, expected


class Tests(unittest.TestCase):
    def test_bundled_data(self):
        with tempfile.TemporaryDirectory() as directory:
            out = pathlib.Path(directory)
            with unittest.mock.patch.object(script_pack, "load", side_effect=AssertionError("read exports")):
                result = gen_script.generate(out)
            for game in ("1", "2"):
                self.assertEqual(result["games"][game]["mode"], "verbatim")
            header = (out / "gen_counts.h").read_text()
            self.assertIn('GEN_SCRIPT_LABEL_1 "Generations"', header)
            self.assertIn('GEN_SCRIPT_LABEL_2 "GENERATIONS"', header)
            with contextlib.redirect_stdout(io.StringIO()):
                reference = gen_script.generate(out / "regenerated", SOURCE / "ingame/dialogue/pack.json")
            self.assertEqual(result["pack_sha256"], reference["pack_sha256"])
            for name, digest in result["files"].items():
                self.assertEqual(hashlib.sha256((out / name).read_bytes()).hexdigest(), digest)
                self.assertEqual((out / name).read_bytes(), (out / "regenerated" / name).read_bytes())

    def test_bundled_data_fails_closed(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            data, out = root / "tables", root / "out"
            data.mkdir()
            for name in ("gen_texts.h", "gen_counts.h", "gen_far.bin", "generations_data.json"):
                shutil.copyfile(SOURCE / "ingame" / name, data / name)
            gen_script.bundled(out, data)
            far = data / "gen_far.bin"
            far.write_bytes(far.read_bytes()[:-1])
            with self.assertRaisesRegex(ValueError, "gen_far.bin"):
                gen_script.bundled(out, data)
            far.unlink()
            with self.assertRaises(FileNotFoundError):
                gen_script.bundled(out, data)


    def test_real_generator(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            path, pack, expected = fixture(root)
            routes = {i: [r[0] for r in gen_script.read_script(f"generations_ps{i}.txt")] for i in (1, 2)}
            replacements, report, _ = script_pack.load(path, routes)
            for (game, name), message in expected.items():
                pages = replacements[game, name].split("\f")
                self.assertGreater(len(pages), 1)
                self.assertEqual(" ".join(p[len("Tester\n") if game == 1 else 1:].replace("\n", " ") for p in pages), message)
            self.assertEqual(report["1"]["mapped_routes"], 1)
            self.assertEqual(report["2"]["mapped_routes"], 2)
            self.assertIn("unused", report["1"]["unused_export_ids"])
            with contextlib.redirect_stdout(io.StringIO()):
                receipt = gen_script.generate(root / "output", path)
                other = gen_script.generate(root / "again", path)
            self.assertEqual(receipt, other)
            self.assertEqual((root / "output/gen_texts.h").read_bytes(), (root / "again/gen_texts.h").read_bytes())
            labels = (root / "output/gen_counts.h").read_text()
            self.assertIn('GEN_SCRIPT_IMPORTED_1 1', labels)
            self.assertIn('GEN_SCRIPT_IMPORTED_2 1', labels)
            self.assertIn('gen_mark[48]', (root / "output/gen_texts.h").read_text())

    @unittest.skipUnless(shutil.which("gcc"), "host C compiler unavailable")
    def test_runtime_decoder(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            path, pack, expected = fixture(root)
            routes = {i: [r[0] for r in gen_script.read_script(f"generations_ps{i}.txt")] for i in (1, 2)}
            replacements, _, _ = script_pack.load(path, routes)
            with contextlib.redirect_stdout(io.StringIO()):
                gen_script.generate(root, path)
            c = root / "probe.c"
            c.write_text(r"""
#include <stdio.h>
#include "generations.h"
int main(void) {
    char text[PAGE_ROOM];
    for (int game=1; game<=3; game++) {
        int count = game == 1 ? TALKS_1 : game == 2 ? TALKS_2 : LINES_2;
        for (int i=0; i<count; i++) {
            int offset = game == 1 ? gen1_talks[i].text : game == 2 ? gen2_talks[i].text : gen2_lines[i].text;
            int flags = game == 1 ? gen1_talks[i].flags : game == 2 ? gen2_talks[i].flags : gen2_lines[i].flags;
            printf("%d %d %d ", game, i, flags);
            int more=1;
            for (int page=0; more; page++) {
                more=gen_page(offset, page, text);
                for (const unsigned char *p=(unsigned char *)text; *p; p++) printf("%02x", *p);
                if (more) printf("0c");
            }
            puts("");
        }
    }
    return 0;
}
""")
            executable = root / "probe"
            ingame = SOURCE / "ingame"
            subprocess.run(["gcc", "-O2", "-Wno-int-to-pointer-cast", "-ffunction-sections", "-Wl,--gc-sections",
                            "-I"+str(ingame), *script_pack.header_flags(root), str(c),
                            str(ingame / "generations.c"), "-o", str(executable)], check=True)
            results = subprocess.check_output([str(executable)], text=True).splitlines()
            received = [[], [], []]
            for line in results:
                game, index, flags, value = line.split(" ", 3)
                received[int(game)-1].append((int(flags), bytes.fromhex(value).decode("ascii")))
            for game in (1, 2):
                entries = gen_script.read_script(f"generations_ps{game}.txt")
                talks = sorted((r for r in entries if not r[0].startswith("TEXT ")), key=lambda r: "hint" in r[1])
                for (name, _, _), (flags, value) in zip(talks, received[game-1], strict=True):
                    expected = replacements[game, name]
                    self.assertEqual(bool(flags & 64), expected is None)
                    self.assertEqual(value, expected or "")
            for (name, _, _), (flags, value) in zip((r for r in entries if r[0].startswith("TEXT ")), received[2], strict=True):
                expected = replacements[2, name]
                self.assertEqual(bool(flags & 64), expected is None)
                self.assertEqual(value, expected or "")

    def test_people(self):
        """What the people in the towns say: conditions, pages, and the tighter packing."""
        texts = {"a": "Good morning; is this \"your\" cat?", "b": "He is not a cat!", "c": "word " * 60}
        entries = {"01A": {"question": True, "words": [
            {"when": "stage=0,2-4 with=M", "turns": [{"id": "a", "speaker": "Ann"}, {"id": "b", "speaker": "Myau"}]},
            {"when": "has=2D", "turns": None}, {"when": "", "turns": [{"id": "c", "speaker": "Ann"}]}]}}
        packed = script_pack.people_texts(1, entries, texts, "test")
        self.assertEqual(list(packed), [0x1A])
        head, *pages = packed[0x1A].split("\f")
        self.assertEqual(head, "?12S001DW02;30N2D;33;")
        self.assertEqual(pages[:2], ["Good morning; is this `your'\ncat?", "Myau: He is not a cat!"])
        self.assertEqual(len(pages), 5)
        self.assertEqual(list(script_pack.people_texts(2, {"0601/07": {"words": [{"when": "gone", "turns": [{"id": "b", "speaker": "Ann"}]}]}}, texts, "test")), [0x70601])
        for when in ("stage=5-3", "with=Q", "has=1000", "sometimes"):
            with self.assertRaises(ValueError):
                script_pack.people_condition(1, when, "test")
        pairs, codes = gen_script.pack_people(packed.values())
        self.assertEqual([gen_script.read_people(pairs, text) for text in codes], list(packed.values()))

    def test_fail_closed(self):
        for failure in ("hash", "missing", "unknown", "glyph", "duplicate", "speaker", "colon"):
            with self.subTest(failure=failure), tempfile.TemporaryDirectory() as directory:
                root = pathlib.Path(directory)
                path, pack, _ = fixture(root)
                game = pack["games"]["2"]
                route = next(k for k, v in game["mapping"].items() if v)
                if failure == "hash":
                    game["sha256"] = "0"*64
                elif failure == "missing":
                    del game["mapping"][route]
                elif failure == "unknown":
                    game["mapping"][route][0]["id"] = "not present"
                elif failure == "speaker":
                    game["mapping"][route][0]["speaker"] = 19
                else:
                    export = json.loads((root / game["source"]).read_text())
                    if failure == "glyph":
                        export["entries"][0]["text"] = "A smart quote: \u2019"
                    elif failure == "colon":
                        export["entries"][2]["text"] = "Unsupported: colon."
                    else:
                        export["entries"].append(export["entries"][0])
                    game["sha256"] = write(root / game["source"], export)
                write(path, pack)
                with self.assertRaises(ValueError):
                    gen_script.generate(root / "rejected", path)

    def test_trigger_validation(self):
        for bad in ("auto stage=1 stage=2", "auto stage=16", "auto stage=4-2",
                    "auto with=M,M", "auto world=3", 12, []):
            with self.subTest(bad=bad), tempfile.TemporaryDirectory() as directory:
                root = pathlib.Path(directory)
                path, pack, _ = fixture(root)
                game = pack["games"]["1"]
                route = next(k for k, v in game["mapping"].items() if v)
                game["conditions"] = {route: bad}
                write(path, pack)
                with self.assertRaises(ValueError):
                    gen_script.generate(root / "rejected", path)

    def test_one_title(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            path, pack, _ = fixture(root)
            del pack["games"]["2"]
            write(path, pack)
            with contextlib.redirect_stdout(io.StringIO()):
                report = gen_script.generate(root / "out", path)
            self.assertEqual(report["games"]["2"]["mode"], "adapted")
            self.assertIn('GEN_SCRIPT_IMPORTED_2 0', (root / "out/gen_counts.h").read_text())


def run(report, rom_path):
    """for run.py; needs no ROM"""
    result = unittest.TextTestRunner(stream=io.StringIO()).run(unittest.defaultTestLoader.loadTestsFromTestCase(Tests))
    for test, problem in result.failures + result.errors:
        report.check(False, f"{test}: {problem}")
    report.check(result.testsRun > 0, "tests were found")


if __name__ == "__main__":
    unittest.main()
