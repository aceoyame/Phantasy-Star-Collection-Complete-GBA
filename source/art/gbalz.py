"""gbalz.py - the packed format of the GBA's BIOS (LZ77, type 10h).

The data is a header (10h, unpacked length in three bytes) and then blocks: a byte of eight flags, followed by eight things,
each either one byte (flag 0) or a match (flag 1): two bytes that say "copy 3 to 18 bytes from up to 4096 bytes before".
"""
import collections

SHORTEST, LONGEST, WINDOW = 3, 18, 4096


def _longest_matches(data, nearest):
    """For every place the longest earlier match as (length, distance)."""
    places = collections.defaultdict(list)                # where every group of three bytes has been seen
    matches = [(0, 0)] * len(data)
    for i in range(len(data) - SHORTEST + 1):
        key = bytes(data[i:i + SHORTEST])
        best_length = best_distance = 0
        for j in reversed(places[key]):
            if i - j > WINDOW:
                break
            if i - j < nearest:
                continue
            length = SHORTEST
            while length < LONGEST and i + length < len(data) and data[j + length] == data[i + length]:
                length += 1
            if length > best_length:
                best_length, best_distance = length, i - j
                if length == LONGEST:
                    break
        matches[i] = (best_length, best_distance)
        places[key].append(i)
    return matches


def lz77(data, for_vram=True):
    """Packs data as small as the format allows.

    for_vram: the BIOS writes video memory in pairs of bytes, therefore no match may be only one byte away.
    """
    matches = _longest_matches(data, nearest=2 if for_vram else 1)

    # The cheapest way from every place to the end: a single byte costs 9 bits, a match 17.
    cost = [0] * (len(data) + 1)
    step = [1] * len(data)
    for i in range(len(data) - 1, -1, -1):
        cost[i] = 9 + cost[i + 1]
        for length in range(SHORTEST, matches[i][0] + 1):
            if 17 + cost[i + length] < cost[i]:
                cost[i], step[i] = 17 + cost[i + length], length

    out = bytearray([0x10]) + len(data).to_bytes(3, "little")
    i = 0
    while i < len(data):
        flags = len(out)
        out.append(0)
        for bit in range(8):
            if i >= len(data):
                break
            if step[i] >= SHORTEST:
                distance = matches[i][1] - 1
                out[flags] |= 0x80 >> bit
                out += bytes([(step[i] - SHORTEST) << 4 | distance >> 8, distance & 255])
            else:
                out.append(data[i])
            i += step[i]
    out += bytes(-len(out) % 4)
    return bytes(out)


def unlz(packed):
    length = int.from_bytes(packed[1:4], "little")
    out, at = bytearray(), 4
    while len(out) < length:
        flags = packed[at]
        at += 1
        for bit in range(8):
            if len(out) >= length:
                break
            if flags & 0x80 >> bit:
                count, distance = (packed[at] >> 4) + SHORTEST, ((packed[at] & 15) << 8 | packed[at + 1]) + 1
                at += 2
                for _ in range(count):
                    out.append(out[-distance])
            else:
                out.append(packed[at])
                at += 1
    return bytes(out)
