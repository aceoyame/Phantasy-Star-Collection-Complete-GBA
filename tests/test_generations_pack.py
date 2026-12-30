"""Script: Generations with a pack: every scene, talk, quest and event (verify_generations.py), if this ROM was built with one."""
import os

import verify_generations

PORTABLE = True                               # the portable version can do this, too


def run(report, rom_path):
    if not os.path.exists(verify_generations.PACK) or "verbatim" not in os.path.basename(rom_path):
        return
    for number, name, _, problems, _ in verify_generations.check(rom_path):
        report.check(not problems, f"{number} {name}: {'; '.join(map(str, problems))}")
