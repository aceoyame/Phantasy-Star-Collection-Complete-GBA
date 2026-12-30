"""Synthetic availability marker, branch bounds and index-stable dispatch data."""
import struct
import sys
from pathlib import Path
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"source"))
from gba_extra_selection import gate_code, apply, HOOK, TABLE, CAVE, CAVE_END, ROM_BASE
from portable.input_selection import adventure_mask, TA_DIR, COLLECTION_SIZE
from rompatch import Rom, PatchError

def fixture():
    data=bytearray(COLLECTION_SIZE)
    data[HOOK-ROM_BASE:HOOK-ROM_BASE+4]=bytes.fromhex("1a494868")
    for i in range(8):
        struct.pack_into("<I",data,TA_DIR+16*i,ROM_BASE+0x5630+i*4)
        table=0x10000+256*i
        struct.pack_into("<I",data,TA_DIR+16*i+4,ROM_BASE+table)
        struct.pack_into("<64I",data,table,*([ROM_BASE+0x20000]*64))
    return data

class Gate(unittest.TestCase):
    def test_every_mask(self):
        for mask in range(256):
            code=gate_code(mask)
            self.assertEqual(struct.unpack_from("<I",code,32)[0],mask<<2|3)
            self.assertEqual(code[36:],b"PTA1"+bytes([mask,mask^255]))
    def test_selection_and_stable_pointers(self):
        data=fixture()
        for mask in (0,0x84,0xff):
            rom=Rom(data,"MAINLINE")
            apply(rom,mask)
            self.assertEqual(adventure_mask(rom.data),mask)
            for i in range(8):
                at=TA_DIR+16*i
                self.assertEqual(rom.data[at+4:at+16],data[at+4:at+16])
                if mask&(1<<i):self.assertEqual(rom.data[at:at+4],data[at:at+4])
            if mask!=255:
                with self.assertRaises(ValueError):adventure_mask(rom.data,"all")
                rom.data[CAVE-ROM_BASE+41]^=1
                with self.assertRaises(ValueError):adventure_mask(rom.data)
    def test_refuse_wrong_hook_and_cave(self):
        for at in (HOOK,CAVE):
            data=fixture();data[at-ROM_BASE]^=1
            with self.assertRaises(PatchError):apply(Rom(data,"MAINLINE"),0)
if __name__=="__main__":unittest.main()
