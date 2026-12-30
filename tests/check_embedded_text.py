"""Read back dialogue from an R26 ROM using the existing independent decoders."""
import sys
from pathlib import Path
import verify_generations as vg
import test_people as towns


def check(path):
    rom = path.read_bytes()
    headers = vg.header_dir(path)
    entries, source = vg.entries_of(headers)
    errors = vg.words_in_rom(rom, source, entries)
    loaded = towns.load()
    people = {**loaded[1, 'texts'], **loaded[2, 'texts']}
    errors += towns.words_in_rom(rom, people, headers)
    if errors:
        raise ValueError(f"{path.name}: {len(errors)} mismatches, first {errors[0]}")
    print(path.name, sum(map(len, entries.values())), 'dialogue entries and', len(people), 'town entries matched')


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit("Give one or more private build paths")
    for arg in sys.argv[1:]:
        check(Path(arg))
