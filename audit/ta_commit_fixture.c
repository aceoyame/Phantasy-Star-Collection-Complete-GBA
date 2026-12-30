#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef uint32_t u32;
static u16 ram[32768];
static u8 sram[32768];
#define RAM16(a) ram[(a)/2]
#define SAVE(a) (sram+(a))
enum { NO_FAULT, FAIL_CLEAR, FAIL_BODY, DAMAGE_BODY, FAIL_COMMIT, FAIL_RETIRE };
static int fault, old_block;
static void save_copy(void *to, const void *from, u32 count) {
    uintptr_t addr=(uintptr_t)to, base=(uintptr_t)sram;
    if(addr>=base+0x7400 && addr<base+0x7f00) {
        unsigned offset=(unsigned)(addr-base);
        if (count==1 && !(offset&255)) {
            u8 byte=*(const u8*)from;
            int is_old=offset==0x7400+256u*old_block;
            if ((fault==FAIL_CLEAR && byte==0 && !is_old) ||
                (fault==FAIL_COMMIT && byte=='T') ||
                (fault==FAIL_RETIRE && byte==0 && is_old))
                return;
        }
        if (count==255 && fault==FAIL_BODY) return;
        if (count==255 && fault==DAMAGE_BODY) {
            memcpy(to,from,count); ((u8*)to)[30]^=0x80; return;
        }
    }
    memcpy(to,from,count);
}
#include "../source/adventures/save_records.h"
static void fresh_game(unsigned id) {
    memset(ram,0,sizeof ram);
    struct Unpacker u; u16 obj[FIELDS];
    first_object(&u,&games[id]);
    while(next_object(&u,obj))
        for(int i=0;i<FIELDS;i++) RAM16(OBJECT(obj[NUMBER])+2*i)=obj[i];
    RAM16(state_numbers[0])=1;
}
static void seal(u8 *block) {
    u32 sum=checksums(block);
    block[CRC]=sum>>8; block[CRC+1]=sum; block[SUM]=sum>>16;
}
int main(void) {
    unsigned checked=0;
    for(unsigned id=0;id<8;id++) {
        u8 block[BLOCK_SIZE]; int status,spare;
        memset(sram,255,sizeof sram); fault=NO_FAULT;
        fresh_game(id); RAM16(state_numbers[1])=17;
        assert(store_game(id,block)); old_block=find_save(id,block,&status,&spare);
        assert(old_block>=0 && status==SAVE_OK && block[AGE]==1);
        u8 snapshot[sizeof sram]; memcpy(snapshot,sram,sizeof sram);
        for(int f=FAIL_CLEAR;f<=FAIL_COMMIT;f++) {
            memcpy(sram,snapshot,sizeof sram);
            fault=f; RAM16(state_numbers[1])=18;
            assert(!store_game(id,block));
            assert(find_save(id,block,&status,&spare)==old_block);
            assert(block[AGE]==1 && sram[BLOCK(old_block)]=='T');
            assert(decode_game(id,block+HEADER,block[LENGTH]));
            assert(RAM16(state_numbers[1])==17);
            checked++;
        }
        memcpy(sram,snapshot,sizeof sram);
        fault=FAIL_RETIRE; RAM16(state_numbers[1])=18;
        assert(store_game(id,block));
        int newest=find_save(id,block,&status,&spare);
        assert(newest>=0 && newest!=old_block && block[AGE]==2);
        assert(sram[BLOCK(old_block)]=='T');
        assert(decode_game(id,block+HEADER,block[LENGTH]) && RAM16(state_numbers[1])==18);
        checked++;
        /* Wrap 255 -> 0, including a surviving redundant record. */
        fault=NO_FAULT; sram[BLOCK(old_block)]=0;
        sram[BLOCK(newest)+AGE]=255; seal(sram+BLOCK(newest));
        RAM16(state_numbers[1])=19; assert(store_game(id,block));
        assert(find_save(id,block,&status,&spare)>=0 && block[AGE]==0);
        assert(decode_game(id,block+HEADER,block[LENGTH]) && RAM16(state_numbers[1])==19);
        checked++;
    }
    printf("PASS: %u commit/body/marker/retirement/age-wrap checks across 8 synthetic record layouts\n",checked);
}
