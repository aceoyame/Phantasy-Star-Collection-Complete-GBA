import hashlib
import tempfile
import unittest
from pathlib import Path
import zipfile
import zlib
from verify_roms import identify

class Verification(unittest.TestCase):
    def test_match_wrong_and_zip(self):
        good=b"test data"
        row={"id":"test","bytes":len(good),"sha256":hashlib.sha256(good).hexdigest(),"crc32":f"{zlib.crc32(good):08X}"}
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)
            self.assertEqual(identify(p,{"inputs":[row]})["missing"],["test"])
            (p/"renamed.dat").write_bytes(good)
            (p/"bad.dat").write_bytes(b"bad  data")
            with zipfile.ZipFile(p/"inputs.zip","w") as z:
                z.writestr("nested/dump.bin",good)
            answer=identify(p,{"inputs":[row]})
            self.assertEqual(len(answer["found"]["test"]),2)
            self.assertEqual(answer["missing"],[])
            self.assertEqual(len(answer["unrecognized_same_size"]),1)
            self.assertEqual(answer["errors"],[])
if __name__=="__main__":unittest.main()
