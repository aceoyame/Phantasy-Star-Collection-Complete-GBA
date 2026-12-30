#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef uint32_t u32;
static u16 ram[32768], before[32768];
static u8 sram[32768];
#define RAM16(a) ram[(a)/2]
#define SAVE(a) (sram+(a))
static void save_copy(void *to,const void *from,u32 count){memcpy(to,from,count);}
#include "../source/adventures/save_records.h"
static void seal(u8 *b,unsigned id,u32 n){
    b[MARK]='T';b[WHOSE]=0x10|id;b[OBJECTS]=games[id].total;b[LENGTH]=n;
    u32 sum=checksums(b); b[CRC]=sum>>8;b[CRC+1]=sum;b[SUM]=sum>>16;
}
static unsigned rejects;
static void reject(u8 *b,unsigned id,u32 n){
    seal(b,id,n); memcpy(before,ram,sizeof ram);
    assert(!is_valid(b,id));
    assert(!decode_game(id,b+HEADER,n));
    assert(!memcmp(before,ram,sizeof ram));
    rejects++;
}
int main(void){
    for(unsigned id=0;id<8;id++){
        u8 block[BLOCK_SIZE]={0}, *payload=block+HEADER;
        struct Unpacker u;u16 obj[FIELDS];
        memset(ram,0,sizeof ram);
        first_object(&u,&games[id]);
        while(next_object(&u,obj))
            for(int i=0;i<FIELDS;i++) RAM16(OBJECT(obj[NUMBER])+2*i)=obj[i];
        RAM16(state_numbers[0])=1;
        RAM16(state_numbers[1])=1234;
        RAM16(OBJECT(1)+2*PLACE)=CARRIED;
        RAM16(OBJECT(1)+2*SEEN)=1;
        RAM16(OBJECT(1)+2*NAME)=4321;
        u32 n=encode_game(id,payload);
        assert(n && n<=RECORD_ROOM);
        seal(block,id,n);
        assert(is_valid(block,id));
        memcpy(before,ram,sizeof ram);
        RAM16(state_numbers[1])=0;RAM16(OBJECT(1)+2*PLACE)=0;
        assert(decode_game(id,payload,n));
        assert(!memcmp(before,ram,sizeof ram));
        for(u32 cut=0;cut<n;cut++) reject(block,id,cut);
        unsigned maps=(games[id].total+8)>>3, pos=2*STATE_NUMBERS+2*maps;
        memset(payload,0,RECORD_ROOM);payload[1]=1;
        payload[pos]=games[id].total+1;payload[pos+1]=VALUE_IS_1;
        reject(block,id,pos+3);
        payload[pos]=1;payload[pos+1]=VALUE_IS_1|FIELDS;reject(block,id,pos+3);
        payload[pos+1]=VALUE_IS_0|VALUE_IS_1;reject(block,id,pos+3);
        payload[pos+1]=NAME;reject(block,id,pos+3); /* incomplete value */
        memset(payload,0,RECORD_ROOM);payload[1]=1;
        payload[2*STATE_NUMBERS+maps]=2;reject(block,id,pos+1); /* move consumed terminator */
        memset(payload,0,RECORD_ROOM);
        reject(block,id,pos+1); /* invalid room */
        payload[1]=games[id].count[ROOMS]+1;reject(block,id,pos+1);
        payload[1]=1;reject(block,id,pos+2); /* trailing bytes */
    }
    printf("PASS: 8 synthetic encode/decode round trips; %u rejected malformed payloads without RAM mutation\n",rejects);
}
