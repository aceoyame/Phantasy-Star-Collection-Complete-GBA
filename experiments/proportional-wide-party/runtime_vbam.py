import sys,hashlib,json
from pathlib import Path
sys.path[:0]=['tools','tests','tools/effects']
from psc import games
p,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
g=games.PhantasyStar4.at_field(p);c=g.console
g.open_menu(row=4);c.press('A',4,120)
c.press('UP',4,20);c.press('A',4,60)
for _ in range(4):c.press('DOWN',4,20)
c.press('A',4,90)
assert list(g.ram(0xf40a,5))==[0,1,2,255,255]
c.press('B',4,80);c.press('DOWN',4,20);c.press('A',4,90);c.press('A',4,120)
for _ in range(9):c.press('UP',4,10)
last=0;records=[]
for i in (12,130,132):
 for _ in range(i-last):c.press('DOWN',4,10)
 last=i;menu=c.state()
 c.press('A',6,400);ptr=c.word(0x02024044)
 valid=0x02000000<=ptr<0x02040000-62 or 0x03000000<=ptr<0x03008000-62
 kind=c.byte(ptr+20) if valid else None
 png=out/f'{i:03d}.png';c.screen().save(png)
 record={'requested':i,'observed':kind,'party_count':c.word(0x0202404c),'sha256':hashlib.sha256(png.read_bytes()).hexdigest()};print(p.name,record,flush=True);records.append(record)
 assert kind==i and record['party_count']==3
 c.restore(menu)
(out/'receipt.json').write_text(json.dumps({'rom':p.name,'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'records':records},indent=2))
