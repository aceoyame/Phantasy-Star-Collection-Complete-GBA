/* PSIV Stage26. Reuse the cartridge's OBJ loader, tile budget and VBlank
 * scheduler. The turn queue and damage calculation stay in the engine. */
#include "battle.h"

struct Step { u16 first; u8 objects, frames; u32 timing, mapping; };
#define STEPS ((const struct Step *)0x088A1628)
#define DURATIONS ((const u8 *)0x0944653C)
#define DRAW ((void (*)(const struct Step*,u32,const int*,const int*,u32,u32))0x087FB6D5)
#define COMMIT ((void (*)(void))0x087FB569)
#define CLEAR ((void (*)(void))0x087FB7DD)
#define WAIT ((void (*)(void))0x087F8F5D)
enum { FIRESTORM=2, CONDUCT=4, SHOOTING=7, TRI=8, CAST=16, BOLT=8, BURST=15 };

/* Only replay records whose original frames are at least two ticks long. */
static void salvo(u32 step, const int *x, const int *y, u32 n)
{
    const struct Step *s = STEPS + step;
    const u8 *holds = DURATIONS + s->timing;
    for (u32 f=0; f<s->frames; f++) {
        DRAW(s,f,x,y,n,1);
        COMMIT();
        for (u32 i=0; i<holds[f]; i++) WAIT();
    }
    CLEAR();
}

/* IllusionAnim_Init and IllusionAnim_Main. Build one 64x64 1D object
 * from the 29 Genesis tiles. The six moving copies share it. This runs
 * before the ordinary effect takes ownership of OBJ 64..111, tile 768. */
static const int middle[5] = {120,72,168,24,216};
static void illusion(void)
{
    static const struct { signed char dx,dy; u8 w,h,first; } pieces[] = {
        {-8,-56,2,4,0}, {-24,-43,2,1,8}, {8,-48,1,3,10}, {-17,-24,4,3,13}
    };
    static const signed char speed[7] = {0,-4,-2,-1,1,2,4};
    static const u8 flicker[16] = {0,1,1,1,1,0,1,1,1,0,1,1,0,0,1,1};
    volatile u16 *obj=(volatile u16 *)0x07000200;
    volatile u16 *col=(volatile u16 *)0x050003E0;
    volatile u32 *tile=(volatile u32 *)0x06016000;
    const volatile u8 *party=(const volatile u8 *)0x0200F40A;
    u8 *pixels=(u8 *)0x0203C000;
    u16 saved[16];
    int origin=120;
    for (u32 i=0; i<5; i++) if (party[i]==5) origin=middle[i];
    for (u32 i=0; i<2048; i++) pixels[i]=0;
    for (u32 j=0; j<4; j++) {
        int l=32+pieces[j].dx, top=56+pieces[j].dy;
        for (int y=0; y<pieces[j].h*8; y++) {
            for (int x=0; x<pieces[j].w*8; x++) {
                u32 t=pieces[j].first+(x>>3)*pieces[j].h+(y>>3);
                u32 dot=byte_at(0x2577B8+t*32+(y&7)*4+((x&7)>>1));
                dot=(x&1)?dot&15:dot>>4;
                int dx=l+x,dy=top+y;
                u32 addr=((dy>>3)*8+(dx>>3))*32+(dy&7)*4+((dx&7)>>1);
                if (dot) pixels[addr] |= dot << ((dx&1)*4);
            }
        }
    }
    for (u32 i=0; i<512; i++) tile[i]=((u32 *)pixels)[i];
    for (u32 i=0; i<16; i++) {
        saved[i]=col[i];
        col[i]=PALETTE[LINE_WINDOWS+i];
    }
    for (int f=0; f<71; f++) {
        WAIT();
        for (int i=0; i<7; i++) {
            int visible=f<16 ? !i && flicker[f] : ((i-(f-16)-1)&2);
            int x=origin-32+((f<16 ? 0 : f-15)*speed[i]>>1);
            obj[i*4]=visible ? 68 : 0x200;
            obj[i*4+1]=0xC000|(x&511);
            obj[i*4+2]=0xF300;
        }
    }
    WAIT();
    for (u32 i=0; i<7; i++) obj[i*4]=0x200;
    for (u32 i=0; i<16; i++) col[i]=saved[i];
}

/* loc_3FC2E moves both pieces of the final sweep 16 pixels per tick. */
static void sweep(void)
{
    int y=62;
    for (int i=0; i<24; i++) {
        int x=280-i*16;
        DRAW(STEPS+31,(u32)i%3,&x,&y,1,1);
        COMMIT();
        WAIT();
    }
    CLEAR();
}

static u32 hands(int *x, int *y)
{
    u32 n=0;
    for (u32 i=0; i<5; i++) {
        if (FIGHT->casting & (1u << i)) {
            x[n] = middle[i]+10;
            y[n++] = 89;
        }
    }
    return n;
}

void combination_frame(const struct Step *s, u32 f, const int *x, const int *y, u32 n, u32 reload)
{
    u32 combo = FIGHT->current_combo;
    /* The orb has its own anchor and pulse clock. Suppress the
     * original short sprite which would otherwise remain over its top. */
    if (combo == 14 && s == STEPS+32) return;
    int cx[5], cy[5];
    if (combo == 13 && !f && reload && s == STEPS+28) illusion();
    if (combo == 13 && !f && reload && s == STEPS+31) sweep();
    /* Casting effects belong to the participating hands. The subsequent
     * projectile and impact records belong to the engine-selected target(s),
     * not to each caster. Applying the hand override to steps 18 and 19
     * duplicated the projectile and left the impact on the party. */
    if (s >= STEPS+CAST && s <= STEPS+17 && combo == TRI) {
        u32 count = hands(cx,cy);
        if (count == 3) {
            DRAW(s,f,cx,cy,count,reload);
            return;
        }
    }
    if (!f && reload && ((combo==FIRESTORM && s==STEPS+3) || (combo==CONDUCT && s==STEPS+7))) {
        u32 count = hands(cx,cy);
        if (count == 2) salvo(CAST,cx,cy,count);
    }
    DRAW(s,f,x,y,n,reload);
}

void load_combination_frame(const struct Step *s, u32 f, const int *x, const int *y, u32 n)
{
    combination_frame(s,f,x,y,n,1);
}

void finish_combination_sprites(void)
{
    static const int y[] = {46,46,46};
    static const int star[] = {32,224,96,160};
    static const int lightning[] = {88,24,184,248,56,216,152,-8,120};
    CLEAR();
    if (FIGHT->current_combo == SHOOTING) {
        for (u32 i=0; i<4; i+=2) {
            play(0xCD);
            salvo(BURST,star+i,y,2);
        }
    } else if (FIGHT->current_combo == CONDUCT) {
        for (u32 i=0; i<9; i+=3) salvo(BOLT,lightning+i,y,3);
    }
}

/* Reuse the engine's native four-object orb sheet. Drawing to the framebuffer
 * loses the top of the orb each time the enemy is animated underneath it. */
void orb_picture(u32 frame)
{
    int x=120, y=62;
    if (frame<9) {
        DRAW(STEPS+32,frame,&x,&y,1,1);
        COMMIT();
    } else CLEAR();
}
