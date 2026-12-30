#!/usr/bin/env python3
"""The tests of the collection in the DS program.

    python3 run.py PROGRAM ROM                 what only the DS program has (check_ds.py)
    python3 run.py PROGRAM ROM -t NAME ...     tests/run.py with these tests, in the DS program instead of a GBA

PROGRAM is phantasy_star.nds; arm9.elf of the same build lies beside it.  build.sh has to have run before.  All of this is slow: about 80 pictures
in a second.  Pictures are not compared, because the colours are a little different; memory is.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import ds_kit                                              # noqa: E402


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    program, rom, *others = sys.argv[1:]
    ds_kit.use(program)
    if not others:
        import check_ds
        return check_ds.main(program, rom)
    import importlib.util
    spec = importlib.util.spec_from_file_location("collection_run", os.path.join(os.path.dirname(HERE), "run.py"))
    runner = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(runner)
    sys.argv = ["run.py", rom, "--mgba", ds_kit.program, *others]
    return runner.main()


if __name__ == "__main__":
    sys.exit(main())
