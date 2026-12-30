/* Enemy action presentation only. The dispatcher at 087FAB52 has already
 * chosen a party index. Never change the command, fighter or damage tables.
 * Both renderers use the same visibility mask and temporary X override. */
#include "hw.h"
#define VISIBLE R8(0x02024004)
#define MOVING R8(0x02024007)
#define POSITION R16(0x02025496)
#define REDRAW ((u32 (*)(u32, int, int))0x08C491FD)
#define ACTION ((u32 (*)(u32, u32, u32))0x087FE2B5)

u32 target_begin(u32 records, u32 enemy, u32 skill, u32 *frame)
{
    u32 target = frame[10], count = R32(0x0202404C);
    frame[8] = 0;
    MOVING = 255;
    /* Basic attacks have one target. Leave area and special effects alone. */
    if (!skill && target < count && target < 5 && enemy < 4 && enemy < R32(0x02024000)
        && (VISIBLE & (1u << target))) {
        u32 tile = R8(0x02028D06 + enemy) & 127;
        int x = TARGET_FULL ? (int)tile * 8 - 40 : (int)tile * 6;
        if (x < 24) x = 24;
        if (x > 216) x = 216;
        frame[8] = VISIBLE | ((u32)POSITION << 8);
        POSITION = x;
        MOVING = target;
        VISIBLE = 1u << target;
        REDRAW(0, 0, 240);
    }
    return ACTION(records, enemy, skill);
}

/* The caller uses the top bit for an unrelated Boolean. Restore only
 * surviving slots so the damage routine can remove a fallen ally. */
void target_end(u32 packed)
{
    u32 saved = packed & 0x00FFFFFF;
    if (saved) {
        u32 selected = MOVING;
        if (selected < 5 && !(VISIBLE & (1u << selected)))
            saved &= ~(1u << selected);
        MOVING = 255;
        POSITION = saved >> 8;
        VISIBLE = saved;
        REDRAW(0, 0, 240);
    }
}
