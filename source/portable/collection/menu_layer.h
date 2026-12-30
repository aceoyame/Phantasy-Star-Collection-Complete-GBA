/* menu_layer.h - the menus of II, III and IV on the screen.  They are drawn over the picture of the game while one of them is open.
 *
 * They were made for the 240 x 160 dots of the GBA and stand in the middle of the larger picture. */
#ifndef MENU_LAYER_H
#define MENU_LAYER_H
#include <stdint.h>
#include "../megadrive/megadrive.h"

enum { MENU_WIDTH = 240, MENU_HEIGHT = 160, MENU_LEFT = (MD_MOST_COLUMNS - MENU_WIDTH) / 2, MENU_TOP = (MD_VISIBLE_LINES - MENU_HEIGHT) / 2 };

/* The functions draw into a picture of MD_MOST_COLUMNS x MD_VISIBLE_LINES dots, 0xBBGGRR; those with "clear" forget everything. */

/* ui_layer_portable.c: windows of II and III */
void ui_layer_clear(void);
void ui_layer_draw(uint32_t *picture);

/* scene_portable.c: scenes of II */
void scene_clear(void);
void scene_draw(uint32_t *picture);           /* before the windows */
void scene_draw_light(uint32_t *picture);     /* after them */

/* ps4_page_portable.c: pages of IV */
void ps4_page_clear(void);
void ps4_page_draw(uint32_t *picture);
#endif
