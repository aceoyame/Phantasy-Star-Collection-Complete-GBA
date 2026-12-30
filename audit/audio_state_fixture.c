#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef TEST_MD
#include "../source/portable/megadrive/megadrive.c"
struct M68000 m68k;
s32 m68k_left;
u16 m68k_ram[0x8000];
u32 m68k_rom_size;
#define VISIT md_visit_state
#define RESTORED md_state_restored
#define OUT md.sound.loudspeaker.out
#define FILLED md.sound.loudspeaker.filled
#define OFFSET offsetof(struct MegaDrive,sound.loudspeaker.out)
#else
#include "../source/portable/collection/eightbit.c"
const u8 *z80_page[8];
u8 *z80_page_to_write[8];
const u8 *sms_page(const struct MasterSystem *m,int p){(void)m;(void)p;return NULL;}
#define VISIT eightbit_visit_state
#define RESTORED eightbit_state_restored
#define OUT chips.loudspeaker.out
#define FILLED chips.loudspeaker.filled
#define OFFSET (offsetof(struct EightBitMachine,console.rom)+sizeof eightbit.page+offsetof(struct SmsSound,loudspeaker.out))
#endif
struct Z80 z80;
s32 z80_left;
static u8 snapshot[0x40000];
static size_t pos;
static void store(void *m,size_t n){assert(pos+n<=sizeof snapshot);memcpy(snapshot+pos,m,n);pos+=n;}
static void restore(void *m,size_t n){assert(pos+n<=sizeof snapshot);memcpy(m,snapshot+pos,n);pos+=n;}
int main(void){
    static int16_t real[8];OUT=real;FILLED=123;
    VISIT(store);size_t used=pos;assert(OUT==real);
    for(size_t i=0;i<sizeof OUT;i++)assert(!snapshot[OFFSET+i]);
    memset(snapshot+OFFSET,0xff,sizeof OUT);FILLED=0;pos=0;
    VISIT(restore);assert(pos==used&&FILLED==123&&OUT==real);
    RESTORED();assert(!OUT);
    puts("PASS: host audio pointer absent from saved bytes and ignored during restore; numeric state and byte length preserved");
}
