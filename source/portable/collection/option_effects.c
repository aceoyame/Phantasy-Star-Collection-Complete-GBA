/* option_effects.c - see option_effects.h */
#include <string.h>
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"

int option_value(int game, int which)
{
    u8 record[OPTION_RECORD_MAX];

    opt_load(game, record);
    return record[which];
}

void cartridge_byte(uint32_t place, int is_changed, int byte)
{
    CARTRIDGE8(place) = is_changed ? byte : M68K_BYTE(original_cartridge(), place);
}

/* The games add up the words of their cartridge when they start, and show nothing but a red picture if the sum in its head is another one. */
void correct_checksum(void)
{
    enum { CHECKSUM = 0x18E, LAST_ADDRESS = 0x1A4, HEAD_SIZE = 0x200 };
    uint32_t behind = CARTRIDGE32(LAST_ADDRESS) + 1;
    uint16_t sum = 0;

    for (uint32_t place = HEAD_SIZE; place < behind; place += 2)
        sum += CARTRIDGE16(place);
    CARTRIDGE16(CHECKSUM) = sum;
}

int options_are_new(const uint8_t *record)
{
    if (!memcmp(hook_memory.options_carried_out, record, OPTION_RECORD_MAX))
        return 0;
    memcpy(hook_memory.options_carried_out, record, OPTION_RECORD_MAX);
    return 1;
}

void options_must_be_carried_out(void)
{
    hook_memory.options_carried_out[0] = 0;   /* a valid record begins with P */
}
