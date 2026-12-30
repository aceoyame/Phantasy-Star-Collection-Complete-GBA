/* gba_memory.c - see gba_memory.h */
#include <stdio.h>
#include <string.h>
#include "../megadrive/megadrive.h"
#include "collection.h"
#include "eightbit.h"
#include "game.h"
#include "gba_memory.h"

u32 gba_buttons;

enum { SAVES = 0x0E000000, ROM = 0x08000000, MOST_AT_ONCE = 0x8000 };       /* bytes that a menu reads from one address on */
static union {
    u8 bytes[MENU_MEMORY_SIZE];
    u32 is_aligned;                           /* it holds 32 bit numbers, too */
} menus;

static int is_inside(u32 address, u32 start, u32 size)
{
    return address - start < size;
}

u8 *gba_memory(u32 address)
{
    static u8 nowhere[16];
    u8 *place = eightbit_memory(address);     /* a menu of I or Gaiden, whose machine has its own */

    if (place)
        return place;
    if (is_inside(address, MENU_MEMORY, MENU_MEMORY_SIZE))
        return menus.bytes + (address - MENU_MEMORY);
    if (is_inside(address, SAVES, SAVE_SIZE))
        return save_memory + (address - SAVES);
    if (is_inside(address, ROM, COLLECTION_SIZE))
        return (u8 *)rom_at(address - ROM, MOST_AT_ONCE);
    fprintf(stderr, "a menu asked for the GBA address %08X\n", (unsigned)address);
    return nowhere;
}

void gba_memory_clear(void)
{
    memset(&menus, 0, sizeof menus);
}

void gba_memory_visit(void (*visit)(void *memory, size_t size))
{
    visit(&menus, sizeof menus);
}

u32 gba_random_line(void)
{
    return md.line * 488u + (u32)md.frame;
}
