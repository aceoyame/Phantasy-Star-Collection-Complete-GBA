/* translator_runs.c - the translator of the DS program (source/nds/collection/arm9/Translator.c) on an ordinary computer, with all the code
 * that the games ran on a GBA in long plays.
 *
 *     gcc -O1 -w -fno-pie -no-pie -static -Istand_in -I../../source/nds/collection/arm9 translator_runs.c -o translator_runs
 *     ./translator_runs ROM.gba RUN_MAP
 *
 * RUN_MAP has one byte for each half-word of the ROM: 1 it was run as ARM code, 2 as Thumb code, 4 a jump led to it (code_map.py).  Every block
 * to which a jump led is translated.  Shown is what the translator does not know, if a game really ran it. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include "Translator.c"

u8 *rom;
u32 tr_interrupts;

static u8 *load(const char *path, size_t size)
{
    u8 *data = calloc(1, size);
    FILE *file = fopen(path, "rb");

    if (!file || !fread(data, 1, size, file))
        exit(!!printf("%s cannot be read\n", path));
    fclose(file);
    return data;
}

int main(int count, char **argument)
{
    static u32 seen[TRAPS];
    long blocks = 0, longest = 0, unknown = 0, most_traps = 0, flushes = 0;

    if (count < 3)
        return !!printf("ROM and RUN_MAP are missing\n");
    rom = load(argument[1], 0x2000000);
    u8 *map = load(argument[2], 0x1000000);
    /* The addresses in the translated code have 32 bits. */
    if (mmap((void *)TR_AREA, TR_AREA_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void *)TR_AREA ||
        mmap((void *)0x03000000, 0x8000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void *)0x03000000)
        return !!printf("no room at the addresses of the DS\n");
    tr_init();
    for (u32 half = 0; half < 0x1000000; half++)
        for (int thumb = 0; thumb < 2; thumb++) {
            u32 place = 0x08000000 + 2 * half + thumb;
            if (!(map[half] & 4) || !(map[half] & (thumb ? 2 : 1)) || look_up(ONE_IMAGE(place)))
                continue;
            if (is_full()) {
                forget_everything();
                flushes++;
            }
            u32 *from = next, traps_before = used_traps;
            translate(ONE_IMAGE(place));
            blocks++;
            longest = next - from > longest ? next - from : longest;
            most_traps = (long)used_traps - traps_before > most_traps ? (long)used_traps - traps_before : most_traps;
            for (u32 *word = from; word < next; word++) {
                if (*word == 0xE7FFFFFF)
                    printf("no trap left in the block %08X\n", place), unknown++;
                if ((*word & 0x0FF000F0) != (TR_TRAP & 0x0FF000F0))
                    continue;
                u32 number = (*word >> 4 & 0xFFF0) | (*word & 15);
                if (number < TRAPS && (traps[number].what & 15) == K_UNKNOWN && traps[number].place < 0x10000000) {
                    u32 at = traps[number].place;
                    /* The second half of a Thumb bl is an entry when an interrupt came between the halves.  Here both are one instruction. */
                    if (thumb && (traps[number].what >> 4 & 0xF800) == 0xF800)
                        continue;
                    if (map[(at & 0x1FFFFFF) >> 1] & (thumb ? 2 : 1))
                        printf("%08X: %08X is not known (block %08X)\n", at, traps[number].what >> 4, place), unknown++;
                }
            }
        }
    printf("%ld blocks, the longest %ld words, at most %ld traps, %ld times full, %ld not known\n", blocks, longest, most_traps, flushes, unknown);
    return unknown != 0;
}
