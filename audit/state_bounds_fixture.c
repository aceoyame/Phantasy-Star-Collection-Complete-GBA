#include <assert.h>
#include <stdio.h>
#include <string.h>
#include SOURCE_MAIN
static int stopped, chosen, busy;
static uint32_t small_value, large_value[16];
static void start_game(int number){chosen=number;small_value=0;memset(large_value,0,sizeof large_value);}
static int visit_small(Visit *v){v(&small_value,sizeof small_value);return !busy;}
static int visit_large(Visit *v){v(large_value,sizeof large_value);return !busy;}
const struct Game games[]={
    {.title="Synthetic small",.number=0,.start=start_game,.visit_state=visit_small},
    {.title="Synthetic large",.number=1,.start=start_game,.visit_state=visit_large},{0}};
void coroutine_stop(void){stopped++;}
static void put32(uint8_t *p,uint32_t v){for(int i=0;i<4;i++)p[i]=v>>(i*8);}
int main(void){
    static uint8_t state[SAVE_SIZE+128], original[sizeof state], rom[COLLECTION_SIZE];
    size_t full=collection_state_size();assert(full<=sizeof state);
    running=&games[0];small_value=0x1234;memset(state,0xa5,sizeof state);memcpy(original,state,sizeof state);
    busy=1;assert(!collection_store_state_checked(state,full));assert(!memcmp(state,original,sizeof state));
    busy=0;assert(!collection_store_state_checked(state,full-1));assert(!memcmp(state,original,sizeof state));
    assert(!collection_store_state_checked(NULL,full));assert(collection_store_state_checked(state,full));
    struct StateHead h;memcpy(&h,state,sizeof h);assert(h.size<full);for(size_t i=h.size;i<full;i++)assert(!state[i]);
    running=&games[1];assert(!collection_restore_state_checked(state,0));assert(!collection_restore_state_checked(NULL,full));
    assert(!collection_restore_state_checked(state,h.size-1)&&!stopped&&running==&games[1]);
    assert(collection_restore_state_checked(state,h.size)&&small_value==0x1234&&stopped==1&&chosen==0);
    assert(!collection_rom_layout_ok(NULL,COLLECTION_SIZE)&&!collection_rom_layout_ok(rom,COLLECTION_SIZE));
    for(unsigned g=0;g<ADVENTURES;g++)put32(rom+ADVENTURE_DIR_OFFSET+g*ADVENTURE_DIR_ENTRY+4,ADVENTURE_ROM_BASE+0x10000);
    for(unsigned i=0;i<ADVENTURE_SIZE/ADVENTURE_PIECE_SIZE;i++)put32(rom+0x10000+4*i,ADVENTURE_ROM_BASE+COLLECTION_SIZE-ADVENTURE_PIECE_SIZE+(i&1));
    assert(collection_rom_layout_ok(rom,COLLECTION_SIZE));
    put32(rom+0x10000+4*63,ADVENTURE_ROM_BASE+COLLECTION_SIZE-ADVENTURE_PIECE_SIZE+2);assert(!collection_rom_layout_ok(rom,COLLECTION_SIZE));
    put32(rom+0x10000+4*63,ADVENTURE_ROM_BASE-2);assert(!collection_rom_layout_ok(rom,COLLECTION_SIZE));
    put32(rom+0x10000+4*63,ADVENTURE_ROM_BASE);assert(collection_rom_layout_ok(rom,COLLECTION_SIZE));
    put32(rom+ADVENTURE_DIR_OFFSET+7*ADVENTURE_DIR_ENTRY+4,ADVENTURE_ROM_BASE+COLLECTION_SIZE-252);assert(!collection_rom_layout_ok(rom,COLLECTION_SIZE));
    puts("PASS: state refusal is nonmutating, padding zeroed, short/null restore rejected; layout range checks including final piece and table");
}
