#!/usr/bin/env python3
"""Identify locally supplied files using full SHA-256, CRC-32 and length.
No downloads, ROM patching or file copying. Unknown filenames are okay."""
import argparse
import hashlib
import json
from pathlib import Path
import zlib
import zipfile

def identify(directory, manifest):
    rows = manifest["inputs"]
    by_size = {}
    for row in rows:
        by_size.setdefault(row["bytes"], []).append(row)
    for name, row in manifest.get("collection_controls", {}).items():
        by_size.setdefault(row["bytes"], []).append(dict(row, id="control_" + name.lower(), filename=row["file"]))
    matches, rejected, errors = {}, [], []
    def inspect(label, size, raw):
        sha, crc, count = hashlib.sha256(), 0, 0
        while chunk := raw.read(1024 * 1024):
            count += len(chunk)
            if count > size:
                raise ValueError("input exceeded declared size")
            sha.update(chunk)
            crc = zlib.crc32(chunk, crc)
        if count != size:
            raise ValueError("input length changed during verification")
        digest, crc = sha.hexdigest(), f"{crc:08X}"
        row = next((r for r in by_size[size] if r["sha256"] == digest and r["crc32"] == crc), None)
        if row:
            matches.setdefault(row["id"], []).append(label)
        else:
            rejected.append({"file":label,"bytes":size,"sha256":digest,"crc32":crc})
    for path in sorted(directory.rglob("*")):
        if path.is_symlink() or not path.is_file():
            continue
        label = str(path.relative_to(directory))
        try:
            if path.suffix.lower() == ".zip":
                # Inspect matching-size members without extracting or trusting names.
                with zipfile.ZipFile(path) as bundle:
                    for member in bundle.infolist():
                        if member.is_dir() or member.file_size not in by_size:
                            continue
                        with bundle.open(member) as raw:
                            inspect(label + "::" + member.filename, member.file_size, raw)
                continue
            size = path.stat().st_size
            if size in by_size:
                with path.open("rb") as raw:
                    inspect(label, size, raw)
        except (OSError, ValueError, RuntimeError, zipfile.BadZipFile) as exc:
            errors.append({"file":label,"error":str(exc)})
    return {"found":matches,"missing":[r["id"] for r in rows if r["id"] not in matches],"unrecognized_same_size":rejected,"errors":errors}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path)
    parser.add_argument("--strict",action="store_true",help="require all five verified reference inputs")
    parser.add_argument("--report",type=Path)
    args=parser.parse_args()
    if not args.directory.is_dir():
        parser.error("input directory does not exist")
    manifest=json.loads(Path(__file__).with_name("rom-inputs.json").read_text())
    report=identify(args.directory,manifest)
    output=json.dumps(report,indent=2)+"\n"
    print(output,end="")
    if args.report:
        args.report.write_text(output)
    return int(bool(report["errors"] or (args.strict and report["missing"])))

if __name__=="__main__":
    raise SystemExit(main())
