#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../source/ingame/ui.h"
#include "../source/ingame/plus_ui.h"
#include "../source/ingame/ps4_ui.h"
#include "../source/ingame/ps4_page.h"
static u32 mem[0x1000],tiles[32*32];
u16 m68k_ram[0x8000];
u32 gba_buttons,ps4_page_picture[PAGE_WIDTH*PAGE_HEIGHT/4];
static unsigned frames, draws;
u8 *gba_memory(u32 addr){if(addr==0x0203D3F0)return (u8*)mem;if(addr==0x0203D400)return (u8*)(mem+4);return (u8*)mem+2048;}
volatile u16 *ui_cell(int col,int row){assert(col>=0&&col<32&&row>=0&&row<32);draws++;return (volatile u16*)&tiles[row*32+col];}
void coroutine_wait(void){frames++;gba_buttons=K_A;}
void ps4_page_begin(void){draws++;}
void ps4_page_show(void){}
void ps4_page_text(int x,int y,const char *s,int c){(void)x;(void)y;(void)c;assert(s);}
void ps4_page_cursor(int x,int y){(void)x;(void)y;}
u32 ps4_page_next_keys(u8 *held){(void)held;return KEY_ACCEPT;}
u32 ps4_page_held_keys(void){return 0;}
static void reset(void){memset(mem,0,sizeof mem);ui_game=3;gba_buttons=0;frames=draws=0;}
static void line(int n,char *out){assert(n==0);strcpy(out,"ONE");}
int main(void){
    static const char *names[]={"ONE"};
    static const struct UiRow rows[]={{"ONE",0,0}};
    static const struct Ps4Row rows4[]={{"ONE",0,0}};
    struct SaveLine saves[]={{1,7,9}};
    reset();assert(ui_list(1,1,10,names,0,0)==-1);assert(ui_menu(1,1,10,rows,0,0)==-1);
    assert(ui_pick(1,1,10,1,0,0,line)==-1);assert(ps4_list("TEST",rows4,0,0)==-1);
    assert(plus_choose_save(saves,0)==-1&&plus_choose_save(saves,3)==-1);assert(!draws&&!frames);
    reset();assert(ui_list(1,1,10,names,1,99)==0);
    reset();assert(ui_menu(1,1,10,rows,1,-1)==0);
    reset();assert(ps4_list("TEST",rows4,1,99)==0);
    reset();assert(ui_pick(1,1,10,1,1,999,line)==0);
    reset();assert(plus_choose_save(saves,1)==1);
    puts("PASS: empty lists never draw or wait; stale selected rows clamped; valid selection works");
}
