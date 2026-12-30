#!/usr/bin/env python3
"""Runs the tests of the collection.

    python3 run.py ROM ...                 all tests on these ROMs
    python3 run.py ROM ... -t debug        only tests with "debug" in their name
    python3 run.py ROM ... --accept        the pictures and data of this run become the expected ones
    python3 run.py ROM --portable CORE     the portable version instead of an emulator, with the tests that it can do;
                                           CORE is phantasy_star_libretro.so from source/portable/build_portable.py

    python3 run.py ROM --mgba LIBRARY      mGBA instead of VBA-M; pictures are kept in results/mgba and not compared, because the
                                           colours are others; memory is
    python3 run.py ROM --noise NUMBER      random bytes in the memory at power-on, as on a real GBA; an emulator begins with zeros

A test is a file test_NAME.py with a function run(report, rom_path).  See README.md in this folder.
"""
import argparse
import glob
import importlib
import os
import sys
import time
import traceback

MOST_SHOWN = 200
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from psc.console import use_mgba, use_noise, use_portable_version                     # noqa: E402
from psc.report import Report                                    # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("roms", nargs="+", metavar="ROM")
    parser.add_argument("-t", "--test", action="append", help="the test with this name, or those with this text in their names; can be given more than once")
    parser.add_argument("--accept", action="store_true", help="keep the pictures and data of this run as the expected ones")
    parser.add_argument("--portable", metavar="CORE", help="test the portable version")
    parser.add_argument("--mgba", metavar="LIBRARY", help="use mGBA (emulator/mgba/probe.so)")
    parser.add_argument("--noise", metavar="NUMBER", type=int, help="random bytes in the memory when the console is switched on")
    args = parser.parse_args()

    if args.portable:
        use_portable_version(args.portable)
    if args.mgba:
        use_mgba(args.mgba)
    if args.noise is not None:
        use_noise(args.noise)
    names = sorted(os.path.basename(path)[:-3] for path in glob.glob(os.path.join(HERE, "test_*.py")))
    names = [name for name in names if not args.test or any(name == "test_" + text or "test_" + text not in names and text in name
                                                            for text in args.test)]
    failed = 0
    for rom_path in args.roms:
        print(os.path.basename(rom_path))
        for name in names:
            test = importlib.import_module(name)
            only_portable = getattr(test, "ONLY_PORTABLE", False)
            if not (only_portable or getattr(test, "PORTABLE", False)) if args.portable else only_portable:
                continue
            report, start = Report(name, args.accept, bool(args.portable), bool(args.mgba)), time.time()
            try:
                test.run(report, os.path.abspath(rom_path))
            except Exception:                                    # a crash is a failure too, and the other tests go on
                report.failures.append(traceback.format_exc().strip())
            report.finish()
            failed += bool(report.failures)
            result = "FAIL" if report.failures else "pass"
            print(f"  {result}  {name[5:]:28} {report.passed:5} checks {time.time() - start:6.1f} s")
            for failure in report.failures[:MOST_SHOWN]:
                print("        " + failure.replace("\n", "\n        "))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
