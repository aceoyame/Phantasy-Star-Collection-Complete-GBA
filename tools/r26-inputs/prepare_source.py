#!/usr/bin/env python3
"""Verify an owner-supplied ASTRA2 source archive, apply the R26 maintenance
patches, and prepare a separate source checkout. No ROMs are handled."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil
import stat
import subprocess
import tempfile
import zipfile

SOURCE_SHA = "102664c14d63e50078390ea6dc689f9a16162a4e25b927f9bca73b1c333a9660"
ROOT = Path(__file__).resolve().parents[2]
CHECKPOINT = ROOT / "checkpoints/r26-astra2"
EXPERIMENT = ROOT / "experiments/generations"

def digest(path):
    h=hashlib.sha256()
    with path.open("rb") as raw:
        for chunk in iter(lambda:raw.read(1024*1024),b""):
            h.update(chunk)
    return h.hexdigest()

def apply(work, patch):
    for check in ("--check", None):
        subprocess.run(["git","apply", *([check] if check else []), str(patch)],
                       cwd=work, check=True)

def prepare(archive, out, generations=False):
    if digest(archive)!=SOURCE_SHA:
        raise ValueError("source archive is not the verified ASTRA2 input")
    if out.exists():
        raise ValueError("output must not exist")
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent,prefix=".r26-") as tmp:
        work=Path(tmp)/"tree"
        work.mkdir()
        with zipfile.ZipFile(archive) as bundle:
            seen=set()
            for info in bundle.infolist():
                name=PurePosixPath(info.filename)
                if name.parts[:1] not in (("source",),("desktop_overlay",),("manifest.json",)):
                    continue
                if name.is_absolute() or ".." in name.parts or "\\" in info.filename or stat.S_ISLNK(info.external_attr>>16):
                    raise ValueError("unsafe source archive path")
                if info.is_dir():
                    continue
                if name in seen: raise ValueError("duplicate source archive member")
                seen.add(name)
                target=work.joinpath(*name.parts)
                target.parent.mkdir(parents=True,exist_ok=True)
                with bundle.open(info) as raw, target.open("xb") as dst:
                    shutil.copyfileobj(raw,dst)
        for name in ("pass2-cumulative.patch","pass3-recovered.patch"):
            apply(work,CHECKPOINT/name)
        expected=json.loads((CHECKPOINT/"source-tree-sha256.json").read_text())
        for name, sha in expected.items():
            if digest(work/name)!=sha: raise ValueError("checkpoint mismatch: "+name)
        apply(work,CHECKPOINT/"partial-inputs.patch")
        apply(work,CHECKPOINT/"gba-extra-selection.patch")
        shutil.copytree(CHECKPOINT/"audit",work/"audit",dirs_exist_ok=True)
        if generations:
            for name in ("generations.patch","phase2.patch","phase3.patch"):
                apply(work,EXPERIMENT/name)
            for name in ("generations_fixture.c","run_generations.sh"):
                shutil.copyfile(EXPERIMENT/name,work/"audit"/name)
        # Do not copy the owner's ROM inputs into the source checkout.
        work.rename(out)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("source_archive",type=Path)
    ap.add_argument("output",type=Path)
    ap.add_argument("--generations",action="store_true")
    a=ap.parse_args()
    try: prepare(a.source_archive.resolve(),a.output.resolve(),a.generations)
    except (OSError,ValueError,subprocess.CalledProcessError) as exc: ap.error(str(exc))
    print("Source prepared:",a.output)

if __name__=="__main__": main()
