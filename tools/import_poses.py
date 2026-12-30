"""Read the two PSIV enemy effects from a local R26 source archive or an updated R26 ROM."""
import hashlib
from pathlib import Path
import sys
import zipfile

SLOTS = {
    "fire": (0x1475028 + 0x4604C, 5120, "ec0f466ad651c399c2a57833f44ec53b63f48de2580c8f759408fcac66d8ab81"),
    "acid": (0x1475028 + 0x4784C, 5632, "163faa8782f1f35881b13ceaf818e05b77ef44ba0b8c12f049f446c2598d2326")
}


def read(path):
    result = {}
    for kind, (start, length, expected) in SLOTS.items():
        name = f"psiv_{kind}.4bpp"
        if path.is_dir():
            data = (path / name).read_bytes()
        elif zipfile.is_zipfile(path):
            with zipfile.ZipFile(path) as archive:
                choices = [f for f in archive.infolist() if Path(f.filename).name == name and f.file_size == length]
                if len(choices) != 1:
                    raise ValueError(f"Need one copy of {name} in {path}")
                data = archive.read(choices[0])
        else:
            with path.open("rb") as image:
                image.seek(start)
                data = image.read(length)
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError(f"{name} doesn't match R26. Use the source ZIP or an R26 ROM with the breath fix.")
        result[name] = data
    return result


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit("Usage: python3 tools/import_poses.py R26_SOURCE.zip|R26.gba|FOLDER")
    out = Path(__file__).resolve().parents[1] / 'source' / 'repairs'
    for filename, data in read(Path(sys.argv[1])).items():
        dest = out / filename
        if dest.exists() and dest.read_bytes() != data:
            sys.exit(f"Refusing to replace {dest}")
        if not dest.exists():
            dest.write_bytes(data)
        print('Verified', filename)
