#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../source/portable/collection/games.c"
/* Exercise actual launcher metadata and the actual input guard. */
#define SOURCE_MAIN "../source/portable/collection/collection.c"
#include SOURCE_MAIN
void eightbit_start(int n){(void)n;}
void megadrive_start(int n){(void)n;}
void adventure_start(int n){(void)n;}
void eightbit_state_restored(void){}
void megadrive_state_restored(void){}
void md_state_restored(void){}
#define RUN(name) int name(unsigned b,uint32_t *p,int16_t *s){(void)b;(void)p;(void)s;return 0;}
RUN(eightbit_run_frame)
RUN(megadrive_run_frame)
RUN(adventure_run_frame)
#define VISIT(name) int name(Visit *v){(void)v;return 0;}
VISIT(eightbit_visit_state)
VISIT(megadrive_visit_state)
VISIT(adventure_visit_state)
static unsigned char rom[COLLECTION_SIZE];
static void put32(unsigned n,unsigned v){for(int j=0;j<4;j++)rom[n+j]=v>>(j*8);}
int main(void){
    for(unsigned i=0;i<ADVENTURES;i++){
        assert(!!games[6+i].start==!!TA_AVAILABLE(i));
        assert(games[6+i].number==(int)i);
        if(TA_AVAILABLE(i)){
            unsigned table=0x10000+256*i;
            put32(ADVENTURE_DIR_OFFSET+16*i+4,ADVENTURE_ROM_BASE+table);
            for(unsigned p=0;p<64;p++)put32(table+4*p,ADVENTURE_ROM_BASE+0x20000);
        }
    }
    assert(games[0].start && games[4].start && games[5].start);
    assert(!games[1].start && !games[2].start && !games[3].start);
    assert(collection_rom_layout_ok(rom,sizeof rom));
    assert(!collection_rom_layout_ok(rom,sizeof rom-1));
#ifdef PSC_COLLECTION_CRC32
    assert(collection_crc32((const unsigned char *)"123456789",9)==0xcbf43926u);
    rom[0x30000]=1;
    assert(!collection_rom_layout_ok(rom,sizeof rom));
#endif
    printf("PASS mask %02X: stable game indices, unavailable starts disabled, input validated\n",PSC_TA_MASK);
}
