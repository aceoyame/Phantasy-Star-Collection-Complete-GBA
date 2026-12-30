/* rom_from_card.h - reads the ROM of the collection from a file, piece by piece when a game asks for it.  Of its 32 MB the games here
 * need about two, because their programs and pictures are part of this program already. */
#ifndef ROM_FROM_CARD_H
#define ROM_FROM_CARD_H
#include <stdint.h>
#include <stdio.h>

int rom_open(const char *path);                                       /* 0: no such file, or another size */
void rom_close(void);
/* The checksum of the whole file.  progress() is called now and then with a number from 0 to 100; may be 0. */
uint32_t rom_crc32(void (*progress)(int percent));
const uint8_t *rom_read(uint32_t place, uint32_t size);               /* for collection_start_from() */
extern int rom_failed;                                                /* a piece could not be read: the card was taken out, or no memory */
#endif
