"""tile_packing.py - the packed tiles of the English version of Phantasy Star I (the format comes from Phantasy Star Gaiden).

A block: number of tiles (16 bits), then for each tile one byte with two bits for each of the four bit planes, the first plane on top:

    00  eight times 00
    01  eight times FF
    10  a method byte follows: 00-02 the same as this plane before, 10-12 the same inverted; anything else is a mask: where its bits
        are 1 (the first line is bit 7) a common byte stands, which follows, and then come the bytes of the other lines
    11  eight bytes
(The game knows two more methods, 20-22 and 40-42; they are read here, but not written.)
"""
LINES, PLANES = 8, 4


def unpack_tile(data, at):
    kinds, planes = data[at], []
    at += 1
    for number in range(PLANES):
        kind = kinds >> (6 - 2 * number) & 3
        if kind == 0:
            planes.append(bytes(LINES))
        elif kind == 1:
            planes.append(b"\xFF" * LINES)
        elif kind == 3:
            planes.append(bytes(data[at:at + LINES]))
            at += LINES
        else:
            method = data[at]
            at += 1
            if method & 0x0F < 3 and method >> 4 in (0, 1, 2, 4):
                other = planes[method & 3]
                if method & 0x50:
                    other = bytes(byte ^ 0xFF for byte in other)
                mask = 0xFF
                if method & 0x60:                               # only some lines are the same
                    mask = data[at]
                    at += 1
            else:
                mask, other = method, bytes([data[at]]) * LINES
                at += 1
            plane = bytearray(other)
            for line in range(LINES):
                if not mask >> (7 - line) & 1:
                    plane[line] = data[at]
                    at += 1
            planes.append(bytes(plane))
    return planes, at


def unpack(data, at=0):
    """Returns the tiles, each a list of four planes of eight bytes, and the place behind the block."""
    count, at = data[at] | data[at + 1] << 8, at + 2
    tiles = []
    for _ in range(count):
        planes, at = unpack_tile(data, at)
        tiles.append(planes)
    return tiles, at


def pack_plane(plane, before):
    """The shortest way: (two bits, bytes)."""
    if plane == bytes(LINES):
        return 0, b""
    if plane == b"\xFF" * LINES:
        return 1, b""
    for number, other in enumerate(before):
        if plane == other:
            return 2, bytes([number])
        if plane == bytes(byte ^ 0xFF for byte in other):
            return 2, bytes([0x10 | number])
    common = max(set(plane), key=plane.count)
    mask = sum(0x80 >> line for line in range(LINES) if plane[line] == common)
    if plane.count(common) < 3 or (mask & 0x0F < 3 and mask >> 4 in (0, 1, 2, 4)):      # no gain, or the mask would mean something else
        return 3, bytes(plane)
    return 2, bytes([mask, common]) + bytes(byte for byte in plane if byte != common)


def pack(tiles):
    data = bytearray((len(tiles) & 0xFF, len(tiles) >> 8))
    for planes in tiles:
        parts = [pack_plane(plane, planes[:number]) for number, plane in enumerate(planes)]
        data.append(sum(kind << (6 - 2 * number) for number, (kind, _) in enumerate(parts)))
        for _, part in parts:
            data += part
    return bytes(data)
