"""Tests use fabricated byte buffers; no game-content generation."""
import contextlib
import hashlib
import io
import json
import pathlib
import struct
import sys
import tempfile
import unittest
import zlib
from unittest.mock import patch

root = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "source/portable"))
import input_selection as m
import build_portable as b
import programs as p

def ptr(buf, i, value):
    struct.pack_into("<I", buf, i, value)

def table(buf, i, missing=False):
    at = 0x10000 + i * 0x100
    ptr(buf, m.TA_DIR + 16 * i + 4, m.BASE + at)
    for piece in range(64):
        ptr(buf, at + piece * 4, m.BASE + 0x20000 + (piece & 1))
    if missing:
        ptr(buf, at, 0xffffffff)

class Selection(unittest.TestCase):
    def setUp(self):
        self.buf = bytearray(m.COLLECTION_SIZE)

    def test_every_mask(self):
        for mask in range(256):
            for i in range(8):
                table(self.buf,i) if mask & (1 << i) else ptr(self.buf,m.TA_DIR+16*i+4,0)
            self.assertEqual(m.adventure_mask(self.buf),mask)

    def test_absent_and_corrupt(self):
        table(self.buf, 0, True)
        table(self.buf, 1)
        self.assertEqual(m.adventure_mask(self.buf), 2)
        with self.assertRaises(ValueError):
            m.adventure_mask(self.buf,"all")
        ptr(self.buf, 0x10100, m.BASE - 4)
        with self.assertRaises(ValueError):
            m.adventure_mask(self.buf)
        self.assertEqual(m.adventure_mask(self.buf,"none"),0)
        with self.assertRaises(ValueError):
            m.adventure_mask(self.buf[:-1],"none")

    def test_driver_uses_first_available_and_no_data_for_absent(self):
        with tempfile.TemporaryDirectory() as d, patch.object(b, "cartridge_image", return_value=b"8"), patch.object(b,"adventure_image",side_effect=lambda rom,n: bytes([n])) as image, patch.object(b,"library_routines",return_value=[]), patch.object(b,"sound_driver",side_effect=lambda value,*args:value):
            tasks=list(b.translations(b"",[],d,0x84))
            self.assertEqual([t[1] for t in tasks][3:],["kinds","adventure_driver","nei"])
            self.assertEqual(tasks[4][2],b"\x02")
            self.assertEqual([x.args[1] for x in image.call_args_list],[2,7])
            image.reset_mock()
            self.assertEqual(len(list(b.translations(b"",[],d,0))),3)
            image.assert_not_called()

    def test_original_identity(self):
        a=b"1"*0xc0000
        bdata=b"2"*0xc0000
        fake=p.Original("synthetic","synthetic",zlib.crc32(a),(0,0))
        with tempfile.TemporaryDirectory() as d, patch.object(p,"ORIGINALS",[fake]), patch.object(p,"ORIGINAL_SHA256",{"synthetic":hashlib.sha256(a).hexdigest()}):
            d=pathlib.Path(d)
            (d/"wrong.bin").write_bytes(bdata)
            self.assertEqual(p.find_originals(d),[])
            (d/"any-name.dat").write_bytes(a)
            result=p.find_originals(d)
            self.assertEqual(result,[(fake,a)])

    def test_generated_header(self):
        with tempfile.TemporaryDirectory() as d:
            b.write_originals([],d,0x40,0x12345678)
            header=(pathlib.Path(d)/"originals.h").read_text()
            self.assertIn("PSC_TA_MASK 0x40",header)
            self.assertIn("PSC_COLLECTION_CRC32 0x12345678u",header)

    def test_plan_only_never_generates(self):
        with tempfile.TemporaryDirectory() as d:
            d=pathlib.Path(d)
            table(self.buf,2)
            image=d/"synthetic.gba"
            image.write_bytes(self.buf)
            args=["build_portable.py",str(image),str(d/"out"),"--plan-only"]
            with patch.object(sys,"argv",args), patch.object(b,"make_c_files") as generate, contextlib.redirect_stdout(io.StringIO()):
                b.main()
                generate.assert_not_called()
            report=json.loads((d/"out/input-report.json").read_text())
            self.assertEqual(report["text_adventure_mask"],4)
            self.assertEqual(report["status"],"planned")

if __name__ == "__main__":
    unittest.main(verbosity=2)
