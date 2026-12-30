/* save_machine.h - what the save menu of the adventures needs from the machine around it.
 *
 * This is the GBA, where the adventures run as native code around a record with the registers of their 68000.  With PORTABLE defined
 * the same names come from portable/collection/save_machine_portable.h. */
#ifndef SAVE_MACHINE_H
#define SAVE_MACHINE_H
#ifdef PORTABLE
#include "save_machine_portable.h"
#else

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef signed short s16;

enum { K_A = 1, K_B = 2, K_START = 8, K_UP = 0x40, K_DOWN = 0x80, K_ALL = 0x3FF };

#define R8(address)   (*(volatile u8 *)(address))
#define R16(address)  (*(volatile u16 *)(address))
#define R32(address)  (*(volatile u32 *)(address))

/* ---- the game that is running ---- */

/* the 68000 as the translated code keeps it */
struct Cpu {
    u32 d[8], a[8];
    u32 unknown[2], pc;
};

#define CPU           ((volatile struct Cpu *)0x030062F8)
#define STACK_POINTER CPU->a[7]
#define RAM16(offset) (((u16 *)0x02000288)[((offset) & 0xffff) >> 1])        /* work memory of the 68000 */
#define RUNNING_GAME  (R8(0x02000070) - 2)    /* 0 to 7, in the order of games[] */

/* It waits for the next picture in its main loop: only then can the game be changed. */
#define GAME_WAITS    (CPU->pc == 0x7E000341 && (STACK_POINTER & 0xFFFFFF) == 0xFFFF6C)

/* a byte of the game's own ROM; some pages with text are only loaded when they are needed */
#define GAME_ROM8(address) (((u32(*)(u32))0x0300635C)(address) & 255)

/* ---- memory for the menu ---- */

#define SAVE(offset)  ((u8 *)(0x0E000000 + (offset)))

/* 16 bytes of fast memory that the FM engine leaves free; they are 0 when a game starts */
#define STATE         ((volatile struct State *)0x03003E40)

/* The stack is small, so these are where the games unpack things; unused while they wait. */
#define save_buffer   ((u8 *)(0x02000288 + 0xE630))                          /* 256 bytes, one block */
#define room_name     ((char *)save_buffer + 256)                            /* 32 bytes */
#define short_info    ((char *)save_buffer + 288)

#endif
#endif
