/* LowerScreenPen.c - the pen and the light of the lower screen */
#include <nds.h>
#include <libtwl/spi/spiPmic.h>
#include "LowerScreen.h"

static int is_ready;

void ls_pen_init(void)
{
    /* otherwise the screen of this console was never adjusted */
    if (PersonalData->calX1 != PersonalData->calX2 && PersonalData->calY1 != PersonalData->calY2) {
        touchInit();
        is_ready = 1;
    }
}

int ls_pen(void)
{
    return touchPenDown();
}

int ls_pen_place(int *x, int *y)
{
    touchPosition at;

    if (!is_ready)
        return 0;
    touchReadXY(&at);
    *x = at.px;
    *y = at.py;
    return at.rawx != 0 && at.rawy != 0;
}

void ls_light(int on)
{
    pmic_setBottomBacklightEnable(on);
}

void ls_lid(int has_light)
{
    static int was_closed;
    const int is_closed = REG_KEYXY >> 7 & 1;

    if (is_closed == was_closed)
        return;
    was_closed = is_closed;
    pmic_setTopBacklightEnable(!is_closed);
    pmic_setBottomBacklightEnable(!is_closed && has_light);
}
