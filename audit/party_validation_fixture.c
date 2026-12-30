#include <assert.h>
#include <stdio.h>
#include <string.h>
#if defined(TEST_GAIDEN)
#include "../source/ingame/gaiden_plus.c"
#elif defined(TEST_PS1)
#include "../source/ingame/ps1_plus.c"
#else
#include "../source/ingame/ps4_plus.c"
#endif
static u8 storage[0x8000], ram[0x2000], dummy[0x4000];
static unsigned reads, writes;
u16 m68k_ram[0x8000];
u8 *gba_memory(u32 address) {
    if(address>=0x0E000000 && address<0x0E008000){reads++;return storage+address-0x0E000000;}
    if(address>=0x02015ADC && address<0x02017ADC)return ram+address-0x02015ADC;
    assert(address>=0x08000000 && address<0x0A000000);writes++;return dummy+(address&0x3fff);
}
#if !defined(TEST_GAIDEN) && !defined(TEST_PS1)
static u16 original[0x180000];
const u16 *original_cartridge(void){writes++;return original;}
#endif
#if defined(TEST_GAIDEN)
#define SLOT(a) storage[0x6100+(a)-SAVE_START]
static void seal(void){unsigned sum=0;for(unsigned i=1;i<SAVE_LENGTH;i++)sum+=storage[0x6100+i];storage[0x6100]=sum;}
int main(void){
    SLOT(GAIDEN_RECORD(0)+G_WHO)=1;SLOT(GAIDEN_RECORD(0)+G_LEVEL)=30;
    SLOT(GAIDEN_RECORD(1)+G_WHO)=2;SLOT(GAIDEN_RECORD(1)+G_LEVEL)=20;seal();
    assert(gaiden_is_used(0));assert(!gaiden_is_used(-1)&&!gaiden_is_used(3));
    SLOT(GAIDEN_RECORD(1)+G_LEVEL)=255;seal();assert(!gaiden_is_used(0));
    memset(ram,0xa5,sizeof ram);gaiden_take_over(0);for(unsigned i=0;i<sizeof ram;i++)assert(ram[i]==0xa5);
    SLOT(GAIDEN_RECORD(1)+G_LEVEL)=0;seal();assert(!gaiden_is_used(0));
    SLOT(GAIDEN_RECORD(1)+G_LEVEL)=20;SLOT(GAIDEN_RECORD(1)+G_WHO)=1;seal();assert(!gaiden_is_used(0));
    SLOT(GAIDEN_RECORD(1)+G_WHO)=6;seal();assert(!gaiden_is_used(0));
    SLOT(GAIDEN_RECORD(1)+G_WHO)=2;seal();assert(gaiden_is_used(0));
    unsigned prev=writes;assert(!gaiden_needed(1,255)&&!gaiden_needed(0,1)&&!can_be_kept(255));assert(writes==prev);
    memset(ram,0,sizeof ram);u32 record=GAIDEN_RECORD(0);Z8(record+G_WHO)=1;Z8(record+G_LEVEL)=1;
    RECORD(hero_field(1,H_LEVEL))=10;RECORD(hero_field(1,H_WORN))=0xfe;
    RECORD(hero_field(1,H_WORN+1))=OWN_THING;Z8(record+G_WORN+1)=0x25;
    give_to_hero(record,1);assert(Z8(record+G_LEVEL)==10&&!Z8(record+G_WORN)&&Z8(record+G_WORN+1)==0x25);
    puts("PASS: Gaiden valid party, corrupted secondary levels/IDs, duplicate IDs and out-of-range inherited gear");
}
#elif defined(TEST_PS1)
#define SLOT(a) storage[0x4400+(a)-0xC300]
int main(void){
    storage[0x4201]=1;SLOT(PS1_RECORD(0)+S_LEVEL)=10;SLOT(PS1_RECORD(0)+S_MAX_HP)=20;
    SLOT(0xC4F0)=3;SLOT(0xC4E2)=24;assert(ps1_is_used(1));
    SLOT(0xC4F0)=4;assert(!ps1_is_used(1));SLOT(0xC4F0)=3;
    SLOT(0xC4E2)=25;assert(!ps1_is_used(1));SLOT(0xC4E2)=24;
    assert(!ps1_is_used(0)&&!ps1_is_used(8));
    Z8(PLUS_MARK)='N';Z8(BROUGHT(1))=13;Z8(BROUGHT(1)+3)=0xff;Z8(BROUGHT(1)+4)=0x0e;Z8(BROUGHT(1)+5)=0x1f;
    ps1_bring_along(1);assert(Z8(PS1_RECORD(1)+S_LEVEL)==13&&!Z8(PS1_RECORD(1)+S_WORN)&&Z8(PS1_RECORD(1)+S_WORN+1)==0x0e&&!Z8(PS1_RECORD(1)+S_WORN+2));
    unsigned prev=writes;ps1_set_statistics(-1);ps1_set_experience(1,255);assert(writes==prev);
    puts("PASS: PS1 slot/party/bag bounds and inherited equipment filtering");
}
#else
int main(void){
    memcpy(storage+SAVE_NAME,"PHANTASY STAR 4",sizeof("PHANTASY STAR 4")-1);
    storage[SAVE_START+P4_RECORD(0)+F_LEVEL+1-0xF100]=10;
    storage[SAVE_SUMS+1]=10;assert(ps4_is_used(0));assert(!ps4_is_used(-1)&&!ps4_is_used(P4_SAVES));
    memset(m68k_ram,0xa5,sizeof m68k_ram);ps4_take_over(-1);for(unsigned i=0;i<0x8000;i++)assert(m68k_ram[i]==0xa5a5);
    memset(m68k_ram,0,sizeof m68k_ram);u32 record=P4_RECORD(0);P4RAM(record+F_WORN)=255;
    unsigned prev=writes;ps4_wear_things(record);assert(writes==prev && !P4RAM(record+F_WORN));
    assert(!ps4_saved_level(-1)&&!ps4_saved_meseta(P4_SAVES));
    puts("PASS: PSIV slot limits, invalid takeover is nonmutating, invalid equipment does not access item table");
}
#endif
