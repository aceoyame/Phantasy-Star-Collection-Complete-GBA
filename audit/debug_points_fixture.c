#include <assert.h>
#include <stdio.h>
#include <string.h>
#define PORTABLE
#include "../source/ingame/ps2_nei_tools.c"
u16 m68k_ram[0x8000];
int main(void){
    ROUTE(ROUTE_MARK)='N'; ROUTE(ROUTE_CYCLE)=7;
    ROUTE(ROUTE_ASKED)=1; ROUTE(ROUTE_SWAP)=1;
    ROUTE(ROUTE_STATE)=NEI_BEFORE; CLIMATROL_OVER=0;
    ROUTE(ROUTE_FLAGS)=FLAG_NEW_THINGS|FLAG_VALUES_ARE_RIGHT|FLAG_OPEN;
    ROUTE(ROUTE_TALKS)=ROUTE(ROUTE_TALKS+1)=255; ROUTE(ROUTE_TALKS+2)=7;
    G8(PERSON(NEI)+P_THINGS)=0x59;
    assert(reset_points());
    assert(!ROUTE(ROUTE_TALKS)&&!ROUTE(ROUTE_TALKS+1)&&!ROUTE(ROUTE_TALKS+2));
    assert(ROUTE(ROUTE_MARK)=='N'&&ROUTE(ROUTE_CYCLE)==7&&ROUTE(ROUTE_SWAP)==1&&ROUTE(ROUTE_ASKED)==1);
    assert(ROUTE(ROUTE_FLAGS)==(FLAG_NEW_THINGS|FLAG_VALUES_ARE_RIGHT));
    assert(G8(PERSON(NEI)+P_THINGS)==0x59);
    ROUTE(ROUTE_TALKS)=5;
    ROUTE(ROUTE_STATE)=NEI_ALIVE;
    assert(!reset_points() && ROUTE(ROUTE_TALKS)==5);
    ROUTE(ROUTE_STATE)=NEI_BEFORE;CLIMATROL_OVER=1;
    assert(!reset_points() && ROUTE(ROUTE_TALKS)==5);
    CLIMATROL_OVER=0;ROUTE(ROUTE_FLAGS)|=FLAG_CLIMATROL_POINT;
    assert(!reset_points() && ROUTE(ROUTE_TALKS)==5);
    puts("PASS: debug point reset preserves unrelated state and refuses unsafe rewind");
}
