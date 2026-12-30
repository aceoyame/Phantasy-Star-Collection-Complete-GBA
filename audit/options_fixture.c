#include <assert.h>
#include <stdio.h>
#include <string.h>
#define PORTABLE
#include "../source/ingame/options.c"
static u8 storage[0x8000];
u8 *gba_memory(u32 address){return storage+(address&0x7fff);}
int main(void){
    for(int game=2;game<=4;game++){
        const struct RecordPlace *p=&places[game-2];
        u8 r[OPTION_RECORD_MAX], *raw=storage+p->offset;
        memset(storage,255,sizeof storage);memset(r,0,sizeof r);opt_load(game,r);
        assert(r[game==4?OPT4_ENEMIES:OPT_ENEMIES]==(game==4?1:0));
        int valid=game==4?OPT4_EXPERIENCE:OPT_EXPERIENCE;
        int invalid=game==4?OPT4_BUG_FIXES:OPT_BUG_FIXES;
        r[valid]=3;r[invalid]=255; r[game==4?OPT4_ENEMIES:OPT_ENEMIES]=255;
        int names=game==2?OPT2_NAMES:game==3?OPT3_NAMES:OPT4_NAMES;
        r[names]=2; r[HEAD+p->values]=check_sum(p,r);
        if(game!=4)r[names+1]=r[names]^NAMES_CHECK;
        memcpy(raw,r,record_length(p));opt_load(game,r);
        for(int i=record_length(p);i<OPTION_RECORD_MAX;i++) assert(!r[i]);
        assert(r[valid]==3 && !r[invalid] && !r[names] && r[game==4?OPT4_ENEMIES:OPT_ENEMIES]==(game==4?1:0));
        r[invalid]=3;opt_save(game,r);assert(!r[invalid]);opt_load(game,r);assert(r[valid]==3&&!r[invalid]);
    }
    memset(storage,0x9a,sizeof storage);u8 r[OPTION_RECORD_MAX];opt_load(0,r);for(unsigned i=0;i<sizeof r;i++)assert(!r[i]);
    opt_save(255,r);for(unsigned i=0;i<sizeof storage;i++)assert(storage[i]==0x9a);
    puts("PASS: option domains on load/save for all 3 record versions; invalid game indices");
}
