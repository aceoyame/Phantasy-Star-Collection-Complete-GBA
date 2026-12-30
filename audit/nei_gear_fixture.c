#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "ps2.h"
#include "ps2_nei.h"
#include "options.h"
u16 m68k_ram[0x8000];
uint16_t cartridge[LARGEST_CARTRIDGE/2];
static uint8_t menu[MENU_MEMORY_SIZE];
static uint8_t rom_stub;
u8 *gba_memory(u32 address) {
  if (address >= MENU_MEMORY && address < MENU_MEMORY+MENU_MEMORY_SIZE)
     return menu+(address-MENU_MEMORY);
  /* Original item table values are synthetic zeros. No donor ROM read. */
  return &rom_stub;
}
void opt_load(int game, u8 *record) {(void)game; memset(record,0,OPTION_RECORD_MAX);}
int main(void) {
  for(int already=0;already<=1;already++) {
    memset(m68k_ram,0,sizeof m68k_ram);
    memset(cartridge,0,sizeof cartridge);
    memset(menu,0,sizeof menu);
    ROUTE(ROUTE_FLAGS)=already?FLAG_NEW_THINGS:0;
    ROUTE(ROUTE_STATE)=NEI_WAKING;
    G16(PERSON(NEI)+P_MAX_HP)=70;
    G16(PERSON(NEI)+P_MAX_TP)=30;
    write_tables();
    G8(PERSON(NEI)+P_THINGS)=0x59;
    G8(PERSON(NEI)+P_THING_COUNT)=1;
    G8(PERSON(NEI)+P_WORN)=0x59;
    BAGGAGE(0)=0x59; BAGGAGE_COUNT=1;
    nei_revive();
    int expected=already?0x59:0x63;
    assert(G8(PERSON(NEI)+P_THINGS)==expected && BAGGAGE(0)==expected);
    assert(G8(PERSON(NEI)+P_WORN)==expected);
    assert(G16(PERSON(NEI)+P_HP)==70 && G16(PERSON(NEI)+P_TP)==30);
    assert(ROUTE(ROUTE_STATE)==NEI_ALIVE && (ROUTE(ROUTE_FLAGS)&FLAG_NEW_THINGS));
    /* A subsequent call is idempotent. */
    nei_revive();
    assert(G8(PERSON(NEI)+P_THINGS)==expected && BAGGAGE(0)==expected);
  }
  puts("PASS: first migration, inherited inventory/equipment/storage, repeat call and HP/TP");
}
