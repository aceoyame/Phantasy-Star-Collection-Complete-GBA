#!/usr/bin/env python3
"""Reproduce the exact standalone test image from two locally supplied files.

The known parent already contains the DS-specific guest patches and the corrected
scene backup. A general GBA ROM is NOT a substitute. This tool downloads nothing.
"""
import argparse
import hashlib
from pathlib import Path
import struct

BOOT_AREA = 0x40000
PARENT_SHA = "5b681584a33f9bfbf4cc1b2e1ce5e1fb39079925042501a503a711ca5e8d8904"
# Original extensively tested build, followed by the fresh source rebuild
# (same PS1 rendering and save/cold-reload; additional regressions separate).
BOOT_RESULTS = {
    "b1f92289929d3cfffb1b521eb5ec86c2b492ea32b7bd7928361d7ba6c1ed8d1a":
        "f0127536d0b4138cb515cd3592bfa3d7ce59b5051e6fbc7816bb35ea62886b4c",
    "412c01165ad70f873b2964d5bb0531aab335b2e30bb18c95eb2030b2316e37c3":
        "e6afbc7eb80331c950285d72e3160e146a4a7476b667c0f79c07e841cb430733",
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def crc16(data):
    crc = 0xffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xa001 if crc & 1 else 0)
    return crc


def assemble(parent, bootstrap):
    if len(parent) != 0x4000000 or sha(parent) != PARENT_SHA:
        raise ValueError("Expected the verified standalone parent, not a generic GBA ROM.")
    expected = BOOT_RESULTS.get(sha(bootstrap))
    if len(bootstrap) > BOOT_AREA or expected is None:
        raise ValueError("Unexpected standalone bootstrap; do not combine unverified builds.")
    image = bytearray(parent)
    image[:BOOT_AREA] = bootstrap.ljust(BOOT_AREA, b'\xff')
    # Keep the parent identity, advertised capacity and used image size.
    image[:0x18] = parent[:0x18]
    image[0x80:0x84] = parent[0x80:0x84]
    struct.pack_into('<H', image, 0x15e, crc16(image[:0x15e]))
    # Only the verified copied ARM post-indexed byte load is redirected
    # to the reserved translator slot. Do not patch standalone GBA builds.
    at = BOOT_AREA + 0x46e0
    if image[at:at+24].hex() != '0110d2e40210c3e401c05ce2fbffff1a04f01fe5ec430008':
        raise ValueError('Unexpected guest routine; no image written.')
    struct.pack_into('<I', image, at, 0xe7f3feff)
    if image[BOOT_AREA:at] != parent[BOOT_AREA:at] or image[at+4:] != parent[at+4:]:
        raise ValueError('Unexpected change outside the guest patch.')
    if sha(image) != expected:
        raise ValueError('Output checksum mismatch.')
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('parent', type=Path)
    parser.add_argument('bootstrap', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    image = assemble(args.parent.read_bytes(), args.bootstrap.read_bytes())
    # Never overwrite the provided parent or an existing output.
    with args.output.open('xb') as f:
        f.write(image)
    print(sha(image), len(image))


if __name__ == '__main__':
    main()
