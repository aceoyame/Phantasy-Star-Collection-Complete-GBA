/* The records of the DUNGEON MAP on their own, without a ROM or an emulator (audit/run_fixed_regressions.sh compiles it). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "dungeon_map.h"

enum { REGION = 2048, HEADER = 16, RECORD = 36, RECORDS = 56 };
static u8 save[0x8000];

u8 *gba_memory(u32 address)
{
    assert(address >= 0x0E000000u && address < 0x0E008000u);
    return save + address - 0x0E000000u;
}

static const char *line(struct MapPos p, int left, int y, int width)
{
    static char text[64];
    dungeon_map_line(p, left, y, width, text);
    return text;
}

int main(void)
{
    memset(save, 0xFF, sizeof save);
    memset(save + REGION, 0x5A, sizeof save - REGION);

    /* a step at each side of the edge of two squares */
    struct MapPos p = { 2, 17, 31, 8 };
    dungeon_map_visit(p);
    p.x = 32;
    dungeon_map_visit(p);
    assert(!strcmp(line(p, 30, 8, 4), " oX "));
    p.game = 3;
    assert(!strcmp(line(p, 30, 8, 4), "  X "));
    p.game = 2;
    p.map++;
    assert(!strcmp(line(p, 30, 8, 4), "  X "));

    /* off: only for this game, and nothing is kept */
    dungeon_map_toggle(2);
    assert(!dungeon_map_enabled(2) && dungeon_map_enabled(1) && dungeon_map_enabled(3) && dungeon_map_enabled(4));
    p.x = 33;
    dungeon_map_visit(p);
    dungeon_map_toggle(2);
    p.x = 34;
    assert(!strcmp(line(p, 32, 8, 3), "  X"));

    /* far more maps than there is room for: the newest are there, the options and the rest of the memory stay */
    dungeon_map_toggle(4);
    for (int map = 0; map < 500; map++) {
        p.map = map;
        p.x = map % 300;
        p.y = map % 200;
        dungeon_map_visit(p);
    }
    for (int map = 499; map > 499 - RECORDS + 1; map--) {
        struct MapPos there = { 2, map, map % 300 + 1, map % 200 };
        assert(!strcmp(line(there, map % 300, map % 200, 2), "oX"));
    }
    assert(!dungeon_map_enabled(4) && dungeon_map_enabled(2));

    /* one map alone that is larger than all records: it does not lose the place where the party is */
    p.map = 7;
    for (int y = 0; y < 200; y++)
        for (int x = 0; x < 200; x++) {
            p.x = x;
            p.y = y;
            dungeon_map_visit(p);
        }
    p.x = 198;
    assert(!strcmp(line(p, 197, 199, 3), "oXo"));
    for (size_t i = REGION; i < sizeof save; i++)
        assert(save[i] == 0x5A);

    /* the first version: its options are taken over, its records are not */
    memset(save, 0x33, REGION);
    memcpy(save, "DMP\x01\x05\x0A", 6);
    assert(!dungeon_map_enabled(2) && !dungeon_map_enabled(4) && dungeon_map_enabled(1));
    struct MapPos one = { 1, 3, 4, 5 };
    dungeon_map_visit(one);
    assert(!memcmp(save, "DMP\x02", 4) && save[5] == 0x0A);
    int used = 0;
    for (int i = 0; i < RECORDS; i++)
        used += save[HEADER + i * RECORD] != 0;
    assert(used == 1);

    /* a region that belongs to somebody else is never written */
    memset(save, 0xFF, REGION);
    save[1034] = 7;
    u8 original[REGION];
    memcpy(original, save, REGION);
    dungeon_map_visit(p);
    dungeon_map_toggle(2);
    assert(!memcmp(original, save, REGION) && dungeon_map_enabled(2));
    puts("PASS: squares, maps, games, off and on, more maps than records, a map larger than all records, first version, foreign memory");
    return 0;
}
