/* coroutine.h - a function that can wait for the next picture in the middle of its work.
 *
 * The menus of II, III and IV were written for the GBA.  There a function that wants to wait for the next picture simply does so.
 * Here the program around us calls for every picture (collection_run_frame), so nobody may keep it waiting.  Therefore such a
 * function runs beside the rest and takes turns with it: it goes on until it waits, then the rest goes on until it is called again.
 * Never do both run at the same time. */
#ifndef COROUTINE_H
#define COROUTINE_H

/* for the rest of the program */
void coroutine_start(void (*function)(void));             /* runs it up to its first wait, or to its end */
void coroutine_go_on(void);                               /* up to its next wait, or to its end */
int coroutine_waits(void);                                /* 0: there is none, or it has come to its end */
void coroutine_stop(void);                                /* it ends where it waits */
void coroutine_end(void);                                 /* at the end of the program */

/* for the function */
void coroutine_wait(void);
#endif
