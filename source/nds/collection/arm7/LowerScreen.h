/* LowerScreen.h - the lower screen: the way through the dungeon, the party, two switches */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

void ls_init(void);
void ls_update(const unsigned char *saveData);      /* once in each picture; 0: there is no save memory yet */

/* LowerScreenPen.c */
void ls_pen_init(void);
int ls_pen(void);                                   /* does the pen touch the screen? */
int ls_pen_place(int *x, int *y);                   /* 0: it does not know */
void ls_light(int on);
void ls_lid(int has_light);                         /* once in each picture: no light while the console is closed */

#ifdef __cplusplus
}
#endif
