"""The packed forms of the original: Nemesis (tiles), Enigma (tile maps) and Kosinski (anything else)."""

class Bits:
    def __init__(self, data, at):
        self.data, self.at, self.left, self.value = data, at, 0, 0
    def need(self, n):
        while self.left < n:
            self.value = (self.value << 8 | self.data[self.at]) & 0xFFFFFFFF
            self.at += 1; self.left += 8
    def peek(self, n):
        self.need(n); return self.value >> (self.left - n) & ((1 << n) - 1)
    def take(self, n):
        v = self.peek(n); self.left -= n; self.value &= (1 << self.left) - 1; return v

def nemesis(data, at):
    head = data[at] << 8 | data[at + 1]; at += 2
    rows, exclusive = (head & 0x7FFF) * 8, head >> 15
    codes, colour = {}, 0
    byte = data[at]; at += 1
    while byte != 0xFF:
        if byte & 0x80:
            colour = byte & 15; byte = data[at]; at += 1
        run, length = (byte >> 4 & 7) + 1, byte & 15
        codes[(length, data[at])] = (colour, run); at += 1
        byte = data[at]; at += 1
    bits, out, row, n, last = Bits(data, at), [], 0, 0, 0
    while len(out) < rows:
        if bits.peek(6) == 0x3F:
            bits.take(6); run = bits.take(3) + 1; colour = bits.take(4)
        else:
            length, code = 0, 0
            while (length, code) not in codes:
                code = code << 1 | bits.take(1); length += 1
                if length > 8: raise ValueError('bad code')
            colour, run = codes[(length, code)]
        for _ in range(run):
            row = row << 4 | colour; n += 1
            if n == 8:
                if exclusive: row ^= last
                out.append(row); last = row; row = n = 0
                if len(out) == rows: break
    return b''.join(r.to_bytes(4, 'big') for r in out)

def enigma(data, at, base):
    width, flags = data[at], data[at + 1]
    following = (data[at + 2] << 8 | data[at + 3]) + base & 0xFFFF
    common = (data[at + 4] << 8 | data[at + 5]) + base & 0xFFFF
    bits, out = Bits(data, at + 6), []
    def inline():
        v = base
        for k in range(4, -1, -1):
            if flags >> k & 1 and bits.take(1): v = v + (0x800 << k) if k != 4 else v | 0x8000
        return v + bits.take(width) & 0xFFFF
    while 1:
        if bits.take(1) == 0:
            if bits.take(1) == 0:
                for _ in range(bits.take(4) + 1): out.append(following); following = following + 1 & 0xFFFF
            else:
                out += [common] * (bits.take(4) + 1)
        else:
            kind = bits.take(2); n = bits.take(4)
            if kind == 3:
                if n == 15: return out
                for _ in range(n + 1): out.append(inline())
            else:
                v = inline()
                for _ in range(n + 1): out.append(v); v = v + (0, 1, -1)[kind] & 0xFFFF


def kosinski(data, at):
    out, bits, count = bytearray(), data[at] | data[at + 1] << 8, 16
    at += 2

    def take():
        nonlocal bits, count, at
        bit, bits, count = bits & 1, bits >> 1, count - 1
        if not count:
            bits, count, at = data[at] | data[at + 1] << 8, 16, at + 2
        return bit

    while 1:
        if take():
            out.append(data[at])
            at += 1
            continue
        if take():
            low, high = data[at], data[at + 1]
            at += 2
            back, length = (high << 5 & 0x1F00 | low) - 0x2000, (high & 7) + 2
            if length == 2:
                length = data[at] + 1
                at += 1
                if length == 1:
                    return bytes(out)
                if length == 2:
                    continue
        else:
            length = take() * 2
            length += take() + 2
            back = data[at] - 0x100
            at += 1
        for _ in range(length):
            out.append(out[back])
