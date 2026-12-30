"""Run live assertions and save screenshots separately when no approved image set is available."""
import argparse
import hashlib
import importlib
from pathlib import Path
import sys
import time
import traceback
from psc import console
from psc.report import Report


class Capture(Report):
    def picture(self, image, name, areas=()):
        image.save(folder / (name + '.png'))
        return True


def main():
    global folder
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('rom', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('cases', nargs='+')
    cores = p.add_mutually_exclusive_group()
    cores.add_argument('--mgba')
    cores.add_argument('--portable')
    args = p.parse_args()
    if args.mgba:
        console.use_mgba(args.mgba)
    if args.portable:
        console.use_portable_version(args.portable)
    folder = args.output
    folder.mkdir(exist_ok=True, parents=True)
    for f in (args.rom, Path(console.core_path())):
        print(f.name, hashlib.sha256(f.read_bytes()).hexdigest())
    failed = False
    for case in args.cases:
        test = importlib.import_module('test_' + case)
        report = Capture('test_' + case, False, bool(args.portable), bool(args.mgba))
        start = time.monotonic()
        try:
            test.run(report, str(args.rom.resolve()))
        except Exception:
            report.failures.append(traceback.format_exc())
        if not report.passed:
            report.failures.append('No checks executed')
        failed |= bool(report.failures)
        print(case, report.passed, 'passed,', len(report.failures), 'failed,', round(time.monotonic()-start, 1), 's', flush=True)
        for failure in report.failures[:12]:
            print(failure, flush=True)
    return int(failed)


if __name__ == '__main__':
    sys.exit(main())
