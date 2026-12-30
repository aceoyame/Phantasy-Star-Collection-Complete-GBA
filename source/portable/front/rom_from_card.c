/* rom_from_card.c - see rom_from_card.h */
#include <stdlib.h>
#include <string.h>
#include "collection.h"
#include "rom_from_card.h"

/* A piece begins at a multiple of STEP and is twice as long, so that whatever begins in it is in it as a whole. */
enum { STEP = 0x10000, STEPS = COLLECTION_SIZE / STEP, MOST_LARGE = 8 };

static FILE *file;
static uint8_t *pieces[STEPS];
static struct Large { uint32_t place, size; uint8_t *bytes; } large[MOST_LARGE];     /* images of whole games */
static uint8_t nothing[0x80000];              /* as long as the largest image */
int rom_failed;

int rom_open(const char *path)
{
    rom_close();
    file = fopen(path, "rb");
    if (!file)
        return 0;
    if (!fseek(file, 0, SEEK_END) && ftell(file) == COLLECTION_SIZE)
        return 1;
    rom_close();
    return 0;
}

void rom_close(void)
{
    if (file)
        fclose(file);
    file = 0;
    for (int i = 0; i < STEPS; i++) {
        free(pieces[i]);
        pieces[i] = 0;
    }
    for (int i = 0; i < MOST_LARGE; i++) {
        free(large[i].bytes);
        large[i].bytes = 0;
    }
    rom_failed = 0;
}

uint32_t rom_crc32(void (*progress)(int percent))
{
    static uint32_t table[256];
    static uint8_t bytes[STEP];
    uint32_t crc = 0xFFFFFFFF;

    for (unsigned i = 0; i < 256; i++) {
        uint32_t value = i;
        for (int bit = 0; bit < 8; bit++)
            value = value >> 1 ^ (0xEDB88320 & -(value & 1));
        table[i] = value;
    }
    if (!file || fseek(file, 0, SEEK_SET))
        return 0;
    for (int step = 0; step < STEPS; step++) {
        if (fread(bytes, 1, sizeof bytes, file) != sizeof bytes)
            return 0;
        for (size_t i = 0; i < sizeof bytes; i++)
            crc = table[(crc ^ bytes[i]) & 255] ^ crc >> 8;
        if (progress && step % 16 == 0)
            progress(step * 100 / STEPS);
    }
    return ~crc;
}

static uint8_t *load(uint32_t place, uint32_t size)
{
    uint32_t there = size < COLLECTION_SIZE - place ? size : COLLECTION_SIZE - place;
    uint8_t *bytes = malloc(size);

    if (!bytes || !file || fseek(file, place, SEEK_SET) || fread(bytes, 1, there, file) != there) {
        free(bytes);
        rom_failed = 1;
        return 0;
    }
    memset(bytes + there, 0xFF, size - there);
    return bytes;
}

const uint8_t *rom_read(uint32_t place, uint32_t size)
{
    if (place >= COLLECTION_SIZE)
        return nothing;
    if (size <= STEP) {
        uint8_t **piece = &pieces[place / STEP];
        if (!*piece)
            *piece = load(place / STEP * STEP, 2 * STEP);
        return *piece ? *piece + place % STEP : nothing;
    }
    int number = 0;
    while (number < MOST_LARGE - 1 && large[number].bytes && (large[number].place != place || large[number].size != size))
        number++;
    struct Large *here = &large[number];
    if (here->bytes && here->place == place && here->size == size)
        return here->bytes;
    free(here->bytes);
    *here = (struct Large){ place, size, load(place, size) };
    return here->bytes ? here->bytes : nothing;           /* the caller sees rom_failed before it goes on */
}
