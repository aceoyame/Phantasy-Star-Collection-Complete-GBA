/* The optional colour mask at 0883E766 is rebuilt on each picture of
 * Holocaust and Black Hole. Preserve the engine's ordered (y,x0,x1)
 * triples, including the end-exclusive x1 and the 640-span limit.
 * Read four pixels together for the common uninterrupted runs. */
#include "battle.h"
#define MASK ((const u8 *)0x0200D5D0)
#define SPANS ((u8 *)0x0200D6D2)
#define NUMBER (*(u16 *)0x0200D6D0)
#define STOCK ((void (*)(void))0x088355E5)
static inline int emit(u32 n, u32 y, u32 first, u32 end)
{
    if (n>=640) return 0;
    SPANS[3*n]=y;
    SPANS[3*n+1]=first;
    SPANS[3*n+2]=end;
    return 1;
}
/* The stock mask guard runs in Thumb. Scan the common 16-pixel runs in
 * ARM state; only fall back to individual words when the classifications
 * differ. Do not cache a page or infer mask membership across frames. */
__attribute__((target("arm"), optimize("O2"), noinline))
static void scan_common_mask(void)
{
    u32 n=0;
    const u32 *src=(const u32 *)PAGE;
    for (u32 y=0; y<SCREEN_H; y++) {
        int first=-1;
        for (int x=0; x<SCREEN_W; x+=16) {
            u32 a=src[0], b=src[1], c=src[2], d=src[3];
            src+=4;
            if (!((a|b|c|d)&0xC0C0C0C0u)) {
                if (first<0) first=x;
                continue;
            }
            if (!(((a^0x60606060u)|(b^0x60606060u)|(c^0x60606060u)|(d^0x60606060u))&0xF0F0F0F0u)) {
                if (first>=0) {
                    if (!emit(n++,y,first,x)) goto overflow;
                    first=-1;
                }
                continue;
            }
            for (int j=0;j<16;j+=4) {
                u32 v=src[-4+j/4];
                if (!(v&0xC0C0C0C0u)) {
                    if (first<0) first=x+j;
                } else if ((v&0xF0F0F0F0u)==0x60606060u) {
                    if (first>=0) {
                        if (!emit(n++,y,first,x+j)) goto overflow;
                        first=-1;
                    }
                } else for (int k=0;k<4;k++,v>>=8) {
                    if (MASK[v&255]) {
                        if (first<0) first=x+j+k;
                    } else if (first>=0) {
                        if (!emit(n++,y,first,x+j+k)) goto overflow;
                        first=-1;
                    }
                }
            }
        }
        if (first>=0 && !emit(n++,y,first,SCREEN_W)) goto overflow;
    }
    NUMBER=n;
    return;
overflow:
    NUMBER=0;
}

void combination_spans(void)
{
    if (FIGHT->current_combo!=9 && FIGHT->current_combo!=10) {
        STOCK();
        return;
    }
    /* Never assume the game's table has the usual window exclusions. */
    for (u32 i=0; i<64; i++) if (!MASK[i]) { STOCK(); return; }
    for (u32 i=96; i<112; i++) if (MASK[i]) { STOCK(); return; }

    scan_common_mask();
}
