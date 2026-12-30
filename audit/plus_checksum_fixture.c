#include <assert.h>
#include <stdio.h>
#include <string.h>
#define PORTABLE
#ifdef PS2
#include "../source/ingame/ps2_plus.c"
enum{BASE=0x800, SLOT=0x400};
#else
#include "../source/ingame/ps3_plus.c"
enum{BASE=0x1000,SLOT=0x800};
#endif
static u8 storage[0x8000];
u8 *gba_memory(u32 address){return storage+(address&0x7fff);}
#define BYTE(slot,off) storage[BASE+SLOT*(slot)+((off)^7)]
int main(void){
    for(int slot=0;slot<2;slot++){
        unsigned sum=0,mix=0;
#ifdef PS2
        for(unsigned i=0;i<0x39e;i++){BYTE(slot,i)=(i*31+slot*57)&255;sum+=BYTE(slot,i);}
        BYTE(slot,0x39e)=sum>>8;BYTE(slot,0x39f)=sum;
        assert(save_checksum_ok(slot));BYTE(slot,0x299)^=1;assert(!save_checksum_ok(slot));
#else
        for(unsigned i=0x14;i<0x7ff;i++){BYTE(slot,i)=(i*31+slot*57)&255;sum+=BYTE(slot,i);mix^=BYTE(slot,i);}
        BYTE(slot,0x10)=sum;BYTE(slot,0x11)=sum>>8;BYTE(slot,0x12)=mix;
        assert(save_checksum_ok(slot));BYTE(slot,1)=1;assert(!save_checksum_ok(slot));BYTE(slot,1)=0;
        BYTE(slot,0x299)^=1;assert(!save_checksum_ok(slot));
#endif
    }
    puts("PASS: both NG+ slot checksum checks accept sealed records and reject tampered records");
}
