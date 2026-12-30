#include <assert.h>
#include <stdio.h>
#include <string.h>
#define PORTABLE
#include "../source/ingame/gaiden_plus.c"
static u8 storage[0x8000];
u8 *gba_memory(u32 address){return storage+(address&0x7fff);}
int main(void){
    for(unsigned seed=0;seed<256;seed++){
        unsigned ref=0x5a;
        for(int i=0;i<R_CHECK;i++){
            RECORD(i)=i==R_MARK?'N':(seed*73+i*11)&255;
            ref=(ref*31+RECORD(i))%256;
            COPY(0,i)=RECORD(i);
        }
        assert(record_check()==ref);seal_record();assert(record_is_valid());
        COPY(0,R_CHECK)=ref;
        u32 sum=sum_of_save(0);
        for(int i=0;i<4;i++)COPY(0,COPY_SUM+i)=sum>>(8*i);
        assert(copy_is_valid(0));
        COPY(0,R_CHECK)^=1;assert(!copy_is_valid(0));
        RECORD(R_CHECK)^=1;assert(!record_is_valid());
    }
    puts("PASS: 256 checksum equivalence/corruption trials under UBSan");
}
