#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#ifdef TEST_PS1
#include "../source/ingame/ps1_menu.c"
static u8 ram[0x2000];
static int unlocked,plus;
u8 *gba_memory(u32 addr){assert(addr>=0x02015adc && addr<0x02017adc);return ram+addr-0x02015adc;}
int clear_get(void){return unlocked?CLR_PS1:0;}
int psc_portable_build_kind(void){return BUILD_PRODUCTION;}
int ps1_can_plus(void){return plus;}
int main(void){
    PAGE=PAGE_MENU;
    assert(row_count()==2);
    choose_menu_row(MENU_GENERATIONS);
    assert(PAGE==PAGE_GENERATIONS);
    PS1_PARTY_LAST=3;
    for(int n=0;n<4;n++){Z8(PS1_RECORD(n)+S_LEVEL)=1;Z8(PS1_RECORD(n)+S_ALIVE)=1;Z8(PS1_RECORD(n)+S_HP)=10+n;Z8(PS1_RECORD(n)+S_MAX_HP)=40;}
    u8 state[0x100];memcpy(state,ram+0x400,sizeof state);
    build_window();
    assert(!memcmp(state,ram+0x400,sizeof state));
    press(1);assert(DONE==GEN_RESOURCE && RESULT==RESULT_DRAW);
    build_window();assert(!memcmp(state,ram+0x400,sizeof state));
    press(1);assert(DONE==GEN_BAG);build_window();
    assert(!memcmp(state,ram+0x400,sizeof state));
    press(1);assert(DONE==GEN_GEAR);build_window();assert(!memcmp(state,ram+0x400,sizeof state));
    press(1);assert(DONE==GEN_HP);press(-1);assert(DONE==GEN_GEAR);
    press(0);assert(PAGE==PAGE_MENU && !DONE);
    plus=1;assert(row_count()==3);choose_menu_row(2);assert(PAGE==PAGE_PLUS);
    PAGE=PAGE_MENU;unlocked=1;assert(row_count()==4);
    puts("PS1: normal menu, locked debug, max party, read-only status, return and NG+ mapping passed");
}
void ps1_take_over(int n){(void)n;}
void ps1_set_experience(int a,int b){(void)a;(void)b;}
void ps1_set_statistics(int n){(void)n;}
void ps1_fill_up(int n){(void)n;}
void ps1_bring_along(int n){(void)n;}
void clear_set(int n){(void)n;}
int ps1_is_used(int n){(void)n;return 0;}
int ps1_saved_level(int n){(void)n;return 1;}
#else
#define ui_window test_ui_window
#define ui_text test_ui_text
#define ui_help test_ui_help
#define ui_next_key test_ui_next_key
#include "../source/ingame/start.c"
u16 m68k_ram[0x8000];
static int lines,ready,low,down,keys,not_used,full,invalid_bag,headings,gear;
void ui_window(int x,int y,int w,int h){assert(x+w<=30 && y+h<=20);}
void ui_text(int x,int y,const char *s){assert(x+(int)strlen(s)<=30 && y<20); lines++;ready+=!strcmp(s,"READY");low+=!strcmp(s,"REST SOON");down+=!strcmp(s,"DOWN");not_used+=!strcmp(s,"NOT USED");full+=!strcmp(s,"FULL");invalid_bag+=!strcmp(s,"CHECK BAG");headings+=!strncmp(s,"PARTY ",6);gear+=!strcmp(s,"SLOTS USED");}
void ui_help(const char *a,const char *b){(void)a;(void)b;}
u32 ui_next_key(void){return ++keys==1?K_DOWN:keys<5?K_RIGHT:K_B;}
int main(void){
    PARTY_LAST=3;
    PARTY(0)=0; PARTY(1)=1; PARTY(2)=1; PARTY(3)=65535;
    G16(PERSON(0)+P_LEVEL)=1;G16(PERSON(0)+P_HP)=10;G16(PERSON(0)+P_MAX_HP)=40;
    G16(PERSON(1)+P_LEVEL)=1;G16(PERSON(1)+P_HP)=0;G16(PERSON(1)+P_MAX_HP)=40;
    G8(PERSON(0)+P_THING_COUNT)=THING_PLACES;
    G8(PERSON(1)+P_THING_COUNT)=THING_PLACES+1;
    u16 before[0x8000];memcpy(before,m68k_ram,sizeof before);
    generations_page();assert(lines==20 && headings==4 && low==1 && down==1 && !ready && not_used==2 && full==1 && invalid_bag==1 && gear==2 && keys==5);
    assert(!memcmp(before,m68k_ram,sizeof before));
    char line[24];generation_line(line,3,65535,65535,'T');assert(!strcmp(line,"4 HP 65535 TP 65535"));
    generation_detail(line,3,'T',65535,65535);assert(!strcmp(line,"4 TP 65535 OF 65535"));
    assert(!strcmp(generation_resource_advice(1,0),"CHECK POINTS"));
    assert(!strcmp(generation_condition(20,40,1),"CHECK STATUS"));
    assert(!strcmp(generation_condition(0,40,1),"DOWN"));
    generation_detail(line,0,'E',2,5);assert(!strcmp(line,"1 EQ 2 OF 5"));
    assert(!strcmp(generation_bag_advice(15,16),"SPACE LEFT"));
    assert(!strcmp(generation_advice(41,40),"CHECK HP"));assert(!strcmp(generation_advice(11,40),"READY"));
    puts("PS2: invalid/duplicate slots, threshold, max values, read-only memory and exit passed");
}
#endif
