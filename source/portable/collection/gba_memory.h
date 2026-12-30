/* gba_memory.h - ingame/hw.h for the portable version.  The menus in ingame/ were written for the GBA and name its memory by
 * address.  Here gba_memory() finds the place in the program's own memory that stands for a GBA address. */
#ifndef GBA_MEMORY_H
#define GBA_MEMORY_H
#include <stddef.h>
#include <stdint.h>
#include "../m68000/m68k.h"                   /* the memory of II, III and IV; also u8, u16 and so on */
#include "coroutine.h"

/* The menus of II, III and IV keep in this part of the GBA's memory what they have to remember. */
enum { MENU_MEMORY = 0x02036000, MENU_MEMORY_SIZE = 0xA000 };

u8 *gba_memory(u32 address);
void gba_memory_clear(void);                  /* what the menus of II, III and IV remember, when another game starts */
void gba_memory_visit(void (*visit)(void *memory, size_t size));
extern u32 gba_buttons;                       /* pressed ones, as in the enum below */

#define R8(address)   (*(volatile u8 *)gba_memory(address))
#define R16(address)  (*(volatile u16 *)gba_memory(address))
#define R32(address)  (*(volatile u32 *)gba_memory(address))
#define MEM(address)  gba_memory(address)
#define SAVE8(offset) R8(0x0E000000u + (offset))

/* work RAM of the 68000 in II, III and IV, and its register D0 */
#define G8(address)    (*(volatile u8 *)&M68K_BYTE(m68k_ram, (address) & 0xFFFFu))
#define G16(address)   (*(volatile u16 *)&m68k_ram[((address) & 0xFFFFu) >> 1])
#define P4RAM(address) G8(address)
#define REGISTER_D0    m68k.d[0].all

#define RANDOM_LINE    gba_random_line()      /* a number that nobody can foresee */
u32 gba_random_line(void);

enum {
    K_A = 1,
    K_B = 2,
    K_SELECT = 4,
    K_START = 8,
    K_RIGHT = 16,
    K_LEFT = 32,
    K_UP = 64,
    K_DOWN = 128,
    K_R = 256,
    K_L = 512,
    K_DIRECTIONS = K_RIGHT | K_LEFT | K_UP | K_DOWN,
    K_CLOSE = K_A | K_B | K_START
};

static inline u32 hw_keys(void)
{
    return gba_buttons;
}

/* Waits for the next picture.  Only the menus of II, III and IV do this; they run as a coroutine. */
static inline void hw_frame(void)
{
    coroutine_wait();
}

#endif
