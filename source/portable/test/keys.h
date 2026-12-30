/* keys.h - buttons as text, for tests: a list of words like
 *
 *     60            60 frames without a button
 *     A:6:60        A for 6 frames, then 60 without; several together: UB:6:60
 *
 * Buttons: A B S(tart) s(elect) L R U(p) D(own) l(eft) r(ight), those of the GBA. */
#ifndef KEYS_H
#define KEYS_H

struct Keys {
    unsigned buttons;
    int hold, wait;                           /* frames */
};

struct Keys read_keys(const char *word);
#endif
