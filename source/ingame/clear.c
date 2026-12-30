/* clear.c - which games have been finished once.
 *
 * Six bytes at 3FA0 in the save memory: 'C' 'L' 'R' 1, the bits, the bits ^ A5.  The place was free in every earlier build;
 * anything else that may be found there counts as "none". */
#include "hw.h"
#include "clear.h"

#define MARK(i) SAVE8(0x3FA0 + (i))

int clear_get(void)
{
    int bits = MARK(4);

    return MARK(0) == 'C' && MARK(1) == 'L' && MARK(2) == 'R' && MARK(3) == 1 && (bits ^ 0xA5) == MARK(5) ? bits : 0;
}

/* The first letter is written last: if the power fails in between, no valid note is left. */
void clear_set(int bit)
{
    int bits = clear_get();

    if ((bits & bit) == bit)
        return;
    bits |= bit;
    MARK(0) = 0;
    MARK(1) = 'L';
    MARK(2) = 'R';
    MARK(3) = 1;
    MARK(4) = bits;
    MARK(5) = bits ^ 0xA5;
    MARK(0) = 'C';
}
