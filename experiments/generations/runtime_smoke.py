import hashlib,json,sys
from pathlib import Path
sys.path[:0]=['tools','tests','tools/effects']
import run_mgba_test
from psc import games
rom,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
def shot(c,n): 
    p=out/(n+'.png');c.screen().save(p);return hashlib.sha256(p.read_bytes()).hexdigest()
records=[]
for name,cls in [('PS1',games.PhantasyStar1),('PS2',games.PhantasyStar2)]:
    g=cls.at_field(rom); c=g.console
    range_=(0xc400,0xe4) if name=='PS1' else (0xc000,0x200)
    before=g.ram(*range_)
    shot(c,name+'_field')
    g.open_menu();shot(c,name+'_menu')
    c.press('DOWN',4,24);c.press('A',5,60)
    views=[]
    for view in range(4):
        views.append(shot(c,name+'_'+str(view)))
        c.press('RIGHT',6,30)
    wrap=shot(c,name+'_wrap')
    c.press('B',4,30);shot(c,name+'_return')
    c.press('B',4,60)
    after=g.ram(*range_)
    records.append({'game':name,'distinct_views':len(set(views)),'wrap_same':wrap==views[0],'party_bytes_same':before==after,'view_hashes':views}); print(rom.name,records[-1],flush=True)
(out/'receipt.json').write_text(json.dumps({'rom':rom.name,'sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'records':records},indent=2))
