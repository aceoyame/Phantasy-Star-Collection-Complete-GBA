/* second_screen.h - what stands on the lower screen of the Nintendo 3DS: the way through a dungeon, the party, and a few buttons to
 * touch.  It draws into memory, row by row, RRRRRGGGGGGBBBBB, and knows nothing of the console. */
#ifndef SECOND_SCREEN_H
#define SECOND_SCREEN_H
#include <stdint.h>
#include "live.h"

enum { SECOND_WIDTH = 320, SECOND_HEIGHT = 240 };
enum Touched { TOUCHED_NOTHING, TOUCHED_PICTURE, TOUCHED_LIGHT, TOUCHED_QUIT };

struct SecondScreen {
    const char *title;                        /* of the running game, or 0 */
    const char *picture_mode;                 /* on the button */
    const char *message;                      /* in the place of the help, or 0 */
    int blink;                                /* the party on the map: 0 or 1 */
    struct Live live;
};

void second_screen_draw(const struct SecondScreen *s, uint16_t *pixels);
enum Touched second_screen_touch(const struct SecondScreen *s, int x, int y);
#endif
