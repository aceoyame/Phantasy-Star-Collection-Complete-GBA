#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../source/portable/collection/cartridge_saves.c"
uint8_t save_memory[SAVE_SIZE];
static void make_slot(int game,uint8_t *slot,int value) {
    if(game==PHANTASY_STAR_2) {
        memset(slot,0,SIZE_2);slot[0]=value;slot[0x39f]=value;
    } else {
        memset(slot,0,SIZE_3);memcpy(slot+NAME_3,"PHANTASY STAR3",14);
        slot[0x25]=value;slot[0x10]=value;slot[0x12]=value;
        /* Use a known address pair from the converter to exercise actual translation. */
        write_32(slot+STORY_3,parts_of_story[0][ORIGINAL]);
        write_32(slot+SUM_3,sums_of_3(slot));
    }
}
int main(void) {
    uint8_t fixture[0x2000];
    for(int game=PHANTASY_STAR_2;game<=PHANTASY_STAR_3;game++) {
        for(int mode=0;mode<5;mode++) {
            memset(fixture,0,sizeof fixture);memset(save_memory,0xff,sizeof save_memory);
            make_slot(game,fixture,7);make_slot(game,fixture+SECOND_COPIES,41);
            unsigned field=game==PHANTASY_STAR_2?0:0x25;
            if(mode==0||mode==3)fixture[SECOND_COPIES+field]++;
            if(mode==1||mode==3)fixture[field]++;
            if(mode==4)memset(fixture,0,game==PHANTASY_STAR_2?SIZE_2:SIZE_3);
            int expected=mode==1?41:mode==3?0:mode==4?(game==PHANTASY_STAR_2?0:41):7;
            saves_from_cartridge(game,fixture);
            if(mode==3) {
                const uint8_t *slot=save_memory+(game==PHANTASY_STAR_2?GBA_2:GBA_3);
                for(int i=0;i<(game==PHANTASY_STAR_2?SIZE_2:SIZE_3);i++)assert(!slot[i]);
            }
            if(game==PHANTASY_STAR_3 && expected) {
                uint8_t translated[SIZE_3];copy_turned(translated,save_memory+GBA_3,SIZE_3);
                assert(is_right_3(translated) && read_32(translated+STORY_3)==parts_of_story[0][GBA]);
            }
            saves_to_cartridge(game,fixture);
            assert(fixture[field]==expected && fixture[SECOND_COPIES+field]==expected);
            assert(!memcmp(fixture,fixture+SECOND_COPIES,game==PHANTASY_STAR_2?SIZE_2:SIZE_3));
        }
    }
    puts("PASS: 10 cartridge copy-selection round trips; III address translation; empty primary policy");
}
