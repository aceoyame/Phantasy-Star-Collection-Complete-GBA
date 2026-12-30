"""IV-16: isolated dwell for the two supplied short three-record effects.

The existing sprite bytes, palette, hit logic, sound and placement are unchanged.
Six frames per existing record is a readability choice, not original timing.
"""
from rompatch import PatchError, words

DRAW, FRAME, ART = 0x088A6358, 0x088A38B0, 0x09475028
# Unused byte inside existing reserved pose block, immediately before its
# seven acid timing entries and the isolated Flash hold.
HOLD = 0x4784C + 6144 - 9
RECORDS = {
    68: ("9e00030101d52c442b00",158,(
        "a40001018403000012172000","a5000101840300001a172000","a60002018403000028172000")),
    70: ("a300030101d52d452b00",163,(
        "a90001018403000012172000","aa000101840300001a172000","ab0002018403000028172000")),
}
def apply(rom):
    if rom.read(ART+HOLD,9) != b"\x00"+b"\x04"*7+b"\x06" or rom.read(ART+0x384,1) != b"\x01":
        raise PatchError("unexpected timing storage")
    # Validate all records before writing any data.
    for draw,(descriptor,start,records) in RECORDS.items():
        if rom.read(DRAW+draw*10,10) != bytes.fromhex(descriptor):
            raise PatchError("unexpected drawing descriptor")
        for i,record in enumerate(records,start):
            if rom.read(FRAME+i*12,12) != bytes.fromhex(record):
                raise PatchError("unexpected frame record")
    rom.replace(ART+HOLD,b"\x00",b"\x06")
    for _,start,records in RECORDS.values():
        for i in range(start,start+len(records)):
            rom.replace(FRAME+i*12+4,words(0x384),words(HOLD))
