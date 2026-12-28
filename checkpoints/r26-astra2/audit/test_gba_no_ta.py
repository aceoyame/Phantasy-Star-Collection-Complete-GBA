import sys,os
from pathlib import Path
sys.path[:0]=['tools','tests','tools/effects']
if os.environ.get("GATE_CORE","mgba")=="mgba":
 import run_mgba_test
from psc import games
rom,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
c=games.Console(rom)
c.run(400);c.press('START',10,200)
for _ in range(4):c.press('DOWN',6,60)
c.press('A',6,200)
assert c.word(0x02000004)==0
for _ in range(2):c.press('DOWN',6,40)
before=c.read(0x0203ff00,20)
for row in range(2,10):
 if row>2:c.press('DOWN',6,40)
 assert c.word(0x02000004)==row
 for key in ['A','START']:
  c.press(key,6,40)
  assert c.word(0x02000004)==row
  assert c.read(0x0203ff00,20)==before
c.screen().save(out/'all_ta_blocked.png')
# Wrap nine -> zero and launch the remaining Adventure.
c.press('DOWN',6,40)
assert c.word(0x02000004)==0
c.press('A',6,180)
c.screen().save(out/'adventure.png')
assert c.word(0x0203ff0c)==0
assert c.word(0x0203ff00)!=int.from_bytes(before[:4],'little')
print(rom.name,os.environ.get("GATE_CORE","mgba"),"PASS 16 disabled confirmations, wrap, valid Adventure dispatch")
