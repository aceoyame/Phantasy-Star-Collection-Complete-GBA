"""Make or apply BPS patches. Python 3, no third-party modules. Never replace a file."""
import argparse
import hashlib
import struct
import zlib
from pathlib import Path


def number(value):
    result = bytearray()
    while value >= 128:
        result.append(value & 127)
        value = (value >> 7) - 1
    result.append(128 | value)
    return result


def make(source, target):
    """Use SourceRead and TargetRead. Coalesce short runs between edits."""
    patch = bytearray(b'BPS1') + number(len(source)) + number(len(target)) + number(0)
    pos = 0
    while pos < len(target):
        start = pos
        while pos + 4096 <= len(target) and target[pos:pos+4096] == source[pos:pos+4096]:
            pos += 4096
        while pos < min(len(source), len(target)) and target[pos] == source[pos]:
            pos += 1
        if pos > start:
            patch += number((pos - start - 1) * 4)
        if pos == len(target):
            break
        start = pos
        while pos < len(target):
            if pos >= len(source):
                pos = len(target)
                break
            if source[pos] == target[pos] and source[pos:pos+6] == target[pos:pos+6]:
                break
            pos += 1
        patch += number((pos - start - 1) * 4 + 1)
        patch += target[start:pos]
    patch += struct.pack('<II', zlib.crc32(source), zlib.crc32(target))
    patch += struct.pack('<I', zlib.crc32(patch))
    return patch


def apply(source, patch):
    def require(ok, why):
        if not ok:
            raise ValueError(why)

    require(len(patch) >= 19 and patch[:4] == b'BPS1', 'Not a BPS patch')
    sc, tc, pc = struct.unpack_from('<III', patch, len(patch)-12)
    require(zlib.crc32(patch[:-4]) == pc, 'Patch CRC mismatch')
    require(zlib.crc32(source) == sc, 'Wrong base ROM. Expected CRC32 %08X' % sc)
    pos, end = 4, len(patch)-12

    def read():
        nonlocal pos
        value, shift = 0, 1
        while True:
            require(pos < end and shift <= 1 << 49, 'Invalid BPS number')
            b = patch[pos]
            pos += 1
            value += (b & 127) * shift
            if b & 128:
                return value
            shift <<= 7
            value += shift

    require(read() == len(source), 'Wrong base size')
    size, metadata = read(), read()
    require(size <= 32 * 1024**2, 'Output exceeds GBA limit')
    pos += metadata
    out, offsets = bytearray(), [0, 0]
    while pos < end:
        cmd = read()
        kind, count = cmd & 3, (cmd >> 2) + 1
        require(len(out) + count <= size, 'Output overrun')
        if kind == 0:
            require(len(out) + count <= len(source), 'Source overrun')
            out += source[len(out):len(out)+count]
        elif kind == 1:
            require(pos + count <= end, 'Truncated literal')
            out += patch[pos:pos+count]
            pos += count
        else:
            delta = read()
            at = offsets[kind-2] + (delta >> 1) * (-1 if delta & 1 else 1)
            offsets[kind-2] = at + count
            data = source if kind == 2 else out
            require(0 <= at < len(data) and (kind == 3 or at + count <= len(data)), 'Bad copy offset')
            while count:
                n = min(count, len(data)-at)
                out += data[at:at+n]
                count -= n
                at += n
    require(pos == end and len(out) == size and zlib.crc32(out) == tc, 'Target size or CRC mismatch')
    return out


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['make', 'apply'])
    parser.add_argument('base', type=Path)
    parser.add_argument('input', type=Path, help='target ROM for make, BPS patch for apply')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    try:
        base, data = args.base.read_bytes(), args.input.read_bytes()
        result = (apply if args.action == 'apply' else make)(base, data)
        if args.action == 'make' and apply(base, result) != data:
            raise ValueError('BPS self-test failed')
        with args.output.open('xb') as dest:
            dest.write(result)
        print(hashlib.sha256(result).hexdigest(), args.output)
    except (OSError, ValueError) as error:
        parser.error(str(error))
