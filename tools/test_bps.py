"""Run directly with Python 3. No ROMs required."""
import struct
import unittest
import zlib
import bps


class TestBPS(unittest.TestCase):
    def test_lengths(self):
        for n in (0, 1, 127, 128, 4096, 16512):
            base = b'R' * n
            for target in (base, b'', base + b'26', b'P' * n):
                self.assertEqual(bps.apply(base, bps.make(base, target)), target)

    def test_copies(self):
        # SourceRead A, literal x, SourceCopy CD then AB, overlapping TargetCopy ABAB
        base, target = b'ABCD', b'AxCDABABAB'
        patch = b'BPS1' + bytes.fromhex('84 8a 81 00 80 81 78 86 84 86 89 8f 88')
        patch += struct.pack('<II', zlib.crc32(base), zlib.crc32(target))
        patch += struct.pack('<I', zlib.crc32(patch))
        self.assertEqual(bps.apply(base, patch), target)

    def test_invalid(self):
        patch = bps.make(b'base', b'output')
        with self.assertRaises(ValueError):
            bps.apply(b'xxxx', patch)
        for i in range(len(patch)):
            broken = patch.copy()
            broken[i] ^= 1
            with self.assertRaises(ValueError):
                bps.apply(b'base', broken)


if __name__ == '__main__':
    unittest.main()
