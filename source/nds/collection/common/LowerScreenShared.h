#pragma once
/* What stands on the lower screen.  The second processor draws it here, in main memory; the first one brings the rows that have changed
 * to the video memory.  gbarunner9.ld keeps this place free. */
#define LOWER_SCREEN_ADDRESS    0x020E0000
#define LOWER_SCREEN_WIDTH      256
#define LOWER_SCREEN_HEIGHT     192
#define LOWER_SCREEN_ROWS       24              /* of 8 lines */

typedef struct
{
    /* These 32 bytes are one line of the first processor's cache. */
    volatile unsigned char changed[LOWER_SCREEN_ROWS];      /* 1: this row has to be brought over */
    volatile unsigned char isPictureLarge;                  /* wish of the second processor: 1 fills the upper screen */
    volatile unsigned char message;                         /* enum LowerScreenMessage, instead of everything else */
    volatile unsigned char padding[2];
    volatile unsigned int interruptHandler;                 /* of the running game, by which the second processor knows it */
    unsigned short pixels[LOWER_SCREEN_WIDTH * LOWER_SCREEN_HEIGHT];
} LowerScreen;

/* why the collection cannot be played */
enum LowerScreenMessage { LS_NO_MESSAGE, LS_NO_CARD, LS_NO_ROM, LS_WRONG_SIZE, LS_FRAGMENTS };

#define gLowerScreen (*(LowerScreen*)LOWER_SCREEN_ADDRESS)
